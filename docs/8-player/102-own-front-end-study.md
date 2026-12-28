# 102. Our own front end: a design study

**Study, Dec 18, 2026. No game code.** The user's idea: replace the game's menus with an interface of our own, and let the game engine only run the races. When a race or a cup ends, the players come back to our interface. The user's words, roughly: the game's menus hold us back, they take forever, and fitting 12 players and sizing everything is a pain.

The user's conditions:
- no lazy, generic AI-looking UI;
- the base game's look, made to work better;
- keyboard and mouse, and controllers;
- character and kart select should feel largely the same as the game's, with sensible scaling.

**Mockups** (they hold the game's own art, so they are kept outside the repo):
- `<conductor notes>/own-frontend-study/`
- working copy: `D:\mariokart_8_player\frontend-study\out\`

The files:
- `1-lobby.png`
- `2-characters-vehicles-12p.png`
- `3-courses.png`
- `4-flow.png`

They were made by `D:\mariokart_8_player\frontend-study\mock.py`. The textures were decoded by `tpl.py` there from the disc's `Scene/UI/*.szs`.

**Verdict.** It is feasible, and it can look like the game: almost everything the user sees on a pick page is the game's own textures, which we can load. The engine side is small:
- **Hand-off:** fill Racedata and ask SectionMgr for a race section, which the boot races already do.
- **Return:** catch the game's own request to go back to a menu section.

The real work is our UI itself: about 4-6 weeks to VS and battle at the current quality bar. The real risk is all the state our 12-player menu hooks set today, which the race side reads; section 1.4 lists it. Start with a 3-day spike (phase 0) that proves the hand-off and the return before anything is designed for real.

## 1. Feasibility

### 1.1 Starting a race from our own state

The boot races already do this, at start-up (`runtime/src/hle/boot_race.cpp`):
- `SetUpMenuScenario` writes the menu scenario (Racedata +0xC10): the players, characters, karts, teams, engine class, game mode, battle type and course;
- the boot section is a race section: VS for 1-4 local players at 0x20-0x23 (M8 and M12 use 0x23), team VS at 0x24-0x27, battle at 0x28-0x2B (B8 uses 0x2B);
- port 1's controller is attached to SectionPad slot 0.

`Racedata::InitRace` then copies the menu scenario into the race scenario. The 8- and 12-player code reads the rest from a short list (section 1.4).

**Mid-game** it is the same scenario write, then the game's own section change:
- `SectionMgr::SetNextSection` (PAL 0x80635A3C) and `RequestSceneChange` (0x80635AC8);
- that is what `Menu::ChangeSectionById` (0x80837E40) ends in when the game's last menu page starts a race.

So the front end only does what the game's own last menu page does, with values it picked itself.

Every mode:
- **VS, team VS, balloon and coin battle:** they differ only by scenario fields and section, all already written by the boot races and the B / C cases.
- **"Cups":** multiplayer VS has no GP, only a race count (the VS rules row "Races"). The game keeps the series (race number, points) in its scenario across races. Between races its leaderboard either goes straight to the next race (courses in order or random) or back to the course select, which is a menu page, so ours (section 1.2). GP and time trial are one-player modes (section 1.3).
- **12 players and two TVs:** the race side takes them from the same few values as today (section 1.4).

### 1.2 Coming back out

The game leaves a race in three ways, and each one asks SectionMgr for a menu section:
- the end of the series: the leaderboard and "Quit";
- "Next race" with courses set to Choose;
- Quit from pause.

A hook on `SetNextSection` sees that request while the front end is on. Then:
- **The game's menu section still loads, but its pages don't.** The section's first page is swapped for an empty one, a page of our own with no controls. The game's 3D backdrop (the waving flag), its menu music and its background keep running, and our UI draws on top. This is the cheapest way to get the game's look and sound for free.
- **The front end picks its page from why we came back:** the series ended, the next race needs a course, or someone quit.

The other ways to wait (staying in the race section, or a section of our own) lose the backdrop and the music for no gain.

### 1.3 What we lose or have to keep

| Thing | Plan |
|---|---|
| Licence and save data | Keep the game's title screen and licence select. They load the save, and the front end starts after them (phase 1). Read the licence where `boot_menu.cpp` already does (SaveManager PAL 0x809BD748; current licence +0x36, licences from +0x38, 0x93F0 each). |
| VS rules | Ours write the same licence fields the rules page writes (licence +0x9128 + row × 16 + mode × 4), so the game's menus and ours agree, and the fallback (section 5) still works. |
| Unlocks (characters, karts) | Read from the licence. Locked ones are shown greyed, as the game does. Not looked up yet: the unlock bitfields' offsets (phase 1). |
| Miis | A Mii character is the licence's Mii, as now. Name balloons use character names with more than one local player anyway (boot_race.cpp, GlobalContext +0x124). Mii picking (which Mii) can stay a later item. |
| Time trial, ghosts, GP, online, the Channel | **Not ours.** One player, ghosts, saves and the award ceremony: the game's menus stay for them, as now. The lobby's mode list can hand off to the game's own single-player menu section. |
| Cup flow between races | The game's own (series state in its scenario). We only own the course pick between races. |
| Results, leaderboards, team totals | **Keep the game's.** They are race-section pages, already fitted to 12 (doc 38, 67; the team totals 6-slot fix). No reason to redo them now. A results page of our own is a phase 4 option, after the export work. |
| Music | Kept: the front end sits in the game's menu section, so its music plays. |
| UI sounds | Ours must call the game's sound player (Page::PlaySound, 0x80602CF8, needs a page: our empty page is one). |

### 1.4 What the race side reads from today's menus

Grepping for the menu globals the race code uses:

| Value | Set today by |
|---|---|
| `EightViewMenuPlayers` / `EightViewMenuTwelvePlayers` | the player count; the connect page |
| `EightViewMenuScreenChoice` | the screen per player: Screen Settings (`g_screenSettings.display`); How many screens? |
| `EightViewMenuPicked` | players 5-12's picks; the pick pages |
| team picks | the team page (`g_team`) |
| SectionPad slots 1-4, extra pads 5-12 | Controller Registration (`g_connect`) |

They all become plain values the front end sets. This is the part phase 0 must prove: every one of them set without the game's pages, for 12 players on two TVs.

**The hidden-state pass (Dec 19, 2026, `w/front-end-1`).** What our loop now sets as the game's pages leave it, besides the list above:
- **Players 1-N with no gaps.** A joining controller moves onto the lowest free player, as the connect page does; any gaps close at Go. So racer r is on port r, which SectionPad slots 1-4 and the extra pads 5-12 assume.
- **SectionParams +292 (the menu's local count):** 2-4, or 4 with players 5-N. The CPU-pick fixes (character clash, battle vehicles) and the name balloons read it.
- **The race section for that many locals:** 0x20-0x23 VS, 0x24-0x27 team VS, 0x28-0x2B battle.
- **Race to race comes back to our page.** The game's own Next would otherwise start the next race under the licence's course and race-count rules.
- **Battle vehicles: the standard kart or bike of the player's weight class.** The game's battle kart page gives each character two vehicles (its `-allkart_BT` archive: MBBATTLE12's log has "player 5 (character 6) has 2 vehicles"). Only those vehicles have the teams' red and blue race models (`Race/Kart/{s,m,l}df_{kart,bike}_{red,blue}-*.szs`), so any other vehicle has no file and crashes at the start. Ours keeps the player's kart-or-bike choice and weight class, as the game's page would.
- **Battle rules:** no Class row (always 50cc, as BattleModeSelect). The Courses row is the arenas, Random or In Order, with no course page until there is an arena page.
- **Not set yet:** a team pick (teams alternate red and blue: at most 6 a team), an arena pick, and the cup (Settings +0x20).

## 2. What the front end is drawn with

| Option | Look | Input | Work |
|---|---|---|---|
| **The game's own pages** (today) | the game's | the game's, per page | what we are leaving: every page fitted by hand (doc 92: 15 `menu_*` parts, about 11,300 lines, 150 commits) |
| **ImGui** (F10 overlay) | a tool's: flat panels, system font | mouse and keyboard; pads only as navigation | quick, but it is the "generic" look the user ruled out |
| **RmlUi** (HTML/CSS, in aurora) | anything we design; images, nine-slices, transforms, animations | mouse and keyboard built in; pads ours (section 3) | **recommended** |

RmlUi:
- It is already in our aurora (`aurora-main/lib/rmlui*`, `include/aurora/rmlui.hpp`: context, input, UI scale, a glass filter). Upstream built it for end-user UI.
- It is off in our build: `runtime/CMakeLists.txt:297` forces `AURORA_ENABLE_RMLUI` OFF.
- It draws on top of the game's frame (`record_frame`, overlay), so the game's backdrop shows through.

**The game's art in our UI: yes.** The menu archives hold the game's own textures, and the mockups use them:
- `tpl.py` decodes them; a C++ version is about 200 lines;
- they are read at runtime from the player's own disc, as the game reads them, so nothing Nintendo ships with us.

What is there:
- every character's 64 × 64 icon (`button/timg/tt_<name>_64x64`);
- every kart and bike picture (`st_<s|m|l><a-e|df>_<kart|bike>`, 96 × 50);
- the 8 cup icons (128 × 128) and the battle icons (balloon, coin, flags);
- the glass frame (`tt_glass_waku_180`) and the OK button;
- the controller pictures (GameCube, Classic, Wii Wheel, Remote);
- the arrows (`tt_yajirushi_type1`);
- the title and band art.

The plates in the mockups copy the character select's striped bars. The game's font is in `Font.szs`; RmlUi can take its glyph sheets through its font-engine interface, so the text looks like the game's. The mockups use a stand-in rounded bold font.

**What is not there as a picture:**
- **Big character portraits.** The game's character select shows 3D models. On cards, the 64 × 64 icon at 1× is sharp (mockup 2).
- **Course pictures.** The course select plays each course's preview movie (THP, Motion JPEG frames). Showing it means a THP decoder (small: JPEG frames plus audio we can skip), or a still frame taken from it once.

**3D models: yes, by the game's own model controls, later.** Our empty page is a real game page, so it can hold the game's VehicleModelControl and driver model controls. We already build these for players 5-8 on the vehicle select (`menu_kart_select.part.h`, `BuildKartControls`). They draw in the game's 3D layer under our UI, wherever our layout asks. That is phase 3. Phase 1 ships with icons.

## 3. Input: one focus model

- **Every player has their own cursor on a shared page**, as the pick pages do today: their colour, their number. Several cursors can sit on one card; the mockup shows numbered tabs on the card's end.
- **Pads:** each player's PADStatus each frame, from the read our shared pages already use (`EightViewSharedPagesRead`, all 12). The cursor and the A / B / stick edges are ours. The repeat logic is already written for Screen Settings (`menu_screen_panels.part.h`, `PlayerInput`).
- **Keyboard and mouse:**
  - The mouse is the organiser's tool: it hovers and clicks, and it acts for the player whose box it last clicked (mockup 2: "acts for 3"). That covers "this kid's controller died, pick for them".
  - The keyboard is player 1 by default, or the clicked player.
  - RmlUi takes both from aurora's input events.
- **The controller bridge** (8bbc5f0) delivers ordinary controllers, so it needs nothing.
- **Carrying over our recent work:**
  - Screen Settings and How many screens? carry over as data (`g_screenSettings.display`, the TV count) and as rules (over the limit allowed, OK waits, "that's me" rumble).
  - Their drawing doesn't: it lived on the game's pages. In the lobby, How many screens? becomes a rule row, and Screen Settings a plate that opens the panels view: the same design, drawn by us.
  - Controller Registration becomes the lobby's 12 pads: press A to join, as now.

## 4. Look (the mockups)

All three use the base game's page frame:
- the white title bar and the page title;
- the striped dark backdrop with the waving flag;
- the bottom band with Back and the instruction text.

The cards are the game's striped plates; the art is the game's. One text size everywhere: 28 px caps (doc 85). Cards are sized to fit the longest text, and the sizes are marked in cyan on each picture.

1. **Lobby** (`1-lobby.png`):
   - **Left:** the 12 controller slots (pad 178 × 150), each with its player colour, the controller's own picture, and the TV it goes to; empty slots read "Press A". Under them, the player and TV count, the Screen Settings plate, and Start.
   - **Right:** the four modes as glass plates (480 × 170) with the game's icons, and the rules (class, CPU, items, races, courses), each with arrows, in place: no separate rules page.
2. **Characters & Vehicles** (`2-characters-vehicles-12p.png`), one page instead of three:
   - all 25 characters at once in a 5 × 5 grid of the game's bars (card 356 × 72: icon at 1×, name at 28 px). No scrolling;
   - twelve player boxes (300 × 150), the game's vehicle box per player: the name, the character, and the vehicle picture with arrows while choosing, OK when done;
   - a player picks a character, then a vehicle, in their own box. Fast players never wait for slow ones, and nobody waits on a page change. That is the "largely the same, better" the user asked for.
3. **Courses** (`3-courses.png`):
   - the 8 cups in one row (cup card 196 × 150);
   - the cup's four courses as the game's course bars (820 × 92), with the other players' votes on them;
   - the course's preview (the game's movie, section 2), "Race 1 of 4", and the rules strip.
   - Player 1 picks, the others vote, Y is random. The game's own rule (Choose / In order / Random) still decides.
4. **The flow** (`4-flow.png`): ours (lobby, picks, courses), then the game's (race, results), and back: to Courses for the next race, to the Lobby at the end or after Quit.

## 5. Plan

The fallback is a switch, `MKW_FRONT_END` (then a settings row), off by default until the user's playtest says otherwise. With it off, the game's menus and every fitting we have run untouched, so nothing in the event build is at risk while this grows.

| Phase | What | Size | Risks |
|---|---|---|---|
| **0. Spike** | RmlUi on in our build. From a running menu section: scenario + SetNextSection, so 12 players race on two TVs with no game pages. Catch the return, land on an empty page with a test panel. Measure: title to race start through the game's menus vs ours. | 3 days | The section-1.4 state; SectionPad for players 1-4 without Controller Registration; RmlUi's draw on aurora's GX path (upstream's, untested here). |
| **1. VS** | The lobby (join, rules, screens), characters and vehicles (icons), courses (cups, choose, vote, random), race, back. Licence rules written back; unlocks read. New check cases. | 2-3 weeks | Font (brfnt in RmlUi); the THP preview (still frame first); the game's sounds from our page. |
| **2. Teams and battle** | Team VS (team pick in the player box), balloon and coin, arenas. | 1 week | Team state (`g_team`) now set by us; balloon and coin team rules. |
| **3. Polish** | The game's 3D models behind the boxes; animations (cards sliding, the OK flash); the mouse in full; Screen Settings' panels view. | 1-2 weeks | Model controls on a page they weren't built for; their memory (bank code, as players 5-12's). |
| **4. The rest** | Drift / manual (the game's drift page as a row), Mii picking; optional results page of ours. Time trial and GP stay on the game's menus. | 1 week+ | |

**What it saves us:**
- **Menu time.** Measured in phase 0 (§6): about 48 s at 12 players and 25 s at 8, against the game's menus walked as fast as they allow. Before that: the game's multiplayer menus are about 9 pages, each with a slide-in and slide-out. Our MB cases reach the character select in about 21 s and the courses in 35 s from boot (doc 40 history, T5/T6), mostly that walk. Ours is 3 pages with no waits between players.
- **Fitting work.** No more players 5-12 boxes built by hand into pages made for 4 (doc 92 and its parts, about 11,300 lines, 150 commits). New features land in our layout in minutes, not in a hook per page. The 12-player event setup (doc 40's L rows) becomes rows in the lobby.

**What it costs:** some players will find a menu that isn't quite the game's (the user's own caveat); the game's menus stay one switch away. And during phases 1-3 there are two menus to keep working. After the user's verdict on phase 1, we decide whether the game-page fitting work stops.

## 6. Phase 0 spike (Dec 18, 2026): it works

**Verdict: the hand-off and the return both work.** From our page, a VS race starts with 12 players on 2 TVs, 8 on one TV, or 12 in two teams, with no game menu page in between, and the game comes back to our page after the results and after a Quit. Branch `w/front-end-0`. Everything sits behind `MKW_FRONT_END=1`, which is off by default.

**How it goes.** `menu_front_end.part.h` (in `eight_view_menu.cpp`), the page `front_end_page.cpp`:
- **Our page:** the multiplayer menu section (0x54) is our page. The game's pages under it get no input: our pad read clears every port's buttons and sticks while 0x54 is up. The page is a rough ImGui window drawn by the settings overlay, with sliders for players and TVs, a teams box, the course number and Start. Player 1's A or Start also starts.
- **Start sets** (this is §1.4's list, now proven enough for a race):
  - the menu scenario (Racedata +0xC10):
    - 12 racers' characters and karts;
    - their types: players 1-4 local; players 5-N as the CPU entries their pads take over, as the pick pages leave them;
    - teams (r % 2);
    - course, 150cc, VS, CPU hard, items, race 0, 3 laps, the teams flag;
  - the player count as the main menu's pick (`EightViewFrontEndSetPlayers`, main_menu.part.h: `g_menuPlayers`, `g_twelvePick`);
  - players 5-N registered (`g_extrasRegistered`);
  - How many screens? (`g_count.choice`) and Screen Settings (`g_screenSettings`, an even split in player order);
  - SectionPad slots 1-4: the GameCube port's id, current and new, and the port's controller attached to the slot's holder (as boot_race.cpp's `AttachFirstGcnController`, for slots 1-4).
  - The race section resets the holders, so the attach runs again every frame of our race. Without that, slot 1 dropped out and the results page never took A.
- **The section change:** `SectionMgr::SetNextSection` (0x23, or 0x27 with teams) then `RequestSceneChange(0, 0xFF)`. `Menu::ChangeSectionById` can't be used: it takes the page's button and crashed with none.
- **The way back:** a hook on `SetNextSection` (PAL 0x80635A3C). Out of a race we started, any section that isn't a race section goes to 0x54 instead. The results' Next Race asked 0x4B and got 0x54. A Quit is the same path.
- **What isn't set:** the race needs nothing else. The pick stores (`Picks`) stay empty, so `WritePicksToMenuScenario` leaves our racers alone. `EightViewCpuPicksAtRaceSetup` didn't change them in these runs.

**Times** (this PC, an early figure; Mark later). Each is the time from entering the menu section (0x54) to the race's countdown (race stage 1). The game's path is the menu boot's pilot (`MKW_MENU_BOOT=race`), which presses as soon as each page takes input, so a person is slower:

| | Game's menus | Ours | Saved |
|---|---|---|---|
| 12 players, 2 TVs (teams in the game's run) | 52.6 s | 4.5 s | 48 s |
| 8 players, 1 TV | 29.3 s | 4.3 s | 25 s |

- Ours is the section load (1.4-1.6 s) plus the race's own opening.
- The game's path also passes section 0x1A (1.7 s) before the race; ours skips it.
- **Coming back:**
  - after a race: 11.5 s from the race's end to our page. That is the game's own results, which the test walks with an A every 1.5 s, and it is no faster than before: only the last section changes;
  - after a Quit: 0.5 s.
- The game's own return goes to the next race's menus (0x4B, then the course pick); we didn't time it.
- `MKW_TEST_SECTION_TIMES=1` logs these times, with the front end on or off.

**Checks:**
- **FE12:** 12 players, 2 TVs, through the results back to our page.
- **FE8:** 8 players, 1 TV, Quit back to our page.
- **Teams:** a 12-player team race to 0x27 and back ran too, but has no check case.
- Captures are in the conductor's notes folder (`front-end-0/`). The frame captures don't include the ImGui overlay, so frames on 0x54 show the game's page underneath (Controller Registration after the return).

**Not proven:**
- **The pause page's own Quit button.** The test calls the same section change directly; the hook catches any section asked.
- **A person with real pads on the page.** ImGui's mouse works, and player 1's A or Start starts. The game's page under ours still draws.
- **Players 5-12's own picks:** they race their default characters.

**RmlUi:** not turned on.
- aurora's CMake fetches its RmlUi fork from GitHub at configure time, which our offline builds can't do.
- To turn it on:
  - vendor that tarball, and FreeType if its build asks for it, under `Dependencies`;
  - drop the `AURORA_ENABLE_RMLUI OFF` line in `runtime/CMakeLists.txt`;
  - call aurora's RmlUi init and draw where the overlay draws;
  - check it on our GX path.
- About a day, and it is phase 1's first step.

**Next (phase 1):**
- a page that hides the game's page under it (or a section with no pages);
- the picks of players 5-12 written to the CPU entries (`Picks`);
- licence rules and unlocks;
- the pause and Quit path tried by hand.

## 7. Sound, animation and behaviour (phase 1 polish, Dec 18, 2026)

The user asked for our pages to sound, move and behave like the game's before the merge. Everything below is behind
`MKW_FRONT_END=1`. With it off, the only new code that runs is one switch check per sound start (`MKW_TEST_SOUNDLOG`,
`results_music.part.h`).

### Sounds

All through the game's own player: `Page::PlaySound(page, id, -1)` on the page at the top of the section's stack (the
game's pages under ours stay up), and the pick voices through `PlayPickVoice`, the same call players 5-8's pick pages
use (`0x80868ABC`: kind 0 the character, 1 the vehicle). The ids are the sound archive's (`revo_kart.brsar`, its
symbol table), matched to what the game's own pages play (`menu_*_select.part.h`, and the `SNDREF` log):

| Where | What | Id |
|---|---|---|
| Lobby | a controller joins / leaves | 32 `SE_UI_CTRL_ON` / 6 |
| Lobby | up / down the rows (radio rows; Races is an up-down; Start a button) | 9 `SE_UI_RADIO_IN` / 15 `SE_UI_UD_IN` / 7 |
| Lobby | left / right in a row; Races | 10 `SE_UI_RADIO_OPT_IN`; 17 / 18 `SE_UI_UD_LEFT` / `RIGHT` |
| Lobby | A on a row (on to the next) | 11 `SE_UI_RADIO_OK` |
| Lobby | Start; Start with fewer than 2 players | 8 `SE_UI_BTN_OK`; 14 `SE_UI_TAB_OK_NONE` (the can't buzz) |
| Characters | cursor move; A on a character; A on the Mii card | 7 `SE_UI_BTN_IN`; 8 and the character's voice; 14 |
| Vehicles | left / right; A | 17 / 18; 8 and the vehicle voice |
| Drift | left / right; A | 7; 8 |
| Any | B | 6 `SE_UI_PAGE_PREV` |
| Courses | cup or course move; pick; a vote / a vote taken back | 7; 8; 68 `SE_UI_CRS_VOTE` / 6 |

- The OK sound's note goes up with the order of picking, as on the game's pick pages (`PickSoundNote`).
- With 12 players moving at once, one id plays at most every 3 frames and one voice every 8 frames
  (`kSoundGap`, `kVoiceGap`).
- **Music:** section 0x54 starts the game's menu music itself (85, `SEQ_O_SELECT`, logged when the section comes up,
  with ours as with the game's). It keeps playing across our three pages, as nothing changes section. The start-up
  mute (`AudioBackend::SetStartupHold`) lifts when the start-up cover goes, whatever the section, so it doesn't swallow
  it. The game's character page also prepares 86 (`STRM_O_CRS_IN_FAN`, the
  opening fanfare of a Grand Prix or time trial, 14 s) without a sound, so that race can start it at once (`Pages::CharacterSelect::OnActivate`,
  `SinglePlayer::PrepareSound`). Our pages don't play it (they did from Dec 22 to Dec 27, 2026, by mistake: doc 108 fix 3).
- `MKW_TEST_SOUNDLOG=1` logs every sound start ("test: sound start N") and ours ("front end: sound N for player P").

### Animations

From the game's BRLAN keyframes (`MenuMulti.szs/button/anim`, `common_w004_menu_*` and `common_w006_chara_*`), the
same hermite curves at 60 frames a second, in `front_end_page.cpp` (`Animate`, `StepAnims`, `Watch`):
- **select** (`free_to_select`): the button grows from 0.9 to 1 in 3 frames; its light (a bright copy of its text
  or picture, `text_light_01` / `chara_light_01`) flashes 1.849 wide and 0.603 tall, back to 1 over 29 frames, fading
  out in 25. On the lobby's focus and frame, each player's card under their cursor (the card light), the vehicle, the
  drift, the cup and the course.
- **OK** (`text_light_01_ok` with `text_light_02_select`): the same, plus the text's pulse (1.054 wide at frame 5).
  On a pick, a vote, the player's plate when they're done, and the Back plate on B.
  A vote (Dec 25): the course's own tile, with a white light over all of it (`.wash`), the player's number and their row or card.
- **Picked** (the user, Dec 25): choosing on a card or a course is a frame in your colour; picked, it fills with it, white-edged,
  as the picked boxes of Teams and Screens (`who::Fill`). Two who picked the same share the fill; whoever only looks has the frame.
- **focus loop** (`fuchi_check_loop`, 200 frames): the light again at frame 100 of every 200 while the focus rests.
- **page in** (`fade_in`, 11 frames): the page fades in and slides from the side it comes from.

Not copied: the unfocused buttons' resting state (the game's are at 0.9 with a dark overlay; ours keep the approved
look), and the focus frame's scrolling check pattern (`fuchi_pattern`).

### Behaviour

What changed to match the game:
- The pads are read as the game's menus read them (`ReadExtraStep`): the D-pad if any of it is down, else the stick
  (past 40, held while past 30); a held direction moves at once, then every 15 frames. Before: new presses only, no
  stick.
- The character grid wraps both ways, as the game's roster does; the lobby's rows wrap top to bottom.
- One direction at a time per axis; A, B and a move in the same frame no longer all act.

Left as planned changes: everyone picking at once, A on a lobby row moving to the next, the votes. Races still stops
at its ends (the game's up-down does).

### The turning 3D models (not built)

What it would take, for the vehicle page's character and kart:
- The models are the game's (`MenuDriverModel` and the kart model, through the model manager at `0x809C1988`), drawn
  in the game's 3D pass, not RmlUi. They are loaded by section 0x54 already (the game's own pick pages are there).
- Per player: a model slot, switched as the pick pages do (`SwitchState`: choosing, decided, the kart's spin), placed
  where our row sits (a pane position mapped from our layout's dp).
- 12 players need 3 banks of 4 (the bank code `ModelBankScope` does 2 today, for players 5-8).
- Cost: up to 12 animated models a frame on our page, and their memory in the section's heap (to measure).
- About 3-5 days, most of it the placement and the third bank.

### Checks

- `FE12` expects the sounds (moves, picks, both voices, a vote, a lobby row) in the log; the test presses a few
  buttons on each page.
- `SNDREF`: the game's own pick pages with scripted pads and `MKW_TEST_SOUNDLOG`, for the game's ids.
- `MKW_CHECK_SCREEN_BURST=<count>,<ms>` (Pre-Playtest-Check): frame strips of the shown window after a log line.
- `FEDEMO` (`MKW_TEST_FRONT_END_DEMO=1`): six pads on a script through the real pad read (joins, held moves with the
  repeat, a class and a mode change, Start, everyone's picks, a B, votes) to the race's start. With
  `MKW_CHECK_SHOWN=1` and `MKW_CHECK_RECORD=<seconds>` the check script records the game's window with ffmpeg's
  gdigrab (about 21 frames a second at 1920x1080 on Mark; ddagrab hung there).
- Switch-off timing (Time-Builds on Mark, 3 alternating runs, front end off, against main 50fc87e; median busy ms):
  8 screens base 5.75, new 5.74, base copy 5.80; 12 screens base 8.72, new 8.73, base copy 8.67. Unchanged.

## 8. Design round: the vote, the movies, the soul (Dec 18, 2026)

The user's verdict on the redo: everyone voting is good, but navigating the course list for it isn't comfortable;
the page is bland with no course movies; the whole front end is "close to the base game but lacks its soul ... static
and overly clean". This section answers that. No page code was written. The pictures are in
`D:\mariokart_8_player\notes\front-end-1\`:
- `vote-mockup.mp4`: the proposed vote page, 14 s;
- `courses-in-motion.mp4`: the game's Courses page beside ours, 9 s each, recorded on Mark at 1920x1080.

### 8.1 What the game does that we don't (seen in motion)

| The game | Ours | From the game's data? |
|---|---|---|
| A big waving 3D checkered flag behind every page, always moving | Our plates cover most of it; what shows is still | Yes: it is still running under our page; we only need to stop covering it |
| Karts with their drivers on both sides, turning slowly; they wave and turn on a pick | Icons only | Yes: the game's model controls (we build them for players 5-8 already, `BuildKartControls`) |
| Every course button plays its own course's movie; the cup page plays one movie per cup | Plain plates | Yes: the THP files (8.3) |
| Buttons stacked at an angle, layered over the flag and the big cup icon; glass with a sheen and a rim light | Flat rows on a ruler grid | Partly: the layouts give the positions and angles; the slant needs our own layout |
| Constant small motion: the band's checker edge scrolls (`obi_*_fuchi_check_loop`, 300 frames), the backdrop lines drift (`bg_Loop`, 3500 frames), the focused button's light sweeps across its text (`text_light_01/02`) | The focus pulse, then nothing until a press | Yes: these BRLANs |
| Pages hand off: the old page's buttons slide out as the new ones slide in; the karts stay | Page-in only, a short slide | Yes: `fade_in_out` groups |
| Per-page touches: voices on picks, the OK stamp, the cup icon popping when chosen | The voices and the OK stamp (section 7) | Done |

Also found: our focused course name draws twice, offset, while its light animates (the light's copy is placed wrong
on the course rows). A bug to fix with the next page work.

### 8.2 Course vote for 12

**Navigation: all 32 courses on one page.** Eight cups as rows of four course tiles. Every player has a cursor: their
tag on the tile, the frame in their colour. Left and right move between courses, up and down between cups, both
wrapping, held for repeat. A locks the vote, B unlocks it, Y votes random.
- It takes the same number of presses as the cup row plus list: at most 4 and 2 each way.
- Everyone sees where everyone is. With a shared course list, 12 cursors in 8 different cups can't all be shown.
- Each tile is the game's own course button idea: the course's band of the movie with its name over it. Tiles under a
  cursor play; the rest show a still, dimmed.

**The shared preview** shows the course most cursors are on, big, with its movie and name. Under it is the vote list:
the game's online vote rows (character icon, tag, course), filling in as players lock.

**The ending: the game's online roulette.** The control is `common_w058_vote` (in the same archive our section loads),
and the online page already has 12 rows, one per player:
- the gold frame (`gold_parts`) hops from row to row with a tick each hop (sound 69, `SE_UI_CRS_ROULETTE`);
- it slows down (`stop_position`, 190 frames);
- it lands with sound 70 (`SE_UI_CRS_ROULETTE_DECIDE`), and the row flashes (`decision_color`, 50 frames);
- the gold keeps turning (`gold_loop`);
- on Team VS the rows are red and blue (`red_on` / `blue_on`).

The winner's movie fills the preview. The user asked for exactly this ("the ding ... until it settles"). The mockup
shows the motion without sound: the game's sounds can't be pulled out of the archive here, but the page plays them
by id like our other sounds. Players who don't vote get Random in their row, as online.

### 8.3 Course movies

- On the disc, `thp/course/<cup>.thp`, one per cup: 400x576, 8 s, 59.94 fps, video only (Motion JPEG). Each is four
  400x144 bands, one per course, which is how the game's course buttons (`common_w087_course_movie`) each play their
  own course from one stream. `cup_select.thp` (672x736) is eight 336x184 tiles, one per cup, for the cup page's big
  movie (`common_w089_course_big_movie`).
- **The game's own player** (`MovieManager`, `THP::PlayerOpen` ...) has one open movie at a time. That is enough for
  the game's page (one cup at a time) or for one shared preview, but not for the 32-tile page.
- **Our own decoder**: a cup movie decodes in 0.42 ms a frame on one thread on this PC (ffmpeg, 480 frames in 0.2 s).
  All 8 cups at 30 fps would be about 10% of one core on a worker thread, and the page only plays the cups that have
  a cursor. Each frame is a 400x576 texture upload. Stills for the idle tiles are one frame each, decoded once.
- Cost: a JPEG decoder (stb_image or the like, vendored) plus the THP frame reader (a header and a frame table), a
  worker thread and a texture RmlUi can draw: about 2-3 days. No audio is needed (the course movies have none).

### 8.4 Architecture: the game's layouts, or RmlUi?

**Our page is already a real game page** in the game's own menu section. So it can hold the game's own layout
controls, drawn by the game's code through the normal draw path, with no loader of ours:
- the 3D model controls (we already do this for players 5-8);
- the vote control (`common_w058_vote`);
- the course movie buttons;
- the bands and backdrop, which already run.

Our logic drives them through the same calls the game's pages make (set the text and texture, play an animation
group).

**Redrawing everything in the game's layouts is not the way:**
- The layouts are built for 4 players on a 608x456 4:3 screen. The 12-player rows, the 12-card grids and the lobby's
  12 slots have no layout, and making new BRLYTs means a layout tool chain we don't have.
- Every game control lives in the game's memory heaps, which players 5-12 have already pushed to the bank code.
- Scaling past 12, and the mouse, both get harder.

**Recommendation: a hybrid.**
- The game's layouts and models for what the game already has: the flag backdrop (stop covering it: glass plates, not
  opaque), the karts and drivers, the course movies, the vote roulette, the band animations and the focus light
  sweeps.
- RmlUi only where the game has nothing: the 12-player rows, tags and grids.
- RmlUi takes the game's look (its textures and BRLAN timings, as in section 7), drawn slanted and layered rather than
  on a grid.

Rough cost, each step showing on its own:

| Step | Days |
|---|---|
| Let the flag through, slant and layer the plates | 1 |
| The 32-tile vote page with movies (our decoder) | 3-4 |
| The game's vote roulette control on our page | 2-3 |
| The karts and drivers on the character and course pages (the existing model controls) | 3-5 |
| Idle motion everywhere: light sweeps, band loops, the cup pop | 1-2 |

The 12-player cost of the hybrid is the models: 12 karts with drivers on one page is the race's model count at
menu size. Show the karts of the players picking right now, or 4 at a time in turn, and measure before showing all 12.

### 8.5 Building the hybrid: step 1 (Dec 19, 2026)

- **The flag.** Section 0x54's layers are pages 92 (BackModel), 94, 127 (ModelRenderer) and 97. BackModel's
  BackGroundModelControl asks for no model (-1) until the game's Multiplayer page picks VS or Battle
  (`Pages::MultiPlayer::OnExternalButtonSelect`: `BackGroundModelControl::RequestModel` 2 for VS, 3 for battle). Our
  page makes the same call on each visit (`ShowBackModel`), and the control's own update brings the flag in.
  `MKW_TEST_FRONT_END_BACK_MODEL=<id>` forces a model.
- **The slant**, for the user's pick (`MKW_FRONT_END_LOOK=slant`, off by default). The lobby's rules stack turns
  -1.5 degrees, the two player columns turn 1.2 degrees towards the cards, the course rows turn -2 degrees and step 22
  dp right a row, and the race panel turns 2.5 degrees. The buttons stay square, as the game's do.
- **Fixed:** the focused course's name drew twice (its light copy grew around the text element). The focus now
  animates the row, with no light copy.
- Clips (the game, ours with the flag, ours slanted): `notes\front-end-1\step1-lobby.mp4`, `step1-characters.mp4`,
  `step1-courses.mp4`.

### 8.6 Step 2: the 32-course vote page with the movies (Dec 19, 2026)

- **Page:** all 32 courses at once, 8 cups as rows of 4 tiles (mockup 3's grid). Each tile is its course's
  400x144 band of the cup's movie, with the name on it, fitted to the tile.
  - Every joined player has their own cursor. Left and right move between courses, up and down between cups,
    both wrapping, with the menus' held repeat.
  - A votes (the tag gets a white border). B takes the vote back; player 1's B with no vote goes back to the picks.
    Y votes at random. The mouse moves the mouse player's cursor, and a click on a course votes.
  - The right column has the preview: the course most players are on, or, once drawn, the winner. It also has the
    vote list, the game's online rows: face, tag and course, in the order cast, then "..." for those still choosing.
  - When everyone has voted, 90 frames later one vote is drawn at random (one ticket each, as online) and its race
    starts. Step 3 puts the game's roulette here.
- **Movies** (`runtime/src/front_end_movie.cpp`):
  - The disc's `thp/course/<cup>.thp` is read as THP frames, then decoded by our own baseline JPEG decoder. THP's
    scan has no byte stuffing; the scan ends at the frame's last FF D9.
  - The decoder matches ffmpeg's frame to within 0.2 of 255 on average (3 at most).
  - It takes 3 ms a frame on Mark, on a worker thread at 30 fps, for only the cups a cursor (or the preview) is on.
    Other cups keep their last frame, dimmed.
  - Textures are `movie://<cup>`, cropped per tile with `rect`. aurora gained
    `aurora::rmlui::update_runtime_texture` (a provider's texture given new texels, uploaded when next drawn).
  - Nothing runs unless the page is up. Test switch: `MKW_TEST_FRONT_END_MOVIE[=dump path]` decodes 60 frames and
    logs the time.
- **Checks:** FEDEMO now expects the votes and the draw. FEDEMO, FE8 and FE12 pass.
- **Clips:** `notes\front-end-1\step2-courses-vs-game.mp4` (ours beside the game's Courses page),
  `step2-demo-full.mp4`, `step2-courses.png`, `step2-voted.png`.

### 8.7 Step 3: the roulette, and the step 2 fixes (Dec 19, 2026)

- **Roulette** (the game's online vote ending):
  - When everyone has voted, one vote is drawn at random, one ticket each.
  - After 40 frames on the full list, a gold light hops down the vote list twice and slows onto the drawn row. Each
    wait is 0.045 + 0.32 * t^3 seconds (mockup 3's curve, at least 3 frames). Each hop plays sound 69
    `SE_UI_CRS_ROULETTE`.
  - Meanwhile the preview shows the lit row's course, and that course's tile gets the gold frame.
  - On the stop it plays sound 70 `SE_UI_CRS_ROULETTE_DECIDE`. The row then flashes on the game's 50-frame
    decision_color curve, the preview gets its gold frame, and the band shows "<course>!". The race starts 160
    frames later.
  - Nobody can move or take a vote back while it runs.
- **Step 2 fixes:**
  - The race line ("Race 1 of 4  150cc VS") is now in the title's filled style, ending at the preview's right edge.
  - All 32 course names use one size: the largest at which the longest name fits, measured once laid out.
  - Tags sit in a strip along the tile's top, above the name, so they never cover it. Past 4 on one tile, the first
    3 show, then "+N".
- **Test switch** `MKW_TEST_FRONT_END_PILE=<0-31>`: the FE test puts every cursor on that course.
- **Checks:** FEDEMO (now expecting sounds 69 and 70 and the draw), FE8 and FE12 pass.
- **Pictures and clips:** `notes\front-end-1\step3-pile12.png` (12 cursors on Toad's Factory) and
  `step3-roulette.mp4`.

### 8.8 The countdown for people who haven't picked (Dec 24, 2026)

- **The game's own** (online; `CountDownTimerControl`, `Pages::SELECTStageMgr`): 30 s for character, vehicle and course
  together. It slides in for the last 10 s. Sound 65 each second, 66 from 2 s on, 67 at zero. At zero the character and
  vehicle under the cursor are taken; the course is a random vote.
- **Ours** (`pick_countdown.h`, `menu_front_end_countdown.part.h`): one per page, on Screens, Characters & Vehicles, Teams
  and Courses (the arena vote too). Never on Join, the rules, the cup pages, or with one player.
  - The rule since Dec 27 (the first night: "comes on too quickly, stressful for no reason"): it starts because most people
    have picked, never because a page has been up long. Only the last few are still choosing: a quarter of the people,
    rounded down, at least one (12 players: 3, 8: 2, 7 or fewer: 1), and the page has been up a while. If a pick is
    taken back and more are choosing again, it stops, and starts over when enough have picked. It is seen only for its last
    20 s, and heard for the last 10.

    | Page | Not before | Count |
    |---|---|---|
    | Characters & Vehicles | 45 s | 45 s |
    | Screens, Teams, Courses | 30 s | 30 s |

  - The times are the four `Times` lines at the top of `pick_countdown.h`, the only place.
  - At zero everyone gets what they're on, the course too. A Mii that won't load becomes a random character. A full team or
    screen: the other side.
  - It stands still while the reconnect window is up, and starts over if someone joins or the page is opened again.
- **Look:** the game's digits (`tt_d_number_3d_*`, from the player's disc), its shadow, slide and colours, above the bottom
  band in the middle, on every TV; under the band in a 4:3 or ultrawide window and on the arena vote, where the players or
  votes reach the band.
- **Checks:** COUNTDOWN12 and COUNTBATTLE12 (two idle players on all four pages, races and battles; the countdown over none of the
  page's texts; run at 16:9, 4:3 and 21:9), COUNTDROP (a controller gone while it runs),
  COUNTNOBODY (it never starts), COUNTNOTHING (one on the Mii card, one on a Mii that never comes);
  `MKW_TEST_PICK_IDLE=<players>`; unit test `pick_countdown`.
  COUNTTV2 (`MKW_DUAL_DISPLAY=1` with `--headless`: the second TV's page really drawn, in a hidden window; its pictures are
  `<name>-mirror.bmp`): the same digits on both TVs, clear of the texts on each. LATEJOINTV2: a late joiner on each TV.
