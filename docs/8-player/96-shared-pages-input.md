# 96. Everyone drives the shared menu pages (L7, Dec 13, 2026)

**Status:** built on `w/shared-pages-input`; headless check SHARED7. Real pads need a playtest.

The user's decision of Dec 12 (doc 92 section 6, question 5): on the shared menu pages any player 1-12 moves the
cursor and chooses, Back included, on one screen too, not only player 1.

## 1. How the game decides who drives a page

Each page keeps the players it takes input from, one bit a player: Page +1728 (`GetPlayerBitfield`) and +1724
(`GetActivePlayerBitfield`). Its buttons take that mask (`PushButton::SetPlayerBitfield`, `UpDownControl::
SetPlayerBitfield`). Found in the USA code, Dec 13:

| Pages | Mask | Who drives |
|---|---|---|
| CharacterSelect, MultiKartSelect, MultiDriftSelect, MultiTeamSelect (OnInit / OnActivate) | every menu player | each of players 1-4 has their own cursor |
| MainMenu, MultiPlayer, VSModeSelect, BattleModeSelect (OnInit writes 1) | player 1 | player 1 alone |
| CupSelect, CourseSelect, VSSettings, VSTeamsView (constructor's value, not changed) | player 1 | player 1 alone |

So in the game's own 2-4 player modes only player 1 drives the shared pages; players 2-4 press and nothing happens.
The game's way for "more than player 1" is a per-player cursor, which the shared pages don't have: they have one
cursor, player 1's.

## 2. What was built

On a shared page of a 5-12 player game's menus, every joined player's input goes into port 1's status in the pad
read (`input/pad.cpp`, after the join routing; `menu_shared_pages.part.h`), before the game reads it. The game then
takes it as player 1's press through its own path: the same cursor, sounds and Back.

- **Pages:** VS / Battle (128), Solo / Team Race (114), the VS rules (115), Check Teams (116), Balloon / Coin (117),
  the battle rules (119), Cups (110), Courses (111), the battle cups and arenas (120, 121), and Start Race (75).
  The battle page ids 119-121 follow the game's page order; only 117 was seen in a test run.
- **Input:** A, B, Start and the d-pad of every joined player (ports 2-4 and players 5-12), and their stick when
  player 1's is at rest.
- **Untouched:** 1-4 player games, the connect pages, the pick pages (their own cursors), a 9-12 game's pick round,
  and the race.
- **One log line a page:** `menu: shared page N: player P's press (buttons X) drives it`, for the first press from
  a player other than 1.

## 3. Check

`MKW_TEST_SHARED_PLAYER=N` (test switch): on the shared pages the menu boot's presses come from player N's controller
instead of port 1. Case **SHARED7** (12 players, N = 7): the log shows player 7's press driving pages 128, 114, 110 and
111, and the race starts. M8, M12, TEAM12 and B8 pass.

## 4. Not tested (needs a playtest)

- Real controllers: two players pressing at once (the presses combine, so opposite directions cancel or both
  happen), and a player holding a direction while another presses.
- Back (B) from a shared page by player 5-12 (same path as A, not run).
- The battle rules, battle cups and arenas pages (ids 119-121, from the game's page order, not seen in a run).
