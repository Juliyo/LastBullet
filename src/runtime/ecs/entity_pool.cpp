#include "runtime/ecs/entity_pool.hpp"
#include <limits>
#include <stdexcept>

namespace lb::ecs
{
Entity EntityPool::create()
{
    std::uint32_t index{};
    if (freeIndices.empty())
    {
        if (slots.size() >= std::numeric_limits<std::uint32_t>::max())
        {
            throw std::runtime_error("EntityPool has reached its maximum capacity.");
        }

        index = static_cast<std::uint32_t>(slots.size());
        slots.emplace_back();
    }
    else
    {
        index = freeIndices.back();
        freeIndices.pop_back();
    }
    auto& slot = slots[index];
    slot.active = true;

    return Entity{index, slot.generation};
}

bool EntityPool::destroy(Entity entity)
{
    if (!alive(entity))
    {
        return false;
    }

    auto& slot = slots[entity.index];

    if (slot.generation != std::numeric_limits<std::uint32_t>::max())
    {
        freeIndices.push_back(entity.index);
        ++slot.generation;
    }

    slot.active = false;

    return true;
}

bool EntityPool::alive(Entity entity) const
{
    if (entity.index >= slots.size())
    {
        return false;
    }

    const auto& slot = slots[entity.index];

    return slot.active && slot.generation == entity.generation;
}
} // namespace lb::ecs
