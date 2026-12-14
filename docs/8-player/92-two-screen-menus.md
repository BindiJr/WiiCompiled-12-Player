# 92. Menus for two TVs: design study and mockups

Status: **design, not built** (Dec 12, 2026). Pictures (outside the repo, D4): `D:\mariokart_8_player\two-screen-work\stage1-pictures\` (start with
`a0-flow.jpg`; the base game's own pages are on `base-pages.jpg`); stage 2's are in `...\two-screen-work\stage2\out\` (§7.10). The race split itself is doc 91
(`MKW_DUAL_DISPLAY`, branch `w/dual-display`); this doc is about the menus around it.

The goal (user, Dec 12): with two TVs, the whole game flow should work and feel like the base game, "constructed how
Nintendo was constructing GUI on the Wii at the time". Pick 8 or 12 players, then choose how many screens. Controller
pairing can't know which TV a controller is at, so pairing stays shared. Each TV's character, vehicle and drift pages
show only that TV's own players, and players can still see what the other TV is hovering over and picking.

## 1. How the base game builds these menus

All of the multiplayer menus are one section (0x54). The main menu's Multiplayer box sets the player count (our fork
adds 5-8 and 9-12 buttons there, `main_menu.part.h`); there is no separate player-count page. Page by page, with the
page ids the code uses (`mkw/guest_types.h`, `boot_menu.cpp`):

| Page | Id | What Nintendo puts on it | On `base-pages.jpg` |
|---|---|---|---|
| Controller Registration | 98 / 100 | One box per player in the player's colour (yellow, blue, red, green) with a controller picture and lamps; "press A" panel; then **OK / Revise** | 1, 2 |
| Multiplayer (VS / Battle) | 128 | Two big **picture buttons** (a race screenshot fading into the flag, a word on it), the chosen one framed in yellow and larger | 3 |
| Solo / Team Race | 114 | The same two picture buttons, Rules at the top right | 4 |
| Characters | 107 | Players' figures with a **name tag** (a glow bar in their colour) at the sides, the **2 x 6 roster** in the middle; a picked button shows **OK** in the picker's colour | 5 |
| Team Settings | 131 | Per player: figure plus two tall **flag buttons** (Red Team / Blue Team) framed in the player's colour | 6 |
| Check Teams | 116 | Two columns of **plates** (character face, name; red / blue), at most **6 a team**; a long **OK bar**; hint text in the bottom band | 7 |
| Vehicles | 129 | Kart with a **name box** over its wheels, arrows on both sides while choosing, box framed in the player's colour | 8 |
| Drift | 130 | Kart plus two buttons (Modern / Classic in our fork), the picked one lit in the player's colour | 9 |
| Cups / Courses | 110 / 111 | Shared; players' karts at the edges | 10 |
| Start Race | 75 | One OK | - |

What every page shares, and what we reuse as is:

- **Frame:** white title bar with the page name in grey at the top left. The black striped field with the waving
  chequered flag. The white bottom bar with **Back** at the left and the checker corner at the right. On pages that
  explain themselves, an **instruction band** in the bottom bar with white outlined text, right-aligned.
- **Player colour** frames everything a player owns: their box, cursor, name tag, name box, lit buttons. Players 5-12
  use the fork's colours (purple, orange, teal, pink, brown, lime, white, black; doc 67).
- **Picture buttons** for a choice between two modes (VS / Battle, Solo / Team).
- **Plates in two columns** for "who is on which side", with 6 a side (Check Teams).
- **Picked = lit**, **choosing = dark with arrows** (Vehicles, Drift, team flags).
- **One text size** on the pick pages (doc 85): 12 layout units of capital height, about 28 px at 1080p.

Layout space: menus are 608 x 456 units, origin in the middle. At 16:9 the menu layer is still +-304 units wide and
panes are drawn about 0.73 as wide; above 16:9 the layer grows (to +-608 at 32:9, `MenuLayerHalfWidth`). One unit
is 2.37 px of height at 1080p.

Not found in the code or docs: the online lobby and vote rows. The nearest rows the code knows are the race results'
`CtrlRaceResult` (`result/ctrl/ResultVS.brctr`: place, face, name, player-coloured highlight) and Check Teams' plates.
The mockups use Check Teams plates.

### How our 5-12 pages already reuse them

- Players 5-12 get the page's own controls, built natively with the page's constructors and recoloured; the page's
  "next page" call is held until everyone has picked (`menu_extra_players.part.h`).
- Pick pages: one card grid, 2 columns x ceil(N/2) rows between the bars, figures fitted to the cell, one text size
  (`EightViewCardForPage`, doc 85). At 12 players the rows are 6 deep: figures small, the roster squeezed.
- Team Settings at 12 players is the weakest page: small flag buttons beside small figures
  (`base-pages.jpg`, last picture). Check Teams at 12 is good: two columns of 6.
- No menu code knows which screen a player is on. Doc 91's race split puts players 1..N/2 on the left TV in number
  order; menus show one image, mirrored whole on the second TV.

## 2. The flow with two TVs

`a0-flow.jpg` shows it at 12 players. Pink = new page, blue = changed page, grey = the game's page as it is.

1. **Main menu, Multiplayer box:** 2-12 players, as today.
2. **Controller Registration** (shared): unchanged. Pairing can't know where a controller sits, so it stays one page.
3. **How many screens?** (new, shared; `a1-how-many-screens.jpg`): the game's own two-picture-button page (VS /
   Battle), with "Two Screens" over a picture of the split race and "One Screen" over the 12-screen grid. It comes
   right after the controllers are confirmed, because the next page sorts those same controllers. Only shown at 5+
   players and when a second display is there (or the switch is on); otherwise skipped. **Built Dec 13 (§7.12).**
4. **Screen Settings** (new, shared; `b2-screen-settings-12.jpg`, `b1-screen-settings-8.jpg`): every player's
   Controller Registration box, the one they just saw, in one of two panels, "Screen 1" and "Screen 2". Each panel
   is laid out like that TV's race grid (3 x 2 at 9-12 players, 2 x 2 at 5-8; doc 91), so a player sees where their
   screen will be. Left and right move your box to the other panel; A confirms it, B takes it back. A box still
   moving is dimmed with the Vehicles page's arrows beside it, like a kart still being chosen. Default: players
   1..N/2 on Screen 1, the rest on Screen 2 (doc 91's order). The OK bar (Check Teams') lights when everyone has
   confirmed; then the game goes on. A panel can't take more than its grid has cells (6, or 4 at 5-8 players), the
   same rule as the team page's 6 a team.
   **Revised and built Dec 13 (§7.13):** a player's stick cycles their box through the screens (1 -> 2 -> ... -> N
   -> 1), a full screen takes the box anyway and its count goes over (user: "Allow over the limit"), "that's me" on any
   input, and everyone starts on the session's last seating, confirmed.
5. **VS / Battle, Solo / Team, Rules** (shared): unchanged.
6. **Characters, Team Settings, Vehicles, Drift** (per TV; `c1`-`c3`): each TV shows only its own players, laid out as
   the game already lays out that many players (6 players at 12, 4 at 8), plus a **strip** of the other TV's players
   (section 3). Both TVs are on the same page at the same time and move on together.
7. **Check Teams** (shared): unchanged, everyone on one page: it is the moment to see both TVs' teams.
8. **Cups / Courses** (shared), **Start Race**, then the race split across the two TVs (doc 91).

## 3. Mockups

All pictures are one TV, 1920 x 1080. Each starts from a frame the game drew (Mark, `MKW_TEST_RESOLUTION=3`, so
2675 x 1368 frames, scaled down): parts are moved and scaled, not redrawn. The small pink lines at the top right
of each picture say which frame and which parts. What isn't the game's is listed in section 4. Scripts:
`92-two-screen-menus/src/` (they read the captures from `D:\mariokart_8_player\two-screen-work`; the captures come
from `Launcher\Remote-Check.ps1 -Only TEAM12` with `MKW_TEST_MENU_PLAYERS=6` or 12, `MKW_TEST_RESOLUTION=3` and
`MKW_CAPTURE_FRAMES`, or locally from `Launcher\Capture-MenuPages.ps1`).

| Picture | What | Sizes at 1080p |
|---|---|---|
| `a1-how-many-screens` | The Multiplayer page with two new pictures and words | Buttons as the game's: 1146 x 314 (chosen) and 1036 x 282 px; words 50 / 44 px capitals; title "Multiplayer (12P)" |
| `b2-screen-settings-12` | 6 + 6; players 6 and 9 still choosing | Boxes 164 x 167 px (0.72 of Controller Registration's 229 x 232); panels 590 x 460 px; headers 30 px capitals; OK bar 860 x 113 px, dim until all have confirmed |
| `b1-screen-settings-8` | 4 + 4 in 2 x 2; player 4 still choosing | As above |
| `c1-characters-tv1` | TV 1 at 12 players: its 6 players as the game draws 6 today, the other TV's 6 in the strip (7, 9, 10, 12 picked; 8 and 11 choosing) | Own name tags 28 px capitals (doc 85, unchanged); strip at y 826-890, 6 slots of 290 x 64 px from x 110, TV glyph at x 58; plates 290 x 48 px, names about 23 px capitals |
| `c2-vehicles-tv1` | The same TV on Vehicles; the strip shows 7-12's name boxes from the 12-player page, arrows on those still choosing | Boxes 290 x 56 px in the strip, names about 22 px capitals |
| `c3-drift-tv1` | The same TV on Drift; the strip shows 7-12's Modern / Classic pair | Pairs 290 x 46 px; text about 14 px capitals (too small, see section 5) |
| `d1-waiting-tv1` | TV 1 has all picked; Screen 2 hasn't | Check Teams' OK bar at 640 x 96 px, y 600-696, between the card rows; "Waiting for Screen 2", 32 px capitals |

What the 6-player pages already show (the game's own drawing, `c1`): the card grid gives each of 6 players a 3-row
cell, but the **figures are drawn about 80 px tall at the screen's edges**, far smaller than the game's own 1-4
player page (about 230 px, figure above its name tag, `base-pages.jpg` picture 5). The cards are fitted for 12; at 6
they have room for the game's 4-player arrangement with three rows a side. That is a change to doc 85's fit, not
new art, and is the first thing to try once per-TV pages exist (open question 2).

Also seen: at `MKW_TEST_RESOLUTION=3` every menu frame has a 1 px grey line at x 534 in the title bar (painted out in
the mockups). Not checked at the user's settings.

## 4. What is new, and why

Everything else on the pictures is the game's, in place or moved.

| New | Why | Built from |
|---|---|---|
| "How many screens?" pictures and words | No page asks this | The VS / Battle page and its buttons |
| Screen Settings page | Pairing can't tell which TV a controller is at, so players must say | Controller Registration boxes, Vehicles arrows, Check Teams OK bar, bottom-band hint |
| The two panels and their "Screen 1 / Screen 2" headers with a TV glyph | The game has no "screen" idea or icon. The panels are a dark fill with a thin dim-gold line, like the Revise button | New |
| TV glyph with the screen number beside each per-TV page's title | So nobody wonders which TV they are reading | New, in the title's grey |
| The other TV's strip | The user's ask: see what the other TV is hovering over and picking | The game's own parts for those players: Check Teams plates (recoloured to the player's colour, darker while choosing), the 12-player page's name boxes and drift buttons |
| "Waiting for Screen 2" | Neither page has a waiting state; the fork already holds the page until everyone has picked | Check Teams' OK bar, dimmed |

Words on the pictures are in Arial Rounded MT Bold, standing in for the game's font. A real build would add message
ids as `menu_texts.part.h` does and the game's font would draw them.

## 5. How it could be built (outline, not a plan)

- **Stage 1, menus stay one picture.** Ask "How many screens?" and run Screen Settings, then give doc 91 an
  assignment map instead of its fixed 1..N/2 order (`CellAt` in `screens.part.h` orders by player number). That
  alone lets players choose their TV; the menus stay mirrored as today.
- **Stage 2, per-TV pick pages.** Keep the double-wide canvas on in the menus too (doc 91 turns it on at race
  Activate only). The menu layer already widens above 16:9 (`MenuLayerHalfWidth`, up to +-608 units at 32:9). Each
  half is then laid out as a 16:9 page: the card grid per half, and a second copy of the shared parts (title, bars,
  roster), built natively as players 5-12's controls are now. Both TVs stay on the same page, so "everyone picked"
  is the existing hold (`menu_extra_players.part.h`); the waiting bar is drawn by the half that is done.
- Shared pages (Check Teams, Courses) draw once and are shown on both halves, as the mirror does today.

## 6. Open questions

**Decided by the user (Dec 12):**

- **When (1):** two screens are offered only when a second display is connected.
- **Odd counts (3):** players split freely; no fixed 6 + 5. Screen Settings works like a team select: each screen
  is a column and each player moves their box into one. A slide across one wide strip was considered and dropped:
  columns carry over to more than two screens later.
- **Shared pages (5):** everyone drives them (VS / Battle, rules, cups / courses), on one screen too, not only
  player 1. This is its own change from the two-screen work.
- **Changing screens (6):** only from Screen Settings, not between races.
- Still open: 2, 4, 7, 8, 9, 10.

1. **When to offer two screens.** Only with a second display connected, or always at 5+ players? Is 2 screens
   worth it at 5-6 players (2 x 2 per TV, 1-2 empty cells), or only from 7?
2. **Own figures at 6 a TV.** Use the game's 1-4 player arrangement (figure above name tag, about 230 px) instead
   of the card grid's 80 px figures at the edge? That changes doc 85's fit for 6 or fewer players a page.
3. **Odd counts.** 11 players: 6 + 5 or 5 + 6, and does the spare cell become a TV screen on the short side (doc 91
   puts spare TV screens at the end, right TV)? 9: 5 + 4 or 6 + 3?
4. **Moving into a full screen.** At 8 players each TV has 4 cells: should left / right swap with someone, or must
   someone leave first? (The team page refuses a full team with the dull sound.)
5. **Who drives the shared pages** (VS / Battle, rules, Cups / Courses): player 1 as now, or anyone? On which TV
   does the cursor show, both?
6. **Changing screens later.** Between races, from the race-end menu ("Change screens" beside "Next race"), or only
   by backing out to Screen Settings?
7. **Results and awards.** Doc 91 shows menus and results as one picture mirrored. Keep the results shared (both
   TVs see the whole standings), or a per-TV results row for each TV's players?
   **Decided (user, Dec 13):** "i want each tv to have its own highlights but to still show full standings". Both TVs
   show the whole standings; each TV highlights only its own players' rows. Built in §7.11.
8. **The strip's size.** Character and vehicle names in it are about 22-23 px capitals; drift's Modern / Classic
   about 14 px, below the 28 px rule. Two rows of three (each slot twice as wide) would need about 70 px more
   height, taken from the card band. Or show only "picked" / "choosing" on the drift page.
9. **Battle and Coin Runners** follow the same route (Team Settings per TV); arena select is shared like courses.
10. **Online lobby / vote rows** were asked for as a model, but no code or doc has them; the mockups use Check
    Teams plates, which say the same thing (face, name, player colour).

## 7. Getting from mockup to the game faster (the user's question, Dec 12)

The wall today: every new menu element is C++ that builds the game's controls by hand and places them in layout
units, and every change except the tuning file's numbers needs a rebuild. A new kind of element (a panel, a strip, an
icon, a new word) has no home, because the game's look lives in its archives, which we don't edit.

The study below says the game's own data format already is the "page description" we want, and the runtime can
already load changed archives without a rebuild.

### 7.1 How the game describes a page (found Dec 12)

- **Archives.** Each menu section loads a pair from `Scene/UI/`: `MenuMulti.szs` (layouts, controls, animations,
  textures; 1081 entries) and `MenuMulti_U.szs` (US English text and its message files; `_M` and `_Q` are the
  other American languages). The same pairs exist for `Title`, `MenuSingle`, `MenuOther`, `Race`, `Award`,
  `Channel`, `Event`, `Globe`, `Present`, plus `Font.szs`. Inside: `<dir>/blyt/*.brlyt` (layouts),
  `<dir>/anim/*.brlan` (animations), `<dir>/ctrl/*.brctr` (controls), `<dir>/timg/*.tpl` (textures), with `<dir>`
  one of `bg`, `button`, `control`, `pad_recognize`, and so on.
- **A control file (`.brctr`) is a small page description.** `button/ctrl/TeamSelect_4.brctr` (1021 bytes) names
  its layout (`common_w112_team_select_multi_4P`), its animation groups (`Loop`, `Select`, `Free`, `FreeToSelect`,
  `OK`, ...) and its **variants**: `ButtonRed` at x -40, y 0, scale 1, with message 3502, and `ButtonBlue` at x +40,
  with 3501. Each variant holds the position twice (one for 4:3, one for 16:9). Code asks for a control by
  directory, file and variant: `PushButton::Load(button, "button", "TeamSelect_4", "ButtonRed", ...)`
  (`main_menu.part.h`). Our players 5-12 controls already load this way.
- **Text** is BMG message files in the `_U` archive; a variant names its message ids.
- **Tools.** Wiimm's SZS tools (`wszst` 2.23a, on this PC under `D:\wiimmfi-patcher-v7.5\bin\cygwin64`) list,
  extract and rebuild archives, decode textures to PNG and back, and decode BMG text. They don't decode layouts or
  controls, but `.brctr` is simple (header, groups, variants of position / scale / message ids, a string table), and
  `.brlyt` is documented and used by every Mario Kart Wii mod. A small Python reader and writer for both is a few
  hundred lines.
- **Loading changed archives needs no code.** `MKW_MODS_DIR` (doc 51 section 4) replaces or adds whole disc files:
  `<mods>/<mod>/Scene/UI/MenuMulti.szs` replaces the disc's. Retro Rewind ships its whole menu this way.

### 7.2 Proof (Dec 12): a layout change with no rebuild

`e1-data-only-flags.jpg`: the Team Settings page at 6 players, top as shipped, bottom with one edited archive. In a
copy of `MenuMulti.szs` the four position floats of `TeamSelect_4.brctr` were changed from +-40 to +-120 (offsets
0xC0, 0xD4, 0xFC, 0x110). The archive was rebuilt with `wszst create`, put in `<mods>/flags-test/Scene/UI/` and run
with `MKW_MODS_DIR` on the **unchanged MergePlay build** (Mark, TEAM12 case at `MKW_TEST_MENU_PLAYERS=6`, frame
1350). Every player's flag moved outward, including players 5 and 6, whose controls our code builds. So the
game's own data decides where our controls go too.

### 7.3 What it would take

1. **A UI asset build step** (`tools/ui-assets/`, Python): read the user's own disc archives, add or change our
   files, write `Scene/UI/*.szs` into a mods folder. Nintendo's files never go in the repo; only our changes do:
   new `.brctr` variants, new `.brlyt` layouts made from the game's own textures, new `.tpl` textures and our BMG
   text. Run at install or first start, like the shader cache.
2. **New pages as data.** Screen Settings, for example, becomes `ScreenSettings.brctr`. It would reuse
   `EntryPlayerPad`'s layout, with variants `S1_0`..`S1_5` and `S2_0`..`S2_5` carrying the positions from section 3,
   and a panel layout built from the game's window parts. The C++ keeps only the behaviour: which variant each
   player's box takes, input, the hold.
3. **Our text as BMG**, instead of the synthetic message ids answered in code today (`main_menu.part.h`), so the
   game's font and shadow draw it.
4. **A preview boot**: `MKW_MENU_BOOT=page:<id>` with players in set states. Mockups become captures of the game
   with the edited archive, with no rebuild between tries.

### 7.4 Prototype (w/menu-layout-data, Dec 12)

- `tools/ui-assets/build_ui_assets.py --data <dvd_root DATA> --out <mods>` reads the disc's `MenuMulti.szs` (its
  own Yaz0 and U8 code, no outside tools, about 7 s), adds `button/ctrl/TeamSelect_12.brctr` (the game's
  `TeamSelect_4` with Red above Blue, scale 0.8) and writes `<mods>/12p-menu-data/Scene/UI/MenuMulti.szs`.
  `wszst` reads the result.
- To use it:

  ```powershell
  python tools\ui-assets\build_ui_assets.py --data "$env:LOCALAPPDATA\Programs\WiiCompiled\GameAssets\DATA" --out D:\mkw-mods
  ```

  then run the game with `MKW_MODS_DIR=D:\mkw-mods` and `MKW_MENU_LAYOUT_DATA=1`. `--data` is the extracted disc's
  `DATA` folder (`[paths] dvd_root`). The script holds no game data: it reads the disc's own archive.
- `MKW_MENU_LAYOUT_DATA=1` (opt-in, doc 47): `menu_layout_data.cpp` checks that the archive the game will read
  holds that file. If it does, players 5-12's team buttons load from it and keep its places
  (`menu_team_select.part.h`, 2 lines); if not, it logs and the game's own file is used.
- `e2-own-control-file.jpg`: Team Settings at 12, top as shipped, bottom with the switch on. Players 5-12's
  buttons sit where our file says.
- Checks (Mark): M8 and M12 pass with the switch off; TEAM12 passes with it on; with it off, frames 660, 1560,
  1890, 2250 and 2490 of the 12-player menus are pixel-identical to MergePlay's.

### 7.5 Editing the game's menu files as text (w/ui-assets-tools, Dec 12)

`tools/ui-assets/` turns the menu archives into files a person can edit and packs them back. Plain Python, no
outside tools:

```powershell
python tools\ui-assets\ui_assets.py unpack "$env:LOCALAPPDATA\Programs\WiiCompiled\GameAssets\DATA\files\Scene\UI\MenuMulti.szs" work\MenuMulti
python tools\ui-assets\ui_assets.py pack work\MenuMulti D:\mkw-mods\my-mod\Scene\UI\MenuMulti.szs
python tools\ui-assets\roundtrip.py --data "$env:LOCALAPPDATA\Programs\WiiCompiled\GameAssets\DATA"
```

| File | Comes out as | What can be edited |
|---|---|---|
| `.brctr` (control) | JSON | Layout name; animation groups (pane, animations); animations (file, the one that plays next, speed); **variants**: name, place and scale for 4:3 and 16:9, their message ids and pictures. Adding a variant is adding an entry |
| `.brlyt` (layout) | JSON | Every pane's name, place, rotation, scale, size, alpha, visibility; text boxes' text shown. Other sections (materials, textures, fonts, groups) kept as they are. A new pane is a copied section with a new name |
| `.bmg` (messages) | JSON | Every message's text, with the game's control codes kept as `[1a:...]`. `bmg_add` adds our words under new ids, in id order |
| textures, animations, fonts | as they are | (textures: `wszst` makes PNGs; not needed yet) |

Checks (`roundtrip.py`, all 41 archives in `Scene/UI`): **all 841 control, 656 layout and 72 message files come back
byte for byte** through JSON, and every archive rebuilds with the same files in the same order. `TeamSelect_12`
made through the JSON form is the same file the game loaded in 7.4. `build_ui_assets.py` now uses the same code.
Unpacked game files are the user's: they stay in a work folder, never in the repo.

### 7.6 Preview boot (w/menu-preview-boot, Dec 12)

`MKW_MENU_BOOT=page:<id>`, or by name `vsbattle`, `mode`, `teams` (with `MKW_MENU_RULES=mode=teams`), `checkteams`,
`drift`, `courses`: port 1 walks the menus to that page and stops there; the stand-ins make their picks, so the page
holds with everyone else done. Checked on Mark at 12 players: `drift` is up and holding from frame 2400 to 4000 (of
4000 captured). Together with 7.5: edit a file, pack it into the mods folder, boot straight to its page, capture.
No rebuild between tries.

### 7.7 Our texts as game messages (w/menu-bmg-texts, Dec 12)

`menu_bmg_texts.h` lists our menu texts with ids 12005-12061: the main menu's 5-12, "5-8" and "9-12" Players
buttons and their instruction lines, the connect page's "Press the A Button on the fifth ... twelfth player's
controller.", and Modern / Classic. `build_ui_assets.py` reads that table and adds each text to `message/Menu.bmg` of
the Title, MenuMulti and MenuSingle text archives (`_U`, `_M`, `_Q`) with its style message's attributes, plus the
marker file `message/WiiCompiled12P-texts.txt`. The buttons are the game's own "4 Players" message with the digit
changed, so they keep its size tag and come out in French and Spanish too (`5 joueurs`). With
`MKW_MENU_LAYOUT_DATA=1` and the marker in all three `_U` archives, `CustomMessage` and the main menu's `GetMsgId`
hook hand out the real ids; otherwise nothing changes. The wording is the same, so the pages look the same.

- **The size tag.** The game's "4 Players" message carries `[1a:080000000046]`: the text after it at 70% (French
  and Spanish 50%). Messages can therefore set their own text size. That's the way to bring our texts to the drift
  page's size where a text box is too big, without touching the layout.
- Checks (Mark, 12 players): M8 and M12 pass. With the switch off, connect page (frames 420-660), Characters, Team
  Settings, Vehicles and Drift are pixel-identical to MergePlay's. With it on, the log shows the marker found in all
  three archives and the players 5-12 lines asked for as messages 12045-12052; Drift's Modern / Classic labels are
  the same pixels. The main menu was not captured (the menu boot starts past it).
- **Faster check (w/menu-data-check-fast).** The check first unpacked whole archives, and with the switch on the
  animations ran about a frame later. It now unpacks only the archive's file list, at the start of the archive:
  0.1-2.5 ms for all four checks (Mark's log). With the switch on, the 12-player frames match the switch-off ones
  except Team Settings (our button places) and the connect page's line below.
- **Found: the players 5-12 connect line never showed.** With the switch off, "Press the A Button on the fifth
  player's controller." is set (the log says so) but the bottom band stays empty, in MergePlay too. The code-made
  text's index is read as "not found" and the line is hidden, the same thing round 8 hit on the drift buttons. As a
  game message it shows (`g2-fifth-player-line.jpg`: frame 480, top switch off, bottom on).

What stays code: anything with behaviour (counts, holds, which player a box belongs to), and drawing on two TVs at
once (section 5).

Not recommended: a separate UI layer drawn by the runtime (ImGui-style). It is fast to build but would never look
like the game.

### 7.8 Screen Settings (w/screen-settings-page, Dec 12)

The first two-screen page, built on the team page (MultiTeamSelect, 131) in a "screens" mode, team-select style:
each player's box has a Screen 1 and a Screen 2 button.

- **When:** `MKW_DUAL_DISPLAY=1`, a 5-12 player game, and two displays (aurora's `AuroraDisplayCount`;
  `MKW_TEST_DISPLAYS=2` fakes one). Controller Registration then goes on to Screen Settings, then to its own next page.
  Otherwise the flow is unchanged (the switch-off checks M8, M12, TEAM12, MBCHARS, MBBATTLE12 pass, and TEAM12's menu
  frames are pixel-identical to the previous build).
- **Layout:** no drivers, the boxes in a 4-column grid (2 rows at 5-8 players, 3 at 9-12), the buttons' four text
  panes saying Screen 1 / Screen 2, the title "Screen Settings" (BMG 12070-12072).
- **Choice:** at most N/2 a screen (4 at 5-8, 6 at 9-12); an over-full screen sends its last players over. Kept for
  the session; the first time, players 1 to N/2 start on Screen 1. `screens.part.h` places each screen in its
  display's cells in screen order (`DualDisplayCellOf`); nobody choosing gives today's split. Logged as
  "screen settings: players 1-N on screens ..." and "dual display: screens 1-N in cells ...".
- **Team games:** players 1-4's team starts (SectionParams and menu racers) are saved and put back, and the page
  turns back into the team page when anything else loads it (checked: dual on, TEAM12 passes, the team page after
  Screen Settings has its words, drivers and teams).
- **Test switch:** `MKW_TEST_SCREEN_CHOICE=211211221122` (one digit a player) starts the players there.

Polish (w/screen-settings-polish, Dec 13): the buttons' flag pictures are hidden (`flag_set_p`), players 1-4's team
voice is silent on a screen pick (hook on USA 0x80863FB8), and player 1's B goes back to Controller Registration
(ConfirmPads) out of screens mode; the game's own back from the team page went on to VS / Battle. Test:
`MKW_TEST_SCREEN_CHOICE=...b` presses it. Back (w/screen-settings-back, Dec 13): B loads the controller grid's page, RegisteredPads (97), whose OnActivate
puts OK / Revise on it (ConfirmPads or RegisterPad alone came back with an empty grid), with the back sound (6); OK
then goes on to Screen Settings again (checked: the test presses OK through the game's handler after the B).

### 7.9 Preview on one display (w/two-screen-preview, Dec 13)

The user, Dec 13: an F10 setting to see the two-screen menus without a second display. **F10 > Players > "Two-screen
menus: preview on one display"**, saved as `[eight_player] two_screen_preview` (off by default).

- **On:** a 5-12 player game takes the two-display path as if a second display were connected: Controller
  Registration goes on to Screen Settings, and the race uses the dual-display grids (6x2 at 9-12, 4x2 at 5-8), one
  minimap per display, and Screen Settings' choice of who sits on which display. The menu reads the setting live;
  the race takes it at Activate and keeps it to the end (as `RaceSetting`), so it applies from the next race.
- **Off:** nothing changes. One display keeps today's flow; `MKW_DUAL_DISPLAY=1` with two displays behaves as
  before and wins over the setting (the F10 row shows "Overridden this run by MKW_DUAL_DISPLAY=1").
- **The race on one monitor: both displays side by side, letterboxed.** The race renders the same double-wide frame
  as with two displays, and the window shows it whole: two window-shaped halves side by side, a 32:9 band across a
  16:9 window with black above and below. No mirror window opens.
  - *Why:* it is the only picture that shows what Screen Settings decides (who is on the left display and who on
    the right), and every cell keeps the shape it has on a real display (12 players: 3x2 a half, the same cell shape
    as a 16:9 TV's 3x2), so the HUD, minimaps and cameras look exactly as they will on two TVs, just smaller. The
    other choices were worse: the left half only (half the players can't see themselves), or the double-wide frame
    squeezed into 16:9 (every cell half as wide as it should be).
  - *How:* aurora (`w/two-screen-preview`): `mirror.cpp` `is_split_source` splits only when `MKW_DUAL_DISPLAY` asked
    for the mirror, and `window.cpp` `get_present_aspect_ratio` doubles the picture's aspect while the dual canvas is
    on without it. Both are untouched with two displays. The runtime turns the dual canvas off at every Deactivate
    (it was only when dual display was on), so turning the setting off during a race can't leave the menus double-wide.
- **Checks (local, Dec 13):** with the setting on and one display (no `MKW_TEST_DISPLAYS`), a headless 12-player Team
  VS boot (`Capture-MenuPages.ps1 -Only 12t -ConfigText "[eight_player]`ntwo_screen_preview = true"`) shows Screen
  Settings at frames 840-960, the log says "Controller Registration goes on to Screen Settings", and the race turns
  the dual canvas on with screens 1-6 left and 7-12 right and no mirror window. With it off, M8 and M12 pass.

### 7.10 Stage 2: per-TV pick pages (w/two-screen-picks, Dec 13)

Mockups first (the user's decisions below), then built. The pictures stay outside the repo (D4), in
`D:\mariokart_8_player\two-screen-work\stage2\out\`: `overview.png` (all 12 at a glance), `sheet-6+6.png`,
`sheet-5+6.png`, `sheet-3+2.png`, and one double-wide picture per page and split (`s66-*`, `s56-*`, `s32-*`, 3856x1080,
Screen 1 left, Screen 2 right). Script: `stage2\tools\picks2.py` (uses the stage 1 `compose.py`). Every half starts
from a frame the game draws today (MergePlay, `Capture-MenuPages.ps1`, scale 3 resized to 1080p): p6/p5/p12 are 6-, 5-
and 12-player Team VS games, p3/p2 the game's own 3- and 2-player pages.

What each TV shows on Characters, Team Settings, Vehicles and Drift:

- **Its own players only**, laid out as the game's page for that many players: 5 or 6 a TV is today's 5-6 player
  page (3 rows a side), 2-4 a TV is the game's 2-4 player look (2 rows, figures about 2x bigger).
- **The TV number** (the stage 1 TV glyph) after the page title.
- ~~A strip of the other TV's players~~ (built in rounds 2-3, taken out in round 4: see §7.10).
- Same card size on both TVs whenever both have 5-6 players (6+6, 5+6, 5+5, 6+5).

Shown splits: 6+6 (12 players; Screen 2 reuses Screen 1's frame, so its cards carry players 1-6's colours and
picks), 5+6 (11), and 3+2 (5, the smallest split that matters: with 4 or fewer players there's no reason for two
screens).

Decisions (user, Dec 13):

1. Keep the 0.89x squeeze, with the strip along the bottom as mocked up.
2. At 2-4 players a TV, the game's own bigger look, the 3-4 player layout (for 2 players too, not the 2-player stats
   page).
3. Vehicles strip: each slot is just the player's rendered kart, in their colour, no text ("214 px is fine"). Drift
   strip: the kart too, with at most a colour or icon cue for Modern/Classic, no words. Characters and Team Settings
   keep the strip as mocked up.

The questions as they were put:

1. Squeeze the 5-6 player page 0.89x for the strip (shown), or keep full size and put the strip somewhere else?
2. At 2-4 a TV: the game's own look (bigger figures, shown), or the 6-player grid on both TVs so cards match? The
   game's 2-player Vehicles page shows kart stats instead of the row; the proposal is the 3-4 player layout for 2 too.
3. Strip text at 64 px slots is about 14 px caps on Vehicles/Drift (below the 28 px rule; §6 question 8 still open).

Built (w/two-screen-picks; aurora on w/two-screen-preview, Dec 13):

- **When:** Characters, Team Settings, Vehicles and Drift with players 5-12 in, cards on, and two screens (a second
  display, or the F10 preview). Screen Settings and the shared pages (Check Teams, Courses, VS/Battle) stay single.
  Kill switch `MKW_TWO_SCREEN_PICKS=0`.
- **Canvas in halves:** aurora `AuroraSetCanvasHalves(on)` turns the double-wide canvas on while
  `AuroraGetSurfaceSize` keeps reporting the single width, so the game lays out an ordinary 16:9 page. A new GX
  command, `GXSetDrawHalf(h)` (`GX_AURORA_DRAW_HALF`, in the GX stream so the GX worker keeps it in order), maps the
  game's viewport, scissor and copy sources into half h of the render target (`lib/gx/draw_half.hpp`). With no half
  set nothing changes.
- **Two passes:** a hook on `ScnMgr::DrawMain` (PAL 0x80564D60, USA 0x805609E0) runs it twice, Screen 1's half then
  Screen 2's; its last two calls (`DoneDraw` 0x80562520, `SwitchScnRoot` 0x805635E4, PAL) only after the second. Off
  these pages the hook calls the game's once, untouched.
- **Cost:** the two passes take 3.2-3.8 ms a frame on the game thread (the first alone 1.7-2.0 ms), from the
  `DrawMain twice` log line, 12-player preview, this PC, Dec 13; menus only.
- **Whose controls:** each page's layout notes each player's tag or box and figure (`TvOwn`); the control draw
  (`wipe.part.h`) skips a control in the other TV's pass. Title, background, roster and Back bar draw in both.
- **Cards:** each TV's page is exactly the game's page for that many players (`EightViewCardForPage` with the TV's
  count; 6 a TV is the 6-player page). The user, Dec 13, after seeing the 0.89x squeeze put the names over the
  roster: "perfectly match the 6 player regular counterpart", the only additions the bottom strip and maybe a screen
  marker. So no squeeze (and since round 4, no strip). 2-4 a TV: the game's own places (below).
- **Roster marks per TV (round 2):** the OK marks and tints are panes inside each roster button, so in a TV's pass
  each button only the other TV's players are on is drawn as a free one: every pane's colours, shown flag and alpha
  copied from a button nobody is on, put back after the pass (`RosterPassBegin` / `RosterPassEnd`): frame, glow and
  OK box. A thin outline in the player's colour stays: the button's animation sets it again as the button draws.
  Round 3 tried copying every pane just before the button's layout draws (after the animation); the copy stopped
  finding its buttons once players had picked (cause not found) and the OK marks came back, so round 2's stays.
- **Screen number (round 2):** each TV's title reads "Characters - Screen 1" (Team Settings, Vehicles, Drift alike):
  a custom message set on the title control for each pass, the game's put back after (`TvTitle`).
- **Race teams (round 2):** with Screen Settings in the flow, Start Race brought the VS / Battle page back, which
  cleared the menu's teams flag and the racers' teams, so the race had none ("race teams ? ? ? ?"). The flags and
  teams seen on the team pages are put back at the section's exit if they were cleared (`ScreensNoteRaceFlags`).
- **No strip (round 4):** rounds 2-3 drew the other TV's players shrunk into a strip along the bottom (names on
  Characters, karts on Vehicles and Drift), remapped by aurora's `GXSetDrawRemap`. Taken out in round 4 (user, Dec 13:
  "too finicky", "would rather just multiscreen stuff work"): each TV shows only its own players. `GXSetDrawRemap`
  stays in aurora, unused. `MKW_TWO_SCREEN_STRIP` is gone.
- **2-4 players a TV (round 4):** the game's own page, not cards (user, Dec 13: "once you say 2 players on that
  screen ... match the base game 2 player ..., same for 3 players matching the 3 or 4 player interface"). The cards
  are made for 5-12; at one or two rows their pictures came out tiny. The game builds only its 4-player page here,
  so the TV's player n (1-4) takes the game's places and sizes of player n: name tag or box (its children back at
  their own places), and the picture at the spot where the game puts player n's (`TvNativeSlot`,
  `PlaceNativePicture`). 2 players take the top row moved down to the middle of the two rows. Capture s5p (3+2).
- **Other splits (round 4, preview captures):** 6+6, 5+6 (s11), 4+4 (s8) and 3+2 (s5p) go through every pick
  page. 2+2 has no split: with 4 players nobody is an extra player, so the menus stay on one screen.
- **Not fixed (round 4):**
  - In the preview, Screen 2's pick pages start about 5% late (a black band 140 px wide at the start of the right
    half of the 5350 px frame) and lose as much off the right edge, so a right-hand picture is cut. The race's halves
    don't have it. The half and scissor mapping in aurora `gx.cpp` checked out; cause not found.
  - At 6+6 after Screen Settings, Team Settings shows no drivers on either TV, in the preview and with per-TV pages
    off (r4a). The drivers are not hidden and are placed (debug log). 5+6 and plain 12-player (no Screen Settings)
    show them.
  - A thin outline in the player's colour on the other TV's roster buttons (above).
- **Fixed on the way:** Screen Settings before the first team page saved the menu racers 1-4's teams as 0 0 0 0 and
  put them back, so players 1-4 started on one team and the game refused ("All players are on the same team", a loop
  with test pads). Alike starts now get the game's red/blue/red/blue.

### 7.11 Results on two displays (w/two-screen-results, Dec 13)

- **What was wrong:** the results come during the race scene, over the double-wide race canvas. The race's
  full-screen 2D pages (results, VS standings, team points, pause) were laid out across the whole canvas. So the
  results table sat across the seam, half on each display, and the team points' red panel showed only on display 1
  and blue only on display 2 (captures res1, res5). Doc 91 had results on two displays as untested.
- **Fix:** each control of those pages is drawn once per display: a quarter of the canvas to the left and to the
  right, by offsetting its panes' matrices for the draw (as the wipe does), and clipped to that display. A row sliding
  in from the right then enters at that display's own right edge (`DrawResultRowPerDisplay`, `wipe.part.h`). The
  pages are the ones `Page_Draw` draws in the shared layer other than the HUD and the dividers' (`g_perDisplayPage`,
  `divider.part.h`), plus every results row. Dual display (and its preview) only; one display is unchanged.
- **Highlights per TV (§6 decision 7):** a local player's results row has the game's gold frame
  (`select_gold_01` / `_02` under `ranking_null`, shown by the row's own animation; team rows are red / blue for
  everyone, so the gold frame is the only highlight). Each row notes the display of its racer's screen
  (`DualDisplayCellOf`: the first half of the cells is the left display). In the other display's copy the frame is
  hidden for the draw and shown again after. Capture res5: the left display frames Mario, DK, Waluigi, Bowser, Baby
  Mario and Baby Peach, the six in the left half of the race grid; the right display frames the other six.
- **Captures:** res6 (12 players, 6+6, preview): intro, race, results, standings and team points, each whole on
  both displays.
- **Not checked:** the awards scene after a cup (after the race scene, so already one picture on both displays);
  battle and Coin Runners results; the pause menu on two displays (drawn per display now).

### 7.12 How many screens? (w/how-many-screens, Dec 13)

The user, Dec 13, on `a0-flow` and `a1-how-many-screens`: "Build it as drawn". This makes choosing in the menus the
normal way to get two TVs.

- **The page:** the game's VS / Battle page (Pages::MultiPlayer, 128), the page Controller Registration goes on to,
  in a "screens" mode (`menu_screen_count.part.h`).
  - The title reads "Multiplayer (NP)" and the two picture buttons read "Two Screens" and "One Screen". Each word is
    a custom message in the style of the button's own (3002).
  - The bottom band says what each button does: "Players split across two TVs, 6 on each." (5 and 4 at 9 players)
    and "All N players on this TV."
- **When it shows:** a 5-12 player game whose team page has boxes for players 5-N, when a second display is connected
  (`AuroraDisplayCount` >= 2) or F10's preview is on. Otherwise Controller Registration goes on to VS / Battle as
  before.
- **Two Screens:** goes on to Screen Settings (the page loads the team page in screens mode, `ScreensEnter`), then
  VS / Battle and the two-display race.
- **One Screen:** loads the same page again, now as VS / Battle with the game's own words (3002 / 3003), title and
  cursor on VS. The race is today's one picture.
- **B:** the page's own: back to Controller Registration (RegisteredPads, 97). OK there asks again.
- **Remembered:** the choice holds for the session (it outlives the section) and puts the cursor on that button the
  next time the page shows.
- **The race:** `DualDisplay()` (`screens.part.h`) follows the choice: Two Screens gives two displays, One Screen
  gives one, even with the preview on. With no choice (2-4 players, or neither a second display nor the preview), it
  follows the preview setting as before.
  - With a second display really connected, the runtime asks aurora for the second window
    (`AuroraSetDualDisplayRequested`, aurora `w/how-many-screens`). The mirror window opens at the next event poll,
    once, as `MKW_DUAL_DISPLAY=1` does at start-up, and the double-wide race splits across the two windows.
  - On one display (the preview) aurora is not asked: the race shows both halves letterboxed in the one window, as
    in 7.9.
- **The switch and the F10 row:**
  - `MKW_DUAL_DISPLAY=1` is a test override that means "always two screens": the page is skipped and Controller
    Registration goes straight to Screen Settings, as before.
  - F10 > Players > "Two-screen menus: preview on one display" now means "ask How many screens? even with one
    display". Its help text says so. With a second display the page is asked without it.
- **Pictures:** the page's own menu movie, already behind each button, is shown at full strength across the button
  (the game fades it toward the flag). It is cut into the race's grid by dark lines:
  - Two Screens: two grids with a gap between the TVs, 3 x 2 a TV at 9-12 players and 2 x 2 at 5-8.
  - One Screen: one grid, 4 x 3 or 4 x 2.

  The lines are the button's own thin shadow and highlight pictures, moved, sized and coloured for the draw and put
  back after it (`EightViewMenuDrawCountButton`, from `wipe.part.h`'s MainLayout::Draw hook), so they sit under the
  words. There is no new image data.
- **Test switch:** `MKW_TEST_SCREEN_COUNT=2` (Two Screens) or `=1` (One Screen). The page's cursor goes to the other
  button at 1.5 s and back at 3 s, then A at 4 s. The menu boot's own A waits for it.
- **Hooks:** Pages::MultiPlayer OnActivate, OnExternalButtonSelect, OnButtonClick and AfterControlUpdate (USA
  0x8082DD9C, 0x8082E0E8, 0x8082DEC8, 0x8082DEC4).

### 7.13 Screen Settings as panels (w/screen-settings-2, Dec 13)

The user, Dec 13, on the revised design (mockups `s1-12p-2tv`, `s2-12p-2tv-move`, `s3-8p-2tv`, `s4-12p-3tv-move` in the
conductor's notes): "let each controller cycle between screen numbers", and for a move onto a full screen, "Allow
over the limit".

- **The page:** Controller Registration's own page (RegisteredPads, 97, with ConfirmPads, 100, on it) in a "panels"
  mode (`menu_screen_panels.part.h`). The team page's screens mode (§7.10) is no longer entered.
  - Every player's box (the game's: colour, controller picture, player lights) stands in one panel per TV. A panel is
    laid out like that TV's race grid: 3 x 2 at 9-12 players, 2 x 2 at 5-8. Players are in number order, as the race
    places them (`DualDisplayCellOf`).
  - The boxes are 206 x 208 px at 1080p (the game's box at 0.546). The gaps are 28 px across and 16 down.
  - Each panel has a header, "Screen 1    6 / 6": another of the page's own Revise buttons
    (`button/ctrl/PlayerEntryButton.brctr`, variant "Reset") at 0.55. Four are built hidden with the page.
  - OK is the page's own, moved under the panels. Revise is hidden, and a cursor that still reaches it does nothing.
  - The title reads "Screen Settings". The bottom band says what to do now.
- **Moving:** a player's Control Stick (or +Control Pad) left / right moves their box to the screen before or after.
  - Holding it repeats.
  - A moved box is unconfirmed: it blinks and sits 12 px high. A confirms it; B puts it back where it was.
- **Over the limit:** a full screen takes the box anyway.
  - Its count goes over ("7 / 6") in red, its plate turns red-ish, and the panel grows a column.
  - The band says "Screen 2 is over. Somebody there, move to Screen 1." (the first screen with room). It says this
    before the moving hint.
  - OK is dimmed (its panes' colours at 30%) and does nothing until every screen fits and nobody is unconfirmed.
- **Polish (conductor's list after the user's "Polish first", Dec 13):**
  - Each panel stands on a plate: the page's own button art (PlayerEntryButton), stretched, its text hidden, darkened.
  - A moved box keeps its place in its old panel, shown as a dark empty spot (the same art, box-sized), until A;
    it stands at the end of its new panel.
  - The Vehicles page's arrows (`control/MachineArrowLeft` / `MachineArrowRight`) sit either side of a moving box,
    pulsing. There are 6 pairs, and 6 empty spots.
  - Too wide (panels grown, 3 TVs): the whole layout shrinks about the middle to fit 1860 px.
  - Draw order: a control with a higher +0x7C draws earlier, so the plates use the boxes' +1. Moving them in the
    page's control list did nothing.
  - OK waits until every screen fits and nobody is unconfirmed.
- **"That's me":** any input from a player hops and blinks their box for 0.67 s (26 px) and rumbles their controller once,
  for 0.15 s: players 1-4 through PADControlMotor, players 5-12 through PadExtraControlMotor. With vibration off
  there is no rumble.
- **Fast path:** everyone starts on the session's last seating, confirmed. The first time, players are split evenly
  in order (1 to N/2 on screen 1). So with nobody moving, OK goes on at once.
- **OK:** the seating becomes the race's (`players 1-N on screens ...` in the log), then VS / Battle comes up as
  itself and the race is on two displays.
- **B:** a B that undid a box does only that. Otherwise B goes back to How many screens?, or with
  `MKW_DUAL_DISPLAY=1` is the game's own.
- **`MKW_DUAL_DISPLAY=1`:** Controller Registration's confirm step is Screen Settings itself (no How many screens?).
- **The data:** a screen number per player, for up to 4 TVs. The race takes 2: screens 3-4 race as screen 2 until
  the race side grows. `MKW_TEST_SCREEN_TVS=3` lays the page out for 3 TVs (for pictures).
- **Places:** a control's drawn place is a third copy (+0x4C: its place plus the page's slide, +0x34). The game works
  it out only while the page slides in, so the panels write all three each frame (`MovePlace`).
- **Not done:**
  - Seating per controller across sessions: possible by aurora's saved controller identity (GUID + serial + USB
    path), about half a day. Not built.
- **Test switch:** `MKW_TEST_SCREEN_WALK=1` runs a scripted walk:
  - player 3 presses X at 1 s;
  - player N/2 pushes right at 2 s (unconfirmed) and presses A at 3.5 s (over the limit);
  - player N/2+1 pushes left at 4.5 s and presses A at 5.5 s;
  - OK at 6 s. The menu boot's A waits for the walk.
- **Hooks:** ConfirmPads OnActivate, OnBackPress, the Back button's handler and Reset's (PAL 0x80605198, 0x806054C4,
  0x80605340, 0x80605204).
