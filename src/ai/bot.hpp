#pragma once
// Bot agent. Structure follows the 2017 Enemy_Bot: a sensory memory feeds a
// targeting system, a weapon system aims and picks weapons with fuzzy logic,
// and a finite state machine (Patrullar, Disparar, Perseguir, BuscarVida,
// BuscarWeapon) decides where to go. Núcleo adds a sixth state that fetches
// the core, hunts its carrier or goes after others while carrying it. Atraco
// reuses it for the loot: vault, transport, defence, takeover and revival.
// Bots act only through Commands.
#include "ai/fuzzy.hpp"
#include "ai/navigation.hpp"
#include <array>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace lb::ai
{
enum class Difficulty : uint8_t
{
    Easy,
    Medium,
    Hard,
    Nightmare
};

// Enemy_Bot::inicializar: reaction time (s), aim accuracy (units of noise).
struct BotProfile
{
    float reactionTime, aimAccuracy, aimPersistence, turnSpeed, fireCone;
    static BotProfile of(Difficulty d);
};

class SensoryMemory
{
  public:
    struct Record
    {
        float lastSensed = -1e9f, becameVisible = -1e9f, lastVisible = -1e9f;
        Vec3 lastPosition;
        bool withinFov = false, shootable = false;
        bool open = false; // nothing in between, at the last look
    };
    explicit SensoryMemory(float span) : span(span)
    {
    }
    void updateVision(const World &world, int self, float now, float fovCos);
    void hear(int who, Vec3 where, float now);
    void forget(int who)
    {
        records[size_t(who)] = {};
    }
    bool recentlySensed(int who, float now) const
    {
        return now - records[size_t(who)].lastSensed <= span;
    }
    const Record &record(int who) const
    {
        return records[size_t(who)];
    }
    float timeVisible(int who, float now) const;

  private:
    float span;
    std::array<Record, kMaxPlayers> records{};
};

class Bot;
class BotState
{
  public:
    virtual ~BotState() = default;
    virtual std::string_view name() const = 0;
    virtual void enter(Bot &)
    {
    }
    virtual void execute(Bot &) = 0;
    virtual void exit(Bot &)
    {
    }
};

class Bot
{
  public:
    Bot(int slot, Difficulty difficulty, NavGraph &graph, uint32_t seed);
    Command think(const World &world);
    void onEvent(const World &world, const GameEvent &e);

    std::string waypointText() const
    {
        if (!follower.active())
        {
            return {};
        }
        Vec3 p = follower.current();
        char text[48];
        std::snprintf(text, sizeof text, " -> (%.0f %.0f %.0f)", p.x, p.y, p.z);
        return text;
    }
    std::string_view stateName() const
    {
        return current ? current->name() : "-";
    }
    float desirability(Weapon w) const
    {
        return desire[size_t(w)];
    }
    int target() const
    {
        return targetSlot;
    }

    // --- used by the states -------------------------------------------------
    void changeState(BotState &next);
    void revertState();
    bool inState(std::string_view n) const
    {
        return current && current->name() == n;
    }
    bool targetInFov() const;
    bool targetAlive() const;
    bool needsWeapon() const;
    bool followRandomPath();
    bool followPathTo(Vec3 where);
    float followPathToItem(PickupKind kind);
    bool seekNearestMissingWeapon();
    void followObjective(); // keeps a route to what matters now
    bool shouldDuel() const;
    bool dangerNear(Vec3 where, float range) const;
    void stopFollowing()
    {
        follower.clear();
    }
    bool pathFinished() const
    {
        return follower.finished();
    }
    Vec3 lastTargetPosition() const;
    void clearTarget();
    void setCombatMovement(bool on)
    {
        combat = on;
    }
    int health() const;
    int healthWhenSeeking = 0;

  private:
    int slot;
    BotProfile profile;
    NavGraph &graph;
    float planAgain = 0;       // after finding no way at all, not to insist on every tick
    float cutSince = 0, cutLast = -10; // without any way at all, and when it was last seen
    int cutTries = 0;
    void noWay();
    uint32_t routeVersion = 0; // of the graph when the way was last checked
    Random rng;
    FuzzyModule fm;
    SensoryMemory memory{8.f};
    PathFollower follower;
    BotState *current = nullptr, *previous = nullptr;
    const World *world = nullptr;
    float now = 0;
    int targetSlot = -1;
    std::array<float, kWeaponCount> desire{};
    float viewYaw = 0, viewPitch = 0;
    bool viewPortalTurn = false;
    Vec3 aimNoise, aimNoiseTarget;
    float noiseTimer = 0, strafeTimer = 0, dodgeTimer = 0, objectiveTimer = 0;
    Vec3 objective;
    bool interact = false; // hold the use key and stand still
    int chosenStation = -1, focus = 0; // Atraco: the loot of the squad
    // A carrier that stops getting closer tries the other station, then throws.
    float haulBest = 1e9f, haulTime = 0;
    int haulSwaps = 0;
    bool heave = false;
    Vec3 escapeDir; // escape manoeuvre out of nooks
    float escapeTime = 0;
    // Watchdog against getting stuck anywhere.
    Vec3 stuckAnchor, swayAnchor;
    float stuckClock = 0, swayClock = 0, lastUnstick = -100, detourTime = 0;
    int unstickTries = 0;
    void beginEscape(Vec3 at, float seconds);
    int strafeSign = 1;
    bool combat = false, wasAlive = false;
    uint32_t sequence = 0;

    void createFuzzyRules();
    void followHeist();
    void useKit(Command &c); // abilities, gadgets and grenades of Atraco
    float strength(const Fighter &f) const
    {
        return 100.f * float(f.health) / float(f.vitality);
    }
    float kitTimer = 0;
    void walkTo(Vec3 goal, float tolerance);
    bool closestMate(Vec3 where) const;
    int chooseLoot() const;
    void updateTargeting();
    Weapon chooseWeapon(float distanceToTarget);
    bool wantsHealth();
    PathPlanner planner() const
    {
        return PathPlanner(graph, world->physics());
    }
    const Fighter &me() const
    {
        return world->state().fighters[size_t(slot)];
    }
};

// Owns the bots of a match and submits their commands each tick.
class BotDirector
{
  public:
    BotDirector(const MapData &map, Difficulty difficulty);
    void add(int slot);
    void remove(int slot);
    bool controls(int slot) const
    {
        return bots.count(slot) > 0;
    }
    void observe(const World &world, const std::vector<GameEvent> &events);
    void drive(World &world);
    // The same in pieces: each call does a little, until it returns false.
    bool driveSome(World &world);
    const Bot *bot(int slot) const;

  private:
    NavGraph graph;
    Difficulty difficulty;
    std::map<int, std::unique_ptr<Bot>> bots;
    int next = -2; // the slot to go on from; -2: the graph first
};
} // namespace lb::ai
