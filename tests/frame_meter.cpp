#include "client/frame_meter.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using lb::client::FrameMeter;

namespace
{
void check(bool ok, const char *message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}
bool near(float a, float b)
{
    return std::abs(a - b) < .05f;
}
void run()
{
    FrameMeter m;
    check(m.size() == 0 && m.figures().fps == 0, "Starts empty");
    for (int i = 0; i < 50; i++)
    {
        m.add(10);
    }
    check(near(m.figures().fps, 100) && m.figures().low == 0, "No 1% low before a hundred frames");

    // Two frames in two hundred are slow: they are the slowest hundredth.
    m.clear();
    for (int i = 0; i < 200; i++)
    {
        m.add(i == 50 ? 40.f : i == 150 ? 60.f : 10.f);
    }
    for (int i = 0; i < 25; i++) // up to the next time the figures are worked out
    {
        m.add(10);
    }
    check(near(m.figures().low, 20), "1% low is the mean of the slowest frames");
    check(near(m.figures().worst, 60) && near(m.figures().median, 10), "Worst and median");
    check(m.figures().stutters == 2 && m.stutter(40) && !m.stutter(15), "Two stutters");

    // Even but slow is not a stutter, and old frames leave.
    for (size_t i = 0; i < FrameMeter::kKept + 10; i++)
    {
        m.add(i % 2 ? 33.f : 34.f);
    }
    check(m.size() == FrameMeter::kKept && m.figures().stutters == 0 && near(m.figures().worst, 34), "Old frames leave");
    check(near(m.ago(0), 33) && near(m.ago(1), 34), "The last frames in order");
}
} // namespace

int main()
{
    try
    {
        run();
        std::puts("Frame meter: OK");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
