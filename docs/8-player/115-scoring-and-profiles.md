# 115. Scoring and the Players screen (study with mockups, Dec 23, 2026)

Nothing here is built. The user's question: the game's score screen shows the Elo change, our menus show a scoring
system of our own that keeps the pressure up; people need something to win every few races and something all-time; and
there should be a screen to look at players and delete them.

**Changed Dec 28 (section 13):** the score is on the game's results page and the VR on ours, the other way round from this recommendation.

**Recommendation in short:** your split. The game's results page shows the VR change. The points move to our pages: a
**cup of 4 races**, its standings on Courses while people vote. A "cup is over" page ends each cup and starts the next.
The night's winner is whoever won the most cups; every cup counts once (no final cup since Dec 28). VR is the all-time number. A Players screen opens from Join.

**Decided by the user, Dec 23, 2026:** all six picks in section 9 as recommended. New, the user's own idea: every cup has
a **twist** that pays coins (section 10), and a standings page of ours after every race. That page is now the cup's main
home: it replaces the standings on Courses (picture 2, section 3) and works with every Courses setting.

## 1. The pictures

In `D:/mariokart_8_player/notes/scoring/` (game art, so not in the repo), all 1920x1080:

| Picture | What it is |
|---|---|
| `1-results-vr.png` | The game's results page with its two numbers changed: VR won or lost, and the new VR |
| `2-courses-cup.png` | Courses, with each player's cup place and points at the end of their vote row, and one line on who can still win |
| `3-cup-over.png` | New page after a cup's last race: the cup, the night so far, and Next cup or Last cup |
| `4-players.png` | New page: every saved name |
| `5-player.png` | One player's page |
| `6-delete.png` | The delete question |
| `7` to `14` | The cup twist, section 10 |

1 and 2 are drawn over real captures, the rest over the game's empty page with its own font. The scores come from an
invented 12-player night worked out by `115-scoring/night.py` (seed 1); 4-6 use ten invented nights. The best time, the
last picks and the dates are made up.

## 2. What we have to work with

- **Cups already exist underneath.** The Races row (1, 2, 4, 8, 16 or 32) keeps the points from race to race and
  clears them at the next start. What's missing is showing them on our pages and an ending: today the last race drops
  you on the lobby.
- **The game's points** depend on how many race. 12: 15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1, 0. 5: 15, 9, 5, 2, 1.
  A win is always 15.
- **The game's VR formula**, read from its code (`UpdatePoints` 80529E08, PAL 8052E950; the curve 80528A84). You are
  compared with each opponent in turn: finish ahead and you gain, behind and you lose. Everyone starts at 5000; the
  range is 1 to 9999.

| | VR |
|---|---|
| Each opponent with the same VR | +13 or -13 |
| Beating someone 1000 higher / 1000 lower | +19 / +9 |
| Losing to someone 1000 lower / 1000 higher | -19 / -9 |
| 12 equal players, 1st to last | +143, +117, +91 ... -117, -143 |
| 5 equal players, 1st to last | +52, +26, 0, -26, -52 |

The game only uses it online, so we would work it out ourselves.

**Online compared with ours** (read from `UpdatePoints` and its callers, USA addresses, Dec 23, 2026). Ours is
`hle/vr.cpp`; the redesign is a later study (doc 40).

| | Online (the game) | Ours (local, tagged players) |
|---|---|---|
| When | only in the online modes (game mode 7-10) | VS and Battle, two or more tagged players |
| Opponents | every other racer in the race list, with no check of type or team: in Team VS your teammates count too | only other tagged players (CPUs and guests don't count); in Team VS only the other team |
| Ahead or behind | VS: finishing place. Battle: battle score (equal score: nothing either way) | finishing place in both (same place: nothing) |
| Points per opponent | the same two curves (80528CA4 win, 80528D4C loss) | the same curves, called in the game |
| Adding up | summed, then truncated once (the curves give whole numbers, so the same) | summed |
| Winner | 1st in VS gains at least +1 | no such floor (it only matters near 9999) |
| Applied | all changes worked out first, then each clamped to 1-9999 | the same |
| Cap per race | none besides 1-9999 | none besides 1-9999 |
| Players who leave | nothing in `UpdatePoints` checks for them; at race start (`RaceHUD::OnInit` and 8083A6DC) the game works out what you'd lose finishing behind everyone (80529D28, the loss curve against every other racer), apparently the leave penalty set aside in advance (where it's kept: not read) | a race left from the pause menu counts for nothing; a tag that sits out a race keeps its VR |

## 3. Three ways to split it

| | A. VR on the game's page, cup on ours (yours) | B. Points on the game's page, VR kept quiet (Dec 19 note) | C. Both on the game's pages |
|---|---|---|---|
| Right after the race | VR won or lost, new VR | Points and total, as today | Points, then a second page with VR |
| On Courses | Cup places, points, who can still win | Votes only, as today | Votes only |
| End of a cup | Cup is over page, with VR | Cup is over page; VR small or only on Players | Cup is over page |
| Short goal | Always on screen while people wait to vote | Seen for a few seconds, then gone | Same as B |
| Long goal | Moves in front of everyone, every race | You have to go and look | Moves every race |
| After a bad race | A minus number in front of everyone | A small plus number, or 0 | Both |
| Cost | Most work: results page, Courses, new page | Least: only the new page | Extra waiting after every race |

**My pick is A.** Everyone sits on Courses between races anyway, so that's where the cup race should be. B's results
page is the one you have today (`notes/front-end-3/profiles/names-results-12.png`).

