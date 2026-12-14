#include "model.h"
namespace {
template <class T> void push(QByteArray &bytes, T value) {
  bytes.append(reinterpret_cast<const char *>(&value), sizeof(value));
}
void append3(QByteArray &bytes, D p) {
  for (int i = 0; i < 3; i++)
    push(bytes, float(p[i]));
}
void pad(QByteArray &bytes, char ch = 0) {
  while (bytes.size() % 4)
    bytes.append(ch);
}
double linear(double x) {
  return x <= .04045 ? x / 12.92 : pow((x + .055) / 1.055, 2.4);
}
} // namespace
J interchange(const Scene &scene, QString kind, QString path, J args) {
  static_assert(Q_BYTE_ORDER == Q_LITTLE_ENDIAN);
  int faces = 0;
  for (auto &m : scene.meshes)
    faces += m.indices.size() / 3;
  check(faces > 0, "no visible triangles");
  QByteArray file, bin;
  A nodes, meshes, views, access, materials, images, textures, roots;
  bool stl = kind == "stl";
  if (stl) {
    file = QByteArray(80, 0);
    file.replace(0, 11, "llmBlend mm");
    push(file, quint32(faces));
  }
  auto view = [&](const QByteArray &data, bool vertex) {
    pad(bin);
    J record{{"buffer", 0},
             {"byteOffset", int(bin.size())},
             {"byteLength", int(data.size())}};
    if (vertex)
      record["target"] = 34962;
    views.append(record);
    bin.append(data);
    return int(views.size() - 1);
  };
  for (auto &m : scene.meshes) {
    if (m.indices.empty())
      continue;
    bool reverse = la::dot(mapped(m.transform, D(1, 0, 0), 0),
                           la::cross(mapped(m.transform, D(0, 1, 0), 0),
                                     mapped(m.transform, D(0, 0, 1), 0))) < 0;
    QByteArray positions, normals, coords;
    D lo(INFINITY), hi(-INFINITY);
    bool atlas = !m.corners.empty();
    int tile = scene.doc["objects"]
                   .toObject()[m.id]
                   .toObject()["atlases"]
                   .toObject()
                   .value(scene.doc["objects"]
                              .toObject()[m.id]
                              .toObject()["active_atlas"]
                              .toString())
                   .toObject()["tile"]
                   .toInt(1001) -
               1001;
    for (int i = 0; i < m.indices.size(); i += 3) {
      D xyz[3];
      int order[] = {i, i + (reverse ? 2 : 1), i + (reverse ? 1 : 2)};
      for (int j = 0; j < 3; j++) {
        D p = m.point(m.indices[order[j]]);
        auto q = stl ? p * 1000. : D(p.x, p.z, -p.y);
        xyz[j] = D(float(q.x), float(q.y), float(q.z));
        for (int k = 0; k < 3; k++) {
          lo[k] = std::min(lo[k], xyz[j][k]);
          hi[k] = std::max(hi[k], xyz[j][k]);
        }
      }
      D normal = safeNormal(la::cross(xyz[1] - xyz[0], xyz[2] - xyz[0]));
      check(la::length(normal) > .9,
            "collapsed triangle after float32 conversion");
      if (stl) {
        append3(file, normal);
        for (auto p : xyz)
          append3(file, p);
        push(file, quint16(0));
        continue;
      }
      for (int j = 0; j < 3; j++) {
        append3(positions, xyz[j]);
        append3(normals, normal);
        if (atlas) {
          auto u = m.corners[order[j]];
          push(coords, float(u.x - tile % 10));
          push(coords, float(1 - (u.y - tile / 10)));
        }
      }
    }
    if (stl)
      continue;
    auto attribute = [&](const QByteArray &data, int dim, bool bounds = false) {
      J item{{"componentType", 5126},
             {"bufferView", view(data, true)},
             {"type", dim == 3 ? "VEC3" : "VEC2"},
             {"count", int(m.indices.size())}};
      if (bounds) {
        item["min"] = values(lo);
        item["max"] = values(hi);
      }
      access.append(item);
      return int(access.size() - 1);
    };
    J attr{{"POSITION", attribute(positions, 3, true)},
           {"NORMAL", attribute(normals, 3)}};
    J pbr{{"metallicFactor", m.metal}, {"roughnessFactor", m.rough}};
    if (atlas) {
      attr["TEXCOORD_0"] = attribute(coords, 2);
      J bake{{"id", m.id}, {"mode", "albedo"}};
      if (args.contains("resolution"))
        bake["resolution"] = args["resolution"];
      auto tex = atlasTool(scene, "uv.bake", bake);
      auto bytes =
          QByteArray::fromBase64(tex["png_base64"].toString().toLatin1());
      images.append(
          J{{"mimeType", "image/png"}, {"bufferView", view(bytes, false)}});
      textures.append(J{{"source", int(images.size() - 1)}, {"sampler", 0}});
      pbr["baseColorTexture"] = J{{"index", int(textures.size() - 1)}};
    } else
      pbr["baseColorFactor"] =
          A{linear(m.color.x()), linear(m.color.y()), linear(m.color.z()), 1};
    materials.append(J{{"name", m.id}, {"pbrMetallicRoughness", pbr}});
    J primitive{{"attributes", attr}, {"material", int(materials.size() - 1)}};
    meshes.append(J{{"name", m.id}, {"primitives", A{primitive}}});
    roots.append(int(nodes.size()));
    nodes.append(J{{"name", m.id}, {"mesh", int(meshes.size() - 1)}});
    check(bin.size() <= 512000000, "GLB exceeds size limit");
  }
  if (!stl) {
    pad(bin);
    J doc{{"asset", J{{"version", "2.0"}, {"generator", "llmBlend"}}},
          {"scene", 0},
          {"scenes", A{J{{"nodes", roots}}}},
          {"nodes", nodes},
          {"meshes", meshes},
          {"accessors", access},
          {"bufferViews", views},
          {"buffers", A{J{{"byteLength", int(bin.size())}}}},
          {"materials", materials}};
    if (!images.empty()) {
      doc["images"] = images;
      doc["textures"] = textures;
      doc["samplers"] = A{J{{"magFilter", 9729},
                            {"minFilter", 9729},
                            {"wrapS", 33071},
                            {"wrapT", 33071}}};
    }
    QByteArray json = QJsonDocument(doc).toJson(QJsonDocument::Compact);
    pad(json, ' ');
    file = "glTF";
    push(file, quint32(2));
    push(file, quint32(28 + json.size() + bin.size()));
    push(file, quint32(json.size()));
    file += "JSON";
    file += json;
    push(file, quint32(bin.size()));
    file.append("BIN\0", 4);
    file += bin;
  }
  QFile out(path);
  check(out.open(QIODevice::WriteOnly | QIODevice::NewOnly),
        "cannot open export");
  check(out.write(file) == file.size() && out.flush(), "export failed");
  return {{"path", path},
          {"format", kind},
          {"triangles", faces},
          {"textures", int(images.size())},
          {"unit", stl ? "mm" : "m"},
          {"bytes", int(file.size())},
          {"sha256", QString::fromLatin1(QCryptographicHash::hash(
                                             file, QCryptographicHash::Sha256)
                                             .toHex())}};
}
