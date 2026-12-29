#include "presentation/world.hpp"
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace lb::presentation;

namespace
{
void check(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

bool near(float actual, float expected)
{
    return std::abs(actual - expected) < 1e-5f;
}

void flight()
{
    World world;
    auto &entities = world.entities;
    const auto coin = entities.create();
    auto &position = entities.add<Position>(coin, {{0, 5, 0}});
    auto &motion = entities.add<CoinMotion>(coin, {.velocity = {3, 0.8f, 4}});

    world.update(-1.f);
    check(position.value == lb::Vec3{0, 5, 0} && motion.angle == 0, "Negative frame time moved the coin");

    world.update(1.f);
    check(near(motion.velocity.y, 0) && near(position.value.y, 5), "Gravity must apply before movement");
    check(near(position.value.x, .15f) && near(position.value.z, .2f), "Movement did not cap the frame at 50 ms");
    check(near(motion.angle, .65f), "Spin did not use the updated speed");
}

void groundContact()
{
    World world;
    auto &entities = world.entities;
    const auto coin = entities.create();
    auto &position = entities.add<Position>(coin, {{0, 2.01f, 0}});
    auto &motion = entities.add<CoinMotion>(coin, {.velocity = {2, -4, -1}, .floor = 2});

    world.update(.05f);
    check(near(position.value.y, 2.009f) && !motion.resting, "Hard impact did not bounce at the raised floor");
    check(near(motion.velocity.x, .9f) && near(motion.velocity.y, 1.536f) && near(motion.velocity.z, -.45f),
          "Bounce did not damp and reflect velocity");

    motion.velocity = {1, -1.7f, 0};
    world.update(.05f);
    check(motion.resting, "Impact at the bounce threshold should settle");
    const auto restingPosition = position.value;
    const auto restingAngle = motion.angle;
    world.update(.05f);
    check(position.value == restingPosition && motion.angle == restingAngle, "Resting coin moved or spun");
}

void expiration()
{
    World world;
    auto &entities = world.entities;
    const auto coin = entities.create();
    entities.add<Position>(coin, {});
    entities.add<CoinMotion>(coin, {.resting = true});
    entities.add<Lifetime>(coin, {.duration = .05f});
    const auto timer = entities.create();
    entities.add<Lifetime>(timer, {.duration = .01f});

    world.update(1.f);
    check(!entities.alive(timer), "Lifetime without coin motion did not expire");
    check(entities.alive(coin), "Coin expired at, rather than after, its duration");
    world.update(.01f);
    check(!entities.alive(coin) && !entities.has<Position>(coin) && !entities.has<CoinMotion>(coin),
          "Resting coin did not age or destruction was not flushed");
}

void coinBurst()
{
    World world;
    const lb::Vec3 head{10, 5, -3};
    world.spawnCoinBurst(head, {12, 0, 0}, std::numeric_limits<float>::quiet_NaN(), 42);

    int count = 0;
    world.entities.forEach<CoinMotion, Position, Lifetime>(
        [&](lb::ecs::Entity, const CoinMotion &motion, const Position &position, const Lifetime &life) {
            const auto offset = position.value - head;
            check(std::abs(offset.x) <= .15f && std::abs(offset.y) <= .15f && std::abs(offset.z) <= .15f,
                  "Coin spawned outside the burst area");
            check(near(motion.floor, 3.2f), "Missing floor did not fall back to the pilot's feet");
            check(!motion.resting && motion.velocity.x > 0 && motion.velocity.y > 0,
                  "Coin did not launch upwards with the pilot's momentum");
            check(life.age == 0 && life.duration == 6.f, "Coin spawned with an incorrect lifetime");
            ++count;
        });
    check(count == 72, "Expected 72 fully configured coins per burst");
}

void coinLimit()
{
    World world;
    for (int burst = 0; burst < 9; ++burst)
    {
        world.spawnCoinBurst({float(burst), 5, 0}, {}, 2.f, burst);
    }

    // Identify bursts by their spawn positions, not the dense pool's iteration order.
    std::array<int, 9> counts{};
    world.entities.forEach<CoinMotion, Position>([&](lb::ecs::Entity, const CoinMotion &motion, const Position &pos) {
        check(motion.floor == 2.f, "Coin ignored the supplied floor");
        ++counts.at(static_cast<std::size_t>(std::lround(pos.value.x)));
    });
    check(counts[0] == 24, "The ninth burst should evict 48 coins from the oldest burst");
    for (std::size_t i = 1; i < counts.size(); ++i)
    {
        check(counts[i] == 72, "The cap evicted a newer coin before an older one");
    }
}

void expiredCoinHandles()
{
    World world;
    auto &entities = world.entities;
    world.spawnCoinBurst({0, 5, 0}, {}, 0, 1);
    world.spawnCoinBurst({10, 5, 0}, {}, 0, 2);
    // Expire the newer burst first so stale handles aren't all at the front of the queue.
    entities.forEach<Position, Lifetime>([](lb::ecs::Entity, const Position &pos, Lifetime &life) {
        if (pos.value.x > 5)
        {
            life.duration = .01f;
        }
    });
    world.update(.05f);
    const auto unrelated = entities.create();
    entities.add<Position>(unrelated, {});
    for (int i = 0; i < 7; ++i)
    {
        world.spawnCoinBurst({0, 5, 0}, {}, 0, i);
    }
    int count = 0;
    entities.forEach<CoinMotion>([&](lb::ecs::Entity, const CoinMotion &) { ++count; });
    check(count == 576, "Expired handles reduced the capacity for new coins");
    check(entities.alive(unrelated), "Coin cleanup destroyed an unrelated entity in a recycled slot");
}

void coinBatchVisibility()
{
    World world;
    world.spawnCoinBurst({0, 5, 0}, {}, 0, 42);
    const auto &view = world;
    lb::gfx::ModelBatch batch;
    view.buildCoinBatch({}, "art/distrito/", batch);
    check(batch.instances.size() == 72, "Batch did not include every nearby coin");
    check(batch.modelPath == "art/distrito/Coin.glb", "Batch selected the wrong coin model");

    view.buildCoinBatch({}, "art/alameda/", batch);
    check(batch.instances.size() == 72, "Repeated submission accumulated instances");
    check(batch.modelPath == "art/alameda/Coin.glb", "Batch retained the previous arena's model");
    view.buildCoinBatch({100, 0, 0}, "art/alameda/", batch);
    check(batch.instances.empty(), "Culled coins remained in the reused batch");
}

void coinBatchTransform()
{
    World world;
    const auto coin = world.entities.create();
    world.entities.add<Position>(coin, {{61, 0, 0}});
    auto &motion = world.entities.add<CoinMotion>(
        coin, {.spin = {1, 0, 0}, .angle = lb::kPi / 2, .yaw = lb::kPi / 2});
    auto &life = world.entities.add<Lifetime>(coin, {.duration = 2.f, .age = 1.65f});

    lb::gfx::ModelBatch batch;
    world.buildCoinBatch({1, 0, 0}, "art/distrito/", batch);
    check(batch.instances.size() == 1, "Coin exactly 60 units from the eye was culled");
    const auto &instance = batch.instances.front();
    check(instance.position == lb::Vec3{61, 0, 0}, "Submission changed the coin's world position");
    check(near(lb::distance(instance.scale, {.075f, .075f, .075f}), 0), "Half-faded coin had the wrong scale");
    check(near(lb::distance(instance.basis.column(0), {0, 1, 0}), 0), "Coin spin must follow yaw");

    motion.resting = true;
    world.buildCoinBatch({1, 0, 0}, "art/distrito/", batch);
    check(batch.instances.size() == 1 && near(lb::distance(batch.instances.front().basis.column(0), {0, 0, -1}), 0),
          "Resting coin did not retain yaw without spin");
    check(life.age == 1.65f && motion.angle == lb::kPi / 2, "Building a batch advanced the simulation");
    world.buildCoinBatch({.99f, 0, 0}, "art/distrito/", batch);
    check(batch.instances.empty(), "Coin beyond the 60-unit cutoff was submitted");
}

void casingFlight()
{
    World world;
    std::array<lb::gfx::ModelBatch, 2> batches;
    world.spawnCasing({1, 2, 3}, {.velocity = {2, 1, 0}, .spin = {0, 0, 1},
                                .basis = lb::Mat3::rotationY(lb::kPi / 2), .size = .3f, .gravity = 2, .turn = 9, .batch = 1});
    world.prepareCasings(.1f, {10, 0, 0}, batches);
    check(batches[0].instances.empty() && batches[1].instances.size() == 1 && world.casings() == 1,
          "Expected one cartridge of its own model on the launch frame");
    const auto &shell = batches[1].instances.front();
    check(near(lb::distance(shell.position, {11.2f, 2.08f, 3}), 0), "Shell must move after gravity using the full delta, from the eye");
    check(near(lb::distance(shell.basis.column(2), {std::cos(.9f), std::sin(.9f), 0}), 0),
          "Tumble must rotate the initial weapon basis");
    check(shell.scale == lb::Vec3{.3f, .3f, .3f}, "Wrong shell scale");
    world.prepareCasings(0, {20, 0, 0}, batches);
    check(near(batches[1].instances.front().position.x, 21.2f), "A shell in flight must follow the eye");
}

void casingClock()
{
    World world;
    std::array<lb::gfx::ModelBatch, 1> batches;
    auto &batch = batches.front();
    world.spawnCasing({}, {.velocity = {1, 0, 0}, .spin = {0, 1, 0}, .duration = .9f});
    for (int i = 0; i < 30; ++i)
    {
        world.update(.05f);
    }
    const auto timer = world.entities.create();
    world.entities.add<Lifetime>(timer, {.duration = .01f});
    world.prepareCasings(.9f, {}, batches);
    check(batch.instances.size() == 1 && near(batch.instances.front().position.x, .9f),
          "World updates advanced a hidden casing");
    world.prepareCasings(.01f, {}, batches);
    check(batch.instances.size() == 1 && near(batch.instances.front().position.x, .91f),
          "Missing last frame on crossing the casing lifetime");
    world.prepareCasings(.01f, {}, batches);
    check(batch.instances.empty() && world.casings() == 0, "Expired casing remained in the reused batch");
    check(world.entities.alive(timer), "Weapon frames advanced a world lifetime");
}

lb::rig::Pose lying(float x)
{
    lb::rig::Pose pose{};
    for (auto &bone : pose)
    {
        bone.centre = bone.pivot = {x, 1, 0};
    }
    return pose;
}

void bodySinks()
{
    World world;
    std::vector<lb::gfx::BodyInstance> bodies;
    world.leaveBody(lying(3), 5);
    const auto age = [&](int frames) {
        for (int i = 0; i < frames; ++i)
        {
            world.update(.05f);
        }
        world.buildBodies(bodies);
    };
    age(0);
    check(bodies.size() == 1 && bodies[0].skin == 5 && bodies[0].pose[lb::rig::Head].centre == lb::Vec3{3, 1, 0},
          "A body must lie as its pilot fell");
    age(198); // 9.9 s
    check(bodies.size() == 1 && near(bodies[0].pose[lb::rig::Hips].centre.y, 1), "A body moved before its last seconds");
    age(22); // 11 s
    check(bodies.size() == 1 && std::abs(bodies[0].pose[lb::rig::Hips].centre.y - .7f) < .01f &&
              bodies[0].pose[lb::rig::Hips].pivot.y == bodies[0].pose[lb::rig::Hips].centre.y,
          "A body must sink whole at the end");
    world.buildBodies(bodies);
    check(bodies.size() == 1, "Submitting twice added a body");
    age(25);
    check(bodies.empty(), "An expired body is still submitted");
}

void bodyLimit()
{
    World world;
    std::vector<lb::gfx::BodyInstance> bodies;
    for (int i = 0; i < 14; ++i)
    {
        world.leaveBody(lying(float(i)), i);
        world.update(.01f);
    }
    world.buildBodies(bodies);
    check(bodies.size() == 12, "Wrong number of bodies at the limit");
    for (const auto &body : bodies)
    {
        check(body.skin >= 2, "The oldest bodies must go first");
    }
}
} // namespace

int main()
{
    try
    {
        flight();
        groundContact();
        expiration();
        coinBurst();
        coinLimit();
        expiredCoinHandles();
        coinBatchVisibility();
        coinBatchTransform();
        casingFlight();
        casingClock();
        bodySinks();
        bodyLimit();
        std::puts("Presentation tests passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
