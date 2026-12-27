# 123. Upstream round U7, and three leftovers from the overlap list

Dec 26, 2026, on `w/upstream-u7` (aurora branch of the same name), cut from main `94fbaad4` / aurora `089cc15`. Upstream
main `d65246d6..d47480c5` (#508, #509) and aurora `7bb50c16..224f70b` (#25), then the undecided rows of doc
[121](121-upstream-overlap.md). One commit per piece, so each can go back alone.

## Upstream round U7

| Upstream | What it does | Here |
|---|---|---|
| aurora 2249dc4, 90b7055 | Shader cache: no full file check at every start, repairs itself in place | taken; `gpu_cache.cpp` is upstream's file now |
| 2224e39c | Palette fix in `gx_texture.cpp`, graphics start-up tries again (Linux) | taken; our start-up log lines and problem report kept |
| b48d2168, f63c7b1d, bb33a47b | Retry details, private paths in the console log | taken; logs still go to our folders |
| c0340d04, b238bb18, 801b8749 | Full-screen overlays (lightning flash, course tint) cover any window shape | taken as one commit, for every player count |

Our move-aside repair (`.damaged` files) now only covers the small `pipeline_cache.db`. The console log says
`%USERPROFILE%` instead of the home folder, and `args=` instead of `argv=`.

### The overlays: no gate needed

They were written for 1 player, so every screen shape was measured. A test build (not kept) forced the course tint on and
struck lightning, and drew both overlays as main does, as #508 does, and not at all. In the fixed race the difference
between "drawn" and "not drawn" is exactly the area an overlay covers.

| Shape | Main | With #508 |
|---|---|---|
| 16:9 at 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12 players | every player's screen covered | the same, 0 pixels different |
| 21:9 at 1, 2, 12; 32:9 at 1, 2, 4, 12 | covered | the same, 0 different |
| Two TVs, 4+1 and 6+3 | covered | the same, 0 different |
| **4:3 at 1, 2, 3, 4, 8, 9, 12** | **a strip of every screen missed** (right side at 2 players, top at 3 and more, top and bottom at 1) | covered |

So nothing at 16:9 changes, for any player count. No spill into a neighbour's screen was seen in the pictures looked at.

- **The forced tint was the lightning's own filter** (`CourseFilterEffect`, one per screen: white, then black). The sun glare
  is a separate one in the course's colour. In 32 courses at 4 players (16:9 and 4:3, two pictures each) nothing differed.
- **The course camera in an empty cell** got neither overlay at 5, 7, 10 and 11 players, nor on two TVs. Fixed here, below.

**Other effects across a whole screen** (looked at, not measured; #508 touches none of them):

| Effect | Forced with | Fills each player's screen? |
|---|---|---|
| Fall wipe (black, after falling off) | `MKW_EXP_WIPE_FRAME=0.6` | Only at 16:9 on one TV and at 2+2. **4:3:** strips at top and bottom stayed open; **21:9 and 32:9:** the sides; **4+1, 6+3 and 6+6:** about half of each screen. Fixed here, below |
| Blooper ink | `MKW_EXP_ITEM=blooper:1` | Splashes, not a full cover. At 21:9 and 32:9 with 2 players they stay in the middle 16:9 part; at 12 they spread over the cell |
| POW block | `MKW_EXP_POW_FRAME=700` | Not a full-screen effect; the block shows in the middle of the screens that get it |
| Credits bars | not run | They draw through the same setup as the tint, which #508 covers |

### The fall wipe fills the faller's screen

The game lays the wipe out for its own 832 x 456 canvas (608 x 456 with the 4:3 setting) and we mapped it from the canvas in
use, which two TVs double, ultrawide widens and 4:3 makes taller. `WipeCanvas` and `DrawWipeMapped` (`wipe.part.h`) map from
the game's own canvas instead, and at 1-4 players on one TV scale the whole layout to the one in use. No new hook, no black
box: the game's own panes, timing and blinds.

Checked with `MKW_EXP_WIPE_FRAME` fully black (0.6) and partway (0.2):

- 0 pixels different from main at 16:9 with 1, 2, 4, 8 and 12 players, during a wipe and (2 to 12) in a normal race.
- Every player's screen covered at 2+1, 3+1, 2+2, 4+1, 6+3 and 6+6; at 4:3 with 1, 2, 4 and 12; at 21:9 with 1, 2, 4, 8 and
  12; at 32:9 with 1 and 2. The place number, minimap and course camera are not covered, as before.
- Real falls (CPU-driven players on Rainbow Road) at 6+3, 4:3 with 12 and 21:9 with 2: only the faller's screen goes black.

### The course camera gets the lightning and the glare

The game already draws both over every screen, the course camera included, with the players' colour and strength. It was
clipped away there: a screen's flat projection starts with a depth range of 0 to 1, and only drawing the screen's HUD layer
(`Section::Draw`, USA 0x805F18B0) widens it to -1000.5 to 1000.5. Our course camera screens draw no HUD.
`GameScreen::CalcDimensions` now gives those screens the same range. No new hook.

- Lightning at 16:9, two pictures before, four during and one after: at 5, 7, 10 and 11 players and at 3+1, 3+2, 4+3 and 6+3
  only the course camera's cell differs from main, and only during the strike. 0 pixels different at 2, 3, 4, 8 and 12.
- The sun glare is a second filter (`FilterEffect`), drawn through the same projection. It didn't come up by itself in four
  courses, so a throwaway build forced it on: at 3 and 5 players it covers the course camera like the players' screens.

### The shader cache

- **An existing cache keeps working.** Main's cache given to this branch: shaders ready in under 1 s, nothing rebuilt.
- **A damaged one is rebuilt, in one slow start.** As it came from upstream, damage in the middle of the file took two: the
  reset ran in the same start, but threw away the shaders already loaded from the old file, and nothing stores those again.
  On `w/cache-repair` (Dec 27) they are copied out first and put into the fresh file. Upstream's reset and locking are unchanged.

| Damage (12 players, real game, shaders ready after) | First start | Next start |
|---|---|---|
| None | 1.8 s | 1.6 s |
| Header overwritten | 31.4 s | 1.5 s |
| Two spots in the middle | 28.8 s (4448 entries kept) | 1.1 s |
| File cut in half | 28.8 s | 1.5 s |
| Middle, without this fix | 26.2 s | **15.4 s** |
| Middle, two games started on the same cache | 25.7 s | 1.1 s |

One gap is upstream's and stays: two games that find the same damage within the same milliseconds can reset the file twice.
The unit tests are in aurora's `gfx_recording_tests` (`GpuCacheTest`), which `Test-Platform.ps1` does not run.

## Loading times

Release builds, Dec 27, time from starting the program (middle value, lowest to highest). "Course load" is the time
from leaving the menu to the race loading, without our own page.

| Start | Starts each | main | this round |
|---|---|---|---|
| Cold (no shader cache), first frame | 3 | 24.0 s (23.6-24.9) | 24.2 s (23.4-24.5) |
| First after an update, first frame | 3 | - | 1.3 s (1.3-1.4) |
| Warm, first frame | 15 | 1.17 s (1.15-1.21) | 1.11 s (1.10-1.18) |
| Warm, course load | 15 | 1.00 s | 1.01 s |

Cold is a tie. A warm start is 0.06 s faster, from the cache no longer being checked in full. The cold set was quiet; all three
warm sets had other programs busy at times, but agree with each other to 0.02 s in the middle value.

## The voice code

`snd_voice_native.cpp` replaced one sound function of the game (`Voice::ResetDelta`). Is the sound the same without it?

- Recording a race and comparing samples can't answer that: the sound engine reads real time, so two recordings of the
  same version already differ.
- Instead both versions ran from the same state inside one race, and what they left behind was compared, at 8 and at 12
  players with lightning. Every field they write: 800,000 calls each, 0 mismatches. All 88 MB of game memory, every
  3001st call: 260 comparisons each, **0 bytes different** (apart from the dead stack and the saved return address).

Timing (Dec 27, quiet PC, lightning on so most voices play, 80 s races, main's build with the switch each way,
milliseconds per frame, mean and lowest to highest race):

| Players | Races each | Our native copy | The game's own code | Difference |
|---|---|---|---|---|
| 12 | 12 | 5.37 (5.29-5.41) | 5.38 (5.34-5.42) | +0.01, inside the noise (0.03) |
| 8 | 4 | 3.55 (3.54-3.56) | 3.55 (3.55-3.56) | +0.01, inside the noise (0.01) |

A tie, so the native copy stays out.

## The whole round against main in a race

Same night and method, no lightning, the three pieces below off:

| Players | Races each | | main | this round | Difference |
|---|---|---|---|---|---|
| 12 | 12 | game thread busy | 5.28 (5.20-5.39) | 5.27 (5.24-5.30) | -0.01, noise (0.04) |
| 12 | 12 | graphics worker busy | 3.77 (3.70-3.85) | 3.91 (3.87-3.96) | **+0.14** (noise 0.03) |
| 8 | 18 | game thread busy | 3.47 (3.41-3.52) | 3.47 (3.44-3.51) | 0.00, noise (0.02) |
| 8 | 18 | graphics worker busy | 2.52 (2.46-2.63) | 2.59 (2.55-2.67) | **+0.07** (noise 0.03) |

Six of the 12-player races each had one touch of the mouse or keyboard during them. The six quiet ones alone give the
same worker difference (3.76 and 3.90, +0.14).

Frame rate the same. The worker's extra time is mostly in its end-of-frame step (+0.09 at 12, +0.05 at 8), and the game
thread waits 0.06 / 0.04 ms longer at the start of a frame. The worker's whole CPU time is almost level
(12 players 3.90 and 3.91, 8 players 2.42 and 2.42), but that includes spinning while it waits for new work, so it does
not tell extra work from waiting.

Looked at and ruled out without a race: the surface format (BGRA8 on both), draw counts, the voice code (worker time the
same with the switch each way), and the trained build profile (the same aurora functions keep their counts on both sides;
only `build_shader_info`, about 20 calls a frame, loses them).

Not the palette fix (`74784878`), the first suspect. One build with the fix and the palette code from before it, six
12-player and six 8-player races each, quiet PC (Dec 27, 6:17-6:57 AM):

| Players | Graphics worker busy, with the fix | without | Difference |
|---|---|---|---|
| 12 | 3.84 | 3.85 | -0.01, noise (0.02) |
| 8 | 2.55 | 2.54 | +0.01, noise (0.01) |

A 12-player race loads fewer than 20,000 palettes, about four a frame at most. The fix stays.

### Where the extra worker time comes from

Two mixed builds split the round. Graphics worker, three quiet races each (Dec 27):

| Players | main | only the new aurora | only the new runtime | both |
|---|---|---|---|---|
| 12 | 3.76 | 3.79 | 3.99 | 3.90 |
| 8 | 2.51 | 2.59 | 2.61 | 2.75 |

At 12 it follows the runtime; at 8 it splits evenly, with errors of 0.02-0.06.

The overlay hooks were next, with a control (main plus one harmless unused function in `gx_texture.cpp`, to see what a
different code layout does). 12 players, three quiet races each; the last row is one program with four settings:

| | Graphics worker busy | Error |
|---|---|---|
| main | 3.79 | 0.01 |
| the control | 3.81 | 0.02 |
| this round, twelve races | 3.91 (four settings: 3.94, 3.89, 3.89, 3.92) | 0.01 |

**Not the overlays.** The four settings (matrix always, only when a filter draws, never, game's setup skipped too) turned out
to be the same thing: counters show the game runs the filter setup only while a filter is switched on. A plain race on the
timing course calls it 0 times at 3, 4 and 12 players, a lightning strike too; the forced sun glare calls it once per screen per
frame, always with something to draw. What is left in every race is one comparison per screen. So there is nothing to optimise: a
check that loaded the matrix only when needed was written (`5dec0d27`) and taken out again (`f2d138be`). The hook is upstream's.
The control moved 0.02, which neither shows nor excludes a layout effect.

Last, timers inside the end-of-frame step (12 players, two quiet races each). Ten of its eleven parts are the same to within a
microsecond or so. The other is the wait for aurora's drawing thread to catch up: 0.49 and 0.41 ms on main, 0.54 and 0.49 here.
So in that step the worker does no extra work, it waits about 0.07 ms longer. Our logs don't time the drawing thread itself.

**Result: about 0.1 ms on the graphics thread at 12 players, cause not found.** The game thread and the frame rate are level,
and the frame has room for it. Not looked at further. If it matters one day, time aurora's drawing thread first.

## Three pieces of ded04df

Each behind its own switch: `AURORA_I8_DIRECT` (I8 textures detiled straight into staging), `AURORA_UPLOAD_DELTAS` (an op
lists only new uploads, and an op with nothing to draw still copies its own), `AURORA_SHORT_IMMEDIATES` (only the draw
constant that moved). All three on against main: 0 pixels different at 2, 4, 8, 12, 2+2 and 6+6, four pictures each.

Quiet 12-player races (three each, six without), milliseconds per frame:

| | Game thread | Graphics worker | Render worker | Warm start, first frame | Verdict |
|---|---|---|---|---|---|
| None of them | 5.26 | 3.91 | 7.12 (6.90-7.32) | 1.11 s | |
| I8 straight into staging | 5.31 | 3.91 | **7.68 (7.51-7.85)** | 1.11 s | off: no gain, and slower on the render worker in every race |
| Only new uploads listed | 5.26 | 3.91 | 7.08 (6.90-7.40) | 1.11 s | **on**: a tie, so theirs |
| Only the constant that moved | 5.28 | 3.91 | 6.89 (6.88-6.91) | not timed | **on**: a tie, so theirs |

Course loads are the same with the first two (1.01 s). `=0` turns the two back off, `AURORA_I8_DIRECT=1` tries the third. Not timed
at 8 players, since 12 shows no difference, nor on a cold start.

## Checks

On the final build (Dec 27, main `f2d138be`, aurora `43c6d72`):

- **Checks:** M8, M12, B8, C12, FE12, FEDEMO, FETV9, LATEJOIN12 and HOPTV8 pass, 9 of 9.
- **Pictures against main:** 0 pixels different at 1, 4 and 12 players and 6+6. Before the two defaults were switched on, also
  at 2, 8 and 2+2, with the three pieces off and with all three on.
- **Tests:** `Test-Platform.ps1` passes (57 platform, 243 graphics; 3 benchmarks are always off), translator 1421 of 1421.

Not tested: the two new defaults timed together (each was a tie alone), a whole race by hand, the credits, a graphics card
that fails to start (upstream's retry), and Linux.
