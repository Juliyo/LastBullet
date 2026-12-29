# Presentation: Heist coins, bodies and first-person casings

When a pilot falls in Heist, coins scatter, bounce, settle and shrink away.
They never change the score, collide with players or travel over the
network. This makes them a useful reference for client-only effects.

## Follow one frame

1. **Read the final frame.** [Application::renderFrame](../../src/client/app.cpp)
   calls `MatchPresentation::prepare` immediately before rendering. A demo
   can clear the match state and a scripted capture can replace the physics
   view after `frameFor`. Preparing earlier would observe the wrong inputs.
2. **Advance existing effects once.** The [bridge](../../src/client/match_presentation.cpp)
   clears the frame's batch view and returns early if there is no match
   state. Otherwise [World::update](../../src/presentation/world.cpp) clamps
   frame time to 0–50 ms, moves coins, ages all lifetimes and flushes queued
   destruction. Resting coins still age. This is not the simulation tick.
3. **Detect a transition.** The bridge remembers each living fighter's
   velocity. An active fighter observed alive and then dead in Heist triggers
   one burst if physics is available. An already-dead fighter on joining
   does not. The bridge queries the floor and passes values to the factory,
   not a physics world. Spawn **after** updating so new coins start at age zero.
   Scripted captures also work because this path observes displayed state
   rather than requiring a kill event.
4. **Create entities.** `spawnCoinBurst` adds `Position`, `CoinMotion` and
   `Lifetime` to 72 entities. It preserves the seeded random sequence and
   the pilot's momentum. It prunes expired handles and evicts the oldest
   live coins at the 600-coin limit using a separate queue. The [ECS](ecs.md)
   does not guarantee iteration order.
5. **Submit, don't simulate.** `buildCoinBatch` reads the registry through
   a const query. It skips coins farther than 60 units from the eye, applies
   spin to the yaw basis while airborne and shrinks each coin over its last
   0.7 seconds. At six seconds the scale is zero; expiry uses `age > duration`.
   Rebuilding the batch clears prior instances without advancing time.
6. **Draw the same data in each pass.** [MatchPresentation](../../src/client/match_presentation.hpp)
   owns the [model batch](../../src/runtime/graphics/model_batch.hpp).
   [Frame::modelBatches](../../src/client/renderer.hpp) is a non-owning span.
   Storage must stay valid until rendering finishes. [Renderer::drawBatch](../../src/client/renderer.cpp)
   resolves the model and draws each instance in the applicable shadow and
   colour passes. This groups submission data; it isn't GPU instancing.

`Application::resetPresentation` resets the bridge and the renderer together.
Use that path when resetting a match or scripted scene so old effects and
per-player history cannot leak into the next one.

## Bodies left behind

Outside Heist a fallen pilot is a ragdoll. When the pilot is back in play
somewhere else, the [bridge](../../src/client/match_presentation.cpp) leaves the
body where it was: `World::leaveBody` creates an entity with `Body` (its last
pose) and `Lifetime`. Revived within five units, it leaves none.
[Bodies](../../src/presentation/bodies.cpp) lie still for ten seconds and sink
for two more; with twelve on the floor, the oldest goes first.

The ragdoll itself stays in the renderer, next to the animation that starts it.
`Renderer::fallenBody` lends the bridge the pose it last drew, and the bridge
must ask **before** rendering, which removes the ragdoll of a living pilot.
A body is fifteen posed segments, not one model, so it travels in
`Frame::bodies` instead of a model batch. The renderer draws it in the shadow
and colour passes. `dying*.png`, `body-left.png` and `body-sinks.png` show the
whole sequence in a full `--shots` run on Landing. The clock of the script is
still during each capture while presentation time is not: expect the last image
to differ from revisions that aged bodies with the script's clock.

## First-person casings

[WeaponPresentation](../../src/client/weapon_presentation.cpp) works out one
`WeaponPose` per displayed frame: arms, fingers, weapon pieces, muzzle and
whatever the left hand holds. The motion itself (springs, recoil, clips) is in
[ViewModel](../../src/client/viewmodel.hpp), which reads its data from `art/fp`.
[Renderer::drawWeapon](../../src/client/firstperson.cpp) only draws the result,
and must not advance it.

`fired` tells it that a round has left the barrel. On the next visible frame the
weapon throws out one case for each, from its port, scaled for the close-up lens.
The shotgun and the sniper rifle have no port: their case is a piece of the clip
that works the action by hand, so nothing is spawned for them.

