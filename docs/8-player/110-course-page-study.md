# 110. The course page: the movies, and how close it can get to the game's

Row 4q of doc 40, Dec 22, 2026. The user asked two things: make sure the course movies play, and see how close the
course page can get to the game's own course select while every course stays votable from one screen.

## 1. The movies play

They already worked; nothing needed fixing. On `w/fe-courses`, two test-only additions show it:
- `front_end_movie.cpp` logs each cup's first frame that reaches a texture: `movie: <cup>: playing (a frame taken)`.
  If no texture takes it, the log says so.
- The course-page test takes a second picture, `fe-courses-early`, half a second before `fe-courses`.

Runs on this PC (FE12 on one TV, 12 players; FE8 cut to 2 players, the smallest the test gives):
- every cup a cursor is on logged "playing";
- between the two pictures, the preview and every tile in a row a player is on changed;
- rows nobody is on stayed still and dimmed. That's by design: only cups with a cursor play.

The picture pairs are `movies-c12.png` and `movies-c2.png` in `D:\mariokart_8_player\notes\front-end-3\courses\`.

Not checked: the arenas (battle) page, and the page's frame time.

## 2. The game's page, piece by piece

The game shows one cup at a time (`screen-REFCOURSES-1.png`):

| Piece | The game | Ours today |
|---|---|---|
| Course button | The movie under a warm olive wash; dark gold rails top and bottom, a bright yellow line on the focused one; the name big in cream with a thick brown outline, dimmer when not focused | The movie band, dimmed when idle; a thin frame in the player's colour; the name small and white |
| Cup | A big cup icon over a blue-to-teal checker banner fading at both ends, the cup's name in the buttons' style | The cup icon at the row's start |
| Title bar | "Courses"; "150cc VS" in the band at the bottom right | "Courses"; race, class, mode and TVs at the top right |
| Preview | None: each button is its own preview | A big movie with the name under it |
| Vote | Online only: the vote rows and the gold roulette | The same rows; the roulette's turning gold is in `w/fe-fidelity` (doc 108) |

## 3. Options

Both keep all 32 courses on one screen, every player's cursor shown, and the movies as they are. Pictures:
`mock-A.png` and `mock-B.png` (script `tools/mock.py`, the bands from the disc's own movies).

**A: today's page in the game's dress (recommended).**
- Every tile becomes the game's course button: gold rails, the warm wash, the name big and outlined, dim when idle,
  bright when a player is on it.
- The preview gets the cup's checker banner and icon on top, and gold rails.
- The same moves, places and vote list.
- Cost: style only, in `front_end_page.cpp`. The banner uses the game's checker texture (`tt_pattern_chek`), tinted.
  About a day. No change to how it plays.

**B: eight cup columns, the game's page eight times.**
- Each cup is a column: its icon and banner, then four stacked buttons, as the game stacks them.
- Up/down moves within a cup, left/right between cups (today's moves, turned).
- The preview shrinks to the bottom left; the vote list becomes two columns of six beside it.
- Cost: a new layout and the moves turned (about 2 days). Course names get smaller (the columns are 226 wide);
  the long ones ("N64 DK's Jungle Parkway") get small. The preview loses most of its size.

A is the closer of the two to the game's look for the least: the buttons are what make the game's page look like
itself, and A gives every tile those. B copies the game's stacking but costs the names and the preview.

## 4. The user's pick (Dec 22, 2026)

**B, with Nitro and Retro cups by turns.** Each Nitro cup sits beside the Retro cup of the same rank: Mushroom,
Shell, Flower, Banana, Star, Leaf, Special, Lightning. Picture: `mock-B2.png`. The build is to be sequenced after
`w/fe-fidelity` (doc 108), which owns `front_end_page.cpp` and `menu_front_end.part.h` this round.

## 5. Built (Dec 22, 2026, `w/fe-courses`)

- Eight cup columns in the picked order. Left/right moves to the next column's cup in the same row; up/down moves within
  the cup. Arenas are unchanged apart from the cursors.
- Each column has its cup icon over the game's checker banner (`tt_pattern_chek_alpha_nasi` over a blue-to-teal fade)
  with the cup's name in KartLit.
- Each course is a button of 220 x 86: its band of the cup's movie, dark gold rails that turn bright when someone is on
  it, and an olive wash when nobody is. The name is KartLit when lit and KartDim when not, and each name is fitted to
  its own size from 40 dp.
- Who is on a tile looks as it does on the character cards (doc 109 A, the shared `who::` helper): the frame split in
  everyone's colours, a numbered tab each on the top edge (white-edged once voted), and "+N" past 4.
- The preview sits under the columns at the left, with the vote list beside it in two columns of six.
- Checks: FE12, FE8 and FEDEMO pass. The course page's "text inside its boxes" holds at 12 players and at 2.
- Cost (FE12, MKW_PERF_STATS, this PC):
  - our part: 0.04 ms a frame;
  - busy ms a frame on the course page: median 0.67-0.71, against 0.64-0.70 for the old page.
- Pictures (`D:\mariokart_8_player\notes\front-end-3\courses\`): `B-w12.png` (12 players), `B-w2.png` (2),
  `B-p12.png` (11 on one course, "+8"), `B-p4.png` (3 on one course).

## 6. Cup colors and votes (Dec 28, 2026, `w/teams-courses`)

- Each cup has its own color (the user's idea), `MKW_CUP_COLORS` 2: the checkered banner, and, dimmer, the edges and rails of its
  courses while nobody is on them. The dim over a resting course is neutral at the olive one's darkness (the user: no color over
  the courses, too busy). 1 is the banners alone, 0 the blue banners and the olive courses. Arenas are left alone.
- A vote doesn't cover the course: one frame in the colors of everyone on it, as thick on all four sides, at the tile's own edge
  (whole pixels, so it closes at any window size). Who has voted: the white edge of their number, and their lit row.
- A player's row keeps its place, by player number, and names the course they are on, dim until they vote.
- The tabs on a tile: this TV's players still choosing, its others, then the other TV's.
- Every vote for one course: no draw, that course at once. A vote the pick countdown made isn't in the draw unless the
  countdown made them all.
- Four courses of a cup stand 10 apart, the cups 14 (they were 14 and 12). At 4:3 (a cup a row) 6 and 10.
