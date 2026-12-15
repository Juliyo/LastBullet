// Distrito and Atraco: the arena itself, every rule of the mode, whole
// matches between bots and a nine-player game over the network.
#include "game/session.hpp"
#include "sim/ragdoll.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <thread>
using namespace lb;

namespace
{
void check(bool ok, const std::string &message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}

void arena(const MapData &map)
{
    PhysicsWorld physics(map);
    ai::NavGraph graph(map);
    check(map.hostsHeist() && map.vaults.size() == 9 && map.stations.size() == 6 && map.panels.size() > 20 &&
              map.spawns.size() == 18,
          "incomplete map");
    int bases[3]{};
    for (auto &s : map.spawns)
    {
        bases[s.base]++;
        MotorState motor{s.position, {}};
        for (int i = 0; i < 12; i++)
        {
            physics.move(motor, {}, kTickDt);
        }
        check(motor.grounded && distance(motor.position, s.position) < .05f, "invalid spawn");
        for (float cost : graph.costsFrom(graph.closestNode(physics, motor.position)))
        {
            check(cost < 1e6f, "unreachable node");
        }
    }
    check(bases[0] == 6 && bases[1] == 6 && bases[2] == 6, "uneven bases");
    for (const auto &spot : map.pickups)
    {
        auto hit = physics.raycast(spot.position + Vec3{0, 3, 0}, spot.position - Vec3{0, .5f, 0});
        check(hit.hit && std::abs(hit.point.y - spot.position.y) < .05f, "invalid pickup");
    }
    for (const auto *list : {&map.vaults, &map.stations})
    {
        for (const auto &m : *list)
        {
            Vec3 d = m.position - m.stand;
            check(std::abs(d.y) < .1f && d.flat().length() < heist::reach - .5f && d.flat().length() > 1.2f,
                  "machine out of reach: " + std::to_string(d.flat().length()));
        }
    }
    int errors = 0;
    for (const auto &t : map.transits)
    {
        for (int i = 0; i < 9; i++)
        {
            Vec3 dir = forwardFrom(float(i) * kPi / 4);
            MotorState motor{t.entrance + Vec3{0, .02f, 0} + dir * (i == 8 ? 0.f : t.radius - .05f), {}};
            check(physics.move(motor, {}, kTickDt).transit >= 0, "missed entrance");
            for (int tick = 0; tick < 150 && !motor.grounded; tick++)
            {
                physics.move(motor, {i == 8 ? Vec3{} : dir, false}, kTickDt);
            }
            if (!motor.grounded || std::abs(motor.position.y - t.exit.y) > .07f ||
                distance(motor.position, t.exit) > 2.6f)
            {
                std::fprintf(stderr, "Pad (%g,%g,%g) side %d lands on (%g,%g,%g), expected (%g,%g,%g)\n", t.entrance.x,
                             t.entrance.y, t.entrance.z, i, motor.position.x, motor.position.y, motor.position.z,
                             t.exit.x, t.exit.y, t.exit.z);
                errors++;
            }
        }
    }
    check(!errors, "failed landings");

    // Every edge of the graph can be walked with the same motor as a pilot.
    int stuck = 0, edges = 0;
    for (int a = 0; a < int(map.nav.size()); a++)
    {
        for (int b : map.nav[size_t(a)].links)
        {
            Vec3 from = map.nav[size_t(a)].position, to = map.nav[size_t(b)].position;
            bool pad = std::any_of(map.transits.begin(), map.transits.end(),
                                   [&](const Transit &t) { return t.from == a || t.from == b; });
            if (pad)
            {
                continue;
            }
            edges++;
            MotorState motor{from, {}};
            float length = (to - from).flat().length();
            int limit = int(length / tuning::runSpeed * kTickRate * 1.5f) + 40;
            int t = 0;
            for (; t < limit && (to - motor.position).flat().length() > .6f; t++)
            {
                physics.move(motor, {(to - motor.position).flat().normalized(), false}, kTickDt);
            }
            for (int fall = 0; fall < 60 && !motor.grounded; fall++)
            {
                physics.move(motor, {}, kTickDt); // drops from the crown
            }
            if (t == limit || std::abs(motor.position.y - to.y) > 1.2f)
            {
                if (stuck++ < 12)
                {
                    std::fprintf(stderr, "Edge (%g,%g,%g) -> (%g,%g,%g) ends at (%g,%g,%g)\n", from.x, from.y, from.z,
                                 to.x, to.y, to.z, motor.position.x, motor.position.y, motor.position.z);
                }
            }
        }
    }
    std::printf("distrito: %d edges walked, %d stuck\n", edges, stuck);
    check(!stuck, "blocked edges");
}

struct Rig
{
    World world;
    std::vector<GameEvent> events;
    std::array<Command, kMaxPlayers> held{};
    uint32_t sequence = 0;

