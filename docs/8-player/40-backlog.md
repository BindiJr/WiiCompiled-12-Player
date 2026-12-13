# 8-player backlog

The one backlog. Open items only, one short row each; full rows, history and finished items are in
[40-backlog-history.md](40-backlog-history.md) (search it by id). Look up your row with grep; don't read the history up front.

## Next up

The conductor keeps this current; the user reorders. Within the 2-3 code-worker limit.

| # | Task | Needs |
|---|---|---|
| 1 | ~~U2~~ merged Dec 12 (9f54eae; 8 screens 8.75 -> 7.88 ms, 12 screens 13.7 -> 12.1 ms). PGO retrain on it: new profile 0.26 ms slower, shipped profile kept. #459's three safety rules merged Dec 13 (bc01faa; +0.03 ms with the current profile, rules never fire in a race) | done |
| 2 | ~~D1~~ draw replay default on Dec 12 (abeb02e; 8.24 -> 7.59 ms, `MKW_DRAW_REPLAY=0` kill switch); a bare exe now equals the played build (P14 done) | done |
| 3 | ~~U3~~ upstream round merged Dec 13 (7782b5b, doc [98](98-upstream-dec13.md)): #468, #471, #473 + f130b0a, #474, #475; own PGO profile. Game thread -0.87 ms at 8 screens, -1.19 ms at 12 (0.85 ms with the end-of-frame GX wait). Follow-ups: the int-to-float stall (`w/i2f-stall`), the GX worker now on the critical path (doc 98) | done |
| 5 | **E2-E4** (set format, presets, organiser panel) once the org has picked its points table and rules; Mii names in the results export | org input |
| 6 | ~~12 players: M16~~ works (Dec 13, 8b180ac); M16-M18 closed except M17's picture | done |
| 7 | **G13** "Texture detail: Original / Sharp" setting | the user's answer on the texture sheet |
| 8 | Module split (doc 79 group C): **C3 done Dec 13** (6654a25, ev_util + one unity group per eight_view file, timing +0.02 = noise); **C4 done Dec 13** (3fb3b1a, settings_overlay split + pad_quirks.h; F10 not checked by eye yet); next C5 (needs real pads). Then fork README, then mod support (doc 51) | in progress |

**Performance lane** (its own track): small exact wins under the 0.05 ms rule; nightly PGO (Dec 12 05:15); Q5 named addresses between other work. **PGO fixed Dec 13:** retrains had never raced since the Dec 11 rename (no disc folder in the training copy); Train-Pgo fixed (f5c09a8), new profile merged a4d429b: **-0.41 ms at 8 screens, -0.70 ms at 12**. Tooling gap: Merge-Branch's fast build does not pick up a new profile (use -Full after a profile change).

## Open items

