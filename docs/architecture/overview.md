# LastBullet architecture

Start with one question: **if the client never draws this object, should it
still affect the match?** A projectile that deals damage belongs in the
simulation. A coin that bounces after a Heist elimination belongs in
presentation. A weapon can need both: the simulation owns ammunition, while
the client owns the visible recoil.

## Current architecture

The [session](../../src/game/session.hpp) gives the client a common view of
a locally hosted or remote match. A host runs the authoritative `lb::World`.
A remote client predicts the local fighter and interpolates the other players.
The presentation layer observes the state being **displayed**; it does not
decide what happened in the match.

```text
Human input / bot decisions -> Commands -> Host simulation
                                              |
                               State, events and network snapshots
                                              |
                    Local or remote session -> Client application
                                                   |
                                      Displayed state + camera
                                                   |
                                           MatchPresentation
                                                   |
                                          Presentation world
                                                   |
                                      Model batches -> Renderer
```

This is the path for migrated effects, not a diagram of every client feature.
The renderer still reads match and physics data for legacy paths. Coins, bodies
left behind and first-person casings use the same presentation world but
different draw submissions. [WeaponPresentation](../../src/client/weapon_presentation.cpp)
prepares the local weapon pose and uses it to locate the ejection port.

## Where to make a change

| Concern | Owner | Boundary |
| --- | --- | --- |
| Entity handles, pools, queries, model batch data | [Runtime](../../src/runtime/) | No game modes, session state or graphics API calls. |
| Movement rules, damage, pickups, scoring, destruction | [Simulation](../../src/sim/world.hpp) | Authoritative state and fixed ticks. Must work on the dedicated server. |
| Bot decisions and navigation | [AI](../../src/ai/) | Drive fighters with commands; do not bypass simulation rules. |
| Host/remote coordination, prediction and interpolation | [Game](../../src/game/) | Keep the displayed view distinct from authoritative state. |
| Snapshot encoding and transport | [Network](../../src/net/) | Preserve wire compatibility; registry indices aren't network IDs. |
| Frame orchestration, match transitions and input | [Application](../../src/client/app.cpp) | Coordinate existing systems, don't implement new effect simulations here. |
| Translating match state into cosmetic effects | [Client bridge](../../src/client/match_presentation.cpp) | Read the final frame, resolve game-specific inputs and prepare batches. |
| Cosmetic entity creation, movement, expiry and visual transforms | [Presentation](../../src/presentation/) | Runs without raylib, Bullet or a live session. |
| Mesh resources, GPU work, shadows and post-processing | [Renderer](../../src/client/renderer.cpp) | Draw submitted data without advancing the effect per pass. |
| Menus, HUD and screen layout | [UI](../../src/client/ui.cpp) | Use UI state and drawing code; most widgets don't need entities. |

The [CMake targets](../../CMakeLists.txt) reflect these boundaries.
`lb_presentation` links to `lb_runtime` only. `lb_client` brings presentation,
game sessions, animation and cosmetic ragdolls together. `LastBulletServer`
links to `lb_game`, not the client. The shared `src/` include root makes it
possible to accidentally bypass these boundaries: check includes as well as
link dependencies.

## When to use the ECS

Prefer the [existing ECS](ecs.md) when many independently created objects
share behaviours, such as motion and expiry. A short-lived armour fragment is
a good candidate. A shader setting, a menu, a match rule or static scenery
isn't. Keep dense particle effects in their specialised buffers when they
don't need individual entity identity.

## Migration direction

Move one behaviour at a time. Capture the existing result, isolate its state
and update order, add tests, connect the new path, then remove the old owner.
Keep one source of truth throughout. The [presentation walkthrough](presentation.md)
contrasts world effects with first-person effects.

The goal is to separate what the game shows from how it draws it, not to
build a general-purpose engine. There is no requirement to migrate every
object, replace raylib or introduce a simulation registry. Any change to
authoritative storage needs its own plan for tick order, prediction,
serialization and regression tests.
