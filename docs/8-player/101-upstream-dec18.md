# 101. Upstream round U4 (Dec 18, 2026)

**Branches:** main `w/u4` from `fc7c9a7`; aurora `w/u4` from `9d66934`.
**Upstream:** patchzyy/Wiicompiled `origin/main` `f130b0a..6883702` (about 45 commits); patchzyy/aurora-wiicompiled
(remote `upstream` in the aurora submodule, push disabled) 1cc8ffc, e220f75, 9b2242e, 2183f3b, ded04df, f023e7e,
44278b9, 7e16cfe.

## What was taken

Upstream commits were cherry-picked one by one (`-x`, upstream's message kept, upstream's aurora pointer bumps left
out: our pointer moves to our own aurora branch instead).

**Fixes (Wiicompiled):**

| Area | Upstream commits | Notes |
|---|---|---|
| Setup and build hardening | free space through symlinks, nodtool alpha.12, retry blocked compiler/ninja/cmake launches, toolkit and runtime-asset integrity flags, blocked-retry without cleaning, app-control policy blocks only, real compiler probe and lower memory assumption (0635aea), bracket paths (9c454ce), version probe on unsupported Windows | LocalBuild.ps1 conflicts kept our steps (below) |
| DVD | shared/compacted synthetic extents, room for minimal extents, DVD contract tests | PlatformTests.cmake keeps our region and hook-fingerprint tests beside `mkw_dvd_contract_tests` |
| Crash reports and console exits | fix crash report issues (x2), upload guest-memory excerpts, stack window cap, log fallback crash stack, close or restart on console exits (`os_exit.cpp`), restart waits for saves, Vulkan marker kept if the save fails, setup failures from crash reports, null-guard stubs in tests | main.cpp and the SEH handler merged (below) |
| Windows | share windows only when they cover the pointer | none |

**Fixes (aurora `w/u4`):** 7e16cfe staging overflow / lost device / Dawn threading (d8c5c5e), 44278b9 final uniform
block reserve (c85fa21), f023e7e draw-space stub and hardware errors (508e15b), 9b2242e out-of-range su texmaps
(ebea419), e220f75 retire the swapchain before a rebuild (4fdbe02), 1cc8ffc recreate the surface before a rebuild
(7412808).

**Speedups:** Wiicompiled 46ac571 (paired FMA, flat PSQ, GX worker spin 50 → 15 µs in 128-pause batches,
`PublishTail`, optional x86-64-v4 shards) as e619ef7 with f061e91 (e96b226).

**Not taken after timing: aurora ded04df** (FIFO, texture staging, headless present) and with it 2183f3b (it only
resets the shown flag ded04df adds for its headless present). Both were picked (2a8bbf3, e341630), timed, and reverted
on aurora `w/u4` (2dd3fac, 00f6fb4); the aurora tree is now the fixes' tree (7412808). Why: see Timing.

**Ours on the branch:** 697e0ab hook fingerprint rows for the five `os_exit.cpp` hooks (0x801A3CEC, 0x801A856C,
0x801A8688, 0x801A8858, 0x801ADF60); 0a35983 PGO profile trained on w/u4; 3fa8849 and a918987 Time-Builds options
(`TIME_EXTRA_DIRS`, `TIME_GAME_ARGS`).

**Not taken:** 11b38cc and a1c6116 (version bumps; ours are `-12p.N`); 4d87b7c, f73ffbd, d678a9d (Linux
`local-build.sh`); 1eac270 (macOS CI); upstream's aurora pointer bumps 7a08548, 3437d6f, 1fa617a, d114cee; no Discord
changes.

## Conflicts and the calls

- **main.cpp: our start-up kept.** Upstream's `RememberLaunchArguments(argc, argv)` (for console-exit restarts) comes
  after our legacy-data move, EnvSwitches, native crash test, priority and core placement; upstream's Vulkan marker
  block after our "window and graphics setup done" step. Boot sections, portable mode and the WiiCompiled12P folders
  are unchanged; upstream's crash upload writes into our folders.
- **SEH handler: both.** Order: fault stack from the context record (fallback `FormatHostStackTrace(1)`), stderr, our
  minidump, upstream's `WriteFatalLogImpl("seh", …)`, `SteamInputLayout::Release()`, then the dialog.
- **LocalBuild.ps1: ours plus theirs.** Our PGO/LTO/cache configure block with upstream's `$translatedV4` native
  options; our selective native-cache clear stays where upstream removes the whole build folder; the toolkit
  translator fallback goes through upstream's bracket-safe `Get-MkwBuildSafePath`.
- **GX worker (46ac571): upstream's spin taken.** `kIdleSpin` 15 µs, `kIdleSpinBatch = 128`, `PublishTail`. Upstream
  first: our wake study (doc 98) found the spin and hand-off variants make no difference to the game thread, so
  there is nothing of ours to defend. Upstream's second `kFifoFlushBytes` was dropped (ours is in `gx_worker.h`).
