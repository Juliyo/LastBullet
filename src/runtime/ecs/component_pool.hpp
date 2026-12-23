#pragma once

#include "runtime/ecs/entity.hpp"
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace lb::ecs
{
template<typename T>
class ComponentPool
{
public:
    T& add(Entity entity, T component)
    {
        if (entity.generation == 0)
        {
            throw std::invalid_argument("Cannot add a component to a null entity.");
        }

        if (entity.index >= sparse.size())
        {
            sparse.resize(static_cast<std::size_t>(entity.index) + 1, invalidIndex);
        }

        if (sparse[entity.index] != invalidIndex)
        {
            throw std::invalid_argument("Component slot already occupied");
        }

        dense.push_back({entity, std::move(component)});
        sparse[entity.index] = dense.size() - 1;

        return dense.back().component;
    }

    bool remove(Entity entity)
    {
        static_assert(std::is_nothrow_move_assignable_v<T>, "Components must support noexcept move assignment");
        const auto index = find(entity);

        if (index == invalidIndex)
        {
            return false;
        }

        const auto lastIndex = dense.size() - 1;
        if (index != lastIndex)
        {
            dense[index] = std::move(dense[lastIndex]);

            const Entity movedEntity = dense[index].entity;
            sparse[movedEntity.index] = index;
        }

        dense.pop_back();
        sparse[entity.index] = invalidIndex;

        return true;
    }

    [[nodiscard]] bool has(Entity entity) const
    {
        return find(entity) != invalidIndex;
    }

    [[nodiscard]] T* tryGet(Entity entity)
    {
        const auto index = find(entity);

        return index != invalidIndex ? &dense[index].component : nullptr;
    }

    [[nodiscard]] const T* tryGet(Entity entity) const
    {
        const auto index = find(entity);

        return index != invalidIndex ? &dense[index].component : nullptr;
    }

    [[nodiscard]] std::size_t size() const
    {
        return dense.size();
    }

    template<typename Fn>
    void forEach(Fn&& fn)
    {
        for(auto& entry : dense)
        {
            fn(Entity{entry.entity}, entry.component);
        }
    }

    template<typename Fn>
    void forEach(Fn&& fn) const
    {
        for(const auto& entry : dense)
        {
            fn(Entity{entry.entity}, entry.component);
        }
    }

private:
    struct Entry
    {
        Entity entity{};
        T component{};
    };

    static constexpr std::size_t invalidIndex = std::numeric_limits<std::size_t>::max();

    std::vector<Entry> dense{};
    std::vector<std::size_t> sparse{};

    [[nodiscard]] std::size_t find(Entity entity) const
    {
        if (entity.index >= sparse.size())
        {
            return invalidIndex;
        }

        const auto index = sparse[entity.index];
        if (index == invalidIndex)
        {
            return invalidIndex;
        }
        if (dense[index].entity != entity)
        {
            return invalidIndex;
        }

        return index;
    }
};
} // namespace lb::ecs
