#include "ai/bot.hpp"

namespace lb::ai
{
namespace
{
constexpr float kFovCos = .64f; // about 100 degrees; the 2017 bots saw 45 and turned towards noises
constexpr float kHearing = 45;

// ---------------------------------------------------------------- states --
// IA/StatesIA/Patrullar.cpp
struct Patrol final : BotState
{
    std::string_view name() const override
    {
        return "Patrullar";
    }
    void enter(Bot &b) override
    {
        b.followRandomPath();
    }
    void execute(Bot &b) override;
};
// IA/StatesIA/Disparar.cpp
struct Attack final : BotState
{
    std::string_view name() const override
    {
        return "Disparar";
    }
    void enter(Bot &b) override
    {
        b.stopFollowing();
        b.setCombatMovement(true);
    }
    void execute(Bot &b) override;
    void exit(Bot &b) override
    {
        b.setCombatMovement(false);
    }
};
// IA/StatesIA/Perseguir.cpp
struct Chase final : BotState
{
    std::string_view name() const override
    {
        return "Perseguir";
    }
    void enter(Bot &b) override;
    void execute(Bot &b) override;
};
// IA/StatesIA/BuscarVida.cpp
struct SeekHealth final : BotState
{
    std::string_view name() const override
    {
        return "BuscarVida";
    }
    void enter(Bot &b) override;
    void execute(Bot &b) override;
};
// IA/StatesIA/BuscarWeapon.cpp
struct SeekWeapon final : BotState
{
    std::string_view name() const override
    {
        return "BuscarWeapon";
    }
    void enter(Bot &b) override;
    void execute(Bot &b) override;
};
// New for Núcleo. The weapon system keeps firing at whoever is in sight, so
// a bot on its way to the core shoots on the run.
struct SeekCore final : BotState
{
    std::string_view name() const override
    {
        return "Objetivo";
    }
    void enter(Bot &b) override
    {
        b.stopFollowing();
        b.followObjective();
    }
    void execute(Bot &b) override;
};
Patrol patrol;
Attack attack;
SeekCore seekCore;
Chase chase;
SeekHealth seekHealth;
SeekWeapon seekWeapon;

void Patrol::execute(Bot &b)
{
    if (b.pathFinished())
    {
        if (b.needsWeapon())
        {
            b.changeState(seekWeapon);
            return;
        }
        b.followRandomPath();
    }
    if (b.targetInFov() && b.targetAlive())
    {
        b.changeState(attack);
    }
}

void Attack::execute(Bot &b)
{
    if (!b.targetAlive())
    {
        b.clearTarget();
        b.changeState(b.needsWeapon() ? static_cast<BotState &>(seekWeapon) : patrol);
    }
    else if (!b.targetInFov())
    {
        b.changeState(chase);
    }
}

void SeekCore::execute(Bot &b)
{
    if (b.targetInFov() && b.targetAlive() && b.shouldDuel())
    {
        b.changeState(attack);
        return;
    }
    b.followObjective();
}

void Chase::enter(Bot &b)
{
    if (!b.followPathTo(b.lastTargetPosition()))
    {
        b.changeState(patrol);
    }
}
void Chase::execute(Bot &b)
{
    if (b.targetInFov() && b.targetAlive())
    {
        b.changeState(attack);
    }
    else if (b.pathFinished() || !b.targetAlive())
    {
        b.clearTarget();
        b.changeState(patrol);
    }
}

void SeekHealth::enter(Bot &b)
{
    b.healthWhenSeeking = b.health();
    if (b.followPathToItem(PickupKind::Health) < 0)
    {
        b.changeState(patrol);
    }
}
void SeekHealth::execute(Bot &b)
{
    // LifeObject told the bot when it had picked up the kit.
    if (b.health() > b.healthWhenSeeking || b.pathFinished())
    {
        b.changeState(b.needsWeapon() ? static_cast<BotState &>(seekWeapon) : patrol);
    }
}

void SeekWeapon::enter(Bot &b)
{
    if (!b.needsWeapon() || !b.seekNearestMissingWeapon())
    {
        b.changeState(patrol);
    }
}
void SeekWeapon::execute(Bot &b)
{
    if (b.targetInFov() && b.targetAlive())
    {
        b.changeState(attack);
    }
    else if (b.pathFinished())
    {
        if (b.needsWeapon())
        {
            enter(b);
        }
        else
        {
            b.changeState(patrol);
        }
    }
}
} // namespace

BotProfile BotProfile::of(Difficulty d)
{
    switch (d)
    {
    case Difficulty::Easy:
        return {1.f, 1.6f, 10, 3.2f, .09f};
    case Difficulty::Medium:
        return {.7f, 1.3f, 10, 4.5f, .07f};
    case Difficulty::Hard:
        return {.3f, .6f, 10, 7.f, .05f};
    case Difficulty::Nightmare:
        return {0.f, 0.f, 10, 11.f, .035f};
    }
    return of(Difficulty::Medium);
}

// --------------------------------------------------------- sensory memory --
void SensoryMemory::updateVision(const World &world, int self, float now, float fovCos)
{
    const auto &s = world.state();
    const auto &me = s.fighters[size_t(self)];
    Vec3 eye = me.eye(), facing = forwardFrom(me.yaw);
    for (int i = 0; i < kMaxPlayers; i++)
    {
        auto &r = records[size_t(i)];
        const auto &o = s.fighters[size_t(i)];
        if (i == self || !o.alive() || s.allied(self, i))
        {
            r.withinFov = r.shootable = false;
            continue;
        }
        Vec3 to = o.chest() - eye;
        bool visible = world.physics().lineOfSight(eye, o.chest()) || world.physics().lineOfSight(eye, o.eye());
        r.shootable = visible;
        bool inCone = to.flat().normalized().dot(facing) >= fovCos;
        if (visible && inCone)
        {
            r.lastSensed = now;
            r.lastPosition = o.motor.position;
            r.lastVisible = now;
            if (!r.withinFov)
            {
                r.becameVisible = now;
            }
            r.withinFov = true;
        }
        else
        {
            r.withinFov = false;
        }
    }
}
void SensoryMemory::hear(int who, Vec3 where, float now)
{
    auto &r = records[size_t(who)];
    r.lastSensed = now;
    r.lastPosition = where;
}
float SensoryMemory::timeVisible(int who, float now) const
{
    const auto &r = records[size_t(who)];
    return r.withinFov ? now - r.becameVisible : 0;
}

// -------------------------------------------------------------------- bot --
Bot::Bot(int slot, Difficulty difficulty, const NavGraph &graph, uint32_t seed)
    : slot(slot), profile(BotProfile::of(difficulty)), graph(graph), rng(seed)
{
    createFuzzyRules();
}

// Enemy_Bot.h / Enemy_Bot::crearFuzzyRules, unchanged.
void Bot::createFuzzyRules()
{
    auto &dist = fm.createVariable("DistToTarget");
    auto close = dist.addLeftShoulderSet("Target_Close", 0, 15, 25);
    auto medium = dist.addTriangularSet("Target_Medium", 15, 25, 30);
    auto far = dist.addRightShoulderSet("Target_Far", 25, 30, 8000);

    auto &life = fm.createVariable("Life");
    auto &lifeTarget = fm.createVariable("LifeTarget");
    auto lifeLow = life.addLeftShoulderSet("Life_Low", 0, 10, 30);
    auto lifeOkay = life.addTriangularSet("Life_Okay", 10, 30, 60);
    auto lifeLoads = life.addRightShoulderSet("Life_Loads", 30, 60, 100);
    auto targetLow = lifeTarget.addLeftShoulderSet("Life_LowTarget", 0, 10, 30);
    auto targetOkay = lifeTarget.addTriangularSet("Life_OkayTarget", 10, 30, 60);
    auto targetLoads = lifeTarget.addRightShoulderSet("Life_LoadsTarget", 30, 60, 100);

    auto &lifeDrop = fm.createVariable("DesirabilityLifeDrop");
    auto undesirableLife = lifeDrop.addLeftShoulderSet("UndesirableLifeDrop", 0, 25, 50);
    auto desirableLife = lifeDrop.addTriangularSet("DesirableLifeDrop", 25, 50, 75);
    auto veryDesirableLife = lifeDrop.addRightShoulderSet("VeryDesirableLifeDrop", 50, 75, 100);

    fm.addRule(FzAND(lifeLow, targetLow), undesirableLife);
    fm.addRule(FzAND(lifeLow, targetOkay), desirableLife);
    fm.addRule(FzAND(lifeLow, targetLoads), veryDesirableLife);
    fm.addRule(FzAND(lifeOkay, targetLow), undesirableLife);
    fm.addRule(FzAND(lifeOkay, targetOkay), undesirableLife);
    fm.addRule(FzAND(lifeOkay, targetLoads), desirableLife);
    fm.addRule(FzAND(lifeLoads, targetLow), undesirableLife);
    fm.addRule(FzAND(lifeLoads, targetOkay), undesirableLife);
    fm.addRule(FzAND(lifeLoads, targetLoads), undesirableLife);

    struct WeaponRules
    {
        const char *suffix;
        double low[3], okay[3], loads[3];
        // desirability index (0 undesirable, 1 desirable, 2 very) per
        // [distance close/medium/far][ammo low/okay/loads]
        int table[3][3];
    };
    const WeaponRules weapons[] = {
        {"Asalto", {0, 30, 45}, {30, 45, 70}, {45, 70, 150}, {{1, 2, 2}, {0, 1, 1}, {0, 0, 0}}},
        {"Sniper", {0, 2, 5}, {2, 5, 7}, {5, 7, 15}, {{0, 0, 0}, {0, 0, 1}, {2, 2, 2}}},
        {"RocketLauncher", {0, 2, 5}, {2, 5, 7}, {5, 7, 15}, {{0, 0, 0}, {1, 2, 2}, {0, 0, 1}}},
    };
    for (const auto &w : weapons)
    {
        std::string s = w.suffix;
        auto &desirability = fm.createVariable("Desirability" + s);
        auto &ammo = fm.createVariable("AmmoStatus" + s);
        FzSet out[3] = {desirability.addLeftShoulderSet("Undesirable" + s, 0, 25, 50),
                        desirability.addTriangularSet("Desirable" + s, 25, 50, 75),
                        desirability.addRightShoulderSet("VeryDesirable" + s, 50, 75, 100)};
        FzSet level[3] = {ammo.addLeftShoulderSet("Ammo_Low" + s, w.low[0], w.low[1], w.low[2]),
                          ammo.addTriangularSet("Ammo_Okay" + s, w.okay[0], w.okay[1], w.okay[2]),
                          ammo.addRightShoulderSet("Ammo_Loads" + s, w.loads[0], w.loads[1], w.loads[2])};
        const FzSet *range[3] = {&close, &medium, &far};
        for (int d = 0; d < 3; d++)
        {
            for (int a = 0; a < 3; a++)
            {
                fm.addRule(FzAND(*range[d], level[a]), out[w.table[d][a]]);
            }
        }
    }
}

// Enemy_Bot::elegirWeapon: the pistol is the fallback.
Weapon Bot::chooseWeapon(float distanceToTarget)
{
    const auto &arsenal = me().arsenal;
    if (world->state().match.mode == GameMode::Arsenal)
    {
        return arsenal.current;
    }
    fm.fuzzify("DistToTarget", distanceToTarget);
    float best = 0;
    Weapon choice = Weapon::Pistol;
    desire = {};
    const std::pair<Weapon, const char *> options[] = {
        {Weapon::Assault, "Asalto"}, {Weapon::Sniper, "Sniper"}, {Weapon::Rocket, "RocketLauncher"}};
    for (auto [w, name] : options)
    {
        if (!arsenal.has(w) || arsenal.ammo(w) <= 0)
        {
            continue;
        }
        fm.fuzzify(std::string("AmmoStatus") + name, arsenal.ammo(w));
        float d = float(fm.defuzzify(std::string("Desirability") + name));
        desire[size_t(w)] = d;
        if (d > best)
        {
            best = d;
            choice = w;
        }
    }
    return choice;
}

// Enemy_Bot::FuzzyLifeObject: above 40 the bot goes for a medkit.
bool Bot::wantsHealth()
{
    if (targetSlot < 0 || health() >= 100)
    {
        return false;
    }
    fm.fuzzify("Life", health());
    fm.fuzzify("LifeTarget", world->state().fighters[size_t(targetSlot)].health);
    return fm.defuzzify("DesirabilityLifeDrop") > 40;
}

int Bot::health() const
{
    return me().health;
}

void Bot::changeState(BotState &next)
{
    if (current == &next)
    {
        return;
    }
    if (current)
    {
        current->exit(*this);
    }
    previous = current;
    current = &next;
    current->enter(*this);
}
void Bot::revertState()
{
    changeState(previous && previous != current ? *previous : static_cast<BotState &>(patrol));
}

bool Bot::targetInFov() const
{
    return targetSlot >= 0 && memory.record(targetSlot).withinFov;
}
bool Bot::targetAlive() const
{
    return targetSlot >= 0 && world->state().fighters[size_t(targetSlot)].alive();
}
bool Bot::needsWeapon() const
{
    const auto &a = me().arsenal;
    if (world->state().match.mode == GameMode::Arsenal)
    {
        return a.ammo(a.current) <= spec(a.current).magazine;
    }
    bool armed = false;
    for (auto w : {Weapon::Assault, Weapon::Sniper, Weapon::Rocket})
    {
        if (a.has(w) && a.ammo(w) > 0)
        {
            armed = true;
        }
        else if (world->state().match.mode < GameMode::Core)
        {
            return true;
        }
    }
    // With an objective in play one good weapon is enough.
    return !armed;
}

// Never replan in the middle of a pad flight, nor on every step of a moving
// carrier.
void Bot::walkTo(Vec3 goal, float tolerance)
{
    objectiveTimer -= kTickDt;
    bool moved = distance(goal, objective) > 4.f;
    if (me().motor.grounded && (pathFinished() || (moved && objectiveTimer <= 0)))
    {
        objective = goal;
        objectiveTimer = .9f;
        if (distance(goal, me().motor.position) > tolerance && !followPathTo(goal))
        {
            followRandomPath();
        }
    }
}

// Only one pilot of the squad does each job; the others cover.
bool Bot::closestMate(Vec3 where) const
{
    const auto &s = world->state();
    float mine = distance(me().motor.position, where);
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &o = s.fighters[size_t(i)];
        if (s.allied(slot, i) && o.alive() && !s.match.hauling(i))
        {
            float d = distance(o.motor.position, where);
            if (d < mine - .4f || (d < mine + .4f && i < slot))
            {
                return false;
            }
        }
    }
    return true;
}

