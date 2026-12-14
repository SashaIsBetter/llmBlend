#pragma once
#include "scene.h"
#include <manifold/manifold.h>
using M = manifold::Manifold;
using Lookup = std::function<M(QString)>;
using Index = unsigned;
using Edge = std::pair<Index, Index>;
inline Edge edge(Index a, Index b) { return {std::min(a, b), std::max(a, b)}; }
inline double units(const J &o) {
  static const QMap<QString, double> table{{"m", 1},      {"cm", .01},
                                           {"mm", .001},  {"um", .000001},
                                           {"in", .0254}, {"ft", .3048}};
  double u = table.value(o.value("unit").toString("m"));
  check(u > 0, "unknown modeling unit");
  return u;
}
inline D safeNormal(D a) {
  double l = la::length(a);
  return l > 0 ? a / l : D{};
}
inline int integer(QJsonValue x, int low, int high) {
  int v = x.toInt(low - 1);
  check(v >= low && v <= high,
        QString("expected integer in [%1,%2]").arg(low).arg(high));
  return v;
}
inline double required(const J &o, QString k, double low = -1e6,
                       double high = 1e6) {
  check(o.value(k).isDouble(), "missing number " + k);
  return real(o.value(k), 0, low, high);
}
inline void validSolid(const M &m, QString label) {
  check(m.Status() == M::Error::NoError && !m.IsEmpty() &&
            m.NumTri() <= 2000000 && m.Volume() > 0,
        "invalid, oversized or empty solid: " + label);
}
struct Surface {
  QVector<D> p;
  QVector<unsigned> t;
  Surface() = default;
  explicit Surface(const M &m, double u = 1);
  M build(double u = 1) const;
  void tri(Index a, Index b, Index c) {
    t.append(a);
    t.append(b);
    t.append(c);
  }
  void quad(Index a, Index b, Index c, Index d) {
    tri(a, b, c);
    tri(a, c, d);
  }
  D normal(int f) const {
    int i = 3 * f;
    return la::cross(p[t[i + 1]] - p[t[i]], p[t[i + 2]] - p[t[i]]);
  }
  QVector<D> normals() const;
  QVector<QVector<Index>> neighbors() const;
  QString fingerprint() const;
  J topology() const;
  void refine(D center, double radius, double length, int levels);
};
M source(J);
M transformed(M, J);
M modify(M, J, Lookup);
M modelSource(const J &);
M modelOp(M, const J &, Lookup, J &);
M sculpt(M, const J &, J &, Surface *raw = nullptr);
M cageSource(J);
J cageTool(const Scene &, QString, J);
J atlasTool(const Scene &, QString, J);
void loadAtlas(Mesh &, J);
J smoothCompute(Surface &, J);
void projectPoints(QVector<D> &, const Surface &, double, const QSet<int> &);
M graph(const J &, Lookup, J &);
J inspectModel(const Scene &, QString, const J &);
double noise3(D p, int seed, int octaves);
M shrinkwrap(M, M, const J &);
M remesh(const Surface &, const J &);
J compareSurfaces(const Surface &, const Surface &, const J &);
