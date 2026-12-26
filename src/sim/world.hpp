#pragma once
// Authoritative game simulation. It knows nothing about rendering, sockets or
// AI: players and bots drive their fighters only through Commands, and every
// noteworthy moment is reported as a GameEvent for the presentation layers.
#include "sim/physics.hpp"
#include "sim/kit.hpp"
#include <algorithm>
#include <array>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace lb
{
inline constexpr int kMaxPlayers = 12; // storage for the largest arena, not the lobby limit
inline constexpr int kTickRate = 60;
inline constexpr float kTickDt = 1.f / kTickRate;
// Rockets and thrown things test a capsule this wide, from the feet to the
// top of the motor's. Bullets test the body (hitParts).
inline constexpr float kHitRadius = .65f;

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
    bool sprint = false;
    // Atraco: the healing beam is held. Deployments are single presses.
    Gear gear = Gear::Weapon;
    bool scan = false, ping = false;
    bool ability = false, gadget = false, grenade = false, grab = false;
    bool zip = false;  // the use key pressed: take hold of a zipline within reach
    int8_t build = -1; // request to play another build from the next spawn on
    int8_t arm = -1;   // and which of its two weapons, -1 keeps the choice
    // The world tick (in quarters) shown on screen when this was sampled, for
    // lag compensation. 0: not given (bots).
    uint32_t seen = 0;
};

// What a pilot is doing while holding the use key.
enum class Task : uint8_t
{
    None,
    Vault,
    Station,
    Revive
};

struct Interaction
{
    Task task = Task::None;
    int patient = -1, box = 0;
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
    uint8_t box = 0;    // the loot of that task
    int8_t lastAttacker = -1;
    float lastAttackTime = -100;

    // Atraco only.
    Build build = Build::Medium, wanted = Build::Medium;
    uint8_t arm = 0; // weapon of the build for the next spawn: 0 the first, 1 the second
    int16_t vitality = 100;          // full health
    Gear gear = Gear::Weapon;
    float scanner = 0, pingDelay = 0;
    float energy = 1;                // of the ability
    float gadget = 0, grenade = 0;   // seconds until they are ready
    float cloak = 0;                 // seconds left unseen
    int8_t beam = -1;                // team mate being healed
    int8_t holding = -1;             // a fallen pilot, or kBarrel + a canister
    bool abilityHeld = false;        // so that a held key dashes only once
    bool loaded = false;             // carries something, loot included
    float quiet = 0;                 // seconds without being hurt

