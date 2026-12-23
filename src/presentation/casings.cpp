#include "presentation/world.hpp"

namespace lb::presentation
{
void World::spawnCasing(Vec3 position, const CasingMotion& motion)
{
    const auto casing = entities.create();
    entities.add<Position>(casing, {position});
    entities.add<CasingMotion>(casing, motion);
}

void World::prepareCasings(float dt, gfx::ModelBatch& out)
{
    // Casings only age on visible weapon frames, including their launch frame.
    entities.forEach<CasingMotion, Position>(
        [&](ecs::Entity entity, CasingMotion& casing, Position& position) {
            casing.age += dt;
            casing.velocity.y -= casing.gravity * dt;
            position.value += casing.velocity * dt;
            casing.angle += 9.f * dt;
            if (casing.age > .9f)
            {
                entities.destroyLater(entity);
            }
        });

    // The frame that crosses the lifetime boundary still shows the shell.
    out.modelPath = "art/equipment/Cartridge.glb";
    out.instances.clear();
    entities.forEach<CasingMotion, Position>(
        [&](ecs::Entity, const CasingMotion& casing, const Position& position) {
            out.instances.push_back({
                .position = position.value,
                .basis = aboutAxis(casing.spin, casing.angle, casing.basis),
                .scale = {casing.size, casing.size, casing.size}
            });
        });
    entities.flushDestroyed();
}
} // namespace lb::presentation
