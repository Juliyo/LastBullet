#pragma once

#include "runtime/ecs/entity.hpp"
#include <vector>

namespace lb::ecs
{
class EntityPool
{
public:
    [[nodiscard]] Entity create();
    bool destroy(Entity entity);
    [[nodiscard]] bool alive(Entity entity) const;
private:
    struct Slot
    {
        std::uint32_t generation{1};
        bool active{false};
    };

    std::vector<Slot> slots{};
    std::vector<std::uint32_t> freeIndices{};
};
} // namespace lb::ecs
