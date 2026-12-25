# 119. Our menus with 2 to 4 players (survey and mockups)

Dec 24, 2026, `w/small-group-pages`. The user, on Characters & Vehicles with 2 players: too much empty space. Mockups
only; nothing is built until the user picks. Drawn by [mock.py](119-small-groups/mock.py) from real captures; the
pictures hold game art and are in `D:\mariokart_8_player\notes\small-groups\`.

## 1. The survey

| Page | 2 | 3 | 4 |
|---|---|---|---|
| Join | fine: the open places are the information | fine | fine |
| Rules, cup twist | fine | fine | fine |
| Characters & Vehicles | **empty**: a small kart in a 560x752 panel | **empty**, and a hole beside player 3 | roomy: tall panels half used |
| Teams | **empty**: one face a side | **empty** | **empty** |
| Screens (two TVs only) | roomy, a short visit; leave it | same | same |
| Courses | grid full, **bottom right empty**, one preview, player 1's | same | same |
| Standings between races | **empty**: 2 rows on a page for 12 | **empty** | **empty** |
| Cup is over, night is over | **left side empty** | same | same |

Looked at in captures with 2 and 4 players. 3 is read from the layout code; Teams from captures with 5 and 12.

## 2. Characters & Vehicles

**The game has the answer.** Its own vehicle page (`Pages::MultiKartSelect`) shows seven bars per player, only when
exactly 2 play: Speed, Weight, Acceleration, Handling, Drift, Off-Road, Mini-Turbo, in the player's colour. Our page
dropped them. The values are on the user's disc: `parameter/machine_para.bin` in `MenuSingle.szs` / `MenuMulti.szs`,
63 rows of seven big-endian s16: 27 characters by id (24-26 the Mii sizes), then 36 vehicles by id.
Bar = (character + vehicle + 5) / 30; Speed = (character + vehicle + 10) / 35.

- **A (pick): the garage.** The 12 vehicles of the weight class at once instead of arrows, and the seven bars, under the
  kart. Cards, panel sizes and text sizes stay. The D-pad moves on the 6x2 grid; it is dim off the vehicle step.
  At 3: three panels of 370 and the cards between them, so no hole. At 4: today's 275-wide panels, vehicles 3x4, bars
  in one column. **From 5 today's layout**: panels are 371 high there and the grid does not fit.
- **B: numbers only.** Today's page with its arrows, plus the bars. Closest to the game, least work.
- **C: cards on top.** Two rows of cards, wide panels under them (our 4:3 page's shape). Fills best, but the page changes
  shape between 4 and 5 players.

To settle in the build: a mode that allows only the standard kart and bike shows two pictures (`SlotShown`,
`menu_front_end.part.h`); 4:3 has 510-high panels, so A needs the kart beside the grid there; before a character is
chosen the panel follows the card under the cursor. The slot order (6 karts, 6 bikes) is already the page's.

## 3. The other pages, one option each

- **Courses, 2-4:** a card per player with their own moving preview (400x150, today's size), course and "Voted". From 5
  the vote list. Up to four previews play at once: measure that on a slow PC.
- **Between races, 2-4:** a card per player: place, kart, each race of the cup, total, points behind. Five races fit; a
  longer cup shows the last five. From 5 the table.
- **Cup is over, night is over, 2-4:** the same cards at the table's width; the side plate stays. Drawn for Cup is over
  at 2 only; at 4 each card is 282 wide, so the race rows drop the points column.
- **Teams, 2-4:** the free places say CPU, when CPUs are on.

## 4. The drift hint

- "Classic" / "Modern" are sized to fit inside their buttons.
- While anyone is on the drift step the bottom line reads **"Modern: flick the stick to trick.  Classic: trick with the
  D-pad."** On the other steps it is empty. It fits at 16:9 slightly under full size (1259 wide in 1180); at 4:3 it is
  about 70% of full size.
- Checked against doc 43 sections 9 to 12 and `simple_controls.h`. Modern is its own scheme, not Mario Kart 8's (the
  first version of these mockups said so, wrongly, from section 8, which later rounds replaced). RB also tricks for
  Classic if "Right bumper does tricks" is turned on in F10; it is off by default.

## 5. Words on these pages

The user's rule: no lines that explain what is evident. The bottom line starts empty; words only for a hidden button, a
refusal, or a difference nobody can see. So: Teams has none, Courses keeps "B: take it back.
Y: random.", Cup is over keeps "B: join or change characters.", and between races the cup's twist stands by its name alone
(the user, Dec 24), with who can still win once someone can't.
