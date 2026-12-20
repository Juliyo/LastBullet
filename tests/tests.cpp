// Headless tests for the simulation, the AI and the network protocol.
// Run from the repository root (they read assets/maps/landing.json).
#include "game/session.hpp"
#include <bit>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <thread>

using namespace lb;

namespace
{
int failures = 0;
#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);                              \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

std::shared_ptr<const MapData> landing()
{
    static auto map = std::make_shared<const MapData>(MapData::load(findAssets() / "maps/landing.json"));
    return map;
}

void fuzzyMatchesOriginalRules()
{
    // Recreates the assault rifle rule block from Enemy_Bot::crearFuzzyRules.
    ai::FuzzyModule fm;
    auto &dist = fm.createVariable("Dist");
    auto close = dist.addLeftShoulderSet("Close", 0, 15, 25);
    auto medium = dist.addTriangularSet("Medium", 15, 25, 30);
    auto far = dist.addRightShoulderSet("Far", 25, 30, 8000);
    auto &ammo = fm.createVariable("Ammo");
    auto low = ammo.addLeftShoulderSet("Low", 0, 30, 45);
    auto okay = ammo.addTriangularSet("Okay", 30, 45, 70);
    auto loads = ammo.addRightShoulderSet("Loads", 45, 70, 150);
    auto &out = fm.createVariable("Desirability");
    auto bad = out.addLeftShoulderSet("Undesirable", 0, 25, 50);
    auto good = out.addTriangularSet("Desirable", 25, 50, 75);
    auto great = out.addRightShoulderSet("VeryDesirable", 50, 75, 100);
    fm.addRule(ai::FzAND(close, low), good);
    fm.addRule(ai::FzAND(close, okay), great);
    fm.addRule(ai::FzAND(close, loads), great);
    fm.addRule(ai::FzAND(medium, low), bad);
    fm.addRule(ai::FzAND(medium, okay), good);
    fm.addRule(ai::FzAND(medium, loads), good);
    fm.addRule(ai::FzAND(far, ai::FzOR(low, okay, loads)), bad);

    fm.fuzzify("Dist", 5);
    fm.fuzzify("Ammo", 120);
    double near = fm.defuzzify("Desirability");
    fm.fuzzify("Dist", 200);
    double distant = fm.defuzzify("Desirability");
    CHECK(near > 75);    // max-average of "very desirable" is 87.5
    CHECK(distant < 20); // "undesirable" alone is 12.5
    CHECK(std::abs(near - 87.5) < 1e-6);
    fm.fuzzify("Dist", 20); // half close, half medium
    double mid = fm.defuzzify("Desirability", ai::FuzzyModule::Method::Centroid);
    CHECK(mid > 40 && mid < 90);
    CHECK(std::abs(ai::FzVery(close).dom() - close.dom() * close.dom()) < 1e-9);
}

void mapIsTheOriginal()
{
    auto map = landing();
    CHECK(map->props.size() == 162);
    CHECK(map->spawns.size() == 7);
    CHECK(map->nav.size() == 87);
    CHECK(map->lights.size() == 22);
    int counts[4] = {};
    for (const auto &p : map->pickups)
    {
        counts[int(p.kind)]++;
    }
    CHECK(counts[int(PickupKind::Health)] == 4);
    CHECK(counts[int(PickupKind::Assault)] == 3);
    CHECK(counts[int(PickupKind::Sniper)] == 2);
    CHECK(counts[int(PickupKind::Rocket)] == 1);
    // Unity's Z axis is flipped: the arena lies on negative Z.
    CHECK(map->bounds.max.z <= 5 && map->bounds.min.z < -90);
    // Sight lines through two cracked walls and three gaps in the decking.
    PhysicsWorld physics(*map);
    CHECK(physics.raycast({38, 7, -12}, {38, 7, -3}).hit);
    CHECK(physics.raycast({19, 6, -57}, {19, 6, -46}).hit);
    CHECK(physics.raycast({42.28f, 4, -63}, {42.28f, -5, -63}).hit);
    CHECK(physics.raycast({64, 4, -44.64f}, {64, -1, -44.64f}).hit);
    CHECK(physics.raycast({12, 7, -68.70f}, {12, -1, -68.70f}).hit);
}

void everySpawnHasFloor()
{
    auto map = landing();
    PhysicsWorld physics(*map);
    for (const auto &s : map->spawns)
    {
        MotorState m;
        m.position = s.position + Vec3{0, .5f, 0};
        for (int i = 0; i < 120; i++)
        {
            physics.move(m, {}, kTickDt);
        }
        CHECK(m.grounded);
        CHECK(std::abs(m.position.y - s.position.y) < 3);
    }
}

void movementIsDeterministicAndBlocked()
{
    auto map = landing();
    PhysicsWorld physics(*map);
    Fighter a, b;
    a.active = b.active = true;
    a.motor.position = b.motor.position = map->spawns[0].position;
    Random rng(5);
    std::vector<Command> commands(400);
    for (size_t i = 0; i < commands.size(); i++)
    {
        auto &c = commands[i];
        c.sequence = uint32_t(i + 1);
        c.yaw = rng.range(-3, 3);
        c.forward = int8_t(rng.below(3) - 1);
        c.strafe = int8_t(rng.below(3) - 1);
        c.jump = rng.below(30) == 0;
    }
    for (const auto &c : commands)
    {
        World::simulateMovement(physics, a, c);
    }
    for (const auto &c : commands)
    {
        World::simulateMovement(physics, b, c);
    }
    CHECK(a.motor.position == b.motor.position);
    // Running into the map for 10 seconds never leaves the arena.
    Fighter runner;
    runner.motor.position = map->spawns[3].position;
    for (int i = 0; i < 600; i++)
    {
        Command c;
        c.yaw = 1.2f;
        c.forward = 1;
        World::simulateMovement(physics, runner, c);
    }
    CHECK(map->bounds.contains(runner.motor.position + Vec3{0, 1, 0}));
}

void navigationReachesEveryPickup()
{
    auto map = landing();
    PhysicsWorld physics(*map);
    ai::NavGraph graph(*map);
    int start = graph.closestNode(physics, map->spawns[0].position);
    auto costs = graph.costsFrom(start);
    for (const auto &p : map->pickups)
    {
        CHECK(costs[size_t(p.node)] < 1e20f);
    }
    auto route = graph.search(start, map->pickups[0].node);
    CHECK(!route.empty());
}

void replanAfterKnockback()
{
    auto map = landing();
    PhysicsWorld physics(*map);
    ai::NavGraph graph(*map);
    ai::PathPlanner planner(graph, physics);
    // Opposite sides of the loading bay, window, connector and CT walls.
    // The pilot used to keep jumping into the wall until the escape timer.
    auto checkDetour = [&](Vec3 feet, Vec3 target) {
        ai::PathFollower follower;
        follower.set({target});
        MotorState motor{feet, {}, true};
        for (int i = 0; i < kTickRate / 2 && !follower.finished(); ++i)
        {
            follower.steer(physics, motor);
            CHECK(!follower.wantsJump());
        }
        CHECK(follower.finished());
        auto detour = planner.toPosition(feet, target);
        CHECK(detour && detour->size() >= 2 && distance(detour->front(), target) > 2.f);
    };
    checkDetour({55.1f, -.78f, -81.4f}, {55.1f, 4.9f, -86.3f});
    checkDetour({29.2f, 3.67f, -58.4f}, {33.8f, 3.7f, -47.2f});
    checkDetour({51.1f, 3.65f, -54.9f}, {51, 4, -31});
    checkDetour({18.8f, 3.71f, -71.5f}, {27, 5, -74});
}

void weaponsAndRockets()
{
    auto map = landing();
    World world(map, {.fragLimit = 5, .countdown = 0});
    int a = world.join("Alpha", false), b = world.join("Bravo", false);
    CHECK(a == 0 && b == 1);
    world.step(); // leaves the countdown
    auto &s = world.state();
    // Put both on the first spawn facing each other.
    float yaw = s.fighters[size_t(a)].yaw;
    s.fighters[size_t(b)].motor = s.fighters[size_t(a)].motor;
    s.fighters[size_t(b)].motor.position += forwardFrom(yaw) * 6;
    s.fighters[size_t(a)].protection = s.fighters[size_t(b)].protection = 0;
    s.fighters[size_t(a)].arsenal.give(Weapon::Rocket);
    Command c;
    c.yaw = yaw;
    c.pitch = -.12f;
    c.select = int8_t(Weapon::Rocket);
    world.submit(a, c);
    world.step();
    c.select = -1;
    c.fire = true;
    for (int i = 0; i < 30; i++)
    {
        c.sequence++;
        world.submit(a, c);
        world.step();
    }
    bool exploded = false, hurt = false;
    for (const auto &e : world.takeEvents())
    {
        exploded |= e.type == EventType::Explosion;
        hurt |= e.type == EventType::Hit && e.target == b;
    }
    CHECK(exploded);
    CHECK(hurt);
    CHECK(s.fighters[size_t(b)].health < 100);
    CHECK(s.fighters[size_t(a)].arsenal.clip[size_t(Weapon::Rocket)] < 5);
}

// Lag compensation: a sniper shot aimed at where a running target was drawn a
// few ticks ago lands, and the same shot without that moment misses. Tried
// from spawns and headings until nothing stands between the two.
// Every gun hurts at any distance: full damage up to its range, less after.
void rangeFalloff()
{
    for (int i = 0; i < kWeaponCount; i++)
    {
        const auto &s = spec(Weapon(i));
        if (Weapon(i) == Weapon::Rocket)
        {
            continue;
        }
        CHECK(falloff(s, 1) == 1.f);
        CHECK(falloff(s, 300) > .1f);
        CHECK(falloff(s, 900) == falloff(s, 300) || falloff(s, 900) > .1f);
        CHECK(falloff(s, 60) >= falloff(s, 120));
        CHECK(kShotReach > 250);
    }
    CHECK(falloff(spec(Weapon::Smg), spec(Weapon::Smg).range) == 1.f);
}

void lagCompensation()
{
    auto map = landing();
    // 1 hit, 0 miss, -1 something in the way.
    auto shoot = [&](bool compensated, size_t spawn, float turn) {
        World world(map, {.fragLimit = 5, .countdown = 0});
        const int a = world.join("Alpha", false), b = world.join("Bravo", false);
        world.step();
        auto &s = world.state();
        s.fighters[size_t(a)].motor.position = map->spawns[spawn].position;
        const float yaw = turn;
        s.fighters[size_t(b)].motor = s.fighters[size_t(a)].motor;
        s.fighters[size_t(b)].motor.position += forwardFrom(yaw) * 14;
        s.fighters[size_t(a)].protection = s.fighters[size_t(b)].protection = 0;
        s.fighters[size_t(a)].arsenal.give(Weapon::Sniper);
        Command shooter, runner;
        shooter.yaw = yaw;
        shooter.aim = true;
        shooter.select = int8_t(Weapon::Sniper);
        runner.yaw = yaw + kPi; // facing the shooter, running across its view
        runner.strafe = 1;
        std::vector<Vec3> drawn;
        for (int i = 0; i < 40; i++)
        {
            shooter.sequence++;
            runner.sequence++;
            world.submit(a, shooter);
            world.submit(b, runner);
            world.step();
            shooter.select = -1;
            drawn.push_back(s.fighters[size_t(b)].chest());
        }
        // What the shooter had on screen: six ticks ago, half way to the next.
        const Vec3 seen = lerp(drawn[drawn.size() - 7], drawn[drawn.size() - 6], .5f);
        const Vec3 eye = s.fighters[size_t(a)].eye();
        if (distance(drawn.back(), drawn[drawn.size() - 8]) < 1.2f || !world.physics().lineOfSight(eye, seen) ||
            !world.physics().lineOfSight(eye, drawn.back()) || s.fighters[size_t(a)].motor.position.y < -5)
        {
            return -1;
        }
        shooter.yaw = yawTowards(seen - eye);
        shooter.pitch = pitchTowards(seen - eye);
        shooter.fire = true;
        shooter.seen = compensated ? uint32_t(std::lround((double(s.tick) - 6.5) * 4)) : 0u;
        shooter.sequence++;
        runner.sequence++;
        world.submit(a, shooter);
        world.submit(b, runner);
        world.step();
        int hit = 0;
        for (const auto &e : world.takeEvents())
        {
            hit |= e.type == EventType::Hit && e.target == b;
        }
        return hit;
    };
    int tried = 0;
    for (size_t spawn = 0; spawn < map->spawns.size() && tried < 4; spawn++)
    {
        for (float turn = 0; turn < 2 * kPi && tried < 4; turn += kPi / 4)
        {
            const int with = shoot(true, spawn, turn);
            if (with < 0)
            {
                continue;
            }
            tried++;
            CHECK(with == 1);
            CHECK(shoot(false, spawn, turn) == 0);
        }
    }
    CHECK(tried == 4);
}

// Bots must keep moving: over 6 minutes per difficulty, no bot may stay within
// 2.5 m for 6 s unless it was fighting (standing to shoot is fine).
void botsDoNotGetStuck(std::shared_ptr<const MapData> map)
{
    bool vertical = map->arena == Arena::Vertice;
    const int window = kTickRate * (vertical ? 2 : 6);
    std::vector<std::pair<Vec3, std::string>> stuck;
    int duels = 0;
    for (int difficulty = 0; difficulty < 4; difficulty++)
    {
        GameSettings settings;
        settings.bots = 7;
        settings.fragLimit = 999;
        settings.difficulty = ai::Difficulty(difficulty);
        HostSession session(map, settings, "", false);
        std::array<std::vector<Vec3>, kMaxPlayers> trail;
        std::array<bool, kMaxPlayers> flagged{};
        std::array<int, kMaxPlayers> lastFight;
        lastFight.fill(-window);
        for (int t = 0; t < kTickRate * 60 * 6; t++)
        {
            session.tick({});
            session.takeEvents();
            for (int i = 0; i < kMaxPlayers; i++)
            {
                const auto &f = session.state().fighters[size_t(i)];
                auto &tr = trail[size_t(i)];
                if (!f.alive() || session.state().match.phase != Phase::Playing)
                {
                    tr.clear();
                    flagged[size_t(i)] = false;
                    continue;
                }
                std::string state = session.debugState(i);
                if (state.rfind("Disparar", 0) == 0)
                {
                    lastFight[size_t(i)] = t;
                }
                tr.push_back(f.motor.position);
                if (tr.size() < size_t(window))
                {
                    continue;
                }
                float spread = 0;
                for (size_t k = tr.size() - window; k < tr.size(); k++)
                {
                    spread = std::max(spread, (tr[k] - f.motor.position).flat().length());
                }
                bool idle = spread < (vertical ? 1.5f : 2.5f);
                if (idle && !flagged[size_t(i)])
                {
                    if (t - lastFight[size_t(i)] < window)
                    {
                        duels++;
                    }
                    else
                    {
                        stuck.push_back({f.motor.position, state + (f.motor.grounded ? "" : " (aire)")});
                    }
                }
                flagged[size_t(i)] = idle ? true : (spread > 3 ? false : flagged[size_t(i)]);
            }
        }
    }
    std::printf("stuck: %zu, standing duels: %d\n", stuck.size(), duels);
    for (const auto &[p, state] : stuck)
    {
        std::printf("  (%.1f, %.1f, %.1f) %s\n", p.x, p.y, p.z, state.c_str());
    }
    CHECK(stuck.empty());
}

void botsPlayAWholeMatch()
{
    auto map = landing();
    for (int difficulty = 0; difficulty < 4; difficulty += 3)
    {
        GameSettings settings;
        settings.bots = 6;
        settings.fragLimit = 8;
        settings.difficulty = ai::Difficulty(difficulty);
        HostSession session(map, settings, "", false);
        int kills = 0, pickups = 0, winner = -1;
        std::array<float, kMaxPlayers> travelled{};
        std::array<Vec3, kMaxPlayers> last{};
        for (int t = 0; t < kTickRate * 60 * 6 && winner < 0; t++)
        {
            session.tick({});
            for (const auto &e : session.takeEvents())
            {
                kills += e.type == EventType::Kill;
                pickups += e.type == EventType::Pickup;
            }
            for (int i = 0; i < kMaxPlayers; i++)
            {
                const auto &f = session.state().fighters[size_t(i)];
                if (f.alive())
                {
                    float d = distance(last[size_t(i)], f.motor.position);
                    travelled[size_t(i)] += d < 2 ? d : 0;
                    last[size_t(i)] = f.motor.position;
                }
            }
            winner = session.state().match.winner;
        }
        std::printf("difficulty %d: %d kills, %d pickups, winner %d, travelled", difficulty, kills, pickups, winner);
        for (int i = 0; i < 6; i++)
        {
            std::printf(" %.0f", travelled[size_t(i)]);
            CHECK(travelled[size_t(i)] > 150); // bots roam instead of standing still
        }
        std::printf("\n");
        CHECK(kills >= 8);
        CHECK(pickups > 3);
        CHECK(winner >= 0);
    }
}

bool validStage(const Fighter &f)
{
    Weapon w = progressionWeapon(f.kills);
    return !f.alive() || (f.arsenal.current == w && f.arsenal.owned == (1u << unsigned(w)));
}

void arsenalProgression()
{
    auto map = landing();
    World world(map, {.fragLimit = 99, .countdown = 0, .respawnDelay = 0, .mode = GameMode::Arsenal});
    world.join("Alpha", false);
    world.join("Bravo", false);
    world.step();
    auto &s = world.state();
    auto &a = s.fighters[0], &b = s.fighters[1];
    CHECK(a.arsenal.current == Weapon::Pistol && validStage(a));

    // Force a fall credited to the other player. Death and rebirth use
    // different code paths from a live stage change.
    auto fall = [&](Fighter &victim, int credit) {
        victim.lastAttacker = int8_t(credit);
        victim.lastAttackTime = 0;
        victim.motor.position.y = -10000;
        world.step();
        CHECK(!victim.alive());
        world.step();
        CHECK(victim.alive());
    };
    fall(b, 0);
    CHECK(a.kills == 1 && validStage(a));
    CHECK(!a.arsenal.select(Weapon::Pistol));
    fall(a, 1);
    CHECK(a.kills == 1 && a.arsenal.current == Weapon::Assault && validStage(a));
    CHECK(b.kills == 1 && validStage(b));

    // A different pad always refills the current stage without unlocking it.
    bool resupplied = false;
    for (size_t i = 0; i < map->pickups.size(); ++i)
    {
        const auto &spot = map->pickups[i];
        if (spot.kind == PickupKind::Health || spot.kind == PickupKind::Assault)
        {
            continue;
        }
        a.motor.position = spot.position - Vec3{0, 1, 0};
        a.arsenal.consume();
        world.step();
        resupplied = !s.pickups[i].available() && validStage(a) && a.arsenal.full(Weapon::Assault);
        break;
    }
    CHECK(resupplied);
    fall(b, 0);
    CHECK(a.arsenal.current == Weapon::Sniper && validStage(a));
    fall(b, 0);
    CHECK(a.arsenal.current == Weapon::Rocket && validStage(a));

    auto bytes = net::encodeSnapshot(s);
    net::Reader reader(bytes);
    reader.u8();
    WorldState copy;
    CHECK(net::decodeSnapshot(reader, *map, copy));
    CHECK(copy.match.mode == GameMode::Arsenal && copy.match.fragLimit == 99);
    CHECK(copy.fighters[0].arsenal.current == Weapon::Rocket && validStage(copy.fighters[0]));
    fall(b, 0);
    CHECK(a.arsenal.current == Weapon::Pistol && validStage(a));
    fall(a, -1);
    CHECK(a.kills == 3 && a.arsenal.current == Weapon::Rocket && validStage(a));

    GameSettings settings{.bots = 6, .fragLimit = 6, .mode = GameMode::Arsenal};
    HostSession server(map, settings, "", false);
    int seen = 0;
    for (int tick = 0; tick < kTickRate * 240 && server.state().match.winner < 0; ++tick)
    {
        server.tick({});
        server.takeEvents();
        for (const auto &f : server.state().fighters)
        {
            CHECK(validStage(f));
            if (f.alive())
            {
                seen |= 1 << unsigned(f.arsenal.current);
            }
        }
    }
    CHECK(seen == (1 << kStages) - 1);
    CHECK(server.state().match.winner >= 0);
}

// Núcleo: every way the core changes hands, the heat and the blast.
void coreRules()
{
    for (auto arena : {Arena::Landing, Arena::Vertice})
    {
        auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), arena));
        World world(map, {.fragLimit = 20, .countdown = 0, .respawnDelay = 0, .mode = GameMode::Core});
        for (const auto &site : map->coreSites)
        {
            auto hit = world.physics().raycast(site.position + Vec3{0, 1, 0}, site.position - Vec3{0, 1, 0});
            CHECK(hit.hit && std::abs(hit.point.y - site.position.y) < .1f && hit.normal.y > .95f);
            CHECK(world.physics().capsuleClear(site.position + Vec3{0, .05f, 0}, site.position + Vec3{0, .3f, 0}));
        }
        for (const char *name : {"Alpha", "Bravo", "Charlie"})
        {
            world.join(name, false);
        }
        auto &s = world.state();
        auto &c = s.match.core;
        auto &a = s.fighters[0], &b = s.fighters[1];
        auto run = [&](int ticks) {
            for (int i = 0; i < ticks; i++)
            {
                world.step();
            }
        };
        auto put = [&](Fighter &f, Vec3 at) {
            f.motor = {};
            f.motor.position = at + Vec3{0, .02f, 0};
            f.motor.grounded = true;
        };
        auto saw = [&](CoreEvent what) {
            bool found = false;
            for (const auto &e : world.takeEvents())
            {
                found |= e.type == EventType::Core && e.detail == uint8_t(what);
            }
            return found;
        };
        auto fall = [&](Fighter &victim, int credit) {
            victim.lastAttacker = int8_t(credit);
            victim.lastAttackTime = 1e6f;
            victim.motor.position.y = -10000;
            world.step();
        };
        world.step(); // leaves the countdown
        CHECK(s.match.goal() == 100 && c.status == CoreStatus::Charging);
        for (int i = 0; i < 3; i++)
        {
            put(s.fighters[size_t(i)], map->coreSites[size_t((c.site + 1 + i) % kCoreSites)].position);
        }
        run(core::ignition);
        CHECK(c.status == CoreStatus::Docked && saw(CoreEvent::Ready));

        // Two seconds alone with it: two points and two seconds of heat.
        put(a, c.position);
        a.protection = 1;
        world.step();
        CHECK(c.carrier == 0 && a.protection == 0 && saw(CoreEvent::Taken));
        run(2 * kTickRate);
        CHECK(a.points == 2 && c.heat == 2 * kTickRate);

        // A kill with the core scores, cools and repairs.
        c.heat = uint16_t(core::cooling + 60);
        a.health = 40;
        int before = a.points;
        fall(b, 0);
        CHECK(a.kills == 1 && a.points >= before + core::carrierPoints && c.heat <= 61);
        CHECK(a.health == 40 + core::carrierRepair);
        world.step(); // Bravo is back

        // The state survives the wire, and impossible carriers do not.
        auto bytes = net::encodeSnapshot(s);
        WorldState copy;
        net::Reader reader(bytes);
        reader.u8();
        CHECK(net::decodeSnapshot(reader, *map, copy));
        CHECK(copy.match.carrying(0) && copy.match.core.heat == c.heat && copy.fighters[0].points == a.points);
        auto forged = s;
        forged.match.core.carrier = 7;
        bytes = net::encodeSnapshot(forged);
        net::Reader bad(bytes);
        bad.u8();
        CHECK(!net::decodeSnapshot(bad, *map, copy));

        // Falling off the station returns the core to a different site.
        int site = c.site;
        fall(a, 1);
        CHECK(b.points == core::stealPoints && c.carrier < 0);
        CHECK(c.status == CoreStatus::Charging && c.site != site);

        // Leaving the match drops it on the spot, and it moves on by itself.
        run(core::ignition + 1);
        put(b, map->coreSites[size_t(c.site)].position);
        run(2);
        CHECK(c.carrier == 1);
        world.leave(1);
        CHECK(c.status == CoreStatus::Loose && c.carrier < 0);
        put(a, map->coreSites[size_t((c.site + 1) % kCoreSites)].position);
        put(s.fighters[2], map->coreSites[size_t((c.site + 2) % kCoreSites)].position);
        run(core::looseTime);
        CHECK(c.status == CoreStatus::Charging);

        // Overheating takes the carrier and a pilot next to them.
        run(core::ignition);
        put(a, c.position);
        world.step();
        CHECK(c.carrier == 0);
        auto &near = s.fighters[2];
        put(near, a.motor.position + Vec3{1.5f, 0, 0});
        near.protection = 0;
        near.health = 100;
        c.heat = core::overheat - 1;
        before = a.points;
        int deaths = a.deaths, nearDeaths = near.deaths;
        world.takeEvents();
        world.step();
        CHECK(saw(CoreEvent::Detonated));
        CHECK(a.deaths == deaths + 1 && near.deaths == nearDeaths + 1);
        CHECK(a.points >= before + core::carrierPoints && c.status == CoreStatus::Charging);

        // Reaching the goal ends the round, and the next one starts clean.
        run(core::ignition + 2);
        put(a, c.position);
        a.points = int16_t(s.match.goal() - 1);
        run(kTickRate + 2);
        CHECK(s.match.phase == Phase::Intermission && s.match.winner == 0 && a.points == s.match.goal());
        run(kTickRate * 9);
        CHECK(s.match.round == 2 && a.points == 0 && c.carrier < 0);
    }
}

