#pragma once
#include <QColor>
#include <QImage>
#include <QMatrix4x4>
#include <QVector2D>
#include <QVector3D>
#include <QtCore>
#include <manifold/common.h>
using V = QVector3D;
using J = QJsonObject;
using A = QJsonArray;
using Mat = QMatrix4x4;
inline void check(bool b, QString s) {
  if (!b)
    throw std::runtime_error(s.toStdString());
}
inline float num(QJsonValue v, float fallback = 0, float low = -1e6,
                 float high = 1e6) {
  if (v.isUndefined() || v.isNull())
    return fallback;
  check(v.isDouble() && v.toDouble() >= low && v.toDouble() <= high,
        "number out of range");
  return v.toDouble();
}
inline V vec(QJsonValue v, V fallback = {}) {
  if (v.isUndefined() || v.isNull())
    return fallback;
  auto a = v.toArray();
  check(a.size() == 3, "expected [x,y,z]");
  return {num(a[0]), num(a[1]), num(a[2])};
}
inline A arr(V v) { return {v.x(), v.y(), v.z()}; }
inline float dot(V a, V b) { return V::dotProduct(a, b); }
inline V cross(V a, V b) { return V::crossProduct(a, b); }
namespace la = manifold::la;
using D = manifold::vec3;
using Matrix = manifold::mat4;
inline double real(QJsonValue x, double fallback = 0, double low = -1e6,
                   double high = 1e6) {
  if (x.isUndefined() || x.isNull())
    return fallback;
  check(x.isDouble() && x.toDouble() >= low && x.toDouble() <= high,
        "invalid dimension or coordinate");
  return x.toDouble();
}
inline D xyz(QJsonValue x, D fallback = {}) {
  if (x.isNull() || x.isUndefined())
    return fallback;
  auto a = x.toArray();
  check(a.size() == 3 && a[0].isDouble() && a[1].isDouble() && a[2].isDouble(),
        "expected 3 finite coordinates");
  return {real(a[0]), real(a[1]), real(a[2])};
}
inline A values(D p) { return {p.x, p.y, p.z}; }
inline D mapped(const Matrix &m, D p, double w = 1) {
  return la::mul(m, manifold::vec4(p, w)).xyz();
}
struct Shading {
  V color;
  float rough, metal, emission;
};
struct Shader {
  struct Instruction {
    int op, a, b, factor;
    V value;
  };
  QVector<Instruction> code;
  QStringList order;
  int outputs[4] = {-1, -1, -1, -1};
  Shading base{};
  float transmission=0, ior=1.5f;
  Shader() = default;
  explicit Shader(J);
  Shading eval(V, V, V, J *report = nullptr) const;
};
struct Light {
  int kind;
  V position, direction, color;
  float radius, cone;
};
struct Mesh {
  Shader shader;
  QVector<D> coordinates;
  QVector<unsigned> triangles;
  Matrix transform = la::identity;
  D local(int i) const {
    if (bones.empty())
      return coordinates[i];
    auto p = points[i];
    return {p.x(), p.y(), p.z()};
  }
  D point(int i) const { return mapped(transform, local(i)); }
  QString id;
  QVector<V> points;
  QVector<unsigned> indices;
  V color;
  float metal, rough, emission;
  QString texture;
  Mat world;
  QVector<QVector2D> uv;
  QVector<manifold::vec2> corners;
  QImage paint;
  manifold::vec2 uvOrigin{};
  V sampleColor(manifold::vec2 uv, V color) const {
    if (paint.isNull())
      return color;
    auto q = uv - uvOrigin;
    QColor c = paint.pixelColor(
        std::clamp(int(q.x * paint.width()), 0, paint.width() - 1),
        std::clamp(int((1 - q.y) * paint.height()), 0, paint.height() - 1));
    return color * (1 - c.alphaF()) +
           V(c.redF(), c.greenF(), c.blueF()) * c.alphaF();
  }
  A bones;
  QVector<V> rest;
  QVector<float> influences;
  void bind(J);
  void deform(float);
  void unwrap(QString);
};
struct Scene {
  J gas;
  J doc, stats, diagnostics;
  QVector<Mesh> meshes;
  V eye, target, light;
  float fov, power, aperture, focus, ortho;
  QVector<Light> lights;
  void configureLights();
  void build(J project, float frame = 0);
  void pose(float frame);
  J measure(QString op, J args) const;
  void exportObj(QString path);
};
QImage render(Scene &, J,J* report=nullptr);
J sampleMaterial(const Scene &, J);
