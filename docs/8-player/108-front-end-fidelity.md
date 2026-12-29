# 108. Our front end against the game's menus: sounds, behaviour, animations (study, Dec 22, 2026)

The user, Dec 22: "overall just want to make sure noises, behaviour, animations are all base game. Might be worth doing
a once around for it."

This is that once-around. Each page of our front end (on by default since Dec 19, `MKW_FRONT_END=0` is the game's) is
set against the game's own page for the same job. No code changed; the fixes at the end wait for the user's pick.

**How it was checked.**
- The code: `runtime/src/hle/eight_view/menu_front_end.part.h` (input, sounds: `Sfx`, `FlushSounds`, `PadPresses`),
  `runtime/src/front_end_page.cpp` (drawing and animations: `Animate`, `StepAnims`, `Watch`),
  `menu_front_end_models.part.h` (the 3D drivers), and the game-side pages `menu_*_select.part.h`.
- The game's data: the BRLAN files in `D:\mariokart_8_player\frontend-study\x\MenuMulti` (read with
  `frontend-study\anim\brlan.py`) and the sound names in `frontend-study\snd\sounds.txt` (`revo_kart.brsar`).
- Two runs on today's MergePlay build (Dec 22, 07:54) with `MKW_TEST_SOUNDLOG`: `SNDREF` (the game's own pages) and
  `FEDEMO` (ours). Logs: `%LOCALAPPDATA%\Programs\WiiCompiled\TestRuns\20261222-080724-25704`. Neither reached its
  end marker (see "Not checked" below), but both logged the sounds up to where they stopped.
- Docs 102 (section 7, the sound table; section 8.1, the "soul" list), 105, 106 and 78.

**Marks.** **Same**: matches the game. **Different**: how is said. **Missing**: the game has it, we don't.
**By design**: different on purpose, a decision the user already made (left alone unless they say otherwise).

## What is already the game's

Much of this was done in doc 102's section 7 and holds up:
- **Every sound is the game's own**, played through the game's player (`Page::PlaySound` 0x80602CF8 on the top page of
  section 0x54; voices through `PlayPickVoice`). The OK sound's note rises with the order of picking, as the game's
  `PickSoundNote`.
- **The pad reading** is the game's menu reading (`ReadExtraStep`, `menu_extra_players.part.h:42`): D-pad first, else
  the stick past 40 and held while past 30; a held direction moves at once, then every 15 frames (`PadPresses`,
  `menu_front_end.part.h:1891`). Buttons count when they go down.
- **The button animations** use the game's keyframes on the game's curves (`front_end_page.cpp:1949`): select
  (`free_to_select`, the 0.9 to 1 grow and the light), OK (`text_light_01_ok` plus `text_light_02_select`'s pulse). At rest
  only the frame's light moves (corrected Dec 28: "What a control's groups play" below).
- **The backdrop and bands are the game's**: pages 92 and 94 stay up under ours (`kKeepPages`,
  `menu_front_end.part.h:1659`), so the band edges' scroll and the backdrop's `bg_Loop` run as in the game. The waving
  flag is the game's model, asked for as the game's Multiplayer page asks (`ShowBackModel`, `RequestModel` 2 / 3).
- **The music** is the section's own: 85 `SEQ_O_SELECT` starts with section 0x54 and plays through our pages (both
  logs).
- **The drivers and karts** are the game's models, posed with the game's own call (`MenuDriverModel::SwitchState`
  0x8082FB78: standing, on the kart choosing, on the kart picked); the kart turns on the game's turntable
  (`MenuKartModel::Update`).
  Since Dec 29, 2026: state 0 (standing) while choosing, state 1 (the game's "picked" animation, which everyone had from
  the start until then) for 40 frames after A, then the kart; B goes back to 0. The driver is posed again when the vehicle
  changes: from a kart on to a bike they kept the kart's riding animation and sat through the bike. Players
  on one character each have a model of their own; Toadette's copies too since Dec 29, each with her hair (`ToadetteHair`,
  a model of its own, about 8 KB of the copy's 192 KB heap; the game draws the hair at +80 on any Toadette but its own).
  `MKW_TEST_FRONT_END_MODELS=7CC`: three players on each of the four cards from CC. Check: FEMODELS12.

## Join (controller registration)

The game's page: `Pages::RegisterPad` (page 98), then `ConfirmPads` (OK / Change). Ours: Join (Go / Change rules).

