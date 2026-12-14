#include "dynamics.h"

M transformed(M m, J o) {
  D r = xyz(o["rotation"]), s = xyz(o["scale"], {1, 1, 1});
  check(s.x * s.y * s.z != 0, "zero scale");
  return m.Scale(s).Rotate(r.x, r.y, r.z).Translate((xyz(o["position"])));
}
M source(J o) {
  QString k = o["kind"].toString();
  int n = real(o["segments"], 48, 3, k == "cylinder" ? 8192 : 512);
  double r = real(o["radius"], 1, 1e-9), h = real(o["height"], 1, 1e-9);
  if (k == "box") {
    D s = xyz(o["size"], {1, 1, 1});
    check(std::min({s.x, s.y, s.z}) > 0, "invalid size");
    return M::Cube(s, true);
  }
  if (k == "sphere") {
    double limit =
        o["specification"].toObject().value("chord_metres").toDouble();
    for (;;) {
      M sphere = M::Sphere(r, n);
      if (limit <= 0)
        return sphere;
      auto g = sphere.GetMeshGL64();
      double bound = 0;
      auto at = [&](int i) {
        auto p = g.vertProperties.data() + g.triVerts[i] * g.numProp;
        return D{p[0], p[1], p[2]};
      };
      for (int i = 0; i < g.triVerts.size(); i += 3) {
        D a = at(i),
          normal = la::normalize(la::cross(at(i + 1) - a, at(i + 2) - a));
        bound = std::max(bound, r - std::abs(la::dot(normal, a)));
      }
      if (bound <= limit)
        return sphere;
      check(n < 512, "spherical chord_error requires more than 512 segments");
      n = std::min(512, n * 2);
    }
  }
  if (k == "cylinder") {
    double limit =
        o["specification"].toObject().value("chord_metres").toDouble();
    check(limit <= 0 ||
              std::max(r, real(o["top"], r, 0)) * (1 - std::cos(M_PI / n)) <=
                  limit,
          "cylinder exceeds chord_error");
    return M::Cylinder(h, r, real(o["top"], r, 0), n, true);
  }
  if (k == "curve") {
    auto points = o["points"].toArray();
    check(points.size() >= 2 && points.size() <= 128 && n <= 64,
          "curve budget");
    std::vector<M> spans;
    auto ball = M::Sphere(r, n);
    auto last = ball.Translate((xyz(points[0])));
    for (int i = 1; i < points.size(); i++) {
      auto next = ball.Translate((xyz(points[i])));
      spans.push_back(M::Hull(std::vector<M>{last, next}));
      last = next;
    }
    return M::BatchBoolean(spans, manifold::OpType::Add);
  }
  if (k == "mesh") {
    manifold::MeshGL64 g;
    for (auto x : o["vertices"].toArray()) {
      auto p = xyz(x);
      g.vertProperties.insert(g.vertProperties.end(), {p.x, p.y, p.z});
    }
    for (auto x : o["faces"].toArray()) {
      auto a = x.toArray();
      check(a.size() == 3, "expected triangles");
      for (auto i : a) {
        int j = i.toInt(-1);
        check(j >= 0 && j < g.NumVert(), "vertex index");
        g.triVerts.push_back(j);
      }
    }
    return M(g);
  }
  manifold::SimplePolygon p;
  if (k == "torus") {
    double t = real(o["tube"], .2, .00001, r * .999);
    for (int i = 0; i < 32; i++) {
      double a = 2 * M_PI * i / 32;
      p.push_back({r + t * cos(a), t * sin(a)});
    }
  } else {
    for (auto x : o["profile"].toArray()) {
      auto a = x.toArray();
      check(a.size() == 2, "expected profile pairs");
      p.push_back({real(a[0]), real(a[1])});
    }
    check(p.size() >= 3 && p.size() < 20000, "need 3+ profile points");
  }
  check(p.size() * (k == "extrude" ? real(o["divisions"], 0, 0, 128) + 1 : n) <
            900000,
        "profile budget");
  if (k == "extrude")
    return M::Extrude({p}, h, real(o["divisions"], 0, 0, 128), real(o["twist"]))
        .Translate({0, 0, -h / 2});
  if (k == "lathe" || k == "torus")
    return M::Revolve({p}, n);
  throw std::runtime_error("unknown primitive");
}
// Chamfer convex edges by insetting each face toward the projected center.
M bevel(M m, double width) {
  auto g = m.GetMeshGL64();
  std::vector<D> pts;
  auto at = [&](unsigned i) {
    auto p = g.vertProperties.data() + i * g.numProp;
    return D(p[0], p[1], p[2]);
  };
  check(std::abs(m.Hull().Volume() - m.Volume()) < 1e-5 * std::abs(m.Volume()),
        "bevel needs convex solid");
  // Collect the inset face corners.
  for (int i = 0; i < g.triVerts.size(); i += 3) {
    D a = at(g.triVerts[i]), b = at(g.triVerts[i + 1]),
      c = at(g.triVerts[i + 2]);
    D normal = la::normalize(la::cross(b - a, c - a));
    for (D q : {a, b, c}) {
      D dir = m.BoundingBox().Center() - q;
      dir -= normal * la::dot(dir, normal);
      check(la::length(dir) > width, "chamfer exceeds face radius");
      pts.push_back(q + la::normalize(dir) * width);
    }
  }
  // Intersect the offset hull with the original to retain the face planes.
  return m ^ M::Hull(pts);
}
M modify(M m, J op, std::function<M(QString)> get) {
  auto t = op["type"].toString();
  if (t == "boolean") {
    auto b = get(op["tool"].toString());
    auto f = op["mode"].toString("difference");
    if (f == "union")
      return m + b;
    if (f == "intersection")
      return m ^ b;
    check(f == "difference", "boolean mode");
    return m - b;
  }
  if (t == "bevel")
    return bevel(m, real(op["width"], .05, .00001));
  if (t == "subdivide") {
    int n = real(op["factor"], 2, 2, 8);
    check(m.NumTri() * n * n < 2000000, "subdivision budget");
    return (op["smooth"].toBool() ? m.SmoothOut(180) : m).Refine(n);
  }
  if (t == "decimate")
    return m.Simplify(real(op["tolerance"], .01, 0));
  if (t == "hull")
    return m.Hull();
  if (t == "mirror") {
    D axis = xyz(op["axis"], {1, 0, 0});
    check(la::length(axis) > 0, "invalid mirror axis");
    return m.Mirror(axis);
  }
  if (t == "array") {
    std::vector<M> parts;
    int n = real(op["count"], 2, 1, 512);
    check(n * m.NumTri() < 2000000, "array budget");
    for (int i = 0; i < n; i++)
      parts.push_back(m.Translate((xyz(op["offset"], {2, 0, 0}) * double(i))));
    return M::BatchBoolean(parts, manifold::OpType::Add);
  }
  if (t == "transform")
    return transformed(m, op);
  if (t == "edit_vertices" || t == "smooth") {
    auto g = m.GetMeshGL64();
    auto point = [&](unsigned i) {
      auto p = g.vertProperties.data() + i * g.numProp;
      return D(p[0], p[1], p[2]);
    };
    auto set = [&](unsigned i, D q) {
      auto p = g.vertProperties.data() + i * g.numProp;
      for (int k = 0; k < 3; k++)
        p[k] = q[k];
    };
    if (t == "edit_vertices") {
      for (auto value : op["edits"].toArray()) {
        J item = value.toObject();
        int index = item["index"].toInt(-1);
        check(index >= 0 && index < g.NumVert() && item.contains("position"),
              "invalid vertex edit");
        set(index, xyz(item["position"]));
      }
    } else {
      double strength = real(op["strength"], .4, 0, 1);
      auto center = xyz(op["center"]);
      double radius = real(op["radius"], 1e6, .0001);
      QVector<D> sum(g.NumVert());
      QVector<int> count(g.NumVert());
      for (int i = 0; i < g.triVerts.size(); i++) {
        auto j = g.triVerts[i];
        sum[j] += point(g.triVerts[i - i % 3 + (i + 1) % 3]);
        count[j]++;
      }
      for (int i = 0; i < g.NumVert(); i++) {
        D p = point(i);
        if (count[i])
          set(i, p + (sum[i] / double(count[i]) - p) * strength *
                         std::max(0., 1 - la::dot(p - center, p - center) /
                                              (radius * radius)));
      }
    }
    return M(g);
  }
  if (t == "brush") {
    auto center = xyz(op["center"]), delta = xyz(op["delta"], {0, 0, .1});
    double radius = real(op["radius"], 1, 1e-9), s = real(op["strength"], 1);
    auto mode = op["mode"].toString("grab");
    check(QStringList{"grab", "pinch", "inflate", "flatten"}.contains(mode),
          "brush mode");
    if (mode == "flatten")
      check(la::length(delta) > 0, "flatten requires a nonzero normal");
    return m.Warp([=](D &q) {
      D x = q - center, off = delta;
      double w = std::max(0., 1 - la::dot(x, x) / (radius * radius));
      if (mode == "inflate")
        off = la::length(x) > 0 ? la::normalize(x) : D{};
      else if (mode == "pinch")
        off = -x;
      else if (mode == "flatten")
        off = la::normalize(delta) * (-la::dot(x, la::normalize(delta)));
      q += off * (s * w * w);
    });
  }
  throw std::runtime_error("unknown modifier");
}
QImage composite(J, QImage, double);
void Scene::build(J project, float frame) {
  if (project.contains("composite") || project.contains("drawing")) {
    QImage probe(4, 4, QImage::Format_RGB32);
    probe.fill(Qt::black);
    composite(project, probe, frame);
  }
  doc = project;
  meshes.clear();
  stats = {};
  diagnostics = {};
  auto objects = doc["objects"].toObject(),
       materials = doc["materials"].toObject();
  QMap<QString, Shader> shaders;
  for (auto key : materials.keys())
    shaders.insert(key, Shader(materials[key].toObject()));
  QSet<QString> visiting;
  QMap<QString, M> cache;
  std::function<M(QString)> get = [&](QString id) -> M {
    check(objects.contains(id), "missing object " + id);
    if (cache.contains(id))
      return cache[id];
    check(!visiting.contains(id) && visiting.size() < 64, "dependency cycle");
    visiting.insert(id);
    auto o = objects[id].toObject();
    auto ref = o["source"].toString();
    J diag;
    A trace;
    Lookup lookup = [&](QString key) {
      auto tool = get(key);
      return transformed(tool, objects[key].toObject());
    };
    M m;
    if (!ref.isEmpty())
      m = get(ref);
    else if (o["kind"] == "cage")
      m = cageSource(o);
    else if (o["kind"] == "graph") {
      J detail;
      m = graph(o["graph"].toObject(), lookup, detail);
      diag["graph"] = detail;
    } else if (o.contains("model_unit")) {
      double u = units({{"unit", o["model_unit"]}});
      m = modelSource(o).Scale(D(u));
    } else
      m = modelSource(o);
    validSolid(m, id);
    diag["source_triangles"] = int(m.NumTri());
    check(o["modifiers"].toArray().size() <= 128, "modifier budget");
    for (auto x : o["modifiers"].toArray()) {
      auto op = x.toObject();
      J detail{{"index", int(trace.size())},
               {"type", op.value("type")},
               {"before", int(m.NumTri())}};
      if (op.value("disabled").toBool()) {
        detail["disabled"] = true;
        trace.append(detail);
        continue;
      }
      if (op.contains("fingerprint"))
        check(Surface(m).fingerprint() == op.value("fingerprint").toString(),
              "stale indexed selection: " + id);
      auto t = op.value("type").toString();
      double u = units(op);
      if (t == "region" || t == "sculpt") {
        if (t == "region")
          op["distance"] = real(op.value("distance")) * u;
        m = modelOp(m, op, lookup, detail);
      } else if (u != 1) {
        m = modelOp(
                m.Scale(D(1 / u)), op,
                [&](QString key) { return lookup(key).Scale(D(1 / u)); },
                detail)
                .Scale(D(u));
      } else
        m = modelOp(m, op, lookup, detail);
      validSolid(m, id + " modifier " + t);
      detail["after"] = int(m.NumTri());
      detail["volume_m3"] = m.Volume();
      trace.append(detail);
    }
    check(m.Status() == M::Error::NoError && !m.IsEmpty() &&
              m.NumTri() <= 2000000 && m.Volume() > 0,
          "invalid or empty solid " + id);
    diag["modifiers"] = trace;
    diagnostics[id] = diag;
    visiting.remove(id);
    return cache[id] = m;
  };
  int total = 0;
  for (auto id : objects.keys()) {
    auto o = objects[id].toObject();
    auto m = get(id);
    total += m.NumTri();
    check(total <= 3000000, "scene budget");
    stats[id] = J{{"vertices", int(m.NumVert())},
                  {"triangles", int(m.NumTri())},
                  {"volume", m.Volume()},
                  {"area", m.SurfaceArea()},
                  {"genus", int(m.Genus())}};
    auto key = o["material"].toString();
    check(key.isEmpty() || materials.contains(key), "missing material " + key);
    J mat = materials[key].toObject();
    QColor c(mat["color"].toString("#a9bcc9"));
    check(c.isValid(), "invalid color");
    Mesh mesh;
    mesh.id = id;
    mesh.shader = key.isEmpty() ? Shader(J{}) : shaders[key];
    mesh.color = V(c.redF(), c.greenF(), c.blueF());
    mesh.metal = num(mat["metallic"], 0, 0, 1);
    mesh.rough = num(mat["roughness"], .45, 0, 1);
    mesh.emission = num(mat["emission"], 0, 0, 100);
    mesh.texture = mat["texture"].toString();
    auto g = m.GetMeshGL64();
    mesh.coordinates.reserve(g.NumVert());
    mesh.points.reserve(g.NumVert());
    for (int i = 0; i < g.NumVert(); i++) {
      auto p = g.vertProperties.data() + i * g.numProp;
      mesh.coordinates.append(D(p[0], p[1], p[2]));
      mesh.points.append(V(p[0], p[1], p[2]));
    }
    mesh.triangles = QVector<unsigned>(g.triVerts.begin(), g.triVerts.end());
    if (!o["hidden"].toBool())
      mesh.indices = mesh.triangles;
    mesh.bind(o);
    if (o.value("active_atlas").isString())
      loadAtlas(mesh, o);
    else
      mesh.unwrap(o["plane"].toString());
    meshes.append(mesh);
  }
  J camera = doc["camera"].toObject(), sun = doc["light"].toObject();
  eye = vec(camera["eye"], {5, -8, 5});
  target = vec(camera["target"]);
  fov = num(camera["fov"], 38, 3, 150);
  light = vec(sun["direction"], {-3, -4, 6}).normalized();
  power = num(sun["power"], 1, 0, 100);
  check(cross(eye - target, {0, 0, 1}).length() > 1e-10 && !light.isNull(),
        "invalid camera or light direction");
  dyn::bind(*this);
  configureLights();
  pose(frame);
}
void Scene::pose(float frame) {
  auto objects = doc["objects"].toObject();
  auto bake = dyn::cache(doc);
  J sim;
  if (!bake.empty()) {
    sim = dyn::frame(bake, std::clamp(int(floor(frame)), bake["start"].toInt(),
                                      bake["end"].toInt()));
    meshes.removeIf([&](const Mesh &m) { return !objects.contains(m.id); });
  }
  const auto bodies = sim.value("bodies").toObject();
  QMap<QString, Matrix> cache;
  std::function<Matrix(QString, int)> world = [&](QString id,
                                                  int depth) -> Matrix {
    check(depth < 64 && objects.contains(id), "invalid parent hierarchy");
    if (cache.contains(id))
      return cache[id];
    J o = objects[id].toObject();
    if (bodies.contains(id))
      return cache[id] =
                 dyn::bodyMatrix(bodies[id].toObject(), xyz(o["scale"], D(1)));
    Matrix w = la::identity;
    if (!o["parent"].toString().isEmpty())
      w = world(o["parent"].toString(), depth + 1);
    auto sample = [&](QString field, D def = D()) {
      D base = xyz(o[field], def);
      QMap<double, D> keys;
      for (auto x : o["keys"].toArray()) {
        J a = x.toObject();
        if (a.contains(field))
          keys[real(a["frame"])] = xyz(a[field]);
      }
      if (keys.isEmpty())
        return base;
      double time = frame, period = real(o["period"], 0, 0);
      if (period > 0)
        time = keys.firstKey() +
               fmod(fmod(time - keys.firstKey(), period) + period, period);
      auto b = keys.lowerBound(time);
      if (b == keys.end())
        return keys.last();
      if (b == keys.begin())
        return b.value();
      auto a = b;
      --a;
      double f = (time - a.key()) / (b.key() - a.key());
      if (o["interpolation"] == "cubic") {
        D x = a.value(), y = b.value(),
          prev = a == keys.begin() ? x : std::prev(a).value(),
          next = std::next(b) == keys.end() ? y : std::next(b).value();
        return (x * 2. + (y - prev) * f +
                (prev * 2. - x * 5. + y * 4. - next) * (f * f) +
                (-prev + x * 3. - y * 3. + next) * (f * f * f)) *
               .5;
      }
      if (o["interpolation"] == "smooth")
        f = f * f * (3 - 2 * f);
      if (o["interpolation"] == "step" && f < 1)
        f = 0;
      return a.value() * (1 - f) + b.value() * f;
    };
    D r = sample("rotation"), p = sample("position"),
      s = sample("scale", {1, 1, 1});
    check(s.x * s.y * s.z != 0, "zero scale");
    if (o.contains("gravity")) {
      double t = frame / 24.;
      p.z = (std::max(real(o["floor"]), p.z + real(o["velocity"]) * t -
                                            .5f * real(o["gravity"]) * t * t));
    }
    w = la::mul(w, la::translation_matrix(p));
    for (int axis = 2; axis >= 0; axis--) {
      D direction{};
      direction[axis] = 1;
      if (r[axis])
        w = la::mul(w, la::rotation_matrix(la::rotation_quat(
                           direction, manifold::radians(r[axis]))));
    }
    w = la::mul(w, la::scaling_matrix(s));
    return cache[id] = w;
  };
  for (auto &m : meshes) {
    m.transform = world(m.id, 0);
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < 4; j++) {
        double x = m.transform[j][i];
        check(std::isfinite(x) && std::abs(x) < 1e20, "transform overflow");
        m.world(i, j) = float(x);
      }
    m.deform(frame);
  }
  if (!sim.empty())
    dyn::display(*this, sim);
}
void Scene::exportObj(QString path) {
  QFile f(path);
  check(f.open(QIODevice::WriteOnly | QIODevice::NewOnly), "export failed");
  QTextStream out(&f);
  out.setRealNumberPrecision(17);
  unsigned base = 1, tex = 1;
  for (auto &m : meshes) {
    if (m.indices.empty())
      continue;
    out << "o " << m.id << "\n";
    for (int n = 0; n < m.points.size(); n++) {
      D p = m.point(n);
      out << "v " << p.x << " " << p.y << " " << p.z << "\n";
    }
    for (auto uv : m.corners)
      out << "vt " << uv.x << " " << uv.y << "\n";
    for (auto uv : m.uv)
      out << "vt " << uv.x() << " " << uv.y() << "\n";
    for (int i = 0; i < m.indices.size(); i += 3) {
      out << "f";
      for (int j = 0; j < 3; j++) {
        auto k = m.indices[i + j];
        out << " " << base + k;
        if (!m.corners.empty())
          out << "/" << tex + i + j;
        else if (!m.uv.empty())
          out << "/" << tex + k;
      }
      out << "\n";
    }
    base += m.points.size();
    tex += m.uv.size() + m.corners.size();
  }
  out.flush();
  check(out.status() == QTextStream::Ok, "write failed");
}