void Bot::followHeist()
{
    const auto &s = world->state();
    const auto &h = s.match.heist;
    const auto &map = world->map();
    const auto &f = me();
    const Vec3 at = f.motor.position;
    const bool threatened = targetInFov() && targetAlive();
    auto within = [&](Vec3 where, float reach) {
        return std::abs(where.y - at.y) < 2.8f && (where - at).flat().length() < reach;
    };
    auto work = [&] {
        stopFollowing();
        interact = true;
    };
    auto guard = [&](Vec3 where, float radius) {
        if (distance(at, where) > radius + 4)
        {
            walkTo(where, 1.5f);
        }
        else if (pathFinished() && f.motor.grounded)
        {
            objective = where;
            if (auto p = planner().around(at, where, radius, rng))
            {
                follower.set(std::move(*p));
            }
        }
    };
    if (s.match.hauling(slot))
    {
        // Compare the walk to both stations once for each trip.
        if (chosenStation < 0)
        {
            int nodes[2] = {map.stations[h.station[0]].node, map.stations[h.station[1]].node};
            chosenStation = planner().cost(at, nodes[0]) <= planner().cost(at, nodes[1]) ? 0 : 1;
            stopFollowing();
        }
        walkTo(map.stations[h.station[size_t(chosenStation)]].stand, .5f);
        return;
    }
    chosenStation = -1;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &o = s.fighters[size_t(i)];
        if (!s.allied(slot, i) || o.alive() || !o.active)
        {
            continue;
        }
        Vec3 body = o.motor.position;
        float d = distance(at, body);
        if (d > 24 || o.respawn < float(heist::reviveTicks) / kTickRate + d / tuning::runSpeed || !closestMate(body))
        {
            continue;
        }
        if (within(body, heist::reviveReach - .7f))
        {
            work();
        }
        else
        {
            walkTo(body, .5f);
        }
        return;
    }
    const auto &vault = map.vaults[h.vault];
    switch (h.status)
    {
    case LootStatus::Waiting:
        guard(vault.stand, 12);
        break;
    case LootStatus::Locked:
        if (!closestMate(vault.stand))
        {
            guard(vault.stand, 9);
        }
        else if (within(vault.position, heist::reach - .5f))
        {
            work();
        }
        else
        {
            walkTo(vault.stand, .4f);
        }
        break;
    case LootStatus::Loose:
        walkTo(h.position, .3f);
        break;
    case LootStatus::Carried:
        if (s.fighters[size_t(h.carrier)].squad == f.squad)
        {
            guard(h.position, 7);
        }
        else
        {
            walkTo(h.position, 1.5f);
        }
        break;
    case LootStatus::Transfer: {
        const auto &station = map.stations[h.station[h.used]];
        if (h.owner == int(f.squad) || (!closestMate(station.stand) && !threatened))
        {
            guard(station.stand, 10);
        }
        else if (within(station.position, heist::reach - .5f))
        {
            work();
        }
        else
        {
            walkTo(station.stand, .4f);
        }
        break;
    }
    }
}