| Item | Game | Ours | Mark |
|---|---|---|---|
| Sound: a controller joins | 32 `SE_UI_CTRL_ON` (SNDREF: one per join on page 98) | 32 (`LobbyPress`, :1495) | **Same** (confirmed by log) |
| Sound: leaving | No per-player leave; B goes back a page (6) | B leaves: 6 | **By design** (the game's page has no leave) |
| Sound: Go / Change rules cursor | 7 between OK and Change | 7 | **Same** |
| Sound: Go | 8 | 8 | **Same** |
| Sound: Go with fewer than 2 | (the game can't get there) | 14 `SE_UI_TAB_OK_NONE` | **By design** |
| A pressed twice on joining | The page ignores presses while it changes | Go waits 40 frames after a join, presses dropped quietly (`kGoAfterJoin`, :1458) | **Same** in effect |
| The box's art and entry flash | `common_w055` box, `entry_light` 8 frames | The game's art; white copies fade over 8 frames (`front_end_page.cpp:1244`) | **Same** |
| Wii Remote pointer | Hand cursor (`pointing_cursor_*`) | Mouse only | **Missing**, not needed (GameCube pads at events) |

## Rules (each mode)

The game's pages: `MultiPlayer` (VS / Battle), then the VS or Battle rules page (radio rows, a Race Count up-down, OK).
Ours: one Rules page with Mode as a row; Class hidden in battle (`RowShown`).

| Item | Game | Ours | Mark |
|---|---|---|---|
| Sound: up / down onto a radio row | 9 `SE_UI_RADIO_IN` | 9 (`RowInSound`, :1432) | **Same** |
| Sound: onto Race Count / onto OK | 15 `SE_UI_UD_IN` / 7 | 15 / 7 | **Same** |
| Sound: left / right in a row | 10 `SE_UI_RADIO_OPT_IN` | 10 | **Same** |
| Sound: Race Count left / right | 17 / 18 | 17 / 18; none at an end | **Same** |
| Sound: A on a row | 11 `SE_UI_RADIO_OK`, on to the next row | 11, on to the next row (:1535) | **Same** |
| Mode as a row | Its own page before the rules | A row | **By design** (doc 102) |
| Up / down past the ends | Not checked against the game | Wraps top to bottom (`Move`, :1444) | **Not checked** |
| Race Count at its ends | Stops | Stops (`Change`, :1412) | **Same** |
| Focused button: grow and light | `free_to_select` | Same keys | **Same** |
| Focused button at rest | Only `fuchi_pattern` moves (the controls' `Loop` group); the words stay still | The same since Dec 28 (it replayed the whole select every 200 frames: this row said "Same", wrongly) | **Same** |
| Focus frame's moving light | An option's (`common_w024_rule_icon`) turns once in 100 frames, so the frame's ends trade dark and bright every 25. OK's (`common_w004_menu`) scrolls 5 tiles in 200 | An option's: the same (`PlaceFocusRing`). OK, Go and Join's buttons: still | **Same** / **Missing** |
| Unfocused buttons | At 0.9 with a dark overlay (`color_down` 100 in `free`) | Full size, no overlay | **Different** (doc 102 kept our look on purpose) |
| Focus leaving a button | `select_to_free`: shrinks 1 to 0.9 and darkens over 5 frames | Snaps back | **Missing** (goes with the row above) |
| The band's help text | The focused option explained | The same idea (`front_end_page.cpp:1335`) | **Same** |
| Title text | In the top band, from the game's message file | Our own text over the band (`#title`), swapped at once | **Not checked** (whether the game's title animates on a page change) |

## Screens / Teams

The game's team page (`menu_team_select.part.h`); Screens has no game page (the fork's Screen Settings, doc 91).

| Item | Game (team page) | Ours | Mark |
|---|---|---|---|
| Sound: a box moves | 7 (:595) | 7 (`PanelStep`, :848) | **Same** |
| Sound: pick | 8, note by order (:608) | 8, note by order (:856) | **Same** |
| Sound: team full | 14 (:601) | 14 | **Same** |
| Sound: unpick / back | 6 | 6 | **Same** |
| L / R as well as left / right; a pick stays put | | Both move; picked boxes stay | **By design** (the user, Dec 19) |
| Y random teams | None | Player 1's Y, sound 8 | **By design** (ours only) |
| Box animations | Select on move, OK on pick | Select on move, OK on pick (`Watch`, :2165) | **Same** |
| Page on after all picked | The last pick's OK delay, then the page changes | 40 frames (`allDone == 40`, :2390) | **Same** in feel (not timed against the game) |

## Characters & Vehicles (the two-player stacks page, doc 106)

The game's pages: Characters (107), Vehicles (129), Drift (130), one after the other. Ours: all three steps on one page,
each player at their own pace.

| Item | Game | Ours | Mark |
|---|---|---|---|
| Sound: cursor on the grid | 7 `SE_UI_BTN_IN` | 7 (`CharsStep`, :662) | **Same** |
| Sound: character picked | 8 (note by order) and the character's voice | 8 (note) and the voice (`kVoice \| 0`) | **Same** (FEDEMO: voices 926, 935, 942, 943 started) |
| Sound: vehicle left / right | 17 / 18 (the up-down) | 17 / 18 | **Same** |
| Sound: vehicle picked | 8 and the vehicle voice | 8 and `kVoice \| 1` | **Same** |
| Sound: drift move / pick | 7 / 8 (`menu_drift_select.part.h:415`, :425) | 7 / 8 | **Same** |
| Sound: B | 6 | 6 | **Same** |
| Sound 86 on arriving | Prepared, silent, as the character page opens (`SinglePlayer::PrepareSound`): the opening fanfare of a Grand Prix or time trial, ready for it (split-screen VS and Team VS open with 89). SNDREF logs a prepared sound as a start, so this was first read as a crowd playing | Never played | **Same** to the ear (corrected Dec 27) |
| 12 players at once | 4 at most | One play of a sound per 3 frames, one voice per 8 (`kSoundGap`, `kVoiceGap`) | **By design** |
| Grid wrap | Both ways (`Neighbour`, `menu_character_select.part.h`) | Both ways | **Same** |
| One page for all three steps | Three pages | One | **By design** (doc 102, 106) |
| B on the character step | Back a page | Back to Screens or the lobby for everyone, by any player | **Different**: one player's B takes all 12 back. The game's B on a multi page also goes back for everyone, but with 4 players. At 12 a stray B costs more |
| Card's lights | Select: a white shape of the picture, 1.04 its size, 150 to 0 in 30 frames (`chara_light_02`). OK: a pale green one, 1.85 wide and 0.6 high to its own size, gone in 25 (`chara_light_01`); the card stays | The same since Dec 28 (both drew the whole picture in colour, stretched as OK's) | **Same** |
| Vehicle arrows on a press | The arrow buttons light (`yaji` `chara_light_01/02`) | The vehicle name grows; the arrows don't move | **Missing** |
| Driver on a character pick | Stands on the character page; the vehicle page puts it on the kart | Standing until picked, then on the kart (pose 2), picked (pose 3) | **Same** calls |
| Kart turntable | `MenuKartModel::Update` | Same | **Same** |
| Pick to Courses | Drift page's OK delay, then the section's next page | 40 frames after the last pick (`allDone`) | **Same** in feel |

