#pragma once
// What a pilot of Atraco brings to the show: three builds with their own
// health, speed, weapons, ability and gadget.
#include "sim/weapons.hpp"

namespace lb
{
enum class Build : uint8_t
{
    Light,
    Medium,
    Heavy
};
inline constexpr int kBuildCount = 3;

// What the player has readied. Selecting a slot never consumes a charge.
enum class Gear : uint8_t
{
    Weapon,
    Beam,
    Gadget,
    Grenade,
    Scanner
};

// Everything thrown or fired that flies on its own.
enum class Shell : uint8_t
{
    Rocket,
    Frag,
    Gas,
    Fire,
    Meteor,
    Dome // the heavy's shield, thrown: it opens where it lands
};

struct BuildSpec
{
    const char *name;
    int16_t health;
    float pace; // share of the running speed
    Weapon primary, secondary;
    const char *ability, *gadget, *grenade;
    Shell shell;
    float cost;     // of one use of the ability, or per second while it is held
    float recharge; // per second, the gauge goes from 0 to 1
    float gadgetDelay, grenadeDelay;
};
inline constexpr std::array<BuildSpec, kBuildCount> kBuilds{{
    {"LIGERA", 150, 1.f, Weapon::Smg, Weapon::Sniper, "IMPULSO", "CAMUFLAJE", "FRAGMENTACIÓN", Shell::Frag,
     1 / 3.f, 1 / 12.f, 17, 10},
    {"MEDIA", 250, .9f, Weapon::Carbine, Weapon::Shotgun, "RAYO CURATIVO", "TRAMPOLÍN", "GAS", Shell::Gas, .2f, .12f, 13,
     13},
    {"PESADA", 350, .79f, Weapon::Machine, Weapon::Rocket, "EMBESTIDA", "CÚPULA", "INCENDIARIA", Shell::Fire, 1.f,
     1 / 11.f, 21, 13},
}};
inline const BuildSpec &spec(Build b)
{
    return kBuilds[size_t(b)];
}

namespace kit
{
inline constexpr float dashSpeed = 41.f, dashTime = .2f;
inline constexpr float chargeSpeed = 28.f, chargeTime = 1.6f; // about 45 m
inline constexpr int chargeDamage = 110;
inline constexpr float beamReach = 30.f, beamHeal = 60.f; // per second
inline constexpr float beamStart = .12f;                  // gauge needed to switch it on
inline constexpr float cloakTime = 7.f;
inline constexpr float regenDelay = 7.f, regenRate = 55.f;
inline constexpr float padRadius = 1.7f;
inline constexpr float domeRadius = 7.f;
inline constexpr int16_t domeHealth = 450;
inline constexpr float domeTime = 11.f, padTime = 30.f, fireTime = 6.f, gasTime = 8.f;
inline constexpr float fireRadius = 4.6f, gasRadius = 5.2f;
inline constexpr int fireDamage = 13, gasDamage = 9; // five times per second
inline constexpr float lobSpeed = 34.f, lobLift = 3.5f, lobGravity = 19.f;
inline constexpr float domeToss = 31.f; // nearly as far as a grenade
inline constexpr float fragFuse = 2.f;
inline constexpr float grabReach = 7.f;
inline constexpr float scannerDelay = 18.f, scannerRange = 24.f;
inline constexpr float contactTime = 3.f, pingTime = 6.f, pingDelay = 1.1f;
inline constexpr float tossSpeed = 32.f;
inline constexpr float loadedPace = .9f; // with both hands busy
inline constexpr float barrelPace = .97f, barrelToss = 1.25f, barrelGravity = 22.f; // barrels are light
} // namespace kit

// Things on the floor with a life of their own.
enum class DeviceKind : uint8_t
{
    Fire,
    Gas,
    Pad,
    Dome
};
struct Device
{
    DeviceKind kind = DeviceKind::Fire;
    int8_t owner = -1;
    uint8_t squad = 0;
    int16_t health = 1; // domes only
    float left = 0;     // seconds
    Vec3 position{};
};

// Barrels spread over the arena: shoot them, or pick them up and throw them.
enum class CanisterKind : uint8_t
{
    Blast,
    Fire,
    Gas
};
enum class CanisterStatus : uint8_t
{
    Resting,
    Held,
    Flying,
    Lit, // about to go off
    Gone
};
struct Canister
{
    CanisterStatus status = CanisterStatus::Resting;
    Vec3 position, velocity; // of its centre
    float timer = 0;
    int8_t culprit = -1; // who threw it or set it on fire
};
namespace canister
{
inline constexpr float radius = .55f, height = 1.5f;
inline constexpr float restock = 35.f;
inline constexpr float fuse = .28f;
} // namespace canister
} // namespace lb
