# 122. Toadette's braids flickering onto other screens

Found and fixed Dec 26, 2026 on `w/flicker-12`, cut from main. No aurora change.

## What it looked like

With 6 or more screens and a Toadette in the race, her braids were drawn on another racer for one frame at a time. In the
12-player test race (Toadette is racer 8) they showed on screen 3, placed as screen 8's camera sees them. On main that was
about 1% of the frames between race steps 150 and 330, in 12 of 20 runs. It was first noticed as "112 different pixels at
step 300", but the step only came from when the test takes its pictures.

## Cause

It is backlog B9 (Dec 6, a driver's body drawn on another screen) for one model that fix missed.

- A model keeps its view matrices in a ring, one slot per screen drawn. The drawing thread reads a slot later than the game
  writes it.
- `ModelDirector::CreateScn` makes the ring (screen count + 1) long. `DriverController::Load` runs with the count held at
  4, because the driver's limb setup crashes above 4, so everything made in there gets 5 slots.
- The B9 fix regrew the rings of the driver's two models afterwards. Toadette's hair (`ToadetteHair`) is a model of its
  own and kept 5: with 12 screens, screen 8 wrote over screen 3's slot. Whenever drawing ran late enough, screen 3 got
  screen 8's view.

The game's own view check already logged it: "view ring wraps in a frame ... racer 8's clip, ring of 5 views", in all 94 of
the test runs on main and U6, and for no other model.

## Fix

`CreateScn` reads the screen count for the ring and nothing else. While a driver loads it now gets the race's real count
(`ModelDirector_CreateScn_8055bf10` in `stale_view.part.h`), so every model made there has the right ring from the start.
The regrowing step is gone: no second allocation, and nothing copied. With 4 screens or fewer the count is never held down,
so nothing changes there, memory included. `MKW_EIGHT_VIEW_DRIVER_RINGS=0` still gives the old 5.

The log has one new line per race: `view rings of all models: 0 of 1422 hold fewer views than 12 screens`, naming the
first few if there are any.

## Checked

| 12 players, steps 150-330 | Runs | Frames | Bad frames |
|---|---|---|---|
| main | 20 | 3,620 | 36 |
| main, geometry cache off (drawing runs later) | 10 | 1,800 | 72 |
| U6 | 8 | 1,407 | 16 |
| U6, geometry cache off | 8 | 1,440 | 572 |
| U6, geometry cache off, overlap off | 8 | 1,440 | 90 |
| **fixed, geometry cache off** | 10 | 1,779 | **0** |
| **fixed + U6 + doc 121, geometry cache off** | 8 | 1,448 | **0** |
| **fixed + U6 + doc 121** | 8 | 1,444 | **0** |
| **fixed, 60 fps interpolated, steps 290-310** | 40 | 440 | **0** |

About half of main's runs also had one repeatable other picture around steps 188-205. That was the same fault; it is gone too.

- **Every character:** a race with three players on each of the 24 cards, and one with six Miis: no small rings, no
  overflows. Extra driver models load for some characters, and all get 13 slots. None was left out.
- **Later races and late joiners:** `LATEJOIN8` and `LATEJOIN12` pass; each race of the night has the right rings.
- **Pictures against main:** 0 pixels different at 1 player (two courses, `CM1-DK` and `CM1-LUIGI`), 2, 4 and 12.
- **At 8 players the race is the same but not every pixel is.** Loose effects (sparks, item-box shards) fall differently,
  the same way in every run. Some of the game's random effects depend on where things lie in memory, and the hair's rings
  now take more of it. Shown two ways: with `MKW_EIGHT_VIEW_DRIVER_RINGS=0` on both builds every picture is identical, and
  main with that switch differs from plain main too. The race itself matches: `MKW_RACE_STATE_TRACE` gives the same 946
  states for all 12 racers on main and the fix.
- **Game checks:** M8, M12, B8 and C12 pass.

**With U6:** its frame overlap makes drawing run later, so it needs this fix. Merge this before U6 or with it. The two were joined on a local
trial branch (`w/trial-flicker-u6`): only the doc index conflicts, and the hook table must be regenerated afterwards (its
count line). M8, M12, B8, C12 and LATEJOIN12 pass there.

**A trap found on the way:** the front-end test race never has fewer than 2 players, so `MKW_FRONT_END_PLAYERS=1` compares
2-player pictures. Use a `CM1-` case for one player. (Those cases then report "race never ended" on main as well; their
pictures are fine.)

Not tested: real controllers, two real TVs, a battle with Toadette in the hunt itself.