## The Mii picking

The game's: a page of its own (96), tabs Wii Console / Guest, 10 faces a sheet (doc 105). Ours: the Mii outfit cards
and a strip of faces in the player's own panel (doc 105 option C, doc 106).

| Item | Game | Ours | Mark |
|---|---|---|---|
| Sound: moving between Miis | 7 (a grid of buttons) | 17 / 18 (an up-down: `MiiChooserStep`, :703) | **By design**: ours is a left / right strip, so the up-down's sounds fit it |
| Sound: A on the Mii card | 8, then the Mii page | 8, the strip opens | **Same** |
| Sound: Mii taken | 8 | 8 (note by order) | **Same** |
| Sound: a voice on the Mii pick | Not checked | None (`FlushSounds` skips Miis, :1799) | **Not checked** |
| Sound: too many Miis / not loaded yet | (none) | 14 | **By design** |
| B | 6, back to the characters | 6 | **Same** |
| Page change to the Mii page and back | About 1 s (doc 105) | None | **By design** (the point of option C) |

## Courses (the vote and roulette)

The game's offline page: one picker, the cup page then the course page. Its online vote (the one ours follows):
everyone's pick in a list, a gold light runs down it and stops. Ours: 32 courses, a cursor and a vote per player, then
the online vote's roulette (doc 102 sections 8.2, 8.7).