void Bot::followObjective()
{
    if (world->state().match.mode == GameMode::Heist)
    {
        followHeist();
        return;
    }
    const auto &s = world->state();
    const auto &core = s.match.core;
    Vec3 goal = core.position;
    if (core.carrier == slot)
    {
        // Heat only drops with kills: go to the last opponent noticed.
        if (targetSlot < 0)
        {
            if (pathFinished())
            {
                followRandomPath();
            }
            return;
        }
        goal = lastTargetPosition();
    }
    walkTo(goal, 1.5f);
}

// Standing to fight is right for the carrier, against the carrier, and when
// the core is still far away. Otherwise grabbing it comes first.
bool Bot::shouldDuel() const
{
    const auto &s = world->state();
    const auto &core = s.match.core;
    if (s.match.mode < GameMode::Core || core.carrier == slot)
    {
        return true;
    }
    float range = distance(me().motor.position, s.fighters[size_t(targetSlot)].motor.position);
    if (s.match.mode == GameMode::Heist)
    {
        const auto &h = s.match.heist;
        if (h.carrier == slot)
        {
            return false; // no hand free to shoot
        }
        if (h.carrier == targetSlot)
        {
            return range < 32;
        }
        // Almost done: better finish than turn round.
        if (me().task != Task::None && me().taskTicks > taskDuration(me().task) * 2 / 3)
        {
            return false;
        }
        bool rush = (h.status == LootStatus::Loose && distance(me().motor.position, h.position) < 12) ||
                    (h.status == LootStatus::Transfer && h.owner != int(me().squad) && h.timer < 10 * kTickRate);
        return range < (rush ? 9.f : 26.f);
    }
    if (core.carrier >= 0)
    {
        return targetSlot == core.carrier || range < 9;
    }
    return range < 14 && distance(me().motor.position, core.position) > 18;
}
Vec3 Bot::lastTargetPosition() const
{
    return targetSlot >= 0 ? memory.record(targetSlot).lastPosition : me().motor.position;
}
void Bot::clearTarget()
{
    if (targetSlot >= 0)
    {
        memory.forget(targetSlot);
    }
    targetSlot = -1;
}

