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
inline constexpr float zipReach = 3.8f, zipBelow = 4.6f, zipAbove = 2.3f; // where E takes hold of a cable
inline constexpr float ropeStandoff = .9f; // a climber hangs this far out from the rope
inline constexpr float runSpeed = 15.f;
inline constexpr float sprintScale = 1.2f;
inline constexpr float padLift = 38.f; // the medium's trampoline, as high as the district's jumps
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
    int8_t zip = -1;          // transit of the cable the pilot hangs from
    bool zipBack = false;     // riding it from its exit back to its entrance
    float pace = 1;           // share of the running speed
    float dashTime = 0;       // seconds left of a dash or a charge
    Vec3 dash{};              // its horizontal velocity
    bool sprinting = false;
};
struct MoveIntent
{
    Vec3 wish; // horizontal, length <= 1
    bool jump = false;
    bool grip = false; // the interact key: takes hold of a zipline within reach
    Vec3 look{};       // and rides it the way the pilot looks
    bool free = false; // a launch pad keeps the pilot's own heading (players; bots follow the pad)
};
struct MoveResult
{
    bool jumped = false, airJumped = false, redirected = false, landed = false, bounced = false;
    int dashed = 0; // 1 dash, 2 charge
    float impactSpeed = 0;
    int transit = -1;
};
struct RayHit
{
    bool hit = false;
    float distance = 0;
    Vec3 point, normal;
    int panel = -1; // breakable wall that was hit
    int chunk = -1; // or piece of a building
};

// What the show changes for everybody. Clients get it with each snapshot.
struct Environment
{
    float gravity = 1, pace = 1;
    std::vector<Vec3> pads; // trampolines on the floor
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

    // Matches the breakable walls with the state of the round. The machines
    // and crates that stood on a broken floor end up on the one below.
    void setPanels(const std::vector<uint8_t> &integrity, const std::vector<float> &sunk = {});
    void setEnvironment(Environment e);
    const Environment &environment() const;

    // The building that carries its own weight, on the maps that have one.
    Structure *structure() const;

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
    // Where something left on this spot is once its floor has come down.
    Vec3 settled(Vec3 point) const;
    // Whether a cable or a pad has lost what it was fixed to.
    bool severed(int transit) const;
    // Whether a lamp of the map has come down with its ceiling.
    bool dark(int light) const;
    const std::vector<Transit> &transits() const;
};
} // namespace lb
