# 125. The race recorder

Every finished race is kept in a small file beside its race log (doc 114), so it can be watched again once there is a
viewer. **There is no viewer yet**; the files are being collected for it. Playback itself is proven in doc 29.

**State, Dec 27, 2026: merged (840c7778).** No measurable cost at 12 screens: 0.03 ms a frame over three pairs. Still open: real controllers (section 5).

## 1. What you get
- `<user data>/Stats/races/<YYYY-MM>/<time>_<mode>_<course>.mkwrace`, the same name as the race's `.jsonl`.
- VS, team VS, cups and battles. Not time trials. Not a race that was left before its results.
- On by default. `MKW_RACE_REPLAYS=0` turns it off; so does `MKW_RACE_STATS=0`, as the file belongs to a race log.

## 2. Rules it keeps
- It only watches. Nothing in it writes to the game.
- No file work and no memory allocation from GO to the finish. One 8 MB buffer is taken as the race loads (the pages it
  never reaches cost nothing); at the finish it goes to the race log's writer thread.
- Anything that goes wrong drops the recording and leaves the race and its log alone: no memory, over 8 MB, less than
  256 MB free on the disk, a write that fails, a race left early. The log says so in one `[race-recorder]` line.
- The file is written as `.tmp` and renamed: whole or absent.

## 3. The file (`runtime/include/race_file.h`, format 1)
1. `MKWRPLY1`, then **one byte: the keep mark**. 1 means no clean-up may delete the file. It is set in place.
2. **A JSON header, not packed**, so a list or a clean-up reads the first few KB and nothing else: date, race log's name,
   mode, course, twist, length in steps, number of players, and per racer the player number, name tag and its id, character,
   vehicle, team, place and time; also format, **race version**, build (a playtest build: when its program file was written), region,
   the mods' names, switches in effect.
3. The race, packed: steps, solo testing, the race scenario (racers, karts, teams, course, rules, the race's own two
   seeds) and everything below, with a checksum.

One file per race, and nothing else points to it: it can be deleted alone, and the race log never needs it. A size limit
for all replays (oldest unkept ones first) can be added later from the headers. Not built.

**Small.** Only changes are kept, each kind of data together (`ToColumns`), then zstd level 19, which aurora's shader cache
already links, on the writer thread. An input state has the stick as raw steps and again as floats, and the trick button
twice; in 597,152 recorded states from five races the second copy always followed from the first. So the copy is taken out and
put back by the same sum; one that doesn't follow is kept, so nothing can be lost. The two button fields are both kept: seven of
32 raw values went with two different results. Before a file is saved it is read back and compared.

A Python model of this layout on doc 29's recordings (Dec 27; without the header and state hashes, 0.4-0.8 KB):

| Recording | Raw | xz on raw | This layout, zstd 19 |
|---|---|---|---|
| sv-01, 3 players + 9 CPUs | 1095 KB | 31 KB (fs-01) | 4.3 KB |
| sv-05, 3 players + 9 CPUs | 1743 KB | 35 KB (fs-05) | 6.3 KB |
| gv12, 12 players, long race | 6059 KB | 138 KB | 15.2 KB |
| w-summit, 12 players | 5166 KB | | 20.0 KB |

xz on the same columns would save another 4-7%. Scripted sticks move less than people's, so real races will be larger.

What is in the race itself is only what comes from outside the simulation, and only when it changes:

| Record | Why the race needs it |
|---|---|
| seeds | the generators the game seeds from the clock |
| humans, inputs | who a controller drives, and their 20 input bytes |
| input before | after a pause, what the controllers had the update before |
| CPU holders' inputs at the start | a player who finishes is handed to the CPU, and for one step their kart reads what that CPU holder still had **from the race before**. Empty in the first race after the game starts, so only a cup shows it |
| second generator | drawing takes numbers from it, and Coin Runners uses it |
| far | on one screen a CPU's item leaves by whether a camera is near |
| coins | Coin Runners moves a coin group only while no screen shows it |
| end | the step the race was let go, which depends on who had a screen |
| hash | 16 bits of the race's state once a second, so a playback can say where it drifted |

**Steps, not frames.** The file counts race steps. While the game is paused no step runs, so a pause takes no room and
doesn't shift anything.

**The race version** (`race_file::kRaceVersion`, 1) goes up only when a change makes the same inputs drive another race:
karts, items, CPUs, the number of random draws. Not for menus, HUD, graphics or speed.

Not in the file: a hash of the course and kart files. A mod that changes them shows only by its folder's name, and in
the state hashes when it plays differently.

## 4. Where it is
- `race_recorder.cpp` / `.h`: the recorder. `race_file.h`: the format, with its reader; `tests/race_file_tests.cpp`.
- `race_determinism.cpp`: what feeds it. Five hooks that were there, and three new ones that only read:
  `RaceScene_Step` (80554AD4), `DriverController_Near` (807CB198), `CoinMgr_Update` (80881994).
- `race_stats.cpp`: takes the recording at the race's end and writes it after the log.
- `w/race-recorder-play` joins it with doc 29's playback, for the tests only.

## 5. Tests (Dec 27, scripted pads, ordinary clock seeds; `Launcher\Test-RaceReplay.ps1 -Recorder` on `w/race-recorder-play`)
"Exact" is every tick to the last finish, the stats log's events and every state check. All were recorded with a screen per
player (at least 4).

| Check | Result |
|---|---|
| The file format's own tests | pass |
| 12 humans, DK Summit, played on 1 and 8 screens | exact (16,001 ticks; a 30 KB file) |
| 3 players + 9 CPUs, Luigi Circuit, on 1 screen | exact (13,303 ticks; 6.6 KB) * |
| Coin Runners, 12 players, on 1 screen | exact (11,205 ticks; 13 KB) |
| **Four races in a row**, 5 players + 7 CPUs, each from its own file, on 1 screen | first run: races 2-4 parted as the first player finished (the CPU holders' left-over inputs). With those in the file: all four exact, one of them 123,288 ticks (33 KB) |
| The recorder branch built alone, a race of 12 CPU-driven karts, its file played on the build with playback | saved (2.3 KB); exact on 1 and 4 screens. Its scripted races need switches only the playback branch has |
| Four races in a row with 12 humans | not finished: a scripted driver got stuck in race 2 and the time ran out |
| A race with a pause in it, 6 players + 6 CPUs, on 1 screen | exact (13,355 ticks) |
| Quit from the pause menu, 5 races in a row | each recording dropped, no file, the next race starts |
| No memory, over the limit, disk nearly full, a failed write (all by `MKW_TEST_RACE_REPLAY_FAIL`) | no race file, the race log is there, the game goes on |
| What it costs while racing | 0.5-0.9 us a step on average by its own clock; the longest single step 107 us, most races under 15 us |
| Recorder on against off, 12 players, step time | **not run** (needs a quiet PC) |
| A disk that is really full | not run, only simulated |
| Real controllers; joining and leaving between races; Team VS; Grand Prix | not run |

\* On the build before the CPU holders' inputs were added. The other rows were run or run again with them in, or don't depend on them.

**Known gap:** DK Summit's Shy Guys (doc 29): a one-screen race there after a split-screen one in the same run has 10 of
them, and the file doesn't say so. Our own menus always make at least 2 screens, so a normal race can't get there.
