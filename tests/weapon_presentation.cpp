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

size_t shells(const lb::gfx::Frame &frame, lb::Weapon weapon)
{
    return frame.viewModelBatches.empty() ? 0 : frame.viewModelBatches[size_t(weapon)].instances.size();
}
size_t shells(const lb::gfx::Frame &frame)
{
    size_t all = 0;
    for (const auto &batch : frame.viewModelBatches)
    {
        all += batch.instances.size();
    }
    return all;
}

void ejection()
{
    using lb::Weapon;
    lb::client::MatchPresentation presentation;
    lb::WorldState state;
    lb::MapData map;
    lb::gfx::ViewFits fits;
    lb::gfx::Frame frame{.state = &state, .map = &map, .local = 0};
    frame.camera.target.z = -1;
    frame.camera.fovy = 60;
    frame.dt = 1.f / 60;
    frame.instantExposure = true;
    auto &me = state.fighters[0];
    me.active = true;
    me.arsenal.current = Weapon::Pistol;

    presentation.prepare(frame, fits);
    check(frame.weaponPose && frame.weaponPose->held == int(Weapon::Pistol) && shells(frame) == 0, "A weapon at rest threw out a shell");
    check(presentation.weapon.muzzle().has_value(), "The weapon in view has no muzzle");
    presentation.weapon.fired(Weapon::Pistol);
    presentation.prepare(frame, fits);
    check(shells(frame, Weapon::Pistol) == 1, "A shot must eject one shell");
    check(frame.modelBatches.size() == 1 && frame.modelBatches.front().instances.empty(),
          "A first-person shell leaked into the scene or shadows");
    presentation.prepare(frame, fits);
    check(shells(frame) == 1, "One shot ejected twice");
    const auto first = frame.viewModelBatches[size_t(Weapon::Pistol)].instances.front().position;

    frame.scoped = true;
    frame.dt = 1.f;
    presentation.weapon.fired(Weapon::Pistol);
    presentation.prepare(frame, fits);
    check(!frame.weaponPose && frame.viewModelBatches.empty() && !presentation.weapon.muzzle(), "Hidden weapon left a stale submission");
    frame.scoped = false;
    frame.dt = 0;
    presentation.prepare(frame, fits);
    check(shells(frame) == 2 && frame.viewModelBatches[size_t(Weapon::Pistol)].instances.front().position == first,
          "Hidden frame advanced the shell, or lost the one of a shot");

    // Shells in flight keep their own model when the weapon changes.
    me.arsenal.current = Weapon::Carbine;
    presentation.weapon.fired(Weapon::Carbine);
    presentation.prepare(frame, fits);
    check(frame.weaponPose->held == int(Weapon::Carbine) && shells(frame, Weapon::Pistol) == 2 && shells(frame, Weapon::Carbine) == 1,
          "Changing weapon lost or changed the shells in flight");
    for (int i = 0; i < 60; i++)
    {
        presentation.weapon.fired(Weapon::Carbine);
    }
    presentation.prepare(frame, fits);
    check(shells(frame) <= 25, "Too many shells at once");

    // The case of the shotgun is part of how its lever is worked: none flies out here.
    presentation = lb::client::MatchPresentation{};
    me.arsenal.current = Weapon::Shotgun;
    presentation.weapon.fired(Weapon::Shotgun);
    presentation.prepare(frame, fits);
    check(frame.weaponPose && shells(frame) == 0, "The shotgun threw out a second shell");
    me.arsenal.current = Weapon::Carbine;

    // Carrying something: no weapon, and no shells either.
    me.holding = 1;
    presentation.prepare(frame, fits);
    check(!frame.weaponPose && frame.viewModelBatches.empty(), "A pilot with a load still shows the weapon");
    me.holding = -1;

    presentation = lb::client::MatchPresentation{};
    presentation.prepare(frame, fits);
    check(shells(frame) == 0, "Match reset retained shells or shots");

    // The training range moves the weapon in the hands.
    const auto hip = frame.weaponPose->pose.gun.origin;
    fits[size_t(Weapon::Carbine)] = lb::gfx::weaponFit(Weapon::Carbine);
    fits[size_t(Weapon::Carbine)]->hip.x += .1f;
    presentation.prepare(frame, fits);
    check(lb::distance(hip, frame.weaponPose->pose.gun.origin) > .05f, "The fit of the training range is ignored");

    frame.state = nullptr;
    presentation.prepare(frame, fits);
    check(!frame.weaponPose && frame.modelBatches.empty() && frame.viewModelBatches.empty(),
          "Menu inherited match submissions");
}

// The bridge decides when a pilot leaves its body behind.
void bodies()
{
    lb::client::MatchPresentation presentation;
    lb::WorldState state;
    lb::MapData map;
    lb::gfx::ViewFits fits;
    lb::gfx::Frame frame{.state = &state, .map = &map};
    frame.dt = 1.f / 60;
    auto &pilot = state.fighters[3];
    pilot.active = true;
    pilot.skin = 2;
    pilot.health = 0;
    lb::rig::Pose pose{};
    pose[lb::rig::Chest].centre = pilot.chest();
    bool down = true;
    const auto prepare = [&] {
        presentation.prepare(frame, fits, [&](int slot) { return down && slot == 3 ? &pose : nullptr; });
    };

    prepare();
    check(frame.bodies.empty(), "A pilot still down has left a body");
    pilot.health = 100;
    pilot.motor.position.x += 2;
    prepare();
    check(frame.bodies.empty(), "A pilot revived on the spot left a body");
    pilot.motor.position.x += 40;
    prepare();
    check(frame.bodies.size() == 1 && frame.bodies[0].skin == 2, "A pilot back in play must leave its body");
    down = false; // drawing the frame takes it out of the pilot's hands
    prepare();
    check(frame.bodies.size() == 1, "The body left behind was lost, or repeated");
    presentation = lb::client::MatchPresentation{};
    prepare();
    check(frame.bodies.empty(), "Match reset retained bodies");
    down = true;
    prepare();
    frame.state = nullptr;
    prepare();
    check(frame.bodies.empty(), "Menu inherited bodies");
}
} // namespace

int main()
{
    try
    {
        ejection();
        bodies();
        std::puts("Weapon presentation tests passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
