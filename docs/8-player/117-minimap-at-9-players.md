# 117. The minimap at 9 players

Dec 23, 2026, branch `w/minimap-9p`. **Decided and built: no minimap at 9 players on one TV, and none
at any player count while a cup twist is on.** The mockups below are how the first was decided.

## The decision, and what is built

The user (Dec 23, through the conductor): take the minimap off the screen for 9 players, since there is no graceful spot
for it. So neither A nor B.

- **The 3x3 grid draws no minimap:** course outline, heads, cones and finish line. VS, Team VS, Balloon Battle and Coin
  Runners. Without a twist, every other player count and layout keeps its map. (8 players in 3x3, the test switch
  `MKW_EIGHT_VIEW_EIGHT_3X3`, is the same grid, so no map there either.)
- **A race with a cup twist (docs 114, 115) draws no minimap**, at every player count and on both TVs (the user, later on
  Dec 23), so the coin counts can sit at the bottom. VS and Team VS only: battle has no twist and keeps its map.
- **One place decides:** `MapOffThisRace()` (`hud.part.h`), true for the 3x3 grid or a twist. The twist is read once,
  into `g_twistRace`, right after `Racedata::InitRace` copies the game mode into the race, so it can't change mid-race.
  (At the start of `RaceScene::OnEnter` that is too early: the first try there never hid the map.)
- **How:** at 5-12 players `DrawSharedHud` hides the map control for the draw, the same way it already
  hides a map parked off screen before the start; it is put back after. At 1-4 players, the game's own HUD, `HideMap14`
  does the same around the HUD page's draw (`Page_Draw`, `divider.part.h`) and touches nothing when the map is on. The game goes on updating the map. The HUD
  solver gets no map obstacle (`NoteMapForSolver`), so the coin count has nothing to move away from.
- **`MKW_MINIMAP_9P=1`** (test switch) draws it again, in both cases.
- **Left as it is:** a TV with a single player (an 8 + 1 split on two TVs) has its map in the middle of that screen.

**Checks** (Dec 23, build of `d0892a5`):

- 9 players, 16 pictures each from the opening to 10 s into the race: VS, Team VS, Balloon Battle and Coin Runners. No
  map in any, the countdown included. VS and Balloon Battle also at 16 steps from before FINISH! to the results: none.
- 8 and 10 players: 16 pictures each, byte-identical to MergePlay (the same code without this change); the map is there.
- `MKW_MINIMAP_9P=1` at 9 players: the map is back.
- M8, M9 and M12 pass; the 46 platform tests pass.

**Checks of the cup twist's part** (Dec 23, build of `eb03cbb`; 16 pictures each, opening to about 13 s into the race):

- `MKW_CUP_TWIST=bounty` at 1, 2 (stacked and side by side), 4 and 12 players, and 12 on two TVs (both TVs): no map in
  any, the countdown included.
- Twist off at 1, 4 and 12 players: byte-identical to MergePlay (48 of 48 pictures), the map is there.
- Balloon Battle at 8 players with the twist switch set: the map is there. `MKW_MINIMAP_9P=1` with a twist at 4: it is
  back.
- M8, M9 and M12 pass; the 47 platform tests pass.
- Not tested: a twist picked in the menus (only the test switch); the pause menu, the finish and the results with a
  twist on; a twist at 9 players; Team VS with a twist. At 1-4 players the coin count still picks its corner as if the
  map were there, until `w/cup-twist-race` drops its map test.

## The study

The user: with 9 players the minimap in the middle is a problem, since it sits on the middle player's screen; maybe
two smaller maps, one on each side.

## Where the map sits today

One map, centred on the TV (`DrawSharedHud`, size and height from `kGrids` in `screens.part.h`). On two TVs, one map
centred on each. Read from the code, and from pictures for 5 to 12 players on one TV and 8 and 12 on two.

| Players on a TV | Grid | The centre is | Whose view |
|---|---|---|---|
| 3-4 | 2x2 | a corner | nobody's |
| 5-6 | 3x2 | the line between the top and bottom rows, middle column | players 2 and 5, half each |
| 7-8 | 4x2 | a corner | nobody's |
| **9** | 3x3 | **the middle of player 5's screen** | **all of it on player 5's kart** |
| 10-12 | 4x3 | the line between columns 2 and 3, middle row | players 6 and 7, at their inner edges |
| 9-10 on a 32:9 window | 5x2 | the line between the rows, middle column | players 3 and 8, half each |
| 11-12 on a 32:9 window | 6x2 | a corner | nobody's |

9 on one TV is the only one-TV grid with the map wholly on one screen. On two TVs each TV follows the row for its own
count, so nobody gets it with 3-8 on a TV. **A TV with a single player** (an 8 + 1 split) also gets its map in the
middle of that player's screen; that is from the code, no picture taken.

## What limits the place

In 3x3 every cell has its item window, place and lap on the left and the coming coin count at the bottom right. So:

- A map **centred on a column line** covers the place of the player to its right (players 5 and 6), even at two thirds
  of today's size. Tall courses reach the lap too.
- **Around a point where four screens meet**, leaning to the left of the line, a space of about 108 units high (of 456)
  is free: under one coin count and above the next. Most courses fit at today's size; the tallest need about 87%.

## The options

Pictures: `D:/mariokart_8_player/notes/minimap-9p/`, 1920 x 1080, `daisy-*` (Daisy Circuit, the widest map) and
`ruins-*` (Dry Dry Ruins, one of the tallest).

| | In whose way | Heads at 1080p | Clear of place, lap, item, coins | Draws |
|---|---|---|---|---|
| Today | player 5, on the kart | about 39 px | yes | up to about 47 |
| A0: two, centred on the column lines (two thirds size) | 4, 5 and 6 at the edges | about 26 px | **no**: places of 5 and 6 | twice |
| A: two, where screens 1/2/4/5 and 2/3/5/6 meet | 1, 2, 4 and 5, right-hand edges | as today (34 px on the tallest) | yes | twice |
| **B: one, where screens 2/3/5/6 meet** (recommended then) | 2 and 5, right-hand edges | as today (34 px on the tallest) | yes | as today |

B keeps today's cost and puts the map in fewer views. A gives the left column a nearer map.

**Draws** are counted from the game's layouts, not timed: the course 1, the start line 1, each of 12 heads up to 3
(face and two shadow pictures), each of 9 players' cones 1. A frame of this race draws about 2,600 runs of geometry in
all, so a second map adds about 2%.

## How the pictures were made

Real 9-player races (deterministic, step 1500, cup twist on). Today's map was taken off player 5's screen and filled
in, so small smudges there are from the editing. The maps are the game's own `map_model` outline and head pictures, at
the racers' recorded positions; drawn at today's place they line up with the game's. Scripts are in `scripts/` there.

## For the build

- The map's outline size comes from the course's `map_model`; the solver only has a fixed 85% guess (`kMapInkShare`), so
  the fit needs the real bounds.
- Not in the pictures: the coin count's "+1" pop-up and the incoming-item warning can pass near the map. The pop-up
  belongs to `w/cup-twist-race`; check both on a tall course.
- A name balloon at a screen's top right can sit under the map (seen in the Dry Dry Ruins picture).
- Two maps would reuse the two-TV path in `DrawSharedHud` (the shared controls drawn twice), for the map only.
- Other player counts and 1-4 players keep their map.
