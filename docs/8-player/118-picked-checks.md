# 118. Picked checks: 10-15 minutes per merge, everything overnight (Dec 24, 2026)

**Status:** in use. `-Checks auto` is the usual choice at a merge; Merge-Branch's own default is still M8, B8, M12. The
rules are in `CLAUDE.md` under Testing; section 0 says why.

The full set is 132 cases, 224 case-minutes: about **2 hours** with two games at once (106 cases and 91 minutes when this was built). The last three merges ran 25,
29 and 38 hand-picked cases in 49 (one at a time), 36 and 50 minutes. Now a merge runs what its files need, and the
full set runs overnight. **The cost: some bugs show up the next morning instead of at the merge.**

| Script | What it does |
|---|---|
| `Launcher\Pick-Checks.ps1 -Branch w/x` | Prints the cases a branch needs, why, and the minutes. `-Add CUP8` adds, `-MaxMinutes 0` lifts the limit |
| `Launcher\Merge-Branch.ps1 -Branch w/x -Checks auto` | Merges with that set. `-Checks auto,CUP8` adds CUP8 |
| `Launcher\Overnight-Check.ps1 -Build` | Builds the main checkout's tip, runs all cases, writes a report. Makes no scheduled task |
| `Launcher\Overnight-Task.ps1` | What the scheduled task "MKW Overnight Checks" runs on the main PC, 4 AM every night (user, Dec 24). Skips the night if the game is open; always leaves a `latest.md`. Since Jan 2, 2027 also one linked race and one linked battle (`LINKRACE`, `LINKBATTLE`: two games on this PC, another course every night) and one cup with a game killed and started again (`LINKBACK`; doc [130](130-rollback.md) section 12) |
| `Launcher\Update-CheckMap.py` | Measures the map again from the test games' logs. Run it after adding a case |
| `Launcher\Test-CheckPicker.ps1` | Tests of all this: no games, a few seconds |

## 0. The testing rules and why (Dec 29, 2026)

The user: the mod has to work correctly, but we also need to progress. Compared with published practice:

