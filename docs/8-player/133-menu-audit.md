# 133. The menus for every split, and their look against the game's (Jan 1, 2027)

Branch `w/menu-splits`. User: with any split of players over two TVs allowed, the menus need the same flexibility, and what the
race HUD taught about matching the game goes for the menus too. Both TVs' pages were pictured at 11+1, 9+3, 7+5 and 2+1
(`MKW_TEST_SECOND_WINDOW=1`: TV 2's picture beside TV 1's) and put beside the original's own pages. Sounds, timing and page
changes are doc 108's; not looked at again.

## Built on the branch

| # | Page | Was | Now |
|---|---|---|---|
| 1 | Characters & Vehicles | Panels sized by everyone in the race: one player alone on a TV had one of twelve small ones | TV 1's players left, TV 2's right on both TVs, each side sized by its own number (`TvCharsFor`). 7 or more on a TV: both sides, the other TV's few under the cards. As many on each: exactly as before |
| 2 | Screen Settings | Boxes from the top left, in rows of their own | Each panel is that TV, divided as its race will be (`ScreenCellsFor`, two_tv_layout.h's columns and rows); a free cell is a spectator camera's |
| 3 | Every page with words at the bottom | White words on black | The game's strip, from its layout file (obi_bottom_message): #a0a0ff to white at alpha 150, a bright top line, words edged #2f2347 |
| 4 | Courses | "Race 1 of 4  150cc VS  Two TVs" as large as the title, across the blue line | A step smaller, above the line, without "Two TVs" |

`MKW_FRONT_END_TV_LAYOUT=all`: 1 as it was. 4:3 and 32:9 windows keep the old Characters page.

## Not built, most noticeable first

5. **Text sizes.** About 33 different ones in the page's styles; the original uses a handful. Steps (title, button, name, detail),
   as on the race HUD.
6. **Join: "No tag" twelve times.** An empty box could say nothing until someone has a name.
7. **Courses at 9 or more players:** the vote rows are the smallest thing read from the couch, and a lone player's own row is as
   small as the rest.
8. **Team Settings** has boxes from the top left, as Screen Settings had.
9. Characters' 4:3 and 32:9 pages by TV.

## Checks

Unit tests 68 of 68, with every split at every width between 4:3 and 32:9 (1690 to 3000 dp) (nothing overlaps; even splits equal the old page) and the
cells for 1 to 11 players. Menu runs at 11+1, 9+3, 7+5 and 2+1 pass. Not seen on two real TVs or played by people.
