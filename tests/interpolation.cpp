// What the eye follows: the distance a pilot covers from one drawn frame to
// the next has to match its speed at any refresh rate and on a poor network.
#include "game/interpolation.hpp"
#include <cstdio>
#include <stdexcept>
using namespace lb;

namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}
WorldState runner(uint32_t tick, float speed = tuning::runSpeed)
{
    WorldState s;
    s.tick = tick;
    auto &f = s.fighters[1];
    f.active = true;
    f.name = "Vega";
    f.motor.grounded = true;
    f.motor.velocity = {speed, 0, 0};
    f.motor.position = {speed * kTickDt * float(tick), 0, 0};
    f.yaw = wrapAngle(3.f + .02f * float(tick));
    return s;
}

// Ratio between the largest error of a frame step and the ideal step.
float unevenness(int hz, bool blend)
{
    WorldState before = runner(100), after = runner(101), shown;
    uint32_t tick = 101;
    double accumulator = 0;
    const double dt = 1. / hz;
    float worst = 0, last = 0;
    for (int frame = 0; frame < hz * 2; frame++)
    {
        for (accumulator += dt; accumulator >= kTickDt; accumulator -= kTickDt)
        {
            before = after;
            after = runner(++tick);
        }
        blendStates(before, after, blend ? float(accumulator / kTickDt) : 1.f, kTickDt, shown);
        float x = shown.fighters[1].motor.position.x;
        if (frame > 2)
        {
            float ideal = tuning::runSpeed * float(dt);
            worst = std::max(worst, std::abs(x - last - ideal) / ideal);
        }
        last = x;
    }
    return worst;
}

void frames()
{
    for (int hz : {60, 75, 144, 165, 240})
    {
        float old = unevenness(hz, false), now = unevenness(hz, true);
        std::printf("  %3d Hz: step error %.0f %% without blending, %.2f %% with it\n", hz, 100 * old, 100 * now);
        check(now < .01f, "uneven motion between ticks");
    }
}

void discontinuities()
{
    auto a = runner(10), b = runner(11);
    WorldState out;
    blendStates(a, b, .5f, kTickDt, out);
    check(std::abs(wrapAngle(out.fighters[1].yaw - wrapAngle(3.f + .02f * 10.5f))) < .001f, "wrong turn");
    b.fighters[1].portalTurn = true;
    blendStates(a, b, .5f, kTickDt, out);
    check(distance(out.fighters[1].motor.position, b.fighters[1].motor.position) < 1e-5f, "smeared portal");
    b = runner(11);
    a.fighters[1].health = 0;
    blendStates(a, b, .5f, kTickDt, out);
    check(distance(out.fighters[1].motor.position, b.fighters[1].motor.position) < 1e-5f, "smeared respawn");
    b.projectiles.push_back({7, 1, {10, 0, 0}, {60, 0, 0}, 0});
    blendStates(a, b, 0, kTickDt, out);
    check(std::abs(out.projectiles[0].position.x - 9.f) < .001f, "rocket not at the muzzle");
}

// Snapshots every two ticks that arrive up to 35 ms late, 6 % never do.
void network()
{
    Random random(5);
    SnapshotBuffer buffer;
    struct Packet
    {
        double arrival;
        uint32_t tick;
    };
    std::vector<Packet> wire;
    for (uint32_t tick = 2; tick < 2400; tick += 2)
    {
        if (random.unit() > .06f)
        {
            wire.push_back({double(tick) + 3 + double(random.range(0, 2.1f)), tick});
        }
    }
    float worst = 0, last = 0;
    size_t next = 0;
    for (int tick = 0; tick < 2400; tick++)
    {
        while (next < wire.size() && wire[next].arrival <= tick)
        {
            buffer.push(runner(wire[next++].tick));
        }
        buffer.advance();
        Fighter f = runner(1).fighters[1];
        buffer.sample(1, f);
        float x = f.motor.position.x, ideal = tuning::runSpeed * kTickDt;
        if (tick > 120)
        {
            worst = std::max(worst, std::abs(x - last - ideal) / ideal);
            check(x < tuning::runSpeed * kTickDt * float(tick), "playback ahead of the server");
        }
        last = x;
    }
    std::printf("  network with jitter and loss: step error %.1f %%\n", 100 * worst);
    check(worst < .12f, "uneven motion over the network");
}
} // namespace

int main()
{
    try
    {
        frames();
        discontinuities();
        network();
        std::puts("interpolation ok");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