    explicit Rig(std::shared_ptr<const MapData> map, int players = 9)
        : world(map, {.fragLimit = 20, .countdown = 0, .respawnDelay = 3, .mode = GameMode::Heist})
    {
        for (int i = 0; i < players; i++)
        {
            world.join("P" + std::to_string(i), false);
        }
        run(1);
        for (auto &f : state().fighters)
        {
            f.protection = 0;
        }
    }
    WorldState &state()
    {
        return world.state();
    }
    Fighter &pilot(int i)
    {
        return state().fighters[size_t(i)];
    }
    HeistState &heist()
    {
        return state().match.heist;
    }
    void put(int i, Vec3 at)
    {
        pilot(i).motor = {at, {}};
        pilot(i).protection = 0;
    }
    void run(int ticks)
    {
        for (int t = 0; t < ticks; t++)
        {
            sequence++;
            for (int i = 0; i < kMaxPlayers; i++)
            {
                if (pilot(i).active)
                {
                    held[size_t(i)].sequence = sequence;
                    world.submit(i, held[size_t(i)]);
                }
            }
            world.step();
            for (auto &e : world.takeEvents())
            {
                events.push_back(e);
            }
        }
    }
    bool saw(HeistEvent what)
    {
        bool found = std::any_of(events.begin(), events.end(), [&](const GameEvent &e) {
            return e.type == EventType::Heist && e.detail == uint8_t(what);
        });
        events.clear();
        return found;
    }
    const Machine &vault()
    {
        return world.map().vaults[heist().vault];
    }
    const Machine &station(int i)
    {
        return world.map().stations[heist().station[size_t(i)]];
    }
    void shoot(int from, Vec3 at)
    {
        auto &f = pilot(from);
        Vec3 d = (at - f.eye()).normalized();
        held[size_t(from)].yaw = yawTowards(d);
        held[size_t(from)].pitch = pitchTowards(d);
        held[size_t(from)].fire = true;
    }
};

void rules(std::shared_ptr<const MapData> map)
{
    Rig r(map);
    int squads[3]{};
    for (auto &f : r.state().fighters)
    {
        squads[f.squad]++;
    }
    check(squads[0] == 3 && squads[1] == 3 && squads[2] == 3, "uneven squads");
    check(r.pilot(0).squad == r.pilot(1).squad && r.pilot(1).squad == r.pilot(2).squad, "friends were split");
    check(r.world.join("Extra", false) < 0, "tenth player");
    check(r.state().match.goal() == 20000, "goal");
    for (int i = 0; i < 9; i++)
    {
        for (int j = i + 1; j < 9; j++)
        {
            float d = distance(r.pilot(i).motor.position, r.pilot(j).motor.position);
            check(r.state().allied(i, j) ? d < 60 : d > 25, "squads start mixed: " + std::to_string(d));
        }
    }
    r.run(kTickRate + 2);
    check(r.heist().status == LootStatus::Locked && r.saw(HeistEvent::Vault), "vault not announced");

    // Letting go of the key starts over.
    auto &use = r.held[0].use;
    r.put(0, r.vault().stand);
    use = true;
    r.run(heist::vaultTicks - 10);
    check(r.pilot(0).task == Task::Vault && r.pilot(0).taskTicks > 100, "vault does not open");
    use = false;
    r.run(2);
    use = true;
    r.run(20);
    check(r.heist().status == LootStatus::Locked, "progress was kept");
    r.run(heist::vaultTicks + 40);
    use = false;
    check(r.saw(HeistEvent::Opened), "never opened");
    for (int t = 0; t < 120 && r.heist().status != LootStatus::Carried; t++)
    {
        r.run(1);
    }
    check(r.heist().carrier == 0, "loot was not picked up by the pilot next to it");

    // A pass to a team mate on the open plaza.
    const int enemy = 3, mate = 1, third = 2;
    check(r.state().allied(0, mate) && !r.state().allied(0, enemy), "unexpected squads");
    Vec3 here = map->vaults[2].stand;
    r.put(0, here);
    r.run(2);
    r.held[0].fire = true;
    r.held[0].pitch = .2f;
    r.run(1);
    check(r.heist().status == LootStatus::Loose && r.saw(HeistEvent::Thrown), "cannot throw");
    check(r.heist().velocity.length() > 15, "weak throw");
    r.held[0].fire = false;
    r.run(10);
    check(distance(r.heist().position, here) > 2.5f, "loot does not fly");
    r.run(70);
    if (r.heist().status == LootStatus::Loose)
    {
        r.put(0, here);
        r.put(mate, r.heist().position - Vec3{0, .4f, 0});
        r.run(2);
    }
    check(r.heist().carrier == mate, "team mate cannot catch the loot");
    r.events.clear();

    // Shots cross the own squad and nobody can shoot with the loot in hand.
    r.put(0, map->spawns[0].position);
    r.put(mate, here);
    r.run(2);
    float range = 0;
    Vec3 left = r.pilot(mate).chest() + Vec3{1.5f, 0, 0};
    check(hitCapsule(r.state(), left, {-1, 0, 0}, 5, third, range) < 0, "shots stop at the own squad");
    check(hitCapsule(r.state(), left, {-1, 0, 0}, 5, enemy, range) == mate, "shots miss the enemy");

    // Killing the carrier drops the loot, pays the attacker's squad and opens
    // a window to revive.
    auto execute = [&](int killer, int victim) {
        Vec3 at = r.pilot(victim).motor.position;
        for (auto &cd : r.held)
        {
            cd.fire = false;
        }
        r.pilot(victim).health = 1;
        r.pilot(victim).protection = 0;
        for (float side : {1.f, -1.f, 0.f})
        {
            Vec3 stand = side == 0 ? at + Vec3{0, 0, 3} : at + Vec3{3 * side, 0, 0};
            r.put(killer, stand + Vec3{0, .1f, 0});
            for (int t = 0; t < 40 && r.pilot(victim).alive(); t++)
            {
                r.shoot(killer, r.pilot(victim).chest());
                r.run(1);
            }
        }
        r.held[size_t(killer)].fire = false;
        check(!r.pilot(victim).alive(), "target survived");
    };
    execute(enemy, mate);
    check(r.saw(HeistEvent::Dropped) && r.heist().status != LootStatus::Waiting, "loot vanished");
    check(r.heist().cash[1] == heist::killValue && r.heist().cash[0] == 0, "wrong reward");
    check(r.pilot(mate).respawn > heist::respawn - 1, "wrong respawn");
    // Put the loot away: a pilot with both hands busy cannot help anybody.
    r.heist().status = LootStatus::Waiting;
    r.heist().carrier = -1;
    r.heist().timer = 6000;
    r.put(enemy, map->spawns[7].position);
    r.put(0, r.pilot(mate).motor.position + Vec3{.8f, 0, 0});
    r.held[0].use = true;
    r.run(20);
    check(r.pilot(0).task == Task::Revive && r.pilot(0).patient == mate, "cannot start reviving");
    r.run(heist::reviveTicks);
    r.held[0].use = false;
    check(r.pilot(mate).alive() && r.pilot(mate).health <= heist::reviveHealth && r.saw(HeistEvent::Revived),
          "not revived");

    // Delivery: contact with an open station is enough.
    for (int i = 0; i < 9; i++)
    {
        r.put(i, map->spawns[size_t(i * 2)].position);
    }
    r.heist() = {.status = LootStatus::Loose,
                 .vault = r.heist().vault,
                 .station = r.heist().station,
                 .timer = 600,
                 .position = r.pilot(0).motor.position + Vec3{0, 1, 0},
                 .velocity = {},
                 .cash = r.heist().cash};
    r.run(3);
    check(r.heist().carrier >= 0 && r.state().allied(0, r.heist().carrier) + (r.heist().carrier == 0), "no pickup");
    const int runner = r.heist().carrier;
    r.put(runner, r.station(1).stand);
    r.run(2);
    check(r.heist().status == LootStatus::Transfer && r.heist().owner == 0 && r.heist().used == 1 &&
              r.saw(HeistEvent::Deposited),
          "no deposit");
    check(r.heist().timer > heist::transferTicks - 5, "wrong transfer time");

    // Another squad takes it over: the clock does not start again.
    r.run(60);
    r.put(runner, map->spawns[1].position);
    r.held[size_t(runner)].use = true;
    r.put(enemy, r.station(1).stand);
    r.held[enemy].use = true;
    const int clock = r.heist().timer;
    r.run(heist::stealTicks + 5);
    r.held[enemy].use = r.held[size_t(runner)].use = false;
    check(r.heist().owner == 1 && r.saw(HeistEvent::Stolen), "cannot steal");
    check(std::abs(clock - r.heist().timer - heist::stealTicks - 5) < 2, "the clock was touched");
    const int vault = r.heist().vault;
    r.run(r.heist().timer + 1);
    check(r.saw(HeistEvent::Paid) && r.heist().cash[1] == heist::lootValue + heist::killValue, "not paid");
    check(r.heist().status == LootStatus::Waiting && r.heist().vault != vault, "no new vault");

    // A wiped squad pays a share and returns together.
    r.heist().cash[2] = 5000;
    for (int i : {6, 7, 8})
    {
        execute(0, i);
    }
    check(r.heist().cash[2] == 4800 && r.saw(HeistEvent::Wiped), "no penalty");
    check(r.pilot(6).respawn == r.pilot(7).respawn && r.pilot(7).respawn == r.pilot(8).respawn, "split return");
    r.run(int(heist::wipeRespawn * kTickRate) + 5);
    check(r.pilot(6).alive() && r.pilot(7).alive() && r.pilot(8).alive(), "never returned");

    // The snapshot carries everything, and rejects nonsense.
    auto bytes = net::encodeSnapshot(r.state());
    net::Reader reader(bytes);
    reader.u8();
    WorldState copy;
    check(net::decodeSnapshot(reader, *map, copy), "snapshot rejected");
    check(copy.match.heist.cash == r.heist().cash && copy.match.heist.station == r.heist().station &&
              copy.fighters[8].squad == 2 && copy.panels == r.state().panels,
          "snapshot differs");
    std::printf("snapshot with nine pilots: %zu bytes\n", bytes.size());
    auto broken = r.state();
    broken.match.heist.vault = 200;
    auto wrong = net::encodeSnapshot(broken);
    net::Reader bad(wrong);
    bad.u8();
    check(!net::decodeSnapshot(bad, *map, copy), "accepted an impossible vault");

    // The last transfer decides the round for the whole squad.
    r.heist().cash[1] = 19900;
    r.pilot(0).protection = 0;
    execute(enemy, 0);
    check(r.state().match.phase == Phase::Intermission && r.state().match.winner >= 0 &&
              r.pilot(r.state().match.winner).squad == 1,
          "no winner");
    for (int t = 0; t < kTickRate * 30 && r.state().match.phase != Phase::Playing; t++)
    {
        r.run(1);
    }
    check(r.heist().cash == std::array<int32_t, 3>{}, "cash survived the round");
}

void walls(std::shared_ptr<const MapData> map)
{
    RagdollWorld ragdolls(*map);
    for (bool rocket : {false, true})
    {
        Rig r(map, 1);
        const auto &wall = map->props[size_t(map->panels[4])];
        Vec3 c = wall.colliderCenter, n = wall.basis.column(2);
        auto &physics = r.world.physics();
        check(physics.raycast(c + n * 2, c - n * 2).panel == 4, "panel not identified");
        Vec3 stand = c + n * 7;
        auto floor = physics.raycast(stand, stand - Vec3{0, 9, 0});
        if (!floor.hit)
        {
            n = n * -1.f;
            stand = c + n * 7;
            floor = physics.raycast(stand, stand - Vec3{0, 9, 0});
        }
        check(floor.hit, "no floor in front of the panel");
        r.put(0, floor.point + Vec3{0, .05f, 0});
        if (rocket)
        {
            r.pilot(0).arsenal.give(Weapon::Rocket);
            r.pilot(0).arsenal.current = Weapon::Rocket;
        }
        int shots = 0, ticks = 0;
        for (; ticks < 60 * 25 && r.state().panels[4]; ticks++)
        {
            r.pilot(0).health = 100;
            r.shoot(0, c);
            r.run(1);
        }
        for (auto &e : r.events)
        {
            shots += e.type == EventType::Shot;
        }
        check(!r.state().panels[4], "the panel never broke");
        check(std::any_of(r.events.begin(), r.events.end(),
                          [](const GameEvent &e) { return e.type == EventType::Panel && e.value == 4; }),
              "no event");
        check(physics.raycast(c + n * 2, c - n * 2).panel < 0, "the panel still blocks");
        ragdolls.setPanels(r.state().panels);
        std::printf("panel with %s: %d shots, %d ticks\n", rocket ? "rocket" : "pistol", shots, ticks);
    }
}

// Seven bots, the host and a guest. The guest's own physics must know about
// the walls that came down before it arrived.
void network(std::shared_ptr<const MapData> map)
{
    net::NetworkSystem system;
    GameSettings settings{.bots = 7, .port = 39617, .lobby = true, .mode = GameMode::Heist};
    HostSession host(map, settings, "Host", true);
    host.simulation().state().panels[4] = 0;
    RemoteSession guest({"127.0.0.1", 39617}, "Guest");
    Command input;
    auto tick = [&] {
        host.tick({});
        guest.tick(input);
        check(guest.error().empty(), "disconnected: " + guest.error());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    };
    for (int i = 0; i < 600 && !guest.ready(); i++)
    {
        tick();
    }
    check(guest.ready() && host.players() == 2, "guest did not enter");
    const auto &prop = map->props[size_t(map->panels[4])];
    Vec3 n = prop.basis.column(2);
    check(guest.physics().raycast(prop.colliderCenter + n, prop.colliderCenter - n).panel < 0, "stale wall");
    size_t slot = size_t(guest.localSlot());
    check(guest.state().fighters[slot].squad == host.state().fighters[0].squad, "friends were split");
    input.squad = int8_t((guest.state().fighters[slot].squad + 1) % 3);
    const int wanted = input.squad;
    for (int i = 0; i < 120; i++)
    {
        tick();
        input.squad = -1;
    }
    check(guest.state().fighters[slot].squad == wanted, "squad change ignored");
    for (int s = 0; s < 3; s++)
    {
        check(host.state().members(s) == 3, "unbalanced after the change");
    }
    host.start();
    int events = 0;
    for (int i = 0; i < kTickRate * 60; i++)
    {
        tick();
        for (auto &e : guest.takeEvents())
        {
            events += e.type == EventType::Heist;
        }
    }
    check(events > 2 && guest.state().match.heist.cash.size() == 3, "no events on the guest");
    check(distance(guest.state().match.heist.position, host.state().match.heist.position) < 8, "loot out of place");
    std::printf("network: %d objective events\n", events);
}

void matches(std::shared_ptr<const MapData> map)
{
    for (int difficulty : {0, 1, 2, 3})
    {
        GameSettings settings;
        settings.bots = 8;
        settings.difficulty = ai::Difficulty(difficulty);
        settings.mode = GameMode::Heist;
        settings.fragLimit = 30;
        HostSession session(map, settings, "", false);
        session.simulation().join("Bot 9", true);
        const auto &m = session.state().match;
        int count[10]{}, kills = 0, falls = 0, panels = 0, t = 0;
        std::array<int, 5> spent{};
        for (; t < kTickRate * 60 * 15 && m.winner < 0; t++)
        {
            session.tick({});
            spent[size_t(m.heist.status)]++;
            for (const auto &e : session.takeEvents())
            {
                kills += e.type == EventType::Kill;
                falls += e.type == EventType::Kill && e.a.y < -15;
                panels += e.type == EventType::Panel;
                if (e.type == EventType::Heist)
                {
                    count[e.detail]++;
                }
            }
        }
        std::printf("atraco difficulty %d: %d s, opened %d, taken %d, dropped %d, deposited %d, stolen %d, paid %d, "
                    "wiped %d, revived %d, kills %d, falls %d, panels %d, cash %d/%d/%d, wait/vault/loose/carried/"
                    "transfer %d/%d/%d/%d/%d s\n",
                    difficulty, t / kTickRate, count[1], count[2], count[3], count[5], count[6], count[7], count[8],
                    count[9], kills, falls, panels, m.heist.cash[0], m.heist.cash[1], m.heist.cash[2], spent[0] / 60,
                    spent[1] / 60, spent[2] / 60, spent[3] / 60, spent[4] / 60);
        check(m.winner >= 0 && count[5] >= 3 && count[7] >= 3 && falls * 4 <= kills, "the bots do not play the mode");
    }
}
} // namespace

int main()
{
    try
    {
        auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), Arena::Distrito));
        arena(*map);
        rules(map);
        walls(map);
        network(map);
        matches(map);
        std::puts("heist ok");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "heist: %s\n", e.what());
        return 1;
    }
}
