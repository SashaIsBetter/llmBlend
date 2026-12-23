#include "dynamics.h"
#include <array>
namespace ray {
QString pressure(const QVector<int> &, const QVector<int> &, const QVector<D> &,
                 const QVector<double> &, QVector<D> &);
}
namespace dyn {
namespace {
struct Box {
  D lo, hi;
};
Box box(const J &a) {
  check(a["min"].isArray() && a["max"].isArray(), "min and max required");
  D l = xyz(a["min"]), h = xyz(a["max"]);
  for (int k = 0; k < 3; k++)
    check(l[k] < h[k], "empty box");
  return {l, h};
}
struct Pair {
  int i, j;
  D g;
  double w;
};
struct Link {
  int i, j;
  double rest, lambda = 0;
};
using Cell = std::array<int, 3>;
struct Solver {
  const J o;
  bool network, liquid;
  double h, r, mass, blend, damping, floorHeight, compliance, bounce;
  int iters;
  D acceleration;
  QVector<D> p, v;
  QVector<Link> links;
  QVector<Box> obstacles;
  Box domain{};
  QVector<bool> fixed;
  qint64 work = 0;
  int hits = 0;
  double maxTravel = 0;
  double correctionError = 0;
  int passes = 0;
  QString device, fallback;
  Solver(J spec, Step t) : o(spec) {
    network = o["solver"] == "xpbd";
    liquid = !network && o["mode"].toString("liquid") == "liquid";
    if (o.contains("backend") || o.contains("verify") ||
        o.contains("tolerance")) {
      auto mode = o["backend"].toString("cpu");
      check(liquid && (mode == "cpu" || mode == "auto" || mode == "gpu"),
            "liquid backend expected");
      check(mode != "cpu" ||
                (!o["verify"].toBool() && !o.contains("tolerance")),
            "verification requires gpu");
    }
    check(network || liquid || o["mode"] == "particles", "unknown solver mode");
    acceleration = t.gravity + xyz(o["acceleration"]);
    iters = whole(o, "iterations", network ? 8 : 4, 1, 64);
    bounce = real(o["restitution"], 0, 0, 1);
    blend = real(o["viscosity"], .025, 0, 1);
    damping = real(o["damping"], .02, 0, 1);
    floorHeight = real(o["floor"], -1e6);
    compliance = real(o["compliance"], 0, 0, 1e4);
    if (network) {
      for (auto item : o["points"].toArray()) {
        check(item.isArray(), "invalid point");
        p.append(xyz(item));
      }
      int n = p.size();
      check(n >= 2 && n <= 50000, "network point budget");
      fixed.fill(false, n);
      for (auto x : o["pins"].toArray())
        fixed[integer(x, 0, n - 1)] = true;
      r = real(o["radius"], .005, 1e-6);
      h = 2 * r;
      mass = real(o["mass"], .01, 1e-9);
      QSet<std::pair<int, int>> seen;
      auto link = [&](int a, int b) {
        if (a > b)
          std::swap(a, b);
        if (seen.contains({a, b}))
          return;
        seen.insert({a, b});
        double d = la::length(p[a] - p[b]);
        check(d >= 1e-8, "zero rest length");
        links.append({a, b, d});
      };
      for (auto row : o["edges"].toArray()) {
        auto e = row.toArray();
        check(e.size() == 2, "invalid link");
        link(integer(e[0], 0, n - 1), integer(e[1], 0, n - 1));
      }
      if (o.contains("columns")) {
        int w = integer(o["columns"], 2, n);
        check(n % w == 0 && n >= w * 2, "incomplete grid");
        for (int j = 0; j < n; j++) {
          if (j % w)
            link(j - 1, j);
          if (j >= w)
            link(j - w, j);
          if (j >= w && j % w) {
            link(j - w - 1, j);
            link(j - w, j - 1);
          }
          if (j % w > 1)
            link(j - 2, j);
          if (j >= 2 * w)
            link(j - 2 * w, j);
        }
      }
      for (auto x : o["triangles"].toArray()) {
        auto ids = x.toArray();
        check(ids.size() == 3, "bad triangle");
        for (int i = 0; i < 3; i++)
          link(integer(ids[i], 0, n - 1), integer(ids[(i + 1) % 3], 0, n - 1));
      }
      check(!links.empty() && links.size() <= 300000,
            "missing or oversized spring network");
    } else {
      h = required(o, "spacing", 1e-5, 1e3);
      r = real(o["radius"], h * .48, h * .05, h * .5);
      domain = box(o);
      auto counts = o["counts"].toArray();
      check(counts.size() == 3, "counts required");
      int nx = integer(counts[0], 1, 512), ny = integer(counts[1], 1, 512),
          nz = integer(counts[2], 1, 512);
      check(nx * ny * nz <= 50000, "seed exceeds 50000 particles");
      D origin = xyz(o["origin"]);
      for (int k = 0; k < 3; k++)
        check((domain.hi[k] - domain.lo[k]) / h < 1e7, "container too large");
      for (auto v : o["obstacles"].toArray())
        obstacles.append(box(v.toObject()));
      check(obstacles.size() <= 128, "obstacle budget");
      for (int z = 0; z < nz; z++)
        for (int y = 0; y < ny; y++)
          for (int x = 0; x < nx; x++) {
            D pt = origin + D(x, y, z) * h;
            check(inside(pt),
                  "particle seed outside domain or inside obstacle");
            p.append(pt);
          }
      fixed.fill(false, p.size());
      mass = real(o["density"], 1000, .001, 1e6) * h * h * h;
    }
    check(qint64(p.size()) * (1 + t.last - t.first) <= 550000,
          "reduce points or bake range");
    v.fill(xyz(o["velocity"]), p.size());
    for (int i = 0; i < v.size(); i++)
      if (fixed[i])
        v[i] = D{};
  }
  bool inside(D x) const {
    for (int k = 0; k < 3; k++)
      if (x[k] < domain.lo[k] + r - 1e-10 || x[k] > domain.hi[k] - r + 1e-10)
        return false;
    for (auto b : obstacles) {
      bool hit = true;
      for (int k = 0; k < 3; k++)
        if (x[k] <= b.lo[k] - r + 1e-10 || x[k] >= b.hi[k] + r - 1e-10)
          hit = false;
      if (hit)
        return false;
    }
    return true;
  }
  void clip(int i) {
    if (fixed[i])
      return;
    D &x = p[i];
    if (network) {
      if (x.z < floorHeight + r) {
        x.z = floorHeight + r;
        hits++;
      }
      return;
    }
    for (auto b : obstacles) {
      int axis = -1;
      double d = INFINITY, to = 0;
      for (int k = 0; k < 3; k++) {
        double a = x[k] - (b.lo[k] - r), c = b.hi[k] + r - x[k];
        if (a <= 0 || c <= 0) {
          axis = -1;
          break;
        }
        if (a < d) {
          axis = k;
          d = a;
          to = b.lo[k] - r;
        }
        if (c < d) {
          axis = k;
          d = c;
          to = b.hi[k] + r;
        }
      }
      if (axis >= 0) {
        x[axis] = to;
        hits++;
      }
    }
    for (int k = 0; k < 3; k++) {
      double y = std::clamp(x[k], domain.lo[k] + r, domain.hi[k] - r);
      if (x[k] != y)
        hits++;
      x[k] = y;
    }
  }
  // Compact Wendland C2, normalized to the interior of the seed lattice.
  static double weight(double q) {
    double u = 1 - q * .5;
    return u * u * u * u * (1 + 2 * q);
  }
  static double reference() {
    return 1 + 6 * weight(1) + 12 * weight(sqrt(2.)) + 8 * weight(sqrt(3.));
  }
  QVector<Pair> pairs;
  QVector<double> rho;
  void neighbors() {
    std::map<Cell, QVector<int>> grid;
    pairs.clear();
    rho.fill(1. / reference(), p.size());
    for (int i = 0; i < p.size(); i++) {
      D a = (p[i] - domain.lo) / (2 * h);
      Cell k{int(floor(a.x)), int(floor(a.y)), int(floor(a.z))};
      for (int z = -1; z <= 1; z++)
        for (int y = -1; y <= 1; y++)
          for (int x = -1; x <= 1; x++) {
            auto b = grid.find({k[0] + x, k[1] + y, k[2] + z});
            if (b == grid.end())
              continue;
            for (int j : b->second) {
              D d = (p[i] - p[j]) / h;
              double q = la::length(d);
              if (q >= 2)
                continue;
              double w = weight(q) / reference();
              rho[i] += w;
              rho[j] += w;
              D g = d * (-5 * pow(1 - q * .5, 3) / reference());
              if (q < 1e-10)
                g = D(.5, 0, 0);
              pairs.append({i, j, g, w});
              check(pairs.size() < 2500000, "excessive particle clustering");
            }
          }
      grid[k].append(i);
    }
    work += pairs.size();
    check(work < 300000000, "liquid neighbor budget");
  }
  void pressure() {
    neighbors();
    int n = p.size();
    QVector<D> sum(n, D{}), correction(n, D{});
    if (pairs.empty())
      return;
    QVector<D> gpu;
    if (o["backend"].toString("cpu") != "cpu" && fallback.isEmpty()) {
      bool verify = o["verify"].toBool() || o.contains("tolerance");
      QVector<int> offset(n + 1, 0), ids(2 * pairs.size());
      QVector<D> grad(ids.size());
      for (auto &e : pairs) {
        offset[e.i + 1]++;
        offset[e.j + 1]++;
      }
      for (int i = 1; i <= n; i++)
        offset[i] += offset[i - 1];
      auto cursor = offset;
      for (auto &e : pairs) {
        int a = cursor[e.i]++, b = cursor[e.j]++;
        ids[a] = e.j;
        grad[a] = e.g;
        ids[b] = e.i;
        grad[b] = -e.g;
      }
      gpu.resize(n);
      try {
        device = ray::pressure(offset, ids, grad, rho, gpu);
        passes++;
      } catch (std::runtime_error &e) {
        if (o["backend"] == "gpu" || verify)
          throw;
        fallback = e.what();
        gpu.clear();
      }
      if (!gpu.empty() && !verify) {
        for (int i = 0; i < n; i++) {
          p[i] += gpu[i] * h;
          clip(i);
        }
        return;
      }
    }
    QVector<double> lambda(n, 0);
    for (auto &e : pairs) {
      sum[e.i] += e.g;
      sum[e.j] -= e.g;
      lambda[e.i] += norm2(e.g);
      lambda[e.j] += norm2(e.g);
    }
    for (int i = 0; i < n; i++)
      lambda[i] =
          -std::max(0., rho[i] - 1) / (lambda[i] + norm2(sum[i]) + .005);
    for (auto &e : pairs) {
      D d = e.g * (lambda[e.i] + lambda[e.j]) * .55;
      correction[e.i] += d;
      correction[e.j] -= d;
    }
    for (int i = 0; i < n; i++) {
      if (!gpu.empty()) {
        double err = la::length(correction[i] - gpu[i]) * h;
        check(std::isfinite(err) && err <= real(o["tolerance"], 1e-9, 0),
              "GPU liquid correction tolerance exceeded");
        correctionError = std::max(correctionError, err);
        correction[i] = gpu[i];
      }
      p[i] += correction[i] * h;
      clip(i);
    }
  }
  void step(double dt) {
    auto before = p;
    for (int i = 0; i < p.size(); i++)
      if (!fixed[i]) {
        v[i] += acceleration * dt;
        double travel = la::length(v[i]) * dt / h;
        maxTravel = std::max(maxTravel, travel);
        check(network || travel <= .95, "particle travel exceeds 0.95 spacing "
                                        "per substep, increase substeps");
        p[i] += v[i] * dt;
        clip(i);
      }
    if (network) {
      for (auto &e : links)
        e.lambda = 0;
      double alpha = compliance * mass / (dt * dt);
      for (int k = 0; k < iters; k++) {
        for (auto &e : links) {
          double wi = !fixed[e.i], wj = !fixed[e.j];
          if (!wi && !wj)
            continue;
          D d = p[e.i] - p[e.j];
          double len = la::length(d);
          if (len < 1e-12)
            continue;
          double dl = (-(len - e.rest) - alpha * e.lambda) / (wi + wj + alpha);
          e.lambda += dl;
          p[e.i] += d * (wi * dl / len);
          p[e.j] -= d * (wj * dl / len);
        }
        for (int i = 0; i < p.size(); i++)
          clip(i);
      }
    } else if (liquid)
      for (int k = 0; k < iters; k++)
        pressure();
    for (int i = 0; i < p.size(); i++)
      if (!fixed[i]) {
        D vel = (p[i] - before[i]) / dt;
        if (!network) {
          for (int j = 0; j < 3; j++)
            if ((p[i][j] <= domain.lo[j] + r && v[i][j] < 0) ||
                (p[i][j] >= domain.hi[j] - r && v[i][j] > 0))
              vel[j] = -bounce * v[i][j];
        } else
          vel *= exp(-damping * dt);
        v[i] = vel;
      }
    if (liquid && blend > 0) {
      neighbors();
      auto old = v;
      for (auto &e : pairs) {
        D delta = (old[e.j] - old[e.i]) *
                  (blend * e.w / std::max({rho[e.i], rho[e.j], 1.}));
        v[e.i] += delta;
        v[e.j] -= delta;
      }
    }
  }
  J snapshot() {
    if (liquid)
      neighbors();
    D center{}, momentum{}, lo(INFINITY), hi(-INFINITY);
    int escaped = 0;
    double speed = 0, energy = 0, compression = 0, strain = 0, pinError = 0;
    for (int i = 0; i < p.size(); i++) {
      check(std::isfinite(norm2(p[i]) + norm2(v[i])),
            "non-finite solver state");
      for (int k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], p[i][k]);
        hi[k] = std::max(hi[k], p[i][k]);
      }
      center += p[i];
      momentum += v[i] * mass;
      speed = std::max(speed, la::length(v[i]));
      energy += .5 * mass * norm2(v[i]);
      if (!network && !inside(p[i]))
        escaped++;
      if (liquid)
        compression = std::max(compression, rho[i] - 1);
      if (fixed[i])
        pinError = std::max(
            pinError, la::length(p[i] - xyz(o["points"].toArray().at(i))));
    }
    for (auto &e : links)
      strain =
          std::max(strain, std::abs(la::length(p[e.i] - p[e.j]) / e.rest - 1));
    J result{{"count", int(p.size())},
             {"mass", mass * p.size()},
             {"kinetic", energy},
             {"max_speed", speed},
             {"min", values(lo)},
             {"max", values(hi)},
             {"center", values(center / double(p.size()))},
             {"momentum", values(momentum)},
             {"data", pack(p, v)},
             {"hits", hits},
             {"radius", r},
             {"max_travel", maxTravel}};
    if (network) {
      result["max_strain"] = strain;
      result["pin_error"] = pinError;
    } else {
      result["escaped"] = escaped;
      if (liquid)
        result["max_compression"] = compression;
    }
    hits = 0;
    if (o.contains("backend")) {
      result["pressure_backend"] = passes ? "gpu"
                                   : fallback.isEmpty() && o["backend"] != "cpu"
                                       ? "idle"
                                       : "cpu";
      result["gpu_passes"] = passes;
      if (passes)
        result["device"] = device;
      if (!fallback.isEmpty())
        result["fallback"] = fallback;
      if (o["verify"].toBool() || o.contains("tolerance"))
        result["correction_error_m"] = correctionError;
      passes = 0;
      correctionError = 0;
    }
    maxTravel = 0;
    return result;
  }
};
} // namespace
Advance particleStepper(const Scene &s, const Step &t) {
  auto defs = config(s.doc)["fields"].toObject();
  QMap<QString, std::shared_ptr<Solver>> solvers;
  int frames = t.last - t.first + 1;
  qint64 total = 0;
  for (auto id : defs.keys()) {
    check(!s.doc["objects"].toObject().contains(id), "field id already in use");
    if (defs[id].toObject()["solver"] == "gas")
      continue;
    QSet<QString> seen;
    for (auto key : defs[id].toObject()["colliders"].toArray()) {
      QString name = key.toString();
      auto body = config(s.doc)["bodies"].toObject()[name].toObject();
      check(!seen.contains(name) && !body.empty() && body["shape"] != "hull",
            "colliders require unique sphere or box bodies");
      seen.insert(name);
    }
    Solver solver(defs[id].toObject(), t);
    check(qint64(seen.size()) * solver.p.size() * frames * t.sub < 50000000,
          "collision budget");
    total += solver.p.size() * frames;
    check(total <= 550000, "particle cache limit");
    check(qint64(t.sub) * (frames - 1) * solver.iters *
                  (solver.network ? solver.links.size() : solver.p.size()) <
              80000000,
          "solver step limit");
    solvers[id] = std::make_shared<Solver>(std::move(solver));
  }
  return [solvers, t, impulses = QMap<QString, D>{},
          hits = QMap<QString, int>{}](J *row, const Contact &contact) mutable {
    for (auto id : solvers.keys()) {
      auto &solver = *solvers[id];
      auto names = solver.o["colliders"].toArray();
      if (!row) {
        solver.step(t.dt);
        for (auto name : names)
          for (int i = 0; i < solver.p.size(); ++i) {
            auto impulse = contact(name.toString(), solver.p[i], solver.v[i],
                                   solver.r, solver.mass, solver.bounce);
            if (norm2(impulse) > 0) {
              impulses[id] += impulse;
              hits[id]++;
            }
          }
      } else {
        auto map = (*row)["fields"].toObject();
        auto state = solver.snapshot();
        if (!names.empty()) {
          state["body_impulse"] = values(impulses[id]);
          state["exchanges"] = hits[id];
          impulses[id] = D{};
          hits[id] = 0;
        }
        map[id] = state;
        (*row)["fields"] = map;
      }
    }
  };
}
} // namespace dyn
