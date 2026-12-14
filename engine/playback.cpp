#include "dynamics.h"
namespace dyn {
void bind(const Scene &s) {
  auto d = config(s.doc), bake = cache(s.doc);
  if (bake.empty())
    return;
  check(bake["version"] == 1 && bake["binding"] == binding(s.doc),
        "stale simulation, clear cache before changing dependencies");
  auto frames = bake["frames"].toArray();
  check(!frames.empty() &&
            frames.size() == bake["end"].toInt() - bake["start"].toInt() + 1,
        "bad simulation range");
  check(bake["sha256"] == digest({{"frames", frames}}),
        "simulation checksum mismatch");
  for (auto id : d["fields"].toObject().keys())
    check(!s.doc["objects"].toObject().contains(id), "duplicate field name");
}
Matrix bodyMatrix(const J &b, D scale) {
  auto r = b["quaternion"].toArray();
  check(r.size() == 4, "invalid orientation");
  manifold::vec4 q(real(r[0]), real(r[1]), real(r[2]), real(r[3]));
  return la::mul(la::mul(la::translation_matrix(xyz(b["position"])),
                         la::rotation_matrix(la::normalize(q))),
                 la::scaling_matrix(scale));
}
Surface surface(const J &data, J args) {
  check(data.contains("max_compression"), "surface needs liquid");
  auto p = unpack(data);
  double cell = required(args, "cell", 1e-6),
         r = real(args["radius"], data["radius"].toDouble() * 1.55, cell,
                  cell * 10);
  D lo = xyz(data["min"]) - D(2 * r + cell * 2),
    hi = xyz(data["max"]) + D(2 * r + cell * 2);
  D count = (hi - lo) / cell;
  check(count.x * count.y * count.z < 1200000, "increase cell spacing");
  using Key = std::array<int, 3>;
  auto key = [&](D x) {
    D v = (x - lo) / (2 * r);
    return Key{int(floor(v.x)), int(floor(v.y)), int(floor(v.z))};
  };
  std::map<Key, QVector<D>> bins;
  for (auto x : p) {
    auto c = key(x);
    for (int i = -1; i <= 1; i++)
      for (int j = -1; j <= 1; j++)
        for (int k = -1; k <= 1; k++)
          bins[{c[0] + i, c[1] + j, c[2] + k}].append(x);
  }
  const auto &grid = bins;
  auto solid = M::LevelSet(
      [&](D x) {
        auto c = key(x);
        double density = 0;
        auto it = grid.find(c);
        if (it != grid.end()) {
          for (auto z : it->second) {
            double d = std::max(0., 1 - norm2(z - x) / (4 * r * r));
            density += d * d * d;
          }
        }
        return density - .421875;
      },
      {lo, hi}, cell, 0, cell * .02, false);
  validSolid(solid, "liquid isosurface");
  Surface surf(solid);
  check(surf.t.size() <= 750000, "surface exceeds bake budget");
  return surf;
}
void display(Scene &s, const J &frame) {
  s.gas = {};
  auto cfg = config(s.doc)["fields"].toObject();
  for (auto id : cfg.keys()) {
    const J def = cfg[id].toObject(), state = field(frame, id);
    if (state["gas"].toBool()) {
      s.gas = state;
      s.gas["absorption"] = real(def["absorption"], 5, 0, 1000);
      s.gas["brightness"] = real(def["brightness"], 2, 0, 1000);
      s.gas["id"] = id;
      continue;
    }
    auto points = unpack(state);
    double r = required(state, "radius", 1e-10);
    Surface out;
    int w = def["columns"].toInt();
    if (def.contains("surface_cell")) {
      J args{{"cell", def["surface_cell"]}};
      if (def.contains("surface_radius"))
        args["radius"] = def["surface_radius"];
      out = surface(state, args);
    } else if (w || !def["triangles"].toArray().empty()) {
      out.p = points;
      if (w) {
        check(w >= 2 && w <= points.size() && points.size() % w == 0,
              "bad cloth grid");
        for (int i = w; i < points.size(); i++)
          if (i % w)
            out.quad(i - w - 1, i - w, i, i - 1);
      }
      for (auto row : def["triangles"].toArray()) {
        auto f = row.toArray();
        check(f.size() == 3, "bad triangle");
        for (auto index : f)
          out.t.append(integer(index, 0, points.size() - 1));
      }
    } else {
      // Low-poly proxies for particles. A continuous surface is available via
      // fluid.surface.
      static Surface sphere(M::Sphere(1, 8));
      for (auto p : points) {
        unsigned base = out.p.size();
        for (auto v : sphere.p)
          out.p.append(p + v * r);
        for (auto i : sphere.t)
          out.t.append(i + base);
      }
      if (def["solver"] == "xpbd")
        for (auto edge : def["edges"].toArray()) {
          auto e = edge.toArray();
          check(e.size() == 2, "invalid edge");
          auto a = points[integer(e[0], 0, points.size() - 1)],
               b = points[integer(e[1], 0, points.size() - 1)];
          auto n = safeNormal(b - a);
          if (la::length(n) < .1)
            continue;
          D x = safeNormal(
                la::cross(n, abs(n.z) < .9 ? D(0, 0, 1) : D(1, 0, 0))),
            y = la::cross(n, x);
          int base = out.p.size();
          for (int k = 0; k < 8; k++) {
            double angle = M_PI * k * .25;
            D delta = r * .7 * (x * cos(angle) + y * sin(angle));
            out.p.append(a + delta);
            out.p.append(b + delta);
            int i = base + k * 2, j = base + (k + 1) % 8 * 2;
            out.quad(i, j, j + 1, i + 1);
          }
        }
    }
    Mesh m;
    m.id = id;
    m.coordinates = out.p;
    m.indices = m.triangles = out.t;
    for (auto v : out.p)
      m.points.append(V(v.x, v.y, v.z));
    m.shader = Shader({{"color", def["color"].toString("#258fd5")},
                       {"roughness", .24},
                       {"transmission", def["transmission"]},
                       {"ior", def["ior"]}});
    m.color = m.shader.base.color;
    m.rough = .24;
    m.metal = 0;
    m.emission = 0;
    s.stats[id] = J{{"vertices", int(m.points.size())},
                    {"triangles", int(m.indices.size() / 3)},
                    {"simulation_proxy", true}};
    s.meshes.append(m);
  }
}
} // namespace dyn
