# 129. Name tags that can be read whole

Built on `w/name-tags` (from `w/small-screen-hud`), Dec 30, 2026. The look is the game's: white name, the racer's coloured
line to the kart, coins and portrait. Only where the tag goes is new.

## What the game does

- **Who gets one:** `RaceBalloons::Update` (USA `807E6D04`) goes through the other racers. One is left out when it is
  behind the camera, too far away, or its kart is outside a share of the screen's width. With no tag free, the nearest win.
- **Where:** `CtrlRaceNameBalloon::UpdatePosition` (USA `807E6A6C`) puts the tag's root on the kart. The name is always up
  and to the right of it, in the layout itself.
- **When it fades:** only when its racer drops out of the list. Fade in and out are 30 frames, 8.5 of 255 each.

Nothing looks at the height, the name's width, the HUD or another tag. That works with one full-width screen. In a
12-player cell a tag is half the cell wide, so it ran off the right side or the top, under the item frame, and over the
other tag.

## What ours does

Who gets a tag, its size at each player count, its root on the kart and the game's own fade stay. The rule is
`name_tag_fit.h`, which knows nothing of the game; `name_tags.part.h` gives it the tags and the HUD and moves the panes.
The game's own spot is a tag's home, and it stays there whenever that is clear. Otherwise, in order:

1. **Inside.** It slides left, right, up or down until name, coins and portrait are inside the HUD's own margin (0.24 of the place number's
   height, 23 px at 12 players on one 1080p TV) on all four sides, in line with the item frame and the coins.
2. **Clear of the HUD.** Item frame (while it shows), place, lap, coins, "+1", timer, minimap; in battle and with the
   original HUD, that HUD's own numbers and item window.
3. **Clear of nearer tags.** The nearer kart's tag goes first. Two karts at about the same distance don't take turns.
4. **Smaller.** 90%, then 80%, only when there is no clear spot at full size.
5. **Faded out.** When there is no spot at 80% either, or the kart itself is off the screen.

Of the clear spots it takes the nearest one, with a price on covering the player's own kart and the road ahead more than
home would, and on a line that crosses another name. Never on the kart it names, and never under it.

**Steady.** A tag keeps its spot until that is no longer clear, goes home once home has been clear for half a second, and
eases over in a few frames. Pushed against something, it stays where it is on the screen and the line follows the kart.

**The line.** The level part moves with the name. The slanted part is a pane of its own (`tag_line`, a copy of the line's
picture made when the page is built), from the kart to the level part, at the game's slant where that fits. A tag at home
is drawn exactly as before, with that pane hidden. The level part ends at the margin instead of running on to the edge.

**Portraits with a cut side.** Bowser's, Donkey Kong's and Funky Kong's pictures stop in a straight line at the shoulder. The
last 12 of their 64 texels fade out, on tags only (`Soften`): the portrait ends sooner and a pane with the rest of the same
picture goes to clear. Dry Bowser's picture has the same cut and is left as it is.

**The first frame.** The game's fade moves on while the tag draws, so a tag that had just come up drew once, at 9 of 255,
where its last racer's had been, off the screen even. It starts one frame later now, in its place.

**When.** Just before the first tag of a screen draws, once per race frame. It only writes panes; the race doesn't see it.

A name's width is where the game put its letters, not its text box: names are at the right of a box most are shorter than.

## Counts

Luigi Circuit, CPUs driving, the same race with the old placing and ours. Share of the frames in which a tag showed:

| | cut off | on the HUD | on another tag |
|---|---|---|---|
| 12 players, one TV (30 s) | 85% -> 0 | 16% -> 0.5% | 22% -> 0.9% |
| 8 players (30 s) | 78% -> 0 | 12% -> 0.4% | 15% -> 0.5% |
| 4 players (100 s) | 26% -> 0 | 3.9% -> 0.1% | 0 -> 0 |
| 1 player (20 s) | 8.8% -> 0 | 2.9% -> 0.2% | 9.7% -> 0.5% |
| balloon battle, 12 players (30 s) | 84% -> 0 | 10% -> 1.4% | 5.3% -> 1.2% |

These are from before the HUD's margin. With it, the same races, and what the wider margin costs (30 s; 4 players 100 s):

| | tags that can be read | smaller | no room | past the margin, every frame drawn |
|---|---|---|---|---|
| 12 players, one TV | 16297 -> 13824 | 5020 -> 5031 | 3268 -> 5827 | 0 of 18514 |
| 12 players, two TVs | 17228 now | 3336 now | 1877 now | 0 of 21868 |
| 8 players | 7520 -> 7437 | 659 -> 1049 | 279 -> 340 | 0 of 10030 |
| 4 players | 11775 -> 11775 | 0 -> 0 | 112 -> 112 | 0 of 13461 |
| balloon battle, 12 players (its HUD changed too) | 6184 -> 5221 | 1171 -> 1019 | 1665 -> 2586 | 0 of 9545 |

What is left is a tag passing something for a few frames on its way to a new spot, or fading out over it. At 12 players a tag
changes its spot about every 2.7 s on each screen, and 0.031 ms a frame goes to all of it with the counting on (0.015 with
the old placing). No player count needed the portrait dropped.

## Known

- The minimap counts as its picture's square less a tenth all round. On a narrow course a tag can move or fade beside it
  without touching the track.
- Two tags that change places cross for a few frames.

## Switches

- `MKW_NAME_TAG_FIT=0`: the game's own placing.
- `MKW_TEST_NAME_TAG_COUNT=1`: every 10 seconds of the race, how many tags were past the margin (also from what was really drawn, on
  every frame however faint, with the first few named), on the HUD or on each other, how
  many had no room, how often one changed its spot, and the time it took. Works with the old placing too.

The rule's unit test is `runtime/tests/name_tag_fit_tests.cpp`.
