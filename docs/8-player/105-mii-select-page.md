# 105. Picking a Mii: the game's Mii page, where the Miis live, and our options (study, Dec 21, 2026)

The user asked for a menu that loads the right Miis from WiiCompiled's own place, shows them correctly, looks as
close to the game's Mii page as it can, and still fits our new page. This doc covers the game's page, where the Miis
are kept, three options, and mockups. It is docs only: no game code until the user picks a design. It follows on from
[doc 104](104-miis-on-our-front-end.md) (option B is built: `< name >` chooser in the player's row; 12 Mii voices).

## 1. The game's own Mii page (page 96)

A capture from a real run (MII8 on Mark, frame 1080) is kept outside the repo:
`side-session-notes/local_175323b3-.../mii-page/game-mii-page.png`.

- **What it is:** `Pages::MiiSelect` (USA ctor 805F54A8, CreateControl 8082B358). It opens when a player presses one
  of the two Mii buttons at the end of the character roster. It covers the whole page: a dark blue panel with thin
  horizontal stripes and a white rounded rim, with only the page's top bar and the Back button left showing.
- **Tabs:** two tab buttons across the top, **Wii Console** and **Guest** (the lit tab is red with a checker).
  - `GetCurTabMiiCount` (8082C35C): tab 0 is the console's Miis (MiiManager +724), tab 1 is the 6 guests.
  - A third list (MiiManager +744) is never shown in local play (not followed further).
  - With no console Miis, the Wii Console tab is greyed out and the page opens on Guest.
- **Sheets:** 10 faces a sheet, in a 5 × 2 grid (`SetMiiIcons` 8082C0BC loops 10). Left / right arrows go to the next
  sheet (`OnLeftArrowPress` / `OnRightArrowPress`). Each face sits in a thin gold frame. The face under the cursor is
  drawn larger, with a gold wash.
- **Under the faces:** a name plate (a dark bar with a gold glow in the middle) shows the cursor's Mii's name. The
  guests are named **"Player"** on the page, the race tag says the same (doc 90), and their stored name is empty. Our
  chooser shows "no name" today and should show "Player" (a one-line fix, section 5).
- **No outfit choice on this page.** The outfit is the Mii button the player pressed on the character page (outfit A
  or B: ids 30 / 32 for a medium Mii, doc 90). The page only picks which Mii. Size and sex come from the Mii itself.
- **Players:** one player at a time. The page has a single cursor and an "active player" bit field
  (`GetActivePlayerBitfield`), and doc 90 lists it as players 1-4 only, by menu slot. While one player is on it, the
  others can't see the roster.
- **Its Miis:** the page loads each sheet's 10 Miis into its own MiiGroup (page +68), through `LoadOfficialMii`
  805D9D94 or `LoadDefaultMii` 805D9E64. Those are the same calls and the same list our chooser uses.

## 2. Where WiiCompiled keeps the Miis

- **The file:** `<install>\UserData\NAND\shared2\menu\FaceLib\RFL_DB.dat`.
  - The NAND root is `UserData\NAND` in a portable install. `Config.toml` `[paths] nand_root` can point it elsewhere.
  - This is the Wii's own Mii database, the one the Mii Channel writes, and the game reads it through RFL.
- **Today it isn't there.** MergePlay's NAND has no `shared2\menu` folder at all.
  - The log says `NANDSafeOpen: FAILED to open ...\UserData\NAND\shared2\menu\FaceLib\RFL_DB.dat`.
  - So the console list is empty, and both the game's page and our chooser offer only the 6 guests.
- **How the user adds their own Miis:** copy an `RFL_DB.dat` into that folder.
  - It can come from a Wii NAND dump, or from Dolphin: `%APPDATA%\Dolphin Emulator\Wii\shared2\menu\FaceLib\RFL_DB.dat`.
  - Miis can be made in Dolphin's Mii Channel first.
  - The dev PC's Dolphin file holds 1 Mii today.
  - Pointing `nand_root` at Dolphin's whole Wii folder would also work, but it shares saves too, so copying the one file
    is better.
  - The event PC (Mark) needs its own copy in its play install.
- **Does our chooser read the same list?** Yes. Our chooser counts the Miis from the same MiiManager count (+724) and
  loads them through the same `LoadOfficialMii` call as the game's page. So with the file in place, the console's Miis
  come first in our list, then the 6 guests.
  - **Not tested:** no run has had a real `RFL_DB.dat` yet. It is the first thing to check (section 5).
- **Worth adding later:** a launcher button "Import Miis" that copies the file in, and a line on our page when the
  list holds guests only ("No console Miis: add RFL_DB.dat, see the guide").

## 3. Options

| | (a) The game's own page | (b) The game's panel, shared, in the middle | (c) The game's look in each player's row (recommended) |
|---|---|---|---|
| **What** | Our Mii card opens page 96 itself, for one player | The middle of our page (the character grid's place) becomes the game's Mii panel while players on that TV are choosing: tabs, 10 faces a sheet, a P tag on each player's face | A choosing player's row turns into the game's Mii strip: their Mii big in a gold frame, the next ones small to each side, the name plate below, the tab and place, outfit A / B |
| **Looks like the game** | Exactly | Close: the panel, tabs, sheet and plate are the game's | The parts are the game's (frames, gold wash, plate, tab names), arranged as a strip |
| **12 at once** | No. One player at a time, and the page covers everyone's rows | Partly. Everyone on that TV shares one panel (one tab and one sheet at a time), and players still on characters wait | Yes. Each player in their own row |
| **Two TVs** | The page is drawn for one screen; the other TV gets nothing to show | Good: each TV's middle is its own, so the panel shows only on the TV whose players are choosing | Good: the rows are already per TV |
| **Code** | High. Our section (0x54) has no game pages, so page 96 would have to be built inside it, or we'd leave the section and come back. It needs hooks for its button click (8082B914) to hand the pick back to our port, for players 5-12's input (it reads menu slots 1-4) and for its back press | Medium. An RmlUi panel; 10 faces a sheet need a second MiiGroup of 10 (the page's own kind), since the 12 slots are the racers'. Rules for two players wanting different tabs or sheets (the panel follows the last player to move) | Low to medium. The row chooser exists (doc 104 B). Neighbour faces need face textures for more Miis than the 12 slots: load the list's faces once into a list-sized MiiGroup when the page opens (to measure: about 106 Miis at most) |
| **Risks** | The section hop and the game's page code are where the old pages broke (doc 102); one player blocks 11 | The tab/sheet fights; players waiting; a big panel on one TV while the other picks characters | Memory for the face list (to measure); 5 faces in a 116 px row are small (74 px for the cursor's, 44 px for the others) |
| **Speed** | The game's own page (cheap) plus a section change (about 1 s) | 10 face loads per sheet change | One load of the list's faces at page open; the strip then draws from those |

**Recommendation: (c).** It keeps "everyone at once", works the same on one or two TVs, and builds on what is merged.
It borrows every piece of the game's look that fits in a row. Take (b) if the user wants the game's panel itself on
screen and accepts that players on a TV take turns with it. (a) is shown for completeness: it breaks the page's main
rule.

## 4. Mockups

Plain drawn shapes at the page's true sizes (doc 103's rows), `105-mii-select-mockups/draw.py`. In every picture:

- P3 chooses from the Wii Console tab (Mii 4 of 12), outfit A.
- P6 chooses a guest (1 of 6).
- P9 already has a Mii.

The two-TV pictures show TV 1, with the other TV's rows dimmed on the right. Copies are in
`side-session-notes/local_175323b3-.../mii-page/`.

| | One TV | Two TVs |
|---|---|---|
| (c) 12 players | ![](105-mii-select-mockups/C-12-one-tv.png) | ![](105-mii-select-mockups/C-12-two-tv.png) |
| (c) 8 players | ![](105-mii-select-mockups/C-8-one-tv.png) | ![](105-mii-select-mockups/C-8-two-tv.png) |
| (b) 12 players | ![](105-mii-select-mockups/B-12-one-tv.png) | ![](105-mii-select-mockups/B-12-two-tv.png) |
| (b) 8 players | ![](105-mii-select-mockups/B-8-one-tv.png) | ![](105-mii-select-mockups/B-8-two-tv.png) |

- **(c) in the usual rows (560 × 116):** 5 faces (74 px for the cursor's, 44 px for the others), the plate (24 px
  text), then "Wii Console 4/12" and the outfit A / B toggle.
- **(c) in the big rows (two TVs, 4 a side, 560 × 182):** 3 faces (118 / 78 px) and a 32 px plate. 5 faces don't fit
  next to the tab and outfit at that size.
- **(b):** the panel holds 10 faces a sheet (112 px) with the players' P tags on them. The choosing players' rows show
  their Mii, the plate and the outfit. The rows of players still on characters say "waits for the Miis".
- **Controls (both):** left / right moves to the next Mii, L / R jumps a sheet or tab, up / down picks the outfit, A
  takes the Mii, B goes back. In (b) the same keys move the player's P tag on the panel.

## 5. Next steps (once the user picks)

1. Test with a real `RFL_DB.dat` (the dev PC's Dolphin copy) in a test install. The console's Miis should come first
   in the chooser.
2. Guests show "Player", as the game does.
3. For (c): measure a list-sized face MiiGroup (memory, load time at page open), then build the strip in
   `front_end_page.cpp` / `menu_front_end.part.h`.
4. For (b): a 10-Mii MiiGroup per TV and the shared-panel rules.
5. The launcher's "Import Miis" (section 2).

## 6. Option C: built (Dec 21, 2026, `w/mii-strip`)

- **What a player sees:** while they choose, their own spot shows the game's Mii page in a row:
  - 5 faces in a usual spot (the cursor's Mii big and lit), or 3 in a big two-TV spot;
  - the name plate;
  - the tab and place ("Guest" over "1/6");
  - outfit A / B.
  - Guests are named "Player", as on the game's page. Their stored name is "no name".
- **The faces:**
  - A MiiGroup the size of the list (the console's Miis, then the 6 guests) holds them.
  - It is made with the game's own calls, the way MiiSelect::OnInit makes its group of 10: the constructor, then
    `Init(group, count, kinds, heap)`.
  - It lives on the system heap, made the first time a chooser opens, and stays for the whole game.
    - The page's scene heaps refuse allocations once the scene runs: EGG panics with "DAME DAME".
    - Init also allocates on the current heap, so the system heap is made current while it runs.
- **Face drawing:** MiiRenderMgr draws a loaded Mii's face from a small request queue. Too many loads at once lose
  requests, and those faces never appear. So the loading is paced:
  - at most two of the players' own Miis a frame;
  - one list Mii a frame, and none in a frame where a player's own Mii loads;
  - any face not drawn within 45 frames is loaded again.
- **Checks on Mark, all passing:** FEMII (now also checks that the list is made, with 6 Miis), FEMII12, FE12, FE8,
  FEMODELS12, FETEAM12, M8, M12. FEMII also takes a later picture, `fe-mii-late`.
- **Not tested:**
  - a real `RFL_DB.dat` with console Miis;
  - real pads;
  - the system heap's room with a full 100-Mii console list. The heap's free room is logged at
    `front end: Mii list:`.