// Bots have to fetch it, fight over it and finish rounds on both maps.
void coreMatches()
{
    for (auto arena : {Arena::Landing, Arena::Vertice})
    {
        auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), arena));
        for (int difficulty : {0, 1, 2, 3})
        {
            GameSettings settings;
            settings.bots = difficulty % 2 ? 4 : 7;
            settings.difficulty = ai::Difficulty(difficulty);
            settings.mode = GameMode::Core;
            HostSession session(map, settings, "", false);
            int taken = 0, stolen = 0, blasts = 0, kills = 0, carried = 0, t = 0, carriers = 0, falls = 0;
            const auto &m = session.state().match;
            for (; t < kTickRate * 60 * 12 && m.winner < 0; t++)
            {
                session.tick({});
                carried += m.core.carrier >= 0;
                for (const auto &e : session.takeEvents())
                {
                    kills += e.type == EventType::Kill;
                    falls += e.type == EventType::Kill && e.a.y < -20;
                    if (e.type == EventType::Core)
                    {
                        taken += e.detail == uint8_t(CoreEvent::Taken);
                        stolen += e.detail == uint8_t(CoreEvent::Dropped) && e.target >= 0;
                        blasts += e.detail == uint8_t(CoreEvent::Detonated);
                        carriers |= e.actor >= 0 ? 1 << e.actor : 0;
                    }
                }
            }
            std::printf("core %s difficulty %d: %d s, %d taken, %d stolen, %d blasts, %d kills, %d falls, "
                        "carried %d%%, points",
                        map->name.c_str(), difficulty, t / kTickRate, taken, stolen, blasts, kills, falls,
                        carried * 100 / std::max(1, t));
            for (int i = 0; i < 7; i++)
            {
                std::printf(" %d", session.state().fighters[size_t(i)].points);
            }
            std::printf("\n");
            CHECK(m.winner >= 0);
            CHECK(taken >= 5 && stolen > 2 && std::popcount(unsigned(carriers)) >= 3); // a quick win takes few
            CHECK(falls * 4 <= kills);
        }
    }
}

