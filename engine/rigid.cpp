#include <Jolt/Jolt.h>

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/RegisterTypes.h>

#include "dynamics.h"
namespace dyn {
using namespace JPH;
namespace {
struct Layers : BroadPhaseLayerInterface,
                ObjectLayerPairFilter,
                ObjectVsBroadPhaseLayerFilter {
  uint GetNumBroadPhaseLayers() const override { return 2; }
  BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer layer) const override {
    return BroadPhaseLayer((uint8)layer);
  }
  bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override {
    return a || b;
  }
  bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override {
    return a || b == BroadPhaseLayer(1);
  }
};
Vec3 vec3(D p) { return Vec3(float(p.x), float(p.y), float(p.z)); }
template <class T> D asD(const T &p) { return {p.GetX(), p.GetY(), p.GetZ()}; }
struct Contacts : ContactListener {
  QStringList names;
  A rows;
  double depth = 0;
  int count = 0, step = 0;
  void record(const Body &a, const Body &b, const ContactManifold &m,
              bool added) {
    if (m.mPenetrationDepth < 0)
      return;
    count++;
    depth = std::max(depth, double(m.mPenetrationDepth));
    if (rows.size() < 128)
      rows.append(J{{"a", names.at(a.GetUserData())},
                    {"b", names.at(b.GetUserData())},
                    {"substep", step},
                    {"new", added},
                    {"point", values(asD(m.GetWorldSpaceContactPointOn1(0)))},
                    {"normal", values(asD(m.mWorldSpaceNormal))},
                    {"penetration", m.mPenetrationDepth}});
  }
  void OnContactAdded(const Body &a, const Body &b, const ContactManifold &m,
                      ContactSettings &) override {
    record(a, b, m, true);
  }
  void OnContactPersisted(const Body &a, const Body &b,
                          const ContactManifold &m,
                          ContactSettings &) override {
    record(a, b, m, false);
  }
};
struct Lib {
  Lib() {
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory;
    RegisterTypes();
  }
  ~Lib() {
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance = nullptr;
  }
};
struct State {
  BodyID id;
  D offset;
  double mass;
  D half;
  bool sphere;
};
struct Link {
  Ref<DistanceConstraint> c;
  double limit, peak;
  bool broken;
};
} // namespace
void rigid(const Scene &s, const Step &t, QVector<J> &frames) {
  const J cfg = config(s.doc), world = cfg["world"].toObject(),
          bodies = cfg["bodies"].toObject(),
          springs = cfg["springs"].toObject(),
          impulses = cfg["impulses"].toObject();
  check(bodies.size() <= 1024 && springs.size() <= 2048 &&
            impulses.size() <= 4096,
        "body or constraint budget");
  auto advance = particleStepper(s, t);
  if (bodies.empty()) {
    check(springs.empty() && impulses.empty(), "no rigid bodies");
    for (int i = 0; i < frames.size(); i++) {
      if (i)
        for (int k = 0; k < t.sub; k++)
          advance(nullptr, {});
      advance(&frames[i], {});
    }
    return;
  }
  static Lib lib;
  Layers layers;
  Contacts contacts;
  TempAllocatorImplWithMallocFallback allocator(32 * 1024 * 1024);
  JobSystemSingleThreaded jobs(cMaxPhysicsJobs);
  auto sys = std::make_unique<PhysicsSystem>();
  sys->Init(2048, 0, 32768, 16384, layers, layers, layers);
  sys->SetGravity(vec3(t.gravity));
  sys->SetContactListener(&contacts);
  auto settings = sys->GetPhysicsSettings();
  settings.mNumVelocitySteps = whole(world, "velocity_iterations", 10, 1, 128);
  settings.mNumPositionSteps = whole(world, "position_iterations", 3, 1, 128);
  settings.mDeterministicSimulation = true;
  sys->SetPhysicsSettings(settings);
  auto &bi = sys->GetBodyInterface();
  QMap<QString, State> states;
  QMap<QString, Link> links;
  auto cleanup = qScopeGuard([&] {
    for (auto &l : links)
      if (!l.broken)
        sys->RemoveConstraint(l.c);
    for (auto &b : states) {
      bi.RemoveBody(b.id);
      bi.DestroyBody(b.id);
    }
  });
  for (auto name : bodies.keys()) {
    const J params = bodies[name].toObject(),
            obj = s.doc["objects"].toObject()[name].toObject();
    const Mesh *mesh = nullptr;
    for (auto &m : s.meshes)
      if (m.id == name)
        mesh = &m;
    check(mesh && !obj.contains("gravity") &&
              obj["parent"].toString().isEmpty() &&
              obj["keys"].toArray().empty() && mesh->bones.empty() &&
              !obj.contains("source"),
          "requires unparented unanimated local mesh: " + name);
    check(obj["kind"] != "graph", "bake graph geometry before binding body");
    for (auto item : obj["modifiers"].toArray())
      check(!item.toObject().contains("tool"),
            "bake external dependencies first");
    auto motion = params["motion"].toString(),
         shape = params["shape"].toString();
    bool active = motion == "dynamic";
    check(active || motion == "static", "invalid motion");
    double mass = active ? required(params, "mass", 1e-6) : 0;
    D scale = xyz(obj["scale"], D(1)), lo(INFINITY), hi(-INFINITY);
    for (auto p : mesh->coordinates)
      for (int k = 0; k < 3; k++) {
        double x = p[k] * scale[k];
        lo[k] = std::min(lo[k], x);
        hi[k] = std::max(hi[k], x);
      }
    D half = (hi - lo) * .5, offset = (lo + hi) * .5;
    check(std::min({half.x, half.y, half.z}) >= .0001 && la::length(half) < 1e4,
          "unsupported collider dimensions");
    RefConst<Shape> collider;
    if (shape == "box")
      collider = new BoxShape(
          vec3(half),
          float(std::min({.01, half.x * .08, half.y * .08, half.z * .08})));
    else if (shape == "sphere") {
      check(std::max({half.x, half.y, half.z}) -
                    std::min({half.x, half.y, half.z}) <
                half.x * .0001,
            "sphere needs equal diameters");
      collider = new SphereShape(float(half.x));
    } else if (shape == "hull") {
      check(mesh->coordinates.size() <= 50000, "convex input budget");
      Array<Vec3> vertices;
      for (auto p : mesh->coordinates)
        vertices.push_back(vec3(p * scale - offset));
      auto result = ConvexHullShapeSettings(vertices, 0).Create();
      check(result.IsValid(), "convex hull creation failed");
      collider = result.Get();
    } else
      throw std::runtime_error("expected box, sphere or hull");
    D angles = xyz(obj["rotation"]) * (M_PI / 180.);
    Quat q = (Quat::sRotation(Vec3::sAxisZ(), angles.z) *
              Quat::sRotation(Vec3::sAxisY(), angles.y) *
              Quat::sRotation(Vec3::sAxisX(), angles.x))
                 .Normalized();
    D start = xyz(obj["position"]) + asD(q * vec3(offset));
    BodyCreationSettings desc(
        collider, RVec3(start.x, start.y, start.z), q,
        active ? EMotionType::Dynamic : EMotionType::Static, active ? 1 : 0);
    desc.mUserData = contacts.names.size();
    contacts.names.append(name);
    desc.mFriction = real(params["friction"], .45, 0, 5);
    desc.mRestitution = real(params["restitution"], 0, 0, 1);
    if (active) {
      desc.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
      desc.mMassPropertiesOverride.mMass = mass;
      desc.mLinearVelocity = vec3(xyz(params["velocity"]));
      desc.mAngularVelocity = vec3(xyz(params["angular"]));
      check(desc.mLinearVelocity.Length() <= 500 &&
                desc.mAngularVelocity.Length() <= 78,
            "initial speed exceeds Jolt limits");
      desc.mLinearDamping = real(params["damping"], 0, 0, 1);
      desc.mAngularDamping = real(params["angular_damping"], 0, 0, 1);
      desc.mGravityFactor = real(params["gravity_factor"], 1, -100, 100);
      desc.mAllowSleeping = params["sleep"].toBool(true);
      if (params["ccd"].toBool())
        desc.mMotionQuality = EMotionQuality::LinearCast;
    }
    auto id = bi.CreateAndAddBody(desc, active ? EActivation::Activate
                                               : EActivation::DontActivate);
    check(!id.IsInvalid(), "body allocation failed");
    states[name] = {id, offset, mass, half, shape == "sphere"};
  }
  for (auto key : springs.keys()) {
    const auto o = springs[key].toObject();
    auto a = o["first"].toString(), b = o["second"].toString();
    check(a != b && states.contains(a) && states.contains(b) &&
              (states[a].mass || states[b].mass),
          "invalid spring endpoints");
    DistanceConstraintSettings def;
    def.mPoint1 = bi.GetCenterOfMassPosition(states[a].id);
    def.mPoint2 = bi.GetCenterOfMassPosition(states[b].id);
    def.mMinDistance = def.mMaxDistance = required(o, "length", 1e-7);
    def.mLimitsSpringSettings.mFrequency = real(o["frequency"], 0, 0, 10000);
    def.mLimitsSpringSettings.mDamping = real(o["damping"], .5, 0, 10);
    auto *link = static_cast<DistanceConstraint *>(
        bi.CreateConstraint(&def, states[a].id, states[b].id));
    check(link, "constraint failed");
    sys->AddConstraint(link);
    links[key] = {link, real(o["break_force"], 0, 0), 0, false};
  }
  for (auto entry : impulses) {
    auto o = entry.toObject();
    auto id = o["body"].toString();
    check(states.contains(id) && states[id].mass > 0,
          "impulse needs dynamic body");
    integer(o["frame"], t.first, t.last - 1);
  }
  sys->OptimizeBroadPhase();
  Contact exchange = [&](QString name, D &p, D &v, double radius, double mass,
                         double bounce) -> D {
    const auto &b = states[name];
    RVec3 center;
    Quat rot;
    bi.GetPositionAndRotation(b.id, center, rot);
    D local = asD(rot.Conjugated() * vec3(p - asD(center)));
    D delta = local;
    if (!b.sphere)
      for (int k = 0; k < 3; k++)
        delta[k] -= std::clamp(local[k], -b.half[k], b.half[k]);
    double len = la::length(delta),
           penetration = radius + (b.sphere ? b.half.x : 0) - len;
    if (penetration <= 0)
      return D{};
    D normal;
    if (len > 1e-10)
      normal = delta / len;
    else {
      int axis = 0;
      for (int k = 1; k < 3; k++)
        if (b.half[k] - abs(local[k]) < b.half[axis] - abs(local[axis]))
          axis = k;
      normal = D{};
      normal[axis] = local[axis] < 0 ? -1 : 1;
      if (!b.sphere)
        penetration += b.half[axis] - abs(local[axis]);
    }
    D n = la::normalize(asD(rot * vec3(normal)));
    p += n * penetration;
    D arm = p - n * radius - asD(center);
    D vel = asD(bi.GetLinearVelocity(b.id)) +
            la::cross(asD(bi.GetAngularVelocity(b.id)), arm);
    double closing = la::dot(vel - v, n);
    if (closing <= 0)
      return D{};
    D torque = la::cross(arm, n);
    double inv = 1 / mass;
    if (b.mass)
      inv += 1 / b.mass +
             la::dot(torque,
                     asD(bi.GetInverseInertia(b.id).Multiply3x3(vec3(torque))));
    D j = n * ((1 + bounce) * closing / inv);
    v += j / mass;
    if (b.mass)
      bi.AddImpulse(b.id, vec3(-j), center + RVec3(arm.x, arm.y, arm.z));
    return -j;
  };
  for (int f = t.first; f <= t.last; f++) {
    contacts.count = 0;
    contacts.depth = 0;
    contacts.rows = {};
    for (auto &l : links)
      l.peak = 0;
    if (f > t.first) {
      for (auto entry : impulses) {
        auto o = entry.toObject();
        if (o["frame"].toInt() != f - 1)
          continue;
        auto id = states[o["body"].toString()].id;
        auto force = vec3(xyz(o["impulse"]));
        if (o.contains("point")) {
          D x = xyz(o["point"]);
          bi.AddImpulse(id, force, RVec3(x.x, x.y, x.z));
        } else
          bi.AddImpulse(id, force);
      }
      for (int step = 0; step < t.sub; step++) {
        contacts.step = step;
        check(sys->Update(float(t.dt), 1, &allocator, &jobs) ==
                  EPhysicsUpdateError::None,
              "Jolt exhausted contact budget");
        advance(nullptr, exchange);
        for (auto &link : links)
          if (!link.broken) {
            link.peak = std::max(
                link.peak, std::abs(link.c->GetTotalLambdaPosition()) / t.dt);
            if (link.limit > 0 && link.peak > link.limit) {
              sys->RemoveConstraint(link.c);
              link.broken = true;
            }
          }
      }
    }
    J bodyRows, linkRows;
    double energy = 0, potential = 0;
    D momentum{};
    for (auto name : states.keys()) {
      auto b = states[name];
      RVec3 pos;
      Quat rot;
      bi.GetPositionAndRotation(b.id, pos, rot);
      auto p = asD(pos) - asD(rot * vec3(b.offset));
      auto v = asD(bi.GetLinearVelocity(b.id)),
           omega = asD(bi.GetAngularVelocity(b.id)),
           com = asD(bi.GetCenterOfMassPosition(b.id));
      check(std::isfinite(norm2(p) + norm2(omega) + norm2(v)),
            "nonfinite body state");
      double kinetic = .5 * b.mass * norm2(v);
      if (b.mass) {
        auto inertia = bi.GetInverseInertia(b.id).Inversed3x3();
        kinetic += .5 * la::dot(omega, asD(inertia.Multiply3x3(vec3(omega))));
      }
      energy += kinetic;
      potential -= b.mass * la::dot(t.gravity, com) *
                   real(bodies[name].toObject()["gravity_factor"], 1);
      momentum += b.mass * v;
      bodyRows[name] =
          J{{"position", values(p)},
            {"center", values(com)},
            {"quaternion", A{rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW()}},
            {"velocity", values(v)},
            {"speed", la::length(v)},
            {"angular", values(omega)},
            {"kinetic", kinetic},
            {"mass", b.mass},
            {"active", bi.IsActive(b.id)}};
    }
    for (auto name : links.keys()) {
      auto &l = links[name];
      linkRows[name] = J{{"peak_force", l.peak}, {"broken", l.broken}};
    }
    auto &row = frames[f - t.first];
    advance(&row, {});
    row["bodies"] = bodyRows;
    row["springs"] = linkRows;
    row["contacts"] = contacts.count;
    row["witnesses"] = contacts.rows;
    row["max_penetration"] = contacts.depth;
    row["kinetic"] = energy;
    row["potential"] = potential;
    row["momentum"] = values(momentum);
    D total = momentum;
    double totalEnergy = energy;
    int transfers = 0;
    for (auto field : row["fields"].toObject()) {
      auto data = field.toObject();
      total += xyz(data["momentum"]);
      totalEnergy += data["kinetic"].toDouble();
      transfers += data["exchanges"].toInt();
    }
    if (transfers || !cfg["fields"].toObject().empty()) {
      row["combined_momentum"] = values(total);
      row["combined_kinetic"] = totalEnergy;
      row["exchanges"] = transfers;
    }
  }
}
} // namespace dyn
