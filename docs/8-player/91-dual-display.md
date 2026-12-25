# 91. Players split across two displays (L5 prototype)

December 12, 2026. Branch `w/dual-display` (main and aurora). Opt-in switch `MKW_DUAL_DISPLAY=1`, off by default,
Windows desktop, SDR. Builds on the L4 mirror window (doc 86).

## What it does

A 5-12 player race is split across two displays so each player gets a bigger view:

- **One double-wide image, two windows.** While a split race runs, aurora renders a frame twice the player window's
  width: two window-shaped halves side by side (32:9 for 16:9 windows). The player window shows the left half; the
  mirror window, which this switch opens, shows the right half. It goes on another display when there is one. Each
  half fills its window as an ordinary 16:9 picture. No second simulation, no second world render, one GPU device.
- **Who goes where:** screens 1 to N/2 on the left display, N/2+1 to N on the right, row by row within each half.
- **Grids:** 9-12 players always get 12 screens in 6x2, which is **3x2 per display**. With 9-11 players the extra
  screens are TV screens; they come last, so they all land on the right display (11 players: 5 + 1 TV there). 5-8
  players get 8 screens in 4x2, **2x2 per display**. The six-screen 3x2 switch is ignored under dual display
  (3 columns don't split in two). 2-4 players: see the next section.
- **Menus, loading, results:** the double-wide canvas is on only from race setup (`Activate`) to race exit
  (`Deactivate`). Everything else is the normal single image, and the mirror shows it whole (both displays the
  same, as with L4).
- HUD, name balloons and dividers are per cell as before. The grid line on the seam is at the edge of both displays.
- **One minimap per display** (user's pick, Dec 12, 2026): the shared controls (minimap and its icons, battle timer,
  team score) are drawn twice, each copy centred in one display's half the way a single screen centres them, and
  clipped to that half. Same size as the grid's single map (the 6x2 / 4x2 rows' map and topCentre scales).

## 2-4 players (Dec 24, 2026)

Until now both TVs showed the same one-TV split screen and the TV picks did nothing: the split was only set up together
with the extra screens of 5+ players. Now each player is on the TV they chose, and **each TV is the game's own screen for
the players on it**: 1 player full screen, 2 one above the other, 3 or 4 in quarters.

- **When:** 2-4 players, two displays, at least one player on each (`ComputeSmallSplit`, `screens.part.h`; test logs
  "players only"). Everyone on one TV isn't split: both TVs show the same picture, as before.
- **HUD:** each player's controls take the game's layout variant for their TV's player count and their place on it. The
  minimap, race timer and team score are drawn once per TV at that count's own spot and size. The divider is per TV.
