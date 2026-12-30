# 129. Name tags that can be read whole

Built on `w/name-tags`, then `w/battle-look`, Dec 30, 2026 (round 3). The look is the game's: white name, the racer's
coloured line to the kart, coins and portrait. The placing follows the game's too: a tag is one rigid picture on its kart.

## What the game does

- **One rigid picture.** Name, portrait and line sit at fixed offsets from `chara_name_null`, which rides on the kart. The
  line never bends, stretches or turns. The tag is always up and to the right.
- **Size** by the number of screens (`InitSelf`, USA `807E58A0`): 1.0 / 0.9 / 0.7 for 1 / 2 / 3-4.
- **How many:** 3 with one player; 4 in all in multiplayer, dealt out over the screens (2 each at 2 players, 1 at 4).
- **Who gets one:** `RaceBalloons::Update` (USA `807E6D04`). The nearest racers win, and a tag keeps its racer until that
  one is behind the camera, more than 7500 away or off the sides. Fades are 30 frames.
- **Where:** `CtrlRaceNameBalloon::UpdatePosition` (USA `807E6A6C`) puts the tag's root on the kart. Nothing looks at the
  height, the name's width, the HUD or another tag. In a 12-player cell nearly every tag ran off the right side or the top.

## What ours does (5 or more players)

With 1-4 players the tags are the game's own in every way, with either race HUD (the user's choice, Dec 30, 2026).

The rule is `name_tag_fit.h`, which knows nothing of the game; `name_tags.part.h` gives it the tags and the HUD and sets the
panes. Two earlier rounds slid the tag along its cell on a line that bent after it. That looked unnatural and is gone.

1. **Rigid.** The foot is on the kart every frame and the whole tag moves with it. No sliding, bending or shrinking.
2. **Two shapes:** the game's (up and to the right) and its exact mirror. Only the line's picture is flipped; name, coins
   and portrait read the same way. The line's dark edge is on its underside, so it is there on both.
3. **The side** is chosen when the tag comes up: the game's if that fits, else the mirror. It keeps it while it fits. When it
   no longer does, the tag fades out and comes up on the other side; it never swings across.
4. **To fit** is to be inside the margin, clear of the HUD (item frame while it shows, place, lap, coins, "+1", timer,
   minimap; in battle and with the original HUD, that HUD's own) and clear of a nearer kart's tag. The margin is the HUD's
   own at the sides and the bottom and a quarter of that at the top.
5. **Neither side fits:** it fades out, and comes back once it has fitted for a while.
6. **One tag a screen,** kept until it drops out.

| Hold times (60ths of a second) | |
|---|---|
| fades out / in | 8 / 15 |
| to stay, it has to fit now and where it will be in | 8 |
| to come up, the same with 2% of the screen's width to spare | 40 |
| and to have fitted for: first time / after a fade / after a stay shorter than 90 | 6 / 30 / 90 |

Longer or shorter times made little difference to how often a tag goes: most go because their kart left the band where a
tag fits.

**The flatter tag (cells in more than two columns).** The game's shape doesn't fit between a kart and the top of a 12-player
cell: one was shown 1.5% of the time. So the slanted part is 12 units lower at the same slope, the portrait is 29 units
instead of 40, standing on the line, and the names all start at the bend, with the level part ending where the content does.
The line is three panes there: `line` (the foot), `tag_bend`, `tag_level`. Its size is 0.55 (0.65 at 3x2 cells). Letters of
0.60 and 0.65 showed for less of the time. 2x2 cells on two TVs have the game's size, slant and portrait.

**Portraits with a cut side.** Bowser's, Dry Bowser's, Donkey Kong's and Funky Kong's pictures stop in a straight line at the
shoulder. The last 12 of their 64 texels fade out, on tags only (`Soften`).

**The first frame.** The game's fade moves on while the tag draws, so a tag that had just come up drew once, faintly, where its
last racer's had been. It starts one frame later, in its place.

**When.** Just before the first tag of a screen draws, once per race frame. It only writes panes; the race doesn't see it.

## Counts

(The 1- and 4-player rows are from before 1-4 players went back to the game's own tags: they now have the "game" figures.)

The same races three ways: the game's placing, round 2 (the tag that slid along its cell), and now. Luigi Circuit and a
balloon battle, CPUs driving, 30 s (4 players 100 s). "Shown" is the share of the frames in which a screen had a kart to
name and showed a tag. "Gone" and "turned" are per screen per minute; "turned" is the same kart's tag back on the other side.

| | shown: game / round 2 / now | gone: game / round 2 / now | turned now | shown for, now (average) | drawn past the margin: game / now |
|---|---|---|---|---|---|
| 12 players, one TV | 98% / 87% / 43% | 34 / 28 / 11 | 1.7 | 1.6 s | 95% / 0 of 7097 |
| 8 players, one TV | 94% / 87% / 47% | 30 / 23 / 11 | 0.8 | 1.2 s | 67% / 0 of 4974 |
| 4 players | 94% / 92% / 66% | 16 / 15 / 12 | 3.1 | 1.7 s | 29% / 0 of 9784 |
| 1 player | 99% / 99% / 81% | 50 / 48 / 42 | 16 | 1.2 s | 9% / 0 of 1888 |
| balloon battle, 12 players | 96% / 59% / 24% | 78 / 27 / 6 | 0.2 | 0.8 s | 95% / 0 of 4124 |

One player has up to three tags on the screen, so its "gone" and "turned" are for three. A few tags show for only some frames,
when their kart is hit or goes behind the camera. It takes 0.005 (1 player) to 0.03 ms (12) a frame with the counting on.

Size of the flat tag, the recorded positions of those races, with the first try at the hold times (12 / 8 / battle 12):

| 0.65 | 0.60 | 0.55 | 0.50 |
|---|---|---|---|
| 40 / 40 / 23% | 48 / 45 / 26% | 53 / 52 / 28% | 57 / 56 / 30% |

## Known

- A kart in the middle of a narrow cell, or high up in it, has no tag: neither side has room.
- The minimap counts as its picture's square less a tenth all round.

## Switches

- `MKW_NAME_TAG_FIT=0`: the game's own placing.
- `MKW_TEST_NAME_TAG_COUNT=1`: every 10 seconds of the race: how much of the time each screen with a kart to name showed a tag, how
  often tags went or changed sides, how long they stayed, why there was none, what was past the margin (from what was really
  drawn, every frame however faint), and the time it took. Works with the game's placing too.

The rule's unit test is `runtime/tests/name_tag_fit_tests.cpp`.
