# 113. Our front end at any window shape: research, a rule, mockups

Dec 22, 2026. Backlog row 4y, branch `w/fe-any-shape`. **Built** (last section): the user picked version B without the big course preview.
Pictures: `D:\mariokart_8_player\menu-res-fixes-out\shapes2\mock\sheet-1..4` (game art, not committed).

## Answer

- **At 32:9, use more of the width as more people play, but only for each player's own panel.** What everyone reads
  stays in the middle half of the screen. Nothing to read goes past 3140 of the 3840 units (18% of the width left as
  backdrop, 9% a side).
- **Recommended: version B.** Its panels lie down (model left, words right), so the extra width makes the models
  bigger. Just widening the upright panels did not: their height is the limit.
- 4:3 and 21:9 get their own arrangements. No black bars, nothing stretched, 16:9 unchanged.

Units: the page is 1080 dp tall and as wide as the window: 1440 (4:3), 1920 (16:9), 2520 (21:9), 3840 (32:9).

## The rule

| Shape | What everyone reads | A player's own panel | Beyond |
|---|---|---|---|
| 4:3 (1440) | full width: roster in 2 rows of 13 on top; courses a cup a row | under it: 6 x 2 panels; votes in 3 columns | - |
| 16:9 (1920) | as today | as today | - |
| 21:9 (2520) | roster in the middle 832; courses left 1800, preview and votes right | 3 x 2 upright panels each side | - |
| 32:9 (3840), B | within the middle 1920 | out to 2520 with 4 players, 3140 with 12 | backdrop and bands only |

- Everyone reads: roster, courses, preview, votes in, timer. One player reads: their panel. In B a player's vote sits
  in their own panel; in A and at 21:9 the votes are a list everyone reads.
- For 5-11 players at 32:9 the width should step between 2520 and 3140. Those layouts are not drawn.
- 4:3 Courses has no large preview: 32 readable tiles and 12 votes take the room.
- 16:10 is not drawn. Its page is 1728 wide, so it would be the 16:9 layout tightened.
- Text: capitals at least 16 dp at 4:3 and 19 dp elsewhere. Long course names go on two lines: on one line at a
  shared size, "N64 DK's Jungle Parkway" pushed every name down to 12 dp.

### Why those limits (our arithmetic, inferred)

A 49" 32:9 screen, taken as flat and 120 cm wide:

| Page width | Angle each side at a desk (70 cm) | From 2 m |
|---|---|---|
| 1200 | 15° | 5° |
| 1920 | 23° | 9° |
| 2520 (= a 21:9 page) | 29° | 11° |
| 3140 | 35° | 14° |
| 3840 | 41° | 17° |

- One person at a desk: 3140 dp is where Dell's 35° eye-movement maximum falls. It is the outer limit, not comfort.
- A group standing back: the whole screen is within 17°, so reach is not the problem, size is. That is the case for
  bigger panels with many players, and for holding in with few.
- A curved screen brings the edges nearer to face-on, so these figures lean cautious.

## What the mockups gain

Mario's kart, width in dp at 12 players: about 72 at 16:9 today, 128 at 4:3, 226 at 21:9 and in A, 277 in B.
At 4 players and 32:9: 226 in A, 356 in B.

B's costs: two panel shapes to build (upright and lying down), and at a desk the outer players' panels need a head
turn. Its Courses panels are narrower than its Characters panels, so they keep their order and side, not their exact
place.

## Research

"Read" = the page itself was read. "Excerpt" = only a search result's text was seen. Forum posts are single opinions.

