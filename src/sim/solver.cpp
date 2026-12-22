#include "sim/solver.hpp"

namespace lb::solver
{
namespace
{
#if defined(__x86_64__)
[[gnu::target("avx2,fma")]] void startWide(System &s, bool blank)
{
    begin(s, blank);
}
[[gnu::target("avx2,fma")]] bool advanceWide(System &s, int steps, float goal)
{
    return iterate(s, steps, goal);
}
const bool wide = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#endif
} // namespace

void start(System &s, bool blank)
{
#if defined(__x86_64__)
    if (wide)
    {
        return startWide(s, blank);
    }
#endif
    begin(s, blank);
}
bool advance(System &s, int steps, float goal)
{
#if defined(__x86_64__)
    if (wide)
    {
        return advanceWide(s, steps, goal);
    }
#endif
    return iterate(s, steps, goal);
}
} // namespace lb::solver
