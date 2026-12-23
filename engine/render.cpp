#include "dynamics.h"
#include "rayhost.h"
#include "scene.h"
namespace ray {
using F3 = V;
using std::cos;
using std::fabs;
using std::floor;
using std::fmax;
using std::fmin;
using std::fmod;
using std::sin;
using std::sqrt;
#include "rays.inc"
} // namespace ray
#include <random>
#include <thread>
namespace {
struct Ray {
  V o, d;
};
struct Triangle {
  V p, u, v, n;
  int mesh, corner;
};
struct Hit {
  float t = 1e20;
  int index = -1;
  float u = 0, v = 0;
};
struct Node {
  V lo{1e20, 1e20, 1e20}, hi = -lo;
  int start, end, left = -1, right = -1;
  void add(V p) {
    for (int i = 0; i < 3; i++) {
      lo[i] = std::min(p[i], lo[i]);
      hi[i] = std::max(p[i], hi[i]);
    }
  }
  bool intersects(Ray r, float far) const {
    float nearT = 0;
    for (int i = 0; i < 3; i++) {
      if (std::abs(r.d[i]) < 1e-10) {
        if (r.o[i] < lo[i] || r.o[i] > hi[i])
          return false;
        continue;
      }
      float a = (lo[i] - r.o[i]) / r.d[i], b = (hi[i] - r.o[i]) / r.d[i];
      if (a > b)
        std::swap(a, b);
      nearT = std::max(a, nearT);
      far = std::min(b, far);
      if (far < nearT)
        return false;
    }
    return true;
  }
};
struct Tree {
  std::vector<Triangle> tris;
  std::vector<Node> nodes;
  int build(int a, int b) {
    int id = nodes.size();
    nodes.emplace_back();
    Node n;
    n.start = a;
    n.end = b;
    for (int i = a; i < b; i++) {
      auto &t = tris[i];
      n.add(t.p);
      n.add(t.p + t.u);
      n.add(t.p + t.v);
    }
    if (b - a > 6) {
      V l = n.hi - n.lo;
      int k = l.x() > l.y() ? 0 : 1;
      if (l.z() > l[k])
        k = 2;
      int m = (a + b) / 2;
      auto key = [k](const Triangle &t) {
        return 3 * t.p[k] + t.u[k] + t.v[k];
      };
      std::nth_element(tris.begin() + a, tris.begin() + m, tris.begin() + b,
                       [&](auto &x, auto &y) { return key(x) < key(y); });
      n.left = build(a, m);
      n.right = build(m, b);
    }
    nodes[id] = n;
    return id;
  }
  void trace(Ray r, Hit &h, int id = 0) const {
    auto &n = nodes[id];
    if (!n.intersects(r, h.t))
      return;
    if (n.left >= 0) {
      trace(r, h, n.left);
      trace(r, h, n.right);
      return;
    }
    for (int i = n.start; i < n.end; i++) {
      auto &t = tris[i];
      V p = cross(r.d, t.v);
      float det = dot(t.u, p);
      if (std::abs(det) < 1e-10)
        continue;
      V s = r.o - t.p;
      float u = dot(s, p) / det;
      if (u < 0 || u > 1)
        continue;
      V q = cross(s, t.u);
      float v = dot(r.d, q) / det;
      if (v < 0 || u + v > 1)
        continue;
      float dist = dot(t.v, q) / det;
      if (dist > .00001 && dist < h.t)
        h = {dist, i, u, v};
    }
  }
};
V sky(V d) {
  float a = d.z() * .5f + .5f;
  return V(.08, .095, .14) + V(.62, .72, .85) * a * a +
         V(2.8, 2.6, 2.4) *
             std::pow(std::max(0.f, dot(d, V(-.8, .25, .54).normalized())),
                      20.f);
}
float sat(float x) { return std::clamp(x, 0.f, 1.f); }
} // namespace
QImage composite(J, QImage, double);
// Three edge-aware, dilated passes in display space. Preserve raw audit
// metrics.
static QImage finishImage(Scene &scene, J args, QImage image, J *report) {
  float strength = num(args["denoise"], 0, 0, 1);
  if (strength > 0) {
    QElapsedTimer timer;
    timer.start();
    int w = image.width(), h = image.height();
    QImage other(w, h, image.format());
    check(!other.isNull(), "denoiser allocation failed");
    float sigma = 6 + strength * 74;
    for (int step : {1, 2, 4}) {
      const QRgb *src = (const QRgb *)image.constBits();
      QRgb *dst = (QRgb *)other.bits();
      std::atomic<int> next{0};
      auto work = [&] {
        for (int y; (y = next++) < h;) {
          for (int x = 0; x < w; x++) {
            QRgb center = src[y * w + x];
            float r = 0, g = 0, b = 0, total = 0;
            for (int dy = -1; dy <= 1; dy++)
              for (int dx = -1; dx <= 1; dx++) {
                int xx = x + dx * step, yy = y + dy * step;
                if (xx < 0 || yy < 0 || xx >= w || yy >= h)
                  continue;
                QRgb p = src[yy * w + xx];
                int dr = qRed(p) - qRed(center),
                    dg = qGreen(p) - qGreen(center),
                    db = qBlue(p) - qBlue(center);
                float edge =
                    1 + (dr * dr + dg * dg + db * db) / (3 * sigma * sigma);
                float weight = (dx ? 1 : 2) * (dy ? 1 : 2) / (edge * edge);
                r += qRed(p) * weight;
                g += qGreen(p) * weight;
                b += qBlue(p) * weight;
                total += weight;
              }
            dst[y * w + x] =
                qRgb(qRound(r / total), qRound(g / total), qRound(b / total));
          }
        }
      };
      std::vector<std::thread> threads;
      for (unsigned i = 1;
           i < std::min(12u, std::thread::hardware_concurrency()); i++)
        threads.emplace_back(work);
      work();
      for (auto &t : threads)
        t.join();
      image.swap(other);
      sigma *= .65f;
    }
    if (report) {
      (*report)["denoise_ms"] = timer.nsecsElapsed() / 1e6;
      (*report)["denoise"] = strength;
    }
  }
  return composite(scene.doc, image, real(args["frame"]));
}
QImage render(Scene &scene, J a, J *report) {
  int w = num(a["width"], 800, 16, 4096), h = num(a["height"], 600, 16, 4096),
      samples = num(a["samples"], 2, 1, 128),
      bounces = num(a["bounces"], 1, 0, 6);
  check(qint64(w) * h * samples <= 150000000, "sample budget");
  QString pass = a["pass"].toString("beauty");
  check(QStringList{"beauty", "mask", "normal", "depth", "roughness",
                    "metallic", "albedo", "emission"}
            .contains(pass),
        "unknown render pass");
  // Normalize the trace coordinates around the camera for small mechanical
  // parts.
  float renderScale = 10.f / (scene.eye - scene.target).length();
  Tree tree;
  float smoothAngle = num(a["smooth_angle"], 0, 0, 90);
  float cosineLimit = cos(smoothAngle * M_PI / 180.);
  QVector<QVector<V>> soft(scene.meshes.size());
  for (int i = 0; i < scene.meshes.size(); i++) {
    auto &m = scene.meshes[i];
    auto pt = [&](int j) {
      return (m.world.map(m.points[m.indices[j]]) - scene.eye) * renderScale;
    };
    if (smoothAngle > 0) {
      auto &normals = soft[i];
      normals.resize(m.points.size());
      for (int j = 0; j < m.indices.size(); j += 3) {
        V n = cross(pt(j + 1) - pt(j), pt(j + 2) - pt(j)).normalized();
        for (int k = 0; k < 3; k++)
          normals[m.indices[j + k]] += n;
      }
      for (auto &n : normals)
        n.normalize();
    }
    for (int j = 0; j < m.indices.size(); j += 3) {
      V p = pt(j), u = pt(j + 1) - p, v = pt(j + 2) - p;
      tree.tris.push_back({p, u, v, cross(u, v).normalized(), i, j});
    }
  }
  tree.build(0, tree.tris.size());
  QImage img(w, h, QImage::Format_RGB32);
  auto pixels = (QRgb *)img.bits();
  check(pixels, "out of memory");
  V forward = (scene.target - scene.eye).normalized(),
    right = cross(forward, {0, 0, 1}).normalized(), up = cross(right, forward);
  float zoom = 2 * std::tan(scene.fov * M_PI / 360) / h;
  std::atomic<int> next{0};
  const auto &meshes = scene.meshes;
  float exposure = std::exp2(num(a["exposure"], 0, -10, 10));
  QString backend = a["backend"].toString("cpu");
  if (!scene.gas.empty() && backend == "cpu")
    backend = "reference";
  check(QStringList{"metal", "dxr", "gpu", "auto", "reference", "cpu"}.contains(
            backend),
        "backend cpu, gpu, metal, dxr, reference or auto required");
  const bool hardware = a["require_hardware"].toBool();
  const bool automatic = backend == "auto";
  if (automatic && hardware) {
#ifdef __APPLE__
    backend = "metal";
#else
    backend = "dxr";
#endif
  }
  check(!hardware || backend == "metal" || backend == "dxr",
        "hardware requires metal, dxr or auto");
  bool verify =
      a["verify"].toBool() || a.contains("max_rmse") || a.contains("max_error");
  check(!verify || backend == "metal" || backend == "dxr" || backend == "gpu" ||
            backend == "auto",
        "verification needs gpu, metal, dxr or auto backend");
  if (backend == "cpu" &&
      std::any_of(meshes.cbegin(), meshes.cend(),
                  [](const Mesh &m) { return m.shader.transmission > 0; }))
    backend = "reference";
  if (backend != "cpu") {
    using ray::Buffer;
    using ray::F4;
    QElapsedTimer timer;
    timer.start();
    bool useGpu = backend != "reference";
    J info;
    if (useGpu)
      try {
#ifdef __APPLE__
        if (backend == "auto") {
          try {
            info = ray::metalDevice();
            backend = "metal";
          } catch (const std::runtime_error &e) {
            info = ray::device();
            info["metal_fallback"] = e.what();
          }
        } else
#endif
          info = backend == "metal" ? ray::metalDevice()
                 : backend == "dxr" ? ray::dxrDevice()
                                    : ray::device();
        check(!hardware || info["hardware"].toBool(),
              "dedicated ray tracing hardware required");
      } catch (std::runtime_error &e) {
        if (!automatic || hardware || verify)
          throw;
        info["fallback"] = e.what();
        useGpu = false;
      }
    auto pack = [](V v, float x = 0) { return F4{v.x(), v.y(), v.z(), x}; };
    int mode = QStringList{"beauty", "normal",    "depth",    "mask",
                           "albedo", "roughness", "metallic", "emission"}
                   .indexOf(pass);
    Buffer params = {{float(w), float(h), float(samples), float(bounces)},
                     pack(forward, zoom),
                     pack(right, renderScale),
                     pack(up),
                     {scene.ortho, scene.aperture, scene.focus, exposure},
                     {float(mode), num(a["seed"], 0, 0, 16777215),
                      float(scene.lights.size() + 1), 0},
                     pack(scene.eye),
                     pack(-scene.light, .18f),
                     pack(V(1, 1, 1) * scene.power)};
    for (auto l : scene.lights) {
      params.push_back(pack((l.position - scene.eye) * renderScale, l.kind));
      params.push_back(
          pack(l.direction, l.kind ? l.radius * renderScale : l.radius));
      params.push_back(pack(l.color, l.cone));
    }
    if (!scene.gas.empty()) {
      auto gas = scene.gas;
      auto data = dyn::gasData(gas);
      auto dims = gas["counts"].toArray();
      D p = xyz(gas["min"]);
      params[5].w = float(params.size());
      params.push_back(pack((V(p.x, p.y, p.z) - scene.eye) * renderScale,
                            num(gas["cell"], 0, .0001, 1000) * renderScale));
      params.push_back({float(dims[0].toInt()), float(dims[1].toInt()),
                        float(dims[2].toInt()), num(gas["absorption"])});
      params.push_back({num(gas["brightness"]), 0, 0, 0});
      for (int i = 0; i < data.size(); i += 4)
        params.push_back({data[i], data[i + 1], data[i + 2], data[i + 3]});
    }
    Buffer nodes, tri;
    nodes.reserve(tree.nodes.size() * 3);
    tri.reserve(std::max(size_t(1), tree.tris.size() * 14));
    for (auto &n : tree.nodes) {
      nodes.push_back(pack(n.lo, n.left));
      nodes.push_back(pack(n.hi, n.right));
      nodes.push_back({float(n.start), float(n.end), 0, 0});
    }
    // Pre-order skip links let shadow rays exit without a private traversal
    // stack.
    std::function<void(int, int)> link = [&](int id, int skip) {
      nodes[id * 3 + 2].z = float(skip);
      auto &n = tree.nodes[id];
      if (n.left >= 0) {
        link(n.left, n.right);
        link(n.right, skip);
      }
    };
    link(0, -1);
    QVector<unsigned> texels;
    QVector<int> offsets;
    for (auto &m : meshes) {
      offsets.append(texels.size());
      if (!m.paint.isNull()) {
        check(texels.size() <= 16777216,
              "texture offset exceeds reference format");
        auto paint = m.paint.convertToFormat(QImage::Format_ARGB32);
        int off = texels.size();
        texels.resize(off + paint.width() * paint.height());
        memcpy(texels.data() + off, paint.constBits(),
               paint.width() * paint.height() * 4);
      }
    }
    if (texels.empty())
      texels.append(0u);
    for (auto &t : tree.tris) {
      auto &m = meshes[t.mesh];
      auto start = tri.size();
      tri.resize(start + 14);
      tri[start] = pack(t.p);
      tri[start + 1] = pack(t.u);
      tri[start + 2] = pack(t.v);
      for (int k = 0; k < 3; k++) {
        int j = t.corner + k;
        auto idx = m.indices[j];
        V n = t.n;
        if (smoothAngle > 0 && dot(soft[t.mesh][idx], n) >= cosineLimit)
          n = soft[t.mesh][idx];
        auto uv = m.corners.empty() ? manifold::vec2{} : m.corners[j];
        int a = m.indices[t.corner], b = m.indices[t.corner + 1],
            c = m.indices[t.corner + 2];
        auto sh = m.shader.eval(
            m.points[idx],
            cross(m.points[b] - m.points[a], m.points[c] - m.points[a])
                .normalized(),
            V(uv.x, uv.y, 0));
        uv -= m.uvOrigin;
        tri[start + k].w = sh.emission;
        tri[start + k + 3] = pack(n, m.texture == "checker" ? 1.f
                                     : m.texture == "bands" ? 2.f
                                                            : 0.f);
        tri[start + k + 6] = pack(sh.color, sh.rough);
        tri[start + k + 9] = {float(uv.x), float(uv.y), 0, sh.metal};
      }
      tri[start + 4].w = m.shader.transmission;
      tri[start + 5].w = m.shader.ior;
      auto color = QColor::fromHsv(t.mesh * 137 % 360, 200, 255);
      tri[start + 12] = pack(t.n, m.paint.width());
      tri[start + 13] =
          pack(V(color.redF(), color.greenF(), color.blueF()), offsets[t.mesh]);
    }
    if (tri.empty())
      tri.resize(14);
    info["prepare_ms"] = timer.nsecsElapsed() / 1e6;
    timer.restart();
    if (useGpu) {
      try {
        if (backend == "metal")
          ray::metalTrace(tri, params, texels, pixels);
        else if (backend == "dxr")
          ray::dxr(tri, params, texels, pixels);
        else
          ray::execute(nodes, tri, params, texels, pixels, w * h, samples);
      } catch (std::runtime_error &e) {
        if (!automatic || hardware || verify)
          throw;
        info["fallback"] = e.what();
        useGpu = false;
      }
    }
    if (useGpu)
      info["gpu_ms"] = timer.nsecsElapsed() / 1e6;
    info["backend"] =
        useGpu ? (backend == "dxr" || backend == "metal" ? backend
                                                         : QString("gpu"))
               : QString("reference");
    info["hardware"] = useGpu && info.value("hardware").toBool();
    info["verified"] = false;
    info["pass"] = true;
    if (!useGpu || verify) {
      timer.restart();
      QVector<unsigned> ref(w * h);
      auto dest = ref.data();
      const unsigned *atlas = texels.constData();
      auto run = [&]() {
        for (int y; (y = next++) < h;)
          for (int x = 0; x < w; x++)
            dest[y * w + x] = ray::pixelRay(nodes.data(), tri.data(),
                                            params.data(), atlas, y * w + x);
      };
      std::vector<std::thread> pool;
      for (unsigned k = 1;
           k < std::min(24u, std::thread::hardware_concurrency()); k++)
        pool.emplace_back(run);
      run();
      for (auto &worker : pool)
        worker.join();
      pool.clear();
      info["reference_ms"] = timer.nsecsElapsed() / 1e6;
      if (!useGpu)
        memcpy(pixels, dest, w * h * 4);
      else {
        double square = 0;
        int maxError = 0, worst = 0, different = 0;
        for (int j = 0; j < w * h; j++) {
          different += pixels[j] != dest[j];
          for (int k : {0, 8, 16}) {
            int d =
                abs(int((pixels[j] >> k) & 255) - int((dest[j] >> k) & 255));
            square += d * d;
            if (d > maxError) {
              maxError = d;
              worst = j;
            }
          }
        }
        double rmse = sqrt(square / (3. * w * h)) / 255.;
        info["rmse"] = rmse;
        info["max_error"] = maxError / 255.;
        info["different_pixels"] = different;
        info["worst_pixel"] = A{worst % w, worst / w};
        info["verified"] = true;
        info["pass"] = rmse <= real(a["max_rmse"], .002, 0, 1) &&
                       maxError / 255. <= real(a["max_error"], 1, 0, 1);
      }
    }
    info["triangles"] = int(tree.tris.size());
    info["material_sampling"] = "corner shader + per-pixel paint";
    if (report)
      *report = info;
    return pass == "beauty" ? finishImage(scene, a, img, report) : img;
  }
  if (report)
    *report = J{{"backend", "cpu"}, {"pass", true}};
  auto work = [&] {
    for (int y; (y = next++) < h;) {
      std::minstd_rand rng(y + 1);
      auto randf = [&]() { return float(rng()) / rng.max(); };
      auto jitter = [&]() {
        return V(randf() - .5, randf() - .5, randf() - .5);
      };
      for (int x = 0; x < w; x++) {
        V sum;
        for (int sample = 0; sample < samples; sample++) {
          Ray ray{V(), (forward + zoom * ((x + randf() - w * .5) * right +
                                          (h * .5 - y - randf()) * up))
                           .normalized()};
          if (scene.ortho > 0) {
            ray.o =
                scene.ortho * renderScale / w *
                ((x + randf() - w * .5) * right + (h * .5 - y - randf()) * up);
            ray.d = forward;
          } else if (scene.aperture > 0) {
            float radius = sqrt(randf()) * scene.aperture * renderScale,
                  theta = randf() * 2 * M_PI;
            ray.o = radius * (cos(theta) * right + sin(theta) * up);
            ray.d = (ray.d * (scene.focus * renderScale / dot(ray.d, forward)) -
                     ray.o)
                        .normalized();
          }
          V weight(1, 1, 1);
          for (int depth = 0; depth <= bounces; depth++) {
            Hit hit;
            tree.trace(ray, hit);
            if (hit.index < 0) {
              if (pass == "beauty")
                sum += weight *
                       (depth ? sky(ray.d)
                              : V(.011, .017, .029) * (1.5f - .95f * y / h));
              break;
            }
            auto &t = tree.tris[hit.index];
            auto &m = meshes[t.mesh];
            V n = t.n, p = ray.o + ray.d * hit.t;
            if (smoothAngle > 0) {
              auto normal = [&](int j) {
                V v = soft.at(t.mesh).at(m.indices[t.corner + j]);
                return dot(v, n) >= cosineLimit ? v : n;
              };
              n = (normal(0) * (1 - hit.u - hit.v) + normal(1) * hit.u +
                   normal(2) * hit.v)
                      .normalized();
            }
            if (dot(n, ray.d) > 0)
              n = -n;
            if (pass == "normal") {
              sum += (n + V(1, 1, 1)) * .5;
              break;
            }
            if (pass == "depth") {
              sum += V(1, 1, 1) / (1 + hit.t / renderScale * .1f);
              break;
            }
            if (pass == "mask") {
              auto c = QColor::fromHsv((t.mesh * 137) % 360, 200, 255);
              sum += V(c.redF(), c.greenF(), c.blueF());
              break;
            }
            auto shade = m.shader.base;
            if (!m.shader.code.empty()) {
              int j = t.corner;
              auto point = [&](int k) { return m.points[m.indices[j + k]]; };
              auto uv = m.corners.empty()
                            ? manifold::vec2{}
                            : m.corners[j] * (1. - hit.u - hit.v) +
                                  m.corners[j + 1] * double(hit.u) +
                                  m.corners[j + 2] * double(hit.v);
              shade = m.shader.eval(
                  point(0) * (1 - hit.u - hit.v) + point(1) * hit.u +
                      point(2) * hit.v,
                  cross(point(1) - point(0), point(2) - point(0)).normalized(),
                  V(uv.x, uv.y, 0));
            }
            V pigment = shade.color;
            if (!m.paint.isNull()) {
              auto uv = m.corners[t.corner] * (1. - hit.u - hit.v) +
                        m.corners[t.corner + 1] * double(hit.u) +
                        m.corners[t.corner + 2] * double(hit.v);
              pigment = m.sampleColor(uv, pigment);
            }
            V base = pigment * pigment;
            V texPoint = p / renderScale + scene.eye;
            if (m.texture == "checker" &&
                std::fmod(std::abs(std::floor(texPoint.x() * 3) +
                                   std::floor(texPoint.y() * 3) +
                                   std::floor(texPoint.z() * 3)),
                          2.f) > 0)
              base *= .2;
            if (m.texture == "bands")
              base *= .6f + .4f * std::cos(texPoint.z() * 80);
            if (pass == "albedo") {
              sum += pigment;
              break;
            }
            if (pass == "roughness" || pass == "metallic" ||
                pass == "emission") {
              sum += pass == "emission"
                         ? base * shade.emission
                         : V(1, 1, 1) * (pass == "roughness" ? shade.rough
                                                             : shade.metal);
              break;
            }
            V L = (scene.light + jitter() * .18).normalized(),
              H = (L - ray.d).normalized();
            float nl = sat(dot(n, L)), nv = sat(dot(n, -ray.d)),
                  nh = sat(dot(n, H)), vh = sat(dot(-ray.d, H));
            float rough = std::max(.06f, shade.rough), alpha = rough * rough,
                  den = nh * nh * (alpha * alpha - 1) + 1,
                  k = (rough + 1) * (rough + 1) / 8;
            V f0 = V(.04, .04, .04) * (1 - shade.metal) + base * shade.metal,
              F = f0 + (V(1, 1, 1) - f0) * std::pow(1 - vh, 5.f);
            Hit shadow;
            V origin = p + (dot(t.n, ray.d) > 0 ? -t.n : t.n) * .0001f;
            if (nl > 0)
              tree.trace({origin, L}, shadow);
            V spec = F * alpha * alpha /
                     (4 * den * den * (nv * (1 - k) + k) * (nl * (1 - k) + k));
            V diff = base * (1 - shade.metal);
            V refl = ray.d + 2 * nv * n;
            sum +=
                weight *
                (base * shade.emission + diff * .085f +
                 ((shadow.index < 0) ? (diff + spec) * nl * scene.power : V()));
            for (const auto &lamp : scene.lights) {
              V dir = -lamp.direction;
              float attenuation = 1, dist = 1e20;
              if (lamp.kind) {
                V lightPoint = lamp.position;
                if (lamp.radius > 0) {
                  V offset = jitter() * 2 * lamp.radius;
                  if (lamp.kind == 3)
                    offset -= lamp.direction * dot(offset, lamp.direction);
                  lightPoint += offset;
                }
                dir = lightPoint - texPoint;
                float d = dir.length();
                if (d < 1e-7)
                  continue;
                dir /= d;
                dist = d * renderScale;
                attenuation = 1 / (d * d);
                float angle = dot(-dir, lamp.direction);
                if (lamp.kind == 2)
                  attenuation *= sat((angle - lamp.cone) /
                                     std::max(.0001f, 1 - lamp.cone));
                if (lamp.kind == 3)
                  attenuation *= sat(angle);
              }
              float cosine = sat(dot(n, dir));
              if (!cosine || !attenuation)
                continue;
              Hit obstacle;
              obstacle.t = dist - .0001f;
              tree.trace({origin, dir}, obstacle);
              if (obstacle.index >= 0)
                continue;
              V halfV = (dir - ray.d).normalized();
              float nh2 = sat(dot(n, halfV)),
                    d2 = nh2 * nh2 * (alpha * alpha - 1) + 1;
              V fresnel = f0 + (V(1, 1, 1) - f0) *
                                   std::pow(1 - sat(dot(-ray.d, halfV)), 5.f);
              V glint =
                  fresnel * alpha * alpha /
                  (4 * d2 * d2 * (nv * (1 - k) + k) * (cosine * (1 - k) + k));
              sum +=
                  weight * lamp.color * (diff + glint) * (cosine * attenuation);
            }
            V reflectance = f0 + (V(1, 1, 1) - f0) * std::pow(1 - nv, 5.f);
            if (depth == bounces) {
              sum += weight *
                     (reflectance * sky(refl) * .74f + diff * sky(n) * .25f);
              break;
            }
            float chance = .25f + .65f * shade.metal;
            if (randf() < chance) {
              weight *= reflectance / chance;
              ray = {origin, (refl + jitter() * alpha).normalized()};
            } else {
              weight *= diff * (.48f / (1 - chance));
              ray = {origin, (n + jitter().normalized()).normalized()};
            }
            if (dot(ray.d, n) <= 0)
              break;
          }
        }
        auto channel = [&](float f) {
          f /= samples;
          if (pass == "beauty") {
            f *= exposure;
            f = sqrtf(
                sat(f * (1.5f * f + .22f) / (f * (1.46f * f + .65f) + .17f)));
          }
          return int(sat(f) * 255 + .5f);
        };
        pixels[y * w + x] =
            qRgb(channel(sum.x()), channel(sum.y()), channel(sum.z()));
      }
    }
  };
  std::vector<std::thread> pool;
  for (int i = 1; i < std::min(24u, std::thread::hardware_concurrency()); i++)
    pool.emplace_back(work);
  work();
  for (auto &worker : pool)
    worker.join();
  pool.clear();
  return pass == "beauty" ? finishImage(scene, a, img, report) : img;
}
