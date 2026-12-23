#pragma once

#include "client/equipment.hpp"
#include "presentation/world.hpp"
#include "sim/world.hpp"
#include <array>
#include <optional>

namespace lb::gfx
{
struct Frame;
}

namespace lb::client
{
class WeaponPresentation
{
public:
    void kick(float amount);
    void prepare(gfx::Frame& frame, const gfx::ViewFits& fits, presentation::World& world);

private:
    gfx::ModelBatch casingBatch{};
    bool shellOut = false;
    float recoil = 0, bob = 0, sway = 0, lower = 0;
    Vec3 lastForward{};
    float lagYaw = 0, lagPitch = 0;
    Weapon shownWeapon = Weapon::Pistol;
    bool shownHealer = false;
    float viewStride = 0, viewSprint = 0, viewWork = 0, viewGear = 0, viewDash = 0;
    Gear shownGear = Gear::Weapon;
    Task shownTask = Task::None;

    gfx::WeaponPose pose(const gfx::Frame& frame, const Fighter& me, const gfx::WeaponFit& gun);
};

class MatchPresentation
{
public:
    WeaponPresentation weapon{};
    void prepare(gfx::Frame& frame, const gfx::ViewFits& fits);

private:
    presentation::World world{};
    gfx::ModelBatch coinBatch{};

    std::array<std::optional<Vec3>, kMaxPlayers> previousVelocity{};
};
} // namespace lb::client
