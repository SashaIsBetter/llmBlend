#include "model.h"
#include <manifold/manifold.h>
namespace {
using Solid = manifold::Manifold;
double unit(QString name) {
  static const QMap<QString, double> factors{{"um", 1e-6},  {"mm", .001},
                                             {"cm", .01},   {"m", 1.},
                                             {"in", .0254}, {"ft", .3048}};
  check(factors.contains(name), "unit required: um, mm, cm, m, in, ft");
  return factors[name];
}
struct Bounds {
  D low{INFINITY, INFINITY, INFINITY}, high = -low;
  void add(D p) {
    for (int k = 0; k < 3; k++) {
      check(std::isfinite(p[k]), "non-finite vertex");
      low[k] = std::min(low[k], p[k]);
      high[k] = std::max(high[k], p[k]);
    }
  }
  D size() const { return high - low; }
  D center() const { return (high + low) * .5; }
  J report(double u) const {
    return {{"min", values(low / u)},
            {"max", values(high / u)},
            {"size", values(size() / u)},
            {"center", values(center() / u)}};
  }
};
struct Shape {
  const Mesh &m;
  Bounds world, local;
  Shape(const Mesh &mesh) : m(mesh) {
    check(!m.coordinates.empty(), "empty geometry");
    for (int i = 0; i < m.coordinates.size(); i++) {
      world.add(m.point(i));
      local.add(m.local(i));
    }
  }
  D anchor(QString key) const {
    if (key == "origin")
      return mapped(m.transform, D{});
    if (key == "center")
      return world.center();
    if (key.startsWith("vertex:")) {
      bool ok = false;
      int i = key.mid(7).toInt(&ok);
      check(ok && i >= 0 && i < m.coordinates.size(), "invalid vertex index");
      return m.point(i);
    }
    check(
        key.size() == 3,
        "anchor must be origin, center, vertex:N or three characters from -0+");
    D p = world.center();
    for (int i = 0; i < 3; i++) {
      if (key[i] == '+')
        p[i] = world.high[i];
      else if (key[i] == '-')
        p[i] = world.low[i];
      else
        check(key[i] == '0', "invalid bounds anchor");
    }
    return p;
  }
  J report(double u) const {
    J out = world.report(u);
    out["id"] = m.id;
    out["local_size"] = values(local.size() / u);
    out["origin"] = values(mapped(m.transform, D{}) / u);
    out["hidden"] = m.indices.isEmpty();
    out["vertices"] = int(m.coordinates.size());
    out["triangles"] = int(m.triangles.size() / 3);
    out["precision"] =
        m.bones.empty() ? "float64" : "float32 skinning, float64 transform";
    double area = 0, volume = 0;
    D reference = world.center();
    for (int i = 0; i < m.triangles.size(); i += 3) {
      auto at = [&](int j) { return m.point(m.triangles[i + j]) - reference; };
      D a = at(0), b = at(1), c = at(2);
      auto n = la::cross(b - a, c - a);
      area += la::length(n) * .5;
      volume += la::dot(a, n) / 6.;
    }
    out["area"] = area / (u * u);
    out["volume"] = std::abs(volume) / (u * u * u);
    return out;
  }
  Solid solid(D offset, double scale) const {
    manifold::MeshGL64 g;
    for (int i = 0; i < m.coordinates.size(); i++) {
      D p = (m.point(i) - offset) / scale;
      g.vertProperties.insert(g.vertProperties.end(), {p.x, p.y, p.z});
    }
    g.triVerts.assign(m.triangles.begin(), m.triangles.end());
    if (la::determinant(m.transform) < 0)
      for (size_t i = 0; i < g.triVerts.size(); i += 3)
        std::swap(g.triVerts[i], g.triVerts[i + 1]);
    Solid result(g);
    check(result.Status() == Solid::Error::NoError && result.Volume() > 0,
          "invalid posed solid " + m.id);
    return result;
  }
};
const Mesh &findMesh(const Scene &s, QString id) {
  for (const auto &m : s.meshes)
    if (m.id == id)
      return m;
  throw std::runtime_error(("unknown object " + id).toStdString());
}
J pairInfo(const Shape &a, const Shape &b, const J &args, double u,
           bool surfaces) {
  D p = a.anchor(args["anchor"].toString("center")),
    q = b.anchor(args["other_anchor"].toString("center"));
  J result{{"from", values(p / u)},
           {"to", values(q / u)},
           {"delta", values((q - p) / u)},
           {"distance", la::length(q - p) / u}};
  if (surfaces) {
    check(&a.m != &b.m, "surface clearance requires distinct objects");
    auto x = a.solid(p, u), y = b.solid(p, u);
    auto common = x ^ y;
    check(common.Status() == Solid::Error::NoError, "intersection failed");
    double overlap = std::max(0., common.Volume());
    double limit = (la::length(a.world.center() - b.world.center()) +
                    la::length(a.world.size()) + la::length(b.world.size())) /
                   u;
    double gap = 0;
    if (overlap == 0) {
      // MinGap clamps to its search radius. Widen only when that cap is
      // reached.
      D sep{};
      for (int k = 0; k < 3; k++)
        sep[k] = std::max({0., a.world.low[k] - b.world.high[k],
                           b.world.low[k] - a.world.high[k]});
      double radius = std::min(limit, la::length(sep) / u + limit / 4096.);
      for (;;) {
        gap = x.MinGap(y, radius);
        if (gap < radius * (1. - 1e-12) || radius == limit)
          break;
        radius = std::min(limit, 4 * radius);
      }
    }
    check(std::isfinite(gap) && gap >= 0 && gap < limit,
          "unable to resolve clearance");
    result["gap"] = gap;
    result["overlap_volume"] = overlap;
    result["relation"] = overlap > 0 ? "intersecting"
                         : gap == 0  ? "touching"
                                     : "separated";
  }
  return result;
}
} // namespace
J Scene::measure(QString op, J args) const {
  QString units = args.value("unit").toString();
  double u = unit(units);
  J out{{"unit", units}, {"frame", args.value("frame").toDouble()}};
  if (op == "precision.frame") {
    Bounds bounds;
    bool any = false;
    auto id = args.value("id").toString();
    for (auto &m : meshes)
      if ((id.isEmpty() && !m.indices.empty()) || id == m.id) {
        Shape s(m);
        bounds.add(s.world.low);
        bounds.add(s.world.high);
        any = true;
      }
    check(any, "no objects to frame");
    D d = xyz(args.value("direction"), {1, -1, 1});
    check(std::hypot(d.x, d.y) > 0, "view direction parallel to Z");
    double fov = real(args.value("fov"), 38, 3, 150),
           aspect = real(args.value("aspect"), 1, .01, 100);
    double angle =
        atan(tan(manifold::radians(fov) * .5) * std::min(1., aspect));
    double distance = la::length(bounds.size()) * .5 *
                      real(args.value("margin"), 1.1, 1, 100) / sin(angle);
    return {{"target", values(bounds.center())},
            {"eye", values(bounds.center() + la::normalize(d) * distance)},
            {"fov", fov}};
  }
  if (op == "measure.interference") {
    double threshold = real(args.value("clearance"), 0, 0);
    std::vector<Shape> candidates;
    QSet<QString> ids;
    for (auto id : args.value("ids").toArray()) {
      check(id.isString() && !ids.contains(id.toString()),
            "invalid or duplicate id");
      ids.insert(id.toString());
    }
    for (const auto &m : meshes)
      if (ids.empty() ? !m.indices.empty() : ids.contains(m.id))
        candidates.emplace_back(m);
    check(ids.empty() || ids.size() == candidates.size(), "unknown id");
    check(candidates.size() >= 2 && candidates.size() <= 128,
          "choose 2–128 objects");
    int narrow = 0;
    A violations;
    int count = int(candidates.size());
    for (int i = 0; i < count; i++)
      for (int j = i + 1; j < count; j++) {
        auto &a = candidates[i], &b = candidates[j];
        D sep{};
        for (int k = 0; k < 3; k++)
          sep[k] = std::max({0., a.world.low[k] - b.world.high[k],
                             b.world.low[k] - a.world.high[k]});
        if (la::length(sep) / u > threshold)
          continue;
        check(++narrow <= 512,
              "more than 512 nearby pairs, select smaller groups");
        auto pair = pairInfo(a, b, J{}, u, true);
        if (pair["overlap_volume"].toDouble() > 0 ||
            pair["gap"].toDouble() < threshold) {
          violations.append(J{{"id", a.m.id},
                              {"other", b.m.id},
                              {"overlap_volume", pair["overlap_volume"]},
                              {"gap", pair["gap"]}});
        }
      }
    out["pairs"] = count * (count - 1) / 2;
    out["surface_tests"] = narrow;
    out["violations"] = violations;
    out["pass"] = violations.empty();
    out["clearance"] = threshold;
    return out;
  }
  if (op == "measure.scene") {
    Bounds all;
    J objects;
    QStringList ids;
    for (auto key : args.value("ids").toArray()) {
      check(key.isString() && !ids.contains(key.toString()),
            "invalid or duplicate id");
      ids.append(key.toString());
    }
    for (const auto &m : meshes) {
      if (!ids.empty()
              ? !ids.contains(m.id)
              : m.indices.empty() && !args.value("include_hidden").toBool())
        continue;
      Shape shape(m);
      all.add(shape.world.low);
      all.add(shape.world.high);
      objects[m.id] = shape.report(u);
    }
    check(ids.empty() || ids.size() == objects.size(), "unknown object in ids");
    out["objects"] = objects;
    if (!objects.empty())
      out["bounds"] = all.report(u);
    return out;
  }
  if (op == "measure.section") {
    Shape a(findMesh(*this, args.value("id").toString()));
    QString axis = args.value("axis").toString();
    check(QStringList{"x", "y", "z"}.contains(axis), "axis must be x, y or z");
    int k = QString("xyz").indexOf(axis);
    D ref = a.world.center();
    auto solid = a.solid(ref, u);
    if (k == 0)
      solid = solid.Rotate(0, -90, 0);
    if (k == 1)
      solid = solid.Rotate(90, 0, 0);
    const double offset = args.value("at").toDouble();
    auto loops = solid.Slice(offset - ref[k] / u);
    A contours;
    double net = 0;
    int holes = 0;
    for (const auto &loop : loops) {
      if (loop.size() < 3)
        continue;
      double signedArea = 0, perimeter = 0;
      Bounds bounds;
      auto position = [&](manifold::vec2 xy) {
        D p = ref / u;
        p[k] = offset;
        if (k == 0) {
          p.z -= xy.x;
          p.y += xy.y;
        }
        if (k == 1) {
          p.x += xy.x;
          p.z -= xy.y;
        }
        if (k == 2) {
          p.x += xy.x;
          p.y += xy.y;
        }
        return p;
      };
      for (int i = 0; i < loop.size(); i++) {
        auto p = loop[i], q = loop[(i + 1) % loop.size()];
        bounds.add(position(p));
        signedArea += (p.x * q.y - p.y * q.x) / 2;
        perimeter += la::length(q - p);
      }
      auto contour = bounds.report(1);
      contour["perimeter"] = perimeter;
      contour["area"] = std::abs(signedArea);
      contour["hole"] = signedArea < 0;
      if (signedArea < 0)
        holes++;
      net += signedArea;
      contours.append(contour);
    }
    out["at"] = offset;
    out["axis"] = axis;
    out["contours"] = contours;
    out["area"] = net;
    out["holes"] = holes;
    return out;
  }
  if (op == "measure.probe") {
    const Mesh &m = findMesh(*this, args.value("id").toString());
    D p = xyz(args["start"]) * u, q = xyz(args["end"]) * u, dir = q - p;
    double length = la::length(dir);
    check(length > 0, "zero length probe");
    dir /= length;
    struct Hit {
      double distance;
      int face;
      D normal;
    };
    std::vector<Hit> hits;
    int sign = la::determinant(m.transform) < 0 ? -1 : 1;
    for (int i = 0; i < m.triangles.size(); i += 3) {
      D a = m.point(m.triangles[i]), e = m.point(m.triangles[i + 1]) - a,
        f = m.point(m.triangles[i + 2]) - a;
      D h = la::cross(dir, f), n = la::cross(e, f);
      double det = la::dot(e, h);
      if (std::abs(det) <= la::length(n) * 1e-13)
        continue;
      double x = la::dot(p - a, h) / det;
      D j = la::cross(p - a, e);
      double y = la::dot(dir, j) / det, t = la::dot(f, j) / det;
      if (x < -1e-11 || y < -1e-11 || x + y > 1 + 1e-11 || t < 0 || t > length)
        continue;
      hits.push_back({t, i / 3, la::normalize(n) * double(sign)});
    }
    std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) {
      return a.distance < b.distance;
    });
    A crossings, spans;
    double last = -1, enter = -1;
    bool ambiguous = false;
    for (auto hit : hits) {
      bool inward = la::dot(hit.normal, dir) < 0;
      if (last >= 0 && std::abs(last - hit.distance) <= length * 1e-11) {
        if (inward != crossings.last().toObject()["entering"].toBool())
          ambiguous = true;
        continue;
      }
      last = hit.distance;
      crossings.append(J{{"position", values((p + dir * last) / u)},
                         {"distance", last / u},
                         {"normal", values(hit.normal)},
                         {"entering", inward},
                         {"triangle", hit.face}});
      if (inward) {
        if (enter >= 0)
          ambiguous = true;
        enter = last;
      } else if (enter >= 0) {
        spans.append((last - enter) / u);
        enter = -1;
      } else
        ambiguous = true;
      check(crossings.size() <= 2048, "probe limit exceeded");
    }
    out["hits"] = crossings;
    out["complete_spans"] = !ambiguous && enter < 0 && !crossings.empty();
    if (out["complete_spans"].toBool())
      out["thicknesses"] = spans;
    return out;
  }
  if (op == "measure.verify") {
    A checks = args.value("checks").toArray(), results;
    bool pass = true;
    QMap<QString, J> topology;
    QMap<QPair<QString, QString>, J> clearances;
    check(!checks.empty() && checks.size() <= 256,
          "provide 1 to 256 dimension checks");
    for (auto item : checks) {
      auto c = item.toObject();
      for (auto key : c.keys())
        check(QStringList{"id", "other", "metric", "value", "tolerance",
                          "anchor", "other_anchor", "comparison", "axis", "at"}
                  .contains(key),
              "unknown check field " + key);
      QString metric = c.value("metric").toString(),
              base = metric.section('.', 0, 0);
      bool pair =
          QStringList{"distance", "delta", "gap", "overlap_volume"}.contains(
              base);
      check(c.value("value").isDouble() && c.value("tolerance").isDouble() &&
                c.value("tolerance").toDouble() >= 0,
            "checks require numeric value and nonnegative tolerance");
      check(pair == c.contains("other"),
            "pair checks require other, object checks omit it");
      for (auto key : {"anchor", "other_anchor"})
        if (c.contains(key))
          check((base == "delta" || base == "distance") &&
                    c.value(key).isString(),
                "anchors only apply to distance and delta");
      Shape x(findMesh(*this, c.value("id").toString()));
      J report;
      if (pair) {
        auto key = qMakePair(x.m.id, c.value("other").toString());
        bool surfaces = base == "gap" || base == "overlap_volume";
        if (surfaces && clearances.contains(key))
          report = clearances[key];
        else {
          report =
              pairInfo(x, Shape(findMesh(*this, key.second)), c, u, surfaces);
          if (surfaces)
            clearances[key] = report;
        }
      } else
        report = x.report(u);
      bool topo = QStringList{"triangles",         "vertices",
                              "components",        "genus",
                              "degenerate_faces",  "boundary_edges",
                              "nonmanifold_edges", "inconsistent_edges",
                              "min_edge",          "max_edge",
                              "min_face_area",     "max_aspect"}
                      .contains(base);
      if (topo) {
        if (!topology.contains(x.m.id))
          topology[x.m.id] =
              inspectModel(*this, "geometry.topology",
                           {{"id", x.m.id}, {"world", true}, {"unit", units}});
        report = topology[x.m.id];
      }
      bool section =
          base == "holes" || base == "section_area" || base == "bore_size";
      if (section) {
        check(c.value("at").isDouble() && c.value("axis").isString(),
              "section checks need axis and at");
        J slice = measure("measure.section", {{"unit", units},
                                              {"id", c.value("id")},
                                              {"at", c.value("at")},
                                              {"axis", c.value("axis")}});
        check(!slice.value("contours").toArray().isEmpty(),
              "section outside mesh");
        report["holes"] = slice["holes"];
        report["section_area"] = slice["area"];
        if (base == "bore_size") {
          check(slice.value("holes").toInt() == 1,
                "bore_size requires exactly one hole in this section");
          for (auto loop : slice.value("contours").toArray())
            if (loop.toObject()["hole"].toBool())
              report["bore_size"] = loop.toObject()["size"];
        }
      } else
        check(!c.contains("axis") && !c.contains("at"),
              "axis/at require a section metric");
      QJsonValue actual = report.value(base);
      if (actual.isArray()) {
        int axis = QStringList{"x", "y", "z"}.indexOf(metric.section('.', 1));
        check(axis >= 0 && QStringList{"min", "max", "center", "origin", "size",
                                       "local_size", "delta", "bore_size"}
                               .contains(base),
              "expected axis metric like size.x");
        actual = actual.toArray().at(axis);
      } else if (topo)
        check(metric == base, "invalid topology metric");
      else
        check(metric == base &&
                  QStringList{"gap", "overlap_volume", "area", "volume",
                              "distance", "holes", "section_area"}
                      .contains(base),
              "unknown metric " + metric);
      check(actual.isDouble() && std::isfinite(actual.toDouble()),
            "unresolved metric");
      double err = actual.toDouble() - c["value"].toDouble(),
             tol = c["tolerance"].toDouble();
      check(!c.contains("comparison") || c.value("comparison").isString(),
            "invalid comparison");
      auto comparison = c.value("comparison").toString("equal");
      check(comparison == "equal" || comparison == "min" || comparison == "max",
            "comparison must be equal, min or max");
      bool ok = comparison == "min"   ? err >= -tol
                : comparison == "max" ? err <= tol
                                      : std::abs(err) <= tol;
      c["actual"] = actual;
      c["error"] = err;
      c["pass"] = ok;
      pass &= ok;
      results.append(c);
    }
    out["pass"] = pass;
    out["checks"] = results;
    return out;
  }
  auto id = args.value("id").toString();
  Shape a(findMesh(*this, id));
  J o = doc["objects"].toObject()[id].toObject();
  if (op == "measure.object") {
    auto report = a.report(u);
    report["specification"] = o.value("specification").toObject();
    for (auto key : report.keys())
      out[key] = report[key];
    if (args.contains("direction")) {
      D n = xyz(args["direction"]);
      check(la::length(n) > 0, "direction must be nonzero");
      n = la::normalize(n);
      double lo = INFINITY, hi = -INFINITY;
      for (int i = 0; i < a.m.coordinates.size(); i++) {
        double t = la::dot(n, a.m.point(i)) / u;
        lo = std::min(t, lo);
        hi = std::max(t, hi);
      }
      out["projection"] = J{{"direction", values(n)},
                            {"min", lo},
                            {"max", hi},
                            {"span", hi - lo}};
    }
    return out;
  }
  if (op == "measure.pair") {
    Shape b(findMesh(*this, args.value("other").toString()));
    auto r = pairInfo(a, b, args, u, args.value("surfaces").toBool(true));
    for (auto k : r.keys())
      out[k] = r[k];
    return out;
  }
  if (op == "precision.fit") {
    for (auto key : o["keys"].toArray())
      check(!key.toObject().contains("scale"), "scale is animated");
    D target = xyz(args["size"]) * u, scale = xyz(o["scale"], {1, 1, 1});
    for (int i = 0; i < 3; i++) {
      check(target[i] > 0 && a.local.size()[i] > 0, "positive sizes required");
      scale[i] = std::copysign(target[i] / a.local.size()[i], scale[i]);
    }
    return {{"scale", values(scale)}};
  }
  check(op == "precision.align", "unsupported measurement");
  check(!o.contains("gravity"), "position controlled by gravity");
  for (auto key : o["keys"].toArray())
    check(!key.toObject().contains("position"), "position is animated");
  auto other = args.value("other").toString();
  check(other != id, "cannot align object to itself");
  auto objects = doc["objects"].toObject();
  for (QString key = other; !key.isEmpty();
       key = objects[key].toObject().value("parent").toString())
    check(key != id, "target inherits this transform");
  D target = Shape(findMesh(*this, other))
                 .anchor(args.value("other_anchor").toString("center"));
  D change = target + xyz(args.value("offset")) * u -
             a.anchor(args.value("anchor").toString("center"));
  auto axes = args.value("axes").toString("xyz");
  check(!axes.isEmpty(), "choose axes");
  for (auto c : axes)
    check(QString("xyz").contains(c), "axes must be a subset of xyz");
  for (int i = 0; i < 3; i++)
    if (!axes.contains(QString("xyz")[i]))
      change[i] = 0;
  auto parent = o["parent"].toString();
  if (!parent.isEmpty())
    change = mapped(la::inverse(findMesh(*this, parent).transform), change, 0);
  return {{"position", values(xyz(o["position"]) + change)}};
}
