#include "sim/physics.hpp"
#include "sim/bullet_map.hpp"
#include <btBulletDynamicsCommon.h>
#include <vector>

namespace lb
{
namespace
{
btVector3 bt(Vec3 v)
{
    return {v.x, v.y, v.z};
}
Vec3 vec(const btVector3 &v)
{
    return {v.x(), v.y(), v.z()};
}
constexpr float skin = .02f;
// What stops a pilot or a shot: the level, and the rubble big enough.
constexpr int solid = btBroadphaseProxy::StaticFilter | btBroadphaseProxy::DebrisFilter | 64; // and the mounds
constexpr float centerOffset = tuning::capsuleHeight * .5f;

// Ignores contacts the shape is already leaving, so a capsule resting on a
// wall can still slide away from it.
struct SweepCallback : btCollisionWorld::ClosestConvexResultCallback
{
    btVector3 direction;
    SweepCallback(const btVector3 &from, const btVector3 &to)
        : ClosestConvexResultCallback(from, to), direction((to - from).normalized())
    {
    }
    btScalar addSingleResult(btCollisionWorld::LocalConvexResult &r, bool normalInWorldSpace) override
    {
        btVector3 n = normalInWorldSpace ? r.m_hitNormalLocal
                                         : r.m_hitCollisionObject->getWorldTransform().getBasis() * r.m_hitNormalLocal;
        if (n.dot(direction) > 0)
        {
            return 1;
        }
        return ClosestConvexResultCallback::addSingleResult(r, normalInWorldSpace);
    }
};
struct PenetrationCallback : btCollisionWorld::ContactResultCallback
{
    const btCollisionObject *self;
    btVector3 push{0, 0, 0};
    float deepest = 0;
    explicit PenetrationCallback(const btCollisionObject *o) : self(o)
    {
    }
    btScalar addSingleResult(btManifoldPoint &cp, const btCollisionObjectWrapper *a, int, int,
                             const btCollisionObjectWrapper *, int, int) override
    {
        float depth = -cp.getDistance();
        if (depth <= 0)
        {
            return 0;
        }
        btVector3 n = cp.m_normalWorldOnB * (a->getCollisionObject() == self ? 1.f : -1.f);
        if (depth > deepest)
        {
            deepest = depth;
        }
        push += n * depth;
        return 0;
    }
};
} // namespace

// The bots look around while the picture is drawn, which asks as well. Bullet's
// searches only share the memory in which they keep what is left to visit:
// here each thread has its own. Nothing may move meanwhile, nor contactTest be used.
struct Lookout : btDbvtBroadphase
{
    void rayTest(const btVector3 &from, const btVector3 &to, btBroadphaseRayCallback &ray, const btVector3 &low, const btVector3 &high) override
    {
        struct Visit : btDbvt::ICollide
        {
            btBroadphaseRayCallback &ray;
            explicit Visit(btBroadphaseRayCallback &r) : ray(r)
            {
            }
            void Process(const btDbvtNode *leaf) override
            {
                ray.process(static_cast<btDbvtProxy *>(leaf->data));
            }
        } visit(ray);
        thread_local btAlignedObjectArray<const btDbvtNode *> left;
        for (const btDbvt &set : m_sets)
        {
            set.rayTestInternal(set.m_root, from, to, ray.m_rayDirectionInverse, ray.m_signs, ray.m_lambda_max, low, high, left, visit);
        }
    }
};

struct PhysicsWorld::Impl
{
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    Lookout broadphase;
    btSequentialImpulseConstraintSolver solver;
    std::unique_ptr<btCollisionWorld> owned;
    btCollisionWorld &world;
    bullet::Scenery scenery;
    std::unique_ptr<Structure> structure;
    btCapsuleShape capsule{tuning::capsuleRadius, tuning::capsuleHeight - 2 * tuning::capsuleRadius};
    btCollisionObject probe;
    float floorLevel = 0;
    std::vector<Transit> transits;
    std::vector<std::pair<int, int>> anchors; // chunks under both ends of each one
    std::vector<int> lamps; // and over each light
    Environment environment;

