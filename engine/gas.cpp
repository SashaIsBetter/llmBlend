#include "dynamics.h"
namespace ray {
QString gasAdvance(QVector<float> &, float *, int);
}
namespace dyn {
namespace {
using std::cos;
using std::floor;
using std::fmax;
using std::fmin;
using std::sin;
#include "gas.inc"
} // namespace
void gas(const Scene &s, const Step &t, QVector<J> &frames) {
  auto defs = config(s.doc)["fields"].toObject();
  bool used = false;
  for (auto id : defs.keys()) {
    auto o = defs[id].toObject();
    if (o["solver"] != "gas")
      continue;
    check(!used, "one gas domain supported");
    used = true;
    auto dims = o["counts"].toArray();
    check(dims.size() == 3, "gas grid counts required");
    int nx = integer(dims[0], 4, 192), ny = integer(dims[1], 4, 192),
        nz = integer(dims[2], 4, 192);
    int n = nx * ny * nz;
    check(qint64(n) * frames.size() <= 1500000 &&
              qint64(n) * frames.size() * t.sub <= 40000000,
          "gas cache or work budget");
    double cell = required(o, "cell", .0001, 1000);
    auto lo = xyz(o["min"]), source = xyz(o["source"]) - lo,
         wind = xyz(o["wind"]);
    for (int j = 0; j < 3; j++)
      check(source[j] >= 0 && source[j] < dims[j].toInt() * cell &&
                abs(wind[j]) < 1000,
            "invalid source or wind");
    float a[23] = {float(nx),
                   float(ny),
                   float(nz),
                   float(cell),
                   float(t.dt),
                   float(source.x),
                   float(source.y),
                   float(source.z),
                   float(required(o, "radius", cell, 10000)),
                   float(wind.x),
                   float(wind.y),
                   float(wind.z),
                   num(o["fuel"], 0, 0, 100),
                   num(o["burn"], 4, 0, 100),
                   num(o["heat"], 1, 0, 100),
                   num(o["cooling"], 1, 0, 100),
                   num(o["smoke"], 1, 0, 100),
                   num(o["dissipation"], .25, 0, 100),
                   num(o["buoyancy"], 3, 0, 100),
                   1,
                   num(o["swirl"], 0, -50, 50)};
    a[21] = num(o["turbulence"], 0, 0, 5);
    auto backend = o["backend"].toString("cpu");
    bool gpu = backend != "cpu",
         verify = o["verify"].toBool() || o.contains("tolerance");
    check(!gpu || backend == "auto" || backend == "gpu",
          "backend must be cpu, auto or gpu");
    check(!verify || gpu, "verification requires GPU");
    int stop = whole(o, "stop", t.last, 0, 1000000);
    QVector<float> state(4 * n, 0), reference = state, tmp(4 * n);
    QString device, reason;
    for (int f = 0; f < frames.size(); f++) {
      a[19] = t.first + f <= stop ? 1 : 0;
      a[22] = float(f) / t.fps;
      if (f && gpu) {
        try {
          device = ray::gasAdvance(state, a, t.sub);
        } catch (std::runtime_error &e) {
          if (backend == "gpu" || verify)
            throw;
          gpu = false;
          reason = e.what();
        }
      }
      if (f && (!gpu || verify)) {
        auto &buffer = gpu ? reference : state;
        for (int k = 0; k < t.sub; k++) {
          for (int i = 0; i < n; i++)
            gasCell(buffer.constData(), a, i, tmp.data());
          tmp.swap(buffer);
        }
      }
      double error = 0, total = 0, heat = 0, fuel = 0, speed = 0, peak = 0,
             height = 0;
      for (int i = 0; i < n; i++) {
        auto p = state.constData() + i * 4;
        for (int j = 0; j < 4; j++) {
          check(std::isfinite(p[j]) && abs(p[j]) < 1e6, "gas instability");
          if (verify)
            error = std::max(error, double(abs(p[j] - reference[i * 4 + j])));
        }
        total += p[0];
        heat += p[1];
        fuel += p[2];
        peak = std::max(peak, double(p[1]));
        height += p[0] * (lo.z + (i / (nx * ny) + .5) * cell);
        speed = std::max(speed, abs(double(p[3])));
      }
      double vol = cell * cell * cell;
      J entry{{"gas", true},
              {"min", values(lo)},
              {"cell", cell},
              {"counts", dims},
              {"count", n},
              {"peak_heat", peak},
              {"heat", heat * vol},
              {"smoke", total * vol},
              {"fuel", fuel * vol},
              {"smoke_z", total ? height / total : lo.z},
              {"max_rise_speed", speed},
              {"backend", f ? (gpu ? "gpu" : "cpu") : "initial"},
              {"verified", verify && f > 0},
              {"data",
               QString::fromLatin1(QByteArray::fromRawData(
                                       (const char *)state.constData(), n * 16)
                                       .toBase64())}};
      if (verify) {
        entry["cpu_max_error"] = error;
        check(error <= real(o["tolerance"], .0001, 0),
              "gas GPU error " + QString::number(error, 'g', 10) +
                  " at frame " + QString::number(f + t.first));
      }
      if (!device.isEmpty())
        entry["device"] = device;
      if (!reason.isEmpty())
        entry["fallback"] = reason;
      auto fields = frames[f]["fields"].toObject();
      fields[id] = entry;
      frames[f]["fields"] = fields;
    }
  }
}
} // namespace dyn
