#pragma once

#include "client/viewmodel.hpp"
#include "presentation/world.hpp"
#include "sim/world.hpp"
#include <array>
#include <functional>
#include <optional>
#include <vector>

namespace lb::gfx
{
struct Frame;
}

namespace lb::client
{
// The arms and the weapon of the local pilot, one frame at a time: what they do
// is decided here, and Renderer draws it.
class WeaponPresentation
{
public:
    // A round has left the barrel: the weapon kicks and throws out its case.
    void fired(Weapon weapon);
    // Turns the weapon over to look at it; anything else puts an end to it.
    void inspect();
    // What the weapon in hand has sounded like since the last time it was asked.
    std::vector<gfx::Foley> foley();
    // Where the end of the local barrel is on screen, from the eye; none in
    // third person or while there is no weapon in view.
    std::optional<Vec3> muzzle() const { return tip; }
    void prepare(gfx::Frame& frame, const gfx::ViewFits& fits, presentation::World& world);

private:
    gfx::ViewModel viewModel{};
    std::vector<gfx::ModelBatch> casings{};   // one for each weapon: a shell in flight outlives a change
    std::optional<int> inHands{};             // drawn now; the one before for an instant after a change
    float putAway = 0;                        // seconds of that instant
    float beamTurn = 0, beamRate = 0;         // of the emitter of the healing beam
    float viewWork = 0, viewGear = 0, viewDash = 0;
    int ejected = 0;                          // cases that have yet to come out
    Gear shownGear = Gear::Weapon;
    Task shownTask = Task::None;
    std::optional<Vec3> tip{};

    std::optional<gfx::WeaponPose> pose(const gfx::Frame& frame, const Fighter& me, int wanted, const gfx::WeaponFit& fit);
    void carry(const gfx::Frame& frame, const Fighter& me, float shown, gfx::WeaponPose& out) const;
    void work(const gfx::Frame& frame, const Fighter& me, float gear, gfx::WeaponPose& out) const;
    void eject(const gfx::Frame& frame, const gfx::WeaponPose& weapon, presentation::World& world);
};

// The body of a pilot as it lies on the floor, or null if it has not fallen.
using FallenBody = std::function<const rig::Pose*(int slot)>;

class MatchPresentation
{
public:
    WeaponPresentation weapon{};
    void prepare(gfx::Frame& frame, const gfx::ViewFits& fits, const FallenBody& fallen = {});

private:
    presentation::World world{};
    gfx::ModelBatch coinBatch{};
    std::vector<gfx::BodyInstance> bodies{};

    std::array<std::optional<Vec3>, kMaxPlayers> previousVelocity{};
    std::array<bool, heist::loots> previousShut{};
};
} // namespace lb::client