    static constexpr int kLoot = kMaxPlayers; // returned by grabbable, never stored in holding
    static constexpr int kBarrel = 16;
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
    Shell kind = Shell::Rocket;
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
namespace heist
{
inline constexpr int squadSize = 3;
inline constexpr int maxSquads = kMaxPlayers / squadSize;
} // namespace heist
inline constexpr int capacity(GameMode mode, Arena arena = Arena::Distrito)
{
    return mode == GameMode::Heist ? squadCount(arena) * heist::squadSize : 8;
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
inline constexpr int loots = 2; // vaults in play at the same time
inline constexpr int goalScale = 2000; // credits for each "kill" of the configured goal
inline constexpr int lootValue = 10000, killValue = 250;
inline constexpr int lockedTicks = 100 * kTickRate; // a vault nobody opens moves away
inline constexpr int wipeShare = 4; // per cent lost with the last pilot
inline constexpr int vaultTicks = 3 * kTickRate;
inline constexpr int stealTicks = 5 * kTickRate;
inline constexpr int reviveTicks = 5 * kTickRate / 2;
inline constexpr int transferTicks = 35 * kTickRate;
inline constexpr int breakTicks = 5 * kTickRate; // until the next vault is announced
inline constexpr int looseTicks = 30 * kTickRate;
inline constexpr int catchDelay = 5 * kTickRate / 4; // for whoever has just let go of it
inline constexpr float respawn = 12.f, wipeRespawn = 9.f;
inline constexpr float reviveHealth = .5f; // share of the full health
inline constexpr int roundTicks = 10 * 60 * kTickRate;
inline constexpr int showTicks = 45 * kTickRate;
inline constexpr float reach = 3.9f; // centre of a machine to the pilot
inline constexpr float lootReach = 2.2f, reviveReach = 3.f;
inline constexpr float throwSpeed = 31.f;
inline constexpr float lootGravity = 22.f; // m/s² on a loose box (pilots fall at 30)
inline constexpr float dunkReach = 4.6f;   // a thrown box this close to a station starts the transfer
// Alameda adds a green fourth squad. Existing colours and IDs are unchanged.
inline constexpr const char *names[maxSquads] = {"RACCOON MAFIA", "SPICY MEATBALLS", "TURBO GRANNIES", "LIME BANDITS"};
inline constexpr uint8_t skins[maxSquads] = {6, 1, 5, 3};
} // namespace heist

// What the producers of the contest come up with while a vault is on.
enum class Show : uint8_t
{
    None,
    Moonwalk,
    Meteors,
    Turbo,
    Paper,
    Jackpot,
    Count
};
inline const char *showTitle(Show s)
{
    constexpr const char *names[] = {"", "BAJA GRAVEDAD", "LLUVIA DE METEOROS", "TURBO", "EDIFICIOS DE PAPEL",
                                     "PREMIO GORDO"};
    return names[size_t(s)];
}

enum class LootStatus : uint8_t
{
    Waiting, // between transfers
    Locked,  // inside a vault
    Loose,
    Carried,
    Transfer // in a station
};
struct Loot // the case of a vault, wherever it is
{
    LootStatus status = LootStatus::Waiting;
    int8_t carrier = -1;
    int8_t owner = -1;                  // squad that gets the transfer
    uint8_t vault = 0;                  // index in MapData::vaults
    std::array<uint8_t, 2> station{};   // open ones, indices in MapData::stations
    uint8_t used = 0;                   // which of both is transferring
    uint16_t timer = heist::breakTicks; // ticks left of the current status
    Vec3 position, velocity;
};
struct HeistState
{
    std::array<Loot, heist::loots> loot; // each one on its own route
    int squads = squadCount(Arena::Distrito);
    std::array<int32_t, heist::maxSquads> cash{};
    int clock = heist::roundTicks; // at zero the richest squad wins
    Show show = Show::None;
    uint16_t showTimer = 0;
    uint8_t opened = 0; // vaults announced this round

    int prize() const
    {
        return show == Show::Jackpot ? heist::lootValue * 3 / 2 : heist::lootValue;
    }
    int carriedBy(int slot) const // -1: none
    {
        for (int i = 0; i < heist::loots; i++)
        {
            if (slot >= 0 && loot[size_t(i)].carrier == slot)
            {
                return i;
            }
        }
        return -1;
    }
    bool transferring() const
    {
        return std::any_of(loot.begin(), loot.end(), [](const Loot &l) { return l.status == LootStatus::Transfer; });
    }
    int leader() const // -1 on a tie
    {
        int best = 0, tied = 0;
        for (int s = 1; s < squads; s++)
        {
            tied = cash[size_t(s)] == cash[size_t(best)] ? 1 : cash[size_t(s)] > cash[size_t(best)] ? 0 : tied;
            best = cash[size_t(s)] > cash[size_t(best)] ? s : best;
        }
        return tied ? -1 : best;
    }
};
inline constexpr int taskDuration(Task task)
{
    return task == Task::Vault     ? heist::vaultTicks
           : task == Task::Station ? heist::stealTicks
           : task == Task::Revive  ? heist::reviveTicks
                                   : 1;
}

// Pieces of the walls and floors of Distrito: bullets wear them down, a
// rocket takes several at once.
namespace panel
{
inline constexpr uint8_t integrity = 230; // a dozen rifle rounds (it was eight)
inline constexpr float rocketRadius = 3.3f, fragRadius = 2.6f, barrelRadius = 4.3f;
// What the others get to know about a piece: whole, cracked or gone.
inline constexpr int level(uint8_t left)
{
    return !left ? 0 : left < integrity * 2 / 3 ? 1 : 2;
}
} // namespace panel

// Kill events and the kill feed use these in place of a weapon.
inline constexpr Weapon kCoreBlast = Weapon(kWeaponCount), kFragBlast = Weapon(kWeaponCount + 1),
                        kFlames = Weapon(kWeaponCount + 2), kToxic = Weapon(kWeaponCount + 3),
                        kCharged = Weapon(kWeaponCount + 4), kBarrelBlast = Weapon(kWeaponCount + 5),
                        kMeteorBlast = Weapon(kWeaponCount + 6);
inline constexpr int kCauseCount = kWeaponCount + 7;
inline const char *weaponTitle(Weapon w)
{
    constexpr const char *others[] = {"NÚCLEO", "GRANADA", "FUEGO", "GAS", "EMBESTIDA", "BIDÓN", "METEORO"};
    return size_t(w) < size_t(kWeaponCount) ? spec(w).name
           : int(w) < kCauseCount           ? others[size_t(w) - size_t(kWeaponCount)]
                                            : "";
}

constexpr Weapon progressionWeapon(int kills)
{
    return Weapon(std::max(kills, 0) % kStages);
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
    // Atraco: the transfer that would win the match when it ends, the one
    // ending first if there are two; -1 for none.
    int deciding() const
    {
        int best = -1;
        for (int i = 0; i < heist::loots; i++)
        {
            const auto &l = heist.loot[size_t(i)];
            if (l.status == LootStatus::Transfer && l.owner >= 0 &&
                heist.cash[size_t(l.owner)] + heist.prize() >= goal() &&
                (best < 0 || l.timer < heist.loot[size_t(best)].timer))
            {
                best = i;
            }
        }
        return best;
    }
    // Ticks until the match can end: the clock, or a transfer that wins it.
    int finalTicks() const
    {
        const int d = deciding();
        return d >= 0 ? std::min(heist.clock, int(heist.loot[size_t(d)].timer)) : heist.clock;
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
        return mode == GameMode::Heist && slot >= 0 && heist.carriedBy(slot) >= 0;
    }
};

// The target field identifies route A/B for loot events, or a pilot for Revived.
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
    Revived,   // actor brought target back
    Show,      // value: the event that starts
    Overtime
};