    explicit Impl(const MapData &map)
        : owned(map.building.slabs.empty() ? std::make_unique<btCollisionWorld>(&dispatcher, &broadphase, &config)
                                           : std::make_unique<btDiscreteDynamicsWorld>(&dispatcher, &broadphase,
                                                                                       &solver, &config)),
          world(*owned), scenery(world, map), transits(map.transits)
    {
        if (!map.building.slabs.empty())
        {
            structure = std::make_unique<Structure>(static_cast<btDiscreteDynamicsWorld &>(world), map.building);
        }
        for (const auto &t : transits)
        {
            // What each end is fixed to, when that can fall.
            auto &hold = anchors.emplace_back(-1, -1);
            if (structure && t.kind != TransitKind::Portal)
            {
                hold.first = structure->between(t.entrance + Vec3{0, .5f, 0}, t.entrance - Vec3{0, 1.2f, 0});
                hold.second = t.kind == TransitKind::Zip
                                  ? structure->between(t.exit + Vec3{0, .5f, 0}, t.exit - Vec3{0, 1.2f, 0})
                                  : -1;
            }
        }
        for (const auto &l : map.lights)
        {
            lamps.push_back(structure ? structure->between(l.position, l.position + Vec3{0, 2, 0}) : -1);
        }
        probe.setCollisionShape(&capsule);
        floorLevel = map.bounds.min.y;
        if (!map.building.grounds.empty())
        {
            // Over the void: well before the bottom of the rubble's grid, that
            // would stop the fall.
            floorLevel = std::max(floorLevel, map.building.ground - 12);
        }
    }
    // The rubble on the ground is one shape as wide as the arena, and the
    // dearest to ask: leave it out of the rays that pass above.
    int sees(Vec3 from, Vec3 to) const
    {
        return structure && std::min(from.y, to.y) > structure->peak() + .1f ? solid & ~64 : solid;
    }
    btTransform at(Vec3 feet) const
    {
        return btTransform(btQuaternion::getIdentity(), bt(feet + Vec3{0, centerOffset, 0}));
    }
    // Returns the hit fraction in [0, 1] and the contact normal.
    float sweep(Vec3 from, Vec3 to, Vec3 &normal) const
    {
        if ((to - from).lengthSq() < 1e-10f)
        {
            return 1;
        }
        SweepCallback cb(at(from).getOrigin(), at(to).getOrigin());
        cb.m_collisionFilterGroup = btBroadphaseProxy::CharacterFilter;
        cb.m_collisionFilterMask = solid;
        world.convexSweepTest(&capsule, at(from), at(to), cb, skin * .5f);
        if (!cb.hasHit())
        {
            return 1;
        }
        normal = vec(cb.m_hitNormalWorld).normalized();
        return cb.m_closestHitFraction;
    }
    void depenetrate(Vec3 &feet)
    {
        for (int i = 0; i < 4; i++)
        {
            probe.setWorldTransform(at(feet));
            PenetrationCallback cb(&probe);
            cb.m_collisionFilterGroup = btBroadphaseProxy::CharacterFilter;
            cb.m_collisionFilterMask = solid;
            world.contactTest(&probe, cb);
            if (cb.deepest < .001f)
            {
                return;
            }
            feet += vec(cb.push) * .8f + vec(cb.push.normalized()) * .002f;
        }
    }
    // Moves along delta, sliding over what it touches. Returns the distance
    // travelled in the horizontal plane.
    float slide(Vec3 &pos, Vec3 delta, Vec3 &velocity, bool grounded, bool &hitCeiling) const
    {
        Vec3 start = pos;
        Vec3 planes[3];
        int planeCount = 0;
        for (int iteration = 0; iteration < 4 && delta.lengthSq() > 1e-9f; iteration++)
        {
            Vec3 n;
            float t = sweep(pos, pos + delta, n);
            float length = delta.length();
            // Clearance is only needed against a surface. Subtracting it on
            // free sweeps steals 1.2 m/s on each axis at 60 Hz and shortens
            // the predicted flight even when there is no obstacle.
            float advance = t >= 1 ? 1.f : std::max(0.f, t - skin / length);
            pos += delta * advance;
            if (t >= 1)
            {
                break;
            }
            if (grounded && n.y < tuning::walkableNormal && n.y > -.3f)
            {
                // Treat steep faces as vertical walls so input cannot climb them.
                n = n.flat().normalized();
            }
            if (n.y < -.5f && velocity.y > 0)
            {
                hitCeiling = true;
            }
            Vec3 remaining = delta * (1 - advance);
            planes[planeCount < 3 ? planeCount++ : 2] = n;
            remaining -= n * remaining.dot(n);
            velocity -= n * std::min(0.f, velocity.dot(n));
            if (planeCount >= 2)
            {
                // Crease between two planes: slide along their intersection.
                Vec3 crease = planes[0].cross(planes[1]).normalized();
                remaining = crease * remaining.dot(crease);
                velocity = crease * velocity.dot(crease);
            }
            delta = remaining;
        }
        return (pos - start).flat().length();
    }
    bool ground(Vec3 &pos, float reach, Vec3 &normal) const
    {
        float t = sweep(pos, pos - Vec3{0, reach, 0}, normal);
        if (t >= 1 || normal.y < tuning::walkableNormal)
        {
            return false;
        }
        pos.y -= std::max(0.f, reach * t - skin);
        return true;
    }
};

PhysicsWorld::PhysicsWorld(const MapData &map) : impl(std::make_unique<Impl>(map))
{
}
PhysicsWorld::~PhysicsWorld() = default;

void PhysicsWorld::setPanels(const std::vector<uint8_t> &integrity, const std::vector<float> &sunk)
{
    impl->scenery.sync(integrity, sunk);
}

Structure *PhysicsWorld::structure() const
{
    return impl->structure.get();
}

void PhysicsWorld::setEnvironment(Environment e)
{
    impl->environment = std::move(e);
}
const Environment &PhysicsWorld::environment() const
{
    return impl->environment;
}

RayHit PhysicsWorld::raycast(Vec3 from, Vec3 to) const
{
    // Remembers which part of a compound was hit.
    struct Closest : btCollisionWorld::ClosestRayResultCallback
    {
        using ClosestRayResultCallback::ClosestRayResultCallback;
        int child = -1;
        btScalar addSingleResult(btCollisionWorld::LocalRayResult &r, bool world) override
        {
            child = r.m_localShapeInfo ? r.m_localShapeInfo->m_triangleIndex : -1;
            return ClosestRayResultCallback::addSingleResult(r, world);
        }
    } cb(bt(from), bt(to));
    cb.m_collisionFilterMask = impl->sees(from, to);
    impl->world.rayTest(bt(from), bt(to), cb);
    RayHit hit;
    if (cb.hasHit())
    {
        hit.hit = true;
        hit.distance = cb.m_closestHitFraction * distance(from, to);
        hit.point = vec(cb.m_hitPointWorld);
        hit.normal = vec(cb.m_hitNormalWorld).normalized();
        hit.panel = cb.m_collisionObject->getUserIndex();
        hit.chunk = impl->structure ? Structure::chunkOf(cb.m_collisionObject, cb.child) : -1;
    }
    return hit;
}

bool PhysicsWorld::lineOfSight(Vec3 from, Vec3 to) const
{
    // Whatever is in the way will do: no need to find the first.
    struct Any : btCollisionWorld::RayResultCallback
    {
        btScalar addSingleResult(btCollisionWorld::LocalRayResult &r, bool) override
        {
            m_collisionObject = r.m_collisionObject;
            return m_closestHitFraction = 0;
        }
    } cb;
    cb.m_collisionFilterMask = impl->sees(from, to);
    impl->world.rayTest(bt(from), bt(to), cb);
    return !cb.hasHit();
}

RayHit PhysicsWorld::sweepSphere(Vec3 from, Vec3 to, float radius) const
{
    RayHit hit;
    if ((to - from).lengthSq() < 1e-10f)
    {
        return hit;
    }
    btSphereShape sphere(radius);
    btTransform a(btQuaternion::getIdentity(), bt(from)), b(btQuaternion::getIdentity(), bt(to));
    btCollisionWorld::ClosestConvexResultCallback cb(bt(from), bt(to));
    cb.m_collisionFilterMask = solid;
    impl->world.convexSweepTest(&sphere, a, b, cb);
    if (cb.hasHit())
    {
        hit.hit = true;
        hit.distance = cb.m_closestHitFraction * distance(from, to);
        hit.point = lerp(from, to, cb.m_closestHitFraction);
        hit.normal = vec(cb.m_hitNormalWorld).normalized();
    }
    return hit;
}

float PhysicsWorld::floorBelow(Vec3 p, float maxDrop) const
{
    auto hit = raycast(p + Vec3{0, .5f, 0}, p - Vec3{0, maxDrop, 0});
    return hit.hit ? hit.point.y : p.y;
}

Vec3 PhysicsWorld::settled(Vec3 p) const
{
    return impl->structure ? Vec3{p.x, floorBelow(p, 60), p.z} : p;
}

bool PhysicsWorld::severed(int transit) const
{
    const auto [a, b] = impl->anchors[size_t(transit)];
    auto lost = [&](int chunk) { return chunk >= 0 && impl->structure->state(chunk) != Structure::Standing; };
    return lost(a) || lost(b);
}

bool PhysicsWorld::dark(int light) const
{
    const int chunk = impl->lamps[size_t(light)];
    return chunk >= 0 && impl->structure->state(chunk) != Structure::Standing;
}

float PhysicsWorld::killHeight() const
{
    return impl->floorLevel - 25;
}
const std::vector<Transit> &PhysicsWorld::transits() const
{
    return impl->transits;
}

bool PhysicsWorld::supported(Vec3 feet) const
{
    Vec3 normal;
    return impl->ground(feet, .06f, normal);
}

bool PhysicsWorld::capsuleClear(Vec3 from, Vec3 to) const
{
    Vec3 normal;
    return impl->sweep(from, to, normal) >= 1.f;
}

MoveResult PhysicsWorld::move(MotorState &s, const MoveIntent &intent, float dt) const
{
    using namespace tuning;
    MoveResult result;
    const float gravity = tuning::gravity * impl->environment.gravity;
    const float runSpeed = tuning::runSpeed * s.pace * impl->environment.pace *
                           (s.sprinting ? tuning::sprintScale : 1.f);
    if (s.zip >= 0 && severed(s.zip))
    {
        s.zip = -1; // the cable comes down, and the pilot with it
        s.grounded = false;
    }
    if (s.zip >= 0)
    {
        // Hanging from a cable: straight ahead until its end, or until the jump.
        const auto &cable = impl->transits[size_t(s.zip)];
        if (cable.rope)
        {
            // Hand over hand up the facade, then over the edge onto the roof.
            // The body hangs off the rope's street side, not around it, so the
            // view is never inside the rope.
            const Vec3 out = (cable.entrance - cable.exit).flat().normalized() * ropeStandoff;
            const Vec3 top = Vec3{cable.entrance.x, cable.exit.y + .6f, cable.entrance.z} + out;
            const float climb = (cable.exit.y - cable.entrance.y) / std::max(.1f, cable.flight - .4f);
            const bool up = s.position.y < top.y - .02f;
            const Vec3 goal = up ? top : cable.exit + Vec3{0, .6f, 0};
            const Vec3 left = goal - s.position;
            const float step = (up ? climb : 7.f) * dt;
            s.grounded = false;
            s.airJumpUsed = false;
            s.launchTime = .1f;
            if (intent.jump)
            {
                // Kicking off the wall, back the way the pilot came.
                s.zip = -1;
                s.launchTime = 0;
                s.velocity = (cable.entrance - cable.exit).flat().normalized() * 6.f + Vec3{0, jumpSpeed * .8f, 0};
                s.portalTime = .5f;
                result.jumped = true;
                return result;
            }
            if (!up && left.length() <= step)
            {
                s.zip = -1;
                s.launchTime = 0;
                s.position = cable.exit + Vec3{0, skin, 0};
                s.velocity = (cable.exit - cable.entrance).flat().normalized() * 2.f;
                s.portalTime = .5f;
                return result;
            }
            s.velocity = left.normalized() * (up ? climb : 7.f);
            s.position += left.length() <= step ? left : s.velocity * dt;
            return result;
        }
        const Vec3 end = s.zipBack ? cable.entrance : cable.exit, start = s.zipBack ? cable.exit : cable.entrance;
        Vec3 left = end - s.position, along = end - start;
        const float speed = along.length() / cable.flight;
        const float step = speed * dt;
        s.grounded = false;
        s.airJumpUsed = false;
        s.launchTime = .1f;
        if (left.length() <= step || intent.jump)
        {
            s.zip = -1;
            s.launchTime = 0;
            s.velocity = along.flat().normalized() * std::min(speed, 11.f);
            if (intent.jump)
            {
                s.velocity = along.normalized() * speed + Vec3{0, jumpSpeed, 0};
                result.jumped = true;
            }
            else
            {
                s.position = end + Vec3{0, skin, 0};
                s.velocity = s.velocity * .25f;
            }
            s.portalTime = .5f;
            return result;
        }
        s.velocity = left.normalized() * speed;
        s.position += s.velocity * dt;
        return result;
    }
    float startY = s.position.y; // before depenetration, which can lift a wedged capsule back
    impl->depenetrate(s.position);

    Vec3 wish = intent.wish.flat();
    if (wish.lengthSq() > 1)
    {
        wish = wish.normalized();
    }
    Vec3 target = wish * runSpeed;
    float response = s.grounded ? groundResponse : airResponse;
    Vec3 flat = s.velocity.flat();
    // Air control may steer, but never cancels momentum from rockets.
    if (!s.grounded && wish.lengthSq() < 1e-4f)
    {
        response = .15f;
    }
    if (!s.grounded && flat.length() > runSpeed && target.lengthSq() > 0)
    {
        target = target.normalized() * flat.length();
    }
    if (s.launchTime <= 0)
    {
        flat = lerp(flat, target, 1 - std::exp(-response * dt));
    }
    const bool floating = s.dashTime > 0 && s.dash.lengthSq() > 35.f * 35.f;
    float rise = floating ? s.dash.y : s.velocity.y;
    if (s.dashTime > 0)
    {
        s.dashTime -= dt;
        flat = s.dash.flat();
        if (s.dash.y > 1)
        {
            s.grounded = false; // a dash upwards leaves the floor
        }
        if (s.dashTime <= 0)
        {
            s.dashTime = 0;
            const Vec3 level = s.dash.flat();
            flat = level.lengthSq() > 1 ? level.normalized() * runSpeed * std::max(.4f, level.length() / s.dash.length())
                                        : Vec3{};
            rise = s.dash.y * .3f; // the end of an upward dash carries on a little
        }
    }
    s.velocity = {flat.x, rise, flat.z};

    if (intent.jump)
    {
        if (s.grounded)
        {
            s.velocity.y = std::max(s.velocity.y, jumpSpeed);
            s.grounded = false;
            result.jumped = true;
        }
        else if (!s.airJumpUsed)
        {
            if (s.canRedirect)
            {
                // Commit to the new heading immediately, even when reversing.
                // With no input keep the pad's horizontal momentum. An early
                // press must never cancel the climb to the upper deck.
                if (wish.lengthSq() > 0)
                {
                    Vec3 impulse = wish.normalized() * redirectSpeed;
                    s.velocity.x = impulse.x;
                    s.velocity.z = impulse.z;
                }
                s.velocity.y = std::max(s.velocity.y + 2.f, airJumpSpeed);
                s.launchTime = 0;
                s.canRedirect = false;
                result.redirected = true;
            }
            else
            {
                s.velocity.y = airJumpSpeed;
            }
            s.airJumpUsed = true;
            result.jumped = result.airJumped = true;
        }
    }
    if (!s.grounded)
    {
        s.velocity.y = std::max(s.velocity.y - (floating ? 0.f : gravity * dt), -maxFallSpeed);
    }
    else
    {
        s.velocity.y = std::min(s.velocity.y, 0.f);
    }

    bool ceiling = false;
    Vec3 horizontal = s.velocity.flat() * dt;
    Vec3 vertical{0, s.velocity.y * dt, 0};
    float fallSpeed = -s.velocity.y;

    // Horizontal move, trying a step up when blocked on the ground.
    Vec3 plain = s.position;
    Vec3 plainVelocity = s.velocity;
    float plainDistance = impl->slide(plain, horizontal, plainVelocity, s.grounded, ceiling);
    // A capsule held up between a slope and a ledge (wedged) may step too.
    if ((s.grounded || s.wedgedTime > 0) && plainDistance + 1e-3f < horizontal.length())
    {
        Vec3 stepped = s.position, n;
        float up = impl->sweep(stepped, stepped + Vec3{0, stepHeight, 0}, n);
        stepped.y += std::max(0.f, stepHeight * up - skin);
        Vec3 stepVelocity = s.velocity;
        bool unused = false;
        float steppedDistance = impl->slide(stepped, horizontal, stepVelocity, true, unused);
        Vec3 settled = stepped;
        float reach = stepHeight + .05f;
        float t = impl->sweep(settled, settled - Vec3{0, reach, 0}, n);
        if (steppedDistance > plainDistance + 1e-3f && t < 1)
        {
            settled.y -= std::max(0.f, reach * t - skin);
            // Stepping onto a thin ledge first touches its rounded edge, whose
            // normal is steep; accept it when the feet actually went up.
            if (n.y >= walkableNormal || settled.y > s.position.y + .02f)
            {
                plain = settled;
                plainVelocity = stepVelocity;
            }
        }
    }
    s.position = plain;
    s.velocity.x = plainVelocity.x;
    s.velocity.z = plainVelocity.z;

    // Vertical move.
    bool wedged = false;
    if (std::abs(vertical.y) > 0)
    {
        Vec3 v = s.velocity;
        impl->slide(s.position, vertical, v, false, ceiling);
        if (ceiling && s.velocity.y > 0)
        {
            s.velocity.y = 0;
        }
        wedged = vertical.y < -.02f && startY - s.position.y < -vertical.y * .1f;
    }

    // Ground probe. Stick to slopes and stairs while walking down them.
    bool wasGrounded = s.grounded;
    Vec3 n;
    float reach = wasGrounded && s.velocity.y <= 0 ? stepHeight + .05f : .06f;
    Vec3 probe = s.position;
    if (s.velocity.y <= 0 && impl->ground(probe, reach, n))
    {
        s.position = probe;
        s.grounded = true;
        s.wedgedTime = 0;
        s.canRedirect = false;
        s.airJumpUsed = false;
        s.velocity.y = 0;
        if (!wasGrounded)
        {
            result.landed = true;
            result.impactSpeed = fallSpeed;
        }
    }
    else if (wedged)
    {
        // Held up by steep faces (a crack narrower than the capsule): slip
        // sideways towards the first direction that lets the capsule drop.
        s.grounded = false;
        s.wedgedTime += dt;
        if (s.wedgedTime > .15f)
        {
            // Really resting on edges: no endless fall speed, and it can jump out.
            s.velocity.y = 0;
            s.airJumpUsed = false;
        }
        // First look for a way down; failing that, climb onto the higher of the
        // edges it rests on, like a step (a barrel next to a wall).
        bool moved = false;
        for (int pass = 0; pass < 2 && !moved; pass++)
        {
            Vec3 base = s.position, unused;
            if (pass == 1)
            {
                float up = impl->sweep(base, base + Vec3{0, stepHeight, 0}, unused);
                base.y += std::max(0.f, stepHeight * up - skin);
            }
            for (int i = 0; i < 8 && !moved; i++)
            {
                float a = float(i) * .785398f;
                Vec3 dir{std::cos(a), 0, std::sin(a)};
                Vec3 side = base + dir * .3f;
                if (impl->sweep(base, side, unused) < 1 ||
                    (pass == 0 && impl->sweep(side, side - Vec3{0, .3f, 0}, unused) < .5f))
                {
                    continue;
                }
                s.position = base + dir * std::min(.3f, runSpeed * dt);
                moved = true;
            }
        }
    }
    else
    {
        s.grounded = false;
        s.wedgedTime = 0;
    }
    s.launchTime = s.grounded || ceiling ? 0.f : std::max(0.f, s.launchTime - dt);
    s.portalTime = std::max(0.f, s.portalTime - dt);
    for (Vec3 pad : impl->environment.pads)
    {
        Vec3 d = s.position - pad;
        if (d.y > -.5f && d.y < .5f && s.velocity.y <= 0 && d.flat().lengthSq() < 1.7f * 1.7f)
        {
            // Like the jumps around the district: a big lift, and whoever runs
            // onto it is thrown on that way, further than they were going.
            const Vec3 run = s.velocity.flat();
            const Vec3 across = run.length() > 2 ? run.normalized() * std::max(run.length() * 1.3f, 15.f) : Vec3{};
            s.velocity = {across.x, padLift, across.z};
            s.launchTime = padLift / gravity * .8f;
            s.grounded = s.airJumpUsed = false;
            s.canRedirect = true;
            result.bounced = true;
            return result;
        }
    }
    // Ziplines are taken by hand, anywhere along the cable, the way the pilot looks.
    if (intent.grip && s.zip < 0 && s.portalTime <= 0 && s.dashTime <= 0)
    {
        int best = -1;
        float bestDistance = 1e9f, bestT = 0;
        for (size_t i = 0; i < impl->transits.size(); ++i)
        {
            const auto &cable = impl->transits[i];
            if (cable.kind != TransitKind::Zip || severed(int(i)))
            {
                continue;
            }
            // A rope hangs straight down from above its foot.
            const Vec3 along = cable.rope ? Vec3{0, cable.exit.y - cable.entrance.y, 0} : cable.exit - cable.entrance;
            const float t = std::clamp((s.position - cable.entrance).dot(along) / along.lengthSq(), 0.f, 1.f);
            const Vec3 d = s.position - (cable.entrance + along * t);
            const float flat = d.flat().length();
            // In the air an arm reaches further: jumping at a cable should catch it.
            const float reach = s.grounded ? zipReach : zipReach * 1.3f;
            if (flat < reach && d.y > -zipBelow && d.y < zipAbove + (s.grounded ? 0.f : .8f) && flat + std::abs(d.y) * .3f < bestDistance)
            {
                best = int(i);
                bestDistance = flat + std::abs(d.y) * .3f;
                bestT = t;
            }
        }
        if (best >= 0)
        {
            const auto &cable = impl->transits[size_t(best)];
            const Vec3 along = cable.rope ? Vec3{0, cable.exit.y - cable.entrance.y, 0} : cable.exit - cable.entrance;
            bool back = !cable.rope && intent.look.flat().dot(along.flat()) < 0; // a rope only goes up
            // Nothing is left that way: ride it the other way.
            if (!cable.rope && (back ? bestT : 1 - bestT) * along.length() < 1.5f)
            {
                back = !back;
            }
            s.zip = int8_t(best);
            s.zipBack = back;
            s.position = cable.entrance + along * bestT + Vec3{0, skin, 0} +
                         (cable.rope ? (cable.entrance - cable.exit).flat().normalized() * ropeStandoff : Vec3{});
            s.velocity = {};
            s.launchTime = .1f;
            s.grounded = false;
            s.airJumpUsed = false;
            s.canRedirect = false;
            s.wedgedTime = 0;
            result.transit = best;
            return result;
        }
    }
    for (size_t i = 0; i < impl->transits.size(); ++i)
    {
        const auto &pad = impl->transits[i];
        if (pad.kind == TransitKind::Zip || severed(int(i)))
        {
            continue;
        }
        Vec3 delta = s.position - pad.entrance;
        if (delta.y < -.35f || delta.flat().lengthSq() > pad.radius * pad.radius)
        {
            continue;
        }
        if (pad.kind == TransitKind::Launch)
        {
            if (delta.y > .38f || s.launchTime > 0 || (s.airJumpUsed && s.velocity.y > 0))
            {
                continue;
            }
            // Integrator applies gravity before advancing. Compensate half a
            // tick so approaches from either edge land at the same target.
            const Vec3 run = s.velocity.flat();
            Vec3 launch = (pad.exit - s.position) / pad.flight;
            const Vec3 heading = launch.flat();
            launch.y += gravity * .5f * (pad.flight + dt);
            float hold = pad.flight - .22f;
            // A player running across the pad in another direction keeps it: the pad
            // throws them higher and further that way instead of turning them
            // towards its target. Bots, and players already heading there, fly the
            // pad's own arc onto the deck.
            if (intent.free && run.length() > 2 && heading.length() > .1f &&
                run.normalized().dot(heading.normalized()) < std::cos(.45f))
            {
                const Vec3 across = run.normalized() * std::max(heading.length() * 1.3f, 15.f);
                launch = {across.x, launch.y * 1.15f, across.z};
                hold = launch.y / gravity * .8f;
            }
            s.velocity = launch;
            s.launchTime = hold;
            s.grounded = false;
            s.dashTime = 0;
        }
        else
        {
            if (delta.y > 3.8f || s.portalTime > 0)
            {
                continue;
            }
            s.position = pad.exit + Vec3{0, skin, 0};
            s.velocity = {};
            s.grounded = true;
            s.portalTime = .45f;
            s.launchTime = 0;
        }
        s.airJumpUsed = false;
        s.canRedirect = pad.kind == TransitKind::Launch;
        s.wedgedTime = 0;
        result = {};
        result.transit = int(i);
        break;
    }
    return result;
}
} // namespace lb