bool Bot::followRandomPath()
{
    if (auto p = planner().random(me().motor.position, rng))
    {
        follower.set(std::move(*p));
        return true;
    }
    return false;
}
bool Bot::followPathTo(Vec3 where)
{
    if (auto p = planner().toPosition(me().motor.position, where))
    {
        follower.set(std::move(*p));
        return true;
    }
    return false;
}
float Bot::followPathToItem(PickupKind kind)
{
    float cost = -1;
    if (auto p = planner().toItem(*world, me().motor.position, kind, &cost))
    {
        follower.set(std::move(*p));
        return cost;
    }
    return -1;
}
// BuscarWeapon::Enter: go for the closest drop of a weapon we do not carry.
bool Bot::seekNearestMissingWeapon()
{
    const auto &a = me().arsenal;
    float best = 1e30f;
    std::optional<Path> route;
    const std::pair<Weapon, PickupKind> options[] = {{Weapon::Assault, PickupKind::Assault},
                                                     {Weapon::Sniper, PickupKind::Sniper},
                                                     {Weapon::Rocket, PickupKind::Rocket}};
    for (auto [w, kind] : options)
    {
        if (world->state().match.mode != GameMode::Arsenal && a.has(w) && a.ammo(w) > 0)
        {
            continue;
        }
        float cost = 0;
        if (auto p = planner().toItem(*world, me().motor.position, kind, &cost); p && cost < best)
        {
            best = cost;
            route = std::move(p);
        }
    }
    if (!route)
    {
        return false;
    }
    follower.set(std::move(*route));
    return true;
}

