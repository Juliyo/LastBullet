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
inline constexpr int kMaxPlayers = 9; // three squads of three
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
    bool use = false;        // held: open a vault, take over a station, revive
    int8_t squad = -1;       // request to change squad before the round
};

// What a pilot is doing while holding the use key.
enum class Task : uint8_t
{
    None,
    Vault,
    Station,
    Revive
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
    uint8_t squad = 0;       // Atraco only
    Task task = Task::None;
    uint16_t taskTicks = 0;
    int8_t patient = -1; // being revived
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
    Core,
    Heist
};
inline const char *modeTitle(GameMode mode)
{
    return mode == GameMode::Heist     ? "Atraco"
           : mode == GameMode::Core    ? "Núcleo"
           : mode == GameMode::Arsenal ? "Arsenal"
                                       : "Clásico";
}
inline constexpr int capacity(GameMode mode)
{
    return mode == GameMode::Heist ? kMaxPlayers : 8;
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

// Atraco: three squads of three. Open the vault, carry the loot to one of
// the two open stations and hold it until the transfer ends. Anybody can
// take the transfer over, so nothing is decided before the last second.
namespace heist
{
inline constexpr int squads = 3, squadSize = 3;
inline constexpr int goalScale = 1000; // credits for each "kill" of the configured goal
inline constexpr int lootValue = 10000, killValue = 250;
inline constexpr int wipeShare = 4; // per cent lost with the last pilot
inline constexpr int vaultTicks = 3 * kTickRate;
inline constexpr int stealTicks = 5 * kTickRate;
inline constexpr int reviveTicks = 5 * kTickRate / 2;
inline constexpr int transferTicks = 35 * kTickRate;
inline constexpr int breakTicks = 5 * kTickRate; // until the next vault is announced
inline constexpr int looseTicks = 30 * kTickRate;
inline constexpr int catchDelay = 5 * kTickRate / 4; // for whoever has just let go of it
inline constexpr float respawn = 9.f, wipeRespawn = 7.f;
inline constexpr int16_t reviveHealth = 50;
inline constexpr float reach = 3.9f; // centre of a machine to the pilot
inline constexpr float lootReach = 2.2f, reviveReach = 3.f;
inline constexpr float throwSpeed = 21.f;
inline constexpr const char *names[squads] = {"CIAN", "NARANJA", "VIOLETA"};
inline constexpr uint8_t skins[squads] = {6, 1, 5};
} // namespace heist

enum class LootStatus : uint8_t
{
    Waiting, // between transfers
    Locked,  // inside a vault
    Loose,
    Carried,
    Transfer // in a station
};
struct HeistState
{
    LootStatus status = LootStatus::Waiting;
    int8_t carrier = -1;
    int8_t owner = -1;                  // squad that gets the transfer
    uint8_t vault = 0;                  // index in MapData::vaults
    std::array<uint8_t, 2> station{};   // open ones, indices in MapData::stations
    uint8_t used = 0;                   // which of both is transferring
    uint16_t timer = heist::breakTicks; // ticks left of the current status
    Vec3 position, velocity;            // of the loot
    std::array<int32_t, heist::squads> cash{};
};
inline constexpr int taskDuration(Task task)
{
    return task == Task::Vault     ? heist::vaultTicks
           : task == Task::Station ? heist::stealTicks
           : task == Task::Revive  ? heist::reviveTicks
                                   : 1;
}

// Walls of Distrito: bullets wear them down, a rocket takes them at once.
namespace panel
{
inline constexpr uint8_t integrity = 240;
inline constexpr float blastRadius = 5.5f;
} // namespace panel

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
    HeistState heist;

    int goal() const
    {
        return mode == GameMode::Heist  ? fragLimit * heist::goalScale
               : mode == GameMode::Core ? fragLimit * core::goalScale
                                        : fragLimit;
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
    bool hauling(int slot) const
    {
        return mode == GameMode::Heist && slot >= 0 && heist.carrier == slot;
    }
};

enum class HeistEvent : uint8_t // GameEvent::detail of EventType::Heist
{
    Vault,     // a new one can be opened
    Opened,    // by actor
    Taken,     // actor has the loot
    Dropped,   // actor died with it
    Thrown,    // by actor
    Deposited, // value: squad
    Stolen,    // actor took the transfer over; value: squad
    Paid,      // value: squad
    Wiped,     // value: squad that lost all its pilots
    Revived    // actor brought target back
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
    Heist,
    Panel, // value: index of the wall that came down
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
    std::vector<uint8_t> panels; // integrity of each breakable wall
    MatchState match;
    uint16_t nextProjectile = 1;

    bool allied(int a, int b) const
    {
        return match.mode == GameMode::Heist && a >= 0 && b >= 0 && a != b &&
               fighters[size_t(a)].squad == fighters[size_t(b)].squad;
    }
    int members(int squad, bool aliveOnly = false) const
    {
        int n = 0;
        for (const auto &f : fighters)
        {
            n += f.active && f.squad == squad && (!aliveOnly || f.alive());
        }
        return n;
    }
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
    int held_ = 0;                          // ticks the current carrier has had the core
    float coreFloor_ = 0;                   // where a dropped core comes to rest
    int lastHolder_ = -1, holderDelay_ = 0; // of the loot
    bool throwArmed_ = false;               // fire was released since it was picked up

    void spawn(int slot);
    void restartRound();
    void finishRound(int winner);
    void award(int slot, int points);
    void placeCore();
    void dropCore(int killer);
    void updateCore();
    void detonateCore();
    // heist.cpp
    int chooseSquad(bool bot);
    void changeSquad(int slot, int squad);
    void resetHeist(bool newRound);
    void updateHeist(const std::array<Command, kMaxPlayers> &commands);
    void updateTask(int slot, const Command &c);
    void finishTask(int slot, Task task, int patient);
    void takeLoot(int slot);
    void releaseLoot(Vec3 velocity, HeistEvent why);
    void deposit(int station, int squad);
    void moveLoot();
    void pay(int squad, int amount);
    void heistKill(int attacker, int victim);
    void announce(HeistEvent e, int actor, int value, Vec3 at, int target = -1);
    void hitPanel(int index, int amount);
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
