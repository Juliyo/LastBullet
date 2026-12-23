#pragma once

#include "core/math.hpp"
#include "runtime/ecs/registry.hpp"
#include "runtime/graphics/model_batch.hpp"

#include <deque>
#include <string_view>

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

using Registry = ecs::Registry<
    Position,
    Lifetime,
    CoinMotion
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

private:
    std::deque<ecs::Entity> coinOrder{};
};
} // namespace lb::presentation