[Casings](../../src/presentation/casings.cpp) share the registry and `Position`
with coins, **not the world lifetime clock**. Their position is kept **from the
eye**, in the directions of the world: a case stays behind a turn, not behind a
step. Spawn before advancing, use the full frame delta and pause while the weapon
is hidden. This also applies when scoped or carrying a load; shots fired then
eject when the weapon is back. Submit the final transform on the frame that
crosses the duration, then flush deferred destruction. There is one batch per
weapon, with `ModelBatch::part` set to its case, so switching weapon neither
deletes nor changes the shells in flight.

A batch is **what** to draw; a pass determines **where and how** to draw it.
`Frame::modelBatches` feeds the world and its shadows. `Frame::viewModelBatches`
feeds only the close-up projection, after the weapon and before the gloves.
This logical pass changes projection and depth range without a new framebuffer.
The bridge owns both sets of data. Never call an effect update from a draw
pass or submit a first-person effect to the shadow map.

## Adding another cosmetic effect

For example, an armour fragment that cannot affect a hit should not add
`Renderer::updateFragments` and a renderer-owned list. Instead:

- Identify the trigger in the client. Pass ordinary values such as position,
  velocity and floor height into presentation. Keep damage decisions in
  [simulation](../../src/sim/).
- Reuse `Position` and `Lifetime` if their semantics fit. Add only the missing
  state to the [presentation registry](../../src/presentation/world.hpp).
  A factory can be a function. A system can be a query in
  [world.cpp](../../src/presentation/world.cpp); no system base class is needed.
- Choose update order and capacity explicitly. Queue expiry during iteration
  and flush in the world, not in a draw pass.
- Submit transforms and model data. For multiple batches, keep them in
  contiguous storage owned by the bridge and assign the span **after**
  filling it. Don't point it at a temporary vector or overwrite another
  effect's submission. Don't give the renderer a registry.
- Test the effect without graphics first. Include the boundary cases that
  matter for that effect, such as expiry at rest, eviction order and repeated
  submission. See [test commands](ecs.md#testing).

## Visual regression check

On macOS with the [assets prepared](../../README.md#clion-y-cmake), run
[compare-visuals.sh](../../scripts/compare-visuals.sh) from the repository root:

```bash
# Include saved, uncommitted changes (the default).
./scripts/compare-visuals.sh --base origin/remake --candidate worktree --scenario all
# Compare two committed revisions, excluding local edits.
./scripts/compare-visuals.sh --base origin/remake --candidate HEAD --scenario casings
```

Use trusted local Git revisions. The script builds archived source in temporary
directories without switching branches. `worktree` uses the local RelWithDebInfo
preset. Both sides use the **current checkout's art, imported assets and fetched
dependencies**. This checks code changes, not asset or dependency upgrades.
It requests 960x540 at quality 2. `casings` covers nine Distrito images from
hip fire through aim, reload, pump, four ejection frames and recoil. They show
the shotgun, whose case is part of its clip. For the cases in the registry use
the viewer, on both revisions: `LASTBULLET_SHOTS=fp-fire LastBullet
--character-shots <directory>` writes a sheet of 24 frames per weapon. `coins`
covers the seven images below; `all` runs both sequences separately.

The script prints a fresh `build/visuals.*` directory containing `base/`,
`candidate/` and `report.md`. The [comparator](../../tools/compare_images.cpp)
counts different decoded RGBA pixels, not different PNG bytes. Expect zero
changed pixels on every row. A mismatch, missing capture, decode or build
failure returns a non-zero exit status.

### Manual coin captures

Build a reference and a candidate in separate checkouts, using the same
assets, preset, GPU, resolution and quality settings. From each checkout's
root, follow the [asset setup](../../README.md#clion-y-cmake) if needed,
then run the following in Bash. Use a fresh output directory for each run.

```bash
cmake --preset relwithdebinfo
cmake --build --preset relwithdebinfo --target LastBullet
LASTBULLET_SHOTS='coins-before.png,coins-burst.png,coins-fall.png,coins-settle.png,coins-rest.png' \
  ./cmake-build-relwithdebinfo/LastBullet --map distrito --size 960x540 --shots build/coins-distrito
LASTBULLET_SHOTS='coins-start.png,coins.png' \
  ./cmake-build-relwithdebinfo/LastBullet --map haneul --size 960x540 --shots build/coins-haneul
```

**Keep the setup and intermediate filenames.** The [capture loop](../../src/client/app.cpp)
skips unselected frames before presentation runs. Selecting just the last
image can skip the alive-to-dead transition. Repeated intermediate captures
overwrite the same filename but advance the effect.

Expect five Distrito PNGs and two Haneul PNGs on revisions that support both
sequences. Compare matching files with `cmp` on the same machine. If bytes
differ, compare decoded pixels and inspect the first differing frame before
changing tolerances. Check the trigger, random draw order, frame delta and
rotation order. Equivalent rotation formulas can round differently. Keep
captures in ignored build output, not in source control.
