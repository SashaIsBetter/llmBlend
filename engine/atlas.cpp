#include "model.h"
#include <QPainter>
J projectUV(const Surface &, const QVector<manifold::vec2> &, J);
namespace {
using U = manifold::vec2;
using Pair = std::pair<int, int>;
Pair key(int i, int j) { return {std::min(i, j), std::max(i, j)}; }
double det(U a, U b) { return a.x * b.y - a.y * b.x; }
U uv(QJsonValue x) {
  auto v = x.toArray();
  check(v.size() == 2 && v[0].isDouble() && v[1].isDouble(),
        "UV requires two numbers");
  return {real(v[0]), real(v[1])};
}
A pair(U p) { return {p.x, p.y}; }
Surface surface(const Mesh &m) {
  Surface s;
  s.p = m.coordinates;
  s.t = m.triangles;
  return s;
}
QVector<U> readCoords(J data, const Surface &s) {
  check(data["mesh"] == s.fingerprint(),
        "UV source changed, remove set before geometry edits");
  if (data["uv64"].isString()) {
    QByteArray bytes =
        QByteArray::fromBase64(data["uv64"].toString().toLatin1());
    check(bytes.size() == s.t.size() * 16, "UV buffer mismatch");
    QVector<U> result(s.t.size());
    static_assert(sizeof(U) == 16);
    memcpy(result.data(), bytes.constData(), bytes.size());
    for (auto v : result)
      check(std::abs(v.x) <= 1e6 && std::abs(v.y) <= 1e6, "invalid UV");
    return result;
  }
  auto a = data["corners"].toArray();
  check(a.size() == s.t.size(), "UV corner count mismatch");
  QVector<U> u;
  for (auto v : a)
    u.append(uv(v));
  return u;
}
QString fingerprint(J data) {
  return QCryptographicHash::hash(
             QJsonDocument(data).toJson(QJsonDocument::Compact),
             QCryptographicHash::Sha256)
      .toHex();
}
QImage painted(J data) {
  int n = integer(data["resolution"], 8, 4096),
      tile = integer(data["tile"], 1001, 1999);
  U base((tile - 1001) % 10, (tile - 1001) / 10);
  auto marks = data["marks"].toArray();
  check(marks.size() <= 2048, "paint stroke budget");
  QImage image(n, n, QImage::Format_ARGB32_Premultiplied);
  image.fill(0);
  QPainter painter(&image);
  painter.setRenderHint(QPainter::Antialiasing);
  qint64 budget = 0;
  for (auto item : marks) {
    auto mark = item.toObject();
    bool erase = mark["erase"].toBool();
    QColor color(mark["color"].toString(erase ? "#ffffff" : ""));
    check(color.isValid(), "paint color");
    color.setAlphaF(real(mark["opacity"], 1, 0, 1));
    auto path = mark["path"].toArray();
    check(!path.empty(), "empty paint path");
    double r = required(mark, "radius", .25, n),
           hard = real(mark["hardness"], 1, 0, 1);
    painter.setCompositionMode(erase ? QPainter::CompositionMode_DestinationOut
                                     : QPainter::CompositionMode_SourceOver);
    painter.setPen(Qt::NoPen);
    U prev{};
    for (int k = 0; k < path.size(); k++) {
      U pt = (uv(path.at(k)) - base) * double(n);
      pt.y = n - pt.y;
      check(pt.x >= 0 && pt.x <= n && pt.y >= 0 && pt.y <= n,
            "paint outside tile");
      if (!k)
        prev = pt;
      int steps =
          std::max(1, int(ceil(la::length(pt - prev) / std::max(.5, r * .3))));
      budget += qint64(steps) * (16 + int(r * r));
      check(budget < 50000000, "paint budget");
      for (int j = 1; j <= steps; j++) {
        U q = prev + (pt - prev) * (double(j) / steps);
        QPointF center(q.x, q.y);
        if (hard == 1)
          painter.setBrush(color);
        else {
          QRadialGradient g(center, r);
          g.setColorAt(0, color);
          g.setColorAt(hard, color);
          auto clear = color;
          clear.setAlpha(0);
          g.setColorAt(1, clear);
          painter.setBrush(g);
        }
        painter.drawEllipse(center, r, r);
      }
      prev = pt;
    }
  }
  painter.end();
  return image;
}
struct Rect {
  U lo{INFINITY, INFINITY}, hi = -lo;
  void add(U p) {
    lo.x = std::min(lo.x, p.x);
    lo.y = std::min(lo.y, p.y);
    hi.x = std::max(hi.x, p.x);
    hi.y = std::max(hi.y, p.y);
  }
};
struct Map {
  Surface s;
  QVector<U> p;
  QVector<int> chart;
  int charts = 0, res = 1024, tile = 1001;
  A seams;
  U origin() const {
    return {double((tile - 1001) % 10), double((tile - 1001) / 10)};
  }
  void generate(J a) {
    int n = s.t.size() / 3;
    QVector<D> normals;
    QMap<Pair, int> edges;
    QSet<Pair> cuts;
    seams = a["seams"].toArray();
    for (auto v : seams) {
      auto r = v.toArray();
      check(r.size() == 2, "seams require vertex pairs");
      cuts.insert(key(integer(r[0], 0, s.p.size() - 1),
                      integer(r[1], 0, s.p.size() - 1)));
    }
    QVector<QVector<int>> adj(n), barrier(n);
    for (int i = 0; i < n; i++) {
      D norm = safeNormal(s.normal(i));
      check(la::length(norm) > .9, "degenerate triangle");
      if (a["box"].toBool()) {
        int k = 0;
        for (int j = 1; j < 3; j++)
          if (std::abs(norm[j]) > std::abs(norm[k]))
            k = j;
        double sign = norm[k] > 0 ? 1 : -1;
        norm = D{};
        norm[k] = sign;
      }
      normals.append(norm);
      for (int k = 0; k < 3; k++) {
        auto e = key(s.t[i * 3 + k], s.t[i * 3 + (k + 1) % 3]);
        if (edges.contains(e)) {
          int other = edges[e];
          auto &list = cuts.contains(e) ? barrier : adj;
          list[i].append(other);
          list[other].append(i);
        } else
          edges[e] = i;
      }
    }
    for (auto e : cuts)
      check(edges.contains(e), "unknown seam");
    chart.fill(-1, n);
    p.resize(n * 3);
    double threshold = std::cos(real(a["angle"], 45, 0, 89) * M_PI / 180.);
    for (int i = 0; i < n; i++)
      if (chart[i] < 0) {
        D z = normals[i],
          x = safeNormal(
              la::cross(std::abs(z.z) < .9 ? D(0, 0, 1) : D(0, 1, 0), z)),
          y = la::cross(z, x);
        QVector<int> queue{i};
        chart[i] = charts;
        for (int q = 0; q < queue.size(); q++) {
          int f = queue[q];
          for (int j = 0; j < 3; j++) {
            auto v = s.p[s.t[f * 3 + j]];
            p[f * 3 + j] = U(la::dot(v, x), la::dot(v, y));
          }
          for (int g : adj[f])
            if (chart[g] < 0 && la::dot(normals[g], z) >= threshold - 1e-12) {
              bool blocked = false;
              for (int h : barrier[g])
                if (chart[h] == charts)
                  blocked = true;
              if (!blocked) {
                chart[g] = charts;
                queue.append(g);
              }
            }
        }
        charts++;
      }
  }
  void unpack(J data) {
    p = readCoords(data, s);
    charts = integer(data["charts"], 1, s.t.size() / 3);
    res = integer(data["resolution"], 8, 32768);
    tile = integer(data["tile"], 1001, 1999);
    seams = data["seams"].toArray();
    for (auto v : data["chart"].toArray())
      chart.append(integer(v, 0, charts - 1));
    check(chart.size() * 3 == p.size(), "missing charts");
  }
  J save() {
    A ids;
    QString corners = QString::fromLatin1(
        QByteArray::fromRawData((const char *)p.constData(), p.size() * 16)
            .toBase64());
    for (int i : chart)
      ids.append(i);
    return {{"uv64", corners},        {"chart", ids},      {"charts", charts},
            {"seams", seams},         {"resolution", res}, {"tile", tile},
            {"mesh", s.fingerprint()}};
  }
  double area(int i) const {
    return .5 * det(p[3 * i + 1] - p[3 * i], p[3 * i + 2] - p[3 * i]);
  }
  void pack(J a) {
    if (a.contains("resolution"))
      res = integer(a["resolution"], 8, 32768);
    if (a.contains("tile"))
      tile = integer(a["tile"], 1001, 1999);
    double pad = real(a["padding"], 2, 0) / res;
    QVector<Rect> box(charts);
    QVector<double> uvArea(charts), area3(charts), scale(charts);
    for (int i = 0; i < chart.size(); i++) {
      int j = chart[i];
      uvArea[j] += std::abs(area(i));
      area3[j] += la::length(s.normal(i)) * .5;
      for (int k = 0; k < 3; k++)
        box[j].add(p[3 * i + k]);
    }
    int columns = int(ceil(sqrt(double(charts)))),
        rows = (charts + columns - 1) / columns;
    U cell(1. / columns, 1. / rows);
    double limit = INFINITY;
    for (int j = 0; j < charts; j++) {
      check(uvArea[j] > 0 && area3[j] > 0, "collapsed chart, regenerate atlas");
      scale[j] = sqrt(area3[j] / uvArea[j]);
      U size = (box[j].hi - box[j].lo) * scale[j];
      limit = std::min(
          {limit, (cell.x - 2 * pad) / size.x, (cell.y - 2 * pad) / size.y});
    }
    double density = a.contains("density")
                         ? required(a, "density", 1e-12, 1e12) / res
                         : limit;
    check(density > 0 && density <= limit + 1e-12,
          "density or padding exceeds chart cell, increase resolution or "
          "reduce padding");
    for (int i = 0; i < p.size(); i++) {
      int j = chart[i / 3];
      U center = (box[j].lo + box[j].hi) * .5;
      p[i] = origin() +
             U((j % columns + .5) * cell.x, (j / columns + .5) * cell.y) +
             (p[i] - center) * (scale[j] * density);
    }
  }
  void edit(J a) {
    if (a.contains("chart")) {
      int j = integer(a["chart"], 0, charts - 1);
      U offset = a.contains("offset") ? uv(a["offset"]) : U{};
      double angle = real(a["angle"]) * M_PI / 180.,
             scale = real(a["scale"], 1, 1e-10);
      Rect rect;
      for (int k = 0; k < p.size(); k++)
        if (chart[k / 3] == j)
          rect.add(p[k]);
      U center = (rect.lo + rect.hi) * .5;
      for (int k = 0; k < p.size(); k++)
        if (chart[k / 3] == j) {
          U v = (p[k] - center) * scale;
          p[k] = center + offset +
                 U(cos(angle) * v.x - sin(angle) * v.y,
                   sin(angle) * v.x + cos(angle) * v.y);
        }
    } else
      check(!a["changes"].toArray().empty(), "provide changes or chart");
    for (auto v : a["changes"].toArray()) {
      auto m = v.toObject();
      p[3 * integer(m["face"], 0, chart.size() - 1) +
        integer(m["corner"], 0, 2)] = uv(m["uv"]);
    }
  }
  bool overlaps(int i, int j) const {
    // Separating axes of both triangles. A shared edge has zero penetration.
    for (int face : {i, j})
      for (int k = 0; k < 3; k++) {
        U base = p[face * 3 + k], d = p[face * 3 + (k + 1) % 3] - base;
        double al = INFINITY, ah = -INFINITY, bl = INFINITY, bh = -INFINITY;
        for (int l = 0; l < 3; l++) {
          double x = det(d, p[3 * i + l] - base),
                 y = det(d, p[3 * j + l] - base);
          al = std::min(al, x);
          ah = std::max(ah, x);
          bl = std::min(bl, y);
          bh = std::max(bh, y);
        }
        if (std::min(ah, bh) - std::max(al, bl) <= 1e-12 * la::length(d))
          return false;
      }
    return true;
  }
  J audit(J a) const {
    int n = chart.size(), start = int(real(a["start"], 0, 0)),
        count = int(real(a["count"], 64, 1, 1024));
    QVector<Rect> boxes(n);
    QVector<int> order;
    A items, witnesses;
    int outside = 0, flips = 0, zero = 0, pairs = 0;
    double total = 0, minDensity = INFINITY, maxDensity = 0, maxStretch = 0;
    for (int i = 0; i < n; i++) {
      double signedArea = area(i), area3 = .5 * la::length(s.normal(i));
      check(area3 > 0, "degenerate mesh");
      double density = res * sqrt(std::abs(signedArea) / area3);
      minDensity = std::min(minDensity, density);
      maxDensity = std::max(maxDensity, density);
      total += std::abs(signedArea);
      flips += signedArea < 0;
      zero += std::abs(signedArea) <= 1e-16;
      for (int k = 0; k < 3; k++)
        boxes[i].add(p[i * 3 + k]);
      auto box = boxes[i];
      order.append(i);
      U base = origin();
      outside += box.lo.x < base.x - 1e-12 || box.lo.y < base.y - 1e-12 ||
                 box.hi.x > base.x + 1 + 1e-12 || box.hi.y > base.y + 1 + 1e-12;
      D e = s.p[s.t[3 * i + 1]] - s.p[s.t[3 * i]],
        f = s.p[s.t[3 * i + 2]] - s.p[s.t[3 * i]];
      U x = (p[3 * i + 1] - p[3 * i]) / la::length(e),
        y = (p[3 * i + 2] - p[3 * i] - x * la::dot(safeNormal(e), f)) *
            (la::length(e) / (2 * area3));
      double trace = la::dot(x, x) + la::dot(y, y),
             product = std::abs(det(x, y));
      double stretch =
          product > 0
              ? (trace +
                 sqrt(std::max(0., trace * trace - 4 * product * product))) /
                    (2 * product)
              : 1e30;
      maxStretch = std::max(maxStretch, stretch);
      if (i >= start && i < start + count)
        items.append(
            J{{"face", i},
              {"chart", chart[i]},
              {"uv", A{pair(p[3 * i]), pair(p[3 * i + 1]), pair(p[3 * i + 2])}},
              {"stretch", stretch},
              {"density", density},
              {"signed_area", signedArea}});
    }
    std::sort(order.begin(), order.end(),
              [&](int i, int j) { return boxes[i].lo.x < boxes[j].lo.x; });
    int tests = 0;
    for (int a = 0; a < n; a++) {
      int i = order[a];
      for (int b = a + 1; b < n; b++) {
        int j = order[b];
        if (boxes[j].lo.x >= boxes[i].hi.x)
          break;
        check(++tests <= 50000000, "overlap scan budget exceeded");
        if (boxes[i].hi.y <= boxes[j].lo.y || boxes[j].hi.y <= boxes[i].lo.y)
          continue;
        if (overlaps(i, j)) {
          pairs++;
          if (witnesses.size() < 32)
            witnesses.append(A{i, j});
        }
      }
    }
    bool clean = !(pairs || zero || flips || outside);
    bool pass = (!a["strict"].toBool() || clean) &&
                (!a.contains("max_stretch") ||
                 maxStretch <= required(a, "max_stretch", 1, 1e30)) &&
                minDensity >= real(a["min_density"], 0, 0, 1e15) &&
                maxDensity <= real(a["max_density"], 1e30, 0, 1e30);
    return {{"items", items},
            {"triangles", n},
            {"charts", charts},
            {"seams", seams},
            {"tile", tile},
            {"resolution", res},
            {"flipped", flips},
            {"collapsed", zero},
            {"outside", outside},
            {"overlap_pairs", pairs},
            {"overlap_examples", witnesses},
            {"sum_uv_area", total},
            {"max_stretch", maxStretch},
            {"min_density", minDensity},
            {"max_density", maxDensity},
            {"clean", clean},
            {"pass", pass}};
  }
  J bake(J a, const Mesh *mesh = nullptr) {
    check(audit({})["clean"].toBool(), "repair UV layout before baking");
    int n = a.contains("resolution") ? integer(a["resolution"], 8, 2048)
                                     : std::min(res, 2048);
    QString mode = a["mode"].toString("normal");
    check(mode == "normal" || mode == "chart" || mode == "position" ||
              (mode == "albedo" && mesh),
          "unknown bake mode");
    QImage img(n, n, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    D lo(INFINITY), hi(-INFINITY);
    for (auto v : s.p)
      for (int k = 0; k < 3; k++) {
        lo[k] = std::min(lo[k], v[k]);
        hi[k] = std::max(hi[k], v[k]);
      }
    int written = 0;
    for (int i = 0; i < chart.size(); i++) {
      U a = (p[3 * i] - origin()) * double(n),
        b = (p[3 * i + 1] - origin()) * double(n),
        c = (p[3 * i + 2] - origin()) * double(n);
      Rect box;
      box.add(a);
      box.add(b);
      box.add(c);
      D normal = safeNormal(s.normal(i)) * .5 + D(.5);
      QColor color = mode == "chart"
                         ? QColor::fromHsv(chart[i] * 137 % 360, 171, 225)
                         : QColor::fromRgbF(normal.x, normal.y, normal.z);
      for (int y = std::max(0, int(box.lo.y));
           y < std::min(n, int(ceil(box.hi.y))); y++)
        for (int x = std::max(0, int(box.lo.x));
             x < std::min(n, int(ceil(box.hi.x))); x++) {
          U q = U(x + .5, y + .5) - a;
          double w = det(b - a, c - a), u = det(q, c - a) / w,
                 v = det(b - a, q) / w;
          if (u < 0 || v < 0 || u + v > 1)
            continue;
          if (mode == "albedo") {
            D pos = s.p[s.t[3 * i]] * (1 - u - v) + s.p[s.t[3 * i + 1]] * u +
                    s.p[s.t[3 * i + 2]] * v;
            D norm = safeNormal(s.normal(i));
            U tex = origin() + U((x + .5) / n, (y + .5) / n);
            V base = mesh->shader
                         .eval(V(pos.x, pos.y, pos.z),
                               V(norm.x, norm.y, norm.z), V(tex.x, tex.y, 0))
                         .color;
            V rgb = mesh->sampleColor(tex, base);
            color = QColor::fromRgbF(rgb.x(), rgb.y(), rgb.z());
          }
          if (mode == "position") {
            D point = (s.p[s.t[3 * i]] * (1 - u - v) + s.p[s.t[3 * i + 1]] * u +
                       s.p[s.t[3 * i + 2]] * v - lo) /
                      (hi - lo);
            color = QColor::fromRgbF(point.x, point.y, point.z);
          }
          if (!img.pixel(x, n - 1 - y))
            written++;
          img.setPixel(x, n - 1 - y, color.rgba());
        }
    }
    // Bleed boundary colors one texel into the gutter for bilinear samplers.
    if (mode == "albedo") {
      const QImage src = img;
      for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
          if (!qAlpha(src.pixel(x, y))) {
            for (auto d :
                 {QPoint(-1, 0), QPoint(1, 0), QPoint(0, 1), QPoint(0, -1)}) {
              QPoint q = QPoint(x, y) + d;
              if (src.valid(q) && qAlpha(src.pixel(q))) {
                img.setPixel(x, y, src.pixel(q));
                break;
              }
            }
          }
    }
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    check(img.save(&buf, "PNG"), "PNG encoding failed");
    return {{"mode", mode},
            {"tile", tile},
            {"resolution", n},
            {"covered_pixels", written},
            {"png_base64", QString::fromLatin1(bytes.toBase64())},
            {"min_m", values(lo)},
            {"max_m", values(hi)}};
  }
};
} // namespace
void loadAtlas(Mesh &m, J o) {
  auto data =
      o["atlases"].toObject().value(o["active_atlas"].toString()).toObject();
  if (!data["marks"].toArray().empty()) {
    m.paint = painted(data);
    int t = data["tile"].toInt() - 1001;
    m.uvOrigin = U(t % 10, t / 10);
  }
  m.corners = readCoords(
      o["atlases"].toObject().value(o["active_atlas"].toString()).toObject(),
      surface(m));
}
J atlasTool(const Scene &scene, QString op, J a) {
  QString id = a["id"].toString();
  J o = scene.doc["objects"].toObject().value(id).toObject(),
    sets = o["atlases"].toObject();
  QString name = a["name"].toString(o.value("active_atlas").toString());
  Map map;
  for (auto &m : scene.meshes)
    if (m.id == id)
      map.s = surface(m);
  check(!map.s.p.empty(), "missing object");
  check(map.s.t.size() <= 750000, "atlas triangle budget");
  if (op == "uv.select") {
    check(sets.contains(name), "missing set");
    if (a["remove"].toBool()) {
      sets.remove(name);
      if (o.value("active_atlas") == name)
        o.remove("active_atlas");
    } else
      o["active_atlas"] = name;
    o["atlases"] = sets;
    return o;
  }
  if (op == "uv.atlas") {
    check(map.s.fingerprint() == a["fingerprint"].toString(),
          "stale geometry fingerprint");
    check(sets.value(name).toObject()["marks"].toArray().empty(),
          "reset paint before regenerating");
    map.generate(a);
    map.pack(a);
  } else {
    check(sets.contains(name), "missing set");
    auto data = sets[name].toObject();
    map.unpack(data);
    if (op == "uv.project") {
      auto r = projectUV(map.s, map.p, a);
      r["fingerprint"] = fingerprint(data);
      r["resolution"] = map.res;
      return r;
    }
    if (op == "uv.inspect") {
      auto r = map.audit(a);
      r["marks"] = data.value("marks").toArray();
      r["sets"] = A::fromStringList(sets.keys());
      r["name"] = name;
      r["active"] = o["active_atlas"];
      r["fingerprint"] = fingerprint(data);
      return r;
    }
    if (op == "uv.bake" && a["mode"] == "paint") {
      auto img = painted(data);
      QByteArray png;
      QBuffer b(&png);
      b.open(QIODevice::WriteOnly);
      check(img.save(&b, "PNG"), "paint bake failed");
      return {{"png_base64", QString::fromLatin1(png.toBase64())},
              {"resolution", img.width()},
              {"tile", map.tile}};
    }
    if (op == "uv.bake") {
      if (a["mode"] == "albedo")
        check(o.value("active_atlas") == name,
              "activate the set before baking albedo");
      for (auto &mesh : scene.meshes)
        if (mesh.id == id)
          return map.bake(a, &mesh);
    }
    check(a["fingerprint"] == fingerprint(data), "stale UV fingerprint");
    if (op == "uv.paint") {
      check(map.audit({})["clean"].toBool(), "repair atlas before painting");
      A marks = a["reset"].toBool() ? A{} : data["marks"].toArray();
      for (auto m : a["marks"].toArray())
        marks.append(m);
      data["marks"] = marks;
      sets[name] = data;
      o["atlases"] = sets;
      o["active_atlas"] = name;
      return o;
    }
    check(data["marks"].toArray().empty(),
          "reset paint before repacking or editing UVs");
    if (op == "uv.pack")
      map.pack(a);
    else if (op == "uv.edit")
      map.edit(a);
    else
      throw std::runtime_error("unknown atlas command");
  }
  sets[name] = map.save();
  o["atlases"] = sets;
  o["active_atlas"] = name;
  return o;
}
