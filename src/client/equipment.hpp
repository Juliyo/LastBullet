#pragma once
#include "sim/world.hpp"
#include <array>
#include <optional>

namespace lb::gfx
{
// The FBX assemblies use metres. +Z points down the barrel, +X left, Y up.
// Hip is where its origin sits from the eye at the hip (right, up, forward). Sight is the *optical centre*,
// not the highest vertex of the receiver. The last entry is the medical tool.
struct WeaponFit
{
    const char *path;
    Vec3 hip, sight;
    float scale;
    Vec3 grip, support;
    float rake;
    Vec3 feed, muzzle;
    // Turned in to the left at the hip (radians, negative outwards).
    float toe = -.1f;
    // Rolled at the hip, the top to the left (radians).
    float cant = 0;
};

// The six weapons of the builds as set by hand in the training range
// (LastBulletRange, T); the others keep the default turn.
inline constexpr WeaponFit guns[] = {
    {"art/equipment/Pistol.glb", {.052f,-.2f,.121f}, {0,.074f,.35f}, 1.06f,
        {0,.025f,-.004f},{}, 21, {0,-.05f,-.02f},{0,.043f,.146f}},
    {"art/equipment/Rifle.glb", {.066f,-.229f,.13f}, {0,.137f,.335f}, .91f,
        {0,.028f,-.004f},{0,.06f,.29f}, 17, {0,-.056f,.16f},{0,.079f,.616f}},
    {"art/equipment/Sniper.glb", {.092f,-.182f,.268f}, {0,.088f,.32f}, .91f,
        {0,.018f,-.006f},{0,.012f,.28f}, 35, {0,-.002f,.14f},{0,.047f,.716f}, .075f},
    // The 2017 launcher (tools/build_arsenal.py): its own units, the grip
    // at the origin and the tube 6.7 long, so a small scale gives 1 m.
    {"art/arsenal/Rocket.glb", {.11f,-.214f,.3f}, {0,1.24f,.32f}, .106f,
        {0,-.12f,-.04f},{0,-.04f,1.75f}, 16, {0,.62f,3.6f},{0,.62f,3.95f}, .022f},
    {"art/equipment/Shotgun.glb", {.086f,-.19f,.242f}, {0,.095f,.46f}, .92f,
        {0,.004f,-.10f},{0,.039f,.233f}, 23, {0,.02f,.015f},{0,.06f,.651f}, .018f, -.052f},
    {"art/equipment/Machine.glb", {.068f,-.239f,.204f}, {0,.207f,.36f}, .82f,
        {0,.023f,-.011f},{0,.076f,.292f}, 19, {.092f,.021f,.06f},{0,.11f,.794f}, .005f},
    {"art/equipment/Smg.glb", {.094f,-.265f,.274f}, {0,.166f,.325f}, .96f,
        {0,.031f,-.007f},{0,.079f,.24f}, 22, {0,-.052f,.145f},{0,.096f,.387f}, .109f, .12f},
    {"art/equipment/Carbine.glb", {.066f,-.259f,.235f}, {0,.182f,.33f}, .9f,
        {0,.03f,-.01f},{0,.077f,.283f}, 23, {0,-.032f,.13f},{0,.098f,.633f}, .057f},
    {"art/equipment/Healer.glb", {.08f,-.2f,.115f}, {0,.12f,.29f}, .86f,
        {0,.031f,-.01f},{.025f,-.01f,.26f}, 31, {},{.009f,.03f,.724f}},
};
static_assert(std::size(guns) == kWeaponCount + 1);
inline const WeaponFit &weaponFit(Weapon weapon, bool healing = false)
{
    return guns[healing ? kWeaponCount : size_t(weapon)];
}

// Training range overrides, independent of the current match.
using ViewFits = std::array<std::optional<WeaponFit>, std::size(guns)>;
// Shared by the weapon, hands and objects ejected into the close-up projection.
inline constexpr float kViewShrink = .425f;

struct DeviceFit
{
    const char *path;
    float handheld, world;
    Vec3 centre;
};
// Same assets in hand, held by another pilot, in flight and on the ground.
inline constexpr DeviceFit frag{"art/equipment/Frag.glb", 1.08f, 3.2f, {}};
inline constexpr DeviceFit gas{"art/equipment/Gas.glb", .88f, 2.45f, {}};
inline constexpr DeviceFit fire{"art/equipment/Fire.glb", 1.25f, 4.f, {}};
inline constexpr DeviceFit dome{"art/equipment/Dome.glb", 1.56f, 7.8f, {}};
inline constexpr DeviceFit pad{"art/equipment/Pad.glb", .088f, kit::padRadius, {0,.05f,0}};
inline constexpr DeviceFit cloak{"art/equipment/Cloak.glb", .59f, 1.f, {0,.115f,0}};
inline const DeviceFit &deviceFit(Build build, Gear gear)
{
    if (gear == Gear::Grenade)
    {
        return build == Build::Light ? frag : build == Build::Medium ? gas : fire;
    }
    return build == Build::Light ? cloak : build == Build::Medium ? pad : dome;
}

// Primitive order in equipment_gloves.py. The sleeve follows the wrist
// rather than rotating rigidly around a gun or clipping through the screen.
enum class HandPose { Trigger, Support, Carry, Point, Open, Clamp, Grip };
inline Vec3 wrist(HandPose pose)
{
    switch (pose)
    {
    case HandPose::Support: return {.037f,-.045f,-.066f};
    case HandPose::Carry: return {.043f,-.055f,-.074f};
    case HandPose::Point:
    case HandPose::Open: return {0,0,-.09f};
    case HandPose::Clamp: return {.032f,-.055f,-.074f};
    default: return {-.032f,-.055f,-.074f};
    }
}

// Packed per primitive by tools/equipment_parts.py.
enum class Hardware : uint8_t
{
    Frame, Magazine, Bolt, Slide, Lever, Hammer, Rocket, Shell, Vent, Handle
};

// Articulation is entirely cosmetic. Never change when a round leaves the
// chamber, when a magazine refills, or the server's hitscan direction.
struct Mechanism
{
    Weapon weapon = Weapon::Pistol;
    float cycle = 0, reload = 0, rack = 0, vent = 0;
    Vec3 magazine{};
    bool spent = false;
    // In first person the closed action hides the chambered shell.
    bool closed = false; // the shell has left the port: none in the chamber yet
};

struct WeaponPose
{
    WeaponFit gun{};
    Mechanism action{};
    Vec3 eye{}, right{}, up{}, forward{};
    Vec3 anchor{};
    Mat3 basis{};
    float scale = 0, pump = 0, bolt = 0, reach = 0;
    float work = 0, gear = 0, sway = 0;
    Gear shownGear = Gear::Weapon;
    Task shownTask = Task::None;

    bool visible() const { return work < .88f && gear < .97f; }
};
} // namespace lb::gfx
