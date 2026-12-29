// Atraco arenas, rules, navigation, full bot matches and network play.
#include "game/session.hpp"
#include "sim/ragdoll.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <nlohmann/json.hpp>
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
    const bool alameda = map.arena == Arena::Alameda;
    const int teams = squadCount(map.arena);
    check(map.hostsHeist() && map.vaults.size() >= 18 && map.stations.size() >= 12 && (alameda ? map.panels.size() > 800 : map.building.slabs.size() > 1500) &&
              map.cells.size() == map.panels.size() && map.barrels.size() >= 45 &&
              map.spawns.size() == size_t(teams == 4 ? 48 : 30),
          "incomplete map");
    // What feels the way among the ruins has to find it open while all stands,
    // but for a few corners that are only grazed.
    const auto wrong = graph.misjudged(physics);
    const bool list = std::getenv("LB_WRONG"); // for tools/haneul/routes.py, which takes them out
    if (list)
    {
        for (const auto &[a, b] : wrong)
        {
            std::printf("closed %d %d\n", a, b);
        }
    }
    check(list || wrong.size() < 150, "routes closed as built: " + std::to_string(wrong.size()));
    // Below the void there is the grid of the rubble: a fall ends before it.
    check(map.building.grounds.empty() || physics.killHeight() > -50, "the void does not kill");
    if (physics.structure())
    {
        // A building that comes down takes its cables and its floors with it.
        PhysicsWorld ruined(map);
        ai::NavGraph routes(map);
        auto &building = *ruined.structure();
        routes.follow(ruined);
        const auto cable = std::find_if(map.transits.begin(), map.transits.end(), [&](const Transit &t) {
            return t.kind == TransitKind::Zip && building.between(t.entrance + Vec3{0, .5f, 0}, t.entrance - Vec3{0, 1.2f, 0}) >= 0;
        });
        check(cable != map.transits.end(), "no cable on a building");
        const auto before = routes.version();
        check(routes.search(cable->from, cable->to).size() == 2, "the cable is not a route");
        for (int i = 0; i < 6; i++)
        {
            building.blast(cable->entrance, 5, 2);
            building.step(kTickDt);
        }
        for (int t = 0; t < kTickRate * 8; t++)
        {
            building.step(kTickDt);
            routes.follow(ruined);
        }
        check(ruined.severed(int(cable - map.transits.begin())), "the cable still hangs");
        check(routes.version() != before && routes.search(cable->from, cable->to).size() != 2, "bots would still take a fallen cable");
    }
    if (map.arena == Arena::Haneul)
    {
        // The covered bridge rests on its two ends: a charge opens a hole in
        // it, and three across cut both trusses and send it down to the street.
        const auto over = [](Vec3 p) { return p.x > 33 && p.x < 44.5f && p.z > 84 && p.z < 140 && p.y > -1 && p.y < 4; };
        bool crossed = false; // by the bots, on their way from one end to the other
        const auto after = [&](int charges, float z) {
            PhysicsWorld above(map);
            ai::NavGraph routes(map);
            routes.follow(above);
            auto &bridge = *above.structure();
            for (int i = 0; i < charges; i++)
            {
                bridge.blast({charges == 1 ? 38.75f : 34.75f + 4.f * float(i), .3f, z}, 5.4f);
            }
            for (int t = 0; t < kTickRate * (charges ? 8 : 1); t++)
            {
                bridge.step(kTickDt);
                routes.follow(above);
            }
            const auto way = routes.search(routes.closestNode(above, {38.75f, 1, 76}), routes.closestNode(above, {38.75f, 1, 148}));
            crossed = std::any_of(way.begin(), way.end(), [&](int node) { return over(routes.position(node)); });
            int deck = 0, left = 0;
            for (size_t i = 0; i < bridge.chunks().size(); i++)
            {
                const Vec3 c = bridge.chunks()[i].centre;
                if (c.x > 33 && c.x < 44.5f && c.z > 82 && c.z < 142 && c.y < -.1f && c.y > -.5f)
                {
                    deck++;
                    left += bridge.state(int(i)) == Structure::Standing;
                }
            }
            std::printf("  bridge: %d charges at %.0f leave %d of %d\n", charges, double(z), left, deck);
            check(deck > 20, "there is a covered bridge");
            return float(left) / float(std::max(deck, 1));
        };
        check(after(0, 112) == 1, "the covered bridge stands by its ends");
        check(crossed, "bots do not use the covered bridge");
        check(after(1, 106) > .7f, "one charge only opens a hole in the covered bridge");
        int fell = 0;
        for (float z : {90.f, 106.f, 119.f, 134.f})
        {
            const bool gone = after(3, z) < .5f;
            fell += gone;
            check(!gone || !crossed, "bots would still take the fallen bridge");
        }
        check(fell >= 3, "three charges across the covered bridge send it down");
    }
    std::array<int, heist::maxSquads> bases{};
    for (auto &s : map.spawns)
    {
        check(s.base >= 0 && s.base < teams, "invalid base");
        bases[s.base]++;
        MotorState motor{s.position, {}};
        for (int i = 0; i < 12; i++)
        {
            physics.move(motor, {}, kTickDt);
        }
        check(motor.grounded && distance(motor.position, s.position) < .05f,
              "invalid spawn " + std::to_string(s.position.x) + ", " + std::to_string(s.position.z));
        for (float cost : graph.costsFrom(graph.closestNode(physics, motor.position)))
        {
            check(cost < 1e6f, "unreachable node");
        }
    }
    for (int i = 0; i < teams; ++i)
    {
        check(bases[i] == (teams == 4 ? 12 : 10), "uneven bases");
    }
    for (const auto &spot : map.pickups)
    {
        auto hit = physics.raycast(spot.position + Vec3{0, 3, 0}, spot.position - Vec3{0, .5f, 0});
        check(hit.hit && std::abs(hit.point.y - spot.position.y) < .05f,
              "invalid pickup at " + std::to_string(spot.position.x) + ", " + std::to_string(spot.position.y) + ", " + std::to_string(spot.position.z) + ", floor " + std::to_string(hit.point.y));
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
        if (alameda && t.kind == TransitKind::Zip && !t.rope)
        {
            // The older landing test teleports a rider along the line. An
            // obstacle halfway across could therefore pass it undetected.
            const Vec3 clearance{0, .45f, 0};
            const Vec3 wire{0, 4.5f, 0};
            if (!physics.capsuleClear(t.entrance + clearance, t.exit + clearance) ||
                physics.raycast(t.entrance + wire, t.exit + wire).hit)
            {
                std::fprintf(stderr, "Obstructed zip (%g,%g,%g) -> (%g,%g,%g)\n", t.entrance.x, t.entrance.y,
                             t.entrance.z, t.exit.x, t.exit.y, t.exit.z);
                ++errors;
            }
        }
        for (int i = 0; i < 9; i++)
        {
            Vec3 dir = forwardFrom(float(i) * kPi / 4);
            MotorState motor{t.entrance + Vec3{0, .02f, 0} + dir * (i == 8 ? 0.f : t.radius - .05f), {}};
            // Ziplines are taken by hand, looking along the cable.
            const bool zip = t.kind == TransitKind::Zip;
            check(physics.move(motor, {{}, false, zip, t.exit - t.entrance}, kTickDt).transit >= 0,
                  "missed entrance " + std::to_string(t.entrance.x) + ", " + std::to_string(t.entrance.z));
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
        if (t.kind != TransitKind::Zip || t.rope)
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
            // The bots let go of a waypoint higher than this above their heads.
            check(to.y - from.y < 3.5f, "a waypoint too high for the bots to follow");
            MotorState motor{from, {}};
            float length = (to - from).flat().length();
            int limit = int(length / tuning::runSpeed * kTickRate * 1.5f) + 40;
            int t = 0;
            for (; t < limit && (to - motor.position).flat().length() > .6f; t++)
            {
                // Up a step, with the jump of the bots.
                const bool jump = motor.grounded && t > 6 && to.y > motor.position.y + .7f && motor.velocity.flat().length() < 2;
                physics.move(motor, {(to - motor.position).flat().normalized(), jump}, kTickDt);
            }
            for (int fall = 0; fall < 150 && !motor.grounded; fall++)
            {
                const Vec3 back = (to - motor.position).flat(); // drops from the crown
                physics.move(motor, {back.length() > .6f ? back.normalized() : Vec3{}, false}, kTickDt);
            }
            if (t == limit || std::abs(motor.position.y - to.y) > 1.2f)
            {
                if (list)
                {
                    std::printf("closed %d %d\n", a, b);
                }
                else if (stuck++ < 12)
                {
                    std::fprintf(stderr, "Edge (%g,%g,%g) -> (%g,%g,%g) ends at (%g,%g,%g)\n", from.x, from.y, from.z,
                                 to.x, to.y, to.z, motor.position.x, motor.position.y, motor.position.z);
                }
            }
        }
    }
    std::printf("%s: %d edges walked, %d stuck\n", map.name.c_str(), edges, stuck);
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