**The case against A** is the reason for the Dec 19 note. Half the room sees a minus after every race. In the example
night the weakest player loses VR in 19 of 20 races and ends at 3748. It gets much better once ratings settle: by the
fifth simulated night the same player averages -14 a race instead of -60, and one good race paid +214. So the first
night is the rough one. If it feels bad, the in-between is to show only gains after the race and the full change at the
end of the cup.

**If Courses is set to In order or Random**, nobody visits our Courses page between races. The standings page after each
race (section 10) covers those settings too.

## 4. The short goal: a cup of 4, and the night

2000 simulated nights of 20 races, with a wide spread of skill:

| Question | Answer |
|---|---|
| With 1 race left in a cup of 4, how many can still win it? | 4.3 on average, if the leader scores nothing |
| Different cup winners in a night of 5 cups | 2.9 |
| Different people in some cup's top 3 | 6.4 |

**What wins the night?** The same simulation for each rule (`115-scoring/night_rules.py`, 3000 nights):

| The night's winner is | Two or more people can still win when the last cup starts | The last cup changes the winner | Ends tied |
|---|---|---|---|
| Most points all night | 97% of nights, but mostly on paper | 12% | 1% |
| Most cups won | 64% | 15% | 20% |
| **Most cups won, last cup counts double** | **93%** | **27%** | 21% |