| Item | Game | Ours | Mark |
|---|---|---|---|
| Sound: cursor move | 7 | 7 (`CoursesStep`, :1077) | **Same** |
| Sound: a vote | 68 `SE_UI_CRS_VOTE` (online) | 68 | **Same** |
| Sound: a vote taken back | 6 | 6 | **Same** |
| Sound: each hop of the light | 69 `SE_UI_CRS_ROULETTE` | 69 | **Same** |
| Sound: the stop | 70 `SE_UI_CRS_ROULETTE_DECIDE` | 70 | **Same** |
| The online countdown (65-67) | Shows for the last 10 s | The same digits and sounds, with more time and a page at a time (doc 102 section 8.8) | **By design** |
| Course movies | Each button its course's movie | Each tile its band of the cup's movie | **Same** (doc 102 section 8.3) |
| The light on the list | `gold_parts` turning (`gold_loop`: a full turn every 49 frames) over the row | A gold border on the row, still | **Different**: missing the turning gold |
| The light's slowing | Code, not `stop_position` (see "Timing" below) | The game's code since `w/fe-feel` | **Same** (was our own curve, 3 frames a hop at the start) |
| The drawn row's flash | `decision_color`: the name darkens and back over 50 frames | A 50-frame cosine on opacity (`front_end_page.cpp:1917`) | **Same** in timing; ours fades the row, the game darkens the name's colour |
| Voting | One picker offline | Everyone; Y votes at random | **By design** |
| Vote to the race | 180 frames after the stop | 180 (`kRouletteToRace`) | **Same** (was 160) |

## Arenas

The same page and code as Courses with the 10 arenas (two cups of five; `Battle()`, `CoursesStep`, :1066), so the
same marks. Up / down wrap in a cup, left / right go to the other cup.

## The return after the results / Quit

The results and the Next Race / Quit menu are the game's own (`Pages::VSRaceEnd`, doc 14), so their sounds and
animations are the game's. Then the game would go to its menu sections; ours comes back to section 0x54 (`SetNextSection`
hook, doc 102 section 1.2).

| Item | Game | Ours | Mark |
|---|---|---|---|
| Results, Next Race / Quit | The game's | The game's | **Same** |
| Next Race, courses Choose | The game's course pick (section 0x4B) | Our Courses, votes cleared | **Same** in flow |
| Next Race, In order / Random | The next race at once | The next race at once (`nextNow`) | **Same** |
| The series' end, or Quit | The game's menus | Our Join page, last time's rules kept | **By design** |
| Music on the way back | 85 again with the section | 85 again with the section | **Same** |
| The page coming in | The game's page slides in | Our page-in (fade and 120 dp slide) | **Different** (see the page change below) |

## Every page: the page change

The thing the eye and the thumbs notice most, on every page.

| Item | Game | Ours | Mark |
|---|---|---|---|
| **A on OK to the page change** | The button plays its OK animation; the page changes after the button's delay (`Menu::LoadNextPageWithDelayById`, the `delay` argument: `menu_extra_players.part.h:128`) | The page changes the same frame (`TryStart`, `ToCharacters`, :1460) | **Different** |
| **Presses while a page comes in** | Dropped until the new page's controls are in | Live from the next frame (only the first 30 frames of a section visit are dropped, :2288) | **Different**: a second A meant for Go picks a character; A mashed after the last drift votes for whatever course the cursor is on |
| **The old page going out** | Its controls slide out (`UIControl::SetPositionAnim`; `fade_out` 11 frames per button group; doc 102 8.1: "the old page's buttons slide out as the new ones slide in") | Cut at once | **Missing** |
| **The new page coming in** | Its controls slide in from the side (`SetPositionAnim`), no fade | Whole page fades from 0 and slides 120 dp over 11 frames (`kAnimPageIn`, `front_end_page.cpp:2043`) | **Different** |
| The karts between pages | Stay put (`DriverModelControl` +384 flag) | Stay (one page) | **Same** |
| Back plate on B | Lights | Lights (`Animate("back", kAnimOk)`) | **Same** |

## The fixes, ranked

First the ones the user would notice most at an event. Sizes: small (under a day), medium (1-3 days), large (more).

