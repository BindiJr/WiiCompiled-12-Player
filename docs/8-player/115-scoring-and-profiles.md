# 115. Scoring and the Players screen (study with mockups, Dec 23, 2026)

Nothing here is built. The user's question: the game's score screen shows the Elo change, our menus show a scoring
system of our own that keeps the pressure up; people need something to win every few races and something all-time; and
there should be a screen to look at players and delete them.

**Recommendation in short:** your split. The game's results page shows the VR change. The points move to our pages: a
**cup of 4 races**, its standings on Courses while people vote. A "cup is over" page ends each cup and starts the next.
The night's winner is whoever won the most cups, and the last cup counts double. VR is the all-time number. A Players screen opens from Join.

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

**If Courses is set to In order or Random**, nobody visits our Courses page between races. Then the cup needs another
home: keep the game's second standings page for those settings.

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

**Pick: most cups won, last cup double**, ties split by points over the night. Counting cups alone, a third of nights are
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
| CPUs | Take places and points, as in the game | Don't count |
| Teams | Team totals, as in the game | Only against the other team |
| Battle | Battle points; cups work the same | A separate battle rating, as in the original game |
| Quit from the pause menu | Doesn't count | Doesn't count |

Today people can only join or leave on the lobby, between cups. With cups of 4 the wait is at most three races. The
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

## 8. Order to build

1. The permanent id per name, before many races are recorded.
2. The cup on Courses and the Cup is over page. Useful without VR.
3. VR: worked out after each race from doc 114's race files, so it can be recalculated if a rule changes. Those files
   don't say yet which night or cup a race belonged to (only its number in the set); cups won and the night need that.
4. VR on the results page.
5. The Players screen.

Not checked: whether the results page's two number fields take a minus sign and four digits without work, and what the
game's trophy scene does when a cup ends on our page.

## 9. Questions for the user

1. **Does everyone see VR losses after each race?** Pick: yes, as you described. Fallback: only gains there, the full
   change at the end of the cup.
2. **Cup length?** Pick: 4 races, still changeable on the rules page.
3. **What wins the night?** Pick: most cups won, the last cup counts double, ties split by points.
4. **Do guests count for VR?** Pick: no. They can win cups, and wanting a VR is a reason to make a name.
5. **Who can delete a name nobody is using?** Pick: player 1 only.
6. **When a name is deleted, does its race history stay on the PC?** Pick: yes. It's hidden from the screens and never
   given to someone else, and it's what makes undo possible. The other choice is to delete it along with the name.

The tools: `115-scoring/night.py` and `night_rules.py` (the numbers), `115-scoring/mock.py` (the pictures; needs the local art folders).