**Viewing angle and distance**
- [Dell](https://www.dell.com/support/contents/en-bb/videos/videoplayer/dell-monitor-ergonomics-recommendations/6310069848112)
  (read): eyes best within 15° of centre, at most 35°; head turning best within 45°, at most 60° (dual monitors);
  larger text toward the edges.
- [Waterloo CRE-MSD talk](https://uwaterloo.ca/centre-of-research-expertise-for-the-prevention-of-musculoskeletal-disorders/sites/default/files/uploads/documents/20230221_cremsdtalk_public.pdf)
  (read; unpublished, 20 people): neck rotation range grew from 21.9° (24") to 32.7° (34" ultrawide) and 36.5° (40");
  57% preferred the 34", 29% the 40", with some calling the 40" too wide. It did not test 49".
- [Microsoft, designing for TV](https://learn.microsoft.com/en-us/windows/apps/design/devices/designing-for-tv) (read):
  about 10 ft away; essentials 5% in from the edges.
- [Xbox guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) (read):
  text at least 26 px on a 1080p console screen, 18 px on PC.

**Games at 21:9 and 32:9**
- Players ask for the middle: [Monster Hunter Wilds](https://steamcommunity.com/app/2246340/discussions/0/597392317408672369)
  (read) has complaints of looking left and right at 32:9, and a mod holding the UI to 16:9;
  [Horizon Forbidden West](https://steamcommunity.com/app/2420110/discussions/0/4292566446028627136) (read) is praised
  for a HUD near the centre at 32:9.
- Common practice, from an unofficial list (read): [Baldur's Gate 3](https://ultrawidecheck.com/games/baldurs-gate-3)
  centres its HUD and fills its menus; [Visage](https://ultrawidecheck.com/games/visage) centres both;
  [Cyberpunk 2077](https://ultrawidecheck.com/games/cyberpunk-2077) has an edge HUD, 16:9 menus and a centring mod.
- Mods that pull UI inward (excerpts): [Kingdom Come](https://www.nexusmods.com/kingdomcomedeliverance/mods/2522),
  [Dragonwilds](https://www.nexusmods.com/runescapedragonwilds/mods/872),
  [Control Resonant](https://www.nexusmods.com/controlresonant/mods/11) (separate HUD and menu widths).
- Stretching and cropping is disliked:
  [Endless Space 2](https://community.amplitude-studios.com/amplitude-studios/endless-space-2/forums/114-bug-reports/threads/37440-32-9-aspect-ratios-not-properly-supported-5120x1440-screenshots) (read).
- Another recompilation, [xc2-recomp](https://github.com/AksharDP/xc2-recomp/pull/168) (read): 16:9 menu block,
  full-width backgrounds, HUD groups moved outward.

**Other shapes**: [Android](https://developer.android.com/games/develop/multiplatform/letterboxing) (read) themes the
leftover area instead of leaving it black; [Valve](https://partner.steamgames.com/doc/steamdeck/recommendations) (read)
asks for shapes beyond 16:9 and 16:10.

**Party screens**: [Smash Ultimate](https://www.ssbwiki.com/Character_selection_screen) (read) has 2-8 slots; a
[Faktory article](https://courses.faktorystudios.com/blog/build-local-multiplayer) (read, 2-4 players) says to test
from the couch.

**Not found:** an official standard for 32:9 menus, or anything on 8-12 local players. These games are mostly
single-player at a desk, so "the group justifies more width" is our inference. Only a playtest settles it.

## What was built (Dec 22, `w/fe-any-shape`)

The user picked B with one change: no big course preview at 32:9, its height goes to the course tiles.

- **One table for every place:** `runtime/include/front_end_layout.h`. The page stays a 1920 x 1080 dp box in the
  window's middle, 1080 to the window's height; a wider window has room left of 0 and right of 1920, a narrower one
  less. Shapes: Narrow (below 1690 dp, 4:3), Normal (16:10, and 16:9 exactly as before), Wide (2200-3000, 21:9),
  Ultra (from 3000, 32:9). `mkw_front_end_layout_tests` checks every width for overlaps and pieces off the screen.
- **Pages:** `front_end_page.cpp` places Characters, Courses, Arenas, Rules, Teams, Screens, the reconnect window and
  Join from that table, again whenever the window's width changes.
- **Join:** 21:9 and 32:9 keep 16:9's page in the middle. 16:10 is the same page closer together. 4:3 has two rows of
  six boxes, with the rules, Go and Change rules under them, or the name keyboard over that area. The players'
  pointers aim by the same table (`front_end_pointer.h` `g_join`), and go back to their places when the window
  changes shape.
- **The menus' background below 16:9** (`dynamic_aspect.cpp`): menu sections use the game's own 4:3 layout, so the
  bands reach the top and bottom, and set SystemManager's own widescreen flag (+0x58, asked for once at boot) to
  match, or every pane is drawn 0.73 as wide. Both go back before a race loads.
- **Name tags:** as at 16:9 where the row or panel has room. A 4:3 vote row shows the player's name until they vote,
  then their course. The 32:9 Courses panels carry it across the picture's top.
- **Course names:** white on every tile, someone on it or not (the user, Dec 22), at every shape; only the vote's
  light dims the others.
- **The roulette at 32:9:** the light hops from panel to panel, and the winner gets a big picture.
- **Mouse clicks:** invisible full-page layers covered most cards and tiles, at 16:9 too. Fixed.
- **The thin line in the white title plate** (every shape): the game's two pieces leave a 0.18 pixel gap; the left one
  now laps under the other by half a pixel (`wipe.part.h` `WidenBanner`).

**Test switches:** `MKW_TEST_FRONT_END_RESIZE=WxH,...` changes the window's size on each page. Every page logs whether
its text fits its boxes and whether a click reaches each button.

**Not covered:** a real ultrawide or 4:3 TV. Two TVs of different shapes share the first window's shape until per-TV
resolution (doc 40 row 4v). "Classic/Modern" with 2 players at 16:9 is about 1 pixel too tall for its box, as before:
16:9 was kept pixel-identical.