**Pick: most cups won, last cup double**, ties split by points over the night. (Gone since Dec 28: the user, "we really never actually do
those". Every cup counts once and the night lasts until it is ended.) Counting cups alone, a third of nights are
over before the last cup starts. The double needs someone to say which cup is the last, so player 1 picks **Next cup** or
**Last cup** on the Cup is over page.

No rule here saves someone who arrives at race 7: they almost never win the night (0-1%). They can win cups, and that is
their goal. The best player still wins the night about three times in four, so the cups matter more than the night to
most of the room.

Ties inside a cup: whoever finished ahead in the last race. The game today favours the lower player number.

## 5. The example night

11 people at the start, Jamie from race 7, Sam home after race 14; "Daisy" is a guest with no name.

| Cup | 1st | 2nd | 3rd |
|---|---|---|---|
| 1 | Alex 49 | Toni 36 | Casey 34 |
| 2 | Casey 42 | Toni 40 | Daisy (guest) 29 |
| 3 | Alex 44 | Casey 39 | Toni 34 |
| 4 | Alex 40 | Casey 36 | Quinn 34 |
| 5 | Casey 45 | Alex 43 | Toni 37 |

Before the last cup Alex has 3 cups and Casey 1. Counting cups alone, Alex has already won. With the last cup worth
double, Casey takes it 45 to 43 and it ends 3 to 3; Alex wins on points over the night, 198 to 196. On VR they finish at
5875 and 5840.

**One bad race, seen by the player.** Morgan comes last in race 11, the third race of cup 3.
- **A:** results: 12th, -136, 4880 VR. Courses: 6th in the cup on 17 points; the line names the five who can still win,
  and Morgan isn't one. One more race, then everyone is back to 0.
- **B:** results: 12th, +0, 17 points. Courses: nothing. VR drops where nobody looks.
- **C:** both, one after the other.

## 6. Who counts

| Case | Cup | VR |
|---|---|---|
| Arrives late | Starts on 0 in the current cup, can win the next | From their first race |
| Leaves early | Points stay in the cup, no more added | Stays; leaving costs nothing |
| 5 play instead of 12 | The game's own 5-player points; a win is still 15 | About a third of the swing (+52, not +143) |
| Guest, no name | Counts in full, can win a cup | None, and nobody's VR moves because of them |
| CPUs | Count since Dec 27, in the table and for their team (section 12) | Don't count |
| Teams | Team totals, as in the game | Only against the other team |
| Battle | Battle points; cups work the same | A separate battle rating, as in the original game |
| Quit from the pause menu | Doesn't count | Doesn't count |

(Since Dec 25 people join and leave between races too, and player 1 can end a cup or the night early: doc 119, section 6.)
At the time people could only join or leave on the lobby, between cups. With cups of 4 the wait is at most three races. The
simulation lets people come and go mid-cup; that would be extra work.

## 7. The Players screen

- **Opens from Join**, from a Players button beside Go and Change rules. Not between races.
- **The list:** name, VR, cups won, last race. Names playing now carry their player tag and colour. 14 fit; more scroll.
- **One player's page:** VR and its history, races, wins, top 3s, cups won, last picks, a best time, and how often they
  finished ahead of each other player.
- **Everything on it is a number the game keeps exactly** (doc 114: place, points, time). Hits, items and "who hits you
  most" need the race recorder's later steps, so they aren't drawn. They'd fit here well.

**Who may rename or delete.** Anyone can look. Only the player using a name tonight can change it. For names nobody is
using, only player 1.

**Deleting.** Keep is selected first. Delete needs A held for 2 seconds, and only that player's controller works. The
name then leaves the lists, and player 1 can bring it back under Deleted names.

**What happens to the history:**
- Nothing is erased. The races stay on the PC, as doc 114 already plans.
- Other people keep their results and VR. On their pages the deleted name no longer has a row.
- A new player with the same name starts from zero.
- For someone who wants their data really gone, that's a job outside the game: deleting their files by hand.

**Rename keeps everything.** That needs a hidden permanent id per name. The race stats worker is building it on
`w/race-stats`: the ids sit in their own file, `name-tag-ids.txt`, beside the names, so an older build can't drop them.
A deleted name's id is marked `gone` and never given to a new player. Bringing the name back takes the same id again.

### 7.1 Second round of mockups (Dec 24, 2026; waiting for the user's pick, nothing built)

Pictures: `notes/scoring/build/53` to `58` (`115-scoring/mock_players.py`; names and numbers are examples).

- **What it's for:** see who has played and how they're doing, and rename or delete a name tag.
- **In and out:** a Players button under Change rules on Join; B goes back. Whoever pressed it steers, and the highlight has
  their colour. Everyone else sees the same page, on every TV. If their controller goes, the reconnect window shows as usual.
- **A (recommended):** a grid of names, 3 across and 18 at a time, with the highlighted one's details beside it. A goes to
  Rename and Delete there. **B:** names only, 5 across and 30 at a time; A opens a second page with the details.
- **Rename** opens the name keyboard we have, with the name in it. The permanent id and the history stay.
- **Delete** asks first: Keep is selected, and Delete needs A held for 2 s. "Deleted (2)" is the last card: player 1 picks a
  name there to bring it back.
- **Who may:** as above. Otherwise both buttons are grey and the bottom line says why.
- **Guests** have no card and no VR.
- **Numbers, all recorded today** (doc 114): VR now and best, races, wins, top 3s, last race, most picked character, who they
  finish ahead of most, who hits them most. **Cups won needs new recording**, so it isn't drawn.
- **Later work it touches:** a button layout saved per name tag would fit as one more row beside the name. Names in the
  results export should be written with the permanent id, so a rename doesn't split a player in two.

### 7.2 Third round: pages instead of a scroll bar (Dec 24, 2026; mockups only)

The user on 7.1: good, but the scroll bar "feels really out of place on a Wii". Pictures: `notes/scoring/build/60` to `64`.

- **What the game does with long lists** (translated code and the layouts): whole pages, an arrow button at each side of the
  list (`common_w016_yajirushi_left`, `common_w021_yajirushi_right`: `SheetSelectControl`) and, on the friend roster and the
  ghost list, "1 / 6" as text (`common_w104_page_number`). Left and right on the D-pad press the arrows; a pointer clicks them.

  | List | A page | At the ends | After a flip |
  |---|---|---|---|
  | Friend roster | 5 | No arrow | The first name |
  | Mii select | 10 | No arrow | The first Mii |
  | Ghost list | 1 ghost page at a time | Goes round to the start | Not checked |

- **Layout A now:** 18 names a page (3 x 6), the game's arrows at the sides, "2 / 3" under the grid. No arrow where there is
  no page; none at all, and no count, with one page. The last page's empty places stay empty: names never shift by a row.
- **At a page's edge:** right from the last column goes to the next page, same row, first column; left from the first column
  goes back to the same row, last column. No name there: the nearest one. The game always goes to the first name; keeping the
  row is ours, since our grid has three columns. The pointer clicks an arrow and stays where it is.
- **The character icon** is drawn at the cards' size, no longer blown up; the name and VR are bigger instead.
- **Other scrolling lists in our menus:** no drawn scroll bar anywhere. One list scrolls: the name tag list on Join (5 rows,
  small up and down arrows, a row at a time). Mockup 64 pages it: 3 names, New tag, then the arrows and the page. The cost:
  a name fewer at a time, and left / right flips pages instead of jumping a letter. The settings window is a desktop
  window with ordinary scroll bars, not one of the game's pages.

### 7.3 Everyone browses at once, on one TV or two (Dec 24, 2026; picked, built: 7.4)

The user's decision: both TVs show the same page, each with only its own players' cursors, and nobody steers for the others.
Pictures: `notes/scoring/build/67` to `71` (`115-scoring/mock_players_tv.py`).

- **Cursors:** the course page's own: an edge in the player's colour with their number on top, the edge shared out when several
  are on one card. A card is wide enough for all 12 numbers, so there is no "+3" (68).
- **The order (new):** tonight's names first, in player order, then everyone else A to Z. Each cursor starts on its own name
  (a guest's on the first card). All 12 are on page 1, so nobody flips a page to find themselves. The order stays as it is
  until the page is opened again: a rename moves no card under anyone's cursor.
- **Pages:** each TV has its own. Anyone flips it, for that TV; the others' cursors keep their place on the new page. For a
  third of a second after a flip, A and further flips do nothing, so nobody acts on a name they didn't mean.
- **The panel:** one a TV, "P9 is looking at" and an edge in P9's colour. It follows whoever moved last, but stays at least 2 s
  on one player, or it would flicker with 12 moving. A takes it at once. It stays with a player who is on its buttons, until
  B or 10 s without a press.
- **One change at a time, both TVs:** rename, delete or bringing a name back. Meanwhile the buttons are grey everywhere and the
  bottom line says "P4 is renaming Riley" (69). The keyboard is Join's, where it is on Join: over the panel, on that player's
  TV only, with every card still in view. 30 s without a press cancels it, so nobody can hold it for the night.
- **After a delete:** cursors and panels on that name go to the next one, or the one before if it was the last.
- **Leaving:** B takes your cursor off; A puts it back. The page closes when the last cursor goes, or on player 1's B from the
  names. Player 1's B is refused while someone else is changing a name.
- **The clash with Join:** B on Join leaves the game. So no B on this page is passed on to Join, a second B with the cursor off
  does nothing, and the B that closes the page must be let go before Join listens.
- **Opening:** player 1, as Go and Change rules, and only once nobody is naming on Join: it covers Join for everyone. A
  controller that hasn't joined does nothing here.
- **A controller that drops:** its rename or delete is cancelled first (the name as it was, the others free to change
  theirs); then the reconnect window, as on every page.

**Which TV is yours.** Players opens from Join, and Screen Settings comes after it. Until then the game only guesses: the first
half of the players on TV 1, the rest on TV 2 (later in the night, last time's picks if the same people are in). Someone
watching the other TV wouldn't find their cursor. So **Y moves your cursor to the other TV**, for this page only. An uneven
split needs nothing more: 8 and 4 is 8 cursors on one page and 4 on the other.

**Other shapes:** 4:3 is 2 across, 12 a page, so tonight's 12 fill page 1 (70); its keyboard covers the second column. 21:9 is
5 across, 30 a page (71). Two TVs of different shapes: TV 2 shows TV 1's layout with black bars, as all our pages do now.

### 7.4 As built (`w/players-screen`, Dec 24, 2026)

As drawn in 7.3, over Join as the rules are. What the drawings didn't settle:

- **Opening:** the Players button under Change rules (player 1's; up from their box reaches it). Refused while someone is
  naming, as Go is.
- **Whose name:** a name in use tonight is renamed only by its player, and deleted by nobody. The rest are player 1's.
- **Deleting:** A on Delete asks "Delete Bailey?"; its Delete is held for 2 s. The name goes, its races and id stay.
- **Deleted (N):** the last card, there only when a name is deleted. Player 1's A lists them in the panel; A on one brings
  it back with its races, VR and last picks. Refused if someone else has taken the name since.
- **A rename** keeps the id (so races and VR), the last picks, the controller's memory and tonight's cup points and cups. A
  new name that was a deleted player's who has left tonight doesn't bring their points (`cup_score.h` `Rename`).
- **Carried on without** (Y held in the reconnect window): their cursor and their change go; the first player still here has
  player 1's part (deleting, bringing back, closing, Go), and the bottom lines name them.
- **Files:** a change writes `name-tags-ids.txt` with a mark, then `name-tags.txt`, then the ids without the mark; a change
  cut off halfway is finished when the files are next read (`front_end_profiles.cpp`).
- **The numbers** (`player_stats.h`, `player_stats_reader.cpp`): read when the page opens, on a thread of their own, only the
  first lines of each race file, each file once a run; blank until they are there. Races, wins, top 3s, best VR, most picked
  and "beats most often" count VS and Team VS without sudden death. The last race and "hit most by" count battles too.
  "Hit most by" adds up each race's worst attacker (`nemesis`), named players only: it isn't every hit.
- **Shapes:** as many cards across as fit at 296 dp or wider: 2 at 4:3, 3 at 16:10 and 16:9, 5 at 21:9. The keyboard covers
  part of the last column at 4:3 and 16:10.

Code: `players_page.h` (the rules, unit-tested), `menu_front_end_players.part.h` (presses, changes, the test's script),
`players` in `front_end_page.cpp` (the drawing). Checks: PLAYERS12, PLAYERS2 (two TVs), PLAYERSDROP, PLAYERSIDLE, PLAYERSLEFT
(players 4 and 1 carried on without), PLAYERSCUP (a rename in the middle of a cup, `MKW_TEST_NIGHT=2`), PLAYERSMANY
(2000 saved races), on made-up files (`Launcher/New-PlayersFixture.ps1`), never the user's.

Measured (PLAYERSMANY): the page opens in 0.06 ms of the game's thread; 2000 races are read in 0.12 s on the other one, the
files already in Windows' cache. A cold disk takes longer, with the numbers blank meanwhile.

## 8. Order to build

1. The permanent id per name, before many races are recorded.
2. The standings page after each race and the Cup is over page. Useful without VR. The cup twist (section 10) comes after it.
3. VR: worked out after each race from doc 114's race files, so it can be recalculated if a rule changes. Those files
   don't say yet which night or cup a race belonged to (only its number in the set); cups won and the night need that.
4. VR on the results page.
5. The Players screen. **Built** (7.4).

Not checked: whether the results page's two number fields take a minus sign and four digits without work, and what the
game's trophy scene does when a cup ends on our page.

## 9. Questions for the user (all answered Dec 23: every pick below stands)

1. **Does everyone see VR losses after each race?** Pick: yes, as you described. Fallback: only gains there, the full
   change at the end of the cup.
2. **Cup length?** Pick: 4 races, still changeable on the rules page.
3. **What wins the night?** Pick: most cups won, the last cup counts double, ties split by points.
4. **Do guests count for VR?** Pick: no. They can win cups, and wanting a VR is a reason to make a name.
5. **Who can delete a name nobody is using?** Pick: player 1 only.
6. **When a name is deleted, does its race history stay on the PC?** Pick: yes. It's hidden from the screens and never
   given to someone else, and it's what makes undo possible. The other choice is to delete it along with the name.

## 10. The cup twist (the user's idea, Dec 23; mockups, nothing built)

Each cup rewards one thing. Do it and you gain a coin: it pops up on your screen, and everyone else sees the
count over your kart go up. **1 coin = 1 cup point, at most 5 a race. Coins never touch VR.** The rules page can turn it off.

### The flow

1. **Twist page** (`11-twist.png`), before a cup's first race: after Characters & Vehicles for the first cup, after Cup is
   over for the next ones, always just before Courses (or before the race when Courses is In order or Random). With
   Random, the highlight runs over the five cards and stops. It moves on by itself after about 4 seconds.
2. **The race** (`7-race-12.png`, `8-one-cell-of-12.png`, `9-race-4.png`; `14-race-12-piles.png` is the alternative).
3. The game's results page, with the VR change.
4. **Standings page** (`10-standings.png`): race points, coins, cup total, how far behind. The yellow line sits under the
   last player who can still win. It moves on by itself after about 6 seconds. After race 4 the Cup is over page comes instead.
5. Courses, then the next race.

No page here asks for a button. A from player 1 can skip either one.

### Where the count sits in the race

**Your own, as decided Dec 23:** on the opposite side of the cell from the place and the laps (the user's change; the
pictures still show the first idea, described next).

**First idea, as drawn:** on the bottom line of the cell, on the inner side of the lap counter: a coin, the number, and "+1" for about a
second. With 4 players the lap counter sits above the place, so the count goes beside the place number instead. This is
the one strip the item box, place, lap counter, names and map all leave free. The digits and the "+1" are the game's own
Coin Runners ones, 44 pixels high in a 12-player cell on a 1080p TV (the lap digit is about 36). Coin Runners puts its
count where VS has the place number, so it has to move here. One thing can cross it: the warning icon for an item coming
from behind also uses the bottom edge.

**Everyone else's:** two ways, one to pick.

| | Count in the name balloon (my pick) | Coin Runners' piles |
|---|---|---|
| Picture | `7-race-12.png` | `14-race-12-piles.png` |
| Looks like | A coin and a number before the name over the kart | A stack of coins floating over the kart, growing |
| At 12 players | A readable number | Far karts' piles are a few pixels high; 3 and 4 look the same |
| When you see it | Whenever the game shows that kart's name | On every kart in view |
| Cost (race stats worker, doc 114 section 7 on `w/cup-twist-study`) | 20 to 40 more draws a frame out of about 3,900, measured on 12 screens with a prototype: the game's font has the coin | An estimated 1.5 ms a frame at 12 players. VS races don't load the coin model, so it needs new loading and four new hooks |

The own-screen count isn't prototyped. The prototype showed the count *instead of* the name; name and coins together is
still to build. In the 8- and 12-player grids only players' names show, so CPUs' coins would not.

The race pictures are real captures with the coins drawn on. The balloon would grow to fit the coin; here it's drawn in front of
the existing name. The piles are drawn by hand to look like Coin Runners'.

### The other pages

- **Rules page** (`12-rules.png`): the row "Cup twist" under Races, with arrows like Races, because it has seven values: Off,
  Random, Bounty, Giant killer, Revenge, Slipstream, Untouchable. Eight rows fit if they move 8 pixels closer together
  and OK gets 14 pixels shorter.
- **Cup is over** (`13-cup-over-coins.png`): the cup's coins beside each total, and one line for who took the most coins. It's
  a thing a weaker player can win.

### What the twists pay

One recorded race: DK Summit, 3 laps, 12 CPUs (doc 114's `2026-12-23_02-53-59_vs_dk-summit.jsonl`). **It is one race, and
CPUs don't aim for coins**, so this shows rough sizes, not how people will play. `115-scoring/twist_race.py`.

| Coins a race, average (after the cap of 5) | As designed | With the changes below | By place, changed: 1-4 / 5-8 / 9-12 |
|---|---|---|---|
| Bounty | 2.7 | 2.2 | 2.2 / 2.5 / 2.0 |
| Giant killer | 2.1 | 1.6 | 1.2 / 2.0 / 1.5 |
| Revenge | **0.2** | 0.5 | 0.5 / 1.0 / 0.0 |
| Slipstream | 2.3 | 2.3 | 2.2 / 2.5 / 2.2 |
| Untouchable | **1.0** | 2.4 | 2.5 / 2.5 / 2.2 |

**Proposed changes:**
- **Revenge pays far too little** (2 coins in the whole race). Pay 2 coins, for hitting back *anyone* who has hit you this
  race and whom you haven't paid back yet, not only the last one. Still the lowest; people will hunt for it, CPUs don't.
- **Untouchable pays too little:** 7 of 12 racers ended on 0. Count only item hits, and not lightning, which nobody can dodge.
- **One throw pays once.** One lightning hit nine racers and was worth the full 5 coins in Bounty and in Giant killer. One
  blue shell hit four. One lightning or one blast should be 1 coin, however many it hits.
- Bounty and Slipstream stay as they are. Giant killer keeps 1, and 2 for hitting 1st place.

**What can't pay yet:** running into someone with a star, mega mushroom or Bullet Bill. The recorder doesn't know who did it, so
Bounty, Giant killer and Revenge would miss those hits until it does (doc 114 section 7). Shells, bananas, fake boxes, bombs and the
blue shell are known at the moment of the hit; lightning and POW can be matched live too.

### Does it stay fair?

The example night again (12 people, 5 cups of 4, 1000 nights) with coins added, `115-scoring/twist_night.py`. One race
can't say how coins and skill go together, so it was run three ways:

| Random twist, with the changes | Best racer wins the night | Coins change a cup's winner | Coins a race: best / weakest racer | One of the bottom four has the most coins |
|---|---|---|---|---|
| No twist | 76% | - | - | - |
| Coins follow the finishing place, as in the recorded race | 74% | 12% of cups | 2.0 / 1.6 | 25% of cups |
| Coins are pure luck | 73% | 14% | 1.8 / 1.8 | 33% |
| The best racer always gets the most coins | 87% | 18% | 4.0 / 0.2 | 0% |

- **The best racer still usually wins**, about as often as without coins.
- **Last place gains points, not cups.** The weakest player gets about 1.6 more points a race, where last place gives 0. Their
  cup place barely moves (10.7 to 10.5), and the bottom four still win under 1% of cups. The Most coins line is the thing they can win.
- **About one cup in eight changes winner**, so coins matter without deciding everything.
- **The risk is the last row:** if good players also collect the most, coins make them stronger. Look at the real race files
  after the first evening with people. If it happens, Giant killer is the twist to favour: you can only earn it from behind someone.

### Choices (both picks taken by the user, Dec 23: the balloon, and the three rule changes)

1. **Over the other karts: a count in the name balloon, or piles?** Pick: the balloon.
2. **The changed twist rules** (Revenge 2 coins for anyone who hit you, Untouchable counts only item hits, one throw pays once)? Pick: yes.

Not checked: any of this with people playing, 4-player races, teams and battle. For teams, coins would go into the
team's total; battles would have no twist (Coin Runners already uses these coins).

### The menu half, as built (branch `w/cup-pages`)

The code: `runtime/include/cup_score.h` (the cup and night maths, tests in `tests/cup_score_tests.cpp`), `menu_front_end_cups.part.h`
(the flow), `front_end_page.cpp` `DrawTwist` and `DrawTable` (the pages), `front_end_layout.h` `CupFor` (their places at every window shape).

- **Who is who:** a name tag, or a guest from joining to leaving. Someone with a tag who leaves and comes back gets their row back;
  a guest who does starts on 0. CPUs have rows of their own (section 12).
- **A cup** is the Races row's number of races. Changing Mode or Races on Join in the middle of a cup drops it and starts that cup again.
  The page says so while the picks differ: the Rules page's band on Mode, Races and OK ("This starts cup 2 over.  Its points so far are
  lost."), and Join's ("Go: cup 2 starts over."). Putting them back clears both and the cup goes on; Go decides (`Night::GoesOn`). Balloon
  Battle and Coin Runners count as one mode here: changing between them keeps the cup.
- **A twist changed in the middle of a cup** counts from the next one; its row's band starts with "From the next cup."
- **Quit from pause:** that race doesn't count. Join shows, and Go carries on with the same race of the same cup ("A: join. Go: cup 2,
  race 3 of 4."). The game's own totals on its results pages are rewritten to match, since people may sit in other slots.
- **Join between races, End cup, End the night** (Dec 25): doc 119, section 6.
- **Back to Join between cups:** B (or the Back button) on Cup is over. Everyone then goes through Characters & Vehicles again.
- **Every cup counts once, and nothing says which is the last** (the user, Dec 28). Cup is over has Next cup and End the night; that one asks
  once and is the only way to the night's end (doc 119, section 6). There the page shows the night: cups won, points, the winner. A goes to Join and a new night starts at cup 1.
  "Cups won" on Cup is over says "Everyone 1" or "6 players: 1" when more are level than it has lines. "Most coins" names two who are level if both names are short ("Rio, Juno: 5"), else says how many ("3 players: 5").
- **The night's page reads: who won, why, everyone else** (the user, Dec 24). Cups decide the night, so they have the big spot at the
  right, the winner's in gold; "0 cups" is faded, and a small gap parts those with a cup from those without. Points only order people level on
  cups, so they are small and greyer, before the cups. Leaders ordered by the sudden death race say "sudden death" there instead of points,
  and a leader who had left before it says "left"; the winner's says "won sudden death", in gold. The plate says how they won and under it, smaller, the
  detail: "Won sudden death / Tied on 3 cups", "Last leader here / Tied on 3 cups", a tie "3 cups each / They left before sudden death". The last three cups and who won
  them stay on the plate, smaller and dimmer than the winner. `NightColumnsFor` and `CupRowsFor` (`front_end_layout.h`), `DrawTable`. The other tables
  (after each race, Cup is over) are as they were: points do decide those.
- **Winners' rows are larger too** (the user, Dec 24: "not just highlighted but also bigger", and "everyone who has won a cup"). On The night
  is over a winner's row is 25% higher than the lowest, anyone else's with a cup 12%, wider with it; everyone with a cup: one size, only the
  winner larger. On Cup N is over only the cup's winners grow. The heights share the table's room (`EndRowsFor`), a normal row 56 px at most;
  none goes under 38 px: past that the differences shrink evenly for all. The points or "sudden death" before the cups stay small. The
  table after each race is as it was.
- **Sudden death** (the user, Dec 23: "the night shouldn't end til there's a sudden death race between those two people"): a night level on
  **cups** can be raced for. End the night's question offers it, or a tie; then the "Sudden death" page shows the leaders for 5 seconds (the first of them can skip it
  with A), they race each other once, that race has its ceremony, and The night is over names its winner ("Won sudden death").
  Points no longer decide a night; they only order the rows under its leaders.
  Everyone still playing has a row in The night is over, with no points and no cups too; someone who left only if they scored (Dec 24).
  16 rows fit there and in the standings; past that those who left go first, from the bottom (`Listed`, `Trim` in `cup_score.h`).
  - The race: VS (also after a battle or Team VS night; a tied team all race each other), no CPUs, no coins, no VR, a random course, the
    night's class and items (Balanced if the night has none), last cup's order on the grid. It gives no cup and no points.
  - The racers keep their controllers, characters, vehicles, tags and, if both TVs still have someone, their TVs. For the race they sit in
    seats 1 to N but keep their own number's colours on the HUD, balloons, map, results and podium rows (`front_end::OwnNumber`; doc 11). The
    controllers' player lights show the seat, as does the P-tag in the reconnect window during the race (known, left as it is: Dec 24).
    With 2 to 4 racers both TVs show the same picture, as in any race that small.
  - Its page shows each racer's 3D model on their vehicle, one size for all (the user, Dec 24: the icons "clearly weren't made to be that
    big"), as does the plate on The night is over for a single winner who is still here. They are the pick pages' models (doc 102),
    drawn on these two pages only; "front end: page 8: 3 models up after N frames" in the log says when. No model: the icon near its own size.
    The section after the race is made for everyone, not its racers alone (`FrontEndModelCopyPlayers`), or players 5-12 have no model.
  - Everyone else sits out: their controllers read nothing until the end page. Then every seat, rule, team and split is as it was
    (`SuddenBegin`, `SuddenEnd` in `menu_front_end_cups.part.h`).
  - A leader who left before the last race isn't in it. Only one leader still here: they win with no race. None here: the tie stands, and
    the end page says "Tonight is a tie" as before.
  - Quit from pause: the page again, then a new race.
  - The rule is `Night::SuddenDeath`, `Settle` and `RecordSudden` (`cup_score.h`). Test: `MKW_TEST_NIGHT_LEVEL=<bits>` puts those players (bit 0:
    the first who joined) level in front as the night ends; `MKW_TEST_LEAVE=<player>`: they leave at Join before the second cup. Cases
    SUDDEN2, SUDDEN3, SUDDENTEAM, SUDDENLEFT, CUPTIE6 and BNOITEM8.
- **In files:** cups aren't written to any file. The log says "(a tie: both teams)" for a level cup and "it is level on cups:" with who.
- **Teams:** a row for each team and its players under it, sorted by the team's total. The cup goes to everyone on the winning team;
  level at the end, both teams win it (the user, Dec 23: a 0-0 battle had gone to player 1's team). Both rows then say 1st, and Tonight just "Tie" (the user, Dec 23: a tie is shown and logged as a tie). A night level on cups goes to sudden death.
  Someone who changes teams takes no old points along. Who can still win isn't worked out for teams or battles.
- **The game's own last-race button:** the game compares two counters in SectionParams (+96 races done, +100 the set's length), which only its
  own menus set. Battle compares a team's wins with +100 instead. `MarkLastRace` sets them, twice: before the race is asked for (the
  results' menu picks its layout while the section loads), and each frame of the race (the button's own test when it is pressed).
- **A race's points** are only in the menu scenario's racers (+0xDA after, +0xD8 before), and the game makes the two equal during its results
  pages. `WatchPoints` reads them each frame after the finish; reading on the way out gives 0.
- **One results page:** after a race of a cup the game's second results page is left out (the user, Dec 23): the standings in VS, the
  teams' totals in Team VS, the battles' totals. Ours comes right after it, with the coins. `SkipSecondResults` changes what the first page
  goes on to (`GetNextPage`), after the second page has done its part unseen (`FillRows`: the places, the winning team, and in battle
  the points themselves, which only that page counts). Without our front end all of the game's pages are as they were.
- **Team numbers:** racer team 0 is red on screen, 1 is blue.
- **VR columns** aren't there: the functions for them don't exist yet.
- **Carry on without them** (the user, Dec 24): a controller gone on our pages holds the page behind the reconnect window; any other player
  there now holds Y for 1.5 s ("Hold Y: carry on without P6", under the window) and it goes on. Not A: a spare controller's A takes the place.
  Menus only: a race still pauses and waits, sudden death's too.
  - The missing player leaves as on Join (`CarryOnWithout`, `menu_front_end_cups.part.h`): points and cups stay in the night's list, the
    tables say "left", the same name tag gets them back on Join. Everyone else keeps seat, number and colour until the next race starts.
  - Two missing: one window after the other, each with its own hold. Player 1 missing: the next player leads.
  - Courses: their vote goes with them; everyone else's in, the vote is drawn (again, if the light was running; once decided it stands).
  - One player left: Join, the cup kept (Cup is over stays up until its button). A team left empty with no CPUs: Teams, someone changes over.
  - Sudden death page: they count as having left. Two or more still race; one has won ("Last leader here").
  - Sitting out of sudden death, a controller still counts as taken: its A took the missing racer's place before (`SeatsIn`).
  - The next race's starting order is the last one's places, and the game needs exactly 1 to N. With no CPUs, someone leaving or joining
    mid-cup broke that (2 left of 4, places 3 and 4: a write through address 0). `WriteStartOrder` lines up those here again.
  - The last leader wins without a race, so everyone is back in their seat with the page still up: seats 5-12 load their karts again
    (a driver riding a replaced kart archive crashed the game).
  - Tests: `MKW_TEST_FE_PAD_DROP=carry,<page>:<frame>:<player>,...`; cases CARRY8, CARRYTEAM, SUDDENCARRY, SUDDENCARRY2.
  - Raceinfo's racer list is only as long as the race (race scenario +0x4). A cup's twist wrote its coin counts over 12 entries, so with
    CPUs off and few players it wrote into the next heap block (a crash mid-race). Every loop over the list now stops at that count; cases
    TWIST2, TWIST12. (Racedata's scenario players are a fixed 12.)
  - The coin count's digits are one picture per size; 2 players' was 1056 texels tall, over GX's 1024, and drew as a black bar. It takes
    two columns when one is too tall (TWIST2 has 3 and 5, one from each).
  - In a race, nothing of ours: case FERACEDROP drops player 2's controller, then player 6's, in a race started from our pages
    (`MKW_TEST_PADS` with OFF: the front end's test mode then no longer has ports 1-4 read as connected).
- **A messy night in one run:** `MKW_TEST_NIGHT=1` (Pre-Playtest-Check's NIGHT10, `menu_front_end_night_test.part.h`): 12 races with two
  quits, people leaving, joining and coming back, a character changed, VS, Team VS and Balloon Battle, the night ended and a new one. At each return
  it checks the cup, its race, everyone's points, cups and controller; in each race the racers, teams, mode and twist; and logs the free memory.
- A new player takes the first empty place (their controller goes there); an empty place nobody takes closes up at Go.
- Someone who left keeps their name, cups and points on the tables, but no P-tag and no player colour: their number may be another's by
  then (`Night::Playing`: in the last race).
- Test switches: `MKW_TEST_CUP_RULES=1` changes and puts back the rules in the middle of a cup, through the pages; `MKW_TEST_CUP_COINS=1` makes up coins, for pictures (2 to 6, with teams: that many of the red team level at the top of the night); `MKW_TEST_FRONT_END_TWIST=0..6` picks the twist row.

The tools: `115-scoring/night.py` and `night_rules.py` (the numbers), `115-scoring/mock.py` (the pictures; needs the local art folders).
Section 10: `twist_race.py` and `twist_night.py` (the numbers), `mock_twist.py` (the pictures).

## 11. The Rules page by mode (Dec 23, branch `w/cup-pages`)

The user: battle has no engine class, so the page shows only what a mode uses. Balloon Battle and Coin Runners hide Class and Cup twist; VS and Team
VS keep every row. The list is `front_end_layout::RuleRowShown`, read by the page, the cursor and the layout tests. For a few hours battle also had no Items
row and a CPU row of On or Off; both do work in battle (below), so the user had them brought back.

Battle's CPU and Items picks are its own (`battleCpu`, `battleItems`; the 8th and 9th numbers in the rules file), so neither mode changes the
other's. An older file loads: with an 8th number and no 9th, it is On (0: Normal) or Off (1: None).

**What the two do in battle** (read in the game's code, USA addresses; not measured in play). The game's own battle settings page has them, and
CPU None too: `BattleModeSelect` writes type 5 (none) to the racers after the players on its fourth pick.

- **Items:** `BattleModeSelect::OnActivate` (0x80821288) writes the licence's pick to the menu scenario's item mode. `SlotData::SetupBattleModeProbabilities`
  (0x807AD0A0) builds the battle odds with `ProcessTable` (0x807ABF78), which weights the items by Aggressive or Strategic as it does for VS. None (3)
  leaves out the item boxes (`ObjectsMgr::CreateAllObjects`).
- **CPU level:** `AI::Manager::SetCCAndDifficulty` (0x8072C374) keeps the picked level in battle (only GP goes by the engine class). The battle AI
  (0x8073ED1C, called from 0x8073E9F8, 0x8073ECA8 and 0x8073F160) gives a rival's place on the arena to the route finding (0x808894E4) with a weight: 1000, or for a
  local player 2000 on Normal and 3000 on Hard. So the level changes how much the CPUs' routes mind the players; whether that draws them in or
  keeps them away isn't worked out. (An earlier version of this section called it item code: it isn't.) The battle AI reads the level in two more places, not looked at:
  0x8073E2F4 and 0x8073E3B4. The driving speed table (`AI::Params::Load`) doesn't go by it: courses 0x20 and up, the arenas, always use one level.

**Everyone on one team with no CPUs:** the game refuses it. After the last team pick `MultiTeamSelect::OnButtonClick` (0x80856EFC) looks whether all
racers share a team (`IsDifferentTeams`), says "All players are on the same team" and goes back to the picks, in Team VS and battle alike. Our Teams page
had no such check, and a battle started that way crashes: the battle AI, which runs for every racer, reads a rival that isn't there. Now the
last pick is refused and the page says to switch (`OneTeam`). Uneven teams are fine.

Test switches: `MKW_TEST_FRONT_END_BATTLE_RULES=<cpu><items>` and `MKW_TEST_FRONT_END_VS_RULES=<cpu><items>` (each 0-3), `MKW_TEST_FRONT_END_PILE_PANEL=100+n` (the first n players stay on
one team). Checked headless: Balloon Battle and Coin Runners, CPUs off, with 5 (1 against 4), 7, 8, 9 and 12 players; Hard and
Aggressive, Hard and Strategic, and Items None in both modes.

## 12. CPUs count (the user, Dec 27)

CPUs who are in the race count: their points go into their team's total, and they are listed with the players in the standings and
on Cup is over, with their character's name and icon and no number. With CPUs off nothing is different: uneven teams aren't
filled up and scores aren't averaged.

- `cup_score.h`: the players' rows stay in `Cup::rows`, the CPUs' are in `Cup::cpus`, `Cup::Table()` is both in order. A CPU is
  its racer number, and keeps its character and vehicle through a cup (`CupCpu`), unless a player picks that character.
- **The night is between people:** coins, VR, sudden death and the night's cups are the players' only. If a CPU tops a plain VS
  cup, the best person gets the cup for the night; if a team of only CPUs wins, the other team does. One place:
  `Night::WinnersForTheNight`.
- With CPUs in the cup, two to four players get the table, not a card each.
- The podium has them too (doc 116). Checks: `CPUTEAM7`, `CPUTEAM7TV2`, `CPUVS5`.

## 13. The score on the game's page, the VR on ours (the user, Dec 28)

People cared far more about their score than their VR, so the two swapped places.

- **The game's results page:** first "+15", the place's points, and the cup's total counts up by them. When every row has, the coins
  come in on all rows together ("+4" beside the game's coin) and the total counts up by those (the user, Dec 28: the "+15" first, then the coins).
  No coins: nothing there. Pressing on early changes no score. All twists pay coins only, so points are always the place's.
  `MKW_TEST_RESULTS_STRIP=<race>`: a picture every tenth of a second of that race's count for 3 s, then one a second to 8 s (the test's A waits for them).
  In finishing order, everyone with their own, guests and CPUs too. In teams each person has their own; the team totals stay on our page.
- **Our standings:** for a name, this race's VR change and the new VR, which counts to it. Guests and CPUs have none. A narrow page
  (4:3) leaves out the race's "+points" to make room (`TableColumnsFor`). The cards for 2 to 4 have it under the name.
- **The last race of a cup:** the same VR is in the table and on the cards of Cup is over, and on the night's last page. At 4:3
  Cup is over has the change alone.
- **Same source:** the results page asks what the cup would be (`RaceResults`, then `Night::Record` on a copy); the race is recorded
  from `RaceResults` too, and what each row showed is compared with it: "the results page and our standings agree", or "DISAGREE",
  which fails the cup checks. Checks: `SCORE12`, `SCORE12TV2`, `SCORETEAM7`, `SCORE2`.
- **As before:** battles (no VR on the pages), sudden death (no VR, no points: the fields are blank), and the front end off (the
  game's own points; its fields used to be blanked there). With the front end on every race is in a cup; one race is a cup of one.
