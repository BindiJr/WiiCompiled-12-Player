# 104. Miis on our own front end (study, Dec 20, 2026)

Asked for: how can Miis be picked on our own Characters & Vehicles page (doc 102), by players 1-4 and by players 5-12,
without crashes? Today the page has 24 cards and no Mii card (the user's call, Dec 19: `kCards` in
`menu_front_end.part.h`, `kCardArt` in `front_end_page.cpp`), leaving one empty spot in the 5-wide grid.

Research only: no game code changed, no test run. Builds on [90](90-mii-audit.md) (how Miis work, and the Dec 12
milestone that let players 5-12 be Miis on the game's own pages). USA addresses (the generated code) unless marked PAL.

**Short answer.** The game's race side already holds 12 Miis; only four things stop at four, and none of them is the
crash. The crash is one rule broken: **a racer with a Mii character id must have a Mii loaded in its slot of the Mii
store**. Our page currently never loads one, for any player (it does not run the game's character page), so a Mii
card today would crash players 1-4 as well as 5-12. The Dec 12 milestone already has every piece needed (loading a
Mii into a slot, the Mii's character id, the name, the face picture); our page needs them wired to a card, a chooser
and the race start. Recommendation: **option B**, all 12 players, at most 4 Miis a game, a face picture on the card
(3D figure for players 1-4 only), about 2 days.

## 1. Why a Mii on racers 5-12 crashes, and what is sized for 4

| Storage | Size | Who uses it | Limit? |
|---|---|---|---|
| Mii store: MiiGroup at SectionParams +392 | **12** slots, faces (48 and 32 px) allocated for all (`SectionParams::__ct` 805CD184) | Menus; copied into the race | No |
| Copy into the race: `SectionParams::CopyMiisToRacedata` (805CDBFC, PAL 805E39D8) | Loops **12** slots, skips empty ones, slot r into menu racer r | The race | No |
| Racer's own Mii: menu scenario racer (240 bytes each), a 184-byte Mii | **12** racers | Race head model, name tag, results | No |
| Race head model: `MiiHeadsModel` (807CB874), made per racer by `DriverController::LoadModels` | Per racer | Race | No (memory, see 2) |
| Name tags (807E5A1C), results rows (`FillName` 807EACCC), award scene | Read the group by racer, bounded by its 12 | Race | No |
| "Which Mii each player chose": SectionParams +340 | **4** | The game's Mii page (96) only | Page memory; ours replaces it |
| Menu figures: `MenuDriverModelMgr` entries 24+2p, 24+2p+1 (outfits A/B), Mii data +68[p], head +72[p] | **2 x count**, count = 4 on our page | Menu 3D figure | **Yes**: no room for players 5-12 |
| Mii voices: table at the voice manager +16992, counter unchecked (`CharacterActor::Link` 8085F66C) | **4** | Race and menu voices | **Yes**: a fifth Mii writes past it |

**The crash** (measured in doc 90: a build forcing Mii id 30 onto racer 5): the racer's Mii is empty (valid byte
+164 = 0), so its head model has no face and the race crashes loading (or never starts with no Mii in the game at
all). Nothing about racer 5 being "player 5" matters; an empty Mii on racer 1 would do the same.

**Where the copy happens.** Offline, `CopyMiisToRacedata` is called only by the game's character page:
`CharacterSelect::OnButtonDriverClick` (80823548) and `CharacterSelect::OnDispose` (808244DC, unconditional).
Our page replaces that page's input; whether its `OnDispose` still runs when our Start tears section 0x54 down is not
checked. Either way our race start must **load each Mii into slot r (the racer's index, not the port) and call the
copy itself**; the copy is idempotent, so calling it twice is harmless. Slots holding a Mii under a racer with a
normal character are harmless (the game itself loads players 1-4's Miis at `CharacterSelect::OnInit` whatever they
pick).

**The guard.** Doc 90's guard (`SetRacePicks`, a Mii id with no Mii races the weight class's starter) sits in the
game-pages path. `WriteScenario` (our race start) needs the same check, so a Mii pick whose slot failed to load can
never reach the race.

## 2. Widening the limits, or working around them

- **Mii store, copy, race:** nothing to widen. Already 12. Doc 90's checks on Mark: MIIP5 (racer 5 a Mii at 8
  screens), MIIP5X12 (players 1 and 5 at 12 screens), MIIP5B / MIIP5C (battle, Coin Runners), MIIP5R (results with
  face and name). The end-of-cup award scene is still unchecked.
- **Voices (4):** the cap. The game's pages refuse a fifth Mii (`kMaxLocalMiis`, the cancel sound); our page does
  the same. Lifting it means redoing the parked `parked/mii-voices` work (hooks PAL 80866198 entry copy,
  80869118 Mii-select set, 808691FC reset, with a side table) for 12. That branch is from before the Dec 11 history
  rewrite: **read it for notes, never merge it**. Medium.
- **Race memory at 12 Miis:** a head model and face per Mii racer, estimated 40-100 KB each over an ordinary
  character (not measured), from the race heap; 216-737 KB was free at 12 screens. Four Miis should fit; twelve may
  not. Measure before lifting the cap; if short, the face textures go to MEM2 as Lakitu and the Boos did. **The
  risky part.**
- **Menu figures (2 x 4):** see section 4.
- **"Guest Miis only"** does not lift any limit: a guest is loaded into the same slot (`MiiGroup::LoadDefaultMii`
  805D9E64 instead of `LoadOfficialMii` 805D9D94) and costs the same in the race. Its use is elsewhere: the six
  guests are always there, so an event PC whose console has no Miis still has a list. Keep both: the console's
  Miis, then the six guests (as Dec 12's chooser).

## 3. Picking a Mii on our page

- **The card.** The empty 25th spot of the 5-wide grid becomes one Mii card (art `mii_suit_a`, already in
  `kCardArt`). In the 12-wide two-row grid (`kPairOrder`) it goes last on the second row (or as a 13th column if
  that reads better: a mockup first, per the one-grid rule). One card, not the game's two outfit buttons.
- **The chooser.** A on the Mii card opens a strip **in that player's own box**, not a shared page, so 12 players
  choose at once: the Mii's face and name, left / right steps through the list, A takes it, B goes back to the
  cards. Up / down picks the outfit (A or B, the game's ids +0 / +2). Everyone sees the same list in the same order;
  each player has their own cursor; two players may take the same Mii (the game allows it: each racer gets a copy).
  The list: the console's Miis (`MiiManager` +724, PAL 809BD710; up to 100), then the six guests. A long list wants
  a faster jump (L / R by 10) rather than a grid; event PCs will have few.
- **While choosing:** the Mii is loaded into the player's own slot, so the face, name and character id are the real
  ones. Slot = the player's join rank (`JoinRank`: racer r); because a join or leave can shift ranks, Start reloads
  every Mii pick into slot r right before the copy (a load is cheap).
- **The pick:** character id from the Mii's size, sex and outfit (`MiiCharacter`, the game's 8084E7CC: small 24,
  medium 30, large 36; +1 female; +2 outfit B); the vehicle page uses that id's weight class, as any character.
- **The cap:** a fifth Mii in the game is refused (the cancel sound, the box says "4 Miis at most"); counted over
  joined players only.
- **The name:** the Mii's name for the box and the race tag. Our RmlUi page needs it as text: read the UTF-16 name
  from the loaded Mii (offset to confirm during the build) rather than the game's message 9501 path the old pages use.

## 4. The Mii's figure on our page

- **Players 1-4 (ports whose model is one of the game's four):** the game already has the parts. Our page's
  `MenuDriverModelMgr` is made with count 4, so entries 24-31 (two Mii models per player) exist. The game's own
  rebuild after the Mii page, 8084E20C (PAL 80831534; called from `MiiSelect::OnButtonClick` 8082B914) takes
  (mgr, player, Mii), stores the Mii at +68[p], and rebuilds that player's two Mii models only when the current
  section is 0x54, which ours is. Then `SetPlayerCharacter` with the Mii id points the slot at entry 24+2p(+1).
  Our page's model p is port p, so this fits ports 0-3 directly. To confirm: how `SetPlayerCharacter` (8084D9D8)
  maps a Mii id to the player's entry.
- **Players 5-12 (the banks):** no Mii entries exist for them (the array is 24 + 2 x 4), and `menu_models.part.h`
  skips ids 24+. They need per-player copies built by the game's Mii builder (8084DDD8, PAL 80831100 inferred) on
  a heap of their own: exactly the pattern of `w/fe-model-copies` (shared note `fe-own-model-copies.md`), which
  builds per-player character copies for two players on one character. A Mii copy is that plus a MiiHeadsModel;
  memory per copy unmeasured (guess 40-100 KB with the head). Do it **after** that branch is in, on its heaps, as
  its own task.
- **Until then: the face.** Every player on a Mii shows the Mii's face where the figure goes (and in the chooser).
  The face is the Mii store's 48 px picture; our RmlUi page can show game textures only through
  `register_copy_texture` (EFB copies), so the face needs a small path that decodes the guest texture into an RGBA
  image the page can use. Half a day. Same face for all 12, so the page looks the same for everyone in phase B.

## 5. Options

| | What | Cost | Risk |
|---|---|---|---|
| **A** | Mii card for players 1-4 only (racers 1-4); players 5-12 get the cancel sound on it. Game's 3D figure for 1-4. | ~1 day | Low. But at events, 8 of 12 players see a card they can't take |
| **B** | All 12 players, at most 4 Miis a game. Card, chooser in each box, slot load + copy + guard at Start. Face picture for everyone; the 3D Mii figure for ports 1-4 can follow as a small step | ~2 days | Low-medium: the race path is measured (doc 90); new is our Start's load and copy, and the face texture path |
| **C** | B, then no cap and 3D Miis for all: voices widened to 12, Mii model copies for 5-12, race memory at 12 Miis measured (MEM2 faces if short) | B + ~1-2 weeks | Medium-high: race memory at 12 screens; menu heap room for 8 more Mii copies; depends on `w/fe-model-copies` |

**Recommended: B now**, then C's three pieces as separate backlog rows in this order: voices to 12 (small-medium),
race memory at 12 Miis (time-boxed), 3D Mii figures for 5-12 (after `w/fe-model-copies`). B keeps the empty spot's
meaning simple for the user (one Mii card, everyone can use it) and reuses code the game's pages already proved.

## 6. Plan for B (for the worker who builds it)

Files: `menu_front_end.part.h` (card, step, chooser state, `WriteScenario`), `front_end_page.cpp` (card 25, the
chooser strip, the face), `menu_front_end_models.part.h` (ports 1-4's figure, optional). Move the Mii helpers out
of `menu_character_select.part.h` into a shared part (or call them) instead of copying: `LoadExtraMii` generalised
to slot r, `MiiCharacter`, `ConsoleMiis`. Coordinate with the owners of `w/fe-own-pages` (same files).

1. Card 25 (`kCards` gains `{0xFF, ...}` placeholder for "Mii"; the grid's 25th spot), A opens the chooser.
2. Chooser per port: index, outfit; load into slot `JoinRank(port)`; name and face shown; A takes, B back; cap 4.
3. `WriteScenario`: for each player on a Mii, reload into slot r, set the character id from the loaded Mii; if the
   load failed, the weight class's starter (log line as doc 90's); then call `CopyMiisToRacedata` (PAL 805E39D8).
4. Test case `FEMII` (`MKW_TEST_FRONT_END` with a rule to put port 1 and port 6 on Miis, guests): the race at 12
   screens loads, racers 1 and 6 are Miis with their names; and `FEMII5` (a fifth Mii is refused). M12 and FE12
   still pass.

Not covered by B: Mii voices for a fifth Mii, 3D figures for 5-12, the award scene with a Mii, a console with 100
Miis (list speed).

## 7. Option B: built (Dec 21, 2026, `w/mii-plan`)

- Card 24 is the Mii card (5 x 5 grid; the 12-wide grid's third row). A on it opens the chooser in the player's
  box: `< name > A`, left / right through the console's Miis then the six guests, up / down outfit A / B, A takes it,
  B back to the cards. A fifth Mii in a game gets the cancel sound. `MKW_FRONT_END_MIIS=0` hides the card.
- The Mii shown is loaded into the player's slot (join rank) of the Mii store; Start reloads each Mii pick into its
  racer's slot, writes the character id (size, sex, outfit), and calls `CopyMiisToRacedata`. Players 1-4's
  characters also go into SectionParams +300 so the picks' Mii count sees them.
- **The face:** RFL draws a Mii's face and copies it from the EFB into the store's texture, so guest memory holds
  zeros; the page shows it through aurora's copy of that destination (`register_copy_texture`), as the 3D models.
  The address: `MiiGroup::GetMiiTexObj` (texture object at group +8[kind] + slot x 36; ready flag +32).
- The name: RFLAdditionalInfo's name at Mii +104 (confirmed: the test console's guests read "no name").
- Not done in B: the 3D Mii figure (no model for any Mii player; the face shows instead); Mii voices on the page.
- Checks (this PC): FEMII (players 1, 3, 6 guest Miis at 12 screens; racers 1, 3, 6 race as character 0x1E), FE12,
  FE8, FEMODELS12, FETEAM12, M8, platform and GX tests pass. Pick page at 12 players: game thread 2.2 ms with three
  Miis vs 2.1 ms with none, our page's part 0.25 vs 0.23 ms (not a quiet machine).

## 8. Option C part 1: Mii voices for 12 (Dec 21, 2026, `w/mii-voices`, doc 40 row 4i)

- **What was wrong:** CharacterActor::Link reads local Mii racer k's voice from the voice manager's 4-entry table
  (+16992). From the fifth local Mii on, it read the count after the table (+17056) and then the sound pools: a
  garbage voice or none.
- **Fix:** `eight_view_mii_voices.cpp` hooks the copy into the actor (PAL 80866198). Given entries 4-11's place, it
  gives the racer its own Mii's voice, the way Link already handles an entry of "none" (PAL 80869344). Entries 0-3 are
  the game's. Each Mii racer's voice is logged, and the race logs `front end: race Mii voices (racer:type): ...`.
- **Cap:** `kMaxGameMiis` in `eight_view_picks.h` is now 12. Our page, the game's own menus (`kMaxLocalMiis`) and
  SetRacePicks all read it.
- **Memory doesn't limit it:** with 12 Miis the race heap had 345 KB free, against 233 KB with 12 normal characters.
- **Check FEMII12:** 12 guest Miis at 12 screens. Every racer gets a voice of type 0-3, none silent.
- **Race time (Mark, 3 alternating pairs, MKW_PERF_STATS=1, 7 windows each):**
  - Busy ms/frame on average: 12 Miis 9.25, 12 normal characters 8.99. That is +0.26 ms (+3%), the same in every
    pair.
  - The gap is in the first windows of the race; the last windows match.
  - The voice hook runs only at race start (once per Mii racer), so the extra time is the game's own Mii racers
    (heads, faces), not this change.
- **Not tested:** a real console's Miis; picking with real pads; hearing the voices (the log shows the types only).

## 9. Option C part 3: 3D Miis for all 12 (Dec 21, 2026, `w/mii-3d`, doc 40 row 4k)

- **What a player sees:** a Mii player in any of the 12 spots gets their own Mii as a 3D figure: their Mii's head on
  the right body (size, sex, outfit). It stands on the character step and rides the picked kart or bike from the
  vehicle step on, like any driver.
  - The face picture shows while the chooser is open, until the figure is built, and with models off.
- **How:** every Mii player gets an own model, built in the copy heap that `w/fe-model-copies` gives each player
  (`menu_models.part.h`, `BuildModelCopy`). Players 1-4 take this path too, not the game's rebuild (8084E20C), so all
  12 are built the same way.
  - **The body** is built as the game's Mii builder builds it (USA 0x8084DDD8): the same BRRES handle calls with the
    Mii's character id. Entry 24 of the array is the model's template, and model +24 is set to the character, as
    `SetPlayerCharacter` sets it.
  - **The head** is a `MiiHeadsModel` (PAL 807DBD80: kind 5, the body's director, character - 24, the Mii), made as
    `MenuDriverModelMgr::__ct` makes players 1-4's heads. MiiManager +613 is set while it is made, as the game does.
  - **The slot:** the player's driver slot is set to the Mii's character and their model directly. Our code doesn't
    call `SetPlayerCharacter` for a Mii: it would point the slot at the game's Mii models for slot s, which are made
    for that slot's default Mii, and remake that slot's head.
  - **Drawing the head:** while the game's `MenuDriverModel::Draw` draws the slot, the player's head sits in the game's
    head array (+72) at that slot (`HeadSwap`). The game then shows and hides it with its body, as it does for
    players 1-4.
  - **Updating:** each frame, the heads update (vtable +12) along with the copies. Players 5-12's bank update no
    longer skips a slot on its own Mii model.
- **Riding:** players 5-12's kart archives (`LoadExtraKart`) take the game's 18 Mii names (`sa_mii_m` ... `lc_mii_f`,
  StaticR's table). Players 1-4 go through the game's own kart loader.
- **When a Mii changes:** opening the chooser drops the Mii model, because the slot's Mii is about to change under its
  head. The slot goes back to entry 0 meanwhile. A new Mii builds a new model once the chooser closes.
- **Memory:** a Mii model (body and head) takes about 13 KB of its 192 KB copy heap.
- **Time (Mark, pick page held 30 s, game thread median, two rounds each):** 12 characters 2.18 and 2.18 ms; 12 Miis
  2.29 and 2.30 ms. That's +0.11 ms. Our own page code is +0.04 ms of it; the rest is 12 heads.
- **Checks (Mark), all pass:** new FEMII3D (12 Mii players at 12 screens: every figure built with its head, riding,
  the race, back on the page), FEMII, FEMII12, FE12, FEMODELS12, MBCHARS, M8, M12.
- **Not tested:**
  - a real console's Miis (RFL_DB.dat);
  - real pads;
  - a player going back from the vehicle step to the Mii chooser repeatedly;
  - two TVs in person;
  - battle karts for a Mii, players 5-12 (the archive names are the same with `_BT`).
- **Out of scope:** Mii heads in the race (unchanged).

## 10. Why the 3D Miis looked flat (Dec 21, 2026, root cause; the merge 984beb6 was reverted by ccdc7a3)

The user's verdict on section 9: "they just look like the 2d" pictures, a head on a kart and no body. Pictures:
`mii-page/mii-3d-root-cause.png` in the notes folder (ours beside the game's own 3D figure).

**What the game does.** On its own pages, each player's driver model (body, head and kart) is drawn in 3D. It is lit
and shaded, and it turns on the turntable.

**What we did.** Section 9 built a real 3D Mii for every player: the body, the Mii head and the kart. The log
shows each one built and posed. But our page never put it on screen. `front_end_page.cpp` takes a player's model
picture only when `!front_end::OnMii(p)`:

    const uint32_t model = front_end::ModelShown(p) && !front_end::OnMii(p) ? front_end::ModelBuffer(p, &width, &height) : 0u;

That line came from option B (section 7), when a Mii had no model at all. With it, `model` is 0 for every Mii, so
the page keeps showing the two flat pictures it uses while a model loads: the Mii's face picture (`face`, RFL's
head-and-collar icon) and, from the vehicle step on, the vehicle's picture (`ride`). Together they look like a
flat head sitting on a kart. Section 9 never touched `front_end_page.cpp`, so nobody saw it.

- **No body on karts, a body on bikes?** There was no body on either. On bikes the vehicle picture sits lower, and
  the face picture's collar reads as a torso.
- **Flat, face-on heads?** They are the 2D face icon. Lighting, draw order and scale never came into it.
- **The game's own Mii models on our page** (MKW_TEST_FRONT_END_MII_GAME, check FEMIICMP) look the same, for the
  same reason. That is how the page, and not our model building, was found to be at fault.

**Why FEMII3D passed.** It read only the model code's log: built, with its head, pose 3. Nothing checked what the
page shows. The page logs nothing about which picture a player gets, so a model built but never shown passes.

**Fix plan (not written; waits for the user):**
1. `front_end_page.cpp`: let a Mii's model picture through once its own model is built (`ModelBuffer` and
   `PoseFits` already answer for Miis). The face stays while the model loads and with models off.
2. The page logs each player's picture once it changes ("front end: player N shows its model / its face").
   FEMII3D expects "shows its model" for players 1, 5 and 12, and forbids "shows its face" after pose 3.
3. Then the real look questions, at a size you can judge: whether the head is lit like the body, and whether it
   turns with the turntable. One bigger picture (2-4 players) from FEMIICMP before asking the user again.

**Not done:** a picture of the game's own Mii on a kart. The menu walk's `mii=1` doesn't reach the Mii page
(it pressed the Mii button from the wrong grid place and the game took Baby Mario), so the reference picture is
Toad on the same kart. The race (`fe-race`) shows Mii bodies on karts in 3D.

**Fixed (Dec 21, 2026, after the user's "Fix it"):**
- `front_end_page.cpp` now takes a Mii's model picture like any other player's. The face still shows while the model
  loads, in the chooser, and with models off.
- The page logs each player's picture when it changes ("front end: player N shows its model / its face / its face
  on the vehicle picture", "(Mii)" for a Mii). FEMII3D now expects "shows its model (Mii)" for every Mii player who is
  past the chooser. In that test, players 7 and 11 start in the chooser with no pad, so they correctly stay on their
  faces.
- What the model shows, now that it's drawn: a shaded body, arms and head, on karts and on bikes, turning with the
  turntable. Picture: `mii-page/mii-3d-fixed-closeup.png` (check FEMII3DPIC: 8 Miis at 12-player size, zoomed in, with
  two characters beside them). Nothing else needed fixing.
- Checks (Mark, 2c819c7), all pass: FEMII3D, FEMII3DPIC, FEMII, FEMII12, FE12, FEMODELS12, MBCHARS, M8, M12.
- Time (Mark, pick page held 30 s, game thread median, one round each): 12 characters 2.18 ms, 12 Miis 2.28 ms
  (+0.10 ms, as in section 9). Our page's own part: 0.127 vs 0.167 ms.
- Still not done: a picture of the game's own page with a Mii (the menu walk's `mii=1` misses the Mii button).
