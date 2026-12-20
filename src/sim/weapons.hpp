#pragma once
// Weapon definitions. Values come from the 2017 sources (Pistola.cpp,
// Asalto.cpp, Sniper.cpp, RocketLauncher.cpp, RocketBullet.cpp) unless noted.
#include "core/math.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace lb
{
enum class Weapon : uint8_t
{
    Pistol,
    Assault,
    Sniper,
    Rocket,
    Shotgun, // Atraco only, like the next ones
    Machine,
    Smg,    // the light build's: light, fast and fully automatic
    Carbine // the medium build's: three rounds a pull, on the assault rifle's frame
};
inline constexpr int kWeaponCount = 8;
inline constexpr int kStages = 4; // weapons that Arsenal goes through

struct WeaponSpec
{
    const char *name;
    int damage; // per hit; rockets use the splash fields
    int magazine;
    int magazines;      // spare magazines given by a pickup ("numCargadores")
    float fireInterval; // seconds ("cadencia")
    float reloadTime;   // seconds ("recarga")
    float spread;       // radians, hip fire
    float aimedSpread;
    float range;   // full damage up to here; less beyond, never none (see falloff)
    float recoil;  // view kick in radians
    float aimZoom; // field of view multiplier while aiming
    int heistDamage;
    int pellets = 1;
};

inline constexpr std::array<WeaponSpec, kWeaponCount> kWeapons{{
    {"PISTOLA", 20, 12, 6, .18f, .5f, .012f, .004f, 120, .018f, .8f, 32},
    // The original assault rifle dealt 30 per bullet every 80 ms, which killed
    // in a third of a second once hitscan became reliable. Damage is lowered.
    {"ASALTO", 17, 30, 4, .08f, 1.45f, .03f, .012f, 120, .012f, .75f, 20},
    // A bolt action: the bolt is worked between shots (the view model shows it).
    {"SNIPER", 100, 5, 2, 1.3f, 1.f, .014f, 0, 400, .05f, .34f, 145},
    {"LANZACOHETES", 0, 5, 2, .35f, 1.5f, 0, 0, 0, .05f, .85f, 0},
    {"ESCOPETA", 18, 6, 4, .92f, 1.5f, .055f, .036f, 48, .07f, .85f, 26, 10},
    {"AMETRALLADORA", 15, 70, 3, .092f, 2.6f, .042f, .02f, 130, .011f, .8f, 20},
    // Quick and forgiving up close, it fades past mid range. 17 each in
    // Atraco: 15 body shots (1.1 s) bring down a medium (250).
    {"SUBFUSIL", 15, 32, 4, .08f, 1.25f, .03f, .014f, 80, .01f, .78f, 17},
    // Three rounds for every pull, close together; the interval is between
    // bursts (burstGap apart inside one).
    // 25 rounds; 18 each in Atraco, so 20 body shots bring down a heavy (350).
    {"RÁFAGA", 17, 25, 4, .3f, 1.45f, .018f, .006f, 120, .014f, .75f, 18},
}};
// What a weapon looks and sounds like: the burst rifle is the assault rifle's.
inline constexpr Weapon looks(Weapon w)
{
    return w == Weapon::Carbine ? Weapon::Assault : w;
}
inline constexpr int burstRounds = 3;
inline constexpr float burstGap = .065f;

namespace rocket
{
inline constexpr float speed = 80;       // RocketBullet::m_velocity
inline constexpr float lifetime = 3;     // seconds
inline constexpr float radius = 8;       // radioExplosion
inline constexpr float farBlast = .55f;  // Atraco: share of the radius left past 45 m
inline constexpr float fullDamage = 120; // inside a third of the radius
inline constexpr float knockback = 26;   // m/s at the centre (rocket jumps)
inline constexpr float selfDamageScale = .35f;
inline constexpr float collisionRadius = .35f;
} // namespace rocket

inline const WeaponSpec &spec(Weapon w)
{
    return kWeapons[size_t(w)];
}

// Every bullet flies this far: past its range a weapon still hurts.
inline constexpr float kShotReach = 1000;
// The share of the damage left at a distance. Full up to the weapon's range,
// then down over one and a half ranges more to a floor that never ends.
// The shotgun's pellets spread and fall off sooner, to a lower floor.
inline float falloff(const WeaponSpec &s, float distance)
{
    if (s.pellets > 1)
    {
        return std::clamp(1.3f - distance / 38.f, .15f, 1.f);
    }
    constexpr float floor = .35f;
    const float past = std::max(0.f, distance - s.range) / (1.5f * s.range);
    return std::max(floor, 1 - past * (1 - floor));
}

// Ammunition and timers carried by one fighter.
struct Arsenal
{
    std::array<int16_t, kWeaponCount> clip{};
    std::array<int16_t, kWeaponCount> reserve{};
    uint8_t owned = 1; // bit per weapon; the pistol stays available in Classic
    bool endless = false; // Atraco: the magazines never run out
    Weapon current = Weapon::Pistol;
    Weapon pending = Weapon::Pistol;
    float cooldown = 0;  // until the next shot
    float reloading = 0; // remaining reload time, 0 when idle
    float switching = 0; // weapon raise time

    bool has(Weapon w) const
    {
        return owned & (1u << unsigned(w));
    }
    int ammo(Weapon w) const
    {
        return clip[size_t(w)] + reserve[size_t(w)];
    }
    int loaded() const
    {
        return clip[size_t(current)];
    }

    void reset()
    {
        *this = {};
        give(Weapon::Pistol);
    }
    void equipOnly(Weapon w)
    {
        *this = {};
        owned = 0;
        current = pending = w;
        give(w);
    }
    void loadout(Weapon only)
    {
        equipOnly(only);
        endless = true;
    }
    // Picking up a weapon refills it, as WeaponSystem::setWeapon did.
    void give(Weapon w)
    {
        auto &s = spec(w);
        owned |= uint8_t(1u << unsigned(w));
        clip[size_t(w)] = int16_t(s.magazine);
        reserve[size_t(w)] = int16_t(s.magazine * s.magazines);
    }
    bool full(Weapon w) const
    {
        auto &s = spec(w);
        return has(w) && clip[size_t(w)] == s.magazine && reserve[size_t(w)] == s.magazine * s.magazines;
    }
    bool select(Weapon w)
    {
        if (!has(w) || w == current)
        {
            return false;
        }
        current = pending = w;
        reloading = 0;
        switching = .25f;
        cooldown = std::max(cooldown, .25f);
        return true;
    }
    Weapon next(int step) const
    {
        for (int i = 1; i <= kWeaponCount; i++)
        {
            auto w = Weapon((int(current) + step * i + kWeaponCount * 4) % kWeaponCount);
            if (has(w) && ammo(w) > 0)
            {
                return w;
            }
        }
        return current;
    }
    bool startReload()
    {
        auto &s = spec(current);
        size_t i = size_t(current);
        if (reloading > 0 || clip[i] >= s.magazine || (reserve[i] <= 0 && !endless))
        {
            return false;
        }
        reloading = s.reloadTime;
        return true;
    }
    // Advances timers; returns true when a reload completed this tick.
    bool tick(float dt)
    {
        cooldown = std::max(0.f, cooldown - dt);
        switching = std::max(0.f, switching - dt);
        if (reloading > 0)
        {
            reloading -= dt;
            if (reloading <= 0)
            {
                reloading = 0;
                size_t i = size_t(current);
                int need = spec(current).magazine - clip[i];
                int add = endless ? need : std::min<int>(reserve[i], need);
                clip[i] = int16_t(clip[i] + add);
                reserve[i] = int16_t(reserve[i] - (endless ? 0 : add));
                return true;
            }
        }
        return false;
    }
    bool ready() const
    {
        return cooldown <= 0 && reloading <= 0 && switching <= 0 && loaded() > 0;
    }
    void consume()
    {
        clip[size_t(current)]--;
        cooldown = spec(current).fireInterval;
    }
};
} // namespace lb