| # | Fix | Why it matters at an event | Size | From the game's code or data |
|---|---|---|---|---|
| 1 | **Drop presses while a page comes in**, and **change pages after the OK's delay**, not on the same frame | Twelve people mash A. Today a double A at Go picks a character, and A mashed after the last drift votes a course nobody chose | Small | The OK animation's length (`text_light_01_ok`, 31 frames) as the delay, as `LoadNextPageWithDelayById` gets it; drop presses for the page-in's length |
| 2 | **Page hand-off: the old page slides out while the new one slides in**, no opacity fade | Every page change looks like a cut, the clearest "not the game" moment | Medium | `fade_out` / `fade_in` (11 frames each) and the slide's distance and timing from `UIControl::SetPositionAnim` (the numbers want one look in the game's code, or a 60 fps capture of the game's pages) |
| 3 | ~~The crowd stream 86 when Characters & Vehicles opens~~ **Wrong, taken out Dec 27** | 86 is the opening fanfare of a Grand Prix or time trial (our races open with 89). The game only prepares it there; ours played it over the menus' music at every opening, nothing stopped it, and a second opening pushed the menus' music off for good (the player holds two): playtest notes 7, 10, 19 | | The music log (`music_log.cpp`) tells prepared from playing; FEDEMO and FEMUSIC fail if our pages play 86 |
| 4 | **The roulette's turning gold** (`gold_loop`, a turn every 49 frames) and the game's slowing (`stop_position`) | The vote's big moment; ours is a still border | Small | `common_w058_vote_gold_loop`, `stop_position`, `select_gold_parts` |
| 5 | **The vehicle arrows light on a press** | Every vehicle change, every player | Small | `yaji` arrows' `chara_light_01` / `02` (the game's arrow buttons) |
| 6 | **One stray B shouldn't send 12 players back**: on the character step, B by one player could need a second B, or only the picker | A stray B undoes everyone's place on the page | Small | (behaviour, ours) |
| 7 | (Rules' options done Dec 28; OK, Go and Join's buttons not) **The focus frame's scrolling check** (`fuchi_pattern`) | Small constant motion: part of the "soul" (doc 102 8.1) | Small | `fuchi_check_loop`'s RLTS track: 5 tiles over 200 frames |
| 8 | **Unfocused buttons at 0.9 and darkened; `select_to_free` when focus leaves** | The game's depth between the focused and the rest | Small, but a look change | `free`, `select_to_free` (`color_down` 100, 5 frames). Needs the user's eye: doc 102 kept our look on purpose |
| 9 | Check the title text's change against the game's band, and whether the lobby rows wrap in the game | Small details | Small | A capture of the game's pages |

## Timing: ours against the game's (Dec 22, `w/fe-feel`)

The user: the pages feel "too snappy", and the roulette doesn't bounce around properly. In frames at 60 a second. The
game's numbers come from its code (the USA addresses, in the translated sources) and its BRLAN files; ours from
`front_end_page.cpp` and `menu_front_end.part.h`.

**The vote roulette** (`0x80612DC8` starts it, `0x806123C8` steps it once a frame; constants `0x80891E30`-`0x80891E48`):

- The light starts on the list's first row, 0.3 rows a frame. Each frame its place gains the speed and the speed drops
  by 0.001, down to 0.03 at the least.
