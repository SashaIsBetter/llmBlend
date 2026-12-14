#include "dynamics.h"
namespace dyn {
void gas(const Scene &, const Step &, QVector<J> &);
namespace {
J extract(const J &bake, J args) {
  auto data = field(frame(bake, args["frame"].toInt()), args["id"].toString());
  auto surf = surface(data, args);
  A v, f;
  for (auto x : surf.p)
    v.append(values(x));
  for (int i = 0; i < surf.t.size(); i += 3)
    f.append(A{int(surf.t[i]), int(surf.t[i + 1]), int(surf.t[i + 2])});
  J result{{"kind", "mesh"}, {"vertices", v}, {"faces", f}};
  if (args.contains("material"))
    result["material"] = args["material"];
  return result;
}
J report(const J &bake, J args) {
  int first = bake["start"].toInt(), last = bake["end"].toInt();
  A rows;
  auto requirements = args["checks"].toArray();
  check(!requirements.empty() && requirements.size() <= 256,
        "supply 1-256 checks");
  int begin = whole(args, "start", first, first, last),
      end = whole(args, "end", last, begin, last);
  bool passed = true;
  for (auto x : requirements) {
    const auto req = x.toObject();
    auto metric = req["metric"].toString();
    auto name = req["id"].toString();
    QString test = req["comparison"].toString("equal");
    check(test == "equal" || test == "min" || test == "max",
          "expected equal, min or max");
    double value = required(req, "value", -1e30, 1e30),
           tol = required(req, "tolerance", 0, 1e30);
    double largest = -INFINITY;
    int worst = -1;
    double actual = 0;
    int lo = whole(req, "frame", begin, begin, end),
        hi = req.contains("frame") ? lo : end;
    for (int i = lo; i <= hi; i++) {
      J row = frame(bake, i);
      if (!name.isEmpty()) {
        J item;
        for (auto k : {"bodies", "fields", "springs"}) {
          auto map = row[k].toObject();
          if (map.contains(name)) {
            check(item.empty(), "ambiguous id");
            item = map[name].toObject();
          }
        }
        check(!item.empty(), "unknown simulated id " + name);
        row = item;
      }
      auto parts = metric.split('.');
      check(parts.size() <= 2, "invalid metric");
      QJsonValue reading = row.value(parts.first());
      if (parts.size() == 2) {
        int axis = QString("xyz").indexOf(parts.last());
        check(parts.last().size() == 1 && axis >= 0, "axis");
        reading = reading.toArray().at(axis);
      }
      check(reading.isDouble() || reading.isBool(),
            "missing numeric metric " + metric);
      double v =
          reading.isBool() ? double(reading.toBool()) : reading.toDouble();
      double loss = test == "min"   ? value - v
                    : test == "max" ? v - value
                                    : abs(v - value);
      if (loss > largest) {
        largest = loss;
        worst = i;
        actual = v;
      }
    }
    passed &= largest <= tol;
    rows.append(J{{"id", name},
                  {"metric", metric},
                  {"pass", largest <= tol},
                  {"actual", actual},
                  {"error", actual - value},
                  {"worst_frame", worst},
                  {"frames", hi - lo + 1},
                  {"value", value},
                  {"tolerance", tol},
                  {"comparison", test}});
  }
  return {{"pass", passed}, {"checks", rows}, {"sha256", bake["sha256"]}};
}
} // namespace
J run(Scene &s, QString op, J args) {
  const J cfg = config(s.doc);
  if (op == "simulation.bake") {
    QElapsedTimer clock;
    clock.start();
    Step t(cfg, args);
    int count = t.last - t.first + 1;
    check(!cfg["bodies"].toObject().empty() ||
              !cfg["fields"].toObject().empty(),
          "no bodies or fields");
    check(count * (cfg["bodies"].toObject().size() +
                   cfg["springs"].toObject().size()) <=
              70000,
          "cache budget exceeded");
    QVector<J> frames(count);
    rigid(s, t, frames);
    gas(s, t, frames);
    A series;
    for (int i = 0; i < count; i++) {
      auto f = frames.at(i);
      f["frame"] = t.first + i;
      f["seconds"] = double(i) / t.fps;
      series.append(f);
    }
    auto hash = digest({{"frames", series}});
    return {{"version", 1},
            {"binding", binding(s.doc)},
            {"sha256", hash},
            {"start", t.first},
            {"end", t.last},
            {"fps", t.fps},
            {"dt", t.dt},
            {"substeps", t.sub},
            {"elapsed_ms", clock.nsecsElapsed() * 1e-6},
            {"frames", series}};
  }
  J bake = cache(s.doc);
  if (op == "simulation.inspect") {
    J result{{"configuration", cfg},
             {"baked", !bake.empty()},
             {"units", "m, kg, s, rad"}};
    if (bake.empty())
      return result;
    auto row = frame(bake, args["frame"].toInt(bake["start"].toInt()));
    bake.remove("frames");
    result["cache"] = bake;
    QString id = args["id"].toString();
    auto fields = row["fields"].toObject();
    for (auto key : fields.keys()) {
      J entry = fields[key].toObject();
      if (id == key && entry["gas"].toBool()) {
        auto state = gasData(entry);
        int start = whole(args, "start", 0, 0, state.size() / 4),
            limit = whole(args, "count", 64, 1, 2048);
        A cells;
        for (int i = start; i < std::min(int(state.size() / 4), start + limit);
             i++)
          cells.append(J{{"index", i},
                         {"smoke", state[4 * i]},
                         {"heat", state[4 * i + 1]},
                         {"fuel", state[4 * i + 2]},
                         {"rise_speed", state[4 * i + 3]}});
        entry["cells"] = cells;
      } else if (id == key) {
        auto p = unpack(entry), v = unpack(entry, 1);
        int start = whole(args, "start", 0, 0, p.size()),
            limit = whole(args, "count", 64, 1, 2048);
        A page;
        for (int j = start; j < p.size() && j < start + limit; j++)
          page.append(J{{"index", j},
                        {"position", values(p[j])},
                        {"velocity", values(v[j])}});
        entry["particles"] = page;
      }
      entry.remove("data");
      fields[key] = entry;
    }
    row["fields"] = fields;
    if (!id.isEmpty()) {
      for (auto key : {"bodies", "fields", "springs"})
        if (row[key].toObject().contains(id))
          result["item"] = row[key].toObject()[id];
      check(result.contains("item"), "unknown simulated id");
    }
    result["state"] = row;
    return result;
  }
  check(!bake.empty(), "bake simulation first");
  if (op == "simulation.verify")
    return report(bake, args);
  if (op == "fluid.surface")
    return extract(bake, args);
  throw std::runtime_error("unknown simulation operation");
}
} // namespace dyn
