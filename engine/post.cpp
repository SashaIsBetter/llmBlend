#include "model.h"
#include <QPainter>
namespace {
QPointF xy(QJsonValue x) {
  auto a = x.toArray();
  check(a.size() == 2 && a.at(0).isDouble() && a.at(1).isDouble(),
        "expected XY pair");
  return {real(a[0], 0, -1000, 1000), real(a[1], 0, -1000, 1000)};
}
QImage blur(QImage image, int radius) {
  for (int axis = 0; axis < 2; axis++) {
    int w = axis ? image.height() : image.width(),
        h = axis ? image.width() : image.height();
    QImage out(image.size(), QImage::Format_RGB32);
    for (int y = 0; y < h; y++) {
      int r = 0, g = 0, b = 0;
      auto add = [&](int x, int sign) {
        x = std::clamp(x, 0, w - 1);
        QRgb p = axis ? image.pixel(y, x) : image.pixel(x, y);
        r += sign * qRed(p);
        g += sign * qGreen(p);
        b += sign * qBlue(p);
      };
      for (int x = -radius; x <= radius; x++)
        add(x, 1);
      int n = 2 * radius + 1;
      for (int x = 0; x < w; x++) {
        out.setPixel(axis ? y : x, axis ? x : y, qRgb(r / n, g / n, b / n));
        add(x - radius, -1);
        add(x + radius + 1, 1);
      }
    }
    image = out;
  }
  return image;
}
void draw(QImage &img, A layers, double frame) {
  check(layers.size() <= 512, "drawing layer budget");
  if (layers.empty())
    return;
  int budget = 0;
  QPainter painter(&img);
  painter.setRenderHint(QPainter::Antialiasing);
  for (auto item : layers) {
    J l = item.toObject();
    for (auto key : l.keys())
      check(QStringList{"color", "width", "points", "fill", "start", "end",
                        "offset", "velocity", "opacity", "angle", "spin",
                        "scale", "onion"}
                .contains(key),
            "unknown layer property " + key);
    auto points = l["points"].toArray();
    budget += points.size();
    check(points.size() >= 2 && budget <= 100000, "stroke point count");
    QColor color(l["color"].toString("#ffffff"));
    check(color.isValid(), "stroke color");
    double start = real(l["start"]), end = real(l["end"], 1e6);
    check(start <= end, "bad layer range");
    QPointF offset = l.contains("offset") ? xy(l["offset"]) : QPointF(),
            velocity = l.contains("velocity") ? xy(l["velocity"]) : QPointF();
    double scale = real(l["scale"], 1, .0001, 100), angle = real(l["angle"]),
           spin = real(l["spin"]),
           width = real(l["width"], .005, 0, 1) * img.height(),
           opacity = real(l["opacity"], 1, 0, 1);
    QPolygonF path;
    for (auto p : points) {
      auto q = xy(p);
      path.append(QPointF(q.x() * img.width(), q.y() * img.height()));
    }
    int onion = int(real(l["onion"], 0, 0, 8));
    for (int j = onion; j >= 0; j--) {
      double t = frame - j;
      if (t < start || t > end)
        continue;
      auto d = offset + velocity * (t - start);
      auto center = path.boundingRect().center();
      painter.save();
      painter.setOpacity(opacity * (j ? .25 / j : 1.));
      painter.translate(d.x() * img.width(), d.y() * img.height());
      painter.translate(center);
      painter.rotate(angle + spin * (t - start));
      painter.scale(scale, scale);
      painter.translate(-center);
      painter.setPen(
          QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      if (l["fill"].toBool()) {
        painter.setBrush(color);
        painter.drawPolygon(path);
      } else
        painter.drawPolyline(path);
      painter.restore();
    }
  }
}
} // namespace
QImage composite(J doc, QImage beauty, double frame) {
  J graph = doc["composite"].toObject(), nodes = graph["nodes"].toObject();
  int w = beauty.width(), h = beauty.height();
  check(nodes.size() <= 32 && qint64(nodes.size()) * w * h <= 64000000,
        "compositor budget");
  QMap<QString, QImage> images;
  images["beauty"] = beauty;
  QSet<QString> active;
  check(!nodes.contains("beauty"), "beauty is reserved");
  std::function<QImage(QString)> eval = [&](QString name) -> QImage {
    if (images.contains(name))
      return images[name];
    check(nodes.contains(name) && !active.contains(name),
          "missing or cyclic effect " + name);
    active.insert(name);
    const J a = nodes[name].toObject();
    QString type = a["type"].toString();
    check(QStringList{"exposure", "contrast", "tint", "saturation", "blur",
                      "sharpen", "bloom", "mix", "multiply", "screen",
                      "vignette", "transform", "distort"}
              .contains(type),
          "unknown effect " + type);
    QImage in = eval(a["input"].toString()), b;
    bool binary = type == "mix" || type == "screen" || type == "multiply";
    if (binary)
      b = eval(a["other"].toString());
    double strength = real(a["amount"], 1, -16, 16);
    QStringList allowed{"type", "input", "amount"};
    if (binary)
      allowed.append("other");
    if (type == "blur" || type == "sharpen" || type == "bloom") {
      allowed.append("radius");
      b = blur(in, int(real(a["radius"], 4, 1, 128)));
    }
    QColor tint(a["color"].toString("#ffffff"));
    check(tint.isValid(), "effect color");
    if (type == "tint")
      allowed.append("color");
    if (type == "bloom")
      allowed.append("threshold");
    double threshold = real(a["threshold"], .7, 0, 1);
    if (type == "transform")
      allowed.append({"angle", "scale", "offset"});
    for (auto k : a.keys())
      check(allowed.contains(k), "unexpected effect parameter " + k);
    QImage result(w, h, QImage::Format_RGB32);
    if (type == "transform") {
      result.fill(Qt::black);
      QPainter painter(&result);
      painter.setRenderHint(QPainter::SmoothPixmapTransform);
      auto d = a.contains("offset") ? xy(a["offset"]) : QPointF();
      double scale = real(a["scale"], 1, .001, 100);
      painter.translate(w * (.5 + d.x()), h * (.5 + d.y()));
      painter.rotate(real(a["angle"]));
      painter.scale(scale, scale);
      painter.drawImage(QPointF(-w * .5, -h * .5), in);
      painter.end();
    } else if (type == "blur")
      result = b;
    else {
      for (int y = 0; y < h; y++) {
        auto dst = (QRgb *)result.scanLine(y);
        auto src = (const QRgb *)in.constScanLine(y);
        auto aux = b.isNull() ? nullptr : (const QRgb *)b.constScanLine(y);
        for (int x = 0; x < w; x++) {
          QRgb pixel = src[x];
          double r2 =
              pow((x + .5) * 2 / w - 1, 2) + pow((y + .5) * 2 / h - 1, 2);
          if (type == "distort") {
            double f = 1 + strength * r2;
            dst[x] =
                in.pixel(std::clamp(int(w * .5 + (x - w * .5) * f), 0, w - 1),
                         std::clamp(int(h * .5 + (y - h * .5) * f), 0, h - 1));
            continue;
          }
          auto channel = [&](int shift, double color) {
            double v = ((pixel >> shift) & 255) / 255.,
                   u = aux ? ((aux[x] >> shift) & 255) / 255. : 0;
            if (type == "exposure")
              v *= exp2(strength);
            else if (type == "contrast")
              v = .5 + (v - .5) * strength;
            else if (type == "saturation") {
              double g = qGray(pixel) / 255.;
              v = g + strength * (v - g);
            } else if (type == "tint")
              v *= 1 + strength * (color - 1);
            else if (type == "sharpen")
              v += strength * (v - u);
            else if (type == "bloom")
              v += strength * std::max(0., u - threshold);
            else if (type == "vignette")
              v *= 1 - strength * r2 * .5;
            else if (type == "screen")
              v += strength * (1 - v) * u;
            else if (type == "multiply")
              v *= 1 + strength * (u - 1);
            else
              v += strength * (u - v);
            return int(std::clamp(v, 0., 1.) * 255 + .5);
          };
          dst[x] = qRgb(channel(16, tint.redF()), channel(8, tint.greenF()),
                        channel(0, tint.blueF()));
        }
      }
    }
    active.remove(name);
    images[name] = result;
    return result;
  };
  auto out = eval(graph["output"].toString("beauty"));
  check(images.size() == nodes.size() + 1, "disconnected compositor nodes");
  draw(out, doc["drawing"].toArray(), frame);
  return out;
}
J auditImage(Scene &scene, J a) {
  check(num(a["width"], 800) <= 1024 && num(a["height"], 600) <= 1024 &&
            num(a["samples"], 2) <= 16,
        "image audit budget");
  J stats;QImage img = render(scene, a,&stats);
  double mean = 0, square = 0;
  int clipped = 0, black = 0;
  for (int y = 0; y < img.height(); y++) {
    auto pixels = (const QRgb *)img.constScanLine(y);
    for (int x = 0; x < img.width(); x++) {
      QRgb p = pixels[x];
      double v =
          (.2126 * qRed(p) + .7152 * qGreen(p) + .0722 * qBlue(p)) / 255.;
      mean += v;
      square += v * v;
      black += v == 0;
      clipped += qRed(p) == 255 || qGreen(p) == 255 || qBlue(p) == 255;
    }
  }
  double count = img.width() * img.height();
  mean /= count;
  double contrast = sqrt(std::max(0., square / count - mean * mean));
  QString hash =
      QCryptographicHash::hash(
          QByteArrayView((const char *)img.constBits(), img.sizeInBytes()),
          QCryptographicHash::Sha256)
          .toHex();
  A samples;
  for (auto v : a["probes"].toArray()) {
    auto p = v.toArray();
    check(p.size() == 2, "expected pixel pair");
    samples.append(img.pixelColor(integer(p[0], 0, img.width() - 1),
                                  integer(p[1], 0, img.height() - 1))
                       .name());
  }
  bool pass = mean >= real(a["min_mean"], 0, 0, 1) &&
              mean <= real(a["max_mean"], 1, 0, 1) &&
              contrast >= real(a["min_contrast"], 0, 0, 1) &&
              (!a.contains("expected_hash") || a["expected_hash"] == hash);
  return {{"compute",stats},{"pass", pass&&stats["pass"].toBool()},
          {"sha256", hash},
          {"mean", mean},
          {"contrast", contrast},
          {"clipped_fraction", clipped / count},
          {"black_fraction", black / count},
          {"pixels", samples}};
}
