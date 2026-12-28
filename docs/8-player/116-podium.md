# 116. The podium after a cup

The game's own award ceremony after every cup (user, Dec 23, 2026: "After every cup"), in the cup's own order, coins
included. Branch `w/podium`, a prototype, not merged. Code: `menu_front_end_podium.part.h`.

Order: last race, the game's results, the ceremony, Cup is over, then the next cup (or the night's winner after a last
cup). Player 1's A skips the ceremony. `MKW_FRONT_END_PODIUM=0` turns it off.

## 1. What the game does (USA addresses)

As the last race of a set is left (`0x80838D58`) the game writes a ceremony into the menu scenario and asks for its section.

| Mode | Section | Winners' version when | Game type |
|---|---|---|---|
| VS | 0x36 | a local racer is in the first three | 8 |
| Team VS | 0x37 | a local racer is on the winning team | 9 |
| Balloon Battle, Coin Runners | 0x38 | a local racer is on the winning team | 10 |
| any, losing | the same | otherwise | 12 |

The winners' course is 55, the losers' 56. Then, from the menu scenario:

- `Racedata::InitAwards` (`0x8052BD1C`) picks who drives, and keeps the scenario as the awards one (the rows).
- `AwardsMgr::Init` (`0x807D07D4`) puts the first three, or the winning team, on the stand and the others around it. It
  handles two racers with one character.
- `AwardResults` (`0x80621F2C`) fills twelve rows by place (racer +0xE0) with the points (+0xD8).

**With teams a place is within the team.** Row = place - 1, plus 6 for team 1. Overall places write past the last row:
the first try crashed in team VS and Balloon Battle this way.

## 2. What was wrong for us

- Coins and players who came late aren't in the game's points.
- In VS only racer 1 is picked to drive, whoever won.
- With teams the drivers are picked by the points of the first **six** racers (the ceremony's player count), not by who
  won: winners who are all players 7-12 lost to the others. Level goes to team 0.
- A team of more than six (our Teams page allows it) has no rows for the rest.
- Nothing stops at 8 players: the loops are 12 long.

## 3. What we do

**The game gets our totals before the scene is set up**, rather than us ordering its racers after. It is the safer way:
the stand, the drivers and the rows all read the same numbers, and it happens after the race's points and VR are done.

- `PodiumSection` (from `SetNextSection`'s hook, after `RecordRace`) keeps the whole menu scenario, then writes the
  cup's places, totals, winning team and ceremony into it. Leaving the ceremony puts the scenario back and goes to our
  page. The next race's starting order comes from these place bytes, so this matters.
- `PodiumInitAwards` has a VS win picked as a Grand Prix's (the first three), and while the game looks for
  the winning team gives the losers the points and makes them CPUs, which leaves it only the winners.
- `PodiumResultRow` puts a team's seventh and later players at the foot of the other column.
- `PodiumStep` keeps the controllers where the game looks for them.

**Everyone in the cup**, as on Cup is over: since Dec 27 a CPU that earned a place stands there too, as its character with its
vehicle, and is in the rows (doc 115, section 12). With two players and CPUs off the third step is empty.
**The line over the rows** (user, Dec 23: "Winner's name"): in VS "Mason wins!", the winner named as on Cup is over (tag,
Mii's name or character), for the game's "You got 1st place!". Teams keep the game's "The blue team wins!".
`PodiumWinnerLine`, from the rows' hook: the page sets its line just before the rows.

**Level team cups** (`g_night.cup.teamsLevel`): both teams have won it, and it is shown as a tie (user, Dec 23): the
winners' scene, everyone on the stand, both teams' rows and the game's own "Tie". The game leaves the stand empty when no
team won. `PodiumStand`, after the last row is filled and before `AwardsMgr::Init` runs, rewrites the awards scenario's
teams as "on the stand" or not, and its places as the order.

**Seven or more on the stand** (a tie, or one winning team): the game has six places (`0x807D341C`), all in the middle of a
stand 1250 across. `PodiumPlaceStand` sets one row along it instead, laid out by `runtime/include/podium_stand.h` (no game
code; `tests/podium_stand_tests.cpp` tries every pair of characters and the longest rows):

- **Real widths.** `podium_reach.h` has how far each of the 24 characters and 12 Miis reaches left and right, by height,
  over its whole dance, so a small one can stand under a raised arm. The dances start at a random moment, so it has to be
  the whole dance. To measure again: `MKW_TEST_PODIUM_MEASURE=1` (six of `MKW_TEST_PODIUM_CHARS` at a time, 280 apart, a
  picture every 6 frames; `=2` for the empty scene to compare with).
- **Order.** Of all orders, the one with the least sum of squared distances, which puts wide next to narrow. In a tie red
  stays on the left half and blue on the right; in one team the best stays in the middle. The same players give the same row.
- **Too long to stand level** (most rows of 12): every second one stands 100 forward, less than the game's own front row.
  Arms pass in front, two at one depth stay clear, and the one in front stays off the other's face (`FaceOf`: Bowser's goes 85 to the right in his dance). The layout is as the
  camera sees it, where the front ones look 9% bigger.
- **Too long even so** (six heavies a side): hands at one depth may meet a little, and then stand 40 apart in depth; a face may be partly covered at moments.

Nobody is scaled. **Six or fewer stand in the game's own places**; in a tie of four to six only who gets which is ours: red's
players take the places on the left.

**The camera for a long row** (`PodiumPullBack`): the scene's camera is an animation (SCN0, held by the object at
`0x809BD380`) that stops 1095 from the row and shows 570 to a side at 16:9, 420 at 4:3. When a row needs more, the keys of
that stop are moved back in the loaded data: to 1215 for 12 at 16:9, 1662 at 4:3. The zoom, and the trophy's shot (its
own animation), are the game's.

