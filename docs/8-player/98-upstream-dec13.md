# 98. Upstream round U3 (Dec 13, 2026)

**Branch:** `w/upstream-dec13`, from main `9508290`. Aurora unchanged (upstream aurora had nothing new).
**Upstream:** patchzyy/Wiicompiled `origin/main` at `f130b0a`.

## What was taken

Each PR's merge commit was brought in as one commit (its diff against upstream's previous main), in this order:

| Upstream | What | Commit here | Conflicts |
|---|---|---|---|
| #468 speed-up-guest-code (a238394) | scalar store guards; float, quantized and CR codegen | f26024f | GX worker (kept ours, below) |
| #471 pulsar-hook-mapping (cef1179) | map Pulsar hooks by region; standalone mod translation; macOS test targets | 7b19c19 | none |
| #473 race-cpu-optimization (6777873) | translator float/codegen, memory access, stack registers, guarded returns, indirect dispatch sites | ce71414 | indirect call sites, GX runtime, cmake (below) |
| f130b0a | fix paired register reads (the fix for #473) | a372276 | version line (kept ours) |
| #474 flatpak-sysroot-tracking (cdc4b6c) | Linux launcher: track the sysroot | 558319f | none |
| #475 crash-upload (22f7f03) | crash_summary.json on fatal errors | bf5da13 | main.cpp (combined, below) |
| 5f2897e "update to 0.9.9" | version bump only | not taken | our versions are `-12p.N`; it has no other lines |

Follow-ups on the branch: 18780ea (our call-site cache removed, below), f3c7f1d (a wrapper call #473's new test
flagged), eda02e4 (GX_HLE_FIFO_WriteCommand for #473's translator), 85ab840 (GX tests follow our GX design), 72b0f9c (PGO
profile trained on U3), 45958c7 (`Launcher/Time-Builds.ps1`).

## The calls (upstream first)

- **Indirect call sites: upstream's taken.** #473's `IndirectDispatchSite` (a per-site static in every `bctrl`/`bctr`)
  does what our `IndirectCallSiteCache` did (U2, doc 50's "Translator: next win"). Upstream first: ours is removed
  from the emitter and from `dispatch.h` (its helpers called a function #473 removed). `--no-indirect-call-cache`
  still emits plain calls, now against upstream's sites, for comparison builds. Timed as part of the whole round.
- **GX worker, FIFO and vertex-state copy: ours kept.** #468 moved the gather-pipe staging into the worker ring
  and #473 added worker flags and a fused display-list FIFO write, all built around upstream's own vertex-shadow
  tracker (the #459 design). U2 decided to keep our vertex shadow (doc 75), and our FIFO write is an inline header
  fast path (`gx_worker.h` `FifoAppend`) that the upstream change never reaches; our GX recording tapes hook the
  same places. So `gx_worker.h/.cpp`, `gx_stubs.cpp`, `gx_fifo.cpp`, `gx_vtx_shadow.h` and their tests stay ours.
  `GX_HLE_FIFO_WriteCommand`, which #473's translator now emits, writes the same three entries through our path.
  `gx_transform.cpp` takes upstream's matrix loads (`GxStream::ReadBEF32Array`) with our tape notes kept;
  `gx_vertex.cpp` is upstream's. Not separately timed; if the round is slower, this is the first A/B to run.
- **Compile options: both.** Upstream's slp-vectorize / IPRA options (`MKW_TRANSLATED_VECTOR_OPTIONS`) with our
  PGO options; upstream's `TranslatedPgo.cmake` still not included (U2's reason: two `-fprofile-instr-use`).
- **Crash dialog: both.** crash_summary.json is written as upstream does. A launcher that sets the no-popup
  variable gets upstream's behaviour; ours doesn't set it, so our fatal dialog with the GitHub report stays.
- **#473's wrapper test** found `SetTitle` (team page) calling `MKW_GUEST_FUNC` on an address it also wraps; it now
  calls `MKW_GUEST_NEXT` (the wrapper ignores our messages, so nothing changes).

## Checks

- Translator tests 1,399 pass (after f3c7f1d); the hook fingerprint table passes.
- Platform tests 41/41; GX tests 237/237.
- Game checks (dev build, this PC): M8, M12, B8, TEAM12, SHARED7, MBBATTLE12 pass.
- **Bit-exact:** Test-SimDiff on main (MergePlay, the same code as `9508290`) and on U3, for an 8-screen race,
  a balloon battle and 12 screens. Base against U3, every racer's state is identical on every common tick of all
  nine runs (on, on2, off of each; about 38,000 ticks). The only differences are the non-race generator 80864D50's
  draws shifting by a tick, which differ between a build's own runs too (as in U2).
- **Check mode** (`MKW_GX_VTX_SHADOW=check`): M8 1,000,000 queries and M12 400,000, 0 mismatches; B8 passes.

## Timing

Mark, alone, `Launcher/Time-Builds.ps1` (Bench-Race, headless boot races at native 60, 80 s runs, 3 runs per build,
alternating, a second copy of the base build): base = main `9508290` release with its shipped profile (exe
`61E8FD9BFC8D`), U3 = `72b0f9c` release with the profile trained on it (exe `6123AA139A4F`). No run was disturbed.
Game busy is the median frame of each 4 s window, averaged over the run; three runs in order.

| ms per frame | 8 screens | 12 screens |
|---|---|---|
| Game busy, base | 6.62 / 6.53 / 6.47 (6.53) | 9.78 / 9.80 / 9.80 (9.80) |
| Game busy, base second copy | 6.61 / 6.54 / 6.54 (6.54) | 9.81 / 9.84 / 9.76 (9.81) |
| Game busy, U3 | 5.61 / 5.66 / 5.66 (**5.66**) | 8.67 / 8.61 / 8.60 (**8.61**) |
| Change | **-0.87** (noise 0.01) | **-1.19** (noise 0.01) |
| Idle, base / U3 | 9.67 / 10.38 | 6.47 / 7.28 |
| GX worker, base / U3 | 4.15 / 4.28 | 6.45 / 6.83 |
| End-of-frame GX wait, base / U3 | 0.29 / 0.42 | 0.19 / 0.53 |

The game thread is 0.9 to 1.2 ms faster a frame and idle grows by 0.7 to 0.8 ms. The GX worker does a little more
(+0.13 ms at 8 screens, +0.38 at 12), and with a faster game thread the end-of-frame wait for it grows. The GX
side is where U3 kept ours; trying upstream's ring FIFO (#468/#473) against ours is the next A/B if the GX worker
becomes the limit.

## Profile after U3 (12 screens, Mark)

`Launcher/Profile-Race.ps1` (the sampler, doc 17), main and U3 alternating, two pairs of 80 s runs (sampling adds
about 0.2 ms a frame). Game thread, ms per frame, average of the two pairs:

| Game thread | main | U3 | change |
|---|---|---|---|
| Drawing (`GameScene::draw`) | 7.2 | 6.4 | -0.8 |
| Game logic (`GameScene::calc`) | 2.0 | 1.7 | -0.3 |
| Music sequencer (`SeqPlayer::Update`) | 0.63 | 1.12 | **+0.49** |
| Voice updates (`AxManager::AxCallbackFunc`) | 0.32 | 0.18 | -0.14 |

Drawing is still most of the frame; the largest single item is our `DrawResMdlDirectly` hook (about 1.2 ms of
its own time), then `ScnRoot::CalcView` and display-list calls.

**One regression inside the win: the music sequencer.** `nw4r::snd::detail::SeqTrack::UpdateChannelParam`
(8009B530) takes over twice the time in U3 (0.21 to 0.50 ms a frame of its own time, both pairs agree). Its
code grew from about 2,400 to 4,100 instructions (#473's guarded memory access and float widening, mostly cold
paths). The hottest spot is the PowerPC int-to-float idiom (`stw` the integer next to `0x43300000`, `lfd` the
double, `fsub`): U3 does it through the guest stack in memory, a 4-byte store followed by an 8-byte load of the
same slot, which the CPU cannot forward (a store-forwarding stall each time). The translated C++ does the same
in main (the i2f-stall worker found 3,656 such sites); U3's surrounding code makes the stall show. A fix belongs in the translator (keep that stack slot in registers, or recognise the
idiom and convert directly); upstream's code, so the first step is to check whether upstream has it and, if not,
to offer it to them. About 0.5 ms a frame at 12 screens.

**The GX worker: the same work, now on the critical path.** The timing table shows the worker 0.38 ms busier at
12 screens, though U3 kept our worker. The sampler says it does no more work: per 1,000 ms, its FIFO parser
`HleFifoWriteGeneral` takes 196 (main) and 198 (U3), its idle spin in `WorkerMain` drops from 95 to 53, and its
CPU time falls (7.56 to 7.00 ms a frame). "gx worker busy" is wall time while records are queued, so it grows when
the worker's batches overlap a faster game thread. What does cost: the game thread now finishes submitting
before the worker has caught up, and waits for it at the end of the frame (`EndFrameSync`, 0.19 to 0.53 ms at
12 screens, 0.29 to 0.42 at 8). Game busy leaves that wait out, so with it U3's gain is 0.85 ms at 12 screens
(9.99 to 9.14) and 0.74 at 8, not 1.19 and 0.87.

So the worker is the next limit: every further game-thread win turns into end-of-frame wait unless the worker
gets faster too. The function-level profile charged about half its time to `HleFifoWriteGeneral`, but that is
the function everything below is inlined into (next section). On the Aurora FIFO thread behind it,
`fifo::process` and `handle_draw_run` lead (2.4 and 1.4 ms) with XXH3 hashing at about 0.6 ms.

### Inside the GX worker (12 screens, line tables)

Measurement build (branch `w/worker-profile`, not for merge): doc 50's sample-address dump
(`MKW_PERF_SAMPLE_RIPFILE`) and `-gline-tables-only` on `runtime/src/hle/gx/*.cpp`, a dev build of U3, one
30 s window of a 12-screen race on this PC with draw replay, geometry reuse and `MKW_GX_DL_DIGEST=generation`
(as on Mark). Each sample resolved with `llvm-symbolizer --inlining`. The worker spent 7.1 ms a frame in our code,
0.8 of it spinning idle in `WorkerMain`. The rest, by the function each sample belongs to:

| Where | ms per frame | What it does |
|---|---|---|
| Display-list scan cache: `GxDisplayListScanCache::Probe`, `CaptureGxVertexStateForCpWrites`, `HashScanLayoutState`, `DisplayListMayContainDraw` | **1.5** | per list call: an `unordered_map` lookup (0.48), a ~1.7 KB snapshot of the whole vertex state for lists with CP writes (0.46), the layout hash, which compares all 8 format rows of 26 attributes whenever any row is dirty (0.40), a walk for lists not yet cached (0.16) |
| Mirroring vertex state into aurora per list: `ApplyAuroraVtxAttrFmt`, `ApplyAuroraVtxDesc`, `ApplyAuroraArraysForDisplayList` | **1.1** | compares all 26 attributes of the format (`SameVtxAttrFmt`) and the descriptor with what aurora last got, on every call |
| GX setters run on the worker (`GXSetVtxDesc`, `GXLoadTexObj`, `GXSetArray`, matrix loads, `__GXSetDirtyState`, ...) | 1.2 | the commands themselves; 0.4 of it is `GXSetVtxDesc` / `GXSetVtxAttrFmt` / `GXSetArray` called by the mirror above |
| `HleFifoWriteGeneral` (the FIFO parser's own code) | 0.4 | |
| other | 2.1 | by-reference bursts, texture slots (`FindTexObjSlot`, an `unordered_map`), CP decode |

So about 2.6 ms a frame of the worker's ~6.3 ms is bookkeeping around display-list calls, mostly comparing,
copying and hashing vertex-format tables that rarely change, and two hash-map lookups. The commands themselves
cost less. Ideas, smallest first (each check-mode and SimDiff clean, timed on Mark):
1. **Per-row dirty bits** for the layout hash and the aurora mirror: compare or rehash only the format row that
   was written, and skip the mirror when the row's write counter equals what was applied. Upstream #473 did the
   same on its game-thread tracker (`InvalidateListSizes(sized, rows)`).
2. **Snapshot only the rows a cached list writes** instead of the whole vertex state.
3. **A fixed set-associative table** for the scan cache instead of `unordered_map` (the container upstream #459
   uses for its list memo, doc 75): on the worker it is about 0.5 ms a frame, not the "well under 0.1 ms" it is
   on the game thread.

Caveats: a dev build (no thin LTO), one window, and the PC not fully quiet (a browser at ~40% of one CPU). The
shares are proportions, not timings.

### Idea 1 tried: per-row change counters (`w/worker-dirty-rows`, not merged)

`HleGxState::vtxRowGeneration`: a change counter per vertex format row and one for the descriptor, moved by every
change to that row (by all rows when the writer can't say which). `HashScanLayoutState` compares a part only when
its row moved; `ApplyAuroraVtxAttrFmt` skips a row whose live and applied counters both still match;
`RestoreGxVertexState` moves only rows whose bytes change. Commits eafeb9a (code and a GX test) and 31e6c99 (a PGO
profile trained on it).

Exact: GX tests 238/238 (with the new one), platform tests 41/41; M8, B8, M12 pass with `MKW_GX_LAYOUT_HASH=check`
(0 stale parts in 5 million hashes) and `MKW_GX_VTX_SHADOW=check` (0 mismatches); Visual-Check against MergePlay
identical on every step; SimDiff race and balloon battle identical to main on every common tick.

Timing on Mark, alone, doc 97's method, base main e1619b3 with its shipped profile (two runs of the same code:
with its own trained profile and with main's shipped one):

| ms per frame | 8 screens | 12 screens |
|---|---|---|
| GX worker busy, main → new (own profile / shipped profile) | 4.35 → 4.06 / 4.39 → 4.52 | 6.92 → **6.22** / 6.90 → **6.38** |
| Game busy, main (second copy) → new, own profile | 5.68 (5.70) → 5.79 | 8.67 (8.65) → 8.77 |
| Game busy, main (second copy) → new, shipped profile | 5.71 (5.70) → 5.77 | 8.66 (8.62) → 8.76 |
| End-of-frame wait (`EndFrameSync`), main → new, own profile | 0.49 → 0.56 | 0.63 → 0.51 |

The worker does its work 0.5 to 0.7 ms faster at 12 screens, as the profile predicted, but **the game thread gets
0.10 ms slower** with either profile, so the frame is no faster and the change fails the merge bar. The worker's
CPU time does not fall (7.04 to 7.05 ms at 12 screens) while its busy time does: the time it saves goes into
waiting for work. A worker that runs out of work spins for 50 µs (`kIdleSpin`), then sleeps on a condition
variable, and the game thread then takes a lock and notifies it on its next submission (`gx_worker.cpp`,
`g_consumerWaiting`). A faster worker goes idle more often, so the likely cost is those wake-ups and the spin
polling the ring's head on the game thread's cache line. Not measured yet: the next step is counting wake-ups per
frame on main and on this branch, then trying a worker that waits differently (e.g. a longer spin before sleeping,
or sleeping only at frame end). Only after that does a faster worker turn into a faster frame.

### The worker's wake-ups measured (`w/worker-wake`, not merged)

Counters added to `MKW_PERF_STATS=2` (commit e44b042 on `w/worker-wake`): wake-ups the game thread sends a sleeping
worker and their time on the game thread, the worker's sleeps, and work it found while spinning. Mark, 3 runs each,
per frame:

| | 8 screens main | 8 screens dirty rows | 12 screens main | 12 screens dirty rows |
|---|---|---|---|---|
| Wake-ups | 6.5 | 7.8 | 7.8 | 10.5 |
| Their time on the game thread | 0.012 ms | 0.015 ms | 0.015 ms | 0.019 ms |
| Worker sleeps | 6.2 | 7.4 | 7.1 | 9.2 |
| Work found while spinning | 25 | 61 | 41 | 108 |

**Wake-ups are not the cost**: about 2 µs each and under 0.02 ms a frame, a fifth of dirty-rows' 0.10 ms. What
changes is that the faster worker spends more time spinning (`kIdleSpin`, 50 µs) and catches work there 2.5 times as
often. A worker spinning on the ring's head could make each of the game thread's publishes (a locked store,
`memory_order_seq_cst`) wait for that cache line, so four hand-off variants were swept at 12 screens (measurement
switches, branches `w/worker-wake-sw` and `-swd`, not for merge):

| Game busy, median, ms (12 screens) | main | main + dirty rows |
|---|---|---|
| As is | 8.67 | 8.77 |
| Release store for the batched publishes, the worker sleeping at most 1 ms | 8.72 | 8.82 |
| Spin polls the head 16 times less often | 8.73 | 8.81 |
| Publish every 8 KB instead of 2 KB | | 8.75 |

None beats main (noise between two copies of main was 0.02-0.06 ms on these runs), so the head line is not the
cost either. Where the game thread's 0.10 ms goes is still open. Worth checking next: a sampler profile of the
game thread on main vs dirty rows, and whether a worker running at the same time as the game thread for more of the
frame slows the game thread through the shared cache (the 5700X3D has one L3). Until then, dirty rows stays
unmerged.

## Not tested

- Linux (#474) and macOS (#471's test targets) builds.
- The crash dialog with upstream's launcher (ours doesn't set the variable).