void protocolRoundTrip()
{
    auto map = landing();
    World world(map, {.countdown = 0});
    world.join("Alpha", false);
    world.join("Bot", true);
    for (int i = 0; i < 5; i++)
    {
        world.step();
    }
    world.state().fighters[1].portalTurn = true;
    auto bytes = net::encodeSnapshot(world.state());
    net::Reader r(bytes);
    CHECK(net::Message(r.u8()) == net::Message::Snapshot);
    WorldState copy;
    CHECK(net::decodeSnapshot(r, *map, copy));
    CHECK(copy.tick == world.state().tick);
    CHECK(copy.match.mode == GameMode::Classic && copy.match.fragLimit == 20);
    CHECK(copy.fighters[0].name == "Alpha");
    CHECK(copy.fighters[1].bot && copy.fighters[1].portalTurn);
    CHECK(copy.fighters[0].motor.position == world.state().fighters[0].motor.position);
    CHECK(bytes.size() < 1200);
    // Corrupt input is rejected.
    bytes.resize(bytes.size() - 3);
    net::Reader bad(bytes);
    bad.u8();
    CHECK(!net::decodeSnapshot(bad, *map, copy));

    Command c;
    c.sequence = 7;
    c.yaw = 1;
    c.fire = c.aim = c.portalTurn = true;
    c.select = 3;
    auto cb = net::encodeCommands({&c, 1});
    net::Reader cr(cb);
    cr.u8();
    auto decoded = net::decodeCommands(cr);
    CHECK(decoded && decoded->size() == 1 && (*decoded)[0].fire && (*decoded)[0].select == 3 &&
          (*decoded)[0].portalTurn);
    net::Endpoint ep;
    CHECK(net::parseEndpoint("192.168.1.5:3000", ep) && ep.port == 3000);
    CHECK(net::parseEndpoint("amigo-pc", ep) && ep.port == net::kDefaultPort);
    CHECK(!net::parseEndpoint("bad host!", ep));
}