// Walk through each doorway in the generated survey using the same motor as
// a human player. Include doors with no bot link, and try both directions.
void neighbourhood(std::shared_ptr<const MapData> map, const std::filesystem::path &file)
{
    std::ifstream source(file);
    const auto sites = nlohmann::json::parse(source).at("buildings");
    check(sites.size() == 30, "missing a building in the access survey");
    auto point = [](const nlohmann::json &v) -> Vec3 { return {v.at(0), v.at(1), v.at(2)}; };
    Rig r(map, 1);
    auto &physics = r.world.physics();
    int doors = 0, errors = 0, breaches = 0;
    auto crossing = [&](Vec3 feet, Vec3 dir, float reach) {
        const Vec3 entry = feet - dir * reach;
        auto hit = physics.raycast(entry + Vec3{0, 1.2f, 0}, entry - Vec3{0, 1.55f, 0});
        if (!hit.hit || std::abs(hit.point.y - feet.y) > 1.02f)
        {
            return false;
        }
        MotorState motor{hit.point + Vec3{0, .037f, 0}, {}};
        for (int tick = 0; tick < 26; tick++)
        {
            physics.move(motor, {dir, false}, kTickDt);
            if ((motor.position - feet).dot(dir) >= reach - .26f && std::abs(motor.position.y - feet.y) < 1.13f)
            {
                return true;
            }
        }
        return false;
    };
    for (const auto &site : sites)
    {
        const std::string name = site.at("name");
        check(site.at("doors").size() >= 2, name + " has no exit");
        for (const auto &door : site.at("doors"))
        {
            const Vec3 p = point(door.at(0)), n = point(door.at(1));
            doors++;
            if (!crossing(p, n, 1.68f) || !crossing(p, n * -1.f, 1.68f))
            {
                std::fprintf(stderr, "%s: blocked threshold %.2f %.2f %.2f\n", name.c_str(), p.x, p.y, p.z);
                errors++;
            }
        }
    }

    auto shoot = [&](size_t i, Vec3 stand) {
        r.pilot(0).arsenal.loadout(Weapon::Assault);
        r.put(0, stand + Vec3{0, .03f, 0});
        r.events.clear();
        for (int t = 0; t < 360 && r.state().panels[i]; ++t)
        {
            r.shoot(0, map->props[size_t(map->panels[i])].colliderCenter);
            r.run(1);
        }
        r.held[0] = {};
        return std::count_if(r.events.begin(), r.events.end(), [](const auto &e) { return e.type == EventType::Shot; });
    };
    // A real rifle burst must open a full-height passage in every building.
    // Wide bays are single panels. Smaller blocks need two courses removed.
    for (const auto &site : sites)
    {
        const std::string name = site.at("name");
        const float base = site.at("floor");
        bool opened = false;
        for (size_t i = site.at("first"); i < site.at("last").get<size_t>() && !opened; i++)
        {
            auto &cell = map->cells[i];
            if (cell.row != 0 || (cell.style != Cell::Plain && cell.style != Cell::Window))
            {
                continue;
            }
            const auto &wall = map->props[size_t(map->panels[i])];
            const Vec3 c = wall.colliderCenter, n = wall.basis.column(2), foot{c.x, base, c.z};
            if (std::abs(c.y - wall.colliderHalf.y - base) > .05f ||
                physics.raycast(c + n, c - n).panel != int(i) || crossing(foot, n, 1.42f))
            {
                continue;
            }
            const Vec3 at = foot + n * 2.82f;
            auto hit = physics.raycast(at + Vec3{0, 2.f, 0}, at - Vec3{0, 1.8f, 0});
            if (!hit.hit || std::abs(hit.point.y - base) > .84f ||
                physics.raycast(hit.point + Vec3{0, 3.2f, 0}, c).panel != int(i))
            {
                continue;
            }
            shoot(i, hit.point);
            if (r.state().panels[i])
            {
                continue;
            }
            for (int next : cell.neighbours)
            {
                if (map->cells[size_t(next)].row == 1 && r.state().panels[size_t(next)])
                {
                    shoot(size_t(next), hit.point);
                }
            }
            opened = crossing(foot, n * -1.f, 1.42f);
        }
        if (!opened)
        {
            std::fprintf(stderr, "%s: failed to breach a wall\n", name.c_str());
            errors++;
        }
        breaches += opened;
    }
    // Each one has its own hit volume and its own model. Check the transition
    // the local and remote simulations use on destruction and round reset.
    std::vector<int> models(map->cells.size());
    for (const auto &d : map->dressing)
    {
        if (d.panel >= 0)
        {
            ++models.at(size_t(d.panel));
        }
    }
    PhysicsWorld probe(*map);
    std::vector<uint8_t> panels(map->cells.size(), panel::integrity);
    int fixtures = 0, chairs = 0, maxShots = 0;
    for (size_t i = 0; i < map->cells.size(); i++)
    {
        if (map->cells[i].style != Cell::Fixture)
        {
            continue;
        }
        check(models[i] == 1, "invisible or shared fixture");
        ++fixtures;
        const auto &p = map->props[size_t(map->panels[i])];
        const Vec3 from = p.colliderCenter + Vec3{0, p.colliderHalf.y + .05f, 0};
        auto solid = [&] { return probe.raycast(from, p.colliderCenter).panel == int(i); };
        check(solid(), "missing fixture collision " + std::to_string(i));
        panels[i] = 0;
        probe.setPanels(panels);
        check(!solid(), "destroyed furniture still blocks");
        panels[i] = panel::integrity;
        probe.setPanels(panels);
        check(solid(), "fixture did not reset");
    }
    for (const auto &model : map->dressing)
    {
        if (model.model != "alameda/Chair" || !r.state().panels.at(size_t(model.panel)))
        {
            continue;
        }
        size_t id = size_t(model.panel);
        const auto &p = map->props[size_t(map->panels[id])];
        const Vec3 at = model.position - p.basis.column(2) * 2.85f;
        const auto floor = physics.raycast(at + Vec3{0, 1, 0}, at - Vec3{0, 1, 0});
        if (!floor.hit || physics.raycast(floor.point + Vec3{0, 3.2f, 0}, p.colliderCenter).panel != int(id))
        {
            continue;
        }
        int shots = int(shoot(id, floor.point));
        check(shots && shots <= 3 && !r.state().panels[id], "a chair survived a rifle burst");
        check(physics.raycast(floor.point + Vec3{0, 3.2f, 0}, p.colliderCenter).panel != int(id), "chair still blocks");
        maxShots = std::max(maxShots, shots);
        ++chairs;
    }
    // Undermine a furnished floor from below. A shelf cannot hang in
    // mid-air or leave a stale hit box when the supporting panel disappears.
    int tests = 0;
    for (size_t i = 0; i < map->cells.size() && tests < 5; i++)
    {
        const auto &cell = map->cells[i];
        if (cell.style != Cell::Fixture || cell.support < 0 || !r.state().panels[i])
        {
            continue;
        }
        const size_t support = size_t(cell.support);
        const auto &panel = map->props[size_t(map->panels[support])];
        const Vec3 c = panel.colliderCenter;
        auto hit = physics.raycast(c + Vec3{1.3f, -2, 0}, c + Vec3{1.3f, -8, 0});
        if (!hit.hit || c.y - hit.point.y < 6.4f ||
            physics.raycast(hit.point + Vec3{0, 3.2f, 0}, c).panel != cell.support)
        {
            continue;
        }
        shoot(support, hit.point);
        check(!r.state().panels[support] && !r.state().panels[i], "floating fixture after collapse");
        const auto &p = map->props[size_t(map->panels[i])];
        check(physics.raycast(p.colliderCenter + Vec3{0, p.colliderHalf.y + .2f, 0}, p.colliderCenter).panel != int(i),
              "floating fixture still collides");
        ++tests;
    }
    check(tests == 5, "no furnished floor could be breached");

    // Test the actual standing surface, then shoot a section of each tiled
    // roof and let a full-height capsule fall into the apartment below it.
    int slopes = 0, entries = 0;
    for (const auto &site : sites)
    {
        bool pitched = false, entered = false;
        for (size_t i = site.at("first"); i < site.at("last").get<size_t>(); ++i)
        {
            const auto &p = map->props[size_t(map->panels[i])];
            if (map->cells[i].style != Cell::Floor || p.rotation.x == 0)
            {
                continue;
            }
            pitched = true;
            const auto up = p.basis.column(1);
            const Vec3 at = p.colliderCenter + up * p.colliderHalf.y;
            const auto hit = probe.raycast(at + up * 1.5f, at - up * .45f);
            check(hit.panel == int(i) && distance(hit.point, at) < .02f,
                  "mismatched roof slope " + std::to_string(i) + " hit " + std::to_string(hit.panel) +
                      " offset " + std::to_string(distance(hit.point, at)));
            ++slopes;
            if (entered || !r.state().panels[i])
            {
                continue;
            }
            const auto neighbour = at + p.basis.column(0) * (p.colliderHalf.x + 1.21f);
            const auto ground = physics.raycast(neighbour + Vec3{0, .45f, 0}, neighbour - Vec3{0, .7f, 0});
            if (ground.panel < 0 || physics.raycast(ground.point + Vec3{0, 3.2f, 0}, p.colliderCenter).panel != int(i))
            {
                continue;
            }
            shoot(i, ground.point);
            if (!r.state().panels[i])
            {
                MotorState motor{at + Vec3{0, .27f, 0}, {}};
                for (int tick = 0; tick < kTickRate * 2 && !motor.grounded; ++tick)
                {
                    physics.move(motor, {}, kTickDt);
                }
                entered = motor.grounded && motor.position.y < at.y - 4;
            }
        }
        check(!pitched || entered, "no entry from roof of " + site.at("name").get<std::string>());
        entries += entered;
    }
    check(entries >= 4, "pitched roofs missing");
    std::printf("alameda: %d sloped sections, %d roof entries\n", slopes, entries);

    // Each floor through which a vault or a cashout can fall is a new
    // place to play the objective. Run the same route checks after a breach.
    ai::NavGraph graph(*map);
    const ai::PathPlanner routes(graph, probe);
    int drops = 0;
    for (const auto *group : {&map->vaults, &map->stations})
    {
        for (const auto &machine : *group)
        {
            if (machine.loose < 0)
            {
                continue;
            }
            std::fill(panels.begin(), panels.end(), panel::integrity);
            const auto &levels = map->loose[size_t(machine.loose)].levels;
            for (size_t j = 0; j + 1 < levels.size() && levels[j].cell >= 0; ++j)
            {
                panels[size_t(levels[j].cell)] = 0;
                probe.setPanels(panels);
                graph.sync(panels);
                const auto moved = map->placed(machine, panels, {});
                const Vec3 at = moved.stand;
                const Vec3 rise{0, .1f, 0};
                const auto route = routes.toPosition(map->spawns.front().position, at);
                if (std::abs(at.y - levels[j + 1].y) > .05f || !probe.supported(at) ||
                    !probe.capsuleClear(at + rise, at + rise * 2.f) || !route || distance(route->back(), at) > .6f)
                {
                    std::fprintf(stderr, "no service access after a fall at %.1f %.1f %.1f\n", at.x, at.y, at.z);
                    ++errors;
                }
                ++drops;
            }
        }
    }
    std::printf("alameda: %d possible objective landings tested\n", drops);
    check(drops >= 20, "missing destructible supports");
    std::fill(panels.begin(), panels.end(), panel::integrity);

    // A zip may still land on the edge beam when the entire roof has
    // collapsed. Every surviving cable landing must lead back to the street.
    for (size_t i = 0; i < map->cells.size(); ++i)
    {
        if (map->cells[i].style == Cell::Floor || map->cells[i].support >= 0)
        {
            panels[i] = 0;
        }
    }
    probe.setPanels(panels);
    graph.sync(panels);
    int landings = 0;
    for (const auto &t : map->transits)
    {
        if (t.kind == TransitKind::Zip && !t.rope && probe.supported(t.exit))
        {
            ++landings;
            if (!routes.toPosition(t.exit, map->vaults.front().stand))
            {
                std::fprintf(stderr, "stranded at cable exit %.1f %.1f %.1f\n", t.exit.x, t.exit.y, t.exit.z);
                ++errors;
            }
        }
    }
    std::printf("alameda: %d cable landings tested after a total collapse\n", landings);
    check(landings >= 6, "missing outer walkways");

    // Actual late-round stops outside the ticket hall and at the casino.
    for (Vec3 start : {Vec3{146.61f, 16, -63}, Vec3{146.58f, 16, -57.37f}, Vec3{-116.76f, 40, -30.26f}})
    {
        MotorState motor{start, {}};
        ai::PathFollower walker;
        auto path = routes.toPosition(start, map->vaults.front().stand);
        check(path.has_value(), "no route off the service ledge");
        walker.set(std::move(*path));
        for (int tick = 0; tick < 5 * kTickRate && motor.position.y > start.y - 5; ++tick)
        {
            const auto goal = walker.steer(probe, motor);
            const Vec3 wish = goal ? (*goal - motor.position).flat().normalized() : Vec3{};
            probe.move(motor, {wish, walker.wantsJump()}, kTickDt);
        }
        check(motor.position.y <= start.y - 5, "stranded on a service ledge");
    }
    std::printf("alameda: %d doors, %d breaches, %d furnishings, %d chairs shot individually (max %d shots)\n",
                doors, breaches, fixtures, chairs, maxShots);
    check(!errors && doors >= 100 && fixtures >= 160 && chairs >= 8, "access or destruction regression");
}

