#include "presentation/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace lb::presentation
{
namespace
{
void moveCoins(Registry& entities, float dt)
{
    constexpr float gravity{16.0f};

    entities.forEach<CoinMotion, Position>(
        [dt](ecs::Entity, CoinMotion& coin, Position& position)
        {
            if(coin.resting)
            {
                return;
            }

            coin.velocity.y -= gravity * dt;
            position.value += coin.velocity * dt;
            coin.angle += (8.0f + coin.velocity.length()) * dt;

            const float ground = coin.floor + kCoinSize * 0.06f;
            if(position.value.y >= ground)
            {
                return;
            }

            position.value.y = ground;
            if(coin.velocity.y < -2.5f)
            {
                coin.velocity = coin.velocity * Vec3{0.45f, -0.32f, 0.45f};
            }
            else
            {
                coin.resting = true;
            }
        }
    );
}

void updateLifetimes(Registry& entities, float dt)
{
    entities.forEach<Lifetime>(
        [&](ecs::Entity entity, Lifetime& lifetime)
        {
            lifetime.age += dt;

            if(lifetime.age > lifetime.duration)
            {
                entities.destroyLater(entity);
            }
        }
    );
}

} // namespace

void World::update(float dt)
{
    dt = std::clamp(dt, 0.0f, 0.05f);

    moveCoins(entities, dt);
    updateLifetimes(entities, dt);

    entities.flushDestroyed();
}

void World::spawnCoinBurst(
    Vec3 head,
    Vec3 velocity,
    float floor,
    int seed)
{
    constexpr int burst = 72;
    constexpr std::size_t limit = 600;

    std::erase_if(coinOrder, [this](ecs::Entity entity)
    {
        return !entities.alive(entity);
    });

    std::uint32_t h = static_cast<std::uint32_t>(seed) * 2654435761u + 1013904223u;

    auto random = [&h]()
    {
        h ^= h << 13;
        h ^= h >> 17;
        h ^= h << 5;
        return static_cast<float>(h & 0xffffff) / static_cast<float>(0xffffff);
    };

    const Vec3 carry = velocity.flat() * 0.6f + Vec3{0, std::clamp(velocity.y, -2.f, 4.f) * 0.3f, 0};

    const float ground = std::isfinite(floor) && floor < head.y
        ? floor
        : head.y - 1.8f;

    for (int i = 0; i < burst; ++i)
    {
        if (coinOrder.size() == limit)
        {
            entities.destroy(coinOrder.front());
            coinOrder.pop_front();
        }

        CoinMotion motion{};

        const float angle = random() * 2.f * kPi;
        const float out = 0.7f + 2.4f * random();

        const Vec3 position = head + Vec3{
            (random() - 0.5f) * 0.3f,
            (random() - 0.5f) * 0.3f,
            (random() - 0.5f) * 0.3f
        };

        const float momentum = 0.75f + 0.5f * random();

        motion.velocity = carry * momentum + Vec3{
            std::cos(angle) * out,
            1.8f + 2.6f * random(),
            std::sin(angle) * out
        };

        motion.spin = Vec3{
            random() - 0.5f,
            random() - 0.5f,
            random() - 0.5f
        }.normalized();

        motion.angle = random() * 6.f;
        motion.yaw = random() * 2.f * kPi;
        motion.floor = ground;

        const auto coin = entities.create();

        entities.add<Position>(coin, {position});
        entities.add<CoinMotion>(coin, motion);
        entities.add<Lifetime>(coin, {.duration = 6.f});

        coinOrder.push_back(coin);
    }
}

void World::buildCoinBatch(
    Vec3 eye,
    std::string_view cityFolder,
    gfx::ModelBatch& out) const
{
    constexpr float fadeTime = 0.7f;

    out.instances.clear();

    out.modelPath = cityFolder;
    out.modelPath += "Coin.glb";

    entities.forEach<CoinMotion, Position, Lifetime>(
        [&](ecs::Entity,
            const CoinMotion& coin,
            const Position& position,
            const Lifetime& lifetime)
        {
            if (distance(position.value, eye) > 60.f)
            {
                return;
            }

            Mat3 basis = Mat3::rotationY(coin.yaw);

            if (!coin.resting)
            {
                basis = aboutAxis(coin.spin, coin.angle, basis);
            }

            const float fade = std::clamp(
                (lifetime.duration - lifetime.age) / fadeTime,
                0.f,
                1.f
            );

            const float size = kCoinSize * fade;

            out.instances.push_back({
                .position = position.value,
                .basis = basis,
                .scale = {size, size, size}
            });
        });
}

} // namespace lb::presentation
