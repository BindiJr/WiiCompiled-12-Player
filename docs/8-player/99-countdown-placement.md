# 99. Where the race-start countdown sits at every screen count (B16)

Part of the [8-player research notes](README.md). Dec 13, 2026, branch `w/countdown-position`. The user asked whether
the 3-2-1-GO numbers sit in different places at different split-screen sizes.

**Answer: on one display with 1 to 12 players they are centred in every screen. Two layouts were wrong and are
fixed here. One thing is left for the user: how big the numbers are on two displays.**

| Layout | Before | After |
|---|---|---|
| 1 to 4 players (the game's own), 5 to 12 players on one display | centred (within half a pixel) | unchanged, pictures byte-identical |
| 2 players side by side (`MKW_TWO_PLAYER_VERTICAL=1`) | **both numbers on the divider**, a quarter of the way down and three quarters down | centred in each half, at the game's 2-player size |
| Two displays / two-screen preview (`MKW_DUAL_DISPLAY=1`), 8 and 12 players | **a quarter of a cell off centre**, towards the middle of the display | centred |

## How it was measured

`Launcher\Capture-Countdown.ps1` plays a headless race on Luigi Circuit at each of 15 layouts and saves the frame
after race steps 265, 325, 385 and 440 (3, 2, 1, GO). A script finds the number by its colour in every cell and
reports its centre against the cell's centre and its height. Frames are 892 x 456 (1785 x 456 on two displays).

Sheets (not in the repository): the conductor's session notes, folder `countdown-position`:
`countdown-cells-before.png` / `countdown-cells-fixed.png` (one cell per layout, same height, with the numbers) and
`countdown-frames-before.png` / `countdown-frames-fixed.png` (whole frames, cell centres in cyan, the number's box
in magenta). The raw frames are in `D:\mariokart_8_player\countdown-caps`.

## Position and size, after the fix

Every cell of a layout measures the same, so one row per layout. "Off centre" is the number's centre against the
cell's, as a share of the cell.

| Layout | Cell (px) | Off centre x / y | Number's height (px) | of cell height | of cell width |
|---|---|---|---|---|---|
| 1 player | 892 x 456 | 0.0% / +0.3% | 53 | 11.6% | 5.9% |
| 2 players | 892 x 228 | 0.0% / +0.2% | 53 | 23.2% | 5.9% |
| 2 players, side by side | 446 x 456 | 0.0% / +0.3% | 53 | 11.6% | 11.9% |
| 3 and 4 players | 446 x 228 | 0.0% / +0.2% | 37 | 16.2% | 8.3% |
| 5 and 6 players (3x2) | 297 x 228 | 0.0% / +0.2% | 25 | 11.0% | 8.4% |
| 7 and 8 players (4x2) | 223 x 228 | +0.2% / +0.2% | 19 | 8.3% | 8.5% |
| 9 players (3x3) | 297 x 152 | 0.0% / +0.3% | 25 | 16.4% | 8.4% |
| 10 to 12 players (4x3) | 223 x 152 | +0.2% / +0.3% | 19 | 12.5% | 8.5% |
| 8 players, two displays (2x2 each) | 446 x 228 | 0.0% / +0.2% | 19 | 8.3% | 4.3% |
| 12 players, two displays (3x2 each) | 298 x 228 | -0.2% / 0.0% | 12 | 5.3% | 4.0% |

TV screens (the spare cells at 5, 7, 10 and 11 players) and the fourth screen of a 3-player race show no
countdown, as intended.

**Size on one display follows one rule:** from 3 players up the number is the 4-player number scaled with the
cell's width (8.3 to 8.5% of it at every count). The game's own 1- and 2-player numbers are 5.9% of the width.

**Size on two displays did not follow it; fixed in the section below.** A cell of the 8-player two-display layout
is exactly a 4-player quadrant (446 x 228), yet its number was 19 px tall against 37 px in a 4-player race; at 12
players the cell equals a 6-player cell and the number was 12 px against 25.

## Two displays: the HUD of one display (Dec 13, 2026, `w/dual-display-hud-size`)

The user's pick from the pictures above: "Match one display". On two displays each display shows half the grid's
columns, a layout that exists on one display too: 8 screens are 2x2 a display (the game's 4-player screen), 12 are
3x2 (the six-screen grid). The HUD was sized by the double-wide grid's row instead:

| HUD part | 8 on two displays, before | 4 players | 12 on two displays, before | Six-screen |
|---|---|---|---|---|
| Cell scale (countdown, FINISH!, margins) | 0.5 | 1 | 0.33 | 0.67 |
| Place, lap, item (`element`) | 0.72 | 1.0 | 0.80 | 0.80 |
| Minimap (`map`) | 0.55 | 1.0 | 0.55 | 0.40 |
| Battle timer and score (`topCentre`) | 0.55 | 1.0 | 0.55 | 0.60 |
| Name balloons | 0.70 | 0.70 (measured) | 0.70 | 0.75 |
| "1/3" without the word LAP (`compact`) | yes | no | yes | no |

**Fix:** `HudGrid()` next to `RaceGrid()` (`screens.part.h`) gives the HUD's values: the race grid's row on one
display, and on two displays the row of the layout one display shows (the 4-player values for 2x2, the 3x2 row
for 3x2; F10's element tuning follows that row). `HudCellScale()` and `HudColumnSide()` are the cell scale and the
outer side within one display. `hud.part.h`, `hud_layout.part.h`, `coin_stacks.part.h` and `name_balloons.part.h`
read these. Grids, cells, cameras, dividers, the wipe and the sound panning still read `RaceGrid()`.

Measured in player 1's cell, same race, same step (px, width x height):

| | Countdown | Place ("12th") | Lap |
|---|---|---|---|
| 6 players, one display | 19 x 25 | 61 x 38 | 79 x 18 |
| 12 players, two displays | 19 x 25 | 61 x 38 | 79 x 18 |
| 4 players, one display | 28 x 37 | 76 x 43 | 99 x 32 |
| 8 players, two displays | 28 x 37 | 76 x 43 | 99 x 32 |

12 on two displays is the six-screen HUD exactly. 8 on two displays is the game's 4-player HUD exactly, arrangement
included (user, Dec 13, 2026, on the first sheet, where the solver had put the place above the lap: "Match 4p
layout too"): with four of the game's own screens (`FourPlayerHud`, `hud.part.h`) each control stays where the game
put it in its quadrant and is moved to its cell (`PlaceAsFourPlayers`); the outer-edge placement, the compact lap
and the HUD solver are skipped. The HUD size setting scales the place, lap, item window and battle points about
their cell corner, as at 1-4 players. Battle's coin stacks move the same way (`coin_stacks.part.h`). Screens 5-8
use the layout of screens 1-4 in the same position on their display. With fewer than four of the game's own
screens the solver keeps placing them, at the 4-player sizes.
Sheets (the conductor's session notes, folder `countdown-position`): `dual-hud-cells.png` (player 1's cell: one
display, two displays now, two displays before, at the countdown and racing, with the sizes) and
`dual-hud-frames.png` (whole two-display frames at 8 and 12 with the one-display frame under each).

Checks: 1 to 12 players on one display and 2 players side by side are byte-identical to main (13 layouts, 5 frames
each). `Pre-Playtest-Check -Only M8,M12,B8,M2` passes, and `-Only M8,M12,B8,C8 -Switch MKW_DUAL_DISPLAY=1` passes
(the first two-display cases the check set has run). Exe 62DC0EC79BF0.

Not tested: battle and coin HUD on two displays by picture (B8 and C8 pass; no capture), the HUD size setting
other than 100% at 8 on two displays, players moved across displays in Screen Settings (a control keeps the side
its layout was built for), FINISH!, F10's two-screen preview by picture (same code path), two real monitors.

## Two displays: each map highlights its own players (Dec 13, 2026, `w/two-display-map-highlight`)

The user: "only your screen's player characters are highlighted on the map instead of all player characters".
On two displays the minimap is drawn once per display, and until now both maps gave every player the game's
local-player look. Now each display's map gives it only to the players whose screens are on that display; the
other display's players look as the game draws any other racer.

**What the game's look is.** `CtrlRace2DMapCharacter::CalculatePosition` (USA 0x807E1B20) sets four panes of the
icon control (+0x1B8: the icon, two overlays, the cone) each frame from the racer's player type. A local player
gets the cone in its HUD colour, a bigger icon and full opacity; any other racer gets no cone, the smaller icon
and the lower opacity. In a team battle the team ring stays on both. Only those panes' alpha, visibility and
scale differ; the function reads the racer and writes the panes, nothing else.

**How it is done.** The hook on that function (`name_balloons.part.h`) first runs it once with the racer's type
set to CPU and notes the four panes' alpha, flags and scale (`g_mapIconPlain`, `hud.part.h`), then runs it as
before, so the icon ends the frame exactly as it did. `DrawSharedHud`'s per-display draw puts the noted look on
the icons of the other display's players, draws, and puts the local look back. Which display a player is on is
read from the screen's cell (`DisplayOfScreen`, `screens.part.h`), so players moved in Screen Settings follow
their display. No new art and no new numbers: both looks are the game's own. On one display none of it runs.

**Own players on top** (`w/map-own-on-top`; the user picked "own on top"). The game orders the icons two ways,
and gives a local player the higher value of both: the control's draw order (+0x7C, which `ControlGroup::Draw`,
USA 0x805B9FB4, sorts the map's children by each time it draws) and the z of the icon's pane (control +0x198;
the HUD draws with a depth test). Both are noted from the same not-local run and put on with the look. They
also fall with the racer's place, so a not-local icon is not always under every local one; the other display's
icons therefore move down together, by just enough to sit under this display's lowest player. Moving only the
draw order was not enough (seen in pictures): an icon drawn first with the nearer z still covered the players.

Pictures: `Launcher\Capture-Countdown.ps1 -Only p8dual,b8dual,p12dual -Steps 1300,1700` (`b8` and `b8dual` are
new layouts: Balloon Battle at 8).

Checks: 1 to 12 players, 2 side by side and Balloon Battle at 8 on one display are byte-identical to main (14
layouts, 4 frames each). `Pre-Playtest-Check -Only M8,M12,B8,B12` passes, and passes again with
`-Switch MKW_DUAL_DISPLAY=1` (logs show the switch on). Exe 0AEE4DFB33F2.
With own players on top (exe 68AAEBF257A9): the same 14 one-display layouts identical, the same eight checks pass.

Not tested: players moved across displays in Screen Settings, F10's two-screen preview by picture (same code
path), coin battle, two real monitors.

## Where the number is placed (code)

- **The game:** the countdown and FINISH! are two `count_<n>.brctr` controls per player in the race HUD page
  (`Pages::RaceHUD`), built after that player's place, lap and item window. When one shows, the game moves it from
  (0, 0) to a fixed spot: x 0 or +-208 units, y 0 or +-114, the middle of that player's screen on the game's 832 x
  456 canvas.
- **5 to 12 players** (`hud.part.h`, `DrawSharedHud`): each control is moved from its 4-player quadrant into its
  cell by `PlaceInCell`, then `CentreCountInCell` centres the countdown. Spectator cells borrow a human slot's
  countdown (`drawBorrowedCountdown`).
- **2 players side by side** (`hud.part.h`, `LayoutTwoVertical`): moves each player's controls from the top or
  bottom half into the left or right half.

## The two faults

1. **Side by side:** the 1-4 player path records each HUD control with its owner slot from the control's name
   (`CtrlRace..._%d_%d`). The countdown's name has no slot, so it was recorded as a shared control and
   `LayoutTwoVertical` never moved it: it stayed at the game's top-half and bottom-half spots, which lie on the
   divider of a side-by-side screen. Fix (`tv_tower_rows.part.h`): a `count` control belongs to the per-player
   group built just before it, the rule the 5-12 player path already uses.
2. **Two displays:** `CentreCountInCell` centred y but kept x as "the cell's middle plus the control's offset from
   its quadrant's middle". That offset is zero only on a canvas 832 units wide. On the double-wide canvas the
   quadrant's middle is at +-416 and the control is still at +-208, so every number sat 208 units times the cell
   scale off centre: a quarter of a cell. Fix (`hud.part.h`): x is the cell's middle, as y already was. FINISH!
   uses the same function and moves with it. A window wider than 16:9 (the 5x2 and 6x2 grids, doc 74) takes the
   same path; not captured here.

## Checks

- All 15 layouts captured before and after: 1, 2, 3 to 12 players on one display are byte-identical (4 frames
  each); side by side and both two-display layouts are centred after.
- `Pre-Playtest-Check -Only M8,M12,B8,M2` on the fixed build (exe A9F86EC26105): 4 of 4 passed.

## Not tested

- FINISH! on two displays and side by side (same code path as the countdown; no capture at the finish).
- Wide windows (32:9), battle mode, 30 fps, the 10-player 3-2-3-2 test grid.
- A real second display: the two-display captures are the double-wide frame, not two monitors.