// TargetingSystem::Update: the closest recently sensed opponent.
void Bot::updateTargeting()
{
    const auto &s = world->state();
    float closest = 1e30f;
    int chosen = -1;
    for (int i = 0; i < kMaxPlayers; i++)
    {
        const auto &o = s.fighters[size_t(i)];
        if (i == slot || !o.alive() || s.allied(slot, i) || !memory.recentlySensed(i, now))
        {
            continue;
        }
        float d = distance(o.motor.position, me().motor.position) * (memory.record(i).withinFov ? 1.f : 1.6f);
        if (s.match.carrying(i) || s.match.hauling(i))
        {
            d *= .4f;
        }
        if (d < closest)
        {
            closest = d;
            chosen = i;
        }
    }
    targetSlot = chosen;
}

void Bot::onEvent(const World &w, const GameEvent &e)
{
    world = &w;
    const auto &s = w.state();
    if (s.allied(slot, e.actor))
    {
        return; // no need to turn towards the own squad
    }
    if (e.type == EventType::Shot && e.actor != slot && e.actor >= 0 && distance(e.a, me().motor.position) < kHearing)
    {
        // kTrig_EnemyShootSound: gunfire reveals the shooter.
        memory.hear(e.actor, s.fighters[size_t(e.actor)].motor.position, now);
    }
    else if (e.type == EventType::Hit && e.target == slot && e.actor >= 0 && e.actor != slot)
    {
        memory.hear(e.actor, s.fighters[size_t(e.actor)].motor.position, now);
    }
    else if (e.type == EventType::Kill && e.actor == slot && current)
    {
        // Enemy_Bot::decisionAfterKill
        if (e.target >= 0)
        {
            memory.forget(e.target);
        }
        if (health() < 70)
        {
            changeState(seekHealth);
        }
    }
}

