# 133. The menus for every split, and their look against the game's (Jan 1, 2027)

Branches `w/menu-splits` (1 to 4) and `w/menu-look` (5 to 9). User: with any split of players over two TVs allowed, the menus need the same flexibility, and what the
race HUD taught about matching the game goes for the menus too. Both TVs' pages were pictured at 11+1, 9+3, 7+5 and 2+1
(`MKW_TEST_SECOND_WINDOW=1`: TV 2's picture beside TV 1's) and put beside the original's own pages. Sounds, timing and page
changes are doc 108's; not looked at again.

## The first four

| # | Page | Was | Now |
|---|---|---|---|
| 1 | Characters & Vehicles | Panels sized by everyone in the race: one player alone on a TV had one of twelve small ones | TV 1's players left, TV 2's right on both TVs, each side sized by its own number (`TvCharsFor`). 7 or more on a TV: both sides, the other TV's few under the cards. As many on each: exactly as before |
| 2 | Screen Settings | Boxes from the top left, in rows of their own | Each panel is that TV, divided as its race will be (`ScreenCellsFor`, two_tv_layout.h's columns and rows); a free cell is a spectator camera's |
| 3 | Every page with words at the bottom | White words on black | The game's strip, from its layout file (obi_bottom_message): #a0a0ff to white at alpha 150, a bright top line, words edged #2f2347 |
| 4 | Courses | "Race 1 of 4  150cc VS  Two TVs" as large as the title, across the blue line | A step smaller, above the line, without "Two TVs" |

`MKW_FRONT_END_TV_LAYOUT=all`: 1 as it was. 4:3 and 32:9 windows keep the old Characters page.

## The rest of the list (`w/menu-look`)

| # | Page | Was | Now |
|---|---|---|---|
| 5 | All: text sizes | About 33 in the page's styles | Steps: 97.8, 83.1, 75.6, 64.2, 56.7, 50, 45.3, 40, 36, 30, 25 dp; 97.8 to 56.7 and 45.3 are the game's own. New text takes the nearest |
| 6 | Join | "No tag" in every box | "Name tag" while they point at their own box (A there picks one; where everyone starts); pointing elsewhere without a name, no plate |
| 7 | Courses, two TVs, more than 4 players | One list for everyone; one player alone on a TV had one of twelve rows, and the preview showed someone else's course | A TV with 4 or fewer of its own has their vote cards (doc 119). The other TV's votes are the numbered tabs on the courses |
| 8 | Team Settings | Boxes from the top left | In the middle of their panel, a short row in the middle too (`PanelBox`). 2 to 4 players with CPUs: six places, as before |
| 9 | Characters, 7 or more on a TV | The countdown would lie over the other TV's row under the cards | Under the bottom band, as on Courses with cards |
| 10 | Two TVs, after a race | The order strip's faces lay over the results and their Next button (a screen without a player of its own kept them) | They go as the race ends |

A player's card alone on a TV is 1100 dp wide at most, its preview larger.

Left: Characters' 4:3 and 32:9 pages by TV.

## Checks

Unit tests 68 of 68, with every split at every width between 4:3 and 32:9 (1690 to 3000 dp) (nothing overlaps; even splits equal the old page) and the
cells for 1 to 11 players. Menu runs at 11+1, 9+3, 7+5 and 2+1 pass. `w/menu-look`: COUNTTV2 now splits 8 + 4, LEAVER10 looks for the strip's going. Not seen on two real TVs or played by people.
