# 129. Name tags on small screens

Built on `w/name-tags`, then `w/battle-look`, Dec 30, 2026 (round 4). The look is the game's: white name, the racer's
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

With 1-4 players the tags are the game's own, with either race HUD (the user's choice, Dec 30, 2026), but for the letters (below).

The placing is the game's too; a small screen only gets a smaller, flatter tag, and one of them. The rule is
`name_tag_fit.h`, which knows nothing of the game; `name_tags.part.h` gives it the tags and sets the panes.

1. **When.** A tag shows whenever the game shows it, with the game's fades. It may run off the screen, where it is cut at the
   screen's own edge, and it may cross the HUD, which is drawn over it.
2. **One a screen:** the nearest kart's, kept until the game takes it away. The next one fades in at the game's speed. (The game
   is asked for two a screen and one is drawn: at 8 and 12 screens a CPU's tag isn't, so it may be the second.)
3. **The side.** Up and to the right, as in the game. It is mirrored only when it comes up with more than half its name past
   the right edge, and only if the mirror shows more of the name. It keeps its side until it is gone.
4. **The mirror** is exact. Only the line's picture is flipped; name, coins and portrait read the same way. The line's dark edge
   is on its underside, so it is there on both.

Three earlier rounds kept every tag whole, inside a margin and clear of the HUD: by sliding it on a line that bent, then by
hiding it where it didn't fit. The bending looked unnatural and the hiding cost more than half the names. A name cut by the
edge is no problem (the user, Dec 30, 2026).

**The flatter tag (cells in more than two columns).** The game's shape doesn't fit between a kart and the top of a 12-player
cell. So the slanted part is 12 units lower at the same slope, the portrait is 29 units instead of 40, standing on the line,
and the names all start at the bend, with the level part ending where the content does. The line is three panes there: `line`
(the foot), `tag_bend`, `tag_level`. Its size is 0.55 (0.65 at 3x2 cells). 2x2 cells on two TVs have the game's size, slant
and portrait.

**Portraits with a cut side.** Bowser's, Dry Bowser's, Donkey Kong's and Funky Kong's pictures stop in a straight line at the
shoulder. The last 12 of their 64 texels fade out, on tags only (`Soften`).

**The first frame.** The game's fade moves on while the tag draws, so a tag that had just come up drew once, faintly, where its
last racer's had been. It starts one frame later, in its place.

**When.** Just before the first tag of a screen draws, once per race frame. It only writes panes; the race doesn't see it.

## Counts

The same races three ways: the game's tags (two a screen), round 3 (hidden where it didn't fit), and now.
Luigi Circuit and a balloon battle, CPUs driving, 30 s, one TV. "Shown" is the share of the frames in which a screen had a kart
to name and showed a tag. "Cut" is the share of the tags shown that had more than half the name off the screen.

| | shown: game / round 3 / now | cut: game / round 3 / now | mirrored now | gone a screen a minute, now |
|---|---|---|---|---|
| 12 players | 98% / 43% / 94% | 37% / 0 / 23% | 12% | 15 |
| 8 players | 94% / 47% / 91% | 46% / 0 / 34% | 21% | 18 |
| balloon battle, 12 players | 96% / 24% / 88% | 71% / 0 / 62% | 7% | 35 |

"Cut" counts karts that are off the screen altogether too (the game's tags follow them there); in a battle that is many of them.

It takes 0.01 ms a frame.

## The names' letters (every player count, with the new race HUD)

The game's text font has capitals 27 dots tall, stretched at one player and shrunk by half at twelve. The names are drawn from
our own typeface instead (`hud_typeface.h`, the same letters as the places' "th"), on a sheet made for the window's size as
the tags are built: 2-5 ms and 0.4-1.3 MB at 1080 lines. `name_letters.part.h` points each letter of a name at it; nothing else in the
game uses the sheet. Where each letter stands, its outline, colour, squeezing and fades are the game's. Measured on the
game's own cells: capitals 26.5 dots, 0.5 dot heavier on each side than the typeface, a 3 dot outline, and g, j, p, q and y
squeezed so their tails stay clear of the line. The 61 accented letters of Western Europe are on a second sheet, found by the
font's own map; accented capitals are squeezed to fit over the line as the game's are. Japanese and the button and coin
signs stay the game's. Accents can come from a Mii's name only: the port always plays in English, and a tag's keyboard has none.

## Switches

- `MKW_NAME_LETTERS=0`: the names in the game's letters.

- `MKW_NAME_TAG_FIT=0`: the game's own tags at every player count.
- `MKW_TEST_NAME_TAG_COUNT=1`: a log line every 10 seconds of the race with the counts above. Works with the game's tags too.

The rule's unit test is `runtime/tests/name_tag_fit_tests.cpp`.
