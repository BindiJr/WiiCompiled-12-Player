# 128. A race HUD for small screens

Built on `w/small-screen-hud` (from main `422c7985`), Dec 29, 2026. The user picked the look from a mockup.

## Why

With 5 to 12 screens the game's four-player numbers are drawn at a quarter of their size or less. Their see-through fill,
dark side and double shadow then run together. Smooth numbers of our own were readable but lost the game's worn look. So
the numbers are now made from the game's **one-player** place pictures: same worn edges and shading, but solid.

## What changes, from 5 players up

| Piece | Now |
|---|---|
| Place | The one-player picture. Its brightness becomes the player's or team's own HUD colour: dark parts a dark shade, the middle the colour, highlights towards white. Black side, thin black edge, no see-through shadow. About 100 px high in a 480x360 screen |
| Cup twist count, "+1", "-1" | The same digits, instead of the Coin Runners ones. The coins over them are unchanged |
| Lap | One picture, "1/3", same digits. The word LAP stays on 3x2 and isn't shown on 4x2 or 4x3, as before |
| Item box | The square frame, thicker and in the player's colour. The pictures inside are the game's |
| Incoming-item badge | Moves sideways, only as far as needed to clear the place, the lap and the count. When it shows is unchanged |

Unchanged: 1-4 players, a TV with one or two players in an uneven two-TV split (the game's own large HUD), battle, name
tags, menus and results.

The player colours are read from the game's own number panes. Only the twelfth player's is altered: its near-black grey is
lifted to a mid grey, or the number would be black on black.

## Where the art comes from

Nothing of the game's is in the repo. All of it is read from the player's disc when the first race HUD is built:

- Places 1-12: `tt_position_no_st_64x64_01` to `_12` from the race files, in the disc's language.
- Digits 0-9 are cut from those same pictures (0 from "10", 2 from "2nd" and "12", the ends hidden by "nd", "rd" and
  "th" mended). No other language's files are needed.
- "/", "+" and "-" are drawn by us with the digits' lean and shading.
- The word LAP: whichever picture the game itself is showing.

If a picture isn't what we expect, the log says so and the game's own HUD is used.

## How it draws

`small_hud.part.h`. Each kind and size is painted once into a sheet: the shade in grey, which the player's colour tints,
and the highlights in white over it. All players share one sheet. The sheets live in 6 MB taken from the race scene's own
memory when the HUD is built, because the system heap has under 1 MB free. During the race our pictures hang on the
game's panes, so the slide in, the flash when a place changes and the fade out are the game's own.

What number to show is read from the picture the game has put on its pane, so nothing is added to the game's logic.
No new hooks.

## Switches

| Switch | Does |
|---|---|
| `MKW_SMALL_HUD=0` | The game's own numbers and frame everywhere, as before |
| `MKW_TEST_SMALL_HUD_FROM=3` or `4` | Turns it on from that many players, for pictures. Normally 5 |
