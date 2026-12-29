#include "client/match_presentation.hpp"
#include "client/renderer.hpp"

namespace lb::client
{
void MatchPresentation::prepare(gfx::Frame& frame, const gfx::ViewFits& fits, const FallenBody& fallen)
{
    frame.modelBatches = {};
    frame.bodies = {};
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

            // Back in play elsewhere: its body stays where it fell. Revived on
            // the spot, it gets up instead.
            const rig::Pose* body = fallen ? fallen(i) : nullptr;
            if (body && distance((*body)[rig::Chest].centre, fighter.chest()) > 5)
            {
                world.leaveBody(*body, fighter.skin);
            }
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

    // The box comes out of its vault among coins.
    for (size_t i = 0; heist && i < frame.state->match.heist.loot.size(); ++i)
    {
        const auto& loot = frame.state->match.heist.loot[i];
        const bool shut = loot.status == LootStatus::Locked;

        if (previousShut[i] && loot.status == LootStatus::Loose && frame.physics)
        {
            const Vec3 top = frame.state->vault(*frame.map, static_cast<int>(i)).position + Vec3{0, 2.9f, 0};

            for (int k = 0; k < 3; ++k)
            {
                world.spawnCoinBurst(top + Vec3{0, .3f * k, 0}, Vec3{0, 5.f + 2.f * k, 0}, top.y - 2.9f,
                                     static_cast<int>(frame.time * 60) + k * 131);
            }
        }

        previousShut[i] = shut;
    }

    const auto& eye = frame.camera.position;

    world.buildCoinBatch( {eye.x, eye.y, eye.z}, gfx::cityFolder(frame), coinBatch);
    frame.modelBatches = {&coinBatch, 1};

    world.buildBodies(bodies);
    frame.bodies = bodies;

    weapon.prepare(frame, fits, world);
}
} // namespace lb::client
