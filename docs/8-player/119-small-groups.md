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

## 4a. The stats: the game's own look (approved Dec 24)

The user, on the first bars: "that isn't how the game shows stats in one-player mode". What the game draws, from
`common_w099_machine_ability.brlyt` (the same file for one and two players), its `.brctr` files and captures of the page:

- One player: one column, seven rows, 71 px apart at 1080 lines. Two players: two columns, the right one half a row lower.
- A row: a grey rounded plate 246x24 (81,81,81) with a black shadow under it; in it a dark groove, 62 at the left to 11 at
  the right; along the groove's top edge a **thin line**, 4-5 px, its length the value, near white at the left and the
  player's colour at the right. The word stands on the plate: grey (203), black outline, slanted, left aligned.
- The character's share isn't marked. A new vehicle changes only the lines' lengths.
- Our numbers against its lines, all within 0.006 of the bar, less than a pixel: Mario on Standard Kart M, Classic Dragster
  and Wild Wing (one-player page); a medium Mii on Standard Kart M (row 25), Baby Mario and Toad on Standard Kart S
  (two-player page).

`119-small-groups/stats_mock.py` drew ours as that control, shrunk: at 4 players the words were 60% of the game's size and
the thin line vanished from the couch. The user (Dec 24): "use those base game designs but make them more space efficient or
readable". `stats_mock2.py` drew two arrangements; the user picked **design 1**, for 2, 3 and 4 players alike:

- The word stands down on its plate, so a row is little taller than the word. The plate is as wide as its column.
- The line fills half the plate's height and is brighter; the words are white. Slant, plate, shadow, groove and the fade to
  the player's colour stay the game's.
- The kart stays; at 4 players it starts beside the player's tag instead of under it.

The build draws the game's two textures from the disc (`tt_window_vol1` for the plate and its shadow, `tt_ability_graph_00`
for the line, `#shade` in `front_end_art.cpp`). `front_end_layout.h` `StatRowFor` has a row's pieces, `GarageFor` the sizes:

| Panel | Stats | Words, of the game's size |
|---|---|---|
| 480 wide or more (2 players) | one column beside the kart | 92% |
| narrower (3 and 4 players) | under the vehicles, one column | 78% |
| low and wide (2 players at 4:3) | right of the kart, one column | 62% |
| low (3 and 4 players at 4:3) | under the vehicles, two columns read across | 52% |

## 4b. What the build settled

