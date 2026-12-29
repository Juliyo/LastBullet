#pragma once
// Even steps from one picture to the next. Left alone, the driver lets several
// frames wait in line and then holds the game in the middle of any of them: the
// time measured between two frames jumps although the screen shows them at an
// even rate, and what moves jumps with it.
#include "core/profile.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

extern "C" void *glfwGetProcAddress(const char *name);

namespace lb::client
{
class Pace
{
    using Fence = void *(*)(unsigned, unsigned);
    using Hold = unsigned (*)(void *, unsigned, uint64_t);
    using Drop = void (*)(void *);
    using Many = void (*)(int, unsigned *);
    using Stamp = void (*)(unsigned, unsigned);
    using Read = void (*)(unsigned, unsigned, uint64_t *);
    Fence fence = nullptr;
    Hold hold = nullptr;
    Drop drop = nullptr;
    void *sent = nullptr; // the end of the frame before this one
    // LASTBULLET_BENCH: when the graphics card was done with each picture.
    static constexpr size_t kAsked = 8;
    Stamp stamp = nullptr;
    Read read = nullptr;
    std::array<unsigned, kAsked> ids{};
    size_t frames = 0, from = 0;
    std::vector<double> done;
    std::vector<float> steps;

  public:
    Pace()
    {
        fence = reinterpret_cast<Fence>(glfwGetProcAddress("glFenceSync"));
        hold = reinterpret_cast<Hold>(glfwGetProcAddress("glClientWaitSync"));
        drop = reinterpret_cast<Drop>(glfwGetProcAddress("glDeleteSync"));
        if (profile::on)
        {
            reinterpret_cast<Many>(glfwGetProcAddress("glGenQueries"))(int(kAsked), ids.data());
            stamp = reinterpret_cast<Stamp>(glfwGetProcAddress("glQueryCounter"));
            read = reinterpret_cast<Read>(glfwGetProcAddress("glGetQueryObjectui64v"));
        }
    }
    // Before handing over a picture: the one before must be done. The card always
    // has one to work on and never two in line, so that the wait is always here.
    void before()
    {
        if (sent && hold)
        {
            hold(sent, 1, 100'000'000); // GL_SYNC_FLUSH_COMMANDS_BIT, a tenth of a second at most
        }
        if (sent)
        {
            drop(sent);
            sent = nullptr;
        }
    }
    void after()
    {
        if (fence && hold && drop)
        {
            sent = fence(0x9117, 0); // GL_SYNC_GPU_COMMANDS_COMPLETE
        }
        if (stamp)
        {
            const size_t at = frames++ % kAsked;
            if (frames > kAsked)
            {
                uint64_t t = 0;
                read(ids[at], 0x8866, &t); // GL_QUERY_RESULT
                done.push_back(double(t) * 1e-6);
            }
            stamp(ids[at], 0x8E28); // GL_TIMESTAMP
        }
    }
    void step(float seconds) // what the world has gone forward for this picture
    {
        if (stamp)
        {
            steps.push_back(seconds);
        }
    }
    void watch() // the figures start here
    {
        from = steps.size();
    }
    void report() const
    {
        // steps[i] led to the picture i, and done[i] is when it was ready.
        std::vector<float> shown, off;
        for (size_t i = std::max<size_t>(1, from); i < std::min(done.size(), steps.size()); i++)
        {
            shown.push_back(float(done[i] - done[i - 1]));
            off.push_back(std::abs(steps[i] * 1000 - shown.back()));
        }
        if (shown.size() < 200)
        {
            return;
        }
        auto line_ = [](const char *name, std::vector<float> all) {
            std::sort(all.begin(), all.end());
            auto at = [&](double share) { return double(all[size_t(share * double(all.size() - 1))]); };
            std::printf("bench: %-34s median %.2f, 5%% %.2f, 95%% %.2f, 99%% %.2f, 99.9%% %.2f, worst %.2f ms\n", name,
                        at(.5), at(.05), at(.95), at(.99), at(.999), at(1));
        };
        line_("from a picture to the next", shown);
        line_("movement against the screen", off);
    }
};
} // namespace lb::client