enum class KitEvent : uint8_t // GameEvent::detail of EventType::Kit
{
    Dash,
    Charge,
    Cloak,
    Pad,
    Dome,
    DomeDown,
    Lob,
    Grab,
    Toss,
    Bounce,
    Burst, // a gas or fire shell; value: DeviceKind
    Ram,   // the charge hits target
    Scan,  // value: number of detected opponents
    Contact, // snapshot of one contact at the time of the scan
    Ping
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
    Panel, // value: first piece that came down; detail: how many
    Kit,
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
    std::vector<uint8_t> panels; // integrity of each breakable piece
    std::vector<float> sunk;     // how far each machine has fallen with the floor
    std::vector<Device> devices;
    std::vector<Canister> canisters;
    MatchState match;
    uint16_t nextProjectile = 1;

    // Action prompts and simulation must agree on reach, priority and target.
    Interaction interaction(const MapData &map, int slot) const;
    int grabbable(int slot, const PhysicsWorld &physics) const;
    int healTarget(int slot, const PhysicsWorld &physics) const;

    Machine vault(const MapData &map, int box) const
    {
        return map.placed(map.vaults[match.heist.loot[size_t(box)].vault], panels, sunk);
    }
    Machine station(const MapData &map, int box, int which) const
    {
        return map.placed(map.stations[match.heist.loot[size_t(box)].station[size_t(which)]], panels, sunk);
    }
    // What movement depends on, the same for the server and the prediction.
    Environment environment() const
    {
        Environment e;
        e.gravity = match.heist.show == Show::Moonwalk ? .4f : 1.f;
        e.pace = match.heist.show == Show::Turbo ? 1.3f : 1.f;
        for (const auto &d : devices)
        {
            if (d.kind == DeviceKind::Pad)
            {
                e.pads.push_back(d.position);
            }
        }
        return e;
    }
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
// The body shots hit: a capsule per bone, fitted to each build's clothes as
// they stand aiming. Local to the fighter: x to the right, y up from the
// feet, z towards where it looks.
struct HitPart
{
    Vec3 a, b;
    float radius;
    bool head;
};
inline constexpr int kHitParts = 11;
const std::array<HitPart, kHitParts> &hitParts(Build build);
Vec3 hitPoint(const Fighter &f, Vec3 local);
// The nearest fighter a bullet strikes, against the body's parts.
int hitBody(const WorldState &s, Vec3 from, Vec3 dir, float maxDistance, int ignore, float &distance, bool &head);
float raySegment(Vec3 ro, Vec3 rd, Vec3 pa, Vec3 pb, float r);
int hitCapsule(const WorldState &s, Vec3 from, Vec3 dir, float maxDistance, int ignore, float &distance);
float rayCapsule(Vec3 ro, Vec3 rd, Vec3 base, float height, float r);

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
    // The buildings are the slow part of a step. When put off, the rest of the
    // game goes on and settle() does them, before anything else is asked of
    // this world: from another thread, while nobody looks.
    void putOff(bool later)
    {
        later_ = later;
    }
    // The buildings in a world of their own, that this one only shows: they
    // take what they need and the game never waits for them. `aside`, in
    // another thread; if not, here and now.
    void part();
    void trade(bool aside);
    void settle();
    bool settleSome(); // a piece of it; false when nothing is left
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
    struct Backstage;
    std::shared_ptr<Backstage> backstage_;
    MatchRules rules_;
    WorldState state_;
    std::array<Inbox, kMaxPlayers> inbox_;
    std::vector<GameEvent> events_;
    bool later_ = false, unsettled_ = false;
    Random random_;
    float time_ = 0;
    int held_ = 0;                          // ticks the current carrier has had the core
    float coreFloor_ = 0;                   // where a dropped core comes to rest
    std::array<uint16_t, kMaxPlayers> rammed_{}; // who each charge has already hit
    std::array<int, heist::loots> lastHolder_{-1, -1}, holderDelay_{}; // of each loot
    std::array<bool, kMaxPlayers> throwArmed_{}; // fire was released since it was picked up
    // Positions of the last ticks and the moment each pilot last looked at.
    struct Trail
    {
        uint32_t tick = UINT32_MAX;
        std::array<Vec3, kMaxPlayers> position{};
    };
    static constexpr double kMaxRewind = 24; // ticks, 0.4 s: past it, as far back as allowed
    std::array<Trail, 32> trail_{};
    std::array<uint32_t, kMaxPlayers> seen_{};
    std::array<uint8_t, kMaxPlayers> burstLeft_{}; // rounds of the current burst still to go
    std::array<float, kMaxPlayers> burstClock_{};
    bool pastPosition(int i, double t, Vec3 &out) const;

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
    void resetHeist();
    void resetLoot(int box, int wait);
    void updateLoot(int box);
    void updateHeist(const std::array<Command, kMaxPlayers> &commands);
    void updateTask(int slot, const Command &c);
    void finishTask(int slot, Task task, int patient);
    void takeLoot(int box, int slot);
    void releaseLoot(int box, Vec3 velocity, HeistEvent why);
    void deposit(int box, int station, int squad);
    void pay(int squad, int amount);
    void heistKill(int attacker, int victim);
    void announce(HeistEvent e, int actor, int value, Vec3 at, int target = -1);
    void crown(int squad);
    void startShow();
    void updateShow();
    // kit.cpp
    void equip(int slot);
    Build missingBuild(int slot) const;
    void changeBuild(int slot, int build, bool armed = false);
    void updateKit(int slot, const Command &c);
    void useGadget(int slot);
    void lob(int slot);
    void launch(int slot, Shell kind, float speed, float lift);
    void scan(int slot);
    void grab(int slot);
    void toss(int slot, float speed);
    void updateCharge(int slot);
    void updateDevices();
    void updateFallen();
    void place(Device d);
    int domeAcross(Vec3 from, Vec3 to, Vec3 *at = nullptr, int owner = -1) const;
    void hurtDome(int index, int amount);
    // demolition.cpp
    void hitPanel(int index, int amount);
    void breakPanels(const std::vector<int> &pieces);
    void breakAround(Vec3 at, float radius, bool floors = true);
    void updateBuilding();
    std::vector<float> sinking_; // how fast each machine is falling
    void resetBarrels();
    void updateBarrels();
    void light(int barrel, int culprit);
    void pop(int barrel);
    int barrelOnRay(Vec3 from, Vec3 dir, float &distance) const;
    bool tumble(Vec3 &position, Vec3 &velocity, float radius, float bounce, float gravity = 30.f, float grip = .82f) const;
    struct Blast
    {
        int owner;
        Vec3 at, normal;
        float radius, damage, breaks;
        Weapon cause;
    };
    void explode(const Blast &b);

    void updateFighter(int slot, const Command &c);
    void fire(int slot);
    void updateProjectiles();
    void burst(const Projectile &p, Vec3 at, Vec3 normal);
    void damage(int attacker, int victim, int amount, Weapon weapon, Vec3 point, Vec3 origin, bool head = false);
    void kill(int attacker, int victim, Weapon weapon);
    void collectPickups(int slot);
    void emit(GameEvent e)
    {
        events_.push_back(e);
    }
};
} // namespace lb
