#include "model.h"
#include <numeric>
namespace {
double squared(D v) { return la::dot(v, v); }
D closest(D p, D a, D b, D c) {
  // Voronoi regions of a triangle, including the three vertices and edges.
  D ab = b - a, ac = c - a, ap = p - a, bp = p - b, cp = p - c;
  double d1 = la::dot(ab, ap), d2 = la::dot(ac, ap), d3 = la::dot(ab, bp),
         d4 = la::dot(ac, bp), d5 = la::dot(ab, cp), d6 = la::dot(ac, cp);
  if (d1 <= 0 && d2 <= 0)
    return a;
  if (d3 >= 0 && d4 <= d3)
    return b;
  if (d6 >= 0 && d5 <= d6)
    return c;
  double vc = d1 * d4 - d3 * d2, vb = d5 * d2 - d1 * d6, va = d3 * d6 - d5 * d4;
  if (vc <= 0 && d1 >= 0 && d3 <= 0)
    return a + ab * (d1 / (d1 - d3));
  if (vb <= 0 && d2 >= 0 && d6 <= 0)
    return a + ac * (d2 / (d2 - d6));
  if (va <= 0 && d4 >= d3 && d5 >= d6)
    return b + (c - b) * ((d4 - d3) / (d4 - d3 + d5 - d6));
  return a + (ab * vb + ac * vc) / (va + vb + vc);
}
struct Box {
  D lo{INFINITY, INFINITY, INFINITY}, hi = -lo;
  int start, end, left = -1, right = -1;
  void add(D p) {
    for (int i = 0; i < 3; i++) {
      lo[i] = std::min(lo[i], p[i]);
      hi[i] = std::max(hi[i], p[i]);
    }
  }
  double distance(D p) const {
    double sum = 0;
    for (int i = 0; i < 3; i++) {
      double d = std::max({lo[i] - p[i], p[i] - hi[i], 0.});
      sum += d * d;
    }
    return sum;
  }
  bool hit(D p, D ray) const {
    double a = 0, b = INFINITY;
    for (int i = 0; i < 3; i++) {
      a = std::max(a, (lo[i] - p[i]) / ray[i]);
      b = std::min(b, (hi[i] - p[i]) / ray[i]);
    }
    return a <= b;
  }
};
struct IndexTree {
  const Surface &s;
  std::vector<int> order;
  std::vector<Box> nodes;
  explicit IndexTree(const Surface &src) : s(src), order(s.t.size() / 3) {
    std::iota(order.begin(), order.end(), 0);
    build(0, int(order.size()));
  }
  D at(int face, int j) const { return s.p[s.t[3 * face + j]]; }
  int build(int a, int b) {
    Box n;
    n.start = a;
    n.end = b;
    int id = nodes.size();
    nodes.emplace_back();
    for (int i = a; i < b; i++)
      for (int j = 0; j < 3; j++)
        n.add(at(order[i], j));
    if (b - a > 8) {
      D span = n.hi - n.lo;
      int k = span.x > span.y ? 0 : 1;
      if (span[k] < span.z)
        k = 2;
      auto key = [&](int f) { return at(f, 0)[k] + at(f, 1)[k] + at(f, 2)[k]; };
      int mid = (a + b) / 2;
      std::nth_element(order.begin() + a, order.begin() + mid,
                       order.begin() + b,
                       [&](int x, int y) { return key(x) < key(y); });
      n.left = build(a, mid);
      n.right = build(mid, b);
    }
    nodes[id] = n;
    return id;
  }
  void nearest(D p, D &point, double &best, int id = 0,
               int *face = nullptr) const {
    auto &n = nodes[id];
    if (n.distance(p) >= best)
      return;
    if (n.left >= 0) {
      int a = n.left, b = n.right;
      if (nodes[b].distance(p) < nodes[a].distance(p))
        std::swap(a, b);
      nearest(p, point, best, a, face);
      nearest(p, point, best, b, face);
      return;
    }
    for (int i = n.start; i < n.end; i++) {
      int f = order[i];
      D q = closest(p, at(f, 0), at(f, 1), at(f, 2));
      double d = squared(q - p);
      if (d < best) {
        best = d;
        point = q;
        if (face)
          *face = f;
      }
    }
  }
  int parity(D p, int id = 0) const {
    D ray{1, .372372793, .671200891};
    auto &n = nodes[id];
    if (!n.hit(p, ray))
      return 0;
    if (n.left >= 0)
      return parity(p, n.left) ^ parity(p, n.right);
    int result = 0;
    for (int i = n.start; i < n.end; i++) {
      int f = order[i];
      D a = at(f, 0), u = at(f, 1) - a, v = at(f, 2) - a, h = la::cross(ray, v);
      double det = la::dot(u, h);
      if (det == 0)
        continue;
      D rel = p - a, q = la::cross(rel, u);
      double x = la::dot(rel, h) / det, y = la::dot(ray, q) / det;
      if (x >= 0 && y >= 0 && x + y <= 1 && la::dot(v, q) / det > 0)
        result ^= 1;
    }
    return result;
  }
};
} // namespace
M shrinkwrap(M src, M target, const J &o) {
  Surface a(src), b(target);
  IndexTree tree(b);
  double weight = real(o["strength"], 1, 0, 1),
         limit = real(o["limit"], 1e6, 0);
  for (auto &p : a.p) {
    double best = INFINITY;
    D q;
    tree.nearest(p, q, best);
    if (best <= limit * limit)
      p += (q - p) * weight;
  }
  return a.build();
}
M remesh(const Surface &s, const J &o) {
  IndexTree tree(s);
  const auto &box = tree.nodes[0];
  double cell = required(o, "cell", 1e-10);
  double offset = real(o["offset"]), wall = real(o["wall"], 0, 0);
  D pad(cell * 3 + std::abs(offset)), lo = box.lo - pad, hi = box.hi + pad;
  D span = (hi - lo) / cell;
  check(span.x * span.y * span.z <= 1800000, "voxel budget exceeded");
  check(!wall || wall >= 2 * cell, "wall must be at least two cells");
  return M::LevelSet(
      [&](D p) {
        double best = INFINITY;
        D q;
        tree.nearest(p, q, best);
        double field = (tree.parity(p) ? 1 : -1) * sqrt(best) + offset;
        return wall ? std::min(field, wall - field) : field;
      },
      {lo, hi}, cell, 0, cell * .02, false);
}
// Sample both ordered surface distances. Points include vertices and triangle
// centroids; reporting the worst witness makes localized errors reproducible.
J compareSurfaces(const Surface &a, const Surface &b, const J &args) {
  double tolerance = real(args["tolerance"], 0, 0);
  bool bounded = args["bounded"].toBool();
  check(!bounded || args.contains("tolerance"),
        "bounded comparison requires tolerance");
  check(bounded || !args.contains("depth"), "depth requires bounded=true");
  int depth = args.contains("depth") ? integer(args["depth"], 0, 24) : 12;
  auto directed = [&](const Surface &src, const Surface &dst) {
    IndexTree tree(dst);
    int count = 0, exceeded = 0;
    double worst = -1, sum = 0;
    D witness{}, match{};
    auto sample = [&](D p) {
      int face = -1;
      double best = INFINITY;
      D q;
      tree.nearest(p, q, best, 0, &face);
      check(std::isfinite(best), "nearest projection failed");
      sum += best;
      count++;
      if (best > worst) {
        worst = best;
        match = q;
        witness = p;
      }
      if (best > tolerance * tolerance)
        exceeded++;
      return face;
    };
    for (auto p : src.p)
      sample(p);
    int splits = 0, unresolved = 0;
    double upper = 0;
    // The distance to one fixed target triangle is convex. A convex
    // combination of the three projected corners is still on that triangle.
    // The largest corner distance thus bounds this entire source patch.
    auto cover = [&](auto &&self, D x, D y, D z, int remaining) -> void {
      int f = sample((x + y + z) / 3.);
      if (!bounded)
        return;
      D a = tree.at(f, 0), b = tree.at(f, 1), c = tree.at(f, 2);
      double bound = 0;
      for (D p : {x, y, z}) {
        double d = squared(p - closest(p, a, b, c));
        check(std::isfinite(d), "invalid triangle projection");
        bound = std::max(bound, d);
      }
      if (bound > tolerance * tolerance) {
        if (!exceeded && remaining > 0 && splits < 150000) {
          splits++;
          D xy = (x + y) * .5, yz = (y + z) * .5, zx = (z + x) * .5;
          self(self, x, xy, zx, remaining - 1);
          self(self, y, yz, xy, remaining - 1);
          self(self, z, zx, yz, remaining - 1);
          self(self, xy, yz, zx, remaining - 1);
          return;
        }
        unresolved++;
      }
      upper = std::max(upper, bound);
    };
    for (int i = 0; i < src.t.size(); i += 3)
      cover(cover, src.p[src.t[i]], src.p[src.t[i + 1]], src.p[src.t[i + 2]],
            depth);
    J report{{"maximum", sqrt(worst)},
             {"rms", sqrt(sum / count)},
             {"samples", count},
             {"witness", values(witness)},
             {"nearest", values(match)}};
    if (bounded) {
      report["upper_bound"] = sqrt(std::max(upper, worst));
      report["splits"] = splits;
      report["unresolved_patches"] = unresolved;
    }
    if (args.contains("tolerance"))
      report["outside"] = exceeded;
    return report;
  };
  auto x = directed(a, b), y = directed(b, a);
  double worst = std::max(x["maximum"].toDouble(), y["maximum"].toDouble());
  J report{{"forward", x},
           {"reverse", y},
           {"sampled_max", worst},
           {"sampling", "vertices + face centroids"}};
  if (args.contains("tolerance"))
    report["pass"] = worst <= tolerance;
  if (bounded) {
    double upper =
        std::max(x["upper_bound"].toDouble(), y["upper_bound"].toDouble());
    report["upper_bound"] = upper;
    report["sampling"] = "vertices + adaptive triangle centroids";
    report["pass"] = upper <= tolerance;
    report["status"] = worst > tolerance    ? "outside"
                       : upper <= tolerance ? "within_bound"
                                            : "unresolved";
  }
  return report;
}
void projectPoints(QVector<D> &p, const Surface &target, double weight,
                   const QSet<int> &pins) {
  IndexTree tree(target);
  for (int i = 0; i < p.size(); ++i)
    if (!pins.contains(i)) {
      D q;
      double d = INFINITY;
      tree.nearest(p[i], q, d);
      check(std::isfinite(d), "projection failed");
      p[i] += weight * (q - p[i]);
    }
}
J projectUV(const Surface &s, const QVector<manifold::vec2> &uv, J args) {
  IndexTree tree(s);
  double u = units(args);
  auto points = args["points"].toArray();
  check(points.size() >= 1 && points.size() <= 4096,
        "expected 1-4096 local points");
  A samples;
  double maximum = 0;
  for (auto v : points) {
    check(v.isArray(), "expected point");
    D p = xyz(v) * u, q;
    double best = INFINITY;
    int face = -1;
    tree.nearest(p, q, best, 0, &face);
    check(face >= 0, "projection failed");
    D a = tree.at(face, 0), x = tree.at(face, 1) - a, y = tree.at(face, 2) - a,
      n = la::cross(x, y);
    double d = la::dot(n, n);
    check(d > 0, "degenerate projection");
    double b = la::dot(la::cross(q - a, y), n) / d,
           c = la::dot(la::cross(x, q - a), n) / d;
    auto pos = uv[3 * face] * (1 - b - c) + uv[3 * face + 1] * b +
               uv[3 * face + 2] * c;
    maximum = std::max(maximum, sqrt(best) / u);
    samples.append(J{{"nearest", values(q / u)},
                     {"distance", sqrt(best) / u},
                     {"face", face},
                     {"barycentric", A{1 - b - c, b, c}},
                     {"uv", A{pos.x, pos.y}}});
  }
  return {{"samples", samples},
          {"max_distance", maximum},
          {"unit", args["unit"]},
          {"pass", !args.contains("tolerance") ||
                       maximum <= required(args, "tolerance", 0)}};
}
