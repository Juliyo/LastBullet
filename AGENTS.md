# Working on LastBullet

The current C++20 game lives in `src/`. `Desarrollo/` contains the original
2017 project and resources, not the implementation to extend.

## Before changing gameplay or rendering

Read the [architecture overview](docs/architecture/overview.md) to choose the
owner of the change. The migration is incremental: **existing code in the
renderer is not necessarily the pattern to copy**.

- If a change affects match outcomes, collision, prediction or replication,
  start in `src/sim/`, `src/game/` or `src/net/`. The authoritative world is
  **not** ECS-based. Do not mirror gameplay state in the presentation registry
  or change the network format as part of a cosmetic change.
- For a new cosmetic object with independent motion or lifetime, follow the
  [coin and casing examples](docs/architecture/presentation.md). Put the
  trigger in the client bridge, the behaviour in presentation and the draw
  calls in graphics. Keep first-person batches out of scene and shadow passes.
- Before extending `src/runtime/ecs/` or writing a system, read the
  [ECS guide](docs/architecture/ecs.md). Use the existing registry. During
  `forEach`, change values or queue `destroyLater`; flush outside iteration.
- Keep dependencies explicit. Prefer plain components and functions over
  global managers, new frameworks or a second ECS. Leave unrelated legacy
  features alone.

## Verify the change

Use the [build instructions](README.md#compilar) and the smallest relevant
tests. For ECS or presentation changes, run the [headless checks](docs/architecture/ecs.md#testing).
For visual migrations, also [compare scripted captures](docs/architecture/presentation.md#visual-regression-check).
The [visual parity skill](.github/skills/validate-visual-parity/SKILL.md) covers
comparing saved edits or committed revisions and investigating differences.
Update the guides if ownership, lifecycle or validation commands change.
