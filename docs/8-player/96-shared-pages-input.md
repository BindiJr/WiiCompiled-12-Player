# 96. Everyone drives the shared menu pages (L7, Dec 13, 2026)

**Status:** built on `w/shared-pages-input`; headless check SHARED7. Real pads need a playtest.

The user's decision of Dec 12 (doc 92 section 6, question 5): on the shared menu pages any player 1-12 moves the
cursor and chooses, Back included, on one screen too, not only player 1.

## 1. How the game decides who drives a page

`Pages::Menu::OnControlsInitialized` (USA 0x8081F3F0) hands the page's player mask (its `GetPlayerBitfield`,
vtable +104; Menu +1728) to the page's `ControlsManipulatorManager` (+4) and to its buttons
(`PushButton::SetPlayerBitfield`). Each player in the mask gets a cursor of their own:
`ControlsManipulatorManager::CheckActions` (USA 0x805D63C0, PAL 0x805F0E94) loops over menu players 1-5 and reads
player p's input from SectionPad slot p's `ControllerHolder` (a press is the holder's own new-versus-last input).

| Pages | Mask | Who drives |
|---|---|---|
| CharacterSelect, MultiKartSelect, MultiDriftSelect, MultiTeamSelect | every menu player | each of players 1-4 has their own cursor |
| MainMenu, MultiPlayer, VSModeSelect, BattleModeSelect (OnInit writes 1) | player 1 | player 1 alone |
| CupSelect, CourseSelect, VSSettings, VSTeamsView (constructor's value) | player 1 | player 1 alone |

So in the game's own 2-4 player modes only player 1 drives the shared pages. Widening the mask would give every
player a cursor of their own on these pages, which the game never shows; the shared pages keep one cursor.

## 2. What was built

On a shared page of a 5-12 player game, while `CheckActions` runs for the top page's manager (player 1 alone in its
mask), player 1's cursor reads the holder of the player who is pressing: SectionPad slot 0's holder is swapped for
the call, then put back (`menu_shared_pages.part.h`).

- **Players 2-4:** the game's own holders (SectionPad slots 1-3).
- **Players 5-12:** a menu controller and holder each (the maker in `eight_view_picks.cpp`, the same one players 5-8's
  pick round and reconnect screen use), updated with the game's holder update each frame a shared page is up
  (`Input::Manager::Update`, `race_input.part.h`). A holder drives only after two updates in a row, so a button
  held while the page opened isn't a press.
- **Who:** player 1 first; otherwise whoever has the cursor keeps it while they hold an input (so a held direction
  repeats), then the next player who presses. The pad read (`input/pad.cpp`) only notes who is pressing; no pad
  status is changed.
- **The game's own path:** the cursor, its sounds, Back, Start and the pages' handlers are the game's. The page sees
  player 1's cursor, as in the game.
- **Pages:** VS / Battle (128), Solo / Team Race (114), the VS rules (115), Check Teams (116), Balloon / Coin (117),
  the battle rules (119), Cups (110), Courses (111), the battle cups and arenas (120, 121), Start Race (75). The
  battle page ids 119-121 follow the game's page order; only 117 was seen in a test run.
- **Untouched:** 1-4 player games, the connect pages, the pick pages (their own cursors), a 9-12 game's pick round,
  the race, and a page whose mask has more than player 1.
- **Log:** `menu: shared page N: player P drives the cursor`, once a page for each new player.

## 3. Check

`MKW_TEST_SHARED_PLAYER=N` (test switch): on the shared pages the menu boot's presses come from player N's controller
instead of port 1. Case **SHARED7** (12 players, N = 7, a menu holder of ours) and **SHARED3** (N = 3, the game's port
3 holder): the log shows that player driving VS / Battle, Cups and Courses, and the race starts.

## 4. Not tested (needs a playtest)

- Real controllers: two players pressing at once (player 1 wins, else the first to press keeps the cursor until they
  let go).
- Back (B) from a shared page by player 5-12 (same path as A, not run).
- The battle rules, battle cups and arenas pages (ids 119-121, from the game's page order, not seen in a run).
- First version (Dec 13, morning): players' buttons were merged into port 1's pad status; replaced the same day
  (user: do it the game's way).
