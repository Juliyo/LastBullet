// The building of the proving ground: it stands on its own, loses only what
// is hit when the hit is small, and comes down when its legs are taken away.
#include "sim/physics.hpp"
#include "sim/scout.hpp"
#include "sim/world.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>

using namespace lb;
namespace
{
int failures = 0;
void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}
struct Bench
{
    MapData map = provingGround();
    PhysicsWorld physics{map};
    Structure &b = *physics.structure();
    float worst = 0, total = 0;
    int ticks = 0;
    void run(float seconds, bool talk = false)
    {
        worst = total = 0;
        ticks = 0;
        for (int i = 0; i < int(seconds * 60); i++)
        {
            const auto t = std::chrono::steady_clock::now();
            b.step(1 / 60.f);
            const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t).count();
            worst = std::max(worst, ms);
            total += ms;
            ticks++;
            if (talk && i % 30 == 29)
            {
                report(float(i + 1) / 60);
            }
        }
    }
    void report(float at)
    {
        const auto s = b.stats();
        std::printf("  %5.1f s: standing %4d, falling %4d in %3d bodies (%3d awake), gone %3d, bars %3d, load %.2f%s, "
                    "%.2f ms mean, %.2f worst\n",
                    double(at), s.standing, s.falling, s.bodies, s.awake, s.gone, s.bars, double(s.load),
                    s.settled ? "" : "*", double(total / float(std::max(1, ticks))), double(worst));
    }
};
} // namespace

int main(int argc, char **)
{
    const bool talk = argc > 1;
    const auto t = std::chrono::steady_clock::now();
    Bench w;
    std::printf("built in %.0f ms: %zu chunks\n",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(), w.b.chunks().size());
    const int all = int(w.b.chunks().size());
    w.report(0);
    w.run(4, talk);
    check(w.b.stats().standing + w.b.stats().bodies >= all && w.b.stats().gone == 0, "the building stands on its own");
    const int whole = w.b.stats().standing;

    std::printf("one rocket on the front wall\n");
    w.b.blast({0, 11, 13.5f}, 4.8f);
    w.run(5, talk);
    w.report(5);
    check(w.b.stats().standing < whole - 2 && w.b.stats().standing > whole * 9 / 10, "one rocket only opens a hole");

    std::printf("the ground floor's south-east corner\n");
    w.b.rebuild();
    for (Vec3 at : {Vec3{18, 3, 12}, Vec3{11, 3, 13}, Vec3{18.6f, 3, 4}, Vec3{6.2f, 3, 4.6f}, Vec3{4, 3, 12.6f}, Vec3{18.6f, 3, -3}})
    {
        w.b.blast(at, 4.8f);
        w.run(.55f, false);
    }
    w.run(12, talk);
    w.report(12);
    const int corner = w.b.stats().standing;
    check(corner < whole * 9 / 10, "without a corner's legs, what is above comes down");
    check(corner > whole / 5, "but not the whole building");

    // The ruins are a way up: from the yard to the upper floors, and never by
    // the stairs of the north-west corner.
    {
        const auto began = std::chrono::steady_clock::now();
        auto stairless = [](Vec3 p) { return p.x > -3.5f || p.z > -7.5f; };
        MotorState from;
        from.position = {30, .1f, 26};
        w.run(8);
        const Climb way = scout(w.physics, from, 21, stairless);
        for (const Leg &leg : way.legs)
        {
            std::printf("    %s %.1f %.1f %.1f\n", leg.jump ? "jump" : "walk", double(leg.end.position.x),
                        double(leg.end.position.y), double(leg.end.position.z));
        }
        if (talk)
        {
            for (int z = 24; z > -14; z -= 2)
            {
                for (int x = -20; x <= 28; x += 2)
                {
                    std::printf("%5.1f", double(w.physics.floorBelow({float(x), 30, float(z)}, 31)));
                }
                std::printf("\n");
            }
        }
        w.b.rebuild();
        const Climb before = scout(w.physics, from, 21, stairless);
        std::printf("  a pilot climbs to %.1f in %zu legs; %.1f before (%.1f s)\n", double(way.height), way.legs.size(),
                    double(before.height), std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
        check(way.height > 13 && way.height > before.height + 4, "the ruins open a way up on foot");
    }

    std::printf("every wall and column of the ground floor\n");
    w.b.rebuild();
    check(w.b.stats().standing == whole, "a rebuilt building is whole again");
    for (int k = 0; k < 28; k++)
    {
        const float a = float(k) / 28;
        const float round = a * 4;
        const float s = (round - std::floor(round)) * 2 - 1;
        const Vec3 at = round < 1   ? Vec3{s * 18, 3, 12.7f}
                        : round < 2 ? Vec3{18.7f, 3, -s * 12}
                        : round < 3 ? Vec3{-s * 18, 3, -12.7f}
                                    : Vec3{-18.7f, 3, s * 12};
        w.b.blast(at, 4.8f);
        w.run(.1f);
    }
    for (float x : {-6.2f, 6.2f})
    {
        for (float z : {-4.6f, 4.6f})
        {
            w.b.blast({x, 3, z}, 4.8f);
        }
    }
    w.run(32, talk);
    w.report(15);
    check(w.b.stats().standing < whole / 6, "without a ground floor, all of it comes down");
    check(w.b.stats().awake == 0, "the pile comes to rest");
    int counted = 0, high = 0;
    for (int i = 0; i < all; i++)
    {
        counted += w.b.state(i) >= 0;
        const bool up = w.b.state(i) >= 0 && w.b.pose(i).position.y > 17;
        // The tank and its legs may stand on the pile.
        high += up && w.map.building.slabs[size_t(w.b.chunks()[size_t(i)].slab)].stuff != Stuff::Steel;
        if (up && talk)
        {
            const Vec3 at = w.b.pose(i).position;
            const auto &slab = w.map.building.slabs[size_t(w.b.chunks()[size_t(i)].slab)];
            std::printf("  high: chunk %d of body %d, stuff %d, built at %.1f, now %.1f %.1f %.1f\n", i, w.b.state(i), int(slab.stuff),
                        double(w.b.chunks()[size_t(i)].centre.y), double(at.x), double(at.y), double(at.z));
        }
    }
    std::vector<int> sizes(size_t(all), 0);
    for (int i = 0; i < all; i++)
    {
        if (w.b.state(i) >= 0)
        {
            sizes[size_t(w.b.state(i))]++;
        }
    }
    std::sort(sizes.rbegin(), sizes.rend());
    std::printf("  largest parts:");
    int large = 0;
    for (int size : sizes)
    {
        large += size >= 12 ? size : 0;
        if (size >= 12)
        {
            std::printf(" %d", size);
        }
    }
    std::printf("\n");
    check(large > counted / 2, "most of what is left is in large parts");
    check(w.b.stats().bodies < 130, "and there are few of them");
    check(counted == w.b.stats().falling, "every loose chunk belongs to one body");
    check(high == 0, "and nothing is left hanging in the air");
    return failures;
}
