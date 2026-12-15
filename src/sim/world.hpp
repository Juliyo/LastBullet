#pragma once
// Authoritative game simulation. It knows nothing about rendering, sockets or
// AI: players and bots drive their fighters only through Commands, and every
// noteworthy moment is reported as a GameEvent for the presentation layers.
#include "sim/physics.hpp"
#include "sim/weapons.hpp"
#include <array>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace lb
{
inline constexpr int kMaxPlayers = 8;
inline constexpr int kTickRate = 60;
inline constexpr float kTickDt = 1.f / kTickRate;

struct Command
{
    uint32_t sequence = 0;
    float yaw = 0, pitch = 0;
    int8_t forward = 0, strafe = 0; // -1, 0 or 1
    int8_t select = -1;             // weapon index, -1 keeps the current one
    bool jump = false, fire = false, reload = false, aim = false;
    bool portalTurn = false; // reference frame in which this yaw was sampled
};

struct Fighter
{
    std::string name;
    bool active = false, bot = false;
    uint8_t skin = 0;
    MotorState motor;
    float yaw = 0, pitch = 0;
    int16_t health = 100;
    float respawn = 0;    // seconds until respawn while dead
    float protection = 0; // spawn protection
    Arsenal arsenal;
    int16_t kills = 0, deaths = 0;
    int16_t points = 0; // Núcleo only
    uint32_t lastCommand = 0;
    bool aiming = false;
    bool portalTurn = false; // toggles with each half-turn, including during prediction
    int8_t lastAttacker = -1;
    float lastAttackTime = -100;

    bool alive() const
    {
        return active && health > 0;
    }
    Vec3 eye() const
    {
        return motor.position + Vec3{0, tuning::eyeHeight, 0};
    }
    Vec3 chest() const
    {
        return motor.position + Vec3{0, tuning::capsuleHeight * .55f, 0};
    }
};

struct Projectile
{
    uint16_t id = 0;
    int8_t owner = -1;
    Vec3 position, velocity;
    float age = 0;
};

struct PickupState
{
    float respawn = 0;
    bool available() const
    {
        return respawn <= 0;
    }
};

enum class GameMode : uint8_t
{
    Classic,
    Arsenal,
    Core
};
inline const char *modeTitle(GameMode mode)
{
    return mode == GameMode::Core ? "Núcleo" : mode == GameMode::Arsenal ? "Arsenal" : "Clásico";
}

// Núcleo: a single unstable reactor core for everybody. Carrying it scores
// and gives the pilot away to the whole arena while it heats up. Only kills
// cool it down. At the limit it takes the carrier and everyone close to them.
namespace core
{
inline constexpr int goalScale = 5; // points for each "kill" of the configured goal
inline constexpr int overheat = 12 * kTickRate;
inline constexpr int cooling = 7 * kTickRate;
inline constexpr int ignition = 2 * kTickRate;   // before a site can be used
inline constexpr int looseTime = 10 * kTickRate; // before a dropped core moves on
inline constexpr int killPoints = 1, stealPoints = 5, carrierPoints = 5;
inline constexpr int carrierRepair = 40;    // health for a kill with the core
inline constexpr float carrierArmour = .5f; // share of the damage that gets through
inline constexpr float reach = 2.3f;
inline constexpr float blastRadius = 13.f, blastDamage = 150.f;
} // namespace core

enum class CoreStatus : uint8_t
{
    Charging,
    Docked,
    Loose,
    Carried
};
struct CoreState
{
    CoreStatus status = CoreStatus::Charging;
    int8_t carrier = -1;
    uint8_t site = 0;
    uint16_t timer = core::ignition; // ticks left while charging or loose
    uint16_t heat = 0;               // ticks, up to core::overheat
    Vec3 position;                   // on the floor, or the carrier's feet
    bool takeable() const
    {
        return status == CoreStatus::Docked || status == CoreStatus::Loose;
    }
    float heatRatio() const
    {
        return float(heat) / core::overheat;
    }
};

// Kill events and the kill feed use this in place of a weapon.
inline constexpr Weapon kCoreBlast = Weapon(kWeaponCount);
inline const char *weaponTitle(Weapon w)
{
    return size_t(w) < size_t(kWeaponCount) ? spec(w).name : "NÚCLEO";
}

constexpr Weapon progressionWeapon(int kills)
{
    return Weapon(std::max(kills, 0) % kWeaponCount);
}

enum class Phase : uint8_t
{
    Lobby,
    Countdown,
    Playing,
    Intermission
};
struct MatchState
{
    Phase phase = Phase::Countdown;
    float timer = 3;
    int fragLimit = 20;
    int winner = -1;
    uint32_t round = 1;
    GameMode mode = GameMode::Classic;
    CoreState core;

    int goal() const
    {
        return mode == GameMode::Core ? fragLimit * core::goalScale : fragLimit;
    }
    int score(const Fighter &f) const
    {
        return mode == GameMode::Core ? f.points : f.kills;
    }
    bool ahead(const Fighter &a, const Fighter &b) const
    {
        return score(a) != score(b) ? score(a) > score(b) : a.deaths < b.deaths;
    }
    bool carrying(int slot) const
    {
        return mode == GameMode::Core && slot >= 0 && core.carrier == slot;
    }
};

enum class CoreEvent : uint8_t // GameEvent::detail of EventType::Core
{
    Moved, // a new site starts charging
    Ready,
    Dropped, // actor lost it to target
    Taken,
    Detonated
};

enum class EventType : uint8_t
{
    Shot,
    Hit,
    Kill,
    Explosion,
    Pickup,
    Jump,
    Reload,
    Spawn,
    Land,
    Launch,
    Portal,
    Core,
    Round
};
struct GameEvent
{
    EventType type;
    int8_t actor = -1, target = -1;
    uint8_t detail = 0; // weapon, pickup kind, ...
    int16_t value = 0;  // damage, pickup index, ...
    Vec3 a, b;          // positions: muzzle and end point, impact point, ...
};

struct MatchRules
{
    int fragLimit = 20;
    float countdown = 3;
    float intermission = 8;
    float respawnDelay = 2.5f;
    float spawnProtection = 1.5f;
    float arsenalSwap = .7f; // Arsenal: the new weapon is raised before it can fire
    bool lobby = false;      // wait for World::start before the first countdown
    GameMode mode = GameMode::Classic;
};

struct WorldState
{
    uint32_t tick = 0;
    std::array<Fighter, kMaxPlayers> fighters;
    std::vector<Projectile> projectiles;
    std::vector<PickupState> pickups;
    MatchState match;
    uint16_t nextProjectile = 1;
};

float pickupRespawnTime(PickupKind kind);
int hitCapsule(const WorldState &s, Vec3 from, Vec3 dir, float maxDistance, int ignore, float &distance);

class World
{
  public:
    World(std::shared_ptr<const MapData> map, MatchRules rules = {});
    ~World();

    const MapData &map() const
    {
        return *map_;
    }
    std::shared_ptr<const MapData> mapPtr() const
    {
        return map_;
    }
    const PhysicsWorld &physics() const
    {
        return *physics_;
    }
    const WorldState &state() const
    {
        return state_;
    }
    WorldState &state()
    {
        return state_;
    }
    const MatchRules &rules() const
    {
        return rules_;
    }

    int join(std::string name, bool bot);
    void leave(int slot);
    void start(); // leaves the lobby
    void submit(int slot, const Command &command);
    void step();
    std::vector<GameEvent> takeEvents();

    // Movement shared with client-side prediction.
    static MoveResult simulateMovement(const PhysicsWorld &physics, Fighter &f, const Command &c);

  private:
    struct Inbox
    {
        std::deque<Command> queue;
        Command last;
    };
    std::shared_ptr<const MapData> map_;
    std::unique_ptr<PhysicsWorld> physics_;
    MatchRules rules_;
    WorldState state_;
    std::array<Inbox, kMaxPlayers> inbox_;
    std::vector<GameEvent> events_;
    Random random_;
    float time_ = 0;
    int held_ = 0;        // ticks the current carrier has had the core
    float coreFloor_ = 0; // where a dropped core comes to rest

    void spawn(int slot);
    void restartRound();
    void finishRound(int winner);
    void award(int slot, int points);
    void placeCore();
    void dropCore(int killer);
    void updateCore();
    void detonateCore();
    void updateFighter(int slot, const Command &c);
    void fire(int slot);
    void updateProjectiles();
    void explode(const Projectile &p, Vec3 at, Vec3 normal);
    void damage(int attacker, int victim, int amount, Weapon weapon, Vec3 point, Vec3 origin);
    void kill(int attacker, int victim, Weapon weapon);
    void collectPickups(int slot);
    void emit(GameEvent e)
    {
        events_.push_back(e);
    }
};
} // namespace lb
