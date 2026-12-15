// End-to-end walking test. A connected graph alone does not mean that
// the pilot can get through the door or climb the side of a ramp.
#include "ai/bot.hpp"
#include <cstdio>
#include <cstring>

using namespace lb;

namespace
{
// Dodges and impacts can leave the graph entirely. Put a pilot on cover,
// both sides of the rails and the very edge of each elevated platform.
std::vector<Vec3> recoveryStarts(const MapData &map)
{
    std::vector<Vec3> starts;
    for (float x : {-1.f, 1.f})
    {
        for (float z : {-1.f, 1.f})
        {
            // Two stalls observed during full eight-player simulations.
            starts.push_back({24.72f * x, 23.90f, 10.31f * z});
            starts.push_back({20.88f * x, 4.61f, 17.32f * z});
        }
    }
    for (const auto &box : map.props)
    {
        auto half = box.colliderHalf;
        Vec3 top = box.colliderCenter + Vec3{0, half.y + .012f, 0};
        if (box.zone == "deck" && top.y > 1)
        {
            for (float side : {-1.f, 1.f})
            {
                for (float along : {-.73f, 0.f, .73f})
                {
                    starts.push_back(top + Vec3{side * (half.x + .29f), 0, half.z * along});
                    starts.push_back(top + Vec3{half.x * along, 0, side * (half.z + .29f)});
                }
            }
        }
        else if (box.zone == "arch")
        {
            starts.push_back(top);
        }
        else if (box.zone == "relay" || box.zone == "shield" || box.zone == "rail")
        {
            starts.push_back(top);
            for (float x : {-.82f, .82f})
            {
                for (float z : {-.82f, .82f})
                {
                    starts.push_back(top + Vec3{x * half.x, 0, z * half.z});
                }
            }
        }
    }
    return starts;
}

bool recovers(World &world, const ai::NavGraph &graph, int slot, Vec3 start, int seed)
{
    auto &pilot = world.state().fighters[size_t(slot)];
    pilot.motor = {start, {}, true};
    pilot.yaw = float(seed) * 2.7f;
    pilot.portalTurn = false;
    for (int i = 0; i < 5; ++i)
    {
        world.physics().move(pilot.motor, {}, kTickDt);
    }
    Vec3 origin = pilot.motor.position;
    if (!pilot.motor.grounded || distance(origin, start) > .65f)
    {
        return false;
    }
    ai::Bot bot(slot, ai::Difficulty::Medium, graph, uint32_t(seed * 71));
    bool moved = false;
    for (int t = 0; t < 5 * kTickRate; ++t)
    {
        auto cmd = bot.think(world);
        World::simulateMovement(world.physics(), pilot, cmd);
        float travelled = distance(origin, pilot.motor.position);
        moved |= travelled > 2.f;
        if (pilot.motor.position.y < -1.f || (!moved && t >= 2 * kTickRate))
        {
            return false;
        }
        if (travelled > 4.5f && pilot.motor.grounded)
        {
            return true;
        }
    }
    return false;
}

bool checkRecovery(const std::shared_ptr<const MapData> &map, const ai::NavGraph &graph, bool exhaustive)
{
    auto starts = recoveryStarts(*map);
    int attempts = 0, failed = 0;
    for (auto mode : {GameMode::Classic, GameMode::Arsenal})
    {
        World world(map, {.countdown = 0, .mode = mode});
        int slot = world.join("Pilot", true);
        world.step();
        for (auto start : starts)
        {
            for (int seed = 1; seed <= (exhaustive ? 24 : 2); ++seed)
            {
                ++attempts;
                if (!recovers(world, graph, slot, start, seed) && ++failed <= 8)
                {
                    std::fprintf(stderr, "Stalled at (%.2f %.2f %.2f) mode %d seed %d\n", start.x, start.y, start.z,
                                 int(mode), seed);
                }
            }
        }
    }
    std::printf("Vertice: %d off-route starts, %d failed\n", attempts, failed);
    return attempts > 0 && !failed;
}
} // namespace

int main(int argc, char **argv)
{
    const bool exhaustive = argc == 2 && std::strcmp(argv[1], "--all") == 0;
    auto map = std::make_shared<const MapData>(MapData::loadArena(findAssets(), Arena::Vertice));
    ai::NavGraph graph(*map);
    World world(map, {.countdown = 0});
    int slot = world.join("Pathfinder", true);
    world.step();
    auto &pilot = world.state().fighters[size_t(slot)];
    for (int i = 0; i < kWeaponCount; ++i)
    {
        pilot.arsenal.give(Weapon(i));
    }
    int tested = 0, failed = 0, jumps = 0;
    auto entrance = [&](int i) {
        return std::any_of(map->transits.begin(), map->transits.end(), [&](const Transit &t) { return t.from == i; });
    };
    for (int start = 0; start < int(graph.size()); ++start)
    {
        if (entrance(start))
        {
            continue;
        }
        auto at = graph.position(start);
        auto spawn = std::find_if(map->spawns.begin(), map->spawns.end(),
                                  [&](const Spawn &s) { return distance(at, s.position) < .01f; });
        if (!exhaustive && spawn == map->spawns.end())
        {
            continue;
        }
        // A pad fires before reaching its centre. It is not a stopping
        // point. The routes through it are checked on the way to its exit.
        for (int dest = 0; dest < int(graph.size()); ++dest)
        {
            if (start == dest || entrance(dest))
            {
                continue;
            }
            ++tested;
            pilot.motor = {at + Vec3{0, .015f, 0}, {}, true};
            pilot.yaw = spawn == map->spawns.end() ? 0.f : spawn->yaw;
            pilot.portalTurn = false;
            ai::Bot bot(slot, ai::Difficulty::Medium, graph, 42);
            bot.think(world); // establish the initial patrol state
            Vec3 goal = graph.position(dest);
            if (!bot.followPathTo(goal))
            {
                return 1;
            }
            for (int t = 0; t < kTickRate * 20; ++t)
            {
                auto c = bot.think(world);
                if (bot.pathFinished())
                {
                    break;
                }
                auto move = World::simulateMovement(world.physics(), pilot, c);
                jumps += move.jumped;
                if (pilot.motor.position.y < -1.f)
                {
                    break;
                }
            }
            Vec3 p = pilot.motor.position;
            if (distance(p, goal) > 1.55f || !bot.pathFinished())
            {
                if (++failed <= 8)
                {
                    std::fprintf(stderr, "Route %d -> %d ended at (%.2f %.2f %.2f) %s\n", start, dest, p.x, p.y, p.z,
                                 bot.waypointText().c_str());
                }
            }
        }
    }
    std::printf("Vertice: %d routes, %d failed, %d manual jumps\n", tested, failed, jumps);
    bool recovered = checkRecovery(map, graph, exhaustive);
    return failed || tested < 1400 || jumps > 0 || !recovered;
}
