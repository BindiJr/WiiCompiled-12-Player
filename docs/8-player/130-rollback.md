# 130. Rollback: from "in theory" to a working step back

Dec 31, 2026, branch `w/rollback-proof`. User: "get rollback from theoretically possible to actually possible". For
online play each PC guesses what the others pressed, and when a guess was wrong goes back a few steps and runs them
again before the next picture. This is about that part, on one PC. There is no networking here.

## 1. Where it stands

| What rollback needs | State |
| --- | --- |
| The same inputs give the same race | yes, on one PC (doc 29) |
| Go back a few steps and run them again, exactly | **yes**: section 3 |
| Fast enough to fit in a frame | **yes on this PC**: 7 steps back in 3.6 ms of a 16.7 ms frame (section 4) |
| Nothing left over from a wrong guess | the race: yes. Sounds, effects, the race's statistics: not handled (section 5) |
| Two different PCs get the same race | **never tested** |
| Guessing inputs, sending them, connecting | not started |

## 2. How the test works

`MKW_ROLLBACK_TEST=<steps>[,<every>][,stay][,fast]` (`runtime/src/hle/race_rollback.part.h`), inside a real race, around
`RaceScene_Step` (PAL 80554AD4), which is the whole race: karts, items, course objects, CPU drivers, Lakitu (doc 64).
Every <every> steps it goes back <steps> steps, runs them **with wrong inputs** (everyone lets go), goes back again and
runs them with the right ones. The wrong run has to be noticed, or the comparison would see nothing. With `stay` the
race carries on from the rerun, so anything lost shows up later in the race.

`Launcher\Test-Rollback.ps1 -ExeDir <build> [-Steps 7] [-Every 10] [-Course 0A] [-Mode 0|2|3] [-Fast]` runs the same race
(12 scripted pads that really race, `MKW_TEST_DRIVE`; fixed seeds, `MKW_RACE_SEEDS`) twice, with and without rollbacks,
and compares every tick: places, progress, inputs, positions, random numbers.

## 3. What a save has to hold

- **The game's memory** except low memory and the threads' own structs and stacks (doc 29).
- **The random seed counter** in our own code (`s_seedCount`). It is outside the game's memory.
- **The controllers' state**, given back per step: the input manager without the CPU holders, each player's holder, and
  **players 5-12's controller objects**, which are ours and not in the manager. Without them a held button counts as
  newly pressed after going back. (A real rollback would run the controller update again instead.)

- **Which of players 5-12 have finished** (`g_extraPads[].finished`). Found by a full race: 3 of 1,960 rollbacks came out
  wrong, each with a player crossing the line inside it. Fixed, and the race below ran after the fix.

All with 12 scripted human racers, going back 7 steps, wrong guess first, carrying on from the rerun:

| Race | Rollbacks right | Against the same race without rollbacks |
| --- | --- | --- |
| Mushroom Gorge, 26 s, every 10 steps | 160 of 160 | every kart identical |
| Moonview Highway (traffic), 33 s | 200 of 200 | every kart identical |
| Coin Runners (slow save), 25 s | 40 of 40 | every kart identical |
| Balloon Battle, 25 s | 150 of 150 | every kart identical |
| **Luigi Circuit, whole race with finishes, 12,081 ticks** | **1,150 of 1,150** | every kart, place and finish identical |

Every wrong guess was noticed. Each was the same kind of guess (everyone lets go).

What still differs is outside the race. `80864D50` picks which voice line a character says. `8084CCAC` and `8053D844` are not
draws at all: those generators are long gone and their memory was used again (the values are stick positions and a
pointer). The driver animations' draws from the race's second generator (`RI2`) come up to
4 ticks early or late and then agree again. **RI2 also rolls some item box and object animation values** (doc 65), so this one
could matter some day even though no race parted here.

## 4. Speed

`fast` saves and goes back the way real rollback would. At race start all of the game's memory becomes read-only
(`GuestFlat::TrackWrites`); the first write to each 4 KB page keeps a copy and opens it. After that a save copies only
those pages: about 1,800 (7 MB). 12 racers, 12 screens, the user's PC, nothing else running:

| | median | 95% under | longest |
| --- | --- | --- | --- |
| Saving one step (every step, always) | 0.29 ms | 0.94 | 3.5 |
| Going back | 0.34 ms | 0.40 | 0.46 |
| **All of a 7-step rollback** (back, then each step saved and run) | **3.6 ms** | 4.1 | 4.8 |

Running a step again is about 0.3 ms of that (0.75 at the 95% mark). With a second game beside it, Moonview took 5.2 ms
(9.1 at 95%). Not measured: how much of the frame is left with 1 or 2 screens, or a slower PC.

The tracking sees only the translated game's writes. Our own code writes another way: 3 or 4 pages were missed in the first
5 seconds of a race (mostly system data), and one more later in two of the races. The test finds and adds them; real use needs them added up front.

## 5. Next, in this order

1. **Two PCs.** Record a race here, play it back on another PC, compare. Mark is away until about January. If two PCs
   don't agree, nothing after this works. The Mac (doc 126) would be a harder second case: another processor.
2. **Undone moments:** sounds that already started, effects, and the race's statistics and events, which our own code
   writes down during a step and would write twice. Every value our code keeps between steps needs a look.
3. **The start, the finish and pausing.** The test only goes back between GO and the end of the race.
4. **Input delay first.** Everyone sends inputs and the game waits a few frames: no going back needed, the same
   connection code, and already playable with a good connection. Rollback then goes on top.
5. Guessing (keep pressing what was pressed last), the connection itself, someone dropping out.