- Each new row lights (the entry's anim group 4) and plays 69.
- Once the speed is under 0.05 (after 250 frames, about 4 s, some 44 rows down) the light stops on the drawn row the
  next time it gets there. Then 70 plays, the row's `decision_color` starts, and 180 frames later the race.
- So the light goes **round the list many times** whatever the vote count: 6 votes about 7 times, 2 votes about 22. It
  starts fast (a row every 3-4 frames), and by the end it is one row every 20-33 frames.
- Ours was `2n + win` hops on a curve: 2 laps (12 hops for 6 votes, 2-5 for 2), starting at 3 frames a hop, which is why
  it looked like it barely moved. Ours is now the game's code above (FEDEMO, 6 votes: 48 hops, then 70, then the race).
- `stop_position.brlan` (190 frames) has no keys that move anything: the movement is all in the code.
- The game's own vote is online only, so there is no capture of the game's roulette. The strip is ours
  (`D:\mariokart_8_player\fe-fidelity-out\fe-feel\roulette-strip.png`, every 20 frames: the light runs round the list, the preview following, and stops on the drawn row at about frame 380).

| What | Game | Ours | Mark |
|---|---|---|---|
| Roulette: first hop / last hop | 3.3 / up to 33 frames | Same | **Fixed** (was 3 / about 22, 2 laps) |
| Roulette: stop to the race | 180 | 180 | **Fixed** (was 160) |
| Held direction repeat | Once, then at 15 frames held, then every 15 (`0x805D4968`) | Same (`PadPresses`) | **Same** |
| Cursor move response | The press's own frame | Same | **Same** |
| Button select (grow + light) | 0.9 to 1 in 3 frames, light gone at 25-30 (`w004 free_to_select`) | The same keys | **Same** |
| Button OK animation and the delay to the page change | 31 (`text_light_01_ok`; the button's delay to `LoadNextPageWithDelayById`) | 31 (`kOkDelayFrames`) | **Same** (doc 108 fix 1) |
| Page out / gap / in | about 11 / 3 / 11 (measured, every 3rd frame) | 11 / 3 / 11 | **Same** (fix 2) |
| Input ready after a page change | When the new page is in | 39 (`page_change::kChangeFrames`; 25 as a page first opens) | **Same** (Dec 28) |
| Arrow press | 31, light gone at 28 (`w134/w135 ..._ok`) | The same keys | **Same** (fix 5) |
| Join box fill | `entry_light`: white flash 255 to 0 over 8 | 8 | **Same** |
| Join stripes | A tile per 25 frames, loop 24 (`borderline_loop`) | Same | **Same** (`9f6b538`) |
| Reconnect window open / close | Its BRLAN keys | Same, 60 Hz clock | **Same** (`5cad0e0`) |
| Title change | The old one fades out in 10, the new one in, in 10 | Same | **Same** (Dec 28, measured) |
| Panel and kart arrival on Characters & Vehicles | The game's page shows one player's models | None of our own; the model as it loads | **Please playtest**: no game page with the same layout |
| The drawn row's flash | `decision_color`, 50 | 50 | **Same** |

Apart from the roulette, nothing we measured was faster than the game's. If the pages still feel quick, the likely
places are the ones without a game page to compare (the stacks page's stage steps, which change in place with no page
change), so **please playtest** and say which press feels too quick.

## Not checked

- (Measured since: "The page change, a row at a time" below.) **The page change's exact numbers in the game** (the slide's distance and timing, the OK delay in frames): from the
  layouts and our hooks, not timed in a run. SNDREF's log has the page order but no times.
- **SNDREF and FEDEMO don't finish on today's build.** SNDREF stays on the character page (its scripted moves log no
  7, its A and B alternate 8 and 6); FEDEMO stays on Characters & Vehicles after player 4 lands on the Mii card and takes
  a Mii (the script predates doc 106's grid). Their sound lines up to there are what this doc uses. Both checks need
  their scripts brought up to date: a follow-up, not done here.
- **Sound 1080** started once in FEDEMO, from nothing our page asks for (perhaps a model's or the kart's); not traced.
- Whether the game's Rules rows wrap top to bottom; whether the title animates; a Mii's voice on its pick.
- The two-display page (Screens) has no game page to compare.
- Nothing was heard: sounds are by id from the logs and code, not by ear.

## The page change, a row at a time (Dec 28, 2026)

Every frame of the original's Characters to Vehicles change was looked at. Its rows leave and arrive one after another; ours
moved the whole page as one, and showed the new title before the old page left. Now, in `page_change.h` (the numbers, with a
test) and `front_end_page_change.part.h` (the RmlUi side):

- An item moves one page width in 10 frames at an even speed, after its row's delay: 0, 1, 2, 4, 6, 9 for up to six rows,
  the original's. Pages with more rows share the nine frames.
- Forward the top row goes first, both ways. Back is the mirror, the bottom row first (from the game's code; not in the
  recording).
- The new page starts when the old one's last row has gone, so a moment with only the backdrop is right.
- The old title and the band's words fade out in 10 frames, then the new ones in. Back stays; where a page has none it goes
  between the two.
- Join to Rules and back is a page change like the others. Two TVs change together (TV 2 used to cut).
- Which row an item is in comes from where it is on the page (`RowsOf`), so a page's new parts need nothing here.
- A change takes 21 to 39 frames, by the rows (it was 25). Presses are dropped until the page says it is done
  (`page_change::g_done`), 39 at most.
- A press that changes the page is the last one read in its poll: another player's B with it no longer takes them out of Join
  (FEMUSIC has it, both orders, from Characters and from Screens).

`MKW_FRONT_END_PAGE_ROWS=0`: as before. The log has a line for every change: the rows, the frames and the longest time
between two drawn frames.

## Into and out of a race (Dec 29, 2026)

Measured in captures at 60 fps, 4 players on one TV. The original's fade is `EGG::ColorFader` (20 frames, straight line); a
section change waits for it (`SectionMgr::RequestSceneChange`).

| | The original | Ours before | Ours now |
|---|---|---|---|
| Menus out | rows slide off to the left from the fade's first frame, the title fades, all of it dims | the page gone in one frame, then the flag alone fades | as the original |
| Under that fade | nothing else | the game's hidden Controller Registration page, from the 12th frame | hidden |
| Menus in | the page slides in dimmed, under a 20-frame fade in | the title, then the rows, at full brightness over black | as the original |

- Leaving (`front_end::Leaving`): the race or the ceremony is asked for and section 0x54 is still up. The page is not drawn
  anew (the start has already moved the players to their seats): its rows go as in a page change, with no page after them. Its
  document closes when the fade has covered it.
- The dimming is the game's own fade value of that frame (`front_end::Cover`: RKSystem's scene manager +84, its fader +36, the
  alpha at +19), as a brightness filter on the page: our layer is drawn over the fade. It holds for every way in: the
  standings, Cup is over, Join.
- No time is added: the fade starts on the same frame as before.
- `MKW_FRONT_END_COVER=0`: as before. `MKW_TEST_COVER_SHOTS=1` with `MKW_CAPTURE_DIR` saves every frame of each fade.
- Left out: the original's course view with the race's name (section 0x1A) before the race.

## What a control's groups play (Dec 28, 2026)

A `.brlan` has keys for panes its control never animates: the `.brctr` binds each animation to a **group** of the layout, and
only the group's panes move. Reading the `.brlan` alone gave three wrong rows above. For our buttons:

| Control | Loop | SelectIn | OK |
|---|---|---|---|
| `VSSettingRadioOption` (`w024_rule_icon`) | `fuchi_pattern` | `text_light_02` | `text_light_01` |
| `VSSetting`, the OK buttons (`w004_menu`) | `fuchi_pattern` | `text` (the words pulse) | `text_light_01` |
| `CharacterSelect4_0` (`w006_chara`) | `fuchi_pattern`, `ok_fuchi_pattern` | `chara_light_02` | `chara_light_01` |

Our options and buttons play the small light (`text_light_02`: the words in white, 1.06 their size, fading over 30 frames)
when moved onto, and OK's wide one (`text_light_01`) when A is pressed on them. Still different: the game's buttons have no
light on a select, only their words' pulse.

**Screens to Characters at 12 players (4o20, Dec 28, 2026).** It skipped 3 to 7 frames the first time a PC showed a model. Timers inside
the slow pass on aurora's render worker: 78.4 of its 78.7 ms (128.6 of 128.9 in another run) was a wait for one shader pipeline met for
the first time. The models' small pictures wait on purpose: a draw left out would stay missing (B16). A PC met each model once; its own
cache had it ready at the next start.
Fix: the shipped shader list has them (2,172 to 2,224 recipes, about 100 more builds of 4,340 at the first start; doc 55, "Growing the
shipped list"). Nothing waits on the page any more. Same pictures: the page's game layer and 8 frames of a 12-screen race are identical.

| Longest gap, frames | Runs |
|---|---|
| Old list, no caches | 3.9, 4.0, 7.0 |
| New list, the game's normal priority | 2.0, 2.1, 2.2 |
| New list, below normal priority, busy PC | 2.1 to 2.8 (one 4.1) |

**Left:** one dropped frame on this page with no pipeline wait (the other pages are at 1.1). A PC that has shown the models before has it
too (1.9 to 3.6), though three early runs that evening had 1.1. Not named yet; the PC was busy with downloads, so time it on a quiet one.
One collecting run (everyone's models at once, below normal priority, beside another game) went 211 frames between two drawn ones: the
render worker's ends of frames took 200 to 300 ms, no pipeline waits. Its log doesn't say more.
The timers: `notes/front-end-3/pipeline-wait-timers.patch` (beside the repo, for aurora).
