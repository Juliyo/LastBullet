---
name: validate-visual-parity
description: Compare LastBullet's scripted coin and first-person weapon captures across local Git revisions or saved edits after a presentation or renderer change.
---

# Validate visual parity

1. Read the [effect timelines](../../../docs/architecture/presentation.md).
   Check `git status -sb` and resolve a trusted baseline containing the
   original effect and capture sequence. Use `HEAD` for a local refactor
   starting at that commit, or the appropriate merge base for branch work.
   Don't switch branches or discard edits.
2. Run the [focused tests](../../../docs/architecture/ecs.md#testing).
   On macOS use a graphical session with the game's assets prepared.
3. From the repository root run
   `./scripts/compare-visuals.sh --base HEAD --candidate worktree --scenario all`,
   substituting the baseline from step 1. Use a commit instead of `worktree`
   only for committed changes. Use `casings` or `coins` for a narrower rerun.
   The script holds art and dependencies fixed; don't use it to validate
   changes to those inputs.
4. Check the exit status and `report.md` in the printed directory. Expect
   nine casing rows and seven coin rows for `all`. Missing images, different
   resolutions and nonzero pixel counts are not a pass. Inspect the first
   differing pair in sequence, including the preceding setup frame.
5. Check spawn order, timestep, pose, projection and rotation order before
   changing code. Do not loosen comparison thresholds. If adding a scenario,
   include setup and intermediate filenames: unselected frames don't advance
   presentation. Verify that the effect is visible in the reference.
6. Report the baseline, candidate, tested scenarios, actual dimensions,
   differing pixel counts and report location. Keep generated outputs out of Git.
