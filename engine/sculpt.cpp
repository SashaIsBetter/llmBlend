#include "model.h"

namespace {
struct Dab {
  D point;
  double pressure;
};
D reflect(D a, int bits) {
  for (int k = 0; k < 3; k++)
    if (bits & (1 << k))
      a[k] = -a[k];
  return a;
}
int symmetry(QString axes) {
  int result = 0;
  for (auto c : axes) {
    int k = QString("xyz").indexOf(c);
    check(k >= 0, "symmetry must use xyz");
    result |= 1 << k;
  }
  return result;
}
double weight(double d, QString type, const A &alpha) {
  if (d >= 1)
    return 0;
  if (!alpha.empty()) {
    double x = d * (alpha.size() - 1);
    int i = int(x);
    return real(alpha.at(i), 0, 0, 1) * (1 - x + i) +
           real(alpha.at(i + 1), 0, 0, 1) * (x - i);
  }
  if (type == "sharp")
    return (1 - d) * (1 - d);
  if (type == "linear")
    return 1 - d;
  if (type == "constant")
    return 1;
  if (type == "sphere")
    return sqrt(1 - d * d);
  return 1 - d * d * (3 - 2 * d);
}
QVector<Dab> resample(const J &b, double radius) {
  auto path = b["path"].toArray(), pressure = b["pressure"].toArray();
  check(!path.empty() && path.size() <= 2048,
        "stroke needs 1–2048 XYZ samples");
  check(!b.contains("pressure") ||
            (b["pressure"].isArray() && pressure.size() == path.size()),
        "one pressure per point");
  double spacing = real(b["spacing"], .25, .02, 4) * radius;
  QVector<Dab> result;
  for (int i = 0; i < path.size(); i++) {
    check(path.at(i).isArray(), "invalid path point");
    D p = xyz(path.at(i));
    double f = pressure.empty() ? 1 : real(pressure.at(i), 1, 0, 1);
    if (!i) {
      result.append({p, f});
      continue;
    }
    Dab start = result.last();
    D diff = p - start.point;
    double steps = ceil(la::length(diff) / spacing);
    check(steps + result.size() <= 4096, "stroke spacing budget exceeded");
    for (int j = 1; j <= int(steps); j++) {
      double t = j / steps;
      result.append({start.point + diff * t, start.pressure * (1 - t) + f * t});
    }
  }
  return result;
}
} // namespace
M sculpt(M m, const J &layer, J &report, Surface *raw) {
  double u = units(layer);
  Surface s = raw ? *raw : Surface(m, u);
  if (raw)
    for (auto &p : s.p)
      p /= u;
  auto strokes = layer["strokes"].toArray();
  check(!strokes.empty() && strokes.size() <= 256, "expected 1–256 strokes");
  double opacity = real(layer["opacity"], 1, 0, 1);
  QString axes = layer["symmetry"].toString();
  if (layer.contains("edge_length")) {
    double target = required(layer, "edge_length", 1e-10);
    int levels = int(real(layer["levels"], 2, 1, 6));
    // Refine the union of the stroke bounds once, preserving shared edges.
    D lo(INFINITY), hi(-INFINITY);
    for (auto item : strokes) {
      auto b = item.toObject();
      double r = required(b, "radius", 1e-10);
      int bits = symmetry(b["symmetry"].toString(axes));
      for (auto sample : b["path"].toArray()) {
        D p = xyz(sample);
        for (int k = 0; k < 3; k++) {
          double x = bits & (1 << k) ? std::abs(p[k]) : p[k];
          lo[k] = std::min(lo[k], (bits & (1 << k) ? -x : x) - r);
          hi[k] = std::max(hi[k], x + r);
        }
      }
    }
    check(std::isfinite(lo.x), "empty path");
    s.refine((lo + hi) * .5, la::length(hi - lo) * .5, target, levels);
  }
  auto rest = s.p;
  auto neighbors = s.neighbors();
  QVector<double> mask(s.p.size(), 0.);
  qint64 budget = 0;
  A reports;
  for (auto item : strokes) {
    auto b = item.toObject();
    for (auto k : b.keys())
      check(QStringList{"mode", "path", "radius", "pressure", "spacing",
                        "strength", "delta", "direction", "angle", "symmetry",
                        "falloff", "alpha", "front_only", "mask_mode", "faces",
                        "vertices", "detail", "texture_scale", "seed"}
                .contains(k),
            "unknown stroke parameter " + k);
    QString mode = b["mode"].toString();
    QString falloff = b["falloff"].toString("smooth");
    check(
        QStringList{"smooth", "sharp", "linear", "constant", "sphere"}.contains(
            falloff),
        "unknown falloff");
    check(QStringList{"draw", "clay", "clay_strips", "crease", "smooth",
                      "flatten", "scrape", "inflate", "pinch", "grab",
                      "snake_hook", "elastic", "blob", "pose", "layer", "mask",
                      "detail"}
              .contains(mode),
          "unknown sculpt mode " + mode);
    double radius = required(b, "radius", 1e-10),
           strength = required(b, "strength", -5, 5);
    int bits = symmetry(b["symmetry"].toString(axes));
    auto alpha = b["alpha"].toArray();
    check(alpha.empty() || (alpha.size() >= 2 && alpha.size() <= 256),
          "alpha requires 2–256 samples");
    for (auto v : alpha)
      check(v.isDouble() && v.toDouble() >= 0 && v.toDouble() <= 1,
            "alpha out of range");
    auto samples = resample(b, radius);
    D direction = safeNormal(xyz(b["direction"])), delta = xyz(b["delta"]);
    bool directional = la::length(direction) > 0;
    if (mode == "pose" || mode == "flatten" || mode == "scrape" ||
        mode == "clay_strips" || b["front_only"].toBool())
      check(directional, "brush needs direction");
    if (mode == "pose")
      required(b, "angle");
    if (mode == "grab" || mode == "snake_hook" || mode == "elastic")
      check(la::length(delta) > 0, "provide nonzero delta");
    QString maskMode = b["mask_mode"].toString("add");
    check(QStringList{"add", "subtract", "replace"}.contains(maskMode),
          "unknown mask mode");
    bool restricted = b.contains("faces") || b.contains("vertices");
    QVector<bool> selected(s.p.size(), !restricted);
    for (auto x : b["vertices"].toArray())
      selected[integer(x, 0, s.p.size() - 1)] = true;
    for (auto x : b["faces"].toArray()) {
      int f = integer(x, 0, s.t.size() / 3 - 1);
      for (int j = 0; j < 3; j++)
        selected[s.t[3 * f + j]] = true;
    }
    check(!restricted || !layer.contains("edge_length"),
          "indexed strokes require fixed topology");
    QVector<bool> touched(s.p.size(), false);
    double maxStep = 0;
    auto normals = s.normals();
    // An outside vertex cannot enter the stroke support until a dab moves it.
    D lo(INFINITY), hi(-INFINITY);
    for (auto sample : samples)
      for (int k = 0; k < 3; k++) {
        double x = sample.point[k];
        lo[k] = std::min(lo[k], x - radius);
        hi[k] = std::max(hi[k], x + radius);
      }
    QVector<int> candidates;
    for (int i = 0; i < s.p.size(); i++)
      if (selected[i]) {
        bool inside = true;
        for (int k = 0; k < 3; k++) {
          double x = s.p[i][k];
          if ((x < lo[k] || x > hi[k]) &&
              (!(bits & (1 << k)) || -x < lo[k] || -x > hi[k]))
            inside = false;
        }
        if (inside)
          candidates.append(i);
      }
    qint64 startBudget = budget;
    QVector<std::pair<int, D>> moves;
    D previous = samples.first().point;
    for (auto dab : samples) {
      const auto &before = s.p;
      moves.clear();
      for (int flip = 0; flip < 8; flip++) {
        if ((flip & bits) != flip)
          continue;
        D center = reflect(dab.point, flip), dir = reflect(direction, flip);
        bool duplicate = false;
        for (int k = 0; k < 3; k++)
          if ((flip & (1 << k)) && center[k] == 0)
            duplicate = true;
        if (duplicate)
          continue;
        budget += candidates.size();
        check(budget <= 250000000, "stroke evaluation budget exceeded");
        D tangent = reflect(dab.point - previous, flip);
        tangent -= dir * la::dot(tangent, dir);
        tangent = safeNormal(tangent);
        if (la::length(tangent) == 0)
          tangent = safeNormal(
              la::cross(dir, std::abs(dir.z) < .9 ? D(0, 0, 1) : D(0, 1, 0)));
        for (int i : candidates) {
          D p = before[i], x = p - center, n = normals[i];
          double d = la::length(x) / radius;
          if (d >= 1)
            continue;
          if (b["front_only"].toBool() && la::dot(n, dir) <= 0)
            continue;
          if (mode == "clay_strips")
            d = std::max(d, std::abs(la::dot(x, la::cross(dir, tangent))) *
                                2.5 / radius);
          double w = weight(d, falloff, alpha) * dab.pressure;
          if (w <= 0)
            continue;
          if (mode == "mask") {
            double value = std::clamp(w * strength, 0., 1.);
            mask[i] = maskMode == "replace"    ? value
                      : maskMode == "subtract" ? std::max(0., mask[i] - value)
                                               : std::max(mask[i], value);
            touched[i] = true;
            continue;
          }
          w *= 1 - mask[i];
          if (!w)
            continue;
          D normal = directional ? dir : n, move{};
          double depth = la::dot(x, normal);
          D lateral = x - normal * depth;
          if (mode == "draw")
            move = normal * radius;
          else if (mode == "inflate")
            move = n * radius;
          else if (mode == "pinch")
            move = -lateral;
          else if (mode == "crease")
            move = -lateral * .7 - normal * (radius * .35 * (1 - d));
          else if (mode == "blob")
            move = n * radius + lateral * .5;
          else if (mode == "flatten")
            move = -normal * depth;
          else if (mode == "scrape")
            move = -normal * std::max(0., depth);
          else if (mode == "smooth") {
            D mean{};
            for (auto j : neighbors[i])
              mean += before[j];
            if (!neighbors[i].empty())
              move = mean / double(neighbors[i].size()) - p;
          } else if (mode == "grab")
            move = reflect(delta, flip);
          else if (mode == "snake_hook")
            move = reflect(delta, flip) * (1 - d * d) + n * (radius * .12);
          else if (mode == "elastic")
            move = reflect(delta, flip) / (1 + 4 * d * d);
          else if (mode == "detail")
            move = n * (radius *
                        noise3(p / real(b["texture_scale"], radius * .1, 1e-12),
                               b["seed"].toInt(), 3));
          else if (mode == "pose") {
            double a = required(b, "angle") * M_PI / 180. * strength * w;
            if (flip == 1 || flip == 2 || flip == 4 || flip == 7)
              a = -a;
            move = x * (cos(a) - 1) + la::cross(dir, x) * sin(a) +
                   dir * depth * (1 - cos(a));
          } else if (mode == "layer")
            move = normal * (radius * strength - la::dot(p - rest[i], normal));
          else {
            double h = strength * radius - depth;
            move = normal * (strength > 0 ? std::max(0., h) : std::min(0., h));
          }
          if (mode != "pose")
            move *= w * ((mode == "clay" || mode == "clay_strips" ||
                          mode == "layer")
                             ? 1.
                             : strength);
          if (la::length(move) > 0) {
            moves.append(std::make_pair(i, move));
            touched[i] = true;
            maxStep = std::max(maxStep, la::length(move));
          }
        }
      }
      for (const auto &entry : moves)
        s.p[entry.first] += entry.second;
      previous = dab.point;
    }
    int touchedCount = int(std::count(touched.begin(), touched.end(), true));
    if (layer["require_effect"].toBool(false))
      check(touchedCount > 0, "stroke missed mesh or was fully masked");
    reports.append(J{{"mode", mode},
                     {"dabs", int(samples.size())},
                     {"touched", touchedCount},
                     {"candidates", int(candidates.size())},
                     {"distance_tests", budget - startBudget},
                     {"max_step", maxStep}});
  }
  int moved = 0, masked = 0, flipped = 0;
  double maximum = 0, square = 0;
  for (int i = 0; i < s.p.size(); i++) {
    D shift = (s.p[i] - rest[i]) * opacity;
    s.p[i] = rest[i] + shift;
    double l = la::length(shift);
    if (l > maximum) {
      maximum = l;
      report["witness"] = J{{"layer_vertex", i},
                            {"before", values(rest[i])},
                            {"after", values(s.p[i])},
                            {"delta", values(shift)}};
    }
    square += l * l;
    moved += l > 0;
    masked += mask[i] > 0;
  }
  for (int i = 0; i < s.t.size(); i += 3) {
    auto a = s.t[i], b = s.t[i + 1], c = s.t[i + 2];
    if (la::dot(la::cross(rest[b] - rest[a], rest[c] - rest[a]),
                s.normal(i / 3)) <= 0)
      flipped++;
  }
  report["unit"] = layer["unit"].toString("m");
  report["strokes"] = reports;
  report["moved"] = moved;
  report["layer_vertices"] = int(s.p.size());
  report["masked"] = masked;
  report["max_displacement"] = maximum;
  report["rms_displacement"] = sqrt(square / s.p.size());
  report["normal_reversals"] = flipped;
  check(!layer["reject_flips"].toBool(true) || !flipped,
        "sculpt reversed face normals; reduce strength or refine");
  if (layer.contains("max_displacement"))
    check(maximum <= required(layer, "max_displacement", 0),
          "sculpt displacement exceeded limit");
  if (layer["require_effect"].toBool())
    check(moved > 0, "layer produced no displacement");
  if (raw) {
    for (auto &p : s.p)
      p *= u;
    *raw = s;
    return M();
  }
  return s.build(u);
}
