#include "presentation/world.hpp"

namespace lb::presentation
{
void World::spawnCasing(Vec3 fromEye, const CasingMotion& motion)
{
    const auto casing = entities.create();
    entities.add<Position>(casing, {fromEye});
    entities.add<CasingMotion>(casing, motion);
}

std::size_t World::casings() const
{
    std::size_t count = 0;
    entities.forEach<CasingMotion>([&](ecs::Entity, const CasingMotion&) { ++count; });
    return count;
}

void World::prepareCasings(float dt, Vec3 eye, std::span<gfx::ModelBatch> out)
{
    // Casings only age on visible weapon frames, including their launch frame.
    entities.forEach<CasingMotion, Position>(
        [&](ecs::Entity entity, CasingMotion& casing, Position& position) {
            casing.age += dt;
            casing.velocity.y -= casing.gravity * dt;
            position.value += casing.velocity * dt;
            casing.angle += casing.turn * dt;
            if (casing.age > casing.duration)
            {
                entities.destroyLater(entity);
            }
        });

    // The frame that crosses the lifetime boundary still shows the shell.
    for (auto& batch : out)
    {
        batch.instances.clear();
    }
    entities.forEach<CasingMotion, Position>(
        [&](ecs::Entity, const CasingMotion& casing, const Position& position) {
            out[static_cast<std::size_t>(casing.batch)].instances.push_back({
                .position = eye + position.value,
                .basis = aboutAxis(casing.spin, casing.angle, casing.basis),
                .scale = {casing.size, casing.size, casing.size}
            });
        });
    entities.flushDestroyed();
}
} // namespace lb::presentation
