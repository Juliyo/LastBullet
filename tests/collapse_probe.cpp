// What a collapse costs: LB_HANEUL=folder collapse_probe site "x y z;x y z..."
#include "sim/physics.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace lb;
int main(int argc, char **argv)
{
    const auto map = MapData::loadArena(findAssets(), Arena::Haneul);
    PhysicsWorld w(map);
    Structure &b = *w.structure();
    std::vector<int> per(map.building.yaw.size());
    for (const auto &c : b.chunks())
        per[size_t(map.building.slabs[size_t(c.slab)].site)]++;
    for (int n : per)
        std::printf("%d ", n);
    std::printf("chunks per site\n");
    std::vector<Vec3> at;
    for (char *p = argc > 1 ? argv[1] : nullptr; p && *p;)
    {
        Vec3 v;
        v.x = std::strtof(p, &p), v.y = std::strtof(p, &p), v.z = std::strtof(p, &p);
        at.push_back(v);
        while (*p == ';' || *p == ' ')
            p++;
    }
    // The lowest point of the largest loose part, and what is under it.
    auto largest = [&] {
        std::vector<int> size(1000);
        for (size_t c = 0; c < b.chunks().size(); c++)
            if (b.state(int(c)) >= 0)
                size[size_t(b.state(int(c)))]++;
        const int k = int(std::max_element(size.begin(), size.end()) - size.begin());
        float fell = 0;
        for (size_t c = 0; c < b.chunks().size(); c++)
            if (b.state(int(c)) == k)
                fell += (b.chunks()[c].centre.y - b.pose(int(c)).position.y) / float(size[size_t(k)]);
        std::printf("       largest part: %d chunks, %.2f down\n", size[size_t(k)], double(fell)); // floating?
    };
    size_t next = 0;
    double phys = 0, ana = 0, all = 0, worst = 0;
    for (int t = 1; t <= 60 * 26; t++)
    {
        if (t % 36 == 0 && next < at.size())
            b.blast(at[next++], 4.8f);
        const auto a = std::chrono::steady_clock::now();
        b.step(1 / 60.f);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        const auto s = b.stats();
        phys += double(s.physicsMs), ana += double(s.analysisMs), all += ms, worst = std::max(worst, ms);
        // Who keeps moving, once the dust has settled.
        static std::vector<Vec3> was;
        if (std::getenv("LB_WHO") && t >= 60 * 24 - 1)
        {
            std::vector<Vec3> now(b.chunks().size());
            std::vector<std::pair<float, int>> fast;
            std::vector<int> size(1000);
            for (size_t c = 0; c < now.size(); c++)
            {
                if (b.state(int(c)) < 0)
                    continue;
                size[size_t(b.state(int(c)))]++;
                now[c] = b.pose(int(c)).position;
                if (!was.empty())
                    fast.push_back({distance(was[c], now[c]) * 60, int(c)});
            }
            std::sort(fast.rbegin(), fast.rend());
            std::vector<int> told;
            for (auto [v, c] : fast)
            {
                const int o = b.state(c);
                if (std::find(told.begin(), told.end(), o) != told.end() || told.size() > 24)
                    continue;
                told.push_back(o);
                const auto &sl = map.building.slabs[size_t(b.chunks()[size_t(c)].slab)];
                std::printf("   body %d of %d: %.2f/s, %.1f x %.1f x %.1f of %d, at %.1f %.1f %.1f\n", o, size[size_t(o)], double(v), double(sl.width), double(sl.height), double(sl.depth),
                            int(sl.stuff), double(now[size_t(c)].x), double(now[size_t(c)].y), double(now[size_t(c)].z));
            }
            was = now;
            if (t > 60 * 24)
                return 0;
        }
        if (t % 120 == 0)
        {
            std::printf("%4.0f s: whole %5.1f, bullet %5.1f, stress %5.1f, worst %5.1f ms; standing %d, falling %d in %d (%d awake), gone %d, load %.2f\n", t / 60., all / 120,
                        phys / 120, ana / 120, worst, s.standing, s.falling, s.bodies, s.awake, s.gone, double(s.load));
            phys = ana = all = worst = 0;
            largest();
        }
    }
}
