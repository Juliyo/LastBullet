#include "client/match_presentation.hpp"
#include "client/renderer.hpp"

#include <cstdio>
#include <stdexcept>

namespace
{
void check(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

void pumpCycle()
{
    lb::client::MatchPresentation presentation;
    lb::WorldState state;
    lb::MapData map;
    lb::gfx::ViewFits fits;
    lb::gfx::Frame frame{.state = &state, .map = &map, .local = 0};
    frame.camera.target.z = -1;
    frame.dt = 1.f / 60;
    frame.instantExposure = true;
    auto &me = state.fighters[0];
    me.active = true;
    me.arsenal.current = lb::Weapon::Shotgun;
    const float open = lb::spec(lb::Weapon::Shotgun).fireInterval * .47f;
    me.arsenal.cooldown = open;

    frame.reducedMotion = true;
    presentation.prepare(frame, fits);
    check(frame.weaponPose && !frame.weaponPose->action.spent && frame.viewModelBatches.size() == 1 &&
              frame.viewModelBatches.front().instances.empty(),
          "Reduced motion should suppress the pump");
    frame.reducedMotion = false;
    presentation.prepare(frame, fits);
    check(frame.weaponPose->action.spent && frame.viewModelBatches.front().instances.size() == 1,
          "Opening the chamber must eject one shell");
    check(frame.modelBatches.size() == 1 && frame.modelBatches.front().instances.empty(),
          "A first-person shell leaked into the scene or shadows");
    const auto first = frame.viewModelBatches.front().instances.front().position;

    frame.scoped = true;
    frame.dt = 1.f;
    presentation.prepare(frame, fits);
    check(!frame.weaponPose && frame.viewModelBatches.empty(), "Hidden weapon left a stale submission");
    frame.scoped = false;
    frame.dt = 0;
    presentation.prepare(frame, fits);
    check(frame.viewModelBatches.size() == 1 && frame.viewModelBatches.front().instances.size() == 1 &&
              frame.viewModelBatches.front().instances.front().position == first,
          "Scoped frame advanced the shell or an open chamber ejected twice");

    me.arsenal.cooldown = 0;
    presentation.prepare(frame, fits);
    check(!frame.weaponPose->action.spent, "Closing the chamber did not rearm ejection");
    me.arsenal.cooldown = open;
    presentation.prepare(frame, fits);
    check(frame.viewModelBatches.front().instances.size() == 2, "Next pump did not eject another shell");

    presentation = lb::client::MatchPresentation{};
    presentation.prepare(frame, fits);
    check(frame.viewModelBatches.front().instances.size() == 1, "Match reset retained shells or the pump latch");
    frame.state = nullptr;
    presentation.prepare(frame, fits);
    check(!frame.weaponPose && frame.modelBatches.empty() && frame.viewModelBatches.empty(),
          "Menu inherited match submissions");
}
} // namespace

int main()
{
    try
    {
        pumpCycle();
        std::puts("Weapon presentation tests passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
