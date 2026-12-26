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

- **The tint is a sun glare, not a course colour.** Nearly every course has the same white one; the game fades it in per
  screen when that camera looks at the sun. In 32 courses at 4 players (16:9 and 4:3, two pictures each) it never differed.
- **Follow-up, not closed by #508:** the course camera in an empty cell gets neither overlay at 5, 7, 10 and 11 players, nor
  on TV 2 with 6+3. The game's own 3-player course camera does darken.

**Other effects across a whole screen** (looked at, not measured; #508 touches none of them; nothing fixed here):

| Effect | Forced with | Fills each player's screen? |
|---|---|---|
| Fall wipe (black, after falling off) | `MKW_EXP_WIPE_FRAME=0.6` | 16:9 on one TV: yes (1, 2, 4, 5, 12). **4:3: no,** strips at top and bottom (1, 2, 4, 12). **21:9 and 32:9: no,** the sides stay open (1, 2, 4, 8, 12). **Two TVs: about half of each screen stays open at 4+1, 6+3 and 6+6;** 2+2 is right. The same on main at 4:3 with 4, 21:9 with 2 and all four two-TV splits |
| Blooper ink | `MKW_EXP_ITEM=blooper:1` | Splashes, not a full cover. At 21:9 and 32:9 with 2 players they stay in the middle 16:9 part; at 12 they spread over the cell |
| POW block | `MKW_EXP_POW_FRAME=700` | Not a full-screen effect; the block shows in the middle of the screens that get it |
| Credits bars | not run | They draw through the same setup as the tint, which #508 covers |

The fall wipe on two TVs is the one that matters at an event.

### The shader cache

- **An existing cache keeps working.** Main's cache given to this branch: shaders ready in under 1 s, nothing rebuilt.
- **A damaged one is rebuilt,** but it takes two slow starts here (main: one), then it is normal. That is how upstream's
  repair works; a plain cold start needs only one.

## Loading times

@LOAD@

## The voice code

`snd_voice_native.cpp` replaced one sound function of the game (`Voice::ResetDelta`). Is the sound the same without it?

- Recording a race and comparing samples can't answer that: the sound engine reads real time, so two recordings of the
  same version already differ.
- Instead both versions ran from the same state inside one race, and what they left behind was compared, at 8 and at 12
  players with lightning. Every field they write: 800,000 calls each, 0 mismatches. All 88 MB of game memory, every
  3001st call: 260 comparisons each, **0 bytes different** (apart from the dead stack and the saved return address).

@VOICE@

## Three pieces of ded04df

Behind switches first: `AURORA_I8_DIRECT` (I8 textures detiled straight into staging), `AURORA_UPLOAD_DELTAS` (an op lists
only new uploads, and an op with nothing to draw still copies its own), `AURORA_SHORT_IMMEDIATES` (only the draw constant
that moved). All three on against main: 0 pixels different at 2, 4, 8, 12, 2+2 and 6+6, four pictures each.

@PIECES@

## Checks

@CHECKS@
