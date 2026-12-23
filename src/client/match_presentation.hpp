#pragma once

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
class MatchPresentation
{
public:
    void prepare(gfx::Frame& frame);

private:
    presentation::World world{};
    gfx::ModelBatch coinBatch{};

    std::array<std::optional<Vec3>, kMaxPlayers> previousVelocity{};
    std::array<bool, heist::loots> previousShut{};
};
} // namespace lb::client
