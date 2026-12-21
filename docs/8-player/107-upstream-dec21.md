# 107. Upstream round U5 (Dec 21, 2026)

**Branches:** main `w/u5` from `884a7b4`; aurora `w/u5` from `26b01d7`.
**Upstream:** patchzyy/Wiicompiled `origin/main` `6883702..4773071` (PRs #492-#497); patchzyy/aurora-wiicompiled
(remote `upstream` in the aurora submodule, push disabled) PR #21 (2c2c537, b8c5f12, e27b2d1) and PR #22 (a248816).

## What was taken

Every commit was cherry-picked one at a time with `-x`, keeping upstream's message. Upstream's aurora pointer bump was
left out; our pointer moves to our own aurora branch.

**Aurora `w/u5`:**

| Upstream | Ours | What |
|---|---|---|
| 2c2c537 | 3f11abe | Frame interpolation edge cases: a draw is matched across frames by geometry, matrix layout and pipeline, and the texture only breaks ties, so a texture animation no longer moves a draw's history onto a look-alike. A two-bone (linear) pair turned past 90 degrees blends only its translation. Adds `gx_frame_interpolation_test` |
| b8c5f12 | 280e2d2 | Chunks joined through a bone freeze together; the turn test is scaled |
| e27b2d1 | db9fe79 | Turns are judged on flattened bones as well |
| a248816 | b020658 | Windows libusb skips a USB device whose descriptors can't be read, instead of failing the whole list (`windows_device_filter_test`) |

**Wiicompiled `w/u5`:**

| Upstream | Ours | What |
|---|---|---|
| eb3318e, 67d8472, 0a18863 | 58b9e22, 7100850, 5fa92e3 | macOS disc extraction: recover interrupted extractions, protect the cleanup, keep ambiguous backups (Mac only; `DiscTool.cs` and its tests) |
| bc9f507 | df6b670 | Setup and build recovery (translation retried with `--bounded-ir` after a memory failure, a missing exe reported after linking, NodTool failures, install progress); the SEH handler lets `RPC_E_DISCONNECTED` pass to its frame handler; `IndexedParallel` in the translator |
| e116364 | 06c0814 | VSync pacing warning only after it lasts (`pacing_warning.h`); **an invalid `Config.toml` now stops the game at start with a message** saying where the error is, instead of quietly using defaults; Linux icons and app id; fatal dialogs show UTF-8 text (`MessageBoxW`) |
| 83a385e | 5c93335 | **The F10 menu grows with the window:** x1 at 1080p, x2 at 4K, also for DPI; the menu bar shrinks a little in narrow windows; prompts sit in the middle (`settings_scale.h`, `settings_scale_tests`) |
| a309757 | 4b59b48 | Pacing warning delay, setup config checks |
| ab4d2ec | 09e3dc2 | macOS CI builds the scaling tests |
| 28757b3 | 4c8b6a3 | The FPS counter and the shader-compile note sit below the F10 bar at its real (scaled) height |
| 380df13 | 9c89dcf | The bar's popups use full-size text, even when the bar itself is shrunk |

Then 59e6c5a moves the aurora pointer to aurora `w/u5` (b020658).

**Ours on the branch:** aurora 9cf1f3d (main f5500f2 points at it): two stubs in upstream's new
`gx_frame_interpolation_test.cpp`. Our `frame_interpolation.cpp` calls `gfx::map_interpolation_uniform` and
`window::refresh_period_nanos`, both ours and outside the test's one source file, so upstream's test did not link
against our aurora.

**Not taken:** 01153da (upstream's aurora bump; ours points at our branch), and upstream's unmerged
`perf/tier2-race-thp` branch.

## Conflicts and the calls

- **Aurora `frame_interpolation.cpp` (2c2c537):** our rework of the interpolation rate kept: a configured rate and a
  source rate (30 or 60), with `apply_frame_interpolation_rates()` and 60 allowed while the game runs at 30. Upstream
  still had the old single `set_frame_interpolation_fps`. Upstream's new `make_interpolation_draw_identity` was added
  before it. The rest of the commit merged by itself.
- **main.cpp fatal dialog (e116364):** our flow kept: the launcher-suppressed path, a plain error box in test runs, and
  otherwise our "Report this crash on GitHub?" Yes/No. Upstream's UTF-8 change was applied to both of our boxes
  (`MessageBoxW`). Upstream's invalid-config stop sits after our argument checks. On Windows it goes through
  `ShowRuntimeFatalPopup`, so outside test runs it offers the GitHub report too; that wording isn't ideal for a typo
  in Config.toml, but it was left as upstream wrote it.
- **settings_overlay.cpp includes:** both kept (`pacing_warning.h`, `settings_scale.h` beside ours).
- **settings_overlay.cpp scaling (83a385e, 28757b3, 380df13): upstream's scaling taken and carried onto our menu.**
  Our bar (doc 77: Picture, Frame rate, Players, Controllers, Audio, Testing) is our own, so upstream's hunks for its
  old menus (Resolution, Graphics, the old frame-rate text) did not apply; ours were kept and scaled the same way:
  - the wrapper in `Draw()` scales the style and font around the bar, prompts and controller wizard, as upstream does;
  - our fixed pixel sizes in the menu pages (`SetNextItemWidth(220/160/140)`, the 400 px hint wraps in `Hint()` and
    the frame-rate page) now go through `Scaled()`, declared in `settings_overlay_internal.h` so
    `settings_widgets.cpp`, `settings_page_players.cpp` and `settings_page_testing.cpp` use it too. Without it, at
    4K the text would double and the boxes and wraps would not;
  - the controller page's player column keeps our two-digit width ("Player 00", for players 10-12) with
    `Scaled(16)`; the controller page width is `Scaled(460)`;
  - every one of our bar menus opens through upstream's `beginMenu`, so the popups use full-size text;
  - `DrawTopBar()` returns the bar's height. The FPS counter and the shader note are drawn after it at that height.
    Our TV board, solo-testing banner, front-end page, problem-report notice and update toast stay where they were,
    unscaled (they are not menu windows).
  These sweep edits went into 5c93335 with the conflict resolution.

## Checks

Built and run on Mark (the user's call: builds and test games go to Mark, not the dev PC). A local full build had
been started first and was stopped.

- **Build:** `Remote-Build.ps1 -Name w-u5 -Full` at 59e6c5a, exit 0 in 6 min.
- **Game checks (Mark):** M8, B8, M12, FE12, FEMII3D, SCREENS2, RECONNECT2: 7/7 pass.
- **Translator suite:** `dotnet test translator/Translator.sln -c Release`: 1421/1421 (dev PC, before the move to
  Mark; no game, no native build).
- **Platform tests (Mark):** 45/45, including upstream's new `mkw_settings_scale_tests`, `mkw_pacing_warning_tests`
  and the updated `mkw_windows_seh_order_tests`. **GX tests (Mark):** 238/238 (3 disabled benchmarks not run).
- **Aurora's new tests (Mark):** `gx_frame_interpolation_tests` and `windows_device_filter_tests`: 21/21 after
  9cf1f3d. Before it, the interpolation test did not link (above).
- **Interpolation look, 12 players (Mark):** M12 with `MKW_FRAMERATE=60i`, `AURORA_CAPTURE_SLOTS=1`, captures at race
  step 600 (the short race ends before 900). The interpolated frame before the step and the real frame
  ([picture](107-upstream-dec21/interp-12-step600.png), interpolated on top) match on all 12 screens: karts, HUD,
  names and scenery in place, nothing torn or jumping. Mean luma 116.54 / 116.47; 9.5% of pixels more than 20 apart
  (motion between the two). One pair only.

**Found on the way: Test-Platform.ps1 reports a false PASS when `ctest` is missing.** Mark's `C:\mkw\toolkit\CMake\bin`
has `cmake.exe` but no `ctest.exe`; `ctest ... *> log` then never starts, `$LASTEXITCODE` still holds the build's 0,
and the script prints PLATFORM TESTS PASS and GX TESTS PASS without running a test. The numbers above come from a
`ctest.exe` (CMake 4.3.3, the same version) copied to `C:\mkw\sync\cmk\bin` on Mark, with a `share` junction to
the toolkit's; Mark's toolkit itself was not changed. Fix for later: check for ctest first, and fail when the ctest
log is missing.

## Not tested

- The F10 menu at 4K and the scaling on a high-DPI laptop screen: logic only (upstream's `settings_scale_tests`),
  no pictures yet. Worth a look by the user at 4K: F10, then each menu.
- The invalid Config.toml stop in a real session.
- macOS and Linux (Mac extraction, Linux icons).
- The USB descriptor skip with a real adapter that fails enumeration.
