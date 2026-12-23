#pragma once

#include <cstdint>

namespace lb::ecs
{
struct Entity
{
    std::uint32_t index{};
    std::uint32_t generation{};

    bool operator==(const Entity& other) const = default;
};

inline constexpr Entity nullEntity{};

} // namespace lb::ecs
