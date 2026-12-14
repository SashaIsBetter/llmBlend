#include "model.h"
#include <manifold/polygon.h>
namespace {
using Face = QVector<int>;
using E = std::pair<int, int>;
E edge(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
struct Cage {
  QVector<D> p;
  QVector<Face> faces;
  D center(const Face &f) const {
    D x{};
    for (int i : f)
      x += p[i];
    return x / double(f.size());
  }
  D normal(const Face &f) const {
    D n{};
    for (int i = 1; i + 1 < f.size(); i++)
      n += la::cross(p[f[i]] - p[f[0]], p[f[i + 1]] - p[f[0]]);
    return safeNormal(n);
  }
  QMap<E, Face> edges() const {
    QMap<E, Face> map;
    for (int j = 0; j < faces.size(); j++) {
      auto &f = faces[j];
      for (int i = 0; i < f.size(); i++)
        map[edge(f[i], f[(i + 1) % f.size()])].append(j);
    }
    for (auto &v : map)
      check(v.size() == 2 && v.first() != v.last(),
            "cage needs two faces per edge");
    return map;
  }
  void read(J o, double u) {
    for (auto v : o["vertices"].toArray()) {
      check(v.isArray(), "missing vertex");
      p.append(xyz(v) * u);
    }
    check(p.size() >= 4 && p.size() <= 550000, "cage vertex budget");
    QSet<int> used;
    for (auto row : o["faces"].toArray()) {
      auto values = row.toArray();
      check(values.size() >= 3 && values.size() <= 256,
            "face needs 3-256 vertices");
      Face f;
      for (auto x : values) {
        int i = integer(x, 0, p.size() - 1);
        check(!f.contains(i), "duplicate corner");
        f.append(i);
        used.insert(i);
      }
      faces.append(f);
    }
    check(used.size() == p.size(), "unreferenced vertex");
    edges();
  }
  void save(J &o) const {
    A v, f;
    for (auto x : p)
      v.append(values(x));
    for (auto &row : faces) {
      A indices;
      for (int i : row)
        indices.append(i);
      f.append(indices);
    }
    o["vertices"] = v;
    o["faces"] = f;
    o["kind"] = "cage";
  }
  QString hash() const {
    QCryptographicHash h(QCryptographicHash::Sha256);
    h.addData(
        QByteArrayView((const char *)p.constData(), p.size() * sizeof(D)));
    for (auto &f : faces) {
      int n = f.size();
      h.addData(QByteArrayView((const char *)&n, sizeof(n)));
      h.addData(
          QByteArrayView((const char *)f.constData(), f.size() * sizeof(int)));
    }
    return h.result().toHex();
  }
  Surface mesh() const {
    Surface s;
    s.p = p;
    for (auto &f : faces) {
      if (f.size() == 3)
        s.tri(f[0], f[1], f[2]);
      else {
        D n = normal(f);
        check(la::length(n) > .9, "collapsed polygon");
        if (f.size() == 4 &&
            la::dot(n, la::cross(p[f[1]] - p[f[0]], p[f[2]] - p[f[0]])) > 0 &&
            la::dot(n, la::cross(p[f[2]] - p[f[0]], p[f[3]] - p[f[0]])) > 0)
          s.quad(f[0], f[1], f[2], f[3]);
        else {
          D x = safeNormal(p[f[1]] - p[f[0]]), y = la::cross(n, x);
          manifold::SimplePolygon poly;
          for (int i : f) {
            D v = p[i] - p[f[0]];
            poly.push_back({la::dot(v, x), la::dot(v, y)});
          }
          auto triangles = manifold::Triangulate({poly});
          check(triangles.size() == f.size() - 2,
                "polygon triangulation failed");
          for (auto t : triangles)
            s.tri(f[t.x], f[t.y], f[t.z]);
        }
      }
    }
    for (int i = 0; i < s.t.size() / 3; i++)
      check(la::length(s.normal(i)) > 0, "zero area triangle");
    return s;
  }
  void refine(bool smooth) {
    int count = 0;
    for (auto &f : faces)
      count += f.size();
    check(count <= 500000, "subdivision exceeds 500000 quads");
    QVector<D> next = p, acc(p.size(), D{});
    Face degree(p.size(), 0);
    QMap<E, int> mid;
    for (auto &f : faces)
      next.append(center(f));
    QVector<Face> result;
    result.reserve(count);
    for (int j = 0; j < faces.size(); j++) {
      auto &f = faces[j];
      int ci = p.size() + j;
      for (int i = 0; i < f.size(); i++) {
        int a = f[i], b = f[(i + 1) % f.size()];
        E k = edge(a, b);
        if (!mid.contains(k)) {
          mid[k] = next.size();
          next.append((p[a] + p[b]) * (smooth ? .25 : .5));
        }
        if (smooth)
          next[mid[k]] += next[ci] * .25;
        degree[a]++;
        acc[a] += next[ci] + p[a] + p[b];
      }
      for (int i = 0; i < f.size(); i++) {
        int a = f[i];
        result.append(Face{a, mid[edge(a, f[(i + 1) % f.size()])], ci,
                           mid[edge(a, f[(i + f.size() - 1) % f.size()])]});
      }
    }
    if (smooth)
      for (int i = 0; i < p.size(); i++) {
        double n = degree[i];
        check(n >= 2, "isolated vertex");
        next[i] = (acc[i] / n + p[i] * (n - 3.)) / n;
      }
    p = std::move(next);
    faces = std::move(result);
  }
};
int levelOf(J o) { return o.contains("level") ? integer(o["level"], 0, 7) : 0; }
Cage evaluate(J o, int level, A *stats = nullptr) {
  Cage c;
  c.read(o, 1);
  for (int l = 0; l <= level; l++) {
    if (l)
      c.refine(o["scheme"] != "linear");
    for (auto x : o["detail_layers"].toArray()) {
      J layer = x.toObject();
      if (layer["level"].toInt() != l)
        continue;
      double w = real(layer["opacity"], 1, 0, 1);
      for (auto row : layer["deltas"].toArray()) {
        auto d = row.toArray();
        check(d.size() == 4, "bad displacement");
        c.p[integer(d[0], 0, c.p.size() - 1)] +=
            D(real(d[1]), real(d[2]), real(d[3])) * w;
      }
    }
    if (stats)
      stats->append(J{{"level", l},
                      {"vertices", int(c.p.size())},
                      {"faces", int(c.faces.size())}});
  }
  return c;
}
const Mesh &findMesh(const Scene &s, QString id) {
  for (auto &m : s.meshes)
    if (m.id == id)
      return m;
  throw std::runtime_error("missing mesh");
}
Surface existing(const Scene &s, QString id) {
  auto &m = findMesh(s, id);
  Surface t;
  t.p = m.coordinates;
  t.t = m.triangles;
  return t;
}
Face joined(Face a, Face b, E e) {
  for (int i = 0; i < a.size(); i++)
    if (edge(a[i], a[(i + 1) % a.size()]) == e) {
      Face f;
      for (int j = 1; j <= a.size(); j++)
        f.append(a[(i + j) % a.size()]);
      int k = b.indexOf(a[i]);
      check(k >= 0, "missing shared edge");
      for (int j = 1; j < b.size() - 1; j++)
        f.append(b[(k + j) % b.size()]);
      return f;
    }
  throw std::runtime_error("cannot join");
}
Cage pairTriangles(Surface s, double angle) {
  Cage c;
  c.p = s.p;
  for (int i = 0; i < s.t.size(); i += 3)
    c.faces.append(Face{int(s.t[i]), int(s.t[i + 1]), int(s.t[i + 2])});
  auto links = c.edges();
  QMultiMap<double, E> candidates;
  for (auto it = links.begin(); it != links.end(); ++it) {
    int a = it.value()[0], b = it.value()[1];
    double cos = la::dot(c.normal(c.faces[a]), c.normal(c.faces[b]));
    if (cos < std::cos(angle * M_PI / 180.) - 1e-12)
      continue;
    Face f = joined(c.faces[a], c.faces[b], it.key());
    D n = c.normal(f);
    double score = 1 - cos;
    for (int i = 0; i < 4; i++) {
      D x = safeNormal(c.p[f[(i + 1) % 4]] - c.p[f[i]]),
        y = safeNormal(c.p[f[(i + 3) % 4]] - c.p[f[i]]);
      if (la::dot(la::cross(x, y), n) < .1) {
        score = 100;
        break;
      }
      score += std::abs(la::dot(x, y));
    }
    if (score < 100)
      candidates.insert(score, it.key());
  }
  for (auto e : candidates) {
    auto pair = links[e];
    auto &a = c.faces[pair[0]], &b = c.faces[pair[1]];
    if (a.size() == 3 && b.size() == 3) {
      a = joined(a, b, e);
      b.clear();
    }
  }
  c.faces.removeIf([](auto &f) { return f.empty(); });
  return c;
}
E parseEdge(J a, int n) {
  auto pair = a["edge"].toArray();
  check(pair.size() == 2, "edge needs vertex pair");
  int x = integer(pair[0], 0, n - 1), y = integer(pair[1], 0, n - 1);
  check(x != y, "zero edge");
  return {x, y};
}
QMap<E, E> strip(const Cage &c, E start) {
  auto links = c.edges();
  check(links.contains(edge(start.first, start.second)), "missing edge");
  QMap<E, E> seen;
  QVector<E> todo{start};
  while (!todo.empty()) {
    auto [x, y] = todo.takeLast();
    auto key = edge(x, y);
    if (seen.contains(key))
      continue;
    seen[key] = {x, y};
    for (int j : links[key]) {
      auto &f = c.faces[j];
      if (f.size() != 4)
        continue;
      int i = f.indexOf(x), dir = f[(i + 1) % 4] == y ? 1 : 3;
      todo.append(E{f[(i + 3 * dir) % 4], f[(i + 2 * dir) % 4]});
    }
  }
  return seen;
}
void edit(Cage &c, J a, double u) {
  auto mode = a["mode"].toString();
  if (mode == "replace") {
    c = Cage();
    c.read(a, u);
    return;
  }
  if (mode == "move") {
    check(!a["moves"].toArray().empty(), "moves required");
    int axis = QString("xyz").indexOf(a["mirror"].toString());
    bool mirror = a.contains("mirror");
    check(!mirror || (axis >= 0 && a["mirror"].toString().size() == 1),
          "mirror axis must be x, y or z");
    const auto before = c.p;
    QSet<int> done;
    auto moves = a["moves"].toArray();
    check(!mirror || qint64(moves.size()) * c.p.size() <= 50000000,
          "mirror search budget");
    for (auto item : moves) {
      J m = item.toObject();
      check(m["position"].isArray(), "expected position");
      int j = integer(m["index"], 0, c.p.size() - 1);
      D pt = xyz(m["position"]) * u;
      check(!done.contains(j), "conflicting moves");
      done.insert(j);
      c.p[j] = pt;
      if (mirror) {
        D target = before[j];
        target[axis] *= -1;
        int match = -1;
        double limit = real(a["tolerance"], 1e-7, 0) * u;
        for (int k = 0; k < before.size(); k++)
          if (la::length(before[k] - target) <= limit) {
            check(match < 0, "ambiguous mirror match");
            match = k;
          }
        check(match >= 0, "missing mirror match");
        if (j == match)
          check(pt[axis] == 0, "vertex must stay on symmetry plane");
        else {
          check(!done.contains(match), "conflicting mirror edit");
          done.insert(match);
          pt[axis] *= -1;
          c.p[match] = pt;
        }
      }
    }
    return;
  }
  if (mode == "loop_cut") {
    auto path = strip(c, parseEdge(a, c.p.size()));
    double t = real(a["fraction"], .5, 1e-6, .999999);
    QMap<E, int> mids;
    for (auto [x, y] : path) {
      mids[edge(x, y)] = c.p.size();
      c.p.append(c.p[x] * (1 - t) + c.p[y] * t);
    }
    int n = c.faces.size();
    for (int j = 0; j < n; j++) {
      Face f = c.faces[j];
      int hits = 0, i = -1;
      for (int k = 0; k < f.size(); k++)
        if (mids.contains(edge(f[k], f[(k + 1) % f.size()]))) {
          i = k;
          hits++;
        }
      if (!hits)
        continue;
      check(hits == 2 && f.size() == 4, "loop crosses pole or nonquad");
      std::rotate(f.begin(), f.begin() + i, f.end());
      int x = mids[edge(f[0], f[1])], y = mids[edge(f[2], f[3])];
      c.faces[j] = {f[0], x, y, f[3]};
      c.faces.append(Face{x, f[1], f[2], y});
    }
    return;
  }
  if (mode == "collapse" || mode == "dissolve") {
    auto [x, y] = parseEdge(a, c.p.size());
    auto e = edge(x, y);
    auto pair = c.edges().value(e);
    check(pair.size() == 2, "missing edge");
    if (mode == "dissolve") {
      c.faces[pair[0]] = joined(c.faces[pair[0]], c.faces[pair[1]], e);
      c.faces.removeAt(pair[1]);
    } else {
      c.p[x] += (c.p[y] - c.p[x]) * real(a["fraction"], .5, 0, 1);
      c.p.removeAt(y);
      for (auto &f : c.faces) {
        if (f.contains(x))
          f.removeAll(y);
        for (int &i : f) {
          if (i == y)
            i = x;
          if (i > y)
            --i;
        }
      }
      c.faces.removeIf([](auto &f) { return f.size() < 3; });
    }
    return;
  }
  int j = integer(a["face"], 0, c.faces.size() - 1);
  auto f = c.faces[j];
  if (mode == "bridge") {
    int k = integer(a["other_face"], 0, c.faces.size() - 1);
    auto g = c.faces[k];
    check(g.size() == f.size(), "bridge requires equal boundary counts");
    for (int i : g)
      check(!f.contains(i), "bridge faces must be disjoint");
    check(la::dot(c.normal(f), c.center(g) - c.center(f)) > 0 &&
              la::dot(c.normal(g), c.center(f) - c.center(g)) > 0,
          "caps must face one another");
    std::reverse(g.begin(), g.end());
    double best = INFINITY;
    int shift = 0;
    for (int r = 0; r < f.size(); r++) {
      double sum = 0;
      for (int i = 0; i < f.size(); i++)
        sum += la::length(c.p[f[i]] - c.p[g[(i + r) % f.size()]]);
      if (sum < best) {
        best = sum;
        shift = r;
      }
    }
    if (a.contains("twist"))
      shift = (shift + integer(a["twist"], 0, f.size() - 1)) % f.size();
    c.faces.removeAt(std::max(j, k));
    c.faces.removeAt(std::min(j, k));
    for (int i = 0; i < f.size(); i++) {
      int h = (i + 1) % f.size();
      c.faces.append(Face{f[i], f[h], g[(h + shift) % g.size()],
                          g[(i + shift) % g.size()]});
    }
  } else if (mode == "split") {
    auto [x, y] = parseEdge(a, c.p.size());
    check(f.contains(x) && f.contains(y), "diagonal outside face");
    std::rotate(f.begin(), f.begin() + f.indexOf(x), f.end());
    int k = f.indexOf(y);
    check(k > 1 && k < f.size() - 1, "adjacent vertices");
    c.faces[j] = f.mid(0, k + 1);
    auto other = f.mid(k);
    other.append(x);
    c.faces.append(other);
  } else if (mode == "triangulate") {
    Cage single;
    single.p = c.p;
    single.faces.append(f);
    auto t = single.mesh().t;
    c.faces.removeAt(j);
    for (int k = 0; k < t.size(); k += 3)
      c.faces.append(Face{int(t[k]), int(t[k + 1]), int(t[k + 2])});
  } else if (mode == "extrude" || mode == "inset") {
    double inset = real(a["inset"], 0, 0, .999999);
    D shift = c.normal(f) * real(a["distance"]) * u, center = c.center(f);
    check(inset > 0 || la::length(shift) > 0, "zero extrusion");
    Face top;
    for (int i : f) {
      top.append(c.p.size());
      c.p.append(c.p[i] * (1 - inset) + center * inset + shift);
    }
    c.faces[j] = top;
    for (int i = 0; i < f.size(); i++) {
      int k = (i + 1) % f.size();
      c.faces.append(Face{f[i], f[k], top[k], top[i]});
    }
  } else
    throw std::runtime_error("unknown polygon mode");
}
} // namespace
M cageSource(J o) { return evaluate(o, levelOf(o)).mesh().build(); }
J cageTool(const Scene &s, QString op, J a) {
  QString id = a["id"].toString();
  double u = units(a);
  J o = s.doc["objects"].toObject().value(id).toObject();
  if (op == "poly.create") {
    Cage c;
    c.read(a, u);
    J result;
    c.save(result);
    if (a.contains("material"))
      result["material"] = a["material"];
    return result;
  }
  if (op == "retopo.create") {
    auto t = existing(s, id);
    check(!(a.contains("target") && a.contains("tolerance")),
          "use target or tolerance");
    if (a.contains("tolerance"))
      t = Surface(t.build().Simplify(required(a, "tolerance", 0) * u));
    if (a.contains("target")) {
      int target = integer(a["target"], 4, 1000000);
      M src = t.build();
      double lo = 0, hi = src.BoundingBox().Scale();
      int error = std::abs(int(src.NumTri()) - target);
      for (int k = 0; k < 16 && error; k++) {
        double mid = (lo + hi) * .5;
        auto candidate = src.Simplify(mid);
        int n = candidate.NumTri();
        if (n > target)
          lo = mid;
        else
          hi = mid;
        if (n >= 4 && std::abs(n - target) < error && candidate.Volume() > 0) {
          t = Surface(candidate);
          error = std::abs(n - target);
        }
      }
    }
    check(t.t.size() <= 750000, "retopology input exceeds 250000 triangles");
    auto c = pairTriangles(t, real(a["angle"], 20, 0, 89));
    if (a["all_quads"].toBool() &&
        std::any_of(c.faces.begin(), c.faces.end(),
                    [](auto &f) { return f.size() != 4; }))
      c.refine(false);
    J result;
    c.save(result);
    for (auto key : {"material", "position", "rotation", "scale", "parent"})
      if (o.contains(key))
        result[key] = o[key];
    return result;
  }
  check(o["kind"] == "cage", "use poly.create or retopo.create first");
  int l = levelOf(o);
  auto layers = o["detail_layers"].toArray();
  QString name = a["name"].toString();
  if (op == "multires.configure") {
    QString scheme = a["scheme"].toString(o["scheme"].toString("catmull"));
    check(scheme == "catmull" || scheme == "linear", "scheme");
    check(layers.empty() || scheme == o["scheme"].toString("catmull"),
          "clear layers before changing scheme");
    o["scheme"] = scheme;
    o["level"] = levelOf(a);
    return o;
  }
  if (op == "multires.layer") {
    for (int i = 0; i < layers.size(); i++) {
      J layer = layers.at(i).toObject();
      if (layer["name"] != name)
        continue;
      if (a["remove"].toBool())
        layers.removeAt(i);
      else {
        layer["opacity"] = required(a, "opacity", 0, 1);
        layers[i] = layer;
      }
      o["detail_layers"] = layers;
      return o;
    }
    throw std::runtime_error("missing layer");
  }
  if (op == "poly.inspect" && a.contains("level"))
    l = levelOf(a);
  if (op == "poly.edit" || op == "retopo.relax" || op == "poly.loop")
    l = 0;
  A levels;
  auto c = evaluate(o, l, &levels);
  int start = int(real(a["start"], 0, 0)),
      count = int(real(a["count"], 64, 1, 2048));
  if (op == "multires.inspect") {
    A list, page;
    bool found = name.isEmpty();
    for (auto item : layers) {
      auto layer = item.toObject();
      auto d = layer.take("deltas").toArray();
      layer["moved"] = int(d.size());
      layer["active"] =
          layer["level"].toInt() <= l && real(layer["opacity"], 1) > 0;
      if (layer["name"] == name) {
        found = true;
        for (int j = start; j < d.size() && j < start + count; j++) {
          auto row = d.at(j).toArray();
          page.append(A{row.at(0), row.at(1).toDouble() / u,
                        row.at(2).toDouble() / u, row.at(3).toDouble() / u});
        }
      }
      list.append(layer);
    }
    check(found, "missing layer");
    return {{"levels", levels},
            {"layers", list},
            {"deltas", page},
            {"unit", a["unit"]},
            {"scheme", o["scheme"].toString("catmull")}};
  }
  if (op == "poly.inspect") {
    int quads = 0, tris = 0;
    A v, f;
    for (int i = start; i < c.p.size() && i < start + count; i++)
      v.append(values(c.p[i] / u));
    for (int i = 0; i < c.faces.size(); i++) {
      auto &face = c.faces[i];
      quads += face.size() == 4;
      tris += face.size() == 3;
      if (i >= start && i < start + count) {
        A row;
        for (int j : face)
          row.append(j);
        f.append(row);
      }
    }
    double ratio = double(quads) / c.faces.size();
    return {{"fingerprint", c.hash()},
            {"level", l},
            {"start", start},
            {"unit", a["unit"]},
            {"vertices", v},
            {"faces", f},
            {"vertex_count", int(c.p.size())},
            {"face_count", int(c.faces.size())},
            {"quads", quads},
            {"triangles", tris},
            {"quad_ratio", ratio},
            {"pass", ratio >= real(a["min_quad_ratio"], 0, 0, 1) &&
                         c.faces.size() <= real(a["max_faces"], 1000000, 1)}};
  }
  if (op == "poly.loop") {
    A e;
    for (auto [x, y] : strip(c, parseEdge(a, c.p.size())))
      e.append(A{x, y});
    return {{"edges", e}, {"fingerprint", c.hash()}};
  }
  check(c.hash() == a["fingerprint"].toString(), "stale cage fingerprint");
  if (op == "poly.edit" || op == "retopo.relax") {
    check(layers.empty() || a["mode"] == "move" || op == "retopo.relax",
          "remove displacement layers before changing connectivity");
    auto original = c.p;
    if (op == "poly.edit")
      edit(c, a, u);
    else {
      auto target = existing(s, a["tool"].toString());
      QSet<int> pins;
      for (auto i : a["pins"].toArray())
        pins.insert(integer(i, 0, c.p.size() - 1));
      auto links = c.edges();
      QVector<Face> nearBy(c.p.size());
      for (auto [x, y] : links.keys()) {
        nearBy[x].append(y);
        nearBy[y].append(x);
      }
      int n = int(real(a["iterations"], 1, 1, 50));
      double strength = real(a["strength"], .5, 0, 1),
             snap = real(a["snap"], 1, 0, 1);
      for (int j = 0; j < n; j++) {
        auto normals = c.mesh().normals();
        auto before = c.p;
        for (int i = 0; i < c.p.size(); i++)
          if (!pins.contains(i)) {
            D avg{};
            for (int k : nearBy[i])
              avg += before[k];
            D d = avg / double(nearBy[i].size()) - before[i];
            c.p[i] += (d - normals[i] * la::dot(d, normals[i])) * strength;
          }
        projectPoints(c.p, target, snap, pins);
      }
    }
    if (!layers.empty()) {
      Cage base;
      base.read(o, 1);
      for (int i = 0; i < c.p.size(); i++)
        c.p[i] += base.p[i] - original[i];
    }
    c.save(o);
    return o;
  }
  check(layers.size() < 128, "layer budget");
  for (auto x : layers)
    check(x.toObject()["name"] != name, "duplicate layer");
  Surface raw = c.mesh();
  J report;
  if (op == "multires.sculpt") {
    a["require_effect"] = true;
    sculpt(M(), a, report, &raw);
  } else if (op == "multires.smooth")
    report = smoothCompute(raw, a);
  else
    throw std::runtime_error("unknown cage operation");
  A deltas;
  double maxD = 0;
  for (int i = 0; i < c.p.size(); i++) {
    D d = raw.p[i] - c.p[i];
    double r = la::length(d) / u;
    if (r <= 1e-15)
      continue;
    maxD = std::max(maxD, r);
    deltas.append(A{i, d.x, d.y, d.z});
  }
  check(!deltas.empty() && deltas.size() <= 250000,
        "empty or oversized displacement layer");
  if (a.contains("max_displacement"))
    check(maxD <= required(a, "max_displacement", 0),
          "displacement exceeds budget");
  layers.append(J{{"name", name},
                  {"opacity", 1},
                  {"level", l},
                  {"unit", a["unit"]},
                  {"maximum", maxD},
                  {"report", report},
                  {"deltas", deltas}});
  o["detail_layers"] = layers;
  return o;
}
