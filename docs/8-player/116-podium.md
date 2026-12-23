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
- With teams the drivers are picked by the racers' points, not by who won; level goes to team 0.
- A team of more than six (our Teams page allows it) has no rows for the rest.
- Nothing stops at 8 players: the loops are 12 long.

## 3. What we do

**The game gets our totals before the scene is set up**, rather than us ordering its racers after. It is the safer way:
the stand, the drivers and the rows all read the same numbers, and it happens after the race's points and VR are done.

- `PodiumSection` (from `SetNextSection`'s hook, after `RecordRace`) keeps the whole menu scenario, then writes the
  cup's places, totals, winning team and ceremony into it. Leaving the ceremony puts the scenario back and goes to our
  page. The next race's starting order comes from these place bytes, so this matters.
- `PodiumInitAwards` has a VS win picked as a Grand Prix's (the first three), and gives only the winning team points
  while the game looks for it.
- `PodiumResultRow` puts a team's seventh and later players at the foot of the other column.
- `PodiumStep` keeps the controllers where the game looks for them.

**Players only**, as on Cup is over: no CPUs on the stand or in the rows. With two players the third step is empty.
In VS the losers' version plays when three or more CPUs have more points than the best player. In team modes it is always
the winners' version, since both teams are ours.

**Two TVs:** the double-wide picture is off in the ceremony, so it is one picture, mirrored on the second TV like the
menus. Read from the log, not seen on two real TVs.

## 4. Checks

Headless, two one-race cups each (`MKW_TEST_FRONT_END_SETS=200`). Pictures: `notes/scoring/build/podium-*.png`, not in git.

RESULTS

Test switches: `MKW_TEST_PODIUM=<frames>` (when player 1's A starts), `MKW_TEST_PODIUM_TEAM=<n>` (racers 1-n on one
team), `MKW_TEST_PODIUM_LOSE=1` (the losers' version).

## 5. Open

- "You got 1st place!" is the game's line for one player at a TV. With 12 people "Mason wins!" would read better.
- The CPUs' choice above is ours, for the user to confirm.
- The racers InitAwards picks to drive are loaded, but none was seen in 40 seconds of the ceremony. Whether the
  original shows them there wasn't checked.
