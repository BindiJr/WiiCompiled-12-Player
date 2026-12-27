# 125. The race recorder

Every finished race is kept in a small file beside its race log (doc 114), so it can be watched again once there is a
viewer. **There is no viewer yet**; the files are being collected for it. Playback itself is proven in doc 29.

**State, Dec 27, 2026: written, not built or tested.** Section 5 lists what has to pass first.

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
`MKWRPLY1`, a JSON header, then the race: steps, solo testing, the race scenario (racers, characters, karts, teams, course,
rules, the race's own two seeds), a stream of changes, a checksum.

The header is for people and lists: format, **race version**, build, region, the names of the mods, switches in effect,
the race log's name, mode, course, twist, and each racer's place and time.

The stream has only what comes from outside the simulation, and only when it changes:

| Record | Why the race needs it |
|---|---|
| seeds | the generators the game seeds from the clock |
| humans, inputs | who a controller drives, and their 20 input bytes |
| input before | after a pause, what the controllers had the update before |
| second generator | drawing takes numbers from it, and Coin Runners uses it |
| far | on one screen a CPU's item leaves by whether a camera is near |
| coins | Coin Runners moves a coin group only while no screen shows it |
| end | the step the race was let go, which depends on who had a screen |
| hash | the race's state once a second, so a playback can say where it drifted |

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

## 5. What has to pass
| Check | Result |
|---|---|
| The file format's own tests | not run |
| Recorder on against off, 12 players, step time | not run |
| 12 humans, and players with CPUs: the file plays back exactly | not run |
| Coin Runners on 12 screens plays back exactly | not run |
| A race with a pause in it | not run |
| Four races in a row, each from its own file | not run |
| Quit from the pause menu, again and again | not run |
| No memory, over the limit, disk full, a failed write | not run |
| Real controllers; joining and leaving between races | needs people |
