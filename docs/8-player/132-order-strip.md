# 132. The race order between the rows, spectator cameras in every free cell, and ultrawide

Jan 1, 2027, branch `w/order-strip` (on top of `w/split-rules`, doc 131).

## The race order strip

User: "for certain screen sizes a map like this might make more sense" (Mario Kart 64's four players), then "draw it twice for
each fencepost" and "spaced by distance".

- **Where:** a TV whose race has no minimap (doc 117: 9 players on it, or a coin twist), on every line between two rows of
  screens: both lines with 9. Battles have none. One row, or one player: none. Every other race keeps its map.
- **What:** every racer's face in race order, the leader on the right, as far apart as they are on the track
  (`order_strip_fit.h`: never more than 0.72 of two faces over each other, and the whole line is 0.06 to 0.6 of a lap).
  This TV's players are larger, in a frame of their colour and on top.
- **Size:** tied to the size of that grid's place number. The first was 46 and 34 pixels at 1080 lines with 9 players; the user
  couldn't read it ("should be larger to be readable on a tv"); 72 and 54 were "a bit too large", so 58 and 44, in between.
- **Nothing under it:** the numbers, name tags and the incoming-item badge move clear of it. (Badges drawn over the faces were
  tried on Jan 1; the user preferred them under.) With 1 to 4 players the badge now also keeps off the place, lap and coins, as it
  did from 5.
- The faces are the character select's, read from the disc. A Mii's is the one the game made for its minimap.
- It reads the race and changes nothing in it. Its cost is too small to measure (9 players, on against off; the faces are painted, and whose is whose worked out, once a race). `MKW_ORDER_STRIP=0`: none. Needs "Race HUD: New".

## Spectator cameras in every free cell

User: "the blank screen should be the spectator cam". A race can now have 14 screens, so no split of two TVs leaves a cell black (12 players as
7 and 5, 9 and 3, 10 and 2, 11 and 1; 11 as 10 and 1). Each spare cell shows its own course camera. Players stay at 12.

They are there only in those splits; every other race has 12 screens or fewer, and its loops and buffers stop there. A camera's
screen has no HUD, sounds or Lakitu of its own, and leaves out what its view doesn't see, as a player's does.
**Cost** (this PC, 12 players, two runs each, alone): 7 and 5 with 14 screens against 6 and 6 with 12: game thread 5.9 ms a frame
against 5.5, the drawing thread 4.6 against 4.3, 4,760 draws against 4,220, 60 fps in both.

## A TV's own map

On an uneven split the map was sized for the TV with more screens; each TV now has the size its own count has.

## Two players on ultrawide

User: no one wants a 2-player display pinned to the far left and right.

- **Side by side from 2.1 wide** (21:9 and wider). One above the other, each screen is 4.7 wide at 21:9: little road, and the
  numbers far from the kart. At 16:9 and 4:3 they stay one above the other. `MKW_TWO_PLAYER_VERTICAL=1` always, `0` never (doc 83).
- **Any wider screen** keeps its numbers in a centred area no wider than 16:9 of the TV's height shared among its columns.
  A 16:9 TV is unchanged.
- With black bars on, both go by the picture, not the window.
- Side by side had a fault since Dec 11: the map's heads and finish line stayed where the game had them, beside the map. They move with it now.

The boot case M2 (two players and two watched screens, `MKW_EIGHT_VIEW=1`) is a test mode the game never shows, and puts a
2-player display on four screens. Don't judge a layout by it; use a front-end case with `MKW_FRONT_END_PLAYERS=2` or 4.
