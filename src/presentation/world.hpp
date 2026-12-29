#pragma once

#include "core/math.hpp"
#include "core/rig.hpp"
#include "runtime/ecs/registry.hpp"
#include "runtime/graphics/body_instance.hpp"
#include "runtime/graphics/model_batch.hpp"

#include <cstddef>
#include <deque>
#include <span>
#include <string_view>
#include <vector>

namespace lb::presentation
{
struct Position
{
    Vec3 value{};
};

struct Lifetime
{
    float duration{};
    float age{0.0f};
};

struct CoinMotion
{
    Vec3 velocity{};
    Vec3 spin{};
    float angle{0.0f};
    float floor{0.0f};
    float yaw{0.0f};
    bool resting{false};
};

inline constexpr float kCoinSize = 0.15f;

struct CasingMotion
{
    Vec3 velocity{}, spin{};
    Mat3 basis{};
    float size = 1, gravity = 0;
    float turn = 26;      // radians a second
    float duration = .8f; // seconds in flight
    int batch = 0;        // which model it is, among those the bridge submits
    float angle = 0, age = 0;
};

// A pilot's body, left where it fell once the pilot is back in play. It lies
// still, then sinks through the floor. Nothing collides with it.
struct Body
{
    rig::Pose pose{};
    int skin = 0;
};

using Registry = ecs::Registry<
    Position,
    Lifetime,
    CoinMotion,
    CasingMotion,
    Body
>;

struct World
{
    Registry entities{};

    void update(float dt);
    void spawnCoinBurst(
        Vec3 head,
        Vec3 velocity,
        float floor,
        int seed);
        
    void buildCoinBatch(
        Vec3 eye,
        std::string_view cityFolder,
        gfx::ModelBatch& out) const;

    // Its Position is kept from the eye, in the directions of the world.
    void spawnCasing(Vec3 fromEye, const CasingMotion& motion);
    std::size_t casings() const;
    void prepareCasings(float dt, Vec3 eye, std::span<gfx::ModelBatch> out);

    // The oldest one goes when there are too many.
    void leaveBody(const rig::Pose& pose, int skin);
    void buildBodies(std::vector<gfx::BodyInstance>& out) const;

private:
    std::deque<ecs::Entity> coinOrder{};
};
} // namespace lb::presentation