- **Aurora 7e16cfe:** `g_gxInitialized = true` before our mirror start; shutdown takes upstream's guard with our
  mirror shutdown and pad-cache stop. Our device lock (`AURORA_DEVICE_LOCK`, implicit device synchronization) already
  covered upstream's Dawn threading fix, so theirs was not added twice. Our render-size budget stays beside
  upstream's `drop_surface`.
- **Aurora ded04df (picked, then reverted; how it was combined, for a later round):** Every op is encoded (upstream) with our recording profiler scopes; uniform mapping keeps
  our scratch path for blocks that fit but uses `map_uninitialized`. In the command processor, upstream's staged
  arrays (`stage_array`) sit beside our geometry cache and pending indices. The FIFO keeps our frame-time profiling,
  calling `process_to(published)`.
- **Order:** 2183f3b uses `g_windowShown`, which ded04df adds. `w/u4` main commit f39d8c0 points at a fixes-only
  aurora with 2183f3b but no ded04df (70d171c, which does not compile); later commits point at the reordered chain,
  and c47d5a3 at the reverts (00f6fb4).
- **x86-64-v4:** the option is there (`-TranslatedX86CpuProfile v4`), the default stays `inherit` (v3). The event PC
  (Mark, Ryzen 7 5700X3D, Zen 3) has no AVX-512, so v4 shards would not run there.
- **Overlaps with our open work:** our dirty rows (doc 98, unmerged) touch the same worker loop as upstream's
  `PublishTail`; it would need redoing on top. Upstream's staged-array cache and our geometry reuse both stay; which
  one does the work is worth a profile later.

## Checks

On w/u4 at 17a87b1 (the code that is now ed796af; only the hook table and the aurora pointer order changed since):

- Build OK; platform tests 43/43; GX tests 240/240; hook fingerprint table passes after 697e0ab.
- Game checks (dev build, this PC, with `MKW_GX_LAYOUT_HASH=check,MKW_GX_VTX_SHADOW=check`): M8, M12, B8, SHARED7,
  SCREENS2, TEAM12, MBBATTLE12, 7/7 pass. Layout hash 0 stale; vertex state copy 0 mismatches.
- **Bit-exact:** Test-SimDiff against MergePlay (race and balloon battle): every racer's state identical on every
  common tick (race 3069 / 3069 / 6414 ticks, battle 3073 / 3113 / 11494).
- Visual-Check against MergePlay: all six steps identical.
- The timing job on Mark built ed796af and its checks passed.
- **After ded04df was reverted** (4f2a31c, aurora 00f6fb4, built on Mark): M8 and M12 pass with check mode
  (layout hash and vertex state copy); hook fingerprint table passes; SimDiff race on = off over 2811 ticks, and
  against MergePlay every racer's state is identical on every complete common tick (on 3054, on2 3091, off 6425; the
  only differing line is a run's last, cut off mid-write). GX tests were not rerun: the aurora tree is the fixes'
  tree (7412808) that the wc build used, and this PC was in use.
- **Timing after the revert** (Mark, shown window, 12 screens, 3 runs): GX worker CPU 6.59 ms against base 6.94 /
  base second copy 6.97 (-0.36 ms, as wc); game busy 8.61 / 8.60 / 8.58 (8.60) against 8.64 and 8.67.

## Timing

Mark, alone, `Launcher/Time-Builds.ps1`, 3 alternating runs per build of 80 s, at native 60. Each build has its own
trained profile:

| Build | What | Commit | Exe |
|---|---|---|---|
| base | main `fc7c9a7` release | | 466F48B614BE |
| wc | Wiicompiled speedups only (46ac571 + f061e91), aurora fixes | 7d97edc (`w/u4-wc`) | 46C06201D463 |
| au | aurora ded04df only, on the fixes | 9d52484 (`w/u4-au`) | 08D584517472 |
| U4 | everything | ed796af (`w/u4`) | 083A82427F1B |

Note: Train-Pgo does not copy aurora into the workspace, so all three profiles were trained with the full-U4 aurora.
The profile covers the translated game code, so this matters little.

### Headless (the usual way)

| ms per frame | 8 screens | 12 screens |
|---|---|---|
| Game busy, base | 5.72 / 5.74 / 5.71 (5.72) | 8.71 / 8.63 / 8.71 (8.71) |
| Game busy, base second copy | 5.75 / 5.73 / 5.71 (5.73) | 8.65 / 8.71 / 8.66 (8.66) |
| Game busy, wc | 5.73 / 5.71 / 5.72 (5.72) | 8.68 / 8.75 / 8.73 (8.73) |
| Game busy, au | 5.75 / 5.76 / 5.82 (5.76) | 8.69 / 8.75 / 8.79 (8.75) |
| Game busy, U4 | 5.80 / 5.78 / 5.74 (5.78) | 8.69 / 8.75 / 8.76 (8.75) |
| GX worker CPU, base / wc / au / U4 | 4.43 / 4.08 / 6.07 / 5.91 | 7.00 / 6.60 / 9.67 / 9.54 |
| Render worker, base / wc / au / U4 | 8.44 / 6.82 / 3.98 / 3.95 | 9.53 / 9.41 / 6.03 / 6.03 |
| End-of-frame GX wait, base / wc / au / U4 | 0.46 / 0.53 / 0.18 / 0.19 | 0.57 / 0.59 / 0.23 / 0.24 |
| Idle, base / wc / au / U4 | 10.21 / 10.28 / 8.85 / 8.79 | 7.18 / 7.17 / 4.87 / 4.81 |
| Presents per second, base / wc / au / U4 | 60 / 60 / 0 / 0 | 60 / 60 / 0 / 0 |

