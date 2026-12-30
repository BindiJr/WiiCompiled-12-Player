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

The colours are read from the game's own number panes. Only the twelfth player's is altered: its near-black grey is lifted
to a mid grey, or the number would be black on black.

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

The slide in, the spin and white ghost at a place change and the fade at the finish are the game's own. New: when the lap
or the count changes, it lands with a small bounce of 7 frames, timed on the race's own clock.

The number, its light, its shadow and the ghost are separate panes that can each be moved, scaled and faded, and the old
and new places are known during a change. The user is still choosing a flip for the place; it can be built on these.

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
which nothing is on screen yet. It takes 1.3 MB (12 on one TV) to 4.5 MB (1 player) of the race scene's own memory, and is
kept for the next race. Nothing is allocated during the race.

What number to show is read from the picture the game has put on its pane, so nothing is added to the game's logic. No new
hooks.

## Switches

| Where | Does |
|---|---|
| F10 > Players > Race HUD: New / Original | Saved as `[eight_player] new_race_hud`; from the next race |
| `MKW_SMALL_HUD=0` or `1` | Wins over the setting for one run |
