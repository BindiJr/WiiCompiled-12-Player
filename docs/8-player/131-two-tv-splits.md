# 131. Two TVs: every split, tested without the game

Jan 1, 2027, branch `w/split-rules`. User, after 6 players (3 and 3) got five screens on TV 2: "is there something we can do
going forward to fix such logical issues with multi screen gameplay proactively".

There are 66 ways to divide 2 to 12 players over two TVs (1 to 11 on each), and 8,166 ways to seat them. The game checks play
about a dozen. 3 and 3 wasn't one of them.

## What there is now

- **`runtime/include/two_tv_layout.h`**: which TV and which cell every race screen has. It was inside the game's code
  (`screens.part.h`, `menu_front_end.part.h`); the game now asks this file, so the test checks what really runs.
- **`mkw_two_tv_layout_tests`** (a unit test, so at every merge): all 8,166 seatings, 5 to 12 players on one TV, and the cells' shapes, in 0.02 s.
- **`Launcher/two-tv-sheet.py`**: all 66 as one picture, for what rules can't judge.
  `mkw_two_tv_layout_tests --list > splits.txt`, then `python Launcher/two-tv-sheet.py splits.txt sheet.png`.

## The rules

1. Every player has one screen, on the TV they chose, and no two screens share a place.
2. A TV is cut into what its own players need: 1, 2, 4, 6, 8, 9 or 12 cells. A spare camera never makes it more.
3. A TV's players are in order, its spare camera after them, one at most.
4. No cell is empty while there is a screen to spare. There are 12 screens in all, so these splits leave cells black: 12 players
   as 7 and 5, 9 and 3, 10 and 2 or 11 and 1, and 11 players as 10 and 1.
5. With the TVs swapped everything is the mirror image.
6. From 5 players on a TV a cell is never narrower than 0.66 (4x2 on a 4:3 TV) or wider than 2.4, at 4:3, 16:10, 16:9 and 21:9
   (one TV: 32:9 as well, where 9 and more are in two rows). 1 to 4 on a TV are the game's own screens.

With the old bug put back, the test fails for 3 and 3 and for 3 and 4 (either way round).

## More than 8 on one TV, everyone on one

User, Jan 1: "address more than 8 and everyone on one".

- **Up to 11 on one TV** (was 8): 9 as 3x3, 10 and 11 as 4x3, with the HUD sizes those grids have on one TV. With 9 the minimap is
  off on that TV only (its centre is a player's screen, doc 117); the other TV keeps its map.
- **Everyone on one TV is refused** on Screens: the last pick waits and the page says "Everyone is on Screen 2.  Someone has to
  switch.", as Teams does. That race is the rules' one TV; with 3 or 4 players the game used to move some of them over unasked.
- Screens shows how many are on each TV, without "/ 8".
- Two linked games (doc 130) still take at most 8 a side.

## TV shapes

The layout follows the main window's shape, 4:3 to 32:9. TV 2 gets a picture of that same shape: on a TV of another shape it has
black bars and is never stretched (read in the code, not tried on two TVs). Still rough (doc 74): 2 players are one above the other
on ultrawide too, and at 32:9 some of the game's own displays for 1 to 4 players stay at their 16:9 places. With two TVs of 32:9,
9 or more on one of them are in three rows, 2.7 to 3.6 wide.

## What it doesn't see

Drawing, sound, the HUD's place in a cell, and a real second TV. The older game-side pages' choices aren't in it. The game checks FETV*, FEBATTLE4/10 and CPUTEAM7TV2 go on playing some of the splits.
