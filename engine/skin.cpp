#include "model.h"
// Bind in mesh local coordinates. Parent pivots use absolute rest positions.
static V angles(J b, float time) {
  QMap<float, V> track;
  for (auto x : b["keys"].toArray()) {
    auto k = x.toObject();
    track[num(k["frame"])] = vec(k["rotation"]);
  }
  if (track.isEmpty())
    return vec(b["rotation"]);
  auto hi = track.lowerBound(time);
  if (hi == track.end())
    return track.last();
  if (hi == track.begin())
    return hi.value();
  auto lo = hi;
  --lo;
  float f = (time - lo.key()) / (hi.key() - lo.key());
  return lo.value() * (1 - f) + hi.value() * f;
}
void Mesh::bind(J o) {
  bones = o["bones"].toArray();
  if (bones.empty())
    return;
  check(bones.size() <= 128 && qint64(points.size()) * bones.size() < 24000000,
        "rig budget");
  rest = points;
  for (int i = 0; i < bones.size(); i++) {
    auto b = bones[i].toObject();
    auto parent = b["parent"].toInt(-1);
    check(b.contains("head") && b.contains("tail") && parent >= -1 &&
              parent < i,
          "bone needs head, tail, preceding parent index");
    check((vec(b["tail"]) - vec(b["head"])).lengthSquared() > 1e-9,
          "zero length bone");
  }
  auto weights = o["weights"].toArray();
  check(weights.empty() || weights.size() == points.size(), "weight row count");
  for (int j = 0; j < points.size(); j++) {
    auto row = weights.at(j).toArray();
    check(weights.empty() || row.size() == bones.size(), "weight column count");
    float sum = 0;
    for (int i = 0; i < bones.size(); i++) {
      auto b = bones[i].toObject();
      V a = vec(b["head"]), d = vec(b["tail"]) - a, r = points[j] - a;
      float dist =
          (r - d * std::clamp(dot(d, r) / dot(d, d), 0.f, 1.f)).lengthSquared();
      float w = weights.empty() ? 1.f / ((.0001f + dist) * (.0001f + dist))
                                : num(row[i], 0, 0, 1);
      sum += w;
      influences.append(w);
    }
    check(sum > 0, "unweighted vertex");
    for (int i = 0; i < bones.size(); i++)
      influences[j * bones.size() + i] /= sum;
  }
}
void Mesh::deform(float time) {
  if (bones.empty())
    return;
  QVector<Mat> pose;
  for (auto item : bones) {
    auto b = item.toObject();
    Mat m;
    int parent = b["parent"].toInt(-1);
    if (parent >= 0)
      m = pose[parent];
    V p = vec(b["head"]), r = angles(b, time);
    m.translate(p);
    m.rotate(r.z(), 0, 0, 1);
    m.rotate(r.y(), 0, 1, 0);
    m.rotate(r.x(), 1, 0, 0);
    m.translate(-p);
    pose.append(m);
  }
  for (int j = 0; j < rest.size(); j++) {
    V p;
    for (int i = 0; i < pose.size(); i++)
      p += pose[i].map(rest[j]) * influences[j * pose.size() + i];
    points[j] = p;
  }
}
void Mesh::unwrap(QString mode) {
  if (mode.isEmpty() || points.isEmpty())
    return;
  check(mode == "xy" || mode == "xz" || mode == "yz",
        "UV plane must be xy, xz or yz");
  int x = mode == "yz", y = mode == "xy" ? 1 : 2;
  V lo = points.first(), hi = lo;
  for (auto p : points)
    for (int i = 0; i < 3; i++) {
      lo[i] = std::min(lo[i], p[i]);
      hi[i] = std::max(hi[i], p[i]);
    }
  for (auto p : points)
    uv.append({(p[x] - lo[x]) / std::max(.000001f, hi[x] - lo[x]),
               (p[y] - lo[y]) / std::max(.000001f, hi[y] - lo[y])});
}


