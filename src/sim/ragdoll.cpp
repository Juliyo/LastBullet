#include "sim/ragdoll.hpp"
#include "sim/bullet_map.hpp"
#include "sim/world.hpp"
#include <btBulletDynamicsCommon.h>

namespace lb
{
namespace
{
using namespace rig;
using bullet::matrix;
using bullet::vector;

struct Part
{
    Bone parent;
    float mass;
    float radius;
    float swing, twist; // radians at the joint with parent
};

constexpr std::array<Part, Count> parts{{
    {Hips, 12, .225f, 0, 0},
    {Hips, 21, .316f, .51f, .43f},
    {Chest, 5, .237f, .53f, .57f},
    {Chest, 3.1f, .135f, 1.15f, .71f},
    {Chest, 3.1f, .135f, 1.15f, .71f},
    {UpperL, 2.2f, .117f, .91f, .25f},
    {UpperR, 2.2f, .117f, .91f, .25f},
    {LowerL, .84f, .09f, .48f, .37f},
    {LowerR, .84f, .09f, .48f, .37f},
    {Hips, 8.3f, .163f, .91f, .44f},
    {Hips, 8.3f, .163f, .91f, .44f},
    {ThighL, 4.7f, .129f, 1.46f, .05f},
    {ThighR, 4.7f, .129f, 1.46f, .05f},
    {ShinL, 1.8f, .113f, .43f, .25f},
    {ShinR, 1.8f, .113f, .43f, .25f},
}};

struct Limb
{
    std::unique_ptr<btCollisionShape> shape;
    btDefaultMotionState motion;
    std::unique_ptr<btRigidBody> body;
    btVector3 pivot;
    float length = 0;
};

struct Doll
{
    std::array<Limb, Count> limbs;
    std::array<std::unique_ptr<btTypedConstraint>, Count - 1> joints;
    btDiscreteDynamicsWorld &world;

    Doll(btDiscreteDynamicsWorld &world, const Pose &pose, Vec3 velocity, int slot) : world(world)
    {
        if (velocity.length() > 19.f)
        {
            velocity = velocity.normalized() * 19.f;
        }
        for (int i = 0; i < Count; ++i)
        {
            auto &limb = limbs[i];
            const auto &s = pose[i];
            const auto &p = parts[i];
            limb.length = s.length;
            if (i == Hips)
            {
                limb.shape = std::make_unique<btBoxShape>(btVector3(.302f, .219f, .215f));
            }
            else if (i == BootL || i == BootR)
            {
                limb.shape = std::make_unique<btBoxShape>(btVector3(.119f, .112f, .254f));
            }
            else if (i == HandL || i == HandR)
            {
                limb.shape = std::make_unique<btSphereShape>(.123f);
            }
            else
            {
                limb.shape = std::make_unique<btCapsuleShape>(p.radius, std::max(.017f, s.length - 2 * p.radius));
            }
            btVector3 inertia;
            limb.shape->calculateLocalInertia(p.mass, inertia);
            btTransform transform(matrix(s.basis), vector(s.centre));
            limb.pivot = transform.invXform(vector(s.pivot));
            limb.motion.setWorldTransform(transform);
            limb.body = std::make_unique<btRigidBody>(p.mass, &limb.motion, limb.shape.get(), inertia);
            auto &body = *limb.body;
            body.setDamping(.13f, .64f);
            body.setFriction(.83f);
            body.setRestitution(.036f);
            body.setSleepingThresholds(.29f, .42f);
            body.setDeactivationTime(.44f);
            body.setLinearVelocity(vector(velocity * (i == Chest ? 1.12f : .91f)));
            body.setCcdMotionThreshold(.135f);
            body.setCcdSweptSphereRadius(.73f * p.radius);
            // The death pose starts with the actual momentum of the pilot.
            // A small angular impulse breaks the balance of a stationary pose.
            if (i == Chest || i == Hips)
            {
                body.setAngularVelocity(matrix(s.basis) *
                                        btVector3(1.7f, slot % 2 ? .54f : -.54f, slot % 2 ? 1.15f : -1.15f));
            }
            world.addRigidBody(&body);
        }
        for (int i = 1; i < Count; ++i)
        {
            const auto &p = parts[i];
            auto &a = *limbs[p.parent].body;
            auto &b = *limbs[i].body;
            Vec3 anchor = pose[i].pivot;
            auto &joint = joints[i - 1];
            if (i == ShinL || i == ShinR || i == LowerL || i == LowerR)
            {
                bool knee = i == ShinL || i == ShinR;
                Vec3 proximal = (pose[p.parent].centre - anchor).normalized();
                Vec3 distal = (pose[i].centre - anchor).normalized();
                Vec3 flex = proximal.cross(distal);
                if (flex.lengthSq() < .008f)
                {
                    flex = pose[i].basis.column(0);
                }
                btVector3 axis = vector(flex.normalized());
                auto hinge = std::make_unique<btHingeConstraint>(
                    a, b, a.getWorldTransform().invXform(vector(anchor)), limbs[i].pivot,
                    a.getWorldTransform().getBasis().transpose() * axis,
                    b.getWorldTransform().getBasis().transpose() * axis, true);
                // Build limits around the bend already present at the current
                // frame, so a running knee and an idle knee have the same stop.
                float bend = std::acos(std::clamp(-proximal.dot(distal), -1.f, 1.f));
                float here = hinge->getHingeAngle();
                hinge->setLimit(here - std::max(0.f, (knee ? 2.16f : 2.34f) - bend), here + bend + .045f, .84f, .3f,
                                1.f);
                joint = std::move(hinge);
            }
            else
            {
                // Both local frames coincide at creation, including for a
                // pitched head and outstretched arms. Twist follows the bone.
                btVector3 x = vector(pose[i].basis.column(1));
                btVector3 y = vector(pose[i].basis.column(2));
                btVector3 z = x.cross(y);
                btTransform pivot(btMatrix3x3(x.x(), y.x(), z.x(), x.y(), y.y(), z.y(), x.z(), y.z(), z.z()),
                                  vector(anchor));
                auto socket = std::make_unique<btConeTwistConstraint>(a, b, a.getWorldTransform().inverse() * pivot,
                                                                      b.getWorldTransform().inverse() * pivot);
                socket->setLimit(p.swing, p.swing * .81f, p.twist, .83f, .32f, .92f);
                socket->setDamping(.26f);
                joint = std::move(socket);
            }
            world.addConstraint(joint.get(), true);
        }
    }

