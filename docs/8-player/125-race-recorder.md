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
1. `MKWRPLY1`, then **one byte: the keep mark**. 1 means no clean-up may delete the file. It is set in place.
2. **A JSON header, not packed**, so a list or a clean-up reads the first few KB and nothing else: date, race log's name,
   mode, course, twist, length in steps, number of players, and per racer the player number, name tag and its id, character,
   vehicle, team, place and time; also format, **race version**, build, region, the mods' names, switches in effect.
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