namespace {
QVector<Mat> forwardRig(A bones, const QVector<V> &rotations) {
  QVector<Mat> matrices;
  for (int i = 0; i < bones.size(); i++) {
    J b = bones.at(i).toObject();
    int parent = b["parent"].toInt(-1);
    Mat m;
    if (parent >= 0)
      m = matrices[parent];
    V p = vec(b["head"]), r = rotations[i];
    m.translate(p);
    m.rotate(r.z(), 0, 0, 1);
    m.rotate(r.y(), 0, 1, 0);
    m.rotate(r.x(), 1, 0, 0);
    m.translate(-p);
    matrices.append(m);
  }
  return matrices;
}
} // namespace
J rigTool(const Scene &s, QString op, J args) {
  auto id = args["id"].toString();
  const Mesh *mesh = nullptr;
  for (auto &m : s.meshes)
    if (m.id == id)
      mesh = &m;
  check(mesh && !mesh->bones.empty(), "missing skeleton");
  A bones = mesh->bones;
  double u = units(args);
  float frame = num(args["frame"]);
  QVector<V> r;
  for (auto b : bones)
    r.append(angles(b.toObject(), frame));
  auto pose = forwardRig(bones, r);
  bool solve = op == "rig.solve", world = args["world"].toBool();
  int tip = args.contains("tip") ? integer(args["tip"], 0, bones.size() - 1)
                                 : bones.size() - 1;
  auto endpoint = [&](int i, QString key) {
    V p = pose[i].map(vec(bones.at(i).toObject()[key]));
    return world ? mesh->world.map(p) : p;
  };
  V target = vec(args["target"]) * u;
  auto residual = [&]() {
    return (target - endpoint(tip, "tail")).length() / u;
  };
  if (solve) {
    double tolerance = required(args, "tolerance", 0);
    QVector<int> chain;
    int root = args.contains("root") ? integer(args["root"], 0, tip) : -1;
    for (int j = tip; j >= 0; j = bones.at(j).toObject()["parent"].toInt(-1)) {
      chain.append(j);
      if (j == root)
        break;
    }
    check(root < 0 || chain.last() == root, "root must be ancestor");
    int steps = int(real(args["iterations"], 96, 1, 512));
    check(steps * chain.size() * bones.size() <= 2000000, "solver budget");
    for (int iter = 0; iter < steps && residual() > tolerance; iter++) {
      for (int j : chain)
        for (int k = 0; k < 3; k++) {
          V pivot = endpoint(j, "head"), from = endpoint(tip, "tail") - pivot,
            to = target - pivot;
          Mat basis;
          int parent = bones.at(j).toObject()["parent"].toInt(-1);
          if (parent >= 0)
            basis = pose[parent];
          if (k < 2)
            basis.rotate(r[j].z(), 0, 0, 1);
          if (k == 0)
            basis.rotate(r[j].y(), 0, 1, 0);
          V axis;
          axis[k] = 1;
          axis = basis.mapVector(axis).normalized();
          from -= axis * dot(axis, from);
          to -= axis * dot(axis, to);
          if (from.lengthSquared() < 1e-18 || to.lengthSquared() < 1e-18)
            continue;
          r[j][k] +=
              atan2(dot(axis, cross(from, to)), dot(from, to)) * 180 / M_PI;
          pose = forwardRig(bones, r);
        }
    }
    check(residual() <= tolerance, "IK did not converge, residual " +
                                       QString::number(residual(), 'g', 10) +
                                       " " + args["unit"].toString());
    for (int j : chain) {
      J b = bones.at(j).toObject();
      A keys;
      for (auto old : b["keys"].toArray())
        if (num(old.toObject()["frame"]) != frame)
          keys.append(old);
      keys.append(J{{"frame", frame}, {"rotation", arr(r[j])}});
      b["keys"] = keys;
      bones[j] = b;
    }
    return {{"bones", bones}};
  }
  A rows;
  for (int j = 0; j < bones.size(); j++) {
    V x = endpoint(j, "head"), y = endpoint(j, "tail");
    rows.append(J{{"index", j},
                  {"head", arr(x / u)},
                  {"tail", arr(y / u)},
                  {"rotation", arr(r[j])},
                  {"length", (y - x).length() / u}});
  }
  double error = 0;
  for (int i = 0; i < mesh->points.size(); i++) {
    double sum = 0;
    for (int j = 0; j < bones.size(); j++)
      sum += mesh->influences[i * bones.size() + j];
    error = std::max(error, std::abs(sum - 1));
  }
  J result{{"bones", rows},
           {"max_weight_error", error},
           {"frame", frame},
           {"unit", args["unit"]},
           {"space", world ? "world" : "local"}};
  check(!args.contains("tolerance") || args.contains("target"),
        "missing target");
  if (args.contains("target")) {
    result["residual"] = residual();
    result["tip"] = tip;
    if (args.contains("tolerance"))
      result["pass"] = residual() <= required(args, "tolerance", 0);
  }
  return result;
}
J sampleTrack(Scene &s, J a) {
  A frames = a["frames"].toArray(), samples;
  check(frames.size() >= 1 && frames.size() <= 256, "expected 1-256 frames");
  units(a);
  double maximum = 0;
  D previous{};
  for (auto x : frames) {
    check(x.isDouble(), "invalid frame");
    s.pose(num(x));
    J result = s.measure("measure.object",
                         J{{"id", a["id"]}, {"unit", a["unit"]}, {"frame", x}});
    auto pos = xyz(result["origin"]);
    if (!samples.empty())
      maximum = std::max(maximum, la::length(pos - previous));
    previous = pos;
    samples.append(J{{"frame", x},
                     {"origin", result["origin"]},
                     {"min", result["min"]},
                     {"max", result["max"]}});
  }
  return {{"samples", samples},
          {"unit", a["unit"]},
          {"maximum_step", maximum},
          {"pass",
           !a.contains("max_step") || maximum <= required(a, "max_step", 0)}};
}
