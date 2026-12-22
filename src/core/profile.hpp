#pragma once
// LASTBULLET_BENCH: how long the parts of a frame take, and which of them fill
// the slowest ones. Costs a branch when it is off.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace lb::profile
{
enum Part : int
{
    Tick,
    Bots,
    WorldStep,
    Building,
    Bullet,
    Stress,
    Collide,
    Ghosts,
    Draw,
    RuinsUpdate,
    Pose,
    Shadows,
    Scene,
    EffectsPass,
    Hud,
    Swap,
    Wait,
    Parts
};
inline constexpr std::array<const char *, Parts> names = {
    "tick",   "  bots",     "  world", "    building", "      bullet", "      stress", "      collide", "  ragdolls",
    "render", "  ruins",    "  pose",  "  shadows",    "  scene",      "  effects",    "hud",           "swap",       "wait"};
inline const bool on = std::getenv("LASTBULLET_BENCH") != nullptr;
inline std::array<std::atomic<float>, Parts> now{};

struct Scope
{
    using Clock = std::chrono::steady_clock;
    Part part;
    Clock::time_point began;
    explicit Scope(Part p) : part(p)
    {
        if (on)
        {
            began = Clock::now();
        }
    }
    ~Scope()
    {
        if (on)
        {
            now[part].fetch_add(std::chrono::duration<float, std::milli>(Clock::now() - began).count(), std::memory_order_relaxed);
        }
    }
    Scope(const Scope &) = delete;
};

struct Frames
{
    struct Row
    {
        float ms;
        std::array<float, Parts> parts;
    };
    std::vector<Row> rows;
    std::chrono::steady_clock::time_point last{};
    void take(bool keep) // once a frame, always at the same point of it
    {
        const auto now_ = std::chrono::steady_clock::now();
        const float ms = std::chrono::duration<float, std::milli>(now_ - last).count();
        last = now_;
        Row r{ms, {}};
        for (int i = 0; i < Parts; i++)
        {
            r.parts[size_t(i)] = now[size_t(i)].exchange(0);
        }
        if (keep)
        {
            rows.push_back(r);
        }
    }
    void report()
    {
        if (rows.size() < 200)
        {
            return;
        }
        std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) { return a.ms > b.ms; });
        auto mean = [&](size_t n, int part) {
            double sum = 0;
            for (size_t i = 0; i < n; i++)
            {
                sum += part < 0 ? rows[i].ms : rows[i].parts[size_t(part)];
            }
            return sum / double(n);
        };
        const size_t all = rows.size(), one = all / 100, tenth = std::max<size_t>(1, all / 1000);
        std::printf("bench: %zu frames, %.0f FPS, 1%% low %.0f, 0.1%% low %.0f, worst %.1f ms, median %.2f ms\n", all, 1000 / mean(all, -1),
                    1000 / mean(one, -1), 1000 / mean(tenth, -1), rows[0].ms, rows[all / 2].ms);
        std::printf("%-16s %8s %8s %8s\n", "ms per frame", "all", "slow 1%", "0.1%");
        for (int p = -1; p < Parts; p++)
        {
            std::printf("%-16s %8.3f %8.3f %8.3f\n", p < 0 ? "frame" : names[size_t(p)], mean(all, p), mean(one, p), mean(tenth, p));
        }
        std::fflush(stdout);
    }
};
} // namespace lb::profile
