#pragma once
// Looks for a way up on foot, with the same controller as the pilots: a walk
// or a jump at a time, towards the highest place it can reach. The checks and
// the scripted scenes of the proving ground use it on the ruins.
#include "sim/physics.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <queue>
#include <unordered_set>
#include <vector>

namespace lb
{
struct Leg
{
    Vec3 heading;
    bool jump = false;
    int ticks = 0;
    MotorState end; // where it leaves the pilot
};
struct Climb
{
    std::vector<Leg> legs;
    float height = 0; // reached
};
// `allowed` rules places out, such as the stairs.
inline Climb scout(const PhysicsWorld &physics, const MotorState &from, float height,
                   const std::function<bool(Vec3)> &allowed, int patience = 2600)
{
    struct Node
    {
        Leg leg;
        int parent;
        int cost;
    };
    std::vector<Node> nodes{{{{}, false, 0, from}, -1, 0}};
    using Entry = std::pair<float, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    std::unordered_set<int64_t> seen;
    auto cell = [](Vec3 p) {
        return (int64_t(std::floor(p.x / .9f)) + 4096) << 32 | (int64_t(std::floor(p.z / .9f)) + 4096) << 16 |
               (int64_t(std::floor(p.y / .7f)) + 512);
    };
    open.push({0, 0});
    int best = 0;
    for (int k = 0; k < patience && !open.empty(); k++)
    {
        const int at = open.top().second;
        open.pop();
        for (int turn = 0; turn < 24; turn++)
        {
            const float a = float(turn % 12) * kPi / 6;
            Leg leg{{std::sin(a), 0, -std::cos(a)}, turn >= 12, 0, nodes[size_t(at)].leg.end};
            for (int tick = 0; tick < 90; tick++)
            {
                MoveIntent intent;
                intent.wish = leg.heading;
                intent.jump = leg.jump && (tick == 0 || tick == 24);
                physics.move(leg.end, intent, 1 / 60.f);
                leg.ticks++;
                if (tick >= (leg.jump ? 26 : 12) && leg.end.grounded)
                {
                    break;
                }
            }
            const Vec3 p = leg.end.position;
            if (!leg.end.grounded || !allowed(p) || !seen.insert(cell(p)).second)
            {
                continue;
            }
            const int cost = nodes[size_t(at)].cost + leg.ticks + (leg.jump ? 12 : 0);
            nodes.push_back({leg, at, cost});
            const int now = int(nodes.size()) - 1;
            if (p.y > nodes[size_t(best)].leg.end.position.y)
            {
                best = now;
            }
            if (p.y >= height)
            {
                k = patience;
                break;
            }
            open.push({float(cost) + (height - p.y) * 14, now});
        }
    }
    Climb out;
    out.height = nodes[size_t(best)].leg.end.position.y;
    for (int n = best; n > 0; n = nodes[size_t(n)].parent)
    {
        out.legs.push_back(nodes[size_t(n)].leg);
    }
    std::reverse(out.legs.begin(), out.legs.end());
    return out;
}
} // namespace lb