| Practice | Source | Us before | Now |
|---|---|---|---|
| Checks before a merge take minutes, about 10 at most | [DORA](https://dora.dev/capabilities/continuous-integration/) | 15 by the picker, 25 with extras added by hand | 15 with extras included |
| Only fast, reliable tests before the merge, slow ones after | [Google, ch. 23](https://abseil.io/resources/swe-book/html/ch23.html) | the same, but doc 84 asked for everything before a push | one rule |
| A part of the tests catches nearly all of it | [Meta](https://engineering.fb.com/2018/11/21/developer-tools/predictive-test-selection/): a third, over 99.9% of regressions | the picker | the same |
| Many small tests, few large ones | [Google, ch. 11](https://abseil.io/resources/swe-book/html/ch11.html): about 80/15/5 | new rules often got a whole test game | unit test where no game is needed |
| Fix or take back a broken change right away | DORA | nothing written | that day |
| Don't live with unreliable tests | DORA, Google | nothing written | fix or set aside that day |

Measured on this PC:

- **Dec 25-29, daytime: about 2,700 test games, 75 hours of game time** (from the logs' times, so roughly; captures,
  timing and the 500 games of the flicker hunt included). The merges are the small part; repeats on branches are the big one.
- **The night: 125 minutes on Dec 28, 187 on Dec 29** (150 and 172 cases). The 25 longest cases are about half of the
  time; CARDS2, CARDS3 and CARDS4 alone about 15%. CARDS2 and CARDS3 are out since then
  (37 case-minutes, about 19 a night): CARDPAGES2-4 draw the same cards at 2, 3 and 4 players, cups of 8 and 16 too, and
  CARDS4 still plays real cups. A change to the page now asks for CARDPAGES instead of 25 minutes of CARDS.
- **Of the last 8 failed cases, 6 were the test's own mistake** and 2 were one real crash (SUDDENCARRY, SUDDENCARRY2).
  That crash got past the merge because neither case had a row in the map.

What it costs: some bugs show up the next morning instead of at the merge.

## 1. The map: `Launcher/check-map.json`

- **By hand:** each case's feature, `rules` (which files need which cases; the first match wins), `always` and `wide`.
- **Measured:** each case's players, screens, TVs, mode, CPUs, twist, and its time (the median of up to 4 passing runs
  with the case's own switches). All 132 have a time (FEBATTLE4's by hand: it failed when measured). SNDREF is a recording that always runs out its 150 s and reports
  FAIL; it is marked, and nothing counts it as a failure.
- **Which code a case really ran:** 573 log lines that only one source file prints, and the cases that printed them
  (106 files). This needed no build. Its limit: code that logs nothing is only covered by the hand-written rules.

**A better way, not built:** the profile build (`Train-Pgo.ps1`) already counts every function that runs. One full set
on such a build, with one profile file per case, would give the exact functions each case reaches, logged or not. Cost:
one slow night now and then, and a reader for `llvm-profdata show`. Worth it if a bug slips past because of the map.

## 2. How it picks

1. M8, B8, M12.
2. Cases the branch added or changed (at most 60% of the time to begin with; their worker has just run them).
3. For each changed file, one case from each group of its rule. For each changed function, a case known to have printed
   its log lines. A rule's `first` cases go before everything else: they catch a crash that really happened
   there, so a merge that also touches shared files can't push them out.
4. The cheapest set that covers all that, up to 15 minutes. **What doesn't fit is printed as "LEFT FOR THE OVERNIGHT
   RUN"**, never dropped quietly. Below 11 minutes, the time left goes to second cases.
5. Cases added by hand come on top. They never push out a picked case, so the total can pass 15 minutes; the picked and
   the total minutes are both printed.

| Changed file | Result |
|---|---|
| Shared (`eight_view_counts.h`, `main.cpp`, `input/pad.cpp`, `screens.part.h`, `gx/`, `os/`, the translator, aurora) | The wide set: 22 cases, about 14.5 min |
| No rule, no log line, and no known file that includes it | The wide set, and a warning that names the file |
| `Pre-Playtest-Check.ps1`: how cases run | The wide set |
| `Pre-Playtest-Check.ps1`: only the case table | The changed cases, not the wide set (nearly every feature branch adds a case) |
| The F10 menu, real controllers, network | A note that **no case covers it**, here or overnight |

Minutes are game checks only. The build and the GitHub test suites come on top, as before.

## 3. The last 12 merges with code, replayed

"Ran" is the run found in the logs just after each merge, so what else was checked before it isn't shown.
"Picked" uses today's map with the cases that existed at that merge.

| Merge | Ran: cases, min | Picked: cases, est. min | Left for the night |
|---|---|---|---|
| bf9e6b2 carry-on | 38, 50 | 21, 14.9 | 10 needs: CARRYTEAM, SUDDENCARRY, CUPOFF8, CUPRULES8, ... |
| 6b3431f sudden death | 29, 36 | 19, 14.7 | 6: SUDDEN2, SUDDEN3, SUDDENTEAM, CUPRULES8, NIGHT10, split screens |
| fa418fd cup work | 25, 49 | 22, 14.8 (wide) | 17: CUP8, CUPRULES8, NIGHT10, Miis, SCREENS2, ... |
| fbc57f7 night merge | 16, 17 | 26, 14.4 (wide) | |
| 0bed2f3 battle freeze | 9, 8 | 13, 7.8 | |
| b3466be window shapes | 12, 12 | 19, 10.4 | |
| 5dee6ca screen select | 6, 8 | 11, 5.6 | |
| 73fbafe name tags | 11, 11 | 22, 12.5 (wide) | |
| 11cafc9 settings read | 2, 2 | 4, 2.6 | |
| 3273c15 vote roulette | 8, 8 | 11, 5.6 | |
| a7dbba2 display settings | 8, 11 | 20, 11.4 (wide) | |
| 58494ee course tiles | 4, 5 | 11, 5.6 | |

- **It saves time on the big merges only.** The small ones already ran few cases, one at a time; they now run more
  cases in about the same time or less, because two run at once.
- **It picks 11-22 cases for most merges, not 8-10**, because most cases are short. Minutes are the limit, not the count.

### Would it have caught the bugs?

**None of the 12 runs above failed under the rules of its day**, as far as the logs show, so no merge check in this
window caught a bug that the picker could have missed. The bugs were caught by workers on their branches and by the one
full run (Dec 22). For each: would the picker choose the case that shows it, at the merge that brought in the fix?

| Bug | Found by | Picked? |
|---|---|---|
| **Cup twist writes past the racers (CPUs off, few players): a crash mid-race** | CARRYTEAM, on the branch, Dec 24 | **Not when it came in, see below.** At bf9e6b2: CARRYTEAM is left for the night, but TWIST2, written for this bug, is picked |
| Sudden death with one player left: NULL read, crash | SUDDENCARRY2, on the branch, Dec 24 | Yes, SUDDENCARRY2 |
| Team race 5 v 3 reads past the game's table | NIGHT10, on the branch, Dec 23 | Yes, FETEAM53. NIGHT10 itself is left for the night |
| FETAG12 stops: "no translation registered" | FETAG12, on the branch, Dec 23 | Yes, FETAG12 |
| CPU picks and player 5's Mii: two NULL reads | The full set, Dec 22 | Yes, CPUPICK and MIIP5 |
| 12-player battle from our pages freezes | FEBATTLE12, written for it, Dec 22 | Yes, FEBATTLE12 |
| Controller page: NULL read at every menu load with 5+ players | In the logs for days; the check had no rule for NULL reads until Dec 22 | The cases, yes; the missing rule was the gap |

**The cup twist bug, honestly.** It came in with fa418fd. That merge ran 25 cases and the next one 29, almost every cup
case among them, and all passed. The picker would have missed it too, **and so would the full set overnight**: every
twist race in those cases had 12 racers, the one count where the bug can't show. Only a new case found it (even now, just
CARRYTEAM and TWIST2 race a twist with fewer). Picking cases
well does not replace writing the missing ones; section 4.3 is the cheapest way to find those.

## 4. Could be shorter still (a list, nothing built)

### 4.1 Cases that start the same way

| Cases | Now, case-seconds | Combined |
|---|---|---|
| SUDDEN3, SUDDENCARRY; SUDDEN2, SUDDENLEFT, SUDDENCARRY2 | 1348 | Same two cups first. A switch that starts the night just before sudden death would save the most, about 15 case-minutes |
| CUP8, CUPRULES8 | 632 | One night: change the rules in cup 1, put them back, play on |
| REFCONNECT, REFVSB, REFMODE, REFRULES, REFCHARS, REFKARTS, REFDRIFT, REFCUPS, REFCOURSES | 360 | One walk to the course page with a picture on each page |
| MBCHARS, MBKARTS, MBRULES, MBCUPS, MBRESULTS | 254 | One walk to the results; players and rules differ, so check the numbers first |
| FEDEMO, FEDROP, FEDROP2 | 190 | One demo with both drops |
| FEMII, FEMII12, FEMII3D, FEMII3DPIC | 265 | Two: a mix of Miis and characters, and 12 Miis in 3D |
| TEAM12, TEAMPICK12 | 184 | TEAMPICK12 with TEAM12's expected lines |
| MIIP5, MIIP5R | 144 | MIIP5R ends its race too |
| MBCONNECT, MBCONFIRM | 80 | MBCONFIRM passes the connect page |

A combined case that fails early hides what comes after it, so its log lines have to say how far it got.

**Longest first saves nothing.** Worked out from the 38 real times of Dec 24: table order is within half a minute of a
perfect split between the two slots, and longest first gains at most 0.3 min (picked set, wide set or full set).

### 4.2 Rules that could be unit tests

`cup_score`, `cup_twist_rules`, `team_counts`, `podium_stand` and `vr_file` already are. Next, once the rule is in a
header that doesn't touch the game's memory:

- the loop limit of the cup twist bug: every list of the race's racers read through one helper that knows its length;
- who stays when someone leaves (CARRY8, CARRYTEAM, SUDDENLEFT): seats, starting order, an empty team;
- the CPU pick clash (CPUPICK), and the 6-a-team limit (TEAMPICK12);
- how screens split over two TVs (`ComputeDualSplit`; SCREENS84, SCREENS48);
- which vehicles a battle allows (FEBATTLE8, FEBATTLE12).

One game case each stays, to prove the rule is connected.

### 4.3 Pairs of settings

Players x mode x CPUs x twist x TVs x menus: 6 x 4 x 2 x 2 x 2 x 3 = 576 combinations. Most bugs need only two of them
at once, and a couple of dozen cases can hold every pair. Eight short cases (`w/check-gaps`) take the likeliest evenings
that no case had. All start from our front end, check the rules, teams, racers and screens, and come back to our page
through the results.

| Case | Players | Mode | CPUs | TVs | Also | Seconds | Two runs, Dec 24 |
|---|---|---|---|---|---|---|---|
| FEBATTLE2 | 2 | balloon battle | off | 1 | | 85 | passed |
| FECOIN2 | 2 | Coin Runners | off | 1 | | 85 | passed |
| FETEAM2 | 2 | teams, 1 v 1 | off | 1 | | 64 | passed |
| FEBATTLE4 | 4 | balloon battle | off | 2 | | 85 | failed (game bug 1); passes since the fix, in 30 s (Dec 25) |
| FECOIN3 | 3 | Coin Runners | on | 1 | | 67 | passed |
| FETEAM6 | 6 | teams, 3 v 3 | off | 1 | cup twist | 71 | passed |
| FEBATTLE10 | 10 | balloon battle | off | 2 | | 71 | failed (game bug 2); passed twice with the fix |
| FECOIN5 | 5 | Coin Runners | off | 2 | an odd split | 70 | passed |

- **Now covered:** 2 players with battle, Coin Runners and teams; 3-4 with battle and Coin Runners; 5-7 with teams and
  with a twist; CPUs off with 5-7 and 9-11 players; 9-11 with balloon battle; two TVs with 3-4, 5-7 and 9-11 players;
  two TVs with Coin Runners.
- **Game bug 1, FEBATTLE4: 4 players on two TVs with CPUs off are not split.** Log: `not applied: no racer without a
  screen to spectate`, and no `dual display:` line. The split is only set up in `Activate()` (`screens.part.h`), which
  gives up when no CPU is left for an extra screen.
  **Fixed Dec 24** (`w/two-tv-small-split`): 2-4 players are split (doc 91). FETV2, FETV3 and FETV4 race it, FEBATTLE4
  plays the battle.
- **Game bug 2, FEBATTLE10: 9-11 players' own choice of TVs can be ignored.** Log: `dual display: 2 and 10 screens
  chosen, more than 8 on a display: the even split`. The race has 12 screens there, and `SetMenuState()`
  (`menu_front_end.part.h`) books the spare ones on TV 2, so they count towards its 8. From the code: 6 or more of 9
  players on TV 2, 7 of 10, or 8 of 11 give everyone the even split instead. The same players on TV 1 are fine.
  **Fixed Dec 24** (`w/two-tv-fixes`): the spare screens claim no TV. FETV9 (6 of 9 on TV 2) and FETV11 (8 of 11) race it.
- **LEAVERBATTLE10** (141 s, passed twice) is LEAVER10 in balloon battle: someone leaves between cups, the next battle
  starts.
- A twist in battle can't happen (the game turns it off there).
- **2-4 racers in all run to the game's own end.** `MKW_TEST_END_RACE` only works while extra screens are on, so
  FEBATTLE2, FECOIN2, FETEAM2 and FEBATTLE4 play the whole battle or race, at up to 4 times the speed
  (`MKW_TEST_FAST`); that is why the battles take 85 s. A bonus: the real battle clock and last lap are checked, not the test's ending.

The cup twist bug needed three settings at once: twist, CPUs off, few racers. So "CPUs off, few racers" now has a case in
every mode (TWIST2 is the race). These could replace M10, M11, MII12 and one of SHARED3 / SHARED7 (not done).

## 5. Real runs (Dec 24, 2026) and what isn't tested

| Run, on the build of bf9e6b2 | Result | Minutes |
|---|---|---|
| The picked set for bf9e6b2, 21 cases, through `Pre-Playtest-Check.ps1` | 21 of 21 passed | 14.2 (estimate 14.9) |
| `Overnight-Check.ps1 -Only FETAGMAKE,FETAGFIND,B8`, with FETAGFIND by itself after the others | 3 of 3 passed, report written | 2 |

Not tested with the real thing:

- A whole overnight run, its `-Build`, and its second try of a failed case. The failure part of the report is tested on
  made-up results only.
