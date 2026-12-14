#include "model.h"
namespace {
struct Cached {
  M solid;
  J details;
};
void validateNode(const QString &type, const J &args, bool input) {
  // Whitelists keep misspelled dimensional inputs from reverting to defaults.
  static const QMap<QString, QString> sources = {
      {"object", "id"},
      {"box", "size"},
      {"cylinder", "height radius top segments"},
      {"sphere", "radius segments"},
      {"torus", "radius tube segments"},
      {"curve", "points radius segments"},
      {"sweep", "points radius radii segments twist"},
      {"mesh", "vertices faces"},
      {"loft", "rings"},
      {"extrude", "profile height divisions twist"},
      {"lathe", "profile segments"},
      {"terrain", "resolution frequency amplitude size octaves seed"},
      {"metaballs", "cell blend balls"},
      {"math", "operation a b"}};
  static const QMap<QString, QString> operations = {
      {"boolean", "mode"},
      {"shrinkwrap", "strength limit"},
      {"trim", "axis offset"},
      {"bevel", "width"},
      {"hull", ""},
      {"transform", "position rotation scale"},
      {"subdivide", "smooth factor"},
      {"decimate", "tolerance"},
      {"mirror", "axis"},
      {"radial", "radius count phase center"},
      {"array", "count offset"},
      {"grid", "count columns extent center"},
      {"scatter", "count extent center seed variation"},
      {"deform", "mode axis center side amount span seed octaves"},
      {"lattice", "offsets"},
      {"remesh", "cell wall offset"},
      {"adaptive", "center radius length levels"},
      {"smooth", "strength center radius"},
      {"sculpt", "strokes opacity symmetry levels edge_length reject_flips "
                 "require_effect max_displacement"},
      {"region", "faces distance inset"}};
  auto &table = input ? operations : sources;
  check(table.contains(type), "unknown node or wrong input count: " + type);
  auto fields = table[type].split(' ');
  for (auto k : args.keys())
    check(fields.contains(k) && !args[k].isNull(),
          "unexpected argument " + type + "." + k);
  for (auto k : {"resolution", "count", "segments", "levels", "factor",
                 "columns", "seed", "octaves", "divisions"})
    if (args.contains(k))
      integer(args[k], -1000000000, 1000000000);
  if (type == "box")
    check(args["size"].isArray(), "box size required");
  if (type == "cylinder" || type == "sphere" || type == "torus" ||
      type == "curve")
    required(args, "radius", 1e-9);
  if (type == "cylinder" || type == "extrude")
    required(args, "height", 1e-9);
  if (type == "boolean")
    check(args["mode"].isString(), "boolean mode required");
  if (type == "object")
    check(args["id"].isString(), "object id required");
  if (type == "transform")
    check(!args.empty(), "provide a transform");
}
struct NodeValue {
  M solid;
  double number = 0;
  bool scalar = false;
  QByteArray key;
};
QByteArray digest(const J &o) {
  return QCryptographicHash::hash(
      QJsonDocument(o).toJson(QJsonDocument::Compact),
      QCryptographicHash::Sha256);
}
double arithmetic(const J &o) {
  QString f = o["operation"].toString();
  double a = required(o, "a"), b = real(o["b"]);
  if (f == "sin")
    return sin(a * M_PI / 180);
  if (f == "cos")
    return cos(a * M_PI / 180);
  if (f == "abs")
    return std::abs(a);
  if (f == "sqrt" && a >= 0)
    return sqrt(a);
  required(o, "b");
  if (f == "add")
    return a + b;
  if (f == "subtract")
    return a - b;
  if (f == "multiply")
    return a * b;
  if (f == "divide" && b != 0)
    return a / b;
  if (f == "min")
    return std::min(a, b);
  if (f == "max")
    return std::max(a, b);
  throw std::runtime_error("invalid math operation or domain");
}
} // namespace
M graph(const J &spec, Lookup external, J &report) {
  // A node's cache key covers resolved arguments and the transitive inputs.
  // Each worker thread owns its cache, bounded by evaluated triangle cost.
  static thread_local QCache<QByteArray, Cached> cache(450000);
  check(spec["version"].toInt() == 1, "unsupported graph version");
  const auto nodes = spec["nodes"].toObject(),
             params = spec["parameters"].toObject();
  check(!nodes.empty() && nodes.size() <= 256 && params.size() <= 128,
        "graph size");
  double unit = units(spec);
  static const QRegularExpression pattern("^[A-Za-z_][A-Za-z_0-9]{0,63}$");
  for (auto k : params.keys())
    check(pattern.match(k).hasMatch() && params[k].isDouble(),
          "invalid number parameter " + k);
  for (auto k : nodes.keys())
    check(pattern.match(k).hasMatch() && nodes[k].isObject(),
          "invalid node " + k);
  QMap<QString, NodeValue> evaluated;
  QSet<QString> active, used;
  J stats;
  A order;
  int total = 0;
  std::function<NodeValue(QString)> eval;
  std::function<QJsonValue(QJsonValue, int)> resolve =
      [&](QJsonValue v, int depth) -> QJsonValue {
    check(depth < 12, "parameter nesting limit");
    if (v.isString()) {
      auto s = v.toString();
      if (s.startsWith('$')) {
        check(params.contains(s.mid(1)), "missing parameter " + s);
        used.insert(s.mid(1));
        return params[s.mid(1)];
      }
      if (s.startsWith('@')) {
        auto n = eval(s.mid(1));
        check(n.scalar, "expected math node " + s);
        return n.number;
      }
    }
    if (v.isArray()) {
      A a;
      for (auto x : v.toArray())
        a.append(resolve(x, depth + 1));
      return a;
    }
    if (v.isObject()) {
      J o = v.toObject();
      for (auto k : o.keys())
        o[k] = resolve(o.value(k), depth + 1);
      return o;
    }
    return v;
  };
  eval = [&](QString name) -> NodeValue {
    if (evaluated.contains(name))
      return evaluated[name];
    check(nodes.contains(name), "missing node " + name);
    check(!active.contains(name) && active.size() < 64,
          "node cycle or depth at " + name);
    active.insert(name);
    auto raw = nodes[name].toObject();
    for (auto key : raw.keys())
      check(QStringList{"type", "input", "tool", "args"}.contains(key),
            "unexpected node field " + key);
    QString type = raw.value("type").toString();
    check(!type.isEmpty(), "node has no type");
    check(!raw.contains("args") || raw.value("args").isObject(),
          "expected node argument object");
    J args = resolve(raw.value("args").toObject(), 0).toObject();
    for (auto k :
         {"unit", "type", "kind", "source", "modifiers", "tool", "input"})
      check(!args.contains(k), "reserved node argument " + QString(k));
    validateNode(type, args, raw.contains("input"));
    NodeValue value;
    J info{{"type", type}};
    if (type == "math") {
      check(!raw.contains("input") && !raw.contains("tool"), "math uses args");
      value.scalar = true;
      value.number = arithmetic(args);
      check(std::isfinite(value.number), "nonfinite math output");
      info["value"] = value.number;
    } else {
      J key{{"type", type}, {"args", args}, {"unit", unit}};
      auto input = raw.value("input").toString(),
           tool = raw.value("tool").toString();
      bool binary = type == "boolean" || type == "shrinkwrap";
      check(binary == raw.contains("tool"),
            "binary nodes require tool; omit it otherwise");
      NodeValue a, b;
      if (raw.contains("input")) {
        a = eval(input);
        check(!a.scalar, "geometry input required");
        key["input"] = QString(a.key.toHex());
      }
      if (binary) {
        b = eval(tool);
        check(!b.scalar, "geometry tool required");
        key["tool"] = QString(b.key.toHex());
      }
      if (type == "object") {
        check(!raw.contains("input"), "object source takes no input");
        auto object = external(args.value("id").toString());
        key["external"] = Surface(object).fingerprint();
        value.solid = object.Scale(D(1 / unit));
      }
      value.key = digest(key);
      if (auto saved = cache.object(value.key)) {
        value.solid = saved->solid;
        info = saved->details;
        info["cached"] = true;
      } else {
        info["cached"] = false;
        if (type != "object") {
          if (raw.contains("input")) {
            args["type"] = type;
            if (binary)
              args["tool"] = tool;
            value.solid = modelOp(
                a.solid, args,
                [&](QString requested) {
                  check(binary && requested == tool, "invalid graph link");
                  return b.solid;
                },
                info);
          } else {
            args["kind"] = type;
            value.solid = modelSource(args);
          }
        }
        if (type == "sculpt")
          info["unit"] = spec["unit"];
        validSolid(value.solid, name);
        cache.insert(value.key, new Cached{value.solid, info},
                     std::max(32, int(value.solid.NumTri())));
      }
      validSolid(value.solid, name);
      total += value.solid.NumTri();
      check(total <= 6000000, "graph triangle budget");
      info["triangles"] = int(value.solid.NumTri());
      info["volume"] = value.solid.Volume();
      info["key"] = QString(value.key.toHex());
    }
    stats[name] = info;
    order.append(name);
    active.remove(name);
    evaluated.insert(name, value);
    return value;
  };
  auto output = eval(spec["output"].toString());
  check(!output.scalar, "output must be geometry");
  // Require connected graphs so misspelled links and unused branches cannot
  // hide mistakes.
  check(evaluated.size() == nodes.size(),
        "disconnected graph nodes; connect all nodes to output");
  for (auto k : params.keys())
    check(used.contains(k), "unused graph parameter " + k);
  report["nodes"] = stats;
  report["order"] = order;
  report["unit"] = spec["unit"];
  report["evaluated_triangles"] = total;
  return output.solid.Scale(D(unit));
}
