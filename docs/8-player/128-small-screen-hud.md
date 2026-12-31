# 128. The race HUD at every player count

Built on `w/small-screen-hud` (from main `422c7985`), Dec 29-30, 2026. The user picked the look, "plain metal", from
mockups. The first version (from 5 players up, shaded like the game's own numbers) is in the branch's first four commits.

## Why

With 5 to 12 screens the game's four-player numbers are drawn at a quarter of their size or less, and their see-through
fill, dark side and double shadow run together. The first version fixed that but looked cheap next to the game, and 1-4
players had another HUD. The user asked for one HUD at every player count, cleaner than the game's, with shadows, and with
the same space at the side on every screen.

## What it looks like

- **Sizes in steps** (Dec 31, the user: ours had no typographic hierarchy). The place 1, the coins' count 0.50, the lap 0.46, its total
  and the word LAP 0.32. The game's own are 0.38 and 0.26 for the lap; ours are a little larger, for the small screens.
- **White suffixes:** "st", "nd", "rd", "th" are white, so the number is read first.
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

Item box top left, place bottom left with the lap under it, coins and count bottom right. **On the right-hand screens of a TV
with 2 or more columns it is the mirror image**: the shared map lies over the middle ones, and covered player
2's place at 4 players and player 3's at 8 and player 7's at 10-12. It is the same where there is no map (9 players, a cup twist). One margin, 0.24 of the place's height, from the screen's edge to the outline (the shadow is outside
it). With one player the time stays top right in the clock's digits (below), and the minimap stays.

| Screens on the TV | Place height at 1080p | The word LAP |
|---|---|---|
| 1 | 190 | yes |
| 2 | 150 | yes |
| 3-4 | 136 | yes |
| 3x2 | 126 | yes |
| 4x2 | 112 | no |
| 3x3 | 108 | yes |
| 4x3 | 98 | no |

The item box is 0.98 of the place; a lap that stands alone (time trials) is 0.62, down to its total's foot. "Race HUD size" scales all of it. The count's digits are
centred in one column as wide as the widest, so a narrow "1" ends a little further from the edge.

**No number covers another.** In the time every digit has the same room, so nothing moves as it counts. The lap is in the clock's upright digits too, as in the game,
each only as wide as itself, with a slash of ours made of two pointed bars. In "+1" and "-1" the glyphs stand side by side with their whole pieces. (10, 11 and 12 are joined
in the game's own pictures and stay so.)

Each TV of a two-TV race uses its own grid's sizes, uneven splits too. The incoming-item badge moves sideways only as far
as needed to clear the place, the lap and the count. The "+1" and "-1" are shown over the coins and don't rise through them.

**Unchanged:** menus, results.

### Times

Every time drawn in a race, a battle or a time trial uses the game's own upright clock digits, in our metal: straight
sides, 45 degree corners, and the notches where two bars meet. (With the slanted race numbers, as at first, a time was hard
to read; the user said so.) A digit always takes its whole cell, so a 1 stands at the right of its own. The colon's
dots are a little shorter and closer together than in the picture, inside the digits' height: there they hang under it and a
thick outline joins them, and with our thin one it read as a semicolon. The word TIME and the
first 0 of the minutes are left out. The digits read are the ones the game drew last, so the time is one frame behind it.

### Battle

- **Own count** in the team's colour, 0.85 of the place's height, in the bottom corner. In sudden death the colour is the player's own, as in races.
- **Coin Runners:** the coin stack stands on the count, 0.62 of the place's height wide; none at 0. It shows ten coins at
  most, as the game's does. If a high one would reach the item box, its coins get thinner.
- **"+1" / "-1"** beside the count, towards the screen's middle. It grows and fades as the game's does.
- **Sides:** in battle only, the count and the item box are on the outer side of the TV, so on the right on its right-hand
  screens: the clock, the scores and the map are in the middle and would be covered.
- **Clock and team scores** once a TV, top middle, the scores under the clock: red, a light dash, blue, with the same gap on both
  sides. With one player they are top right.

| Screens on the TV | Clock height | Scores |
|---|---|---|
| 1 | 64 px | 0.505 of the place |
| 2 | 0.36 of the place | 0.6 |
| 3-4 | 0.36 | 0.676 |
| more | 0.36 | 0.55 |

**The coin stack** is the game's own 3D one, moved and sized (`SmallHudStack`, called by the stack's position hook in
`coin_stacks.part.h`). **On two TVs** that can't work: the game draws all stacks in one layer that covers the first TV only,
at that TV's size (with "Original" they are in the wrong places there; not changed). There the HUD draws the cup twist's stack
pictures instead, the same coin from the disc, at the same place and size, and the 3D ones are moved out of the picture.

