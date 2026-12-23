#include "dynamics.h"
#include "rayhost.h"
#include <QImageReader>
#include <iostream>
J auditImage(Scene &, J);
J encodeVideo(J, QString);
J interchange(const Scene &, QString, QString, J);
J sampleTrack(Scene &, J);
J rigTool(const Scene &, QString, J);
int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  std::ios::sync_with_stdio(false);
  std::string line;
  Scene scene;
  J current;
  bool valid = false;
  while (std::getline(std::cin, line)) {
    J result;
    try {
      J req = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
      J doc =
            req["reuse"].toBool() && valid ? current : req["scene"].toObject(),
        a = req["args"].toObject();
      check(doc["version"] == 1 && doc["objects"].isObject() &&
                doc["materials"].isObject(),
            "invalid project");
      if (!valid || current != doc) {
        valid = false;
        scene.build(doc);
        current = doc;
        valid = true;
      }
      scene.pose(num(a.value("frame")));
      QString op = req["op"].toString(), path = req["path"].toString();
      if (op == "audit_outputs") {
        bool passed = true;
        A results;
        auto paths = a["paths"].toArray(), frames = a["frames"].toArray();
        check(!paths.empty() && frames.size() == paths.size() &&
                  frames.size() <= 240,
              "invalid job manifest");
        for (int i = 0; i < paths.size(); i++) {
          auto row = frames[i].toObject();
          auto expected = row["sha256"].toString();
          auto compute = row["compute"].toObject();
          QFileInfo input(paths[i].toString());
          QImage image;
          if (input.isFile() && !input.isSymLink() &&
              input.size() <= 100000000) {
            QImageReader reader(input.absoluteFilePath(), "png");
            if (reader.size() ==
                QSize(row["width"].toInt(), row["height"].toInt()))
              image = reader.read().convertToFormat(QImage::Format_RGB32);
          }
          QString hash;
          if (!image.isNull())
            hash = QString::fromLatin1(
                QCryptographicHash::hash(
                    QByteArrayView((const char *)image.constBits(),
                                   image.sizeInBytes()),
                    QCryptographicHash::Sha256)
                    .toHex());
          bool valid =
              !hash.isEmpty() && hash == expected && compute["pass"].toBool() &&
              (!a.contains("backend") || a["backend"] == compute["backend"]) &&
              (!a["require_hardware"].toBool() ||
               compute["hardware"].toBool()) &&
              (!(a["require_verified"].toBool() || a.contains("max_error") ||
                 a.contains("max_rmse")) ||
               compute["verified"].toBool()) &&
              (!a.contains("max_error") || compute["max_error"].toDouble(2) <=
                                               real(a["max_error"], 0, 0, 1)) &&
              (!a.contains("max_rmse") ||
               compute["rmse"].toDouble(2) <= real(a["max_rmse"], 0, 0, 1));
          passed &= valid;
          results.append(J{{"frame", row["frame"]},
                           {"sha256", hash},
                           {"expected", expected},
                           {"pass", valid},
                           {"compute", compute}});
        }
        result = {{"frames", results}, {"pass", passed}};
      } else if (op == "render.device") {
        check(!a.contains("backend") || a["backend"] == "gpu" ||
                  a["backend"] == "dxr" || a["backend"] == "metal",
              "select gpu, metal or dxr");
        result = a["backend"] == "metal" ? ray::metalDevice()
                 : a["backend"] == "dxr" ? ray::dxrDevice()
                                         : ray::device();
        check(!a["require_hardware"].toBool() || result["hardware"].toBool(),
              "dedicated ray tracing hardware required");
      } else if (op.startsWith("simulation.") || op == "fluid.surface")
        result = dyn::run(scene, op, a);
      else if ((op == "glb" || op == "stl" || op == "export") &&
               a.contains("ids")) {
        auto selected = scene;
        QSet<QString> ids;
        for (auto v : a["ids"].toArray()) {
          check(v.isString() && !ids.contains(v.toString()),
                "invalid export id");
          ids.insert(v.toString());
        }
        check(!ids.empty(), "empty export selection");
        selected.meshes.removeIf([&](const Mesh &m) {
          return m.indices.empty() || !ids.contains(m.id);
        });
        check(selected.meshes.size() == ids.size(),
              "hidden or unknown export object");
        if (op == "export") {
          selected.exportObj(path);
          result = {{"path", path}};
        } else
          result = interchange(selected, op, path, a);
      } else if (op == "glb" || op == "stl")
        result = interchange(scene, op, path, a);
      else if (op == "encode")
        result = encodeVideo(a, path);
      else if (op == "rig.inspect" || op == "rig.solve")
        result = rigTool(scene, op, a);
      else if (op == "animation.sample")
        result = sampleTrack(scene, a);
      else if (op == "render.audit")
        result = auditImage(scene, a);
      else if (op == "material.sample")
        result = sampleMaterial(scene, a);
      else if (op.startsWith("poly.") || op.startsWith("multires.") ||
               op.startsWith("retopo."))
        result = cageTool(scene, op, a);
      else if (op.startsWith("uv."))
        result = atlasTool(scene, op, a);
      else if (op.startsWith("measure.") || op.startsWith("precision."))
        result = scene.measure(op, a);
      else if (op.startsWith("geometry.") || op == "sculpt.inspect" ||
               op == "modifier.inspect" || op == "procedural.inspect")
        result = inspectModel(scene, op, a);
      else if (op == "bake") {
        bool found = false;
        for (const auto &m : scene.meshes)
          if (m.id == a["id"].toString()) {
            found = true;
            check(m.triangles.size() <= 750000, "bake limit is 250000 faces");
            A vertices, faces;
            for (auto p : m.coordinates)
              vertices.append(values(p));
            for (int i = 0; i < m.triangles.size(); i += 3)
              faces.append(A{int(m.triangles[i]), int(m.triangles[i + 1]),
                             int(m.triangles[i + 2])});
            result = {
                {"kind", "mesh"}, {"vertices", vertices}, {"faces", faces}};
          }
        check(found, "object not found");
      } else if (op == "render") {
        J stats;
        auto img = render(scene, a, &stats);
        check(stats["pass"].toBool(),
              "GPU verification failed, use render.audit for details");
        QFile out(path);
        check(out.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
                  img.save(&out, "PNG"),
              "image write failed");
        result = {
            {"compute", stats},
            {"path", path},
            {"width", img.width()},
            {"height", img.height()},
            {"sha256", QString::fromLatin1(
                           QCryptographicHash::hash(
                               QByteArrayView((const char *)img.constBits(),
                                              img.sizeInBytes()),
                               QCryptographicHash::Sha256)
                               .toHex())}};
      } else if (op == "export") {
        scene.exportObj(path);
        result = {{"path", path}};
      } else if (op == "vertices") {
        bool found = false;
        for (auto &m : scene.meshes)
          if (m.id == a["id"].toString()) {
            found = true;
            int start = num(a["start"], 0, 0),
                end = std::min(int(m.points.size()),
                               start + int(num(a["count"], 128, 1, 2048)));
            A values;
            for (int j = start; j < end; j++) {
              J row{{"position", ::values(m.local(j))},
                    {"world", ::values(m.point(j))}};
              if (!m.uv.empty())
                row["uv"] = A{m.uv[j].x(), m.uv[j].y()};
              A weights;
              for (int k = 0; k < m.bones.size(); k++)
                weights.append(m.influences[j * m.bones.size() + k]);
              row["weights"] = weights;
              values.append(row);
            }
            result = {{"count", int(m.points.size())}, {"vertices", values}};
          }
        check(found, "unknown object");
      } else
        result = scene.stats;
      result = {{"ok", result}};
    } catch (const std::runtime_error &e) {
      result = {{"error", e.what()}};
    } catch (const std::exception &e) {
      result = {{"error", e.what()}};
    } catch (...) {
      result = {{"error", "unclassified native engine error"}};
    }
    std::cout
        << QJsonDocument(result).toJson(QJsonDocument::Compact).constData()
        << std::endl;
  }
}
