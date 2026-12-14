#pragma once
#include "model.h"
namespace dyn {
inline QVector<float> gasData(J e) {
  auto dims = e["counts"].toArray();
  int n = integer(e["count"], 1, 1500000);
  check(dims.size() == 3 && integer(dims[0], 4, 192) *
                                    integer(dims[1], 4, 192) *
                                    integer(dims[2], 4, 192) ==
                                n,
        "gas dimensions");
  auto bytes = QByteArray::fromBase64(e["data"].toString().toLatin1());
  check(bytes.size() == n * 16, "bad gas buffer");
  QVector<float> out(4 * n);
  memcpy(out.data(), bytes.constData(), bytes.size());
  return out;
}
inline int whole(const J &o, QString k, int fallback, int lo, int hi) {
  return o.contains(k) ? integer(o[k], lo, hi) : fallback;
}
inline double norm2(D v) { return la::dot(v, v); }
inline QString digest(const J &v) {
  return QCryptographicHash::hash(
             QJsonDocument(v).toJson(QJsonDocument::Compact),
             QCryptographicHash::Sha256)
      .toHex();
}
inline J config(const J &doc) {
  auto d = doc["dynamics"].toObject();
  d.remove("cache");
  return d;
}
inline J cache(const J &doc) {
  return doc["dynamics"].toObject().value("cache").toObject();
}
inline QString binding(const J &doc) {
  auto d = config(doc);
  J sources;
  auto objects = doc["objects"].toObject();
  for (auto name : d["bodies"].toObject().keys()) {
    J obj = objects[name].toObject();
    for (auto key : {"material", "atlases", "active_atlas", "hidden", "plane",
                     "reference"})
      obj.remove(key);
    sources[name] = obj;
  }
  d["sources"] = sources;
  return digest(d);
}
struct Step {
  int first, last, fps, sub;
  D gravity;
  double dt;
  Step(const J &cfg, const J &a) {
    J world = cfg["world"].toObject();
    first = whole(a, "start", 0, 0, 100000);
    last = whole(a, "end", first, first, first + 1200);
    fps = whole(world, "fps", 24, 1, 240);
    sub = whole(world, "substeps", 4, 1, 128);
    gravity = xyz(world["gravity"], {0, 0, -9.80665});
    dt = 1. / fps / sub;
  }
};
inline A pack(const QVector<D> &p, const QVector<D> &v) {
  static_assert(sizeof(D) == 24);
  auto bytes = [](const QVector<D> &x) {
    return QString::fromLatin1(
        QByteArray::fromRawData((const char *)x.constData(), x.size() * 24)
            .toBase64());
  };
  return {bytes(p), bytes(v)};
}
inline QVector<D> unpack(const J &o, int slot = 0) {
  auto b = QByteArray::fromBase64(
      o["data"].toArray().at(slot).toString().toLatin1());
  int n = integer(o["count"], 1, 50000);
  check(b.size() == n * 24, "invalid simulation buffer");
  QVector<D> result(n);
  memcpy(result.data(), b.constData(), b.size());
  return result;
}
inline J frame(const J &cache, int n) {
  auto frames = cache["frames"].toArray();
  int i = n - cache["start"].toInt();
  check(i >= 0 && i < frames.size(), "frame outside bake");
  return frames.at(i).toObject();
}
inline J field(const J &f, QString id) {
  auto r = f["fields"].toObject().value(id);
  check(r.isObject(), "unknown field");
  return r.toObject();
}
void rigid(const Scene &, const Step &, QVector<J> &);
using Contact = std::function<D(QString, D &, D &, double, double, double)>;
using Advance = std::function<void(J *, const Contact &)>;
Advance particleStepper(const Scene &, const Step &);
J run(Scene &, QString, J);
void bind(const Scene &);
Surface surface(const J &, J);
void display(Scene &, const J &);
Matrix bodyMatrix(const J &, D);
} // namespace dyn