- **Cards or the table:** up to 4 rows and no teams, cards. A team cup keeps the table (its team totals), and so does a cup
  with more than 4 rows (someone left and another joined), or with CPUs in it: they count and have rows of their own
  (Dec 28; the night's end is between people and keeps its cards).
- **A race's numbers** (the user, Dec 24): the place, the coin with its number close beside it, then the race's points at the
  edge, the largest. They count the coins (2nd with 2 coins: +14), so the column adds up to the total under it
  (`cup_score.h` `CardLines`, drawn and tested). A narrow card has the place over the other two.
- **The newest race is the top row** (the user, Dec 25), down to race 1; races still to come have no row.
- **Rows, or squares** (the user, Dec 28): while all a cup's races, or the night's cups, fit as full rows (five; four on narrow cards)
  they are rows. More than that: all of them as squares, the first to the last, in the rows' own place and as large as fill it
  (`SquaresFor`): the place in each, a win as the Rules page's checker over the player's own colour in the bright yellow frame (one
  style rule a player, a light colour darkened under the letters), races to come empty. Never a mix on a page, never the last few alone.
  Past 32 the last 32.
- **Lists of cups are newest first** (the user, Dec 25): the night's cards while they are rows, and
  "Tonight" on Cup is over (the last three). So are a cup's races.
- **The cards fill the page** (the user, Dec 28: "this current screen space usage" sucks). `CupCardsFor` lays out one card from its
  width: wide ones (2 players) have the kart at half the card, the total beside it and a race on one line; narrower ones the name
  above, the total beside or under the kart. Races to come are a faint strip. Cup is over gives the cards more room, Tonight less (`CardsPage`).
- **A course's name never breaks** (the user, Dec 28). On all but the widest cards every race has the same two lines: the name alone, one size
  for the whole page, and under it the place, the coin and the points. Never a mix on one page.
- **The table for 5 to 12** (and team cups) reads the same way between races: the coin and its number, the race's points with
  the coins, the cup's total (`TableColumnsFor`). Without the twist: no coins, the place's points.
- **A race someone missed** shows nothing on their card, not a zero (`cup_score::Past::in`). The history goes with the
  player's id, so through a rename and a leave and return (`cup_score_tests.cpp`).
- **Night is over:** a row a cup: its place among the people and its points (`cup_score::Won::finishes`; a team cup by team), or squares.
  Under them the night's points and VR, small. As many lit places as cups won (the check). The winner has the plate alone.
- **The night's table for 5 or more** (the user, Dec 28) has a square a cup in the rows in place of the VR, the place's number in each
  (`NightSquaresFor`), up to 8 cups at 16:9 and 5 at 4:3 without sudden death (9 or more only where a square stays 48 wide). More than that: the cups won alone, lit, side by side, a
  tally, narrower as they need. `MKW_NIGHT_TABLE_SQUARES=0`: the VR, as before. Courses show their names on Cup is over, from the race's own course.
- **No `machine_para.bin`:** no bars, one log line.
- **Only the standard kart and bike allowed** (battle): the two share the vehicles' whole place.
- **The gap on narrow cards** (Cup is over with 4) is on two lines: "15" over "behind".
- Checks: `CARDS4` (two cups of two, to the night's end; `CARDS2` and `CARDS3` went Dec 29, 2026, doc 118). `CARDPAGES2`, `CARDPAGES3`, `CARDPAGES4` show fifteen made-up states each without a race (`MKW_TEST_CARD_PAGES`).

## 5. Words on these pages

The user's rule: no lines that explain what is evident. The bottom line starts empty; words only for a hidden button, a
refusal, or a difference nobody can see. So: Teams has none, Courses keeps "B: take it back.
Y: random.", Cup is over keeps "B: join or change characters.", and between races the cup's twist stands by its name alone
(the user, Dec 24), with who can still win once someone can't. B between two races of a cup is a hidden button, so the standings
and Courses say it leads to joining and leaving (section 6).

## 6. Hop in, hop out, and ending early (Dec 25, every player count)

**Hop in, hop out** (`menu_front_end_hop.part.h`). Between two races of a cup, the leader's B (section 7) goes to Join:

- On the standings, whatever the Courses rule (with Random or In order there is no Courses page to press it on), and on Courses
  after a race. A vote already in: the first B takes it back, and for half a second after that B does nothing more. Not once the
  roulette runs.
- On Join everyone is still in; the cup, its points and the votes stay. For its first second B doesn't leave. A leaver's vote
  goes with them; their points stay in the table. Their name tag brings them back; a guest is still themself if the same
  controller presses A within ten seconds.
- Go asks only what the new group needs (`HopNext`): Screens, Characters & Vehicles and Teams come up only for new people,
  everyone else shown as done. Nobody new: Characters & Vehicles all the same (as the game's own
  menus always pass it), everyone done, for six seconds: anyone's B changes their own pick; if nobody does, it goes on by itself.
  The leader's A goes on at once. A new person starts on the TV and the team with fewer people.
  Teams or a second TV switched on there: everyone picks. A TV left with nobody: everyone picks theirs.
- Join after a Quit, or by B from Cup is over, asks everyone again, as before.

**Ending early** (`menu_front_end_early.part.h`, `cup_score.h` `EndCupNow`, `EndNightNow`). The leader's, asked once with "Go on"
selected first:

- Join, a cup under way: **End cup**. It counts as it stands, its leader wins it (also one who has left), and the
  night goes on.
- Cup is over, and Join between two cups: **End the night**, as it stands, the only way to its end (Dec 28: there is no final cup); a cup nobody has raced
  in is dropped.
- A night that would end level on cups: the question offers sudden death or a tie.
- After End cup the award ceremony, as after a cup's last race, for those still in (`PodiumFromPage`, `EarlyOver`); not if the
  one who won has left, and not after End the night (its cups have had theirs).

Test: `MKW_TEST_LEAVE=hop,<visit>:<steps>` (`HopTest`). Cases HOP4, HOP8, HOP10, EARLY4, EARLYTIE4, EARLYTEAM10.

## 7. One player guides the group (Dec 27, after the first real night)

The user: "only 1st place should be able to change the rules", "having one person guiding". The rule is in one place:
`group_lead.h` (who leads, with its unit test) and `menu_front_end_lead.part.h` (`Picker()`, `Leads(port)`, and `GroupPress(port,
what)`, which every press that moves everyone asks; a refused one makes the dull sound).

| Page | The leader's | Everyone's own |
|---|---|---|
| Join | Go, the rules (open, change, close), Players, End; B held a second to leave | name; B leaves at once |
| Players | closing the page | their name; B lifts their own cursor off |
| Screens, Teams | B with no pick in: a page back; random teams | the TV or team, and taking it back |
| Characters & Vehicles | B on the first step: a page back; A goes on early between races | every step, and back a step |
| Courses | B with no vote in: a page back, after a race Join | the vote, and taking it back |
| Standings, Cup is over, Sudden death, End questions | everything | nothing |
| A controller gone | holding Y to carry on (the leader's own gone: the next one's) | |

- **Who:** the lowest number leads. If they leave, the lowest number still in does. Someone new who takes the free first seat
  doesn't; the first leader back on the same controller leads again. In sudden death the leader keeps the group's buttons,
  racing or not. Everyone out with no cup under way: it starts afresh.
- The Special Cup's crown on their Join box shows who it is; it fades while they hold B.
- **Someone walked off with their controller on:** the leader's pointer on that player's box, A: they leave, as by their own
  B (A joins them again). The band says so while the pointer is there.
- The mouse counts as the leader's for the group's buttons.

## 8. Cup is over, its second half: the night (Dec 28; the mockup is notes/cup-over-wins/cup-over-wins-2.mp4)

`cup_night.h` has every number and the order (pure, tested); `front_end_page.cpp` draws it (`StepCupHalf`, `PlaceHalfRow`,
`PlaceCountLight`), `menu_front_end_cups.part.h` counts its frames and plays its sounds, so both TVs and the pads agree.

- The cup's rows stay 2 seconds, leave to the left, and the night's come in from the right as a page's rows do
  (`page_change.h`), already in the new order. The title, the plate, the buttons and the B line stay; the rows pass behind the plate.
- This cup's square is empty and the counts are the old ones. From the bottom, 5 frames a row, the places appear, the row in
  the course draw's gold. The light only climbs (the user, Dec 28: past the winner and back down was awkward). On the cup's
  winner it leaves its gold, with the bright frame and the turning shine: the square lights, the count goes up and has OK's light
  once, inside its row. Then it goes on up, plain, to the top row and out. A team, or level teams: the light stays on each of them.
- A cup a team won has the light in that team's colour in place of the gold (the user, Dec 28), the plain one on the other
  team's rows too; level teams: each row in its own team's.
- 9 cups and more (the tally): the others get no square, the light still climbs. Who wasn't in the cup, or left it, is
  passed over. CPUs aren't in the night's rows.
- The plate: Tonight, the cup's winner on their vehicle, their name, and their cups once the light lands.
- 2 to 4 players: the same on the cards, the last card first.
- The leader's A or Next cup at any time before the top row has its place shows everything at once and does nothing else; the next A counts.
  B still goes to Join. The question End the night asks finishes it too. The reconnect window stops its time.
- Sounds: the draw's light moving (69) a row, its stop (70) at the winner (of several, the highest). `MKW_CUP_OVER_NIGHT_SOUND=0`: none.
  `MKW_CUP_OVER_NIGHT=0`: the page as before.
- Checks: `CUPNIGHT4`, `CUPNIGHT12` (`MKW_TEST_CUP_NIGHT=1`: eight made-up nights, a picture a step; 2: every frame, for a recording).