void networkLoopback()
{
    net::NetworkSystem network;
    GameSettings settings;
    settings.bots = 2;
    settings.port = 39612;
    HostSession host(landing(), settings, "Host", true);
    RemoteSession guest({"127.0.0.1", 39612}, "Guest");
    bool joined = false;
    float distanceMoved = 0;
    Vec3 start;
    for (int t = 0; t < kTickRate * 8; t++)
    {
        Command forward;
        forward.forward = 1;
        forward.yaw = .5f;
        host.tick({});
        guest.tick(forward);
        if (guest.ready() && !joined)
        {
            joined = true;
            start = guest.state().fighters[size_t(guest.localSlot())].motor.position;
        }
        if (joined)
        {
            distanceMoved = distance(start, guest.state().fighters[size_t(guest.localSlot())].motor.position);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(guest.error().empty());
    CHECK(joined);
    CHECK(host.players() == 2);
    CHECK(distanceMoved > 5);
    // Prediction agrees with the server once the commands are acknowledged.
    for (int t = 0; t < 30; t++)
    {
        host.tick({});
        guest.tick({});
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    int slot = guest.localSlot();
    CHECK(distance(guest.state().fighters[size_t(slot)].motor.position,
                   host.state().fighters[size_t(slot)].motor.position) < .05f);
}
// Plays as a networked client until the round ends; used by
// scripts/test-network.ps1 to check the dedicated server with real peers.
int peer(const char *name, const char *address, GameMode mode, Arena expected)
{
    net::NetworkSystem network;
    net::Endpoint endpoint;
    if (!net::parseEndpoint(address, endpoint))
    {
        std::fprintf(stderr, "bad address %s\n", address);
        return 2;
    }
    RemoteSession session(endpoint, name);
    auto t0 = std::chrono::steady_clock::now();
    // A single transfer of Atraco takes 35 s.
    const auto patience = std::chrono::seconds(mode == GameMode::Heist ? 200 : 50);
    float yaw = 0;
    while (std::chrono::steady_clock::now() - t0 < patience)
    {
        session.pump();
        if (!session.error().empty())
        {
            std::fprintf(stderr, "%s\n", session.error().c_str());
            return 1;
        }
        Command c;
        c.forward = 1;
        c.fire = true;
        c.yaw = yaw += .01f;
        session.tick(c);
        if (session.ready())
        {
            auto &state = session.state();
            if (session.map().arena != expected || state.match.mode != mode ||
                (mode == GameMode::Arsenal && !std::all_of(state.fighters.begin(), state.fighters.end(), validStage)))
            {
                std::fprintf(stderr, "%s: inconsistent mode or inventory\n", name);
                return 1;
            }
        }
        if (session.ready() && session.state().match.phase == Phase::Intermission)
        {
            const auto &s = session.state();
            std::printf("winner %s\n", s.fighters[size_t(s.match.winner)].name.c_str());
            std::printf("%s played as slot %d, ping %d ms\n", name, session.localSlot(), session.ping());
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::microseconds(16667));
    }
    std::fprintf(stderr, "%s: the round did not end\n", name);
    return 1;
}
} // namespace

int main(int argc, char **argv)
{
    if (argc >= 4 && !std::strcmp(argv[1], "--peer"))
    {
        auto mode = GameMode::Classic;
        auto arena = Arena::Landing;
        for (int i = 4; i < argc; ++i)
        {
            if (!std::strcmp(argv[i], "--arsenal"))
            {
                mode = GameMode::Arsenal;
            }
            else if (!std::strcmp(argv[i], "--core"))
            {
                mode = GameMode::Core;
            }
            else if (!std::strcmp(argv[i], "--heist"))
            {
                mode = GameMode::Heist;
            }
            else if (!std::strcmp(argv[i], "--expect-map") && i + 1 < argc && parseArena(argv[i + 1]))
            {
                arena = parseArena(argv[++i]).value();
            }
            else
            {
                return 2;
            }
        }
        return peer(argv[2], argv[3], mode, arena);
    }
    // Run a single test by name while working on it.
    const char *only = argc == 3 && !std::strcmp(argv[1], "--only") ? argv[2] : nullptr;
    std::pair<const char *, std::function<void()>> tests[] = {
        {"fuzzy", fuzzyMatchesOriginalRules},
        {"map", mapIsTheOriginal},
        {"spawns", everySpawnHasFloor},
        {"lag", lagCompensation},
        {"falloff", rangeFalloff},
        {"movement", movementIsDeterministicAndBlocked},
        {"navigation", navigationReachesEveryPickup},
        {"landing-detours", replanAfterKnockback},
        {"weapons", weaponsAndRockets},
        {"arsenal", arsenalProgression},
        {"core-rules", coreRules},
        {"core-matches", coreMatches},
        {"protocol", protocolRoundTrip},
        {"network", networkLoopback},
        {"bots", botsPlayAWholeMatch},
        {"stuck-landing", [] { botsDoNotGetStuck(landing()); }},
        {"stuck-vertice",
         [] { botsDoNotGetStuck(std::make_shared<const MapData>(MapData::loadArena(findAssets(), Arena::Vertice))); }},
    };
    for (auto &[name, test] : tests)
    {
        if (only && !std::strstr(name, only))
        {
            continue;
        }
        auto t0 = std::chrono::steady_clock::now();
        int before = failures;
        try
        {
            test();
        }
        catch (const std::exception &e)
        {
            std::fprintf(stderr, "%s threw: %s\n", name, e.what());
            failures++;
        }
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0);
        std::printf("[%s] %s (%lld ms)\n", failures == before ? " ok " : "FAIL", name, (long long)ms.count());
    }
    return failures ? 1 : 0;
}