Command Bot::think(const World &w)
{
    world = &w;
    now += kTickDt;
    const auto &f = me();
    Command c;
    c.sequence = ++sequence;
    c.portalTurn = f.portalTurn;
    if (viewPortalTurn != f.portalTurn)
    {
        viewPortalTurn = f.portalTurn;
        viewYaw = f.yaw;
    }
    if (!f.alive())
    {
        wasAlive = false;
        c.yaw = viewYaw;
        c.pitch = viewPitch;
        return c;
    }
    if (!wasAlive)
    {
        // Fresh spawn: reset the brain and go for weapons like the original.
        wasAlive = true;
        viewYaw = f.yaw;
        viewPitch = 0;
        targetSlot = -1;
        for (int i = 0; i < kMaxPlayers; i++)
        {
            memory.forget(i);
        }
        current = previous = nullptr;
        combat = false;
        changeState(seekWeapon);
    }
    if (w.state().match.phase != Phase::Playing)
    {
        c.yaw = viewYaw;
        c.pitch = viewPitch;
        return c;
    }

    memory.updateVision(w, slot, now, kFovCos);
    if (int carrier = w.state().match.core.carrier; carrier >= 0 && carrier != slot)
    {
        // The HUD shows the carrier to every pilot, bots included.
        memory.hear(carrier, w.state().fighters[size_t(carrier)].motor.position, now);
    }
    if (int carrier = w.state().match.heist.carrier;
        carrier >= 0 && carrier != slot && !w.state().allied(slot, carrier))
    {
        memory.hear(carrier, w.state().fighters[size_t(carrier)].motor.position, now);
    }
    interact = false;
    const bool hauling = w.state().match.hauling(slot);
    updateTargeting();
    if (!inState("BuscarVida") && !hauling && wantsHealth())
    {
        changeState(seekHealth);
    }
    if (w.state().match.mode >= GameMode::Core &&
        (hauling || inState("Patrullar") || inState("Perseguir") ||
         (inState("Disparar") && targetSlot >= 0 && targetAlive() && !shouldDuel())))
    {
        changeState(seekCore);
    }
    if (current)
    {
        current->execute(*this);
    }

    // ----- movement ------------------------------------------------------
    Vec3 move;
    Vec3 myPos = f.motor.position;
    float desiredYaw = viewYaw, desiredPitch = 0;
    if (auto steer = follower.steer(w.physics(), f.motor))
    {
        move = (*steer - myPos).flat().normalized();
        desiredYaw = yawTowards(move);
        c.jump = follower.wantsJump();
        if (follower.stuck())
        {
            // No progress (a nook no waypoint can be seen from): jump out towards
            // the most open direction at knee height, then replan.
            float start = rng.range(0, 2 * kPi), best = -1;
            for (int k = 0; k < 12; k++)
            {
                float a = start + float(k) * kPi / 6;
                Vec3 dir{std::cos(a), 0, std::sin(a)};
                Vec3 from = myPos + Vec3{0, .6f, 0};
                RayHit hit = w.physics().raycast(from, from + dir * 6.f);
                float free = hit.hit ? hit.distance : 6.f;
                if (free > best)
                {
                    best = free;
                    escapeDir = dir;
                }
            }
            escapeTime = 1.2f;
            // Replan from where we are; PathPlanner did the same on failure.
            follower.clear();
            changeState(patrol);
        }
    }
    if (escapeTime > 0)
    {
        escapeTime -= kTickDt;
        move = escapeDir;
        c.jump = f.motor.grounded || f.motor.velocity.y < 0;
        if (escapeTime <= 0)
        {
            follower.clear();
            changeState(patrol);
        }
    }
    else if (combat && targetSlot >= 0)
    {
        const auto &t = w.state().fighters[size_t(targetSlot)];
        Vec3 to = (t.motor.position - myPos).flat();
        float d = to.length();
        Vec3 dir = to.normalized();
        Weapon wpn = f.arsenal.current;
        float lo = wpn == Weapon::Sniper ? 25.f : wpn == Weapon::Rocket ? 12.f : 6.f;
        float hi = wpn == Weapon::Sniper ? 60.f : wpn == Weapon::Rocket ? 28.f : 22.f;
        strafeTimer -= kTickDt;
        if (strafeTimer <= 0)
        {
            strafeSign = rng.below(2) ? 1 : -1;
            strafeTimer = rng.range(.5f, 1.4f);
        }
        Vec3 side = Vec3{-dir.z, 0, dir.x} * float(strafeSign);
        // Turn back before walking off ledges or into walls.
        Vec3 probe = myPos + side * 2.5f + Vec3{0, 1, 0};
        if (!w.physics().lineOfSight(myPos + Vec3{0, 1, 0}, probe) ||
            !w.physics().raycast(probe, probe - Vec3{0, 4, 0}).hit)
        {
            strafeSign = -strafeSign;
            side = -side;
        }
        move = side + (d > hi ? dir : d < lo ? -dir : Vec3{});
        dodgeTimer -= kTickDt;
        if (profile.reactionTime < .5f && dodgeTimer <= 0)
        {
            c.jump = rng.below(3) == 0;
            dodgeTimer = rng.range(1.2f, 3.f);
        }
    }

    // A dodge or an escape jump must not override a planned pad route.
    if (f.motor.canRedirect)
    {
        c.jump = false;
    }

    // ----- weapon system (WeaponSystem::TakeAimAndShoot) -----------------
    bool aiming = false;
    if (!hauling && !interact && targetSlot >= 0 && targetInFov() && targetAlive() &&
        memory.timeVisible(targetSlot, now) >= profile.reactionTime)
    {
        const auto &t = w.state().fighters[size_t(targetSlot)];
        float d = distance(t.motor.position, myPos);
        Weapon best = chooseWeapon(d);
        if (best != f.arsenal.current && f.arsenal.has(best))
        {
            c.select = int8_t(best);
        }
        noiseTimer -= kTickDt;
        if (noiseTimer <= 0)
        {
            float a = profile.aimAccuracy;
            aimNoiseTarget = {rng.range(-a, a), rng.range(-a, a) * .7f, rng.range(-a, a)};
            noiseTimer = .3f;
        }
        aimNoise = lerp(aimNoise, aimNoiseTarget, .1f);
        Vec3 aimAt = t.chest() + aimNoise;
        if (f.arsenal.current == Weapon::Rocket)
        {
            // Lead the target and aim at the feet for splash damage.
            float flight = d / rocket::speed;
            aimAt = t.motor.position + t.motor.velocity.flat() * flight + Vec3{0, .4f, 0} + aimNoise;
        }
        Vec3 to = aimAt - f.eye();
        desiredYaw = yawTowards(to);
        desiredPitch = pitchTowards(to);
        aiming = true;
        float yawError = std::abs(wrapAngle(desiredYaw - viewYaw));
        float pitchError = std::abs(desiredPitch - viewPitch);
        c.fire = yawError < profile.fireCone + .4f / std::max(d, 1.f) && pitchError < .15f && f.arsenal.ready() &&
                 c.select < 0;
        c.aim = f.arsenal.current == Weapon::Sniper && d > 25;
    }
    else if (targetSlot >= 0 && memory.recentlySensed(targetSlot, now) && !follower.active())
    {
        // Turn towards what was heard (TargetingSystem::Update called lookAt).
        desiredYaw = yawTowards(memory.record(targetSlot).lastPosition - myPos);
    }
    if (f.arsenal.loaded() == 0 || (!aiming && f.arsenal.loaded() < spec(f.arsenal.current).magazine / 3))
    {
        c.reload = true;
    }

    if (interact)
    {
        c.use = true;
        c.fire = c.jump = false;
        move = {};
    }

    // Smooth turning with a speed that depends on difficulty.
    float maxTurn = profile.turnSpeed * kTickDt * (aiming ? 1.f : 1.6f);
    viewYaw = wrapAngle(viewYaw + std::clamp(wrapAngle(desiredYaw - viewYaw), -maxTurn, maxTurn));
    viewPitch += std::clamp(desiredPitch - viewPitch, -maxTurn, maxTurn);
    c.yaw = viewYaw;
    c.pitch = viewPitch;

    // Express the world-space move relative to where the bot is looking.
    if (move.lengthSq() > 1e-4f)
    {
        move = move.normalized();
        float fwd = move.dot(forwardFrom(viewYaw)), side = move.dot(rightFrom(viewYaw));
        c.forward = int8_t(fwd > .38f ? 1 : fwd < -.38f ? -1 : 0);
        c.strafe = int8_t(side > .38f ? 1 : side < -.38f ? -1 : 0);
    }
    return c;
}

// ---------------------------------------------------------------- director --
BotDirector::BotDirector(const MapData &map, Difficulty difficulty) : graph(map), difficulty(difficulty)
{
}

void BotDirector::add(int slot)
{
    bots[slot] = std::make_unique<Bot>(slot, difficulty, graph, 7919u * uint32_t(slot + 1));
}
void BotDirector::remove(int slot)
{
    bots.erase(slot);
}
void BotDirector::observe(const World &world, const std::vector<GameEvent> &events)
{
    for (const auto &e : events)
    {
        for (auto &[slot, bot] : bots)
        {
            bot->onEvent(world, e);
        }
    }
}
void BotDirector::drive(World &world)
{
    for (auto &[slot, bot] : bots)
    {
        world.submit(slot, bot->think(world));
    }
}
const Bot *BotDirector::bot(int slot) const
{
    auto it = bots.find(slot);
    return it == bots.end() ? nullptr : it->second.get();
}
} // namespace lb::ai
