#pragma once
// LASTBULLET_BENCH: how long the parts of a frame take, and which of them fill
// the slowest ones. Costs a branch when it is off.
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>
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
    RuinsEvents,
    RuinsTrack,
    RuinsPile,
    RuinsLumps,
    RuinsUpload,
    Pose,
    Follow,
    Shadows,
    ShadowFar,
    ShadowActors,
    Dress,
    Lights,
    Scene,
    EffectsPass,
    Hud,
    Swap,
    Wait,
    Card, // what the graphics card takes, some frames later: one for each stage of the renderer
    Parts = Card + 11
};
inline constexpr std::array<const char *, Parts> names = {
    "tick",   "  bots",     "  world", "    building", "      bullet", "      stress", "      collide", "  ragdolls",
    "render", "  ruins", "    events", "    track", "    pile", "    lumps", "    upload",
    "  pose",  "  follow", "  shadows", "    far", "    actors", "    dress", "  lights",   "  scene",      "  effects",    "hud",           "swap",       "wait",
    "card: pose",  "  shadows",    "  sky",      "  scene",        "  effects",      "  viewmodel", "  ssao+ssr",      "  post",
    "  far still", "  far moving", "  near still"};
inline const bool on = std::getenv("LASTBULLET_BENCH") != nullptr;
inline const bool card = on && std::atoi(std::getenv("LASTBULLET_BENCH")) == 2;
inline std::array<std::atomic<float>, Parts + 1> now{};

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
            now[size_t(part)].fetch_add(std::chrono::duration<float, std::milli>(Clock::now() - began).count(), std::memory_order_relaxed);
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
        if (const char *path = std::getenv("LASTBULLET_BENCH_LOG")) // every frame, in order
        {
            if (FILE *log = std::fopen(path, "w"))
            {
                std::fprintf(log, "frame");
                for (int p = 0; p < Card; p++)
                {
                    std::fprintf(log, ",%s", names[size_t(p)] + std::string_view(names[size_t(p)]).find_first_not_of(' '));
                }
                for (const Row &r : rows)
                {
                    std::fprintf(log, "\n%.3f", r.ms);
                    for (int p = 0; p < Card; p++)
                    {
                        std::fprintf(log, ",%.3f", r.parts[size_t(p)]);
                    }
                }
                std::fclose(log);
            }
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
        const size_t all = rows.size(), ten = all / 10, one = all / 100, tenth = std::max<size_t>(1, all / 1000);
        std::printf("bench: %zu frames, %.0f FPS, 1%% low %.0f, 0.1%% low %.0f, worst %.1f ms, median %.2f ms\n", all, 1000 / mean(all, -1),
                    1000 / mean(one, -1), 1000 / mean(tenth, -1), rows[0].ms, rows[all / 2].ms);
        auto beyond = [&](float ms) {
            return 100. * double(std::count_if(rows.begin(), rows.end(), [&](const Row &r) { return r.ms > ms; })) / double(all);
        };
        std::printf("bench: over 5 ms %.2f%%, over 8 ms %.2f%%, over 16 ms %.2f%% of the frames\n", beyond(5), beyond(8), beyond(16));
        std::printf("%-16s %8s %8s %8s %8s\n", "ms per frame", "all", "slow 10%", "1%", "0.1%");
        for (int p = -1; p < (card ? Parts : Card); p++)
        {
            std::printf("%-16s %8.3f %8.3f %8.3f %8.3f\n", p < 0 ? "frame" : names[size_t(p)], mean(all, p), mean(ten, p), mean(one, p), mean(tenth, p));
        }
        std::fflush(stdout);
    }
};
} // namespace lb::profile