A second row behind was tried first and dropped (user, Dec 23: no room, looks bad); so was the game's own tie scene.

Always the winners' version, also with a CPU on top. The losers' version was run too (12 players on their karts on a hill): places being the players',
it said "You got 1st place!" over the sad scene.

**Two TVs:** the double-wide picture is off in the ceremony, so it is one picture, mirrored on the second TV like the
menus. Read from the log, not seen on two real TVs.

## 4. Checks

Headless, two one-race cups each (`MKW_TEST_FRONT_END_SETS=200`). Pictures: `notes/scoring/build/podium-*.png`, not in git.

| Case | Result |
|---|---|
| VS, 12 and 8 players, two TVs / one | podium, Cup is over, second cup, podium again |
| VS, 2 players | the same; third step empty |
| Coins (`MKW_TEST_CUP_COINS=1`), 12 players | player 12 wins on coins, 17 to 15; all 12 rows as on Cup is over |
| Team VS, 12 players, 6 against 6 | blue's six on the stand, "The blue team wins!" |
| Team VS, 8 against 4 | the four on the stand; red's seventh and eighth in the right column's last rows, in red |
| Balloon Battle, 12 players; Coin Runners, 8 | the winning team on the stand |
| 11 players on one character, with name tags | each has a figure, a tag and a colour |
| Three Miis among 8 | each has its own face; a Mii winner is named |
| Winner with the widest tag (8 W) | the line squeezes to fit |
| Level battle, a picture every 12 frames of the shot, looked at at its start, middle and end: 12, 12 big ones (4:3 too), 8, 5 (3 and 2) | one row, in the picture, every face clear, nobody through another, "Tie" |
| The same, six heavies a side (4:3 too) | one row, in the picture; everyone seen, but a face is partly covered at moments: the stand is too short for them |
| Team VS, the team of eight wins | all eight on the stand |
| Coin Runners, 8 players and CPUs | only the players in it (before Dec 27) |
| A from frame 100 | the ceremony is skipped |
| No A for 40 seconds | the results stay up |
| `MKW_FRONT_END_PODIUM=0` | straight to Cup is over; the second cup's starting order is the same as with it |

Not run: a level Team VS cup, or a level cup with points in it (both level battles were 0-0), two real TVs, real controllers, a player leaving or joining between cups, Mark (offline).

Test switches: `MKW_TEST_PODIUM=<frames>` (when player 1's A starts), `MKW_TEST_PODIUM_TEAM=<n>` (racers 1-n on one
team), `MKW_TEST_PODIUM_LOSE=1` (the losers' version), `MKW_TEST_PODIUM_CHARS=3.9.22...` (racers 1, 2, 3... as these
characters), `MKW_TEST_PODIUM_MEASURE=1` (section 3).

## 5. Open

- Players only, and always the winners' version, are our choices, for the user to confirm.
- The racers InitAwards picks to drive show in the losers' version. None was seen in 40 seconds of the winners'; whether
  the original shows them there wasn't checked.
- **The long row is USA only.** The places and the camera of a row of seven or more go through addresses known only on
  the USA disc; on a PAL or Japanese disc the first six stand in the game's places and the rest are in the rows only.