| Id | Item | Area | Latest |
|---|---|---|---|
| X7 | ~~A portable install touches the account's shortcuts~~ **done Dec 13 (4140848):** installing was already fixed by 7639295; uninstalling a portable copy no longer removes the account's shortcuts or uninstall entry (new self-test). No real install/uninstall run yet. | Installer | Done Dec 13, 2026. |
| B1 | TV screen for the 3-player race's 4th screen | TV director | Changes the Dec 5 decision "screen 4 of a 3-player race follows the base game: free camera, no HUD" (doc 38, X8). The race table already marks it `kNativeCpu`; the TV kind/flags would be the switch. |
| B2 | Join sound: the ascending notes sound bad with 8 players | Menus / audio | `MenuNotePattern` in `eight_view_menu.cpp`, `MKW_EIGHT_VIEW_NOTES` switch for trying patterns by ear. |
| B3 | TV screen UI too loud | TV director / tower | `tv_tower.part.h`, `tv_tower_rows.part.h`, `tv_director.part.h`. |
| B4 | A random purple box appears on the TV screen | TV screen | Dec 13: not reproduced in 8- and 12-screen TV captures; TV colour code checked (doc 22, last section). Suspects: an item box close to the TV camera, player 5's purple name balloon. Needs a screenshot or: cube or flat box, text/face in it, does it follow a kart? |
| B5 | ~~Connect-screen icon consistency~~ | Menus | `menu_connect.part.h` (controller icon, message 9502). **Closed Dec 13:** already done by M14 (69f6a9c, Dec 10): every player 1-12 has the same light bar in their colour; seen at 4 and 8 players with test stand-ins, not real Wii Remotes. |
| B6 | ~~Colour the Wii Remote in that icon~~ | Menus | Same place; follow the box colour like the rest of the icon. **Closed Dec 13** with B5 (M14 coloured the lights per player). |
| B7 | ~~F10 option: vertical 2-player split~~ | Rendering / layout | Built as L3, `MKW_TWO_PLAYER_VERTICAL=1` (doc 83). |
| B8 | Controller schemes (decided Dec 6, doc 42 section 0): | Controls / menus | Bindings for Manual-Modern; code for Simple's trick timing and auto-gas. Implementation after the base-game layout fix lands. |
| B9 | A second copy of a players 5-8 driver drawn on another screen's kart | Rendering / culling | ... x world (given this screen's view when it matches another screen's). Headless check: `Launcher/Test-StaleView.ps1` (rings5: wraps with the old rings; fixed: 9-view rings, no wraps, and the `MKW_TEST_STALE_VIEW=8:3` fault caught). |
| B10 | GameCube pads through Mayflash adapters, checked for 8 players | Controls | User, Dec 6, 2026: "a task for another day". Needs the user's adapters for hands-on testing. |
| B11 | Controller layout presets (Classic / Modern / Custom), MK8-style | Controls / menus | After the Simple controls design pass (round 5) settles. |
| B12 | 1-player drift page shows pre-rendered pictures for Automatic / Manual | Menus | User, Dec 7, 2026: "we'll need a different eventual method for replacing that". The 8-player page's blank labels (same playtest) went to the Simple controls worker in round 8. |
| P1 | Translator: fewer host stack spills / register pressure | Performance / translator | ... (`--no-indirect-call-cache`): -0.08 ms median / -0.12 ms mean game busy at 8 screens, 4 clean night pairs. Merged via `w/translator-src` (U1). Left for later: condition-register fields (4%), the runtime's mutex lock/unlock (~6%). **Dec 13: leftovers measured, neither pays** (doc [97](97-p1-leftovers.md), 7f607a1): condition-register upper bound -0.03/-0.05 ms (8/12 screens), lock hooks 0.03/0.05 ms in total; sound path 0.59 ms median, under doc 62's 1 ms line. Translator changes must be timed with their own trained profile (shipped profile: +0.15-0.19 ms). |
| P2 | Draw replay: cheaper recorded first draw | Performance / draw replay | After the slow-start hunt; only if tonight's (Dec 8 01:30) A/B shows replay close to paying. |
| B13 | ~~Thwomp asks for ClipInfo of screens 5-8~~ **done Dec 13 (6d8b20c):** really RaceCameraMgr::ApplyShaking reading 4-slot tables for screens 5-12 (garbage shake/rumble, sometimes NaN); now runs per bank of 4 screens. Shake/rumble feel on 5-12 not playtested (Bowser's Castle). | Rendering / objects | Done Dec 13, 2026. |
| B14 | ~~Players 5-12 voice stop reads past ReverbMgr's 4 entries~~ **fixed Dec 13 (`w/audio-5-12`):** ReverbMgr made with 12 entries, 4-11 following 0-3 each frame ([95](95-screen5-overruns.md) section 3). Needs a listen. | Audio / 12 players | Merged Dec 13, 2026 (1568d39). |
| B15 | ~~SoundTriggerMgr's "ahead of another local player" test stops at 4 players~~ **fixed Dec 13 (`w/audio-5-12`):** players 5-12 get the test within their bank of 4 screens; 1-4 untouched ([95](95-screen5-overruns.md) section 3). Needs a listen. | Audio / 12 players | Merged Dec 13, 2026 (1568d39). |
| B16 | ~~Race-start countdown placed inconsistently across split sizes~~ **fixed Dec 13 (ba3af60, doc [99](99-countdown-placement.md)):** centred at 1-12 on one display already; 2 players side by side and the two-display layouts were off and are now centred (FINISH! too). User chose "Match one display" for the two-display size: in progress (draw worker, `w/dual-display-hud-size`, whole two-display HUD from the one-display layout values). | Race HUD | Merged Dec 13, 2026. |
| T3 | Compiler cache for builds | Tooling | ... races don't pay the compile. Clean environment includes a fresh UserData per check: Visual-Check on a copy holding the user's settings (Auto, 4x MSAA, per-pixel lighting) differs from itself by 0.003-0.016% of pixels (Dec 9). |
| T5 | Boot straight into any menu page | Tooling | ... players 9-12 pick but their racers stay type 5 (`eight_view_picks.cpp` FillEmptyPlayerRacers, kept at 8 on Dec 9 because filling 9-12 crashed before they had picks). A game fix for the 12-player owner; the case is the check. |
| T6 | Headless fast-forward for pass/fail tests | Tooling | ... need a long race), then skipping the course intro in test boots; fast mode only reached ~1.4x on M8 (a frame costs nearly the whole 60 Hz budget on Mark), so draw skipping would be the only way past that. Parked Dec 10, 2026. |
| T7 | Live tuning panel for visual work | Tooling | ... players > Race HUD size > "HUD tuning (debug, not saved)": solver margin share, least margin, gap share, compact lap size and each grid's element size, live, with "Copy values" and "Reset". Camera and cell-size sliders not done. |
| T8 | Fewer hand-offs through the conductor | Process | Queued Dec 9, 2026 (user: "Yeah queue those sure"). Needs the user's OK on the CLAUDE.md wording. |
| T9 | Boot hang, seen once on the second PC | Tooling / boot | Seen once; not investigated. |
| G1 | Real shadows for karts, drivers and items (doc 55 on `w/gfx-audit`, 147d8a4) | Graphics | User asked to consider it (Dec 8, 2026). Worker's verdict: its own project after soft edges and fading are in and playtested. |
| P6 | PGO retrain after the upstream #452 merge | Performance / build | B14 turned out not to be a bug, so this can go ahead. |
| X1 | Optional external haptics (Buttplug.io / Intiface Central) | Controls / haptics | ... build as an F10 setting hidden behind an advanced/developer features switch (off by default, nothing visible until that switch is on). No network code runs until it's enabled. Start from aurora's rumble dispatch. Low priority. |
| G3 | Anti-aliasing for what MSAA misses (research, low priority) | Graphics | Asked Dec 8, 2026 (user, curious). |
| P7 | Fresh game-thread profile with the geometry cache on (measurement only) | Performance | ... done (doc 60). Option 6, the lock fast path, was built and is exact but saves only 0.03 ms; shelved on `w/mutex-fastpath` (doc 61). The sampler overstates very short, very frequent hooks, so only on/off frame-time pairs count. |
| P8 | Measure the whole sound path once (doc 62) | Performance | Queued Dec 8, 2026 (user), after the current playtest. About an hour, measurement only. |
| P9 | Measure how much of the game thread is the draw phase (measurement only) | Performance | Queued Dec 8, 2026 (user). About a day; next to P8, in a quiet window. |
| P10 | Re-check native sound loops under the new acceptance rule | Performance | **Parked Dec 11, 2026: no measurable gain.** 5 clean off/on pairs on Mark (alone, 8 screens, 75 s): game thread 7.87 vs 7.85 ms, about -0.01 ms (pairs -0.04 to +0.02), under the 0.05 ms bar. Check mode clean. Code stays on `w/native-audio-loops-r` (rebased on main 0a4cdde), not merged. Numbers in the history row. |
| P11 | Stage 3 retry with per-screen particle state | Performance (research) | Queued Dec 9, 2026 (user). Next free slot after the current three workers. |
| P13 | PGO retrain in the nightly job | Performance / build | ... 01:15, action `powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\mariokart_8_player\Wiicompiled\Launcher\Nightly-Pgo.ps1`, "Stop the task if it runs longer than 4 hours". Every couple of weeks is enough (see above). |
| P14 | Switch retirement pass | Maintenance | Queued Dec 9, 2026 (user), for tonight once the current workers have reported. |
| T2 | 12 players, milestone 2: main-menu "9-12 players" entry | 12 players / menus | Queued Dec 9, 2026 (user), after w/twelve-m1 merges. In progress Dec 9 on `w/twelve-menus` (layout-design session). |
| H1 | Race HUD scaling (doc 71) | 12 players / HUD | ... through the existing AddControl/snprintf hooks (no new hook), and each player's place, lap and item window is scaled about its screen's corner while the page draws; 4P Visual-Check at 100% identical, 140% checked in a 4P capture. |
| H2 | HUD layout rule (doc 73 on `w/hud-layout-study`) | 12 players / HUD | ... resolution and window shape (Hor+ widths, odd aspect ratios, resized windows); include FINISH! and other centred pop-ups (placed from the cell centre, not the 4P quadrant mapping); captures at several window shapes in the check. |
| C1 | Controller connectivity for 12 wireless players | Input / events | ... out at once). Player lights were already written once per change, and input is already read before effects go out. Both off by default; checked headless only (no real pads on Mark): needs a playtest with wireless pads (step 3). |
| B21 | CPUs still sometimes share a character with players 5-8 | Race setup / 12 players | Given to `w/twelve-m3` step (b2) Dec 9 (same files): avoidance for players 1-12 plus a check over several seeds. |
| B22 | FINISH! sits too low for the four players on the left at 8 players | HUD | ... every cell); user, Dec 9: "Might have just been the case at a different resolution idk, rather in our new hud shit we can make sure we are doing things cleanly in a way that scales well at different resolutions". Folded into H2. |
| B23 | Last-place auto-finish missing for players 5-8 | Race rules | Given to `w/no-cpu-vs` Dec 9 as its second task: extend to every local player (5-12), headless check with a slow player 5-8, check battle and Coin Runners too. |
| B28 | Culling frustum twice the view's angle | Performance / culling | **On in the playtest build Dec 11** (launcher and the merge checks' switch list; M8, M12, B12 pass with it on): 0.3 ms less per frame at 8 screens, 0.4-0.65 ms at 12, all 8 pairs agree; pictures identical. **Default on in the code since 33fc79d** (Dec 11); `MKW_EIGHT_VIEW_CULL_VIEW=0` turns it off. |
| B29 | 2 players side by side from 21:9 | Window shape / HUD | Deferred from `w/camera-grids` (needs H2's per-cell HUD). |
| M16 | ~~Team select at 9-12 players, versus race and battle~~ | 12 players | **Works on main** (checked Dec 13, doc 24); test cases TEAMPICK12 / BATTLEPICK12 merged 8b180ac. Not tested: picking by hand, changing a pick after Back. |
| M17 | Stray team marker in 12-player Coin Runners | 12 players | Dec 13: not reproduced in two 12-player runs (doc 24, case C12LONG); most likely a red team Bob-omb blast seen from far. Needs an F12 picture from play. |
| M18 | ~~"Check Teams" lists only players 1-4~~ | 12 players | **Works on main** (checked Dec 13, doc 24; fixed by 7a13616); new case TEAM9. |
| G6 | Bloom makes night tracks look bizarre | Graphics | Dec 10: options with captures for the user to pick (shared notes `night-readability/`). Recommendation: new bloom + `racer_light = 5` (mask + soft). Next: user picks; then a menu entry. |
| G4 | MSAA and per-pixel lighting apply live; aspect ratio at the next load | Graphics / settings | Asked Dec 9, 2026 (user). In progress on `w/live-video-settings` (built on `w/auto-res`), merges with it. |
| G5 | Native HDR output (Dawn/D3D12), parked | Graphics | Parked. Rebase onto current main before any further work. |
| Q2 | GitHub checks on our branch | Maintenance / auditability | Queued Dec 9, 2026 (user: "Queue all of it"). After T3 + T2. |
| Q3 | Switch table | Maintenance / auditability | Queued Dec 9, 2026 (user: "Queue all of it"). Right after P14. |
| Q4 | Split the giant files | Maintenance | Queued Dec 9, 2026 (user: "Queue all of it"). After the 12-player menus and live video settings merge (both touch these files). |
| Q5 | Name the game's addresses | Maintenance / portability | ... region_address_tests checks the table's rows convert to NTSC-U/J (w/ci-fix). Left: recomp_mod_loader.cpp (patch ranges, skipped), host_cpu_baseline.cpp (CPUID leaves, not addresses), gx/vi/menu/HUD/camera files of other owners. |
| Q6 | Docs index | Docs | Queued Dec 9, 2026 (user: "Queue all of it"). Started Dec 9 on `w/docs-index`. |
| Q7 | TODO/HACK triage | Maintenance | Queued Dec 9, 2026 (user: "Queue all of it"). Low priority, pairs well with Q4. |
| U1 | Upstream merge, Dec 9 | Upstream | ... **#459 studied Dec 10 ([75](75-vtx-shadow-459-study.md)):** keep our vertex-state copy, port upstream's three correctness rules (+ optionally its fixed-size list cache, after a timing pair); resolve #459's conflicts as ours. |
| U2 | Upstream merge, Dec 10 afternoon: | Upstream | Queued Dec 10 (user: "Sure queue it that way"), translator worker after w/translator-src lands; timing in the quiet window; PGO retrain after. |
| P16 | Cull with each cell's real view (B28, `MKW_EIGHT_VIEW_CULL_VIEW=1`, branch `w/cull-view`): timing pairs | Performance / culling | **On in the playtest build Dec 11** (launcher and the merge checks' switch list; M8, M12, B12 pass with it on): 0.3 ms less per frame at 8 screens, 0.4-0.65 ms at 12, all 8 pairs agree; pictures identical. **Default on in the code since 33fc79d** (Dec 11); `MKW_EIGHT_VIEW_CULL_VIEW=0` turns it off. |
| G8 | Rim light for night racers (study, after the event) | Graphics / event readability | Queued Dec 10, 2026 (user: "Sure queue it up"), after the event; G7's soft cap (Balanced) is the near-term fix. |
| G9 | Atmosphere study: per-course colour grading and fog (optional look) | Graphics / look | Queued Dec 10, 2026 (user: "Sure go for it"), after G7 (Balanced racer lighting). |
| G10 | Selective bloom for course light sources (night courses) | Graphics / look | Parked Dec 10, 2026, after G9. Contact shadows / AO: parked (low value in small 8-12 cells, costs GPU time; maybe 1-4 players later). |
| G12 | Small look extras: | Graphics / look | Queued Dec 10, 2026, after G9. Later: boost/Star light splashes on the player's kart (event-driven, after the event). Contact AO stays parked. |
| G13 | HD remaster pass: fix what high resolution reveals | Graphics / faithful | Queued Dec 10, 2026 (user: "Sure go for it"), after G11, ahead of G9 (atmosphere). |
| L2 | Compare 3x3 (8 players + a TV screen) against 4x2 for 8 players on 16:9 | Layout / event readability | Queued Dec 10, 2026, study only. |
| L4 | Second window: a mirror of the game image | Event (broadcast screen) | **Done Dec 12** (ef0d50a, aurora 4d43f84): `MKW_MIRROR_WINDOW=1`, off by default; flat pacing at 8 screens, about 0.4 ms on the render worker; not yet tried on a real second display. |
| P3 | Cheap build/system experiments E1-E3 (doc 52): | Performance | Queued Dec 7, 2026; starts after the slow-start count, one night A/B each. |
| P4 | Per-screen draw threads, design pass only (doc 52 section 3) | Performance / 12 players | Queued Dec 7, 2026, after P3. Biggest payoff, biggest risk. |
| P5 | Draw replay round 2: | Performance / draw replay | Replaces P2 (the first-draw cost is not the limit, doc 33 A/B Dec 7). |
| Q8 | Bugs found by the consolidation audit (doc 79 section 2) | Input / 12 players | Group A merged in `f287fea0`: X1, X2, X3, X5 fixed; M8/M12/SOLO12 pass and ControllerRules 4/4. X4 remains. Rumble still needs a real-pad feel check. |
| Q9 | Consolidation plan (doc 79 section 4) | Maintenance | ... translator; Pre-Playtest-Check M8, M12, and SOLO12 passed Dec 10. Keep the shared-kart/team old pick path until M13 works; Aurora setting aliases need a separate compatibility pass. D1, D2 and a clean timed baseline remain open. |
| Q11 | Typed-structs leftovers (doc 27 "Progress") | Code health | Moved here from memory Dec 11, 2026. User: do it "when it is pertinent", not dropped. |
| L5 | Players split across two displays (one double-wide image, half the players per TV) | Event (two TVs) | **Prototype merged Dec 12** (fec1c6b, one map per display 06256ed), `MKW_DUAL_DISPLAY=1`, doc 91. 60 fps at Auto resolution, 33 fps at x4. Left: a real second display, 9-11 players' empty cells all on the right TV, battle/Coin Runners, the event PC's GPU. |
| L6 | Two-screen menus (doc 92): Screen Settings page as data (team-select style, one column per screen, built for N), then per-screen pick pages | Event (two TVs) | User answered doc 92's questions Dec 12: two screens only with a second display; odd counts split freely; screens change only in Screen Settings. Step 1, Screen Settings, started (menu worker, w/screen-settings-page). **Dec 13: stage 2 merged** (4a7ec24, aurora 8754eab): with two screens or the F10 preview, Characters, Team Settings, Vehicles and Drift draw as two real 16:9 pages (ScnMgr::DrawMain twice, aurora draw halves; kill switch `MKW_TWO_SCREEN_PICKS=0`), cards as the 6-player page. Round 2 merged Dec 13 (c6c1096, aurora 8c3e21a): "Characters - Screen 1" titles, per-TV OK marks, preview "race teams ?" fixed. Round 3 merged Dec 13 (4d1906c, aurora 8fe14ce): the other TV's strip, on by default (user: "looks perfect"; `MKW_TWO_SCREEN_STRIP=0` kill switch), none on Team Settings. Outline on the other TV's roster buttons remains. Round 4 (`w/two-screen-picks-4`): Team Settings per screen, other splits, results highlights, "How many screens?" page. Not tried: a real second display, `MKW_DRAW_REPLAY=0`, 2-4 a TV. **Results on two TVs (user, Dec 13):** both TVs show the full standings, each highlights its own players' rows; queued for the menu worker after round 4 (Team Settings per screen, other splits). Real two displays: user playtest. |
| L7 | ~~Everyone drives shared pages (VS/Battle, rules, cups/courses), on one screen too~~ **built Dec 13 (`w/shared-pages-input`, doc [96](96-shared-pages-input.md)):** the shared pages' cursor reads the pressing player's holder in a 5-12 player game; cases SHARED7, SHARED3. Real pads need a playtest. | Menus / input | Merged Dec 13, 2026 (70a8359). |
| L8 | F10 option to preview the two-screen menus on one display (Screen Settings and onward without a second display) | Event (two TVs) / settings | User, Dec 13: "an f10 setting to look at the second screen menu shit even without a second screen". **Done Dec 13** (eda4357, aurora 6e4aeb6): F10 > Players "Two-screen menus: preview on one display", off by default; the race shows both TVs' halves as a letterboxed 32:9 band (doc 92 section 7.9). F10 row not seen by eye; real two displays with it on not run. |
| E0 | 12-player VS solid: awards with 9-12 checked, any 12-player results bug fixed, a 12-race set played start to end | Event mode (doc 93) | Needs a playtest. |
| E1 | Results export: CSV and table-maker text per race, in a Results folder | Event mode (doc 93, 94) | **Done Dec 12** (41c3f10), on by default, `MKW_RESULTS_EXPORT=0` off. Left: Mii names in the rows (then tags), a playtest of a multi-race set, battle points vs the battle page. Found: 8 racers use 15-11-8-6-4-2-1-0. |
| E2 | Set format: race count up to 12, points table choice, tie rule | Event mode (doc 93) | Needs the org's table and tie rule. |
| E3 | Ruleset presets on the rules page, a file copied between PCs | Event mode (doc 93) | Needs the org's standard rules. |
| E4 | TO panel in F10: standings, void/restart race, end set, tags, resume after a crash | Event mode (doc 93) | Needs the org's pause rule; touches settings_overlay (shared file). |
| E5 | Quick setup: checklist, assign controllers by pressing | Event mode (doc 93) | Touches pads and F10 shared files: conductor assigns. |
| E6 | Heats: spreadsheet template first, then an in-game page | Event mode (doc 93) | Needs the org's heat size and advancement. |
| E7 | Team VS at 9-12 players | Event mode (doc 93) | Same work as M16, M18. |
| E8 | Spectator view: TV camera on the mirror window, standings between races | Event mode (doc 93) | After L4's own view; doc 22. |
| E9 | Controller bridges | Event mode (doc 93) | Doc 72; ESP32 boards arriving for a comparison with the Pico. |

## Done or closed (full rows in the history file)

T1, T2, T4, B14, B15, B16, B17, G2, P12, L1, M12, B18, B19, B20, B24, B25, B26, B27, B33, M13, B32, B31, B30, Q1, P15, G11, Q10.

## Tracked elsewhere

Race table steps 6-8 (doc 38), menu player table, Mii picks for players 5-8 (`parked/mii-voices`).