**These headless numbers are not a fair comparison for aurora.** ded04df's "headless present" makes a window that
started hidden and was never shown (`--headless`, what Bench-Race uses) skip acquire, blit and present; base still
presents to its hidden window. So the render worker, end-of-frame wait and idle columns of au and U4 measure less work,
not faster work. The game thread itself (game busy) is unchanged by either speedup: every difference is within the
base-to-base noise (0.01-0.05 ms). The one clean number is the GX worker's CPU with the Wiicompiled speedups (wc):
**-0.35 ms at 8 screens, -0.40 at 12**. The GX worker's CPU goes **up** with ded04df (+1.6 / +2.7 ms); it now does the
FIFO and texture staging work the render worker did, which may or may not be a net win: the shown-window run below
decides.

### Shown window

The same builds with the window shown (`TIME_GAME_ARGS='--race-players=4 --race-cpu'`, test switches allowed; job
`u4-win2`, exe of U4 rebuilt as fbaac8d, same code). Every build presents 60 frames a second here.

| ms per frame | 8 screens | 12 screens |
|---|---|---|
| Game busy, base | 5.80 / 5.72 / 5.77 (5.77) | 8.68 / 8.67 / 8.68 (8.68) |
| Game busy, base second copy | 5.71 / 5.73 / 5.74 (5.73) | 8.71 / 8.68 / 8.70 (8.70) |
| Game busy, wc | 5.70 / 5.70 / 5.74 (5.70) | 8.67 / 8.62 / 8.86 (8.67) |
| Game busy, au | 5.84 / 5.83 / 5.80 (5.83) | 8.72 / 8.77 / 8.72 (8.72) |
| Game busy, U4 | 5.82 / 5.78 / 5.82 (5.82) | 8.67 / 8.72 / 8.69 (8.69) |
| GX worker CPU, base / wc / au / U4 | 4.44 / 4.10 / 6.09 / 5.92 | 6.96 / 6.58 / 9.59 / 9.45 |
| Render worker, base / base2 / wc / au / U4 | 8.66 / 6.83 / 6.89 / 7.16 / 6.81 | 9.07 / 9.12 / 9.18 / 8.97 / 8.87 |
| End-of-frame GX wait, base / wc / au / U4 | 0.44 / 0.53 / 0.18 / 0.18 | 0.52 / 0.57 / 0.23 / 0.23 |
| Idle, base / wc / au / U4 | 10.19 / 10.26 / 8.82 / 8.79 | 7.27 / 7.19 / 4.96 / 4.91 |

**Reading:**

- **Game thread: no change from either speedup** (all within 0.05 ms of base and its copy, which differ by 0.04).
- **Wiicompiled 46ac571 + f061e91 (wc): GX worker -0.34 ms (8 screens), -0.38 ms (12).** Nothing gets worse. Take it.
- **Aurora ded04df (au): GX worker +1.65 ms (8), +2.63 ms (12); render worker about the same; end-of-frame wait
  -0.26 / -0.29 ms.** At 12 screens the GX worker goes from 7.0 to 9.6 ms of the 16.7 ms frame, closer to being the
  limit, for no game-thread gain. Idle falls by 1.4 / 2.3 ms while busy and the end wait together fall by only
  0.3 ms, so the game thread spends about 1.4 / 2.0 ms a frame somewhere these counters don't name (probably waiting
  on the GX worker's FIFO); that was not followed up.
- **Decision (user, Dec 18): ded04df not taken.** Upstream first, unless ours measures better: here ours does (the
  same game thread with 1.6-2.6 ms less GX worker CPU, the thread that comes closest to the frame budget at 12
  screens). Everything else in U4 stays, including 46ac571 + f061e91. Worth another look if upstream reworks it, or
  for its headless present skip alone (cheaper test runs).
- The base's first 8-screen render-worker number (8.66) is one slow run; base2 (6.83) is the same exe.

## Not tested

- The x86-64-v4 shards (no AVX-512 here or on Mark).
- Upstream's crash upload end to end (our dialog flow; the files land in WiiCompiled12P).
- Console exits (`os_exit.cpp` restart/close) in a real session.
- Linux and macOS.
