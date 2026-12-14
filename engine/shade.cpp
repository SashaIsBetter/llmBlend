#include "model.h"
namespace {
enum Op {
  Value,
  Position,
  UV,
  Normal,
  Add,
  Multiply,
  Mix,
  Noise,
  Checker,
  Sine,
  Clamp,
  Dot,
  Power,
  Subtract,
  Length,
  SplitX,
  SplitY,
  SplitZ
};
const QStringList types = {
    "value", "position", "uv",      "normal", "add",   "multiply",
    "mix",   "noise",    "checker", "sin",    "clamp", "dot",
    "power", "subtract", "length",  "x",      "y",     "z"};
V scalar(float x) { return {x, x, x}; }
V constant(QJsonValue v) {
  if (v.isDouble())
    return scalar(num(v));
  if (v.isArray()) {
    xyz(v);
    return vec(v);
  }
  QColor c(v.toString());
  check(c.isValid(), "expected scalar, vector or color");
  return {c.redF(), c.greenF(), c.blueF()};
}
} // namespace
Shader::Shader(J m) {
  transmission = num(m["transmission"], 0, 0, 1);
  ior = num(m["ior"], 1.5, 1, 3);
  QColor c(m["color"].toString("#a9bcc9"));
  check(c.isValid(), "invalid color");
  base = {V(c.redF(), c.greenF(), c.blueF()), num(m["roughness"], .45, 0, 1),
          num(m["metallic"], 0, 0, 1), num(m["emission"], 0, 0, 100)};
  auto graph = m["graph"].toObject(), nodes = graph["nodes"].toObject(),
       out = graph["outputs"].toObject();
  check(nodes.size() <= 64, "shader node limit");
  QMap<QString, int> indices;
  QSet<QString> active;
  std::function<int(QString)> visit = [&](QString id) {
    if (indices.contains(id))
      return indices[id];
    check(nodes.contains(id) && !active.contains(id),
          "missing or cyclic shader node " + id);
    active.insert(id);
    J o = nodes[id].toObject();
    Instruction i{};
    i.op = types.indexOf(o["type"].toString());
    check(i.op >= 0, "unknown shader type");
    QStringList fields{"type"};
    if (i.op == Value) {
      fields.append("value");
      i.value = constant(o["value"]);
    }
    if (i.op >= Add) {
      fields.append("a");
      i.a = visit(o["a"].toString());
    }
    if (i.op == Add || i.op == Multiply || i.op == Subtract || i.op == Mix ||
        i.op == Dot || i.op == Power) {
      fields.append("b");
      i.b = visit(o["b"].toString());
    }
    if (i.op == Mix) {
      fields.append("factor");
      i.factor = visit(o["factor"].toString());
    }
    for (auto key : o.keys())
      check(fields.contains(key), "unexpected shader field " + key);
    active.remove(id);
    order.append(id);
    code.append(i);
    return indices[id] = code.size() - 1;
  };
  QStringList fields{"color", "roughness", "metallic", "emission"};
  for (auto key : out.keys()) {
    int k = fields.indexOf(key);
    check(k >= 0, "invalid material output");
    outputs[k] = visit(out[key].toString());
  }
  check(code.size() == nodes.size(), "unconnected shader node");
}
Shading Shader::eval(V pos, V n, V uv, J *report) const {
  if (code.empty())
    return base;
  V r[64];
  int j = 0;
  for (const auto &i : code) {
    V a = r[i.a], b = r[i.b], x;
    switch (i.op) {
    case Value:
      x = i.value;
      break;
    case Position:
      x = pos;
      break;
    case Normal:
      x = n;
      break;
    case UV:
      x = uv;
      break;
    case Add:
      x = a + b;
      break;
    case Multiply:
      x = a * b;
      break;
    case Subtract:
      x = a - b;
      break;
    case Mix: {
      float f = std::clamp(r[i.factor].x(), 0.f, 1.f);
      x = a * (1 - f) + b * f;
      break;
    }
    case Noise:
      x = scalar(.5 + .5 * noise3(D(a.x(), a.y(), a.z()), 17, 3));
      break;
    case Checker:
      x = scalar(fmod(std::abs(floor(a.x()) + floor(a.y()) + floor(a.z())), 2));
      break;
    case Sine:
      for (int k = 0; k < 3; k++)
        x[k] = sin(a[k]);
      break;
    case Clamp:
      for (int k = 0; k < 3; k++)
        x[k] = std::clamp(a[k], 0.f, 1.f);
      break;
    case Dot:
      x = scalar(dot(a, b));
      break;
    case Power:
      for (int k = 0; k < 3; k++)
        x[k] = pow(std::max(1e-8f, a[k]), std::clamp(b[k], -8.f, 8.f));
      break;
    case Length:
      x = scalar(a.length());
      break;
    default:
      x = scalar(a[i.op - SplitX]);
    }
    for (int k = 0; k < 3; k++)
      x[k] = std::clamp(x[k], -1e6f, 1e6f);
    if (report)
      (*report)[order[j]] = arr(x);
    r[j++] = x;
  }
  Shading s = base;
  if (outputs[0] >= 0)
    for (int k = 0; k < 3; k++)
      s.color[k] = std::clamp(r[outputs[0]][k], 0.f, 1.f);
  if (outputs[1] >= 0)
    s.rough = std::clamp(r[outputs[1]].x(), 0.f, 1.f);
  if (outputs[2] >= 0)
    s.metal = std::clamp(r[outputs[2]].x(), 0.f, 1.f);
  if (outputs[3] >= 0)
    s.emission = std::clamp(r[outputs[3]].x(), 0.f, 100.f);
  return s;
}
J sampleMaterial(const Scene &scene, J args) {
  auto materials = scene.doc["materials"].toObject();
  QString id = args["id"].toString();
  check(materials.contains(id), "missing material");
  Shader shader(materials[id].toObject());
  A list, points = args["points"].toArray();
  check(!points.empty() && points.size() <= 256, "provide 1-256 points");
  for (auto x : points) {
    J p = x.toObject(), nodes;
    auto uv = p["uv"].toArray();
    check(uv.empty() || uv.size() == 2, "expected UV pair");
    auto s = shader.eval(vec(p["position"]),
                         vec(p["normal"], {0, 0, 1}).normalized(),
                         {num(uv.at(0)), num(uv.at(1)), 0}, &nodes);
    list.append(J{{"nodes", nodes},
                  {"color", arr(s.color)},
                  {"roughness", s.rough},
                  {"metallic", s.metal},
                  {"emission", s.emission}});
  }
  return {{"samples", list}, {"order", A::fromStringList(shader.order)}};
}
void Scene::configureLights() {
  lights.clear();
  auto list = doc["lights"].toArray();
  check(list.size() <= 32, "light limit");
  for (auto v : list) {
    J a = v.toObject();
    QString type = a["type"].toString();
    Light l;
    l.kind = QStringList{"sun", "point", "spot", "area"}.indexOf(type);
    check(l.kind >= 0, "unknown light type");
    for (auto key : a.keys())
      check(QStringList{"type", "power", "position", "direction", "color",
                        "angle", "radius"}
                .contains(key),
            "unexpected light field");
    if (l.kind != 0)
      check(a["position"].isArray(), "missing light position");
    l.position = vec(a["position"]);
    l.direction = vec(a["direction"], {0, 0, -1}).normalized();
    check(!l.direction.isNull(), "invalid light direction");
    l.color =
        constant(a["color"].toString("#ffffff")) * required(a, "power", 0);
    l.radius = num(a["radius"], l.kind == 3 ? .1 : 0, 0);
    l.cone = cos(real(a["angle"], 35, 1, 179) * M_PI / 360);
    lights.append(l);
  }
  auto cam = doc["camera"].toObject();
  aperture = num(cam["aperture"], 0, 0);
  focus = num(cam["focus_distance"], (target - eye).length(), 1e-9);
  ortho = num(cam["ortho_width"], 0, 0);
  check(!aperture || !ortho, "aperture needs perspective");
}
