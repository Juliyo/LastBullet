# Using the LastBullet ECS

Use [Registry](../../src/runtime/ecs/registry.hpp) to own entities and their
components together. The registry provides storage and queries. The world
that owns it chooses when systems run and when to destroy entities.

## Register and compose

List each supported component type once in `ecs::Registry<T...>`. The
registry stores one pool per type in a tuple. Add a new cosmetic type to the
[presentation registry alias](../../src/presentation/world.hpp), not to the
generic runtime. Registering a type does not add it to every entity.

This standalone example shows the lifecycle. In game code, use the owning
world's registry rather than creating another one for each effect.

```cpp
#include "runtime/ecs/registry.hpp"

struct Position { float x; };
struct Velocity { float x; };
struct Lifetime { float remaining; };
using Registry = lb::ecs::Registry<Position, Velocity, Lifetime>;

void update(Registry &entities, float dt)
{
    entities.forEach<Velocity, Position>(
        [dt](lb::ecs::Entity, const Velocity &velocity, Position &position) {
            position.x += velocity.x * dt;
        });

    entities.forEach<Lifetime>([&](lb::ecs::Entity entity, Lifetime &life) {
        life.remaining -= dt;
        if (life.remaining <= 0)
        {
            entities.destroyLater(entity);
        }
    });
    entities.flushDestroyed();
}

int main()
{
    Registry entities;
    const auto id = entities.create();
    entities.add<Position>(id, {1.f});
    entities.add<Velocity>(id, {4.f});
    entities.add<Lifetime>(id, {1.f});
    update(entities, .5f);

    const Registry &view = entities;
    const auto *position = view.tryGet<Position>(id);
    if (!position || position->x != 3.f)
    {
        return 1;
    }
    entities.remove<Velocity>(id);
    update(entities, .5f);
    return entities.alive(id) ? 1 : 0;
}
```

The example uses a countdown. The shipping [coin effect](presentation.md)
instead tracks age and expires **after** its duration, preserving its final
frame. Reuse the existing `Lifetime` for effects with that behaviour.

## Handles and storage

- An [entity](../../src/runtime/ecs/entity.hpp) is an index and generation.
  `nullEntity` is invalid. The [entity pool](../../src/runtime/ecs/entity_pool.cpp)
  increments the generation before reusing a slot and retires the slot rather
  than wrapping. Store the whole handle, never just the index.
- Handles don't identify their registry. A handle from another registry or a
  previous match can have the same bits as a live one. Reset external handles
  when replacing their world.
- `add<T>` returns a reference and throws `std::invalid_argument` for a dead
  entity or occupied slot. To edit an existing component, use `tryGet<T>`
  and check for `nullptr`. `has<T>` tests membership. `remove<T>` returns
  `false` if absent and leaves the entity alive.
- A [component pool](../../src/runtime/ecs/component_pool.hpp) maps an entity
  index to a dense entry, then checks its full handle. Removal moves the last
  entry into the gap and repairs its sparse index. Components must support
  `noexcept` move assignment for removal. Move-only types are supported.
- **Don't retain references or pointers across structural changes to a pool.**
  Growth can reallocate; removal can put a different component at the same
  address. Reacquire through the entity handle. Dense order is not creation
  order: track order separately if it matters.

## Queries and destruction

`forEach<A, B>` scans **A** and looks up **B** for each owner. Put the more
selective pool first. Only complete matches reach the callback, with the
entity followed by component references in query order. A const registry
supplies const references. Use a const reference for any component a mutable
system only reads.

During a query, update values but don't add or remove components from
participating pools, destroy entities immediately or flush the queue. These
operations can invalidate iteration. The registry does not enforce this rule.

Use `destroyLater(id)` inside the query. The entity remains alive and visible
to later queries until `flushDestroyed()`. If an effect must stop participating
sooner, represent that in its state or change the system order. The owning
world flushes at a safe boundary, after iteration. `destroy(id)` removes all
components immediately outside iteration. It rechecks the generation, so a
duplicate queued request cannot destroy a replacement entity.

## Testing

Run from the repository root with CMake 3.28+, Ninja and a C++20 compiler.
These targets don't need game assets or a graphics context. Initial CMake
configuration may fetch dependencies.

```bash
cmake --preset relwithdebinfo
cmake --build --preset relwithdebinfo --target LastBulletECSTests LastBulletPresentationTests
ctest --test-dir cmake-build-relwithdebinfo -R '^(ecs|presentation)$' --no-tests=error --output-on-failure
```

Expect both tests to pass. Put generic storage and lifecycle regressions in
[tests/ecs.cpp](../../tests/ecs.cpp). Put effect behaviour, limits and
submission checks in [tests/presentation.cpp](../../tests/presentation.cpp).

For first-person trigger or frame changes, also run the client bridge test.
It requires `LB_CLIENT=ON` to build but opens no window and loads no assets.

```bash
cmake --build --preset relwithdebinfo --target LastBulletWeaponPresentationTests
ctest --test-dir cmake-build-relwithdebinfo -R '^weapon-presentation$' --no-tests=error --output-on-failure
```
