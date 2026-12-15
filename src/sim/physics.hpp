#pragma once
// Bullet Physics wrapper. The level is a set of static oriented boxes (the
// colliders exported from Unity). Characters are moved by a kinematic
// controller whose whole state lives in MotorState, so the server and the
// client prediction replay exactly the same motion.
#include "sim/map.hpp"
#include <memory>

namespace lb
{
namespace tuning
{
inline constexpr float capsuleRadius = .5f;
inline constexpr float capsuleHeight = 4.f; // the 2017 soldier is 3.8 units tall
inline constexpr float eyeHeight = 3.45f;
inline constexpr float stepHeight = .65f;
inline constexpr float runSpeed = 15.f;
inline constexpr float groundResponse = 11.f; // 1/s, how fast velocity follows input
inline constexpr float airResponse = 2.2f;
inline constexpr float gravity = 32.f;
inline constexpr float jumpSpeed = 13.f;
inline constexpr float airJumpSpeed = 11.5f; // the original allowed one jump in the air
inline constexpr float redirectSpeed = 17.5f;
inline constexpr float maxFallSpeed = 55.f;
inline constexpr float walkableNormal = .64f; // about 50 degrees
} // namespace tuning

struct MotorState
{
    Vec3 position; // feet
    Vec3 velocity;
    bool grounded = false;
    bool airJumpUsed = false;
    float wedgedTime = 0;     // seconds held up by steep faces while falling
    float launchTime = 0;     // initial ballistic flight, then free air control
    float portalTime = 0;     // short lockout at a portal exit
    bool canRedirect = false; // stays available in the final, steerable part of a launch
};
struct MoveIntent
{
    Vec3 wish; // horizontal, length <= 1
    bool jump = false;
};
struct MoveResult
{
    bool jumped = false, airJumped = false, redirected = false, landed = false;
    float impactSpeed = 0;
    int transit = -1;
};
struct RayHit
{
    bool hit = false;
    float distance = 0;
    Vec3 point, normal;
    int panel = -1; // breakable wall that was hit
};

class PhysicsWorld
{
    struct Impl;
    std::unique_ptr<Impl> impl;

  public:
    explicit PhysicsWorld(const MapData &map);
    ~PhysicsWorld();
    PhysicsWorld(const PhysicsWorld &) = delete;
    PhysicsWorld &operator=(const PhysicsWorld &) = delete;

    // Matches the breakable walls with the state of the round.
    void setPanels(const std::vector<uint8_t> &integrity);

    RayHit raycast(Vec3 from, Vec3 to) const;
    bool lineOfSight(Vec3 from, Vec3 to) const
    {
        return !raycast(from, to).hit;
    }
    // Sweeps a sphere through the level, for rockets. Returns the first hit.
    RayHit sweepSphere(Vec3 from, Vec3 to, float radius) const;
    // Ask Bullet about the same capsule and ground tolerance as the motor.
    bool supported(Vec3 feet) const;
    bool capsuleClear(Vec3 from, Vec3 to) const;
    MoveResult move(MotorState &state, const MoveIntent &intent, float dt) const;
    // Finds the floor under a point (used to place pickups and spawns).
    float floorBelow(Vec3 point, float maxDrop = 50) const;
    float killHeight() const;
    const std::vector<Transit> &transits() const;
};
} // namespace lb
