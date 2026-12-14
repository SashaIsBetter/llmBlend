#include "model.h"
#include <map>
#include <set>
namespace {
double hash3(int x, int y, int z, unsigned seed) {
  unsigned h = seed ^ unsigned(x) * 0x8da6b343u ^ unsigned(y) * 0xd8163841u ^
               unsigned(z) * 0xcb1ab31fu;
  h ^= h >> 16;
  h *= 0x7feb352du;
  h ^= h >> 15;
  h *= 0x846ca68bu;
  h ^= h >> 16;
  return h / 2147483648. - 1.;
}
D rotated(D x, D axis, double angle) {
  return x * std::cos(angle) + la::cross(axis, x) * std::sin(angle) +
         axis * (la::dot(axis, x) * (1 - std::cos(angle)));
}
D axisOf(const J &o) {
  D n = safeNormal(xyz(o["axis"], {0, 0, 1}));
  check(la::length(n) > 0, "nonzero axis required");
  return n;
}
M loft(const J &o, bool sweep) {
  Surface s;
  int sides = 0, rows = 0;
  if (sweep) {
    auto points = o["points"].toArray();
    auto radii = o["radii"].toArray();
    rows = points.size();
    sides = integer(o.value("segments").isUndefined() ? QJsonValue(32)
                                                      : o["segments"],
                    3, 512);
    check(rows >= 2 && rows <= 4096 && rows * sides < 800000, "sweep size");
    check(radii.empty() || radii.size() == rows, "one radius per path point");
    QVector<D> path;
    for (auto x : points) {
      check(x.isArray(), "path vector required");
      path.append(xyz(x));
    }
    D last{}, right{};
    for (int j = 0; j < rows; j++) {
      D a = j > 0 ? safeNormal(path[j] - path[j - 1]) : D{},
        b = j + 1 < rows ? safeNormal(path[j + 1] - path[j]) : D{};
      check((!j || la::length(a) > 0) && (j == rows - 1 || la::length(b) > 0),
            "repeated path point");
      D tangent = safeNormal(a + b);
      check(la::length(tangent) > 0, "path reverses direction");
      if (!j)
        right = safeNormal(la::cross(
            std::abs(tangent.z) < .9 ? D(0, 0, 1) : D(0, 1, 0), tangent));
      else {
        D axis = la::cross(last, tangent);
        double c = la::dot(last, tangent);
        check(c > -.999999, "sweep reversal");
        if (la::length(axis) > 1e-12)
          right = rotated(right, safeNormal(axis), atan2(la::length(axis), c));
      }
      last = tangent;
      D up = la::cross(tangent, right);
      double r = radii.empty() ? required(o, "radius", 1e-10)
                               : real(radii[j], 0, 1e-10);
      check(r > 0, "positive radius required");
      for (int i = 0; i < sides; i++) {
        double t = 2 * M_PI * i / sides +
                   real(o["twist"]) * M_PI / 180 * j / (rows - 1);
        s.p.append(path[j] + r * (right * cos(t) + up * sin(t)));
      }
    }
  } else {
    auto rings = o["rings"].toArray();
    rows = rings.size();
    check(rows >= 2 && rows <= 4096, "need 2–4096 rings");
    sides = rings[0].toArray().size();
    check(sides >= 3 && rows * sides < 800000, "invalid loft size");
    for (auto ring : rings) {
      auto pts = ring.toArray();
      check(pts.size() == sides, "loft ring count mismatch");
      for (auto x : pts) {
        check(x.isArray(), "ring vertex required");
        s.p.append(xyz(x));
      }
    }
  }
  for (int j = 1; j < rows; j++)
    for (int i = 0; i < sides; i++) {
      int a = (j - 1) * sides + i, b = (j - 1) * sides + (i + 1) % sides;
      s.quad(a, b, b + sides, a + sides);
    }
  int end = (rows - 1) * sides;
  for (int i = 1; i < sides - 1; i++) {
    s.tri(0, i + 1, i);
    s.tri(end, end + i, end + i + 1);
  }
  return s.build();
}
M terrain(const J &o) {
  int n = integer(o["resolution"], 2, 512);
  D size = xyz(o["size"]);
  check(size.x > 0 && size.y > 0 && size.z > 0,
        "terrain requires positive XYZ size");
  double freq = real(o["frequency"], 3, .001, 1024),
         amp = required(o, "amplitude", 0, size.z * .99);
  int seed = o["seed"].toInt(), octaves = int(real(o["octaves"], 5, 1, 10));
  Surface s;
  int w = n + 1;
  for (int y = 0; y <= n; y++)
    for (int x = 0; x <= n; x++) {
      double a = double(x) / n, b = double(y) / n;
      double z = amp * noise3({a * freq, b * freq, 0}, seed, octaves);
      s.p.append(D((a - .5) * size.x, (b - .5) * size.y, z));
      if (x && y) {
        int i = y * w + x;
        s.quad(i - w - 1, i - w, i, i - 1);
      }
    }
  QVector<int> boundary;
  for (int i = 0; i < n; i++)
    boundary.append(i);
  for (int i = 0; i < n; i++)
    boundary.append(n + i * w);
  for (int i = 0; i < n; i++)
    boundary.append(w * w - 1 - i);
  for (int i = 0; i < n; i++)
    boundary.append((n - i) * w);
  int base = s.p.size();
  for (int i : boundary) {
    D p = s.p[i];
    p.z = -size.z;
    s.p.append(p);
  }
  int c = s.p.size();
  s.p.append(D(0, 0, -size.z));
  for (int i = 0; i < boundary.size(); i++) {
    int j = (i + 1) % boundary.size();
    s.quad(boundary[j], boundary[i], base + i, base + j);
    s.tri(c, base + j, base + i);
  }
  return s.build();
}
M extrudeFaces(M m, const J &o) {
  Surface s(m);
  auto ids = o["faces"].toArray();
  check(!ids.empty(), "select faces");
  std::set<int> selected;
  std::set<Index> verts;
  std::map<Edge, Edge> boundary;
  D n{};
  double distance = real(o["distance"]),
         inset = real(o["inset"], 0, 0, .999999);
  check(distance != 0 || inset > 0, "no region edit");
  for (auto x : ids) {
    int f = integer(x, 0, s.t.size() / 3 - 1);
    check(selected.insert(f).second, "duplicate face");
    auto normal = safeNormal(s.normal(f));
    if (selected.size() == 1)
      n = normal;
    check(la::dot(n, normal) > .99999999, "select coplanar faces");
    for (int i = 0; i < 3; i++) {
      Index a = s.t[3 * f + i], b = s.t[3 * f + (i + 1) % 3];
      verts.insert(a);
      if (!boundary.erase(edge(a, b)))
        boundary[edge(a, b)] = {a, b};
    }
  }
  check(!boundary.empty(), "no boundary");
  D center{};
  for (auto i : verts)
    center += s.p[i];
  center /= double(verts.size());
  for (auto i : verts)
    check(std::abs(la::dot(s.p[i] - center, n)) < 1e-8,
          "faces on different planes");
  auto old = s.t;
  s.t.clear();
  for (int i = 0; i < old.size(); i += 3)
    if (!selected.count(i / 3))
      s.tri(old[i], old[i + 1], old[i + 2]);
  std::map<Index, Index> prev;
  for (auto i : verts)
    prev[i] = i;
  auto step = [&](double amount, double height) {
    std::map<Index, Index> next;
    for (auto i : verts) {
      next[i] = s.p.size();
      s.p.append(center + (s.p[i] - center) * (1 - amount) + height * n);
    }
    for (auto &[key, oriented] : boundary) {
      auto [a, b] = oriented;
      s.quad(prev[a], prev[b], next[b], next[a]);
    }
    prev = std::move(next);
  };
  if (inset > 0)
    step(inset, 0);
  if (distance != 0)
    step(inset, distance);
  for (int f : selected)
    s.tri(prev[old[3 * f]], prev[old[3 * f + 1]], prev[old[3 * f + 2]]);
  return s.build();
}
} // namespace
double noise3(D p, int seed, int octaves) {
  double result = 0, sum = 0, amplitude = 1;
  for (int i = 0; i < octaves; i++) {
    int base[3];
    D f;
    for (int j = 0; j < 3; j++) {
      check(std::abs(p[j]) < 2e9, "noise domain exceeded");
      base[j] = int(floor(p[j]));
      double t = p[j] - base[j];
      f[j] = t * t * t * (t * (t * 6 - 15) + 10);
    }
    double v = 0;
    for (int k = 0; k < 8; k++) {
      double w = 1;
      for (int j = 0; j < 3; j++)
        w *= k & (1 << j) ? f[j] : 1 - f[j];
      v += w * hash3(base[0] + (k & 1), base[1] + ((k >> 1) & 1),
                     base[2] + ((k >> 2) & 1), seed);
    }
    result += amplitude * v;
    sum += amplitude;
    p *= 2.;
    amplitude *= .5;
  }
  return result / sum;
}
M modelSource(const J &o) {
  auto kind = o["kind"].toString();
  if (kind == "loft" || kind == "sweep")
    return loft(o, kind == "sweep");
  if (kind == "terrain")
    return terrain(o);
  if (kind == "metaballs") {
    auto balls = o["balls"].toArray();
    check(!balls.empty() && balls.size() <= 128, "metaball count");
    double cell = required(o, "cell", 1e-9), k = real(o["blend"], cell * 3, 0);
    D lo{INFINITY, INFINITY, INFINITY}, hi = -lo;
    std::vector<std::pair<D, double>> spheres;
    for (auto b : balls) {
      auto v = b.toObject();
      D c = xyz(v["center"]);
      double r = required(v, "radius", cell);
      spheres.emplace_back(c, r);
      for (int j = 0; j < 3; j++) {
        lo[j] = std::min(lo[j], c[j] - r - k - cell * 2);
        hi[j] = std::max(hi[j], c[j] + r + k + cell * 2);
      }
    }
    D res = (hi - lo) / cell;
    check(res.x * res.y * res.z * balls.size() < 25000000,
          "field sampling budget");
    return M::LevelSet(
        [&](D p) {
          double d = -INFINITY;
          for (auto &[c, r] : spheres) {
            double x = r - la::length(p - c);
            double h = k == 0 ? 0 : std::max(0., k - abs(d - x)) / k;
            d = std::max(x, d) + h * h * k * .25;
          }
          return d;
        },
        {lo, hi}, cell, 0, cell * .01, false);
  }
  return source(o);
}
M modelOp(M m, const J &o, Lookup get, J &report) {
  auto type = o["type"].toString();
  if (type == "slide") {
    Surface s(m);
    auto neighbors = s.neighbors();
    auto moves = o["moves"].toArray();
    check(!moves.empty(), "expected slide moves");
    QSet<int> changed;
    auto before = s.p;
    for (auto item : moves) {
      J v = item.toObject();
      int i = integer(v["index"], 0, s.p.size() - 1),
          j = integer(v["toward"], 0, s.p.size() - 1);
      check(!changed.contains(i) && neighbors[i].contains(j),
            "duplicate or nonadjacent slide");
      changed.insert(i);
      s.p[i] = before[i] + (before[j] - before[i]) *
                               required(v, "fraction", -.999999, .999999);
    }
    return s.build();
  }
  if (type == "shrinkwrap")
    return shrinkwrap(m, get(o["tool"].toString()), o);
  if (type == "region")
    return extrudeFaces(m, o);
  if (type == "sculpt")
    return sculpt(m, o, report);
  if (type == "adaptive") {
    Surface s(m);
    s.refine(xyz(o["center"]), required(o, "radius", 1e-12),
             required(o, "length", 1e-12), integer(o["levels"], 1, 8));
    return s.build();
  }
  if (type == "remesh")
    return remesh(Surface(m), o);
  if (type == "trim")
    return m.TrimByPlane(axisOf(o), required(o, "offset"));
  if (type == "radial" || type == "scatter" || type == "grid") {
    int count = integer(o["count"], 1, 512);
    check(count * m.NumTri() < 2000000, "distribution budget");
    std::vector<M> items;
    D origin = xyz(o["center"]), extent = xyz(o["extent"], {1, 1, 0});
    int columns = type == "grid" ? integer(o["columns"], 1, count) : 1;
    unsigned seed = o["seed"].toInt();
    auto random = [&]() {
      seed = 1664525 * seed + 1013904223;
      return double(seed) / 4294967296.;
    };
    for (int i = 0; i < count; i++) {
      M part = m;
      if (type == "radial") {
        double angle = 360. * i / count + real(o["phase"]);
        double r = required(o, "radius", 0);
        part = m.Translate({r, 0, 0}).Rotate(0, 0, angle).Translate(origin);
      } else if (type == "grid")
        part = m.Translate(
            origin + D(extent.x * (i % columns), extent.y * (i / columns), 0));
      else {
        D p{};
        for (int k = 0; k < 3; k++)
          p[k] = (random() - .5) * extent[k];
        double scale = 1 + real(o["variation"], 0, 0, .99) * (random() * 2 - 1);
        part = m.Scale(D(scale))
                   .Rotate(0, 0, 360 * random())
                   .Translate(origin + p);
      }
      items.push_back(part);
    }
    return M::BatchBoolean(items, manifold::OpType::Add);
  }
  if (type == "deform") {
    QString mode = o["mode"].toString();
    D axis = axisOf(o), center = xyz(o["center"]);
    double amount = required(o, "amount"), span = required(o, "span", 1e-12);
    D side = xyz(o["side"], std::abs(axis.x) < .9 ? D(1, 0, 0) : D(0, 1, 0));
    side = safeNormal(side - axis * la::dot(side, axis));
    if (mode == "displace") {
      Surface s(m);
      auto n = s.normals();
      for (int i = 0; i < s.p.size(); i++)
        s.p[i] += amount * n[i] *
                  noise3((s.p[i] - center) / span, o["seed"].toInt(),
                         int(real(o["octaves"], 4, 1, 10)));
      return s.build();
    }
    check(QStringList{"twist", "bend", "taper", "shear", "wave"}.contains(mode),
          "deform mode");
    if (mode != "twist" && mode != "taper")
      check(la::length(side) > 0, "side parallel to axis");
    return m.Warp([=](D &p) {
      D q = p - center;
      double h = la::dot(q, axis), t = h / span,
             angle = t * amount * M_PI / 180.;
      if (mode == "twist")
        p = center + rotated(q, axis, angle);
      if (mode == "taper") {
        check(1 + t * amount > 0, "taper inversion");
        p += amount * t * (q - axis * h);
      }
      if (mode == "shear")
        p += side * (amount * t);
      if (mode == "wave")
        p += side * (amount * sin(t * 2 * M_PI));
      if (mode == "bend" && amount != 0) {
        double radius = span * 180 / (amount * M_PI), x = la::dot(q, side);
        check((radius - x) * radius > 0, "bend folds through center");
        p += side * ((radius - x) * (1 - cos(angle))) +
             axis * ((radius - x) * sin(angle) - h);
      }
    });
  }
  if (type == "lattice") {
    auto bounds = m.BoundingBox();
    D size = bounds.max - bounds.min;
    auto controls = o["offsets"].toArray();
    check(controls.size() == 8, "expected eight corner offsets");
    return m.Warp([=](D &p) {
      D q = p - bounds.min, delta{};
      for (int i = 0; i < 8; i++) {
        double w = 1;
        for (int j = 0; j < 3; j++) {
          double x = q[j] / size[j];
          w *= i & (1 << j) ? x : 1 - x;
        }
        delta += w * xyz(controls[i]);
      }
      p += delta;
    });
  }
  return modify(m, o, get);
}
