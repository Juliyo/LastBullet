#pragma once

#include "runtime/ecs/component_pool.hpp"
#include "runtime/ecs/entity_pool.hpp"

#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace lb::ecs
{
template <typename... Components>
class Registry
{
public:
    [[nodiscard]] Entity create()
    {
        return entities.create();
    }

    [[nodiscard]] bool alive(Entity entity) const
    {
        return entities.alive(entity);
    }

    template<typename T>
    T& add(Entity entity, T component)
    {
        if(!alive(entity))
        {
            throw std::invalid_argument("Cannot add a component to a dead entity");
        }

        return pool<T>().add(entity, std::move(component));
    }

    template<typename T>
    bool remove(Entity entity)
    {
        return pool<T>().remove(entity);
    }

    template<typename T>
    [[nodiscard]] bool has(Entity entity) const
    {
        return pool<T>().has(entity);
    }

    template<typename T>
    [[nodiscard]] T* tryGet(Entity entity)
    {
        return pool<T>().tryGet(entity);
    }
    
    template<typename T>
    [[nodiscard]] const T* tryGet(Entity entity) const
    {
        return pool<T>().tryGet(entity);
    }

    bool destroy(Entity entity)
    {
        if(!alive(entity))
        {
            return false;
        }

        (pool<Components>().remove(entity), ...);

        return entities.destroy(entity);
    }

    bool destroyLater(Entity entity)
    {
        if(!alive(entity))
        {
            return false;
        }

        pendingDestroy.push_back(entity);
        return true;
    }

    void flushDestroyed()
    {
        for(Entity entity : pendingDestroy)
        {
            destroy(entity);
        }
        pendingDestroy.clear();
    }

    template<typename First, typename... Rest, typename Fn>
    void forEach(Fn&& fn)
    {
        forEachImpl(fn, pool<First>(), pool<Rest>()...);
    }

    template<typename First, typename... Rest, typename Fn>
    void forEach(Fn&& fn) const
    {
        forEachImpl(fn, pool<First>(), pool<Rest>()...);
    }

private:

    template<typename T>
    ComponentPool<T>& pool()
    {
        return std::get<ComponentPool<T>>(pools);
    }

    template<typename T>
    const ComponentPool<T>& pool() const
    {
        return std::get<ComponentPool<T>>(pools);
    }

    template<typename Fn, typename FirstPool, typename... OtherPools>
    static void forEachImpl(Fn& fn, FirstPool& first, OtherPools&... others)
    {
        first.forEach([&](Entity entity, auto& component)
        {
            auto visit = [&](auto*... matches)
            {
                if(((matches != nullptr) && ...))
                {
                    fn(entity, component, *matches...);
                }
            };
            visit(others.tryGet(entity)...);
        });
    }

    EntityPool entities{};
    std::tuple<ComponentPool<Components>...> pools{};
    std::vector<Entity> pendingDestroy{};
};
} // namespace lb::ecs
