#include "model.h"
#include <map>
#include <set>
#include <unordered_map>
Surface::Surface(const M &m, double u) {
  auto g = m.GetMeshGL64();
  p.reserve(g.NumVert());
  for (int i = 0; i < g.NumVert(); i++) {
    auto q = g.vertProperties.data() + i * g.numProp;
    p.append(D(q[0] / u, q[1] / u, q[2] / u));
  }
  t = QVector<unsigned>(g.triVerts.begin(), g.triVerts.end());
}
M Surface::build(double u) const {
  check(!p.empty() && t.size() <= 6000000, "triangle budget exceeded");
  manifold::MeshGL64 g;
  g.vertProperties.reserve(p.size() * 3);
  for (auto x : p)
    for (int k = 0; k < 3; k++) {
      check(std::isfinite(x[k]) && std::abs(x[k] * u) <= 1e6, "invalid vertex");
      g.vertProperties.push_back(x[k] * u);
    }
  g.triVerts.assign(t.begin(), t.end());
  M m(g);
  validSolid(m, "mesh reconstruction");
  return m;
}
QVector<D> Surface::normals() const {
  QVector<D> result(p.size(), D{});
  for (int i = 0; i < t.size(); i += 3) {
    auto n = normal(i / 3);
    for (int k = 0; k < 3; k++)
      result[t[i + k]] += n;
  }
  for (auto &x : result)
    x = safeNormal(x);
  return result;
}
QVector<QVector<Index>> Surface::neighbors() const {
  QVector<QVector<Index>> adjacent(p.size());
  for (int i = 0; i < t.size(); i++)
    adjacent[t[i]].append(t[i - i % 3 + (i + 1) % 3]);
  return adjacent;
}
QString Surface::fingerprint() const {
  QCryptographicHash hash(QCryptographicHash::Sha256);
  hash.addData(QByteArrayView(reinterpret_cast<const char *>(p.constData()),
                              sizeof(D) * p.size()));
  hash.addData(QByteArrayView(reinterpret_cast<const char *>(t.constData()),
                              sizeof(Index) * t.size()));
  return hash.result().toHex();
}
J Surface::topology() const {
  struct Use {
    int count = 0, orientation = 0;
  };
  std::unordered_map<quint64, Use> seen;
  double minEdge = INFINITY, maxEdge = 0, minimum = INFINITY, maxAspect = 0;
  int zero = 0, boundary = 0, nonmanifold = 0, inconsistent = 0;
  QVector<int> roots(p.size());
  for (int i = 0; i < roots.size(); i++)
    roots[i] = i;
  auto root = [&](int x) {
    while (roots[x] != x) {
      roots[x] = roots[roots[x]];
      x = roots[x];
    }
    return x;
  };
  for (int i = 0; i < t.size(); i += 3) {
    double area2 = la::length(normal(i / 3)), longest = 0;
    for (int k = 0; k < 3; k++) {
      auto a = t[i + k], b = t[i + (k + 1) % 3];
      auto e = edge(a, b);
      auto &v = seen[(quint64(e.first) << 32) | e.second];
      v.count++;
      v.orientation += a < b ? 1 : -1;
      roots[root(a)] = root(b);
      double l = la::length(p[a] - p[b]);
      minEdge = std::min(minEdge, l);
      longest = std::max(longest, l);
    }
    maxEdge = std::max(maxEdge, longest);
    minimum = std::min(minimum, area2 * .5);
    if (area2 <= longest * longest * 1e-12)
      zero++;
    if (area2 > 0)
      maxAspect = std::max(maxAspect, longest * longest / area2);
  }
  for (auto &[key, v] : seen) {
    boundary += v.count == 1;
    nonmanifold += v.count > 2;
    inconsistent += v.count == 2 && v.orientation != 0;
  }
  int components = 0;
  for (int i = 0; i < roots.size(); i++)
    components += root(i) == i;
  int chi = int(p.size()) - int(seen.size()) + int(t.size() / 3);
  return {
      {"vertices", int(p.size())},
      {"triangles", int(t.size() / 3)},
      {"edges", int(seen.size())},
      {"components", components},
      {"euler", chi},
      {"genus", components - chi / 2},
      {"boundary_edges", boundary},
      {"nonmanifold_edges", nonmanifold},
      {"inconsistent_edges", inconsistent},
      {"degenerate_faces", zero},
      {"min_edge", minEdge},
      {"max_edge", maxEdge},
      {"min_face_area", minimum},
      {"max_aspect", maxAspect},
      {"closed_oriented", !boundary && !nonmanifold && !inconsistent && !zero}};
}
// Each selected edge gets one midpoint shared by both incident faces.
// Split patterns also triangulate the transition from fine to coarse regions.
void Surface::refine(D center, double radius, double length, int levels) {
  for (int level = 0; level < levels; level++) {
    std::map<Edge, Index> mid;
    for (int i = 0; i < t.size(); i++) {
      auto a = t[i], b = t[i - i % 3 + (i + 1) % 3];
      auto e = edge(a, b);
      if (a > b)
        continue;
      D ab = p[b] - p[a];
      double l = la::dot(ab, ab);
      if (l <= length * length)
        continue;
      D near = p[a] + ab * std::clamp(la::dot(center - p[a], ab) / l, 0., 1.);
      if (la::length(near - center) > radius)
        continue;
      check(t.size() / 3 + 2 * mid.size() + 2 <= 2000000,
            "adaptive triangle budget exceeded");
      mid[e] = p.size();
      p.append((p[a] + p[b]) * .5);
    }
    if (mid.empty())
      break;
    auto old = t;
    t.clear();
    t.reserve(old.size() + mid.size() * 6);
    for (int i = 0; i < old.size(); i += 3) {
      Index v[3] = {old[i], old[i + 1], old[i + 2]}, m[3]{};
      int count = 0, last = 0, missing = 0;
      for (int j = 0; j < 3; j++) {
        auto it = mid.find(edge(v[j], v[(j + 1) % 3]));
        if (it != mid.end()) {
          m[j] = it->second;
          last = j;
          count++;
        } else
          missing = j;
      }
      if (count == 0)
        tri(v[0], v[1], v[2]);
      if (count == 1) {
        int a = last, b = (a + 1) % 3, c = (a + 2) % 3;
        tri(v[a], m[a], v[c]);
        tri(m[a], v[b], v[c]);
      }
      if (count == 2) {
        int a = missing, b = (a + 1) % 3, c = (a + 2) % 3;
        tri(v[c], m[c], m[b]);
        quad(v[a], v[b], m[b], m[c]);
      }
      if (count == 3) {
        for (int j = 0; j < 3; j++)
          tri(v[j], m[j], m[(j + 2) % 3]);
        tri(m[0], m[1], m[2]);
      }
    }
  }
}
J inspectModel(const Scene &s, QString op, const J &a) {
  QString id = a["id"].toString();
  const Mesh *mesh = nullptr;
  for (auto &m : s.meshes)
    if (m.id == id)
      mesh = &m;
  check(mesh, "unknown object " + id);
  if (op == "modifier.inspect" || op == "procedural.inspect")
    return {{"evaluation", s.diagnostics[id]},
            {"definition", s.doc["objects"].toObject()[id].toObject()}};
  Surface surf;
  surf.p = mesh->coordinates;
  surf.t = mesh->triangles;
  auto signature = surf.fingerprint();
  double u = units(a);
  bool world = a["world"].toBool(false);
  for (int i = 0; i < surf.p.size(); i++)
    surf.p[i] = (world ? mesh->point(i) : surf.p[i]) / u;
  J out{{"id", id},
        {"fingerprint", signature},
        {"unit", a["unit"]},
        {"space", world ? "world" : "local"}};
  if (op == "geometry.deviation") {
    const Mesh *other = nullptr;
    for (auto &m : s.meshes)
      if (m.id == a["other"].toString())
        other = &m;
    check(other, "missing comparison object");
    Surface reference;
    reference.t = other->triangles;
    for (int i = 0; i < other->coordinates.size(); i++)
      reference.p.append((world ? other->point(i) : other->coordinates[i]) / u);
    auto result = compareSurfaces(surf, reference, a);
    for (auto k : result.keys())
      out[k] = result[k];
    return out;
  }
  if (op == "geometry.edges") {
    double minAngle = real(a["min_angle"], 0, 0, 180);
    int skip = integer(a.contains("start") ? a["start"] : QJsonValue(0), 0,
                       surf.t.size() / 2);
    int limit =
        integer(a.contains("count") ? a["count"] : QJsonValue(64), 1, 1024);
    std::map<Edge, std::pair<int, int>> edges;
    for (int i = 0; i < surf.t.size(); i++) {
      auto key = edge(surf.t[i], surf.t[i - i % 3 + (i + 1) % 3]);
      auto it = edges.find(key);
      if (it == edges.end())
        edges[key] = {i / 3, -1};
      else
        it->second.second = i / 3;
    }
    A items;
    int i = 0;
    for (auto &[e, f] : edges) {
      if (i < skip) {
        i++;
        continue;
      }
      if (items.size() == limit)
        break;
      i++;
      D a = surf.p[e.first], b = surf.p[e.second];
      check(f.second >= 0, "open boundary");
      double angle = acos(std::clamp(la::dot(safeNormal(surf.normal(f.first)),
                                             safeNormal(surf.normal(f.second))),
                                     -1., 1.)) *
                     180 / M_PI;
      if (angle + 1e-9 < minAngle)
        continue;
      items.append(J{{"vertices", A{int(e.first), int(e.second)}},
                     {"faces", A{f.first, f.second}},
                     {"length", la::length(a - b)},
                     {"center", values((a + b) * .5)},
                     {"angle", angle}});
    }
    out["total"] = int(edges.size());
    out["items"] = items;
    if (i < edges.size())
      out["next"] = i;
    return out;
  }
  if (op == "geometry.topology") {
    auto metrics = surf.topology();
    for (auto k : metrics.keys())
      out[k] = metrics[k];
    return out;
  }
  auto normals = surf.normals();
  auto neighbors = surf.neighbors();
  bool faces = op == "geometry.faces";
  int total = faces ? surf.t.size() / 3 : surf.p.size();
  int skip =
      integer(a.value("start").isUndefined() ? QJsonValue(0) : a.value("start"),
              0, total);
  int limit = integer(a.value("count").isUndefined() ? QJsonValue(64)
                                                     : a.value("count"),
                      1, 1024);
  bool region = a.contains("center");
  check(region == a.contains("radius"), "provide center and radius together");
  auto center = xyz(a["center"]);
  double radius = real(a["radius"], 0, 0);
  D dir = safeNormal(xyz(a["direction"]));
  if (a.contains("direction"))
    check(la::length(dir) > 0, "zero direction");
  double cosine = std::cos(real(a["angle"], 10, 0, 180) * M_PI / 180);
  A items;
  int next = skip;
  for (; next < total && items.size() < limit; next++) {
    int i = next;
    D p, n;
    if (faces) {
      p = (surf.p[surf.t[3 * i]] + surf.p[surf.t[3 * i + 1]] +
           surf.p[surf.t[3 * i + 2]]) /
          3.;
      n = safeNormal(surf.normal(i));
    } else {
      p = surf.p[i];
      n = normals[i];
    }
    if (region && la::length(p - center) > radius)
      continue;
    if (a.contains("direction") && la::dot(dir, n) < cosine - 1e-12)
      continue;
    J row{{"index", i}, {"position", values(p)}, {"normal", values(n)}};
    if (faces) {
      A ids;
      for (int j = 0; j < 3; j++)
        ids.append(int(surf.t[3 * i + j]));
      row["indices"] = ids;
      row["area"] = la::length(surf.normal(i)) * .5;
    } else {
      D lap{};
      double dist2 = 0;
      A ids;
      for (int j : neighbors[i]) {
        D d = surf.p[j] - p;
        lap += d;
        dist2 += la::dot(d, d);
        ids.append(j);
      }
      row["neighbors"] = ids;
      row["valence"] = int(ids.size());
      row["curvature_estimate"] = dist2 > 0 ? -2 * la::dot(lap, n) / dist2 : 0;
    }
    items.append(row);
  }
  out["items"] = items;
  out["total"] = total;
  if (next < total)
    out["next"] = next;
  return out;
}