void every(std::shared_ptr<const MapData> map)
{
    // Every vault opens for whoever stands in front of it, and a bot gets there.
    for (size_t v = 0; v < map->vaults.size(); v++)
    {
        const int slots = capacity(GameMode::Heist, map->arena);
        Rig r(map, slots);
        r.run(70);
        for (int i = 0; i < slots; i++)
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
        if (f.active)
        {
            squads[f.squad]++;
        }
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
    check(r.round().cash == std::array<int32_t, heist::maxSquads>{}, "cash survived the round");
}

// A wall of a building with room to stand in front of it.
struct Facade
{
    int chunk;
    Vec3 centre, out;
};
Facade facade(const PhysicsWorld &physics, float low, float high, float room)
{
    const auto &building = *physics.structure();
    for (size_t i = 0; i < building.chunks().size(); i++)
    {
        const auto &chunk = building.chunks()[i];
        const auto &slab = building.blueprint().slabs[size_t(chunk.slab)];
        if (slab.v.y < .9f || slab.width < 3 || slab.height < 6 || slab.depth < .5f || slab.loose || chunk.volume < 2 ||
            chunk.centre.y < low || chunk.centre.y > high)
        {
            continue;
        }
        for (float side : {1.f, -1.f})
        {
            const Vec3 n = slab.u.cross(slab.v) * side, c = chunk.centre, stand = c + n * room;
            const auto floor = physics.raycast(stand, stand - Vec3{0, 9, 0});
            if (floor.hit && physics.lineOfSight(floor.point + Vec3{0, 1, 0}, c + n) && physics.lineOfSight(stand, c + n) &&
                physics.lineOfSight(c - n, c - n * room))
            {
                return {int(i), c, n};
            }
        }
    }
    throw std::runtime_error("no wall to break");
}

void walls(std::shared_ptr<const MapData> map)
{
    for (bool rocket : {false, true})
    {
        Rig r(map, 1);
        auto &physics = r.world.physics();
        const auto &building = *physics.structure();
        const auto [piece, c, n] = facade(physics, 2, 4.5f, 7);
        check(physics.raycast(c + n * 2, c - n * 2).chunk == piece, "chunk not identified");
        r.put(0, physics.raycast(c + n * 7, c + n * 7 - Vec3{0, 9, 0}).point + Vec3{0, .05f, 0});
        if (rocket)
        {
            r.pilot(0).arsenal.give(Weapon::Rocket);
            r.pilot(0).arsenal.current = Weapon::Rocket;
        }
        int shots = 0, ticks = 0;
        for (; ticks < 60 * 25 && building.state(piece) == Structure::Standing; ticks++)
        {
            r.pilot(0).health = 250;
            r.shoot(0, c);
            r.run(1);
        }
        for (auto &e : r.events)
        {
            shots += e.type == EventType::Shot;
        }
        check(building.state(piece) != Structure::Standing, "the wall never broke");
        const auto s = building.stats();
        const int gone = int(building.chunks().size()) - s.standing;
        check(gone > 33 && s.standing > int(building.chunks().size()) - 200, "a hole of the wrong size");
        std::printf("wall with %s: %d shots, %d ticks, %d chunks\n", rocket ? "rocket" : "rifle", shots, ticks, gone - 33);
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
    const auto [piece, c, n] = facade(r.world.physics(), 1.5f, 4, 5);
    const Vec3 stand = c + n * 5;
    r.put(0, r.world.physics().raycast(stand, stand - Vec3{0, 9, 0}).point + Vec3{0, .05f, 0});
    r.held[0].yaw = yawTowards(c - stand);
    r.run(3);
    r.held[0].ability = true;
    r.run(60);
    r.held[0].ability = false;
    check(r.world.physics().structure()->state(piece) != Structure::Standing && kitEvent(r, KitEvent::Charge), "the charge does not break walls");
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

// Floors give way, and what was on them ends up below, upright.
void floors(std::shared_ptr<const MapData> map)
{
    Rig r(map, 1);
    r.run(120);
    check(map->loose.size() >= 9, "nothing stands on a floor that breaks");
    for (float s : r.state().sunk)
    {
        check(s < .1f, "a machine sinks on its own: " + std::to_string(s));
    }
    int fell = 0;
    for (const auto &vault : map->vaults)
    {
        if (vault.loose < 0 || vault.position.y < 7)
        {
            continue;
        }
        r.world.physics().structure()->blast(vault.position - Vec3{0, .4f, 0}, 5.5f);
        r.run(150);
        const Vec3 low = map->placed(vault, r.state().panels, r.state().sunk).position;
        const auto under = r.world.physics().raycast(low + Vec3{0, .3f, 0}, low - Vec3{0, 1, 0});
        fell += vault.position.y - low.y > 3;
        check(under.hit, "the vault floats");
        check(!r.world.physics().lineOfSight(low + Vec3{4, 1, 0}, low + Vec3{0, 1, 0}), "its collider stayed up");
        break;
    }
    check(fell == 1, "the floor holds");
    // A cable lets go when the roof it hangs from is gone.
    const auto &physics = r.world.physics();
    int cut = 0;
    for (size_t i = 0; i < map->transits.size() && !cut; i++)
    {
        const auto &cable = map->transits[i];
        if (cable.kind != TransitKind::Zip || cable.exit.y < 7)
        {
            continue;
        }
        check(!physics.severed(int(i)), "a cable missing from the start");
        physics.structure()->blast(cable.exit, 5.5f);
        r.run(5);
        check(physics.severed(int(i)), "a cable tied to nothing");
        cut++;
    }
    check(cut == 1, "no cable to cut");
}

// Seven bots, the host and a guest. The guest's own physics must know about
// the walls that came down before it arrived.
// Send the largest Alameda snapshot over the real fragmented channel. A late
// join can see damage in every block before receiving a single game event.
void busyStreet(std::shared_ptr<const MapData> map)
{
    Rig r(map, kMaxPlayers);
    auto &s = r.state();
    std::fill(s.panels.begin(), s.panels.end(), uint8_t(0));
    for (auto &f : s.fighters)
    {
        f.name.append(16 - f.name.size(), 'x');
    }
    for (auto &c : s.canisters)
    {
        c.status = CanisterStatus::Gone;
    }
    s.devices.resize(32);
    s.projectiles.resize(64);
    for (size_t i = 0; i < s.projectiles.size(); ++i)
    {
        s.projectiles[i].id = uint16_t(i + 1);
        s.projectiles[i].owner = int8_t(i % kMaxPlayers);
    }
    auto bytes = net::encodeSnapshot(s);
    std::printf("Alameda full damage, 12 pilots, 32 devices, 64 projectiles: %zu bytes\n", bytes.size());

    net::ServerTransport server(0, {[](const std::string &) { return 11; }, [](int) {}, {},
                                    [&](int slot) { return net::Welcome{slot, s.fighters[11].name, map->name}; }, {}});
    net::ClientTransport guest({"127.0.0.1", server.port()}, s.fighters[11].name);
    WorldState copy;
    bool received = false;
    for (int i = 0; i < 500 && !received; ++i)
    {
        server.poll();
        if (guest.status() == net::ClientTransport::Status::Joined && i % 4 == 0)
        {
            server.broadcast(bytes, net::Channel::Unreliable);
        }
        server.flush();
        guest.poll([&](net::Message type, net::Reader &reader) {
            received = type == net::Message::Snapshot && net::decodeSnapshot(reader, *map, copy);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    check(received && guest.welcome().slot == 11 && copy.fighters[11].active && copy.fighters[11].squad == 3 &&
              copy.panels == s.panels && copy.devices.size() == 32 && copy.projectiles.size() == 64 &&
              copy.canisters.back().status == CanisterStatus::Gone,
          "lost a fully damaged city on the network");
}

void network(std::shared_ptr<const MapData> map)
{
    net::NetworkSystem system;
    if (map->arena == Arena::Alameda)
    {
        busyStreet(map);
    }
    const auto teams = squadCount(map->arena);
    GameSettings settings{.bots = capacity(GameMode::Heist, map->arena) - 2,
                          .port = 0, .lobby = true, .mode = GameMode::Heist};
    HostSession host(map, settings, "Host", true);
    const bool built = !map->building.slabs.empty();
    size_t hole = 0;
    Vec3 middle, n;
    if (built)
    {
        const auto f = facade(host.simulation().physics(), 2, 4.5f, 7);
        middle = f.centre;
        n = f.out;
        host.simulation().physics().structure()->blast(middle, 4.8f);
    }
    else
    {
    const auto wall = std::find_if(map->cells.begin(), map->cells.end(), [](const auto &cell) {
        return cell.style == Cell::Plain && cell.row == 0;
    });
    check(wall != map->cells.end(), "missing wall for late-join test");
    hole = size_t(wall - map->cells.begin());
    host.simulation().state().panels[hole] = 0;
    const auto &prop = map->props[size_t(map->panels[hole])];
    middle = prop.colliderCenter;
    n = prop.basis.column(2);
    }
    RemoteSession guest({"127.0.0.1", host.port()}, "Guest");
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
    const auto through = guest.physics().raycast(middle + n, middle - n);
    check(through.panel < 0 && (!built || !through.hit || through.chunk < 0 ||
                                guest.physics().structure()->state(through.chunk) >= 0), "stale wall");
    size_t slot = size_t(guest.localSlot());
    check(guest.state().fighters[slot].squad == host.state().fighters[0].squad, "friends were split");
    input.squad = int8_t(teams - 1);
    const int wanted = input.squad;
    for (int i = 0; i < 120; i++)
    {
        tick();
        input.squad = -1;
    }
    check(guest.state().fighters[slot].squad == wanted, "squad change ignored");
    for (int s = 0; s < teams; s++)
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
    if (built)
    {
        // A tower comes down with everybody watching.
        auto &here = *host.simulation().physics().structure(), &there = *guest.physics().structure();
        for (int k = 0; k < 10; k++)
        {
            here.blast(map->arena == Arena::Haneul ? Vec3{10.5f + 23 * float(k / 4) + (k % 2 ? 1.7f : -1.7f), 3, k / 2 % 2 ? 75.f : 55.7f}
                                                   : Vec3{k % 2 ? 11.f : 3.f, 3, 72.4f + float(k) * 2.4f}, 5.4f);
            tick();
        }
        for (int i = 0; i < 60 * 12; i++)
        {
            tick();
        }
        const auto differences = [&] {
            int differ = 0;
            for (size_t i = 0; i < here.chunks().size(); i++)
            {
                const int a = here.state(int(i)), b = there.state(int(i));
                differ += (a < 0 || b < 0) && a != b;
            }
            return differ;
        };
        int differ = differences();
        for (int i = 0; i < 60 && differ >= 12; i++) // something may have come off this very moment
        {
            tick();
            differ = differences();
        }
        std::printf("network: %d down on the host, %d chunks differ on the guest\n", here.stats().falling, differ);
        check(differ < 12, "the ruins differ"); // what is still on its way
    }
    check(events > 2 && guest.state().match.heist.squads == teams, "no events on the guest");
    check(distance(guest.state().match.heist.loot[0].position, host.state().match.heist.loot[0].position) < 8, "loot out of place");
    std::printf("network: %d objective events\n", events);
}

int only = -1; // difficulty
void matches(std::shared_ptr<const MapData> map)
{
    for (int difficulty : {0, 1, 2, 3})
    {
        if (only >= 0 && difficulty != only)
        {
            continue;
        }
        // Give every slot a controller. A headless host normally reserves
        // one place for a human joining over the network.
        World world(map, {.fragLimit = 30, .mode = GameMode::Heist});
        ai::BotDirector bots(*map, ai::Difficulty(difficulty));
        for (int i = 0; i < capacity(GameMode::Heist, map->arena); ++i)
        {
            check(world.join("Bot " + std::to_string(i + 1), true) == i, "failed to fill the lobby");
            bots.add(i);
        }
        check(world.join("Extra", false) == -1, "over capacity");
        const auto &m = world.state().match;
        for (int i = 0; i < m.heist.squads; ++i)
        {
            check(world.state().members(i) == 3, "missing squad member");
        }
        int count[16]{}, kit[16]{}, kills = 0, falls = 0, panels = 0, t = 0;
        std::array<int, 5> spent{};
        // Pilots that stand still for long while nothing holds them there.
        std::array<Vec3, kMaxPlayers> anchor{};
        std::array<int, kMaxPlayers> still{};
        std::array<bool, kMaxPlayers> stuck{};
        int stalls = 0, perched = 0;
        for (; t < kTickRate * 60 * 15 && m.winner < 0; t++)
        {
            bots.drive(world);
            world.step();
            auto events = world.takeEvents();
            bots.observe(world, events);
            for (int i = 0; i < kMaxPlayers; i++)
            {
                const auto &f = world.state().fighters[size_t(i)];
                if (still[size_t(i)] > 10 * kTickRate && t % 20 == 0 && std::getenv("LB_TRACE"))
                {
                    std::printf("t %d bot %d (%.2f %.2f %.2f) v (%.1f %.1f %.1f) g%d jump%d task%d %s%s\n", t / kTickRate, i, f.motor.position.x, f.motor.position.y,
                                f.motor.position.z, f.motor.velocity.x, f.motor.velocity.y, f.motor.velocity.z, f.motor.grounded, f.motor.airJumpUsed, int(f.task),
                                std::string(bots.bot(i)->stateName()).c_str(), bots.bot(i)->waypointText().c_str());
                    std::fflush(stdout);
                }
                if (!f.active || !f.alive() || f.task != Task::None || distance(f.motor.position, anchor[size_t(i)]) > 3)
                {
                    if (still[size_t(i)] >= 15 * kTickRate && std::getenv("LB_STALLS"))
                    {
                        std::printf("   %s %s after %.1f s at t=%d\n", f.name.c_str(),
                                    f.task != Task::None ? "interacting" : f.alive() ? "moved on" : "died",
                                    float(still[size_t(i)]) / kTickRate, t / kTickRate);
                    }
                    anchor[size_t(i)] = f.motor.position;
                    still[size_t(i)] = 0;
                }
                else if (++still[size_t(i)] == kTickRate * 30 && stuck[size_t(i)])
                {
                    // Holding a window for a while is fine; this long, it cannot get down.
                    if (std::getenv("LB_STALLS"))
                    {
                        const Vec3 at = f.motor.position;
                        std::printf("   prolonged stop at %.2f %.2f %.2f, grounded %d, elevation %.1f, %s %s\n",
                                    at.x, at.y, at.z, f.motor.grounded, at.y - map->terrain.height(at.x, at.z),
                                    std::string(bots.bot(i)->stateName()).c_str(), bots.bot(i)->waypointText().c_str());
                        // The routes do not know which cables fell with their building.
                        for (size_t k = 0; k < map->transits.size(); ++k)
                        {
                            if (distance(map->transits[k].entrance, at) < 3 && world.physics().severed(int(k)))
                            {
                                std::printf("   the way out from there is cut: transit %zu\n", k);
                            }
                        }
                    }
                    perched++;
                }
                else if (still[size_t(i)] == kTickRate * 15)
                {
                    stalls++;
                    // A visit to an inactive terminal is not an excuse for a
                    // long stop. Include floors that dropped during this round.
                    auto guarding = [&] {
                        for (int box = 0; box < heist::loots; ++box)
                        {
                            const auto &loot = m.heist.loot[size_t(box)];
                            Vec3 target = loot.position;
                            if (loot.status == LootStatus::Locked || loot.status == LootStatus::Waiting)
                            {
                                target = world.state().vault(*map, box).position;
                            }
                            else if (loot.status == LootStatus::Transfer)
                            {
                                target = world.state().station(*map, box, loot.used).position;
                            }
                            if (distance(target, f.motor.position) < 14)
                            {
                                return true;
                            }
                        }
                        return false;
                    };
                    const auto p = f.motor.position;
                    const float height = p.y - map->terrain.height(p.x, p.z);
                    stuck[size_t(i)] = (map->arena == Arena::Alameda || height > 12) && !guarding();
                    if (std::getenv("LB_STALLS"))
                    {
                        std::printf("   stall %s at (%.1f, %.1f, %.1f) hauling %d holding %d, at t=%d guard=%d, %s %s\n",
                                    f.name.c_str(),
                                    f.motor.position.x, f.motor.position.y, f.motor.position.z, m.hauling(i),
                                    f.holding, t / kTickRate, guarding(), std::string(bots.bot(i)->stateName()).c_str(),
                                    bots.bot(i)->waypointText().c_str());
                    }
                }
            }
            spent[size_t(m.heist.loot[0].status)]++;
            for (const auto &e : events)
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
                    "wiped %d, revived %d, kills %d, falls %d, panels %d, cash %d/%d/%d/%d, wait/vault/loose/carried/"
                    "transfer %d/%d/%d/%d/%d s\n",
                    difficulty, t / kTickRate, count[1], count[2], count[3], count[5], count[6], count[7], count[8],
                    count[9], kills, falls, panels, m.heist.cash[0], m.heist.cash[1], m.heist.cash[2], m.heist.cash[3], spent[0] / 60,
                    spent[1] / 60, spent[2] / 60, spent[3] / 60, spent[4] / 60);
        std::printf("   dash %d, charge %d, cloak %d, dome %d, grenades %d, ram %d, shows %d, clock %d s, stalls %d\n",
                    kit[0], kit[1], kit[2], kit[4], kit[6], kit[11], count[10], m.heist.clock / 60, stalls);
        check(m.winner >= 0 && count[5] >= 3 && count[7] >= 3 && falls * 4 <= kills, "the bots do not play the mode");
        check(perched == 0, "bots stranded on a roof");
    }
}
} // namespace

int main(int argc, char **argv)
{
    try
    {
        // "haneul part N [difficulty]": the same shares, up there.
        const bool haneul = argc > 1 && std::string(argv[1]) == "haneul";
        argc -= haneul;
        argv += haneul;
        bool urban = argc > 1 && std::string(argv[1]) == "alameda";
        auto map = std::make_shared<const MapData>(
            urban && argc > 2 ? MapData::load(argv[2]) :
            MapData::loadArena(findAssets(), urban ? Arena::Alameda : haneul ? Arena::Haneul : Arena::Distrito));
        // "rest" leaves out the survey of the streets and the long matches.
        const bool rest = argc > 3 && std::string(argv[3]) == "rest";
        if (urban && !rest)
        {
            neighbourhood(map, argc > 2 ? std::filesystem::path(argv[2])
                                        : findAssets().parent_path() / "art/alameda/alameda.json");
            if (argc > 3 && std::string(argv[3]) == "survey")
            {
                return 0;
            }
        }
        if (urban && argc > 3 && std::string(argv[3]) == "network")
        {
            network(map);
            return 0;
        }
        // "part N" runs one share of it, to spread them out.
        const int part = argc > 2 && std::string(argv[1]) == "part" ? std::atoi(argv[2]) : -1;
        if (part >= 0)
        {
            void (*const parts[])(std::shared_ptr<const MapData>) = {rules, walls, builds, floors, network, matches, every};
            if (part == 0)
            {
                arena(*map);
                if (haneul)
                {
                    return 0; // the rules are the same everywhere
                }
            }
            only = argc > 3 ? std::atoi(argv[3]) : -1;
            parts[std::min(part, 6)](map);
            std::puts("part ok");
            return 0;
        }
        if (rest)
        {
            network(map);
            every(map);
        }
        arena(*map);
        if (rest)
        {
            return 0;
        }
        every(map);
        if (urban)
        {
            if (argc <= 3)
            {
                network(map);
                matches(map);
            }
            return 0;
        }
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
