#pragma once
#include "client/skeleton.hpp"
#include "sim/ragdoll.hpp"
#include "sim/world.hpp"
#include <span>

namespace lb::gfx
{
// Cached, rigid poses in pilot space. The first idle frame also defines
// contact points on the carried mesh. All pilots share these immutable keys.
struct PilotTracks
{
    std::span<const rig::Pose> idle, run, jump;
};

struct Mount
{
    Vec3 origin;
    Mat3 rotation;
};

// Rigid blend of two nearby poses.
rig::Pose blendPoses(const rig::Pose &a, const rig::Pose &b, float t);

class PilotMotion
{
  public:
    // hauling: both hands on the loot or on something carried.
    Mount animate(const PilotTracks &tracks, const Fighter &pilot, bool onGround, bool hauling,
                  const PhysicsWorld *physics, float time, float dt, int slot, rig::Pose &out);
    // What the clothes' skeleton plays: the same smoothed state.
    Gait gait(bool armed) const;
    // Hurt: pushed this way (right, up, back of where it faces).
    void struck(Vec3 push)
    {
        blow += push;
    }

  private:
    bool started = false, grounded = false, usedJump = false, portal = false;
    Vec3 position, velocity, travel{0, 0, -1};
    float yaw = 0, pitch = 0, phase = 0;
    float run = 0, flight = 0, arc = 0, aim = 0, bank = 0, lean = 0, twist = 0;
    float landAge = 1, landForce = 0, kickAge = 1, turn = 0, ready = 0;
    // Actions: sprint, hands busy on a machine or a team mate, something
    // carried over the head, the swing of a throw, a dash and a gadget.
    float sprint = 0, work = 0, haul = 0, throwAge = 1, rush = 0, gear = 0, speed = 0;
    float lowered = 0; // the weapon carried low on the move, between shots
    float kickback = 0, landing = 0, nextShot = 0;
    Vec3 drift, blow;
    bool kneel = false, dry = false;
    float loading = -1, draw = 0;
    bool wasHauling = false;
};
} // namespace lb::gfx
