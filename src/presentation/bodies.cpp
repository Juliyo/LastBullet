#include "presentation/world.hpp"

#include <algorithm>

namespace lb::presentation
{
namespace
{
constexpr std::size_t kMaxBodies = 12;
constexpr float kBodyLife = 12.f; // seconds
constexpr float kSinkTime = 2.f;  // the last ones, sinking through the floor
constexpr float kSinkDepth = .6f;
} // namespace

void World::leaveBody(const rig::Pose& pose, int skin)
{
    std::size_t lying = 0;
    ecs::Entity oldest = ecs::nullEntity;
    float age = -1;
    std::as_const(entities).forEach<Body, Lifetime>([&](ecs::Entity entity, const Body&, const Lifetime& lifetime) {
        ++lying;
        if (lifetime.age > age)
        {
            oldest = entity;
            age = lifetime.age;
        }
    });
    if (lying >= kMaxBodies)
    {
        entities.destroy(oldest);
    }

    const auto body = entities.create();
    entities.add<Body>(body, {pose, skin});
    entities.add<Lifetime>(body, {.duration = kBodyLife});
}

void World::buildBodies(std::vector<gfx::BodyInstance>& out) const
{
    out.clear();
    entities.forEach<Body, Lifetime>([&](ecs::Entity, const Body& body, const Lifetime& lifetime) {
        const float sink = std::clamp((lifetime.age - (kBodyLife - kSinkTime)) / kSinkTime, 0.f, 1.f) * kSinkDepth;
        auto& shown = out.emplace_back(body.pose, body.skin);
        for (auto& bone : shown.pose)
        {
            bone.centre.y -= sink;
            bone.pivot.y -= sink;
        }
    });
}
} // namespace lb::presentation
