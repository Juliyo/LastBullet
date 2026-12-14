// End-to-end walking test. A connected graph alone does not mean that
// the pilot can get through the door or climb the side of a ramp.
#include "ai/bot.hpp"
#include <cstdio>
#include <cstring>

using namespace lb;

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
    return failed || tested < 1400 || jumps > 0;
}
