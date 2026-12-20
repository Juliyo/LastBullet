// Distrito and Atraco: the arena itself, every rule of the mode, whole
// matches between bots and a nine-player game over the network.
#include "game/session.hpp"
#include "sim/ragdoll.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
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
    check(map.hostsHeist() && map.vaults.size() == 18 && map.stations.size() == 12 && map.panels.size() > 800 && map.cells.size() == map.panels.size() && map.barrels.size() == 84 &&
              map.spawns.size() == 30,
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
    check(bases[0] == 10 && bases[1] == 10 && bases[2] == 10, "uneven bases");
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
            // Ziplines are taken by hand, looking along the cable.
            const bool zip = t.kind == TransitKind::Zip;
            check(physics.move(motor, {{}, false, zip, t.exit - t.entrance}, kTickDt).transit >= 0, "missed entrance");
            for (int tick = 0; tick < 420 && !motor.grounded; tick++)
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

    // A cable taken halfway, looking back, carries the pilot to its entrance.
    for (const auto &t : map.transits)
    {
        if (t.kind != TransitKind::Zip)
        {
            continue;
        }
        MotorState motor{lerp(t.entrance, t.exit, .5f) - Vec3{0, 1.6f, 0}, {}};
        check(physics.move(motor, {{}, false, true, t.entrance - t.exit}, kTickDt).transit >= 0 && motor.zipBack,
              "missed the cable halfway");
        for (int tick = 0; tick < 600 && motor.zip >= 0; tick++)
        {
            physics.move(motor, {}, kTickDt);
        }
        check(motor.zip < 0 && distance(motor.position, t.entrance) < .5f, "the way back ends elsewhere");
        break;
    }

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
    HeistState &round()
    {
        return state().match.heist;
    }
    Loot &heist()
    {
        return state().match.heist.loot[0];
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
    // Look at the loose loot and press E, a tick at a time.
    bool take(int i, int ticks = 120)
    {
        for (int t = 0; t < ticks && heist().carrier != i; t += 2)
        {
            Vec3 d = (heist().position - pilot(i).eye()).normalized();
            held[size_t(i)].yaw = yawTowards(d);
            held[size_t(i)].pitch = pitchTowards(d);
            held[size_t(i)].grab = heist().status == LootStatus::Loose;
            run(1);
            held[size_t(i)].grab = false;
            run(1);
        }
        return heist().carrier == i;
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

void every(std::shared_ptr<const MapData> map)
{
    // Every vault opens for whoever stands in front of it, and a bot gets there.
    for (size_t v = 0; v < map->vaults.size(); v++)
    {
        Rig r(map);
        r.run(70);
        for (int i = 0; i < 9; i++)
        {
            r.put(i, map->spawns[size_t(i * 3)].position);
        }
        r.heist().vault = uint8_t(v);
        r.heist().status = LootStatus::Locked;
        r.put(0, map->vaults[v].stand);
        r.held[0].use = true;
        r.run(heist::vaultTicks + 30);
        r.held[0].use = false;
        check(r.take(0), "vault " + std::to_string(v) + " does not open");
    }
}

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
    check(r.state().match.goal() == 40000, "goal");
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
    r.take(0);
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
        r.take(mate);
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
        r.run(30); // the figure comes to rest
    };
    execute(enemy, mate);
    check(r.saw(HeistEvent::Dropped) && r.heist().status != LootStatus::Waiting, "loot vanished");
    check(r.round().cash[1] == heist::killValue && r.round().cash[0] == 0, "wrong reward");
    check(r.pilot(mate).respawn > heist::respawn - 1, "wrong respawn");
    // Put the loot away: a pilot with both hands busy cannot help anybody.
    r.heist().status = LootStatus::Waiting;
    r.heist().carrier = -1;
    r.heist().timer = 6000;
    r.put(enemy, map->spawns[17].position);
    r.put(0, r.pilot(mate).motor.position + Vec3{.8f, 0, 0});
    r.held[0].use = true;
    r.run(20);
    check(r.pilot(0).task == Task::Revive && r.pilot(0).patient == mate, "cannot start reviving");
    r.run(heist::reviveTicks);
    r.held[0].use = false;
    check(r.pilot(mate).alive() && r.pilot(mate).health <= 130 && r.saw(HeistEvent::Revived),
          "not revived");

    // Delivery: contact with an open station is enough.
    for (int i = 0; i < 9; i++)
    {
        r.put(i, map->spawns[size_t(i * 3)].position);
    }
    r.heist().status = LootStatus::Loose;
    r.heist().timer = 600;
    r.heist().position = r.pilot(0).motor.position + Vec3{0, 1, 0};
    r.heist().velocity = {};
    r.take(0);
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
    r.put(runner, map->spawns[6].position);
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
    check(r.saw(HeistEvent::Paid) && r.round().cash[1] == heist::lootValue + heist::killValue, "not paid");
    check(r.heist().status == LootStatus::Waiting && r.heist().vault != vault, "no new vault");

    // A wiped squad pays a share and returns together.
    r.round().cash[2] = 5000;
    for (int i : {6, 7, 8})
    {
        execute(0, i);
    }
    check(r.round().cash[2] == 4800 && r.saw(HeistEvent::Wiped), "no penalty");
    check(r.pilot(6).respawn == r.pilot(7).respawn && r.pilot(7).respawn == r.pilot(8).respawn, "split return");
    r.pilot(6).wanted = Build::Heavy;
    r.run(int(heist::wipeRespawn * kTickRate) + 5);
    check(r.pilot(6).alive() && r.pilot(7).alive() && r.pilot(8).alive(), "never returned");
    check(r.pilot(6).build == Build::Heavy && r.pilot(6).health == 350 && r.pilot(6).arsenal.has(Weapon::Machine),
          "the new build was ignored");

    // The snapshot carries everything, and rejects nonsense.
    auto bytes = net::encodeSnapshot(r.state());
    net::Reader reader(bytes);
    reader.u8();
    WorldState copy;
    check(net::decodeSnapshot(reader, *map, copy), "snapshot rejected");
    // The walls travel by how broken they look, not by their exact wear.
    const bool walls = std::equal(copy.panels.begin(), copy.panels.end(), r.state().panels.begin(),
                                  r.state().panels.end(),
                                  [](uint8_t a, uint8_t b) { return panel::level(a) == panel::level(b); });
    check(copy.match.heist.cash == r.round().cash && copy.match.heist.loot[0].station == r.heist().station &&
              copy.fighters[8].squad == 2 && walls,
          "snapshot differs");
    std::printf("snapshot with nine pilots: %zu bytes\n", bytes.size());
    auto broken = r.state();
    broken.match.heist.loot[1].vault = 200;
    auto wrong = net::encodeSnapshot(broken);
    net::Reader bad(wrong);
    bad.u8();
    check(!net::decodeSnapshot(bad, *map, copy), "accepted an impossible vault");

    // With the clock at zero the richest squad wins, unless there is a transfer.
    {
        Rig late(map);
        late.run(70);
        late.round().cash = {100, 300, 200};
        late.round().clock = 3;
        late.run(6);
        check(late.state().match.phase == Phase::Intermission && late.pilot(late.state().match.winner).squad == 1,
              "the clock does not decide");
    }

    // The last transfer decides the round for the whole squad.
    r.round().cash[1] = r.state().match.goal() - 100;
    r.pilot(0).protection = 0;
    execute(enemy, 0);
    check(r.state().match.phase == Phase::Intermission && r.state().match.winner >= 0 &&
              r.pilot(r.state().match.winner).squad == 1,
          "no winner");
    for (int t = 0; t < kTickRate * 30 && r.state().match.phase != Phase::Playing; t++)
    {
        r.run(1);
    }
    check(r.round().cash == std::array<int32_t, 3>{}, "cash survived the round");
}

int marked(const MapData &map, int row)
{
    for (size_t i = 0; i < map.cells.size(); i++)
    {
        if (map.cells[i].style == Cell::Marked && map.cells[i].row == row)
        {
            return int(i);
        }
    }
    throw std::runtime_error("no marked wall");
}

void walls(std::shared_ptr<const MapData> map)
{
    RagdollWorld ragdolls(*map);
    const int piece = marked(*map, 1);
    for (bool rocket : {false, true})
    {
        Rig r(map, 1);
        const auto &wall = map->props[size_t(map->panels[size_t(piece)])];
        Vec3 c = wall.colliderCenter, n = wall.basis.column(2);
        auto &physics = r.world.physics();
        check(physics.raycast(c + n * 2, c - n * 2).panel == piece, "panel not identified");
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
        for (; ticks < 60 * 25 && r.state().panels[size_t(piece)]; ticks++)
        {
            r.pilot(0).health = 250;
            r.shoot(0, c);
            r.run(1);
        }
        for (auto &e : r.events)
        {
            shots += e.type == EventType::Shot;
        }
        check(!r.state().panels[size_t(piece)], "the panel never broke");
        check(std::any_of(r.events.begin(), r.events.end(),
                          [](const GameEvent &e) { return e.type == EventType::Panel && e.detail > 0; }),
              "no event");
        check(physics.raycast(c + n * 2, c - n * 2).panel < 0, "the panel still blocks");
        ragdolls.setPanels(r.state().panels);
        int gone = int(std::count(r.state().panels.begin(), r.state().panels.end(), 0));
        check(gone >= (rocket ? 3 : 1), "too small a hole");
        std::printf("wall with %s: %d shots, %d ticks, %d pieces\n", rocket ? "rocket" : "rifle", shots, ticks, gone);
    }
}

bool kitEvent(Rig &r, KitEvent what)
{
    bool found = std::any_of(r.events.begin(), r.events.end(), [&](const GameEvent &e) {
        return e.type == EventType::Kit && e.detail == uint8_t(what);
    });
    r.events.clear();
    return found;
}

void builds(std::shared_ptr<const MapData> map)
{
    // An open street: forty metres free towards the middle of the map.
    Rig r(map);
    auto clear = [&](const NavNode &n) {
        const Vec3 p = n.position, ahead = (Vec3{} - p).flat().normalized(), side = ahead.cross({0, 1, 0});
        bool free = std::abs(p.y) < .1f && p.flat().length() > 60;
        for (float u : {-2.f, 0.f, 2.f})
        {
            for (float y : {.4f, 1.8f, 5.f})
            {
                Vec3 from = p + side * u + Vec3{0, y, 0};
                Vec3 to = from + ahead * 40, sky{0, 30, 0}, half = from + ahead * 14;
                free = free && r.world.physics().lineOfSight(from, to) && r.world.physics().lineOfSight(from, from + sky) &&
                       r.world.physics().lineOfSight(half, half + sky);
            }
        }
        return free;
    };
    const auto street = std::find_if(map->nav.begin(), map->nav.end(), clear);
    check(street != map->nav.end(), "there is no open street");
    const Vec3 open = street->position;
    auto equip = [&](int slot, Build b) {
        r.put(slot, open);
        r.pilot(slot).wanted = b;
        r.pilot(slot).respawn = .01f;
        r.pilot(slot).health = 0;
        r.run(2);
        check(r.pilot(slot).build == b && r.pilot(slot).health == spec(b).health, "wrong build");
        r.pilot(slot).protection = 0;
        r.events.clear();
    };
    auto away = [&] {
        for (int i = 0; i < 9; i++)
        {
            r.put(i, map->spawns[size_t(i * 3)].position);
        }
    };
    r.run(70);
    r.heist().timer = 60000;

    // A shot to the head is marked in the hit and hurts half as much again.
    {
        const Vec3 ahead = (Vec3{} - open).flat().normalized();
        const Build before[2] = {r.pilot(0).build, r.pilot(3).build};
        int dealt[2] = {};
        for (int head : {0, 1})
        {
            equip(0, Build::Medium);
            equip(3, Build::Heavy);
            away();
            r.put(0, open);
            r.put(3, open + ahead * 12);
            r.run(3);
            r.pilot(3).protection = 0;
            r.events.clear();
            const auto &victim = r.pilot(3);
            // At the helmet as it is drawn (the head part), or at the belly.
            const auto &skull = hitParts(victim.build)[0];
            r.shoot(0, head ? hitPoint(victim, (skull.a + skull.b) * .5f) : victim.motor.position + Vec3{0, 2.4f, 0});
            r.run(1);
            r.held[0].fire = false;
            for (const auto &e : r.events)
            {
                if (e.type == EventType::Hit && e.actor == 0 && e.target == 3)
                {
                    check(((e.detail & 0x80) != 0) == bool(head), head ? "headshot not marked" : "body hit marked as head");
                    dealt[head] = e.value;
                }
            }
            r.run(30);
        }
        check(dealt[0] > 0 && dealt[1] > dealt[0] * 13 / 10, "a headshot does not hurt more");
        std::printf("headshot: %d against %d to the body\n", dealt[1], dealt[0]);
        equip(0, before[0]);
        equip(3, before[1]);
    }

    // Dash: three in a row, then it has to charge.
    equip(0, Build::Light);
    away();
    r.put(0, open);
    r.run(5);
    r.held[0].yaw = yawTowards(Vec3{} - open);
    int dashes = 0;
    for (int i = 0; i < 5; i++)
    {
        Vec3 before = r.pilot(0).motor.position;
        r.held[0].ability = true;
        r.run(14);
        float moved = distance(before, r.pilot(0).motor.position);
        dashes += moved > 6;
        r.held[0].ability = false;
        r.run(6);
    }
    check(dashes == 3, "wrong dashes: " + std::to_string(dashes));
    r.held[0].gadget = true;
    r.run(1);
    r.held[0].gadget = false;
    check(r.pilot(0).cloak > 6 && kitEvent(r, KitEvent::Cloak), "no cloak");

    // Charge through a wall.
    equip(0, Build::Heavy);
    const int piece = marked(*map, 0);
    const auto &wall = map->props[size_t(map->panels[size_t(piece)])];
    Vec3 c = wall.colliderCenter, n = wall.basis.column(2);
    for (float side : {1.f, -1.f})
    {
        Vec3 stand = c + n * (side * 5);
        auto floor = r.world.physics().raycast(stand, stand - Vec3{0, 9, 0});
        if (floor.hit && r.world.physics().lineOfSight(stand, c + n * side))
        {
            r.put(0, floor.point + Vec3{0, .05f, 0});
            r.held[0].yaw = yawTowards(c - stand);
            break;
        }
    }
    r.run(3);
    r.held[0].ability = true;
    r.run(60);
    r.held[0].ability = false;
    check(!r.state().panels[size_t(piece)] && kitEvent(r, KitEvent::Charge), "the charge does not break walls");
    check((r.pilot(0).motor.position - c).length() > 6, "the charge stops at the wall");

    // Dome: a rifle cannot reach who is inside until it goes down.
    away();
    r.put(0, open);
    r.run(3);
    // Thrown at the feet: it opens where it lands.
    r.held[0].pitch = -1.45f;
    r.held[0].gadget = true;
    r.run(1);
    r.held[0].gadget = false;
    r.held[0].pitch = 0;
    for (int t = 0; t < 150 && r.state().devices.empty(); t++)
    {
        r.run(1);
    }
    check(r.state().devices.size() == 1 && kitEvent(r, KitEvent::Dome) &&
              distance(r.state().devices[0].position, r.pilot(0).motor.position) < 3,
          "no dome");
    Vec3 outside = open + (Vec3{} - open).flat().normalized() * 14;
    r.put(3, outside);
    r.run(3);
    for (int t = 0; t < 40; t++)
    {
        r.shoot(3, r.pilot(0).chest());
        r.run(1);
    }
    check(r.pilot(0).health == 350 && r.state().devices[0].health < kit::domeHealth, "the dome does not protect");
    for (int t = 0; t < 400 && r.pilot(0).health == 350; t++)
    {
        r.shoot(3, r.pilot(0).chest());
        r.run(1);
    }
    r.held[3].fire = false;
    check(r.pilot(0).health < 350, "the dome never ends");

    // Healing beam and trampoline.
    equip(1, Build::Medium);
    away();
    r.put(0, open);
    r.put(1, outside);
    r.pilot(0).health = 100;
    r.pilot(0).quiet = 0;
    r.held[1].yaw = yawTowards(open - outside);
    r.held[1].pitch = 0;
    r.held[1].ability = true;
    r.run(60);
    r.held[1].ability = false;
    check(r.pilot(0).health >= 150 && r.pilot(1).energy < .9f, "the beam does not heal");
    r.held[1].gadget = true;
    r.run(1);
    r.held[1].gadget = false;
    check(kitEvent(r, KitEvent::Pad), "no trampoline");
    r.held[1].forward = 1;
    float height = 0;
    for (int t = 0; t < 70; t++)
    {
        r.run(1);
        height = std::max(height, r.pilot(1).motor.position.y);
    }
    r.held[1].forward = 0;
    check(height > 8, "the trampoline is weak: " + std::to_string(height));
    r.run(60);

    // Each grenade.
    for (Build b : {Build::Light, Build::Medium, Build::Heavy})
    {
        equip(0, b);
        away();
        r.put(0, open);
        r.put(3, outside);
        r.run(3);
        Vec3 view = r.pilot(3).motor.position - r.pilot(0).eye();
        r.held[0].yaw = yawTowards(view);
        // A frag rolls on: aimed at the feet. Gas and fire burst where they land.
        r.held[0].pitch = pitchTowards(view) - (b == Build::Light ? .2f : .05f);
        r.pilot(3).health = 250;
        r.held[0].grenade = true;
        r.run(1);
        r.held[0].grenade = false;
        r.run(170);
        std::printf("%s: %d damage\n", spec(b).grenade, 250 - r.pilot(3).health);
        check(r.pilot(3).health < 235, "the grenade does nothing");
        r.state().devices.clear();
    }

    // A canister: pick it up, throw it, it goes off.
    away();
    const auto &spot = map->barrels[0].position;
    r.put(0, spot + (spot.flat().normalized() * -1.6f));
    r.held[0].yaw = yawTowards(spot - r.pilot(0).motor.position);
    r.run(3);
    r.held[0].grab = true;
    r.run(1);
    r.held[0].grab = false;
    check(r.pilot(0).holding == Fighter::kBarrel && kitEvent(r, KitEvent::Grab), "cannot pick up a canister");
    r.run(5);
    r.held[0].fire = true;
    r.held[0].pitch = .1f;
    r.run(1);
    r.held[0].fire = false;
    check(r.pilot(0).holding < 0 && r.state().canisters[0].velocity.length() > 15, "weak throw");
    r.run(180);
    check(r.state().canisters[0].status == CanisterStatus::Gone, "it never went off");

    // A fallen team mate travels in arms and comes back where they are left.
    away();
    r.put(0, open);
    r.put(1, open + Vec3{1.4f, 0, 0});
    r.pilot(1).health = 0;
    r.pilot(1).respawn = 30;
    r.held[0].yaw = yawTowards(Vec3{1, 0, 0});
    r.run(20);
    r.held[0].grab = true;
    r.run(1);
    r.held[0].grab = false;
    check(r.pilot(0).holding == 1, "cannot pick up a figure");
    r.put(0, outside);
    r.run(3);
    check(distance(r.pilot(1).motor.position, outside) < 3, "the figure stays behind");
    r.held[0].yaw = yawTowards(Vec3{} - outside);
    r.run(2);
    r.held[0].fire = true;
    r.run(1);
    r.held[0].fire = false;
    r.run(90);
    check(r.pilot(0).holding < 0 && distance(r.pilot(1).motor.position, outside) > 5, "the figure does not fly");
}

// Floors give way, and what was on them ends up below.
void floors(std::shared_ptr<const MapData> map)
{
    Rig r(map, 1);
    int heavy = -1;
    for (size_t i = 0; i < map->vaults.size(); i++)
    {
        heavy = map->vaults[i].loose >= 0 && heavy < 0 ? int(i) : heavy;
    }
    check(heavy >= 0 && map->loose.size() >= 9, "nothing stands on a floor that breaks");
    const auto &vault = map->vaults[size_t(heavy)];
    const int cell = map->loose[size_t(vault.loose)].levels[0].cell;
    r.state().devices.clear();
    r.pilot(0).arsenal.give(Weapon::Rocket);
    r.pilot(0).arsenal.current = Weapon::Rocket;
    // From the street, looking up at the underside of the roof.
    const auto &slab = map->props[size_t(map->panels[size_t(cell)])];
    Vec3 under = slab.colliderCenter - Vec3{0, 8, 0};
    r.put(0, {under.x + 2, under.y + .6f, under.z + 2});
    for (int t = 0; t < 300 && r.state().panels[size_t(cell)]; t++)
    {
        r.pilot(0).health = 250;
        r.shoot(0, slab.colliderCenter);
        r.run(1);
    }
    check(!r.state().panels[size_t(cell)], "the floor holds");
    const float fallen = vault.position.y - map->placed(vault, r.state().panels).position.y;
    check(fallen > 7, "the vault floats");
    Vec3 low = map->placed(vault, r.state().panels).position + Vec3{0, 1, 0};
    check(!r.world.physics().lineOfSight(low + Vec3{4, 0, 0}, low), "its collider stayed up");

    // Breaking a whole row brings down what it was holding.
    Rig b(map, 1);
    ai::NavGraph graph(*map);
    const int group = map->cells[size_t(marked(*map, 0))].group;
    for (int i : map->groups[size_t(group)])
    {
        if (map->cells[size_t(i)].row == 0)
        {
            b.state().panels[size_t(i)] = 1;
        }
    }
    int standing = 0;
    for (int i : map->groups[size_t(group)])
    {
        standing += b.state().panels[size_t(i)] > 0;
    }
    check(standing > 20, "small wall");
    graph.sync(b.state().panels);
}

// Seven bots, the host and a guest. The guest's own physics must know about
// the walls that came down before it arrived.
void network(std::shared_ptr<const MapData> map)
{
    net::NetworkSystem system;
    GameSettings settings{.bots = 7, .port = 39617, .lobby = true, .mode = GameMode::Heist};
    HostSession host(map, settings, "Host", true);
    const size_t hole = size_t(marked(*map, 0));
    host.simulation().state().panels[hole] = 0;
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
    const auto &prop = map->props[size_t(map->panels[hole])];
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
    input.build = int8_t(Build::Light);
    tick();
    input.build = -1;
    for (int i = 0; i < 60; i++)
    {
        tick();
    }
    check(guest.state().fighters[slot].build == Build::Light && guest.state().fighters[slot].vitality == 150,
          "build ignored");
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
    check(distance(guest.state().match.heist.loot[0].position, host.state().match.heist.loot[0].position) < 8, "loot out of place");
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
        int count[16]{}, kit[16]{}, kills = 0, falls = 0, panels = 0, t = 0;
        std::array<int, 5> spent{};
        // Pilots that stand still for long while nothing holds them there.
        std::array<Vec3, kMaxPlayers> anchor{};
        std::array<int, kMaxPlayers> still{};
        std::array<bool, kMaxPlayers> stuck{};
        int stalls = 0, perched = 0;
        for (; t < kTickRate * 60 * 15 && m.winner < 0; t++)
        {
            session.tick({});
            for (int i = 0; i < kMaxPlayers; i++)
            {
                const auto &f = session.state().fighters[size_t(i)];
                if (!f.active || !f.alive() || f.task != Task::None || distance(f.motor.position, anchor[size_t(i)]) > 3)
                {
                    anchor[size_t(i)] = f.motor.position;
                    still[size_t(i)] = 0;
                }
                else if (++still[size_t(i)] == kTickRate * 30 && stuck[size_t(i)])
                {
                    // Holding a window for a while is fine; this long, it cannot get down.
                    perched++;
                }
                else if (still[size_t(i)] == kTickRate * 15)
                {
                    stalls++;
                    // Up high and nowhere near a station or a vault to defend.
                    auto guarding = [&] {
                        const auto &map = session.simulation().map();
                        for (const auto &mach : map.stations)
                            if (distance(mach.position, f.motor.position) < 14) return true;
                        for (const auto &mach : map.vaults)
                            if (distance(mach.position, f.motor.position) < 14) return true;
                        return false;
                    };
                    stuck[size_t(i)] = i != session.localSlot() && f.motor.position.y > 12 && !guarding();
                    if (std::getenv("LB_STALLS"))
                    {
                        std::printf("   stall %s at (%.1f, %.1f, %.1f) hauling %d holding %d\n", f.name.c_str(),
                                    f.motor.position.x, f.motor.position.y, f.motor.position.z, m.hauling(i),
                                    f.holding);
                    }
                }
            }
            spent[size_t(m.heist.loot[0].status)]++;
            for (const auto &e : session.takeEvents())
            {
                kills += e.type == EventType::Kill;
                falls += e.type == EventType::Kill && e.a.y < -15;
                panels += e.type == EventType::Panel ? e.detail : 0;
                if (e.type == EventType::Kit)
                {
                    kit[e.detail]++;
                }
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
        std::printf("   dash %d, charge %d, cloak %d, dome %d, grenades %d, ram %d, shows %d, clock %d s, stalls %d\n",
                    kit[0], kit[1], kit[2], kit[4], kit[6], kit[11], count[10], m.heist.clock / 60, stalls);
        check(m.winner >= 0 && count[5] >= 3 && count[7] >= 3 && falls * 4 <= kills, "the bots do not play the mode");
        check(perched == 0, "bots stranded on a roof");
    }
}
} // namespace

int main()
{
    try
    {
        auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), Arena::Distrito));
        arena(*map);
        every(map);
        rules(map);
        walls(map);
        builds(map);
        floors(map);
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
