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
    Arsenal
};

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

    void spawn(int slot);
    void restartRound();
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