    ~Doll()
    {
        for (auto &joint : joints)
        {
            world.removeConstraint(joint.get());
        }
        for (auto &limb : limbs)
        {
            world.removeRigidBody(limb.body.get());
        }
    }
};
} // namespace

struct RagdollWorld::Impl
{
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broadphase;
    btSequentialImpulseConstraintSolver solver;
    btDiscreteDynamicsWorld world{&dispatcher, &broadphase, &solver, &config};
    bullet::Scenery scenery;
    std::array<std::unique_ptr<Doll>, kMaxPlayers> dolls;
    std::vector<std::unique_ptr<btCollisionObject>> blocks; // of the buildings
    uint64_t seen = 0;
    ~Impl()
    {
        for (auto &b : blocks)
        {
            if (b)
            {
                world.removeCollisionObject(b.get());
            }
        }
    }
    explicit Impl(const MapData &map) : scenery(world, map)
    {
        world.setForceUpdateAllAabbs(false);
        world.setGravity({0, -tuning::gravity, 0});
        world.getSolverInfo().m_numIterations = 18;
        world.getSolverInfo().m_splitImpulse = true;
    }
};

RagdollWorld::RagdollWorld(const MapData &map) : impl(std::make_unique<Impl>(map))
{
}
RagdollWorld::~RagdollWorld() = default;
void RagdollWorld::spawn(int slot, const rig::Pose &pose, Vec3 velocity)
{
    impl->dolls.at(slot) = std::make_unique<Doll>(impl->world, pose, velocity, slot);
}
bool RagdollWorld::active(int slot) const
{
    return bool(impl->dolls.at(slot));
}
void RagdollWorld::remove(int slot)
{
    impl->dolls.at(slot).reset();
}
void RagdollWorld::step(float dt)
{
    if (dt <= 0 || std::none_of(impl->dolls.begin(), impl->dolls.end(), [](auto &d) { return bool(d); }))
    {
        return;
    }
    impl->world.stepSimulation(std::min(dt, .1f), 12, 1.f / 120.f);
}
void RagdollWorld::read(int slot, rig::Pose &pose) const
{
    if (!active(slot))
    {
        return;
    }
    auto &limbs = impl->dolls.at(slot)->limbs;
    for (int i = 0; i < rig::Count; ++i)
    {
        btTransform t;
        limbs[i].motion.getWorldTransform(t);
        pose[i] = {vector(t.getOrigin()), matrix(t.getBasis()), vector(t * limbs[i].pivot), limbs[i].length};
    }
}
void RagdollWorld::setPanels(const std::vector<uint8_t> &integrity, const std::vector<float> &sunk)
{
    impl->scenery.sync(integrity, sunk);
}
void RagdollWorld::follow(const Structure &structure)
{
    if (structure.changes() == impl->seen)
    {
        return;
    }
    impl->seen = structure.changes();
    auto &world = impl->world;
    auto &blocks = impl->blocks;
    const auto &chunks = structure.chunks();
    blocks.resize(chunks.size());
    for (size_t i = 0; i < chunks.size(); i++)
    {
        const bool up = structure.state(int(i)) == Structure::Standing;
        if (up && !blocks[i])
        {
            blocks[i] = std::make_unique<btCollisionObject>();
            blocks[i]->setCollisionShape(const_cast<btCollisionShape *>(structure.shape(int(i))));
            blocks[i]->setWorldTransform(btTransform(btQuaternion::getIdentity(), vector(chunks[i].centre)));
            world.addCollisionObject(blocks[i].get(), btBroadphaseProxy::StaticFilter,
                                     btBroadphaseProxy::AllFilter ^ btBroadphaseProxy::StaticFilter);
        }
        else if (!up && blocks[i])
        {
            world.removeCollisionObject(blocks[i].get());
            blocks[i].reset();
        }
    }
}
void RagdollWorld::impulse(Vec3 origin, float magnitude)
{
    for (auto &d : impl->dolls)
    {
        if (!d)
        {
            continue;
        }
        for (auto &limb : d->limbs)
        {
            auto &body = *limb.body;
            Vec3 delta = vector(body.getCenterOfMassPosition()) - origin;
            float weight = std::max(0.f, 1.f - delta.length() / 10.f);
            if (weight <= 0)
            {
                continue;
            }
            body.activate();
            Vec3 outward = (delta + Vec3{0, .86f, 0}).normalized();
            body.applyCentralImpulse(vector(outward * (magnitude * weight * body.getMass())));
        }
    }
}
} // namespace lb
