// The buildings of an arena: each one stands on its own, and a client that only
// listens ends up with the same ruins as the server.
#include "sim/physics.hpp"
#include "sim/world.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace lb;
namespace
{
int failures = 0;
void check(bool ok, const char *what)
{
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    failures += !ok;
}
double now()
{
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
} // namespace

int main(int argc, char **argv)
{
    const bool talk = argc > 1 && !std::strcmp(argv[argc - 1], "talk");
    const auto arena = argc > 1 && !std::strcmp(argv[1], "haneul") ? Arena::Haneul : Arena::Distrito;
    double t = double(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count());
    auto lap = [&](const char *what) {
        const double n = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
        std::printf("  %s: %.0f ms\n", what, n - t);
        t = n;
    };
    const auto map = MapData::loadArena(findAssets(), arena);
    lap("map");
    PhysicsWorld server(map);
    lap("first world");
    PhysicsWorld client(map);
    lap("second world");
    Structure &b = *server.structure(), &m = *client.structure();
    m.mirror();
    const size_t n = b.chunks().size();
    auto run = [&](float seconds, bool listen, Structure::Told &told) {
        float worst = 0, total = 0;
        size_t reliable = 0, loose = 0, largest = 0;
        const int ticks = int(seconds * 60);
        for (int i = 0; i < ticks; i++)
        {
            const double a = now();
            b.step(1 / 60.f);
            const float ms = float(now() - a);
            worst = std::max(worst, ms);
            total += ms;
            if (listen && i % 2 == 0)
            {
                for (const auto &p : b.news(told))
                {
                    reliable += p.size();
                    largest = std::max(largest, p.size());
                    if (!m.hear(p.data(), p.size()))
                    {
                        check(false, "a packet makes sense");
                    }
                }
                const auto p = b.motion(told);
                loose += p.size();
                m.follow(p.data(), p.size());
            }
            if (listen)
            {
                m.step(1 / 60.f);
            }
        }
        const auto s = b.stats();
        std::printf("  standing %d, falling %d in %d (%d awake), gone %d, load %.2f, %.2f ms mean, %.2f worst; "
                    "%.1f + %.1f KB/s, largest %zu\n",
                    s.standing, s.falling, s.bodies, s.awake, s.gone, double(s.load), double(total / float(ticks)),
                    double(worst), double(float(reliable) / seconds / 1000), double(float(loose) / seconds / 1000), largest);
    };
    Structure::Told told;
    std::printf("%zu chunks, left alone\n", n);
    run(std::getenv("LB_WAIT") ? float(std::atof(std::getenv("LB_WAIT"))) : 5, true, told);
    std::vector<int> fallen(map.building.yaw.size());
    std::vector<float> load(map.building.yaw.size());
    int lost = 0;
    for (size_t i = 0; i < n; i++)
    {
        const auto &slab = map.building.slabs[size_t(b.chunks()[i].slab)];
        if (slab.loose)
        {
            continue;
        }
        load[size_t(slab.site)] = std::max(load[size_t(slab.site)], b.load(int(i)));
        if (b.state(int(i)) != Structure::Standing)
        {
            fallen[size_t(slab.site)]++;
            if (lost++ < 12)
            {
                const Vec3 c = b.chunks()[i].centre;
                std::printf("  fell: site %d slab %d at %.1f %.1f %.1f\n", slab.site, b.chunks()[i].slab, double(c.x),
                            double(c.y), double(c.z));
            }
        }
    }
    for (size_t i = 0; talk && i < n; i++)
    {
        const auto &chunk = b.chunks()[i];
        const auto &slab = map.building.slabs[size_t(chunk.slab)];
        if (!slab.loose && b.load(int(i)) > .7f)
        {
            const Vec3 c = Mat3::rotationY(-map.building.yaw[size_t(slab.site)]) * chunk.centre;
            std::printf("  strained %.2f: site %d slab %d at %.1f %.1f %.1f in its axes\n", double(b.load(int(i))), slab.site,
                        chunk.slab, double(c.x), double(c.y), double(c.z));
        }
    }
    for (size_t s = 0; s < load.size(); s++)
    {
        if (talk || fallen[s] || load[s] > .8f)
        {
            std::printf("  site %zu: load %.2f, fallen %d\n", s, double(load[s]), fallen[s]);
        }
    }
    check(lost == 0, "every building stands on its own");
    if (std::getenv("LB_WAIT"))
    {
        return failures; // only that
    }

    std::vector<Vec3> was; // what still falls is seen where it was one packet ago
    auto same = [&](const Structure &x) {
        int off = 0;
        float far = 0;
        for (size_t i = 0; i < n; i++)
        {
            const int p = b.state(int(i)), q = x.state(int(i));
            off += (p < 0 || q < 0) ? p != q : false;
            if (p >= 0 && q >= 0 && (was.empty() || distance(was[i], b.pose(int(i)).position) < .01f))
            {
                far = std::max(far, distance(b.pose(int(i)).position, x.pose(int(i)).position));
            }
        }
        std::printf("  %d chunks differ, the furthest %.2f away\n", off, double(far));
        return off == 0 && far < .3f;
    };
    // The foot of three buildings at once.
    std::vector<Vec3> targets;
    for (const auto &s : map.building.slabs)
    {
        const Vec3 at = s.corner + s.u * (s.width / 2) + s.v * 2;
        if (s.v.y > .9f && at.y < 4 && !s.loose && (s.site == 0 || s.site == 1 || s.site == 2))
        {
            targets.push_back(at);
        }
    }
    std::printf("rockets on %zu walls\n", targets.size());
    for (size_t i = 0; i < targets.size(); i += 2)
    {
        b.blast(targets[i], 4.8f);
        run(.3f, true, told);
    }
    run(22, true, told);
    for (int more = 0; more < 20 && b.stats().awake > 0; more++)
    {
        run(2, true, told); // a large one may take longer to come to rest
    }
    for (size_t i = 0; i < n; i++)
    {
        was.push_back(b.state(int(i)) >= 0 ? b.pose(int(i)).position : Vec3{});
    }
    run(.04f, true, told);
    check(b.stats().standing < int(n) - 300, "a building without its foot comes down");
    check(same(m), "the client sees the same ruins");
    was.clear();
    PhysicsWorld third(map);
    third.structure()->mirror();
    Structure::Told fresh;
    size_t dump = 0;
    for (const auto &p : b.news(fresh))
    {
        dump += p.size();
        check(third.structure()->hear(p.data(), p.size()), "a newcomer understands");
    }
    std::printf("  %zu bytes for a newcomer\n", dump);
    check(same(*third.structure()), "a newcomer sees them too");
    b.rebuild();
    run(1, true, told);
    check(same(m) && b.stats().gone == 0, "and a new round starts whole");
    return failures ? 1 : 0;
}
