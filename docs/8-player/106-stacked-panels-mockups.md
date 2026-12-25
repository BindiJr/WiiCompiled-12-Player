# 106. Pick page with two-player stacks, and Mii picking without the sub-page (mockups)

Mockups only, Dec 21, 2026. Nothing is built. The user is thinking about the next Characters & Vehicles page. In
their words: "going back to the more double dash layout of just 2 person stacks ... the taller panels work better
for that many players". For Miis: "just you press A and that sticks you on the Miis then you start cycling".

## The pictures

The pictures are in `D:\mariokart_8_player\notes\front-end-3\stacks\` (game images stay out of the repo). Each is
1920 x 1080, with a caption strip below.

| Picture | What it shows |
|---|---|
| `A-12-one-tv.png` | Layout A, 12 players, one TV |
| `A-8-one-tv.png` | Layout A, 8 players, one TV |
| `A-12-two-tv.png` | Layout A, 12 players, two TVs (TV 1 shown) |
| `B-12-one-tv.png` | Layout B, 12 players, one TV |
| `C-12-one-tv.png` | Layout C, 12 players, one TV |
| `mii-a-a-then-cycle.png` | Mii picking, variant (a): five steps |
| `mii-b-shoulders.png` | Mii picking, variant (b): five steps |

**How they were made.** The scripts are `tools\mock.py` and `tools\mii.py` in that folder. Every game piece is cut
out of real 1080p captures, with its alpha: the background, title, Back button, help line, roster cells, P-tags,
models, Classic/Modern buttons and OK!.

The captures came from three places: `ownbadge\op-12-one`, `raw\tall`, and Mark's `mii3d-cap3`. The Mii bodies in
`mii3d-cap3` drew with zero alpha in that build, so the script takes their colour instead.

Three things in the pictures are stand-ins:
- **Text font.** Panel text is drawn in Segoe UI Bold as a stand-in for the game's font, at one size: 22 px, the
  12-player shared size from doc 85.
- **Model sharpness.** Models are enlarged from small captures, so they look soft. The page would render them sharp
  at panel size.
- **Mii pose.** Miis show in their kart pose, because no capture has a standing Mii.

## Layouts

In every layout, one column holds a two-player stack: P1 over P2, P3 over P4, and so on. Each panel shows, from top
to bottom:
- the P-tag;
- the 3D model;
- the name;
- the vehicle (two lines kept free);
- the step's control: Classic/Modern while on drift, OK! when done.

The name, vehicle and control sit at the same height in every panel. On the vehicle step, the arrows flank the
model, as on today's page. The pictures show players at every step: done, drift, vehicle, character, and choosing a
Mii.

| | Panels at 12 | Panels at 8 | Roster | Mii spots |
|---|---|---|---|---|
| **A**: three stacks each side of the roster | 180 x 371 | 275 x 371 | today's 5 x 5 (cells 129 x 141) | the 25th card |
| **B**: roster strip in the middle, stacks above and below | 302 x 250 | n/a | 13 x 2 (cells 100 x 110) | 13th column: outfit A over outfit B |
| **C**: as A, roster 6 wide | 180 x 371 | as A | 6 x 4 (cells 106 x 116) | a fifth row: outfit A card, outfit B card |

**Two TVs.** Each TV shows all 12 panels at the same size and place. Its own six players are bright, and the other
TV's six are dimmed, as today.

Dec 25: the other TV's players are at 0.627, the alpha the game draws an empty controller place at (160 of 255), every piece of the
card (`.far` in `front_end_page.cpp`), and their rows and cards on Courses too, except the one under the roulette's light.

**Drift buttons.** In 180-wide panels they stack (Classic over Modern). At 275 or wider they sit side by side.

### Reading "a 2 stack for each mii type"

In this game, Mii outfit A and outfit B are separate characters in the character list. My reading is that the user
wants each outfit as its own spot on the roster: a two-high stack, outfit A over outfit B.
- In B, that stack fills the 13 x 2 strip exactly (24 characters + 2).
- In C, the two outfits are a row of their own under a 6 x 4 roster (24 characters exactly).
- Either way, the outfit is picked by where you press A, and the left/right cycling below picks only which Mii.

The other possible reading is one stack per Mii size (small, medium, large). It isn't drawn, because a Mii's size
comes from the Mii itself.

### Recommendation

**Layout: A.** Its panels are the tallest: 180 x 371 at 12 players and 275 x 371 at 8. The roster and every
player's place stay as they are today. If the user likes outfit-as-a-card, take C's Mii row into A.

B makes the panels wider than tall (302 x 250), which is the opposite of what the user asked for. It also moves the
roster.

Panel size changes the card grid the other pick pages share (pick-pages rule). On our own pages, vehicle and drift
already live in the panel, so only the course and team pages would follow.

## Mii picking without the sub-page

**Variant (a): A on the Mii card, then cycle.**
1. The cursor on the Mii card shows the last Mii, like any character.
2. A locks you onto the Miis: arrows appear round the figure, with the Mii's name in the plate and "Guest 1/6" or
   "Wii Console 2/12" under it.
3. Left/right cycles the Miis: the console's Miis, then the 6 guests.
4. Up/down picks outfit A or B.
5. A goes on to the vehicle. B goes back to the roster.

**Variant (b): L/R from anywhere.**
1. On the roster, a hint "L Mii R" sits in the empty drift slot.
2. R jumps the roster cursor to the Mii card and shows the first Mii.
3. L/R step back and forth through the Miis.
4. X picks the outfit. Left/right still move the roster cursor.
5. A goes on to the vehicle.

### Which buttons are free

Our page reads every controller as a GameCube pad (aurora's mapping, `lib/dolphin/pad/pad.cpp`). Today the pick page
uses the stick/D-pad, A and B. Elsewhere, Y is random on the course vote, L/R change team or screen on the teams
page, and Start starts. On the pick page itself, **L, R, X, Y and Z are free**.

| Pad | L / R reach the page as | "Bumpers" | X / Y |
|---|---|---|---|
| GameCube pad | its L/R triggers (on click) | Z only (above R) | yes |
| Switch Pro / Xbox-style (SDL default) | the triggers: ZL/ZR, LT/RT | right bumper = Z; **left bumper not mapped** | yes |
| Classic Controller (on a Wii Remote over Bluetooth) | goes to the game's Wii Remote input, not our page (below) | | |
| Wii Remote held sideways | none | none | none (1, 2, A, B, +, -, D-pad) |

So **triggers work on every gamepad, but bumpers don't**: by default only the right one reaches the page, as Z.

Real Wii Remotes go to the game's own Wii Remote input. Neither `front_end_page.cpp` nor `menu_front_end.part.h`
reads Wii Remote input (a grep found none), so a Wii Remote player probably can't use our page yet. This isn't
checked.

### Recommendation

**Mii picking: (a).** It works on every pad with buttons the page already uses, and it follows the game's own order:
the Mii card, then a Mii. (b) can come later as a shortcut, since L/R are free on this page.

Two things are still open:
- with C's outfit cards, up/down isn't needed for the outfit;
- a standing Mii pose for the character step.

## The user's leanings (Dec 21, 2026)

These are not a final decision yet.
- **Mii picking: (a).**
- **Layout: leaning C.**

The user pointed out that the game already has its own icon for each Mii outfit: `tt_mii_suit_a` is the blue Mii
disc and `tt_mii_suit_b` the red one (MenuMulti `button/timg`). Both can go on the roster as their own cards, which
gets round the outfit choice altogether: you press A on Outfit A or Outfit B, then left/right goes through the Miis.
That's (a) with no up/down.

| Picture | What it shows |
|---|---|
| `C2-12-one-tv.png` | C at 12 players, with the two outfit cards (the game's own icons) |
| `C2-8-one-tv.png` | C at 8 players |
| `C2-mii-picking.png` | the five steps: cursor on the card, A, right, left, A |

The panel shows the chosen outfit's icon in its bottom slot while you go through the Miis. Script:
`tools\c2.py`.

## One size on every step (Dec 23, 2026)

The user, on a 12-player picture: "notice how that wario is way too fucking big, the characters are way bigger than
the actual karts that are rendered afterward". The character step and the vehicle step each filled the panel on their
own, so a standing driver was drawn about 3 times as big as the same one on their kart, over their own name tag.

- **The game's sizes.** It draws a standing driver at scale 1.6 (`MenuDriverModel::Update`) and a kart with its driver
  at 1.3, 1.2 or 1.1 (light, medium, heavy: `MenuKartModel::Update`), into pictures of one size. So a standing
  character's picture at 81, 75 or 69% of the kart's gives one size; the heads match on all 24.
- **The kart's size** is the panel's width, or the height the tallest rider takes under the name tag's row (57% of
  the picture, measured on all 24 characters on their 12 vehicles). At 12 players on 16:9 that is about 1.4 times what
  it was. The vehicle step's arrows go beside the vehicle's name, or under it in the narrow 12-player panels, to make the room.
- **Drawn smaller to fit:** the Booster Seat (its canopy: 71%) and Dry Bowser on all his steps (64%).
- **Feet and wheels** stand on one line.
- `MKW_TEST_FRONT_END_MODELS=1VVSCC` shows everyone at step S (0 standing, 1 on the vehicle) on vehicle VV of their 12,
  player p on card CC + p: how the sheets of all 24 were made.

Code: `PlaceStack` (`front_end_page.cpp`), `StandingPercent` and `TallPercent` (`front_end_layout.h`).
