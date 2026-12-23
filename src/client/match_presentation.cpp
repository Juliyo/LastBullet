#include "client/match_presentation.hpp"
#include "client/renderer.hpp"

namespace lb::client
{
void MatchPresentation::prepare(gfx::Frame& frame, const gfx::ViewFits& fits)
{
    frame.modelBatches = {};
    frame.weaponPose.reset();
    frame.viewModelBatches = {};

    if (!frame.state)
    {
        return;
    }

    world.update(frame.dt);

    const bool heist = frame.state->match.mode == GameMode::Heist;

    for (int i = 0; i < kMaxPlayers; ++i)
    {
        const auto& fighter = frame.state->fighters[i];
        auto& previous = previousVelocity[i];

        if (fighter.alive())
        {
            previous = fighter.motor.velocity;
            continue;
        }

        if (fighter.active && previous && heist && frame.physics)
        {
            const Vec3 head = fighter.eye() + Vec3{0, 0.12f, 0};

            const float floor = frame.physics->floorBelow(head, 40);

            const int seed = i * 7919 + static_cast<int>(frame.time * 60);

            world.spawnCoinBurst(
                head,
                *previous,
                floor,
                seed
            );
        }

        previous.reset();
    }

    const auto& eye = frame.camera.position;

    world.buildCoinBatch( {eye.x, eye.y, eye.z}, gfx::cityFolder(frame), coinBatch);
    frame.modelBatches = {&coinBatch, 1};
    weapon.prepare(frame, fits, world);
}
} // namespace lb::client
