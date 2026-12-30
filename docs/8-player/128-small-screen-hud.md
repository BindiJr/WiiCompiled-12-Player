# 128. The race HUD at every player count

Built on `w/small-screen-hud` (from main `422c7985`), Dec 29-30, 2026. The user picked the look, "plain metal", from
mockups. The first version (from 5 players up, shaded like the game's own numbers) is in the branch's first four commits.

## Why

With 5 to 12 screens the game's four-player numbers are drawn at a quarter of their size or less, and their see-through
fill, dark side and double shadow run together. The first version fixed that but looked cheap next to the game, and 1-4
players had another HUD. The user asked for one HUD at every player count, cleaner than the game's, with shadows, and with
the same space at the side on every screen.

## What it looks like

- **Face:** one top-to-bottom metal curve with light brushed streaks, in the player's or team's own HUD colour.
- **Edges:** a thin light rim, brighter at the top; a dark steel side with a trace of the colour; a thin black outline.
- **Shadow:** soft, about half black, down and to the left. The item frame and the coins have it too.

### Colours

Each of the twelve players and the two teams has three colours in `kTones` (`small_hud.part.h`): a shaded one, a lit one and
a light end. The metal curve goes from the shaded to the lit one, its bright band and the rim towards the light end.

One colour times a grey, as it was at first, turned yellow into olive and made every colour darker than the game's. The
lit ones are now as bright as the game's own solid words (players 1-4 measured on them, 5-12 worked out from their two
colours, never over 200 of 255), and each shade keeps its own hue. Measured in the game, the mean brightness of the face is
within 2% of the mockup's for all fourteen.

The set is picked by the player's number, or the team in a team race, not by reading the game's panes. In sudden death it
is the player's own number.

## Where things are

The same on every screen, also the right-hand ones: item box top left, place bottom left with the lap under it, coins and
count bottom right. One margin, 0.24 of the place's height, from the screen's edge to the outline (the shadow is outside
it). With one player the time stays top right in the same digits, and the minimap stays.

| Screens on the TV | Place height at 1080p | The word LAP |
|---|---|---|
| 1 | 190 | yes |
| 2 | 150 | yes |
| 3-4 | 136 | yes |
| 3x2 | 126 | yes |
| 4x2 | 112 | no |
| 3x3 | 108 | yes |
| 4x3 | 98 | no |

The lap is 0.42 of the place, the count 0.68, the item box 0.98. "Race HUD size" scales all of it. The count's digits are
centred in one column as wide as the widest, so a narrow "1" ends a little further from the edge.

Each TV of a two-TV race uses its own grid's sizes, uneven splits too. The incoming-item badge moves sideways only as far
as needed to clear the place, the lap and the count. The "+1" and "-1" are shown over the coins and don't rise through them.

**Unchanged:** time trials (they have no place), battle, name tags, menus, results.

## How it moves

The slide in and the fade at the finish are the game's own. When the lap or the count changes, it lands with a small bounce
of 7 frames.

**A place won or lost turns the number over** like a thick metal plate, the new number on its back: up for a place won, down
for one lost. It lifts off the screen, comes at you, hits, and a white ghost flies out of the hit. All timing is in frames of
the race's clock (60 a second):

| What | Frames |
|---|---|
| The turn, 0 to 180 degrees with a small swing back first | 0-10 |
| Lift (up, the shadow further off and lighter) | 2-13 |
| Size: 0.95, 1.14, 1.30, then 0.82 on the hit, 1.07, 1 | 0-17 |
| The face towards white, half way at the hit | 2-20 |
| The white ghost: 1.12 to 2.6 times the size, fading | 11-23 |
| Down on landing, a tenth of the height (a place lost only) | 9-18 |
| One white line across the face (a place won only) | 13-26 |

- Every number to tune by feel is a named constant at the top of "the place's turn" in `small_hud.part.h` (`kFlip...`,
  `kGhost...`).
- It is never drawn between 70 and 110 degrees, where it would be a dark sliver.
- The plate's sides are the number's own shaded colour, not black.
- It begins as the place changes. The game's own picture changes only when its spin has ended, a quarter of a second later,
  so the place comes from the race itself (`LivePlace`); the picture still decides which language's art is used.
- A change before the old number has gone sends the turn to the newest number. A later one waits until the number has landed
  and then turns on, with what is left of the swing. Only the newest one waits.
- Before the start the number is just set.
- The ghost and the plate stay in the player's own screen.

"Original" keeps the game's own spin and ghost.

## Where the art comes from

Nothing of the game's is in the repo. All of it is read from the player's disc when the first race HUD is built:

- Places 1-12: `tt_position_no_st_64x64_01` to `_12` from the race files, in the disc's language.
- Digits 0-9 are cut from those same pictures, their ends hidden by "nd", "rd" and "th" mended.
- "/", "+", "-", ":" and "." are drawn by us with the digits' lean.
- The word LAP comes from the race files too.

If a picture isn't what we expect, the log says so and the game's own HUD is used.

## How it draws

- `race_hud_paint.part.h`: the painting. It takes the shapes, not the shading, from the art.
- `small_hud.part.h`: which pieces, where, and how they hang on the game's panes.

Each piece is painted at the exact size it has on the window, while the race loads, on several threads: about 0.13 s, in
which nothing is on screen yet. It takes 1.5 MB (12 on one TV) to 5.4 MB (1 player) of the race scene's own memory, and is
kept for the next race. Nothing is allocated during the race.

**One picture for every colour.** A picture holds how each pixel is mixed: red is shaded to lit, green is towards the rim,
blue is the level (0 is the black outline) and alpha is the cover. The pane's material mixes the player's three colours from
it in three stages. So a piece is one pane with its shadow in it, where it was three.

**The place** has its shadow apart and isn't one of the game's panes, because the game spins and shrinks that whole branch
at a change. It is drawn after the control (or after the lap, when that comes later, so it always lies over it), with one
pane moved about by `Brush`: flat at rest, and for the plate with a perspective of its own. The sides are the number's outline
drawn 3 to about 18 times from back to front.

**High frame rates:** the frame interpolation makes in-between frames of everything with a perspective, and half way through
the turn is the edge. Every other frame is therefore drawn from 64 times as far away with the same picture, which the
interpolation takes for another object and leaves alone.

With 12 players on one TV the whole thing costs about 0.1 ms of the game thread's frame (two undisturbed pairs, 0.09 and
0.11, against `MKW_SMALL_HUD=0`).

What number the lap and the timer show is read from the picture the game has put on its pane. No new hooks.

## Switches

| Where | Does |
|---|---|
| F10 > Players > Race HUD: New / Original | Saved as `[eight_player] new_race_hud`; from the next race |
| `MKW_SMALL_HUD=0` or `1` | Wins over the setting for one run |
| `MKW_TEST_HUD_PLACE=1` | Testing: every 3 seconds the place is won, lost, and won twice within 6 frames |
