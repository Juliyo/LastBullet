#include "runtime/ecs/component_pool.hpp"
#include "runtime/ecs/entity_pool.hpp"
#include "runtime/ecs/registry.hpp"
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <type_traits>

using namespace lb::ecs;

namespace
{
void check(bool condition, const char *message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

void creation()
{
    EntityPool pool;
    const Entity first = pool.create();
    const Entity second = pool.create();

    check(first != second, "Live entities must have distinct handles");
    check(pool.alive(first) && pool.alive(second), "Creating a second entity invalidated the first");
}

void invalidHandles()
{
    EntityPool pool;
    const Entity live = pool.create();
    const Entity unknown{live.index + 1, live.generation};

    check(!pool.alive(nullEntity), "Null entity became live after creation");
    check(!pool.destroy(nullEntity), "Destroying the null entity succeeded");
    check(!pool.alive(unknown), "An unallocated slot was reported alive");
    check(!pool.destroy(unknown), "Destroying an unallocated slot succeeded");
    check(pool.alive(live), "Invalid destruction affected a live entity");
}

void recycling()
{
    EntityPool pool;
    const Entity original = pool.create();
    const Entity other = pool.create();

    check(pool.destroy(original), "Could not destroy a live entity");
    check(!pool.alive(original), "Destroyed entity is still alive");
    check(!pool.destroy(original), "Double destruction succeeded");

    const Entity replacement = pool.create();
    check(replacement.index == original.index, "The freed slot was not reused");
    check(replacement != original, "Reusing a slot did not change its generation");
    check(!pool.alive(original), "Reusing a slot revived a stale handle");
    check(!pool.destroy(original), "A stale handle destroyed its replacement");

    const Entity next = pool.create();
    check(next != replacement && next != other, "A live slot was allocated twice");
    check(pool.alive(replacement) && pool.alive(other), "Recycling invalidated a live entity");
}

void sparseComponents()
{
    ComponentPool<int> health;
    const Entity player{42, 1};
    const Entity gap{17, 1};

    check(health.tryGet(player) == nullptr, "Empty pool returned a component");
    health.add(player, 100) -= 25;
    const auto &view = health;
    check(view.size() == 1 && view.has(player), "Sparse insertion lost the component");
    const auto *value = view.tryGet(player);
    check(value && *value == 75, "The reference returned by add did not update the stored value");
    check(!view.has(gap) && !view.tryGet(gap) && !health.remove(gap), "A sparse gap contained a component");
}

void componentRecycling()
{
    EntityPool entities;
    ComponentPool<int> health;
    auto rejects = [&](Entity owner) {
        try
        {
            health.add(owner, 0);
            return false;
        }
        catch (const std::invalid_argument &)
        {
            return true;
        }
    };

    check(rejects(nullEntity), "Empty pool accepted the null entity");
    const Entity original = entities.create();
    check(!health.has(original), "New entity unexpectedly has health");
    health.add(original, 100);
    check(health.remove(original) && entities.destroy(original), "Could not retire the original entity");

    const Entity replacement = entities.create();
    health.add(replacement, 50);
    check(!health.has(original) && !health.tryGet(original), "Stale handle accessed the replacement's health");
    check(!health.remove(original), "Stale handle removed the replacement's health");

    check(rejects(replacement), "Accepted a duplicate component");
    check(rejects(original), "Stale handle overwrote an occupied slot");
    const auto *value = health.tryGet(replacement);
    check(health.size() == 1 && value && *value == 50, "Rejected insertion changed the existing component");
}

void componentRemoval()
{
    ComponentPool<std::unique_ptr<int>> pool;
    const Entity first{7, 1}, middle{2, 1}, last{19, 3};
    pool.add(first, std::make_unique<int>(10));
    pool.add(middle, std::make_unique<int>(20));
    pool.add(last, std::make_unique<int>(30));

    check(pool.remove(middle) && !pool.remove(middle), "Middle component was not removed exactly once");
    const auto *moved = pool.tryGet(last);
    check(pool.size() == 2 && moved && *moved && **moved == 30, "Moved component lost its owner or value");
    check(pool.remove(last), "Could not remove the moved component");
    const auto *remaining = pool.tryGet(first);
    check(remaining && *remaining && **remaining == 10, "Removal damaged an unrelated component");
    check(pool.remove(first) && pool.size() == 0 && !pool.has(first), "Final removal left a live component");
}

using Payload = std::unique_ptr<int>;
using TestRegistry = Registry<int, Payload>;

void registryComponents()
{
    TestRegistry registry;
    const Entity owner = registry.create();
    registry.add<int>(owner, 10);
    registry.add<Payload>(owner, std::make_unique<int>(20));

    auto *value = registry.tryGet<int>(owner);
    check(value != nullptr, "Could not access the registered component");
    *value += 5;
    const auto &view = registry;
    const auto *updated = view.tryGet<int>(owner);
    check(updated && *updated == 15, "Const lookup did not reflect a component update");

    check(registry.remove<int>(owner) && !view.has<int>(owner), "Component removal failed");
    const auto *payload = view.tryGet<Payload>(owner);
    check(view.alive(owner) && payload && *payload && **payload == 20, "Removal affected another component");
    check(registry.destroy(owner) && !view.has<Payload>(owner), "Destruction skipped a partially populated entity");
}

void registryDestruction()
{
    TestRegistry registry;
    const Entity original = registry.create();
    const Entity survivor = registry.create();
    registry.add<int>(original, 10);
    registry.add<Payload>(original, std::make_unique<int>(20));
    registry.add<int>(survivor, 30);

    check(registry.destroy(original) && !registry.alive(original), "Destroyed entity is still alive");
    check(!registry.has<int>(original) && !registry.tryGet<Payload>(original), "Destruction left orphan components");
    const auto *remaining = registry.tryGet<int>(survivor);
    check(remaining && *remaining == 30, "Destruction disturbed another entity's component");

    const Entity replacement = registry.create();
    check(replacement.index == original.index, "Expected the freed entity slot to be reused");
    registry.add<int>(replacement, 40);
    registry.add<Payload>(replacement, std::make_unique<int>(50));
    check(!registry.destroy(original) && !registry.remove<int>(original), "Stale handle modified the replacement");
    check(registry.alive(replacement) && registry.has<int>(replacement) && registry.has<Payload>(replacement),
          "Replacement lost components after stale handle operations");
}

void registryRejectsDeadOwners()
{
    TestRegistry registry;
    const Entity original = registry.create();
    check(registry.destroy(original), "Could not destroy an entity without components");
    const Entity replacement = registry.create();

    for (Entity invalid : {original, Entity{replacement.index + 1, 1}})
    {
        try
        {
            registry.add<int>(invalid, 10);
            throw std::runtime_error("Registry accepted a component for a stale or unallocated entity");
        }
        catch (const std::invalid_argument &)
        {
            check(!registry.has<int>(invalid), "Rejected insertion left an orphan component");
        }
    }
    registry.add<int>(replacement, 20);
    check(!registry.tryGet<int>(original), "Stale handle accessed the replacement's component");
}

void singleComponentQuery()
{
    TestRegistry registry;
    int visits = 0;
    registry.forEach<int>([&](Entity, int &) { ++visits; });
    check(visits == 0, "Empty query invoked its callback");

    const Entity first = registry.create();
    const Entity second = registry.create();
    registry.add<int>(first, 10);
    registry.add<int>(second, 20);
    registry.destroy(first);
    registry.forEach<int>([&](Entity owner, int &value) {
        check(owner == second, "Query returned the wrong owner after removal");
        ++value;
        ++visits;
    });
    const auto *updated = registry.tryGet<int>(second);
    check(visits == 1 && updated && *updated == 21, "Query did not update the surviving component exactly once");
}

struct Position
{
    int x;
};

struct Velocity
{
    int x;
};

void matchingComponents()
{
    Registry<Position, Velocity, Payload> registry;
    const Entity moving = registry.create();
    const Entity stationary = registry.create();
    const Entity other = registry.create();
    registry.add<Position>(moving, {10});
    registry.add<Position>(stationary, {20});
    registry.add<Position>(other, {30});
    registry.add<Velocity>(other, {3});
    registry.add<Velocity>(moving, {1});
    registry.add<Payload>(moving, std::make_unique<int>(42));
    registry.add<Payload>(stationary, std::make_unique<int>(17));

    registry.forEach<Position, Velocity>([](Entity, Position &pos, const Velocity &vel) { pos.x += vel.x; });
    const auto &view = registry;
    int positions = 0;
    view.forEach<Position>([&](Entity owner, const Position &pos) {
        const int expected = owner == moving ? 11 : owner == stationary ? 20 : 33;
        check(pos.x == expected, "Movement query mismatched components or updated a stationary entity");
        ++positions;
    });
    check(positions == 3, "Single-component query skipped or repeated a position");

    int matches = 0;
    view.forEach<Position, Payload, Velocity>([&](Entity owner, auto &pos, auto &payload, auto &vel) {
        static_assert(std::is_same_v<decltype(pos), const Position &>);
        static_assert(std::is_same_v<decltype(payload), const Payload &>);
        static_assert(std::is_same_v<decltype(vel), const Velocity &>);
        check(owner == moving && payload && *payload == 42, "Three-component query returned a partial match");
        ++matches;
    });
    check(matches == 1, "Expected exactly one entity with all three components");
}

void deferredDestruction()
{
    TestRegistry registry;
    const Entity first = registry.create();
    const Entity survivor = registry.create();
    const Entity last = registry.create();
    registry.add<int>(first, 1);
    registry.add<int>(survivor, 3);
    registry.add<int>(last, 1);
    registry.add<Payload>(first, std::make_unique<int>(42));

    registry.forEach<int>([&](Entity owner, int &remaining) {
        if (--remaining == 0)
        {
            check(registry.destroyLater(owner), "Could not queue a live entity during iteration");
        }
    });
    check(registry.alive(first) && registry.alive(last) && registry.has<Payload>(first),
          "Queueing destruction removed an entity or component before the flush");
    int visits = 0;
    registry.forEach<int>([&](Entity, const int &) { ++visits; });
    check(visits == 3, "Pending entities disappeared from subsequent queries");

    registry.flushDestroyed();
    check(!registry.alive(first) && !registry.alive(last), "Flush skipped a queued entity");
    check(!registry.has<int>(first) && !registry.has<Payload>(first) && !registry.has<int>(last),
          "Flush left orphan components");
    const auto *remaining = registry.tryGet<int>(survivor);
    check(registry.alive(survivor) && remaining && *remaining == 2, "Iteration skipped or damaged the survivor");
}

void deferredRecycling()
{
    TestRegistry registry;
    check(!registry.destroyLater(nullEntity), "Queued the null entity");
    const Entity original = registry.create();
    check(registry.destroyLater(original), "Could not queue an entity without components");
    check(registry.destroy(original), "Could not immediately destroy a queued entity");

    const Entity replacement = registry.create();
    check(replacement.index == original.index, "Expected the queued slot to be reused");
    registry.add<int>(replacement, 42);
    check(!registry.destroyLater(original), "Queued a stale handle");
    registry.flushDestroyed();
    const auto *value = registry.tryGet<int>(replacement);
    check(registry.alive(replacement) && value && *value == 42, "A pending request destroyed a recycled slot");

    registry.destroyLater(replacement);
    registry.destroyLater(replacement);
    registry.flushDestroyed();
    registry.flushDestroyed();
    check(!registry.alive(replacement), "Duplicate requests failed to destroy the entity");
    const Entity a = registry.create();
    const Entity b = registry.create();
    check(a != b && registry.alive(a) && registry.alive(b), "Duplicate requests recycled the same slot twice");
}
} // namespace

int main()
{
    try
    {
        creation();
        invalidHandles();
        recycling();
        sparseComponents();
        componentRecycling();
        componentRemoval();
        registryComponents();
        registryDestruction();
        registryRejectsDeadOwners();
        singleComponentQuery();
        matchingComponents();
        deferredDestruction();
        deferredRecycling();
        std::puts("ECS tests passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