### Time trials

Item box, "LAP 1/3" alone at the bottom left (0.62 of the place's height) and the time. At the end of a lap the game holds its time
for a moment; so does ours. The ghost's name tag, the map and the game's messages are left as they are.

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

- **Numbers 1-12** come from the Spanish split-screen places ("2.º"), where nothing lies over the number; the 8 from the
  French ones, because the Spanish 8 has a break in its light edge. This is the same in every language.
- **Digits 0-9**, for the count and the scores, are those same numbers (the 0 is the 10's).
- **Suffixes** come from the split-screen places of the language the game shows. "st", "nd", "rd" and "th", and the French "er" and "e", are then set in our
  own typeface (`hud_typeface.h`, `race_hud_type.part.h`) where the picture's stand: as tall, as far apart, each side 3.5% of a
  capital's height heavier than the typeface, which is the game's weight. They are 90-93% the same shape as the picture's. The
  Spanish dot and ring aren't letters (below 70%) and keep the picture's.
- **LAP** (TOUR, VUELTA) comes from the race files of that language.
- **The clock's digits, ":" and "."** are the game's `tt_d_number_3d_*` pictures (64 texels, the same in every language).
- "+" and "-" are drawn by us with the digits' lean, through the same code; the lap's "/" in the clock digits' style.

The port runs the NTSC-U disc only: English, French and Spanish. The pictures come in three texture formats (English IA4,
French IA8, Spanish mostly RGB5A3).

If a picture isn't what we expect, the log says so and the game's own HUD is used.

## The shapes

`race_hud_letters.part.h`. The pictures are 128 texels high and were made for a television, so they aren't copied or
enlarged: their shapes are worked out and drawn again.

- **Numbers are straight lines and sharp corners**, like the game's. The light edge in the picture gives the border. It is
  walked round, reduced to its corners, and each corner is put where its two sides meet, so none is rounded off or lost.
- **Clock digits** may only have sides level, upright and at 45 degrees. Their dull side in the picture is told from the face by
  its shading: a face goes up to white somewhere, a side never does.
- **Suffixes and LAP are curves**, with their corners kept. A suffix keeps its place and size beside the number, and its
  black outline cuts into the number.
- **Holes** are told by where they are in the picture, never by their size: 4, 6, 9, 0, A and P have one, 8 has two.
- **The black outline** has sharp corners on the numbers and round ones on the suffixes and LAP.
- **The side** is one flat plane for each edge, shaded by the way it faces, with a fine dark line between two.

A number whose fit has the wrong number of holes, too many corners, or less than 97% in common with the picture is drawn
with the picture's own border instead, and the log says which. None needs it today.

This is done once a game, when the first race HUD is built: about 0.17 s on several threads (the log has the time). The
unit test `race_hud_letters_tests.cpp` checks it on a made-up letter.

## How it draws

- `race_hud_letters.part.h`: the shapes. `hud_typeface.h`: our own letters, drawn by hand; `race_hud_type.part.h`: set in lines, and as cells of the text font.

- `race_hud_paint.part.h`: the painting. The finish, on those shapes.
- `small_hud.part.h`: which pieces, where, and how they hang on the game's panes.

Each piece is painted at the exact size it has on the window, while the race loads, on several threads: about 0.07 s, in
which nothing is on screen yet. It takes 1.6 MB (12 on one TV) to 5.5 MB (1 player) of the race scene's own memory, and is
kept for the next race. Nothing is allocated during the race.

**One picture for every colour.** A picture holds how each pixel is mixed: red is shaded to lit, green is towards the rim,
blue is the level (0 is the black outline) and alpha is the cover. The pane's material mixes the player's three colours from
it in three stages. So a piece is one pane with its shadow in it, where it was three.

**The place** has its shadow apart, its suffix's face a third time for the white, and isn't one of the game's panes, because the game spins and shrinks that whole branch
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
| `--race-time-trial` | Testing (command line, with `--race=<course>`): boots into a time trial without a ghost |
| `MKW_TEST_HUD_PLACE=1` | Testing: every 3 seconds the place is won, lost, and won twice within 6 frames |