- **Cup coin count:** opposite the place, measured in the TV's own layout (`cup_twist_hud.part.h`).
- **Fall sweep:** drawn from the layout of the race's screen count into the player's own view (`wipe.part.h`).
- **The glow's work corner** (`gx_bloom.cpp`): the game builds the glow in the frame's bottom right corner and puts the
  picture back there only on the last screen, which owns that corner in its own layouts. With player 1 alone on TV 2 the
  corner belongs to an earlier screen and stayed dark (a block at the bottom right). In this split every screen puts it back.
  Half-height views use a corner below the picture, so they never showed it. The same block showed with 8 players as 7 + 1,
  in the lone player's view (seen on main `a658c001`, DK Summit; and on Luigi Circuit before the fix). So any player alone
  on a TV in an uneven split has it put back now (`EightViewKeepGlowCorner`); on DK Summit only the block's own 129 x 42
  pixels of the test picture changed. 5 players as 4 + 1 never had it (8 screens: the lone player's TV is in quarters, 3 of them TV cameras).

### Comparison with main (Dec 25, 2026)

Branch merged with main `a658c001`, against main's own build, `MKW_RACE_DETERMINISTIC=1 MKW_FRAMERATE=60` (main repeats
itself exactly with these: 12 of 12; without them the crowd and the battle timer's last digits differ every run).
Pictures at race steps 60, 300, 900 and 1500. **0 pixels different in every one:**

| Where | What | Pictures |
|---|---|---|
| One TV, 2-4 players | race, twist, battle, Coin Runners (Luigi Circuit; battle on its arena), Rainbow Road | 12 each |
| One TV, 2-4 players | fall sweep held halfway (`MKW_EXP_WIPE_FRAME=0.5`) | 6 |
| Two TVs | FETV9 + FETV11 on Luigi Circuit and on Rainbow Road | 8 each |
| Two TVs | FECOIN5, SCREENS48, SCREENS2 | 3, 6, 3 |

- **The glow, on DK Summit** (`MKW_FRONT_END_COURSE=0x06`; Original and Clean differ in 15-95% of the pixels there, so the
  glow is in the pictures): one TV with 2-4 players 12 of 12 and two TVs with 9 and 11 players 8 of 8, each with
  `MKW_GLOW=original` and `clean`, 0 pixels different. Rainbow Road (0x0D) draws no glow with 2 or more views, and
  `MKW_CHECK_COURSE` does nothing in a race started from our menus.
- All of this was measured before the 7 + 1 fix above, which leaves every layout in the table alone.
### The camera in the free cell (Dec 25, 2026)

User, on the split's pictures: the empty bottom right needs the spectator camera.

- **4 players as 3 + 1:** a fifth screen in the free quarter (`SmallCourseCamera`, `screens.part.h`), as the game's own
  3-player race has: its automatic camera, following the 3 players of that TV in turn, 600 race steps each
  (`RotateTvCamera`). No HUD, name tags, sweep or Lakitu. It belongs to nobody: no CPU is needed, so it is there with
  CPUs off (race table: a TV screen with racer -1; `hudPlayerIds[4]` is -1, as the 3-player race's entry 3).
  The players' own HUD, countdown and view angle still go by the 4 players (`nativeScreens`), not by the 5 screens.
- **8 players as 7 + 1:** a ninth screen in the free cell of the 4x2 (`ComputeDualSplit`), with our TV director, as 7
  players on one TV have there. Log: "twelve-screen: ... screens 9-9 are TV screens".
  Only with 8 players: with 5 as 4 + 1 the display's 7 screens include spare ones (`FECOIN5` caught that).
- **Name balloons:** the game sizes them by the screen count (1, 2 or 3-4: `CtrlRaceNameBalloon::InitSelf`, `0x807EFEC8`)
  and 5 fell through to the layout's size, 1.4 times too big. The hook shows it the players' 4.
- **One TV:** 3, 4, 8 and 12 players on DK Summit, steps 300 and 900: 0 pixels different from main `4a172f9c`.
- **Cost** (`Bench-Race.ps1`, 60 fps, 3 runs each, taking turns with main; other programs used 1-3 of 16 threads, so to
  about 0.1 ms): median game thread CPU per frame 2.35 -> 2.60 ms at 3 + 1 and 3.91 -> 3.96 ms at 7 + 1, GX worker + 0.15 and
  + 0.12 ms, draws + 170 and + 250. Both stay at 59.9 fps. The GPU's time was not measured.
### Each TV laid out for its own players (Dec 25, 2026)
User: "exercise discretion, do what you think is sensible". Uneven splits of 5-11 players (`ComputeOwnSplit`): each TV has
the layout of the players on it and nothing else. Before, spare screens filled the race's 8 or 12 views, so a player alone
on a TV got a quarter of it. Even splits, 2-4 players, 12 players and one TV take the code they had.
- 1 on a TV: all of it; 2: one above the other; 3: quarters, 4: quarters; 5-6: 3x2; 7-8: 4x2. The one cell 3, 5 or 7
  players leave has a TV screen. These splits change: 4 + 1, 3 + 2, 5 + 1, 4 + 2, 6 + 1, 5 + 3, 8 + 1, 7 + 2, 6 + 3, 5 + 4,
  8 + 2, 6 + 4.
- **Its camera:** with 3 on the TV the game's 3-player rotation, 10 s on each of them (`RotateDisplayCameras`); with 5 or
  7 our TV director. At 5 + 3 the rotation passes over whoever the director is showing, so the TVs never show one shot.
- **HUD** (`OwnHud`): a TV with 1 or 2 players has the game's own 1- or 2-player controls and map. On the 4-player values
  the map lay over a lone player's kart. During a cup twist these TVs keep the grid's HUD: its solver places the coins. So do
  2x2 TVs then (8 as 4 + 4 too, `FourPlayerHud`): the coins lay over the place numbers there.
- **Cost** at 9 as 6 + 3 (`Bench-Race.ps1`, 60 fps, 3 runs each, taking turns with main `d10b7132`; other programs used about
  one thread): 10 views instead of 12, median game thread CPU 5.26 -> 4.41 ms per frame, GX worker 3.98 -> 3.21 ms, 59.9 fps.
  One of the 3 runs stood still for about 7 s in all (one frame 2.4 s, no extra CPU) as a backup program started on the PC;
  4 more races had no frame over about 10 ms while racing. Its cause is not proven.
- **Still black:** 7 + 5 (12 players), one cell on each TV: both cameras would make 14 views, and 12 is the most.

## How it is built

| Part | Where | What |
|---|---|---|
| Switch, grids, order | `runtime/src/hle/eight_view/screens.part.h` | `DualDisplay()`; `WideGrids()` forced on; `TwelveGridScreens` 12 always; `CellAt` half-major order; `AuroraSetDualCanvas` on at `Activate`, off at `Deactivate` |
| Canvas | `aurora-main/lib/window.cpp`, `GXAurora.cpp/.h` | `set_dual_canvas`: `frame_buffer_size` doubles the window width and shown aspect (render target 2W x H); `AuroraGetSurfaceSize` reports the double width, so the game's canvas (dynamic aspect, EGG screen records) follows it at the next frame boundary |
| Left half | `aurora-main/lib/aurora.cpp` | when the present source is double-wide (`mirror::is_split_source`), the player window presents a copy of its left half; the rest of the present path (resample, upscale, brightness, capture, probes) is unchanged |
| Map per display | `hud.part.h` (`DrawSharedHud`), `hud_layout.part.h` (`GatherObstacles`) | the shared panes are moved +-halfW/2 and drawn once per half under a half-wide scissor; the HUD solver's map and top-centre obstacles are doubled the same way |
| Right half | `aurora-main/lib/mirror.cpp/.hpp` | `MKW_DUAL_DISPLAY=1` also opens the mirror; `Frame::rightHalf` makes it present the right half; `half_of` copies a half (one `CopyTextureToTexture` per half per frame) |

F7 and `MKW_CAPTURE_STEPS` captures of the player window save the whole double-wide frame; `-mirror.bmp` is the
right display as shown.

## Checks (Dec 12, this PC, dev build)

- Full LocalBuild: pass.
- Switch off: M8 PASS (83 s), M12 PASS (72 s).
- Switch on: M12 PASS (66 s), M8 PASS (85 s).
- Pictures (shared notes, `dual-display/`): `12p-step001200.png` (the whole 12-player frame, 6x2: players 1-6 left
  in 3x2, 7-12 right), `12p-step001200-mirror.png` (the right display); same for 8 players (2x2 a side) and other
  steps. HUD colours confirm the order (P1 yellow, P2 blue, P3 pink, P4 green on the left).

**Map per display (branch `w/dual-display-map`, Dec 12):** switch on: M12 PASS, M8 PASS, B8 PASS (battle timer and
team score). Switch off: M8 PASS, M12 PASS. Visual-Check (deterministic race) against a build of the merge
`2d34338`, switch off: 8 screens 7/7 steps identical, 12 screens 7/7 identical (max channel difference 0). Pictures
in the shared notes, `dual-display/map/` (`12p-`, `8p-`, `b8-` frames, whole frame and `-mirror` right display):
a whole map at the centre of each display, and the battle timer and team score at the top centre of each.

## Timing, 12 screens, switch off vs on

Bench-Race, 3 alternating pairs, headless, 60 fps, Timing slot, undisturbed runs only. Window 2560x1417.

**With the user's MergePlay settings (resolution x4, MSAA 4x, per-pixel lighting):** render 3816x2112 off, 7631x2112 on.

| | game busy (median) | render worker | gx-end wait | fps |
|---|---|---|---|---|
| off | 11.14 ms | 11.44 ms | 0.30 ms | 60.0 |
| on | 11.17 ms | 30.17 ms | 14.03 ms | 33.1 |

The game thread does not change. The render worker (GPU-bound) goes from 11.4 to 30.2 ms per frame: the doubled
pixel count at x4 supersampling with 4x MSAA is about 16 M samples x 4, and the frame rate falls to 33. The mirror's
own work is 0.30 ms per frame (acquire 0.01, encode+submit 0.14). **At these settings dual display is not playable.**

**With resolution Auto (one pixel per window pixel; MSAA 4x and lighting as above):** render 2695x1641 off,
5389x1641 on.

| | game busy (median) | render worker | gx-end wait | fps |
|---|---|---|---|---|
| off | 11.06 ms | 11.38 ms | 0.33 ms | 59.99 |
| on | 10.91 ms | 12.47 ms | 0.38 ms | 59.98 |

Game busy: no change (noise). Render worker: +1.1 ms per frame for twice the pixels, with about 4 ms to spare under
16.67. **At Auto, dual display holds 60 fps at 12 screens on this PC (RTX-class GPU).** So the rule for an event:
dual display with resolution Auto (or x1-x2), not x4. A GPU-bound budget check on the event PC (Mark, RTX 3070) is
still to do. The `DualDisplay` test folder is left at resolution Auto.

## Not done, not tested

- **A real second display.** This PC has one; all runs were headless (the mirror hidden). Which display the mirror
  opens on, fullscreen on the second display, and two displays at different refresh rates are untested.
- The per-display map keeps the grid's map scale (0.55 of the 4-player size at 6x2 and 4x2). A 3x2 display in the
  single-screen six-screen layout uses 0.40; whether the dual map should be smaller is for the user's playtest.
- 9-11 players from our front end (Dec 24, 2026): the spare screens claim no display. With 6 or fewer players on each they
  fill the even 3x2s (9 as 6 + 3); past that they go where there is room (8 + 2 players: 4x2 and 2x2). Before, they were
  booked on TV 2, counted towards its 8, and dropped everyone's picks (FEBATTLE10, FETV9, FETV11).
- 6 players with the six-screen switch race in 4x2 instead of 3x2.
- Interpolation (120 fps) with dual display, vsync/FIFO, MetalFX, battle and Coin Runners, results screens after a
  split race (they are single-image by design), RmlUI screens: not checked.
- Present interval traces (p99 etc.) were not taken; only the Bench-Race means above.
- No settings menu entry; switch only.
