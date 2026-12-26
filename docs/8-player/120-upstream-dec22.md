# 120. Upstream round U6 (Dec 25, 2026)

**Branches:** main `w/upstream-u6` from `1c082fab`; aurora `w/upstream-u6` from `9cf1f3d`.
**Upstream:** patchzyy/Wiicompiled `47730710..d65246d6` (0.9.13 and 0.9.14: PRs #500, #501, #503, #504, #505);
aurora-wiicompiled `759809b8..7bb50c16` (PRs #23, #24).

## What was taken

Cherry-picked one at a time with `-x`, as in [U5](107-upstream-dec21.md). Our aurora pointer moves to our own branch.

| Upstream | Ours | What |
|---|---|---|
| 49faaef0 | 6573bce2 | The game thread no longer waits for the GX worker at the end of a frame; the worker finishes it while the game runs on. `MKW_GX_OVERLAP=0` waits as before (ours, for timing) |
| ea8917d3 | 11f972d1 | The crash when saving ghosts that 49faaef0 brought in. **Never one without the other** |
| 92a0e992 | abff0f9a | Movie (THP) frames decode on a worker thread; new hook at 0x801B3BAC |
| a9a260e5 | 858f7747 | Display-list scan results reused, and a faster layout hash (in part, below) |
| beee9fda | 31b7339c | Disc stream mappings cached |
| e6630e6a | a08caa0c | Smaller AVX-512 code (not used on our PCs' default v3 builds) |
| 781e8239 | c65e070b | setting.txt errors say why; by hand over our half-second retry, which stays |
| 55cd4940 | 32267694 | The installer replaces only changed toolkit parts |
| aurora 840f204 | d5aca4a, 32ca2dc | Vertex arrays reused across frames, fixed index patterns |
| aurora 386a27e | a7b4ac7 | Movie textures streamed |
| aurora a1c5dfc | 4a917f4 | Render queue reused, empty overlay pass skipped |
| aurora f4c7439 | 92d3a39, d7d873a | Locked aspect in one atomic value |
| aurora 3da7dc9 | da0bfb6 | Vulkan surface kept when the swapchain is rebuilt |

**Not taken:** 2b339614 (YamlDotNet; already in main as 8726c4be), aurora 5833d38 and the matching parts of a9a260e5
(hints for a FIFO scan that ded04df added; we left ded04df out in [U4](101-upstream-dec18.md)), a248816 (in since U5),
the version bumps and upstream's aurora pointer bumps.

## Conflicts and the calls

- **GX worker:** our FIFO bytes wait in their own buffer, upstream's go straight into the ring. Ours stays. The delayed
  frame begin runs at the start of `Reserve`, when the bytes are still in the buffer, so it always goes ahead of them.
- **Layout hash: upstream's taken.** It hashes the whole vertex layout in one packed go and measured faster than our hash
  per part, which is `MKW_GX_LAYOUT_HASH=parts` now (`check` still checks the parts).
- **Vertex arrays: ours kept.** Upstream's reuse across frames is built in but off (`AURORA_STAGED_ARRAYS=1`, `check`
  compares the bytes): our geometry cache already does that work. `AURORA_STATIC_INDICES=0` turns the fixed index patterns off.
- **Our additions for the overlap:** our two "Preparing shaders" loops end their own frames, so `EndAuroraFrame` now
  marks the frame inactive itself; a draw replay tape doesn't record the delayed frame begin.

## Our GX waits against the ghost crash

The rule from ea8917d3: no guest callback inside a wait that a pure GX native or a FIFO store can reach.

- A full ring (`WaitForSpace`) waits without callbacks, as before.
- The delayed begin and the FIFO's first store block callbacks (upstream's `BlockCallbacks`).
- Our `GX_SYNC_INLINE` calls sit in natives that publish r1 (GXBegin, the getters, DrawDone, texture object getters,
  the settings menu). None is in the pure list (`native_cpu_calls.inc`).
- `mkw_gx_pure_native_tests` runs every pure GX native and the first FIFO store of a frame against our worker: pass.
- The two-TV canvas switches (`AuroraSetCanvasHalves`, `AuroraSetDualCanvas`) only ask for a resize, which happens at
  the next frame begin, after the worker has finished.

## Checks

All on the dev PC (Mark is away), dev builds; main is `1c082fab`.

- **Tests:** translator 1421/1421; platform 56/56; the GX and aurora tests all pass: `gx_fifo_tests` 270,
  `gx_texture_cache_tests` 53, `mkw_gx_sync_tests` 41, and upstream's new `mkw_gx_pure_native_tests` 3,
  `vulkan_surface_tests` 1. Stubs were needed for our own code in the pure-native test, and `render_worker_tests`
  (not built since our render worker started including fmt) builds again: 7 pass. One new row in the hook table.
- **Pixels, main against U6, same race: 0 different** at 1, 2, 4, 8 and 12 players on one TV, 2 + 2 and 6 + 6 on two,
  and 8 players with the glow on Clean.
- **12 players at 60 interpolated:** 0 different at race steps 200, 400, 500, 600 and 900. At step 300 two runs can differ
  by up to 108 pixels, but main differs from itself by the same 108.
- **Self-checks in a race at 8 and 12:** 800,000 array reuses compared, 0 wrong; layout hash 0 stale; vertex state 0
  mismatches.
- **Game checks:** M8, M12, B8, C12, FEDEMO, LATEJOINTV2, HOPTV8, CARDS4, FETV9, FEBATTLE12: 10/10.
- **Movies:** FEDEMO does not reach the new movie worker, because our menus decode their movies themselves. The game's
  own cup page does (`MKW_MENU_BOOT=cups`): the log says "movie frame decoded on a worker", the frames are
  byte-identical to main's, and the game thread's work on that page falls from 3.15 to 1.11 ms a frame
  (`MKW_THP_HOST_DECODE=0` against on, one run each).

