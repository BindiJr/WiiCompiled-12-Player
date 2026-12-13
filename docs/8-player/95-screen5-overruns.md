# 95. Four-slot tables read for screens 5-12 (Dec 13, 2026)

**Status:** sweep done. The only overrun the logs show is the camera shake, fixed by B13 (`6d8b20c`). Three
smaller suspects are listed in section 3: the Effects::Mgr block is checked and dormant; the other two wait for a listen.

B13 found that `RaceCameraMgr::ApplyShaking` read a ClipInfo's 4 distances and the ClipInfoMgr's 4 frustums by
screen number, so screens 5-12 read past both tables. This doc asks whether other code has the same fault: a table
with one entry for each of 4 screens, indexed by a screen number of 4-11.

## 1. How the logs were swept

- **Logs:** every `console.log` from the last 14 days under `WiiCompiled12P\Logs`, `WiiCompiled8P\Logs` and
  `Programs\WiiCompiled\MergePlay\UserData\Logs`: 264 logs in all. By each log's last `race screens 4 -> N` line,
  50 are 4 screens, 1 is 6, 197 are 8 and 16 are 12.
- **Game warnings:** each `Active translated target: ... Warning` block, grouped by its real call chain (the
  backchain's saved LRs, not the "stack code refs", which mix in stale words).
- **Other messages:** every line matching warning, error, invalid, NaN, assert, out of range, overflow, mismatch
  and similar, with numbers and addresses masked. A message counts only when it appears in runs with more than 4
  screens and never in a 4-screen run.
- **New runs:** M12, B12, C12, MBBATTLE12 and SOLO12 with the B13 build, locally, on Dec 13. All five pass with no
  warning, crash or unmapped-memory line.

## 2. What the logs show

| Count | Screens | Site | Cause | State |
|---|---|---|---|---|
| 105 | 8, 12 | `RaceCameraMgr::ApplyShaking+0x110` < `Item::ObjBomb::OnKill` | A Bob-omb's blast shakes every camera: the 4-slot distance and frustum read (B13). | Fixed by B13 |
| 5 | 8, 12 | `ApplyShaking` < `Item::ObjKouraTogezo::OnKill` | The same, from a blue shell's blast. | Fixed by B13 |
| 1 | 12 | `ApplyShaking` < `func_80752820` < `obj_dossun_active_update` | The same, from a Thwomp landing (the B13 report). | Fixed by B13 |
| 1 | 8 | `ApplyShaking` < `Item::ObjBomb::OnKill` < `KillFromPlayerCollision` | The same, from a Bob-omb that hit a kart. | Fixed by B13 |
| 1 | 12 | `Lakitu::Player::LoadGraphics` < `CreatePlayers`, unmapped read of 0x524D4379 then a jump to 0 | Lakitu bank 2 ran out of memory on load. Not a 4-slot read. | Known: B33 / L1 (guarded, then solved) |

- **Every game warning in these logs comes from ApplyShaking.** All of them print `arithmetic.h:627 Object not
  valid.`, which is a square root of a negative number. ApplyShaking has one hook, so B13 covers every caller:
  Bob-ombs, blue shells and the Thwomp. No 4-screen log has the warning.
- **The other messages found only in 8-12 screen runs are not overruns.** They are the item-warning setup lines,
  the `[gx] vertex state copy` and `[draw-replay]` statistics (counted per run, not per screen), the perf sampler
  and `NANDOpen: FAILED` (a missing save file on a fresh test copy).

## 3. Suspects the logs can't show

A read past a table logs nothing unless the value it reads trips a check. So the per-screen tables were also checked
in the code.

- **The frustum accessors.** `0x80783758` and `0x807838D4` (USA) index the ClipInfoMgr frustum table (+0x1C, 96
  bytes a screen). The only function that calls or inlines them is ApplyShaking, now fixed.
- **ClipInfo distances by screen (+0x0C + 4 x screen).** The known readers are ApplyShaking (B13) and
  `RaceBalloons::OnItemObjTargeting`. The second was already given the spectator passes' distances
  (`name_balloons.part.h`, Dec 5).
- **The open rows of doc 20.** Three are still open:

| Site (USA) | What it reads | Effect for screens 5-12 | Suggested |
|---|---|---|---|
| `Audio::CharacterActor::Update` 0x8085FE40 | `ReverbMgr` (`[0x809BDB90]`, 172 bytes): `+80 + screen x 28`, a float in one of 4 entries of 28 bytes at +60 | Reads 20-244 bytes past the object, in the next heap block. It only decides whether to stop a pending voice sound when the actor's `+1740` state is set. Read-only, and the effect is small. | **Most likely the next fix.** First find what fills the 4 entries (the setter at 0x806F999C writes the manager's +20 block through 0x80211CE4, not the entries). Then either give screens 4-11 an entry, as other objects were grown, or answer them from screen 0's. Needs a sound check by ear. |
| `Effects::Mgr::InitRace` 0x806785C4 and the draw helper 0x80679484 | An inline `[4][200]` byte block at `Mgr + 1720`, indexed by screen for screens below `Mgr+4` (now 8 or 12) | It would write over the Sub9d8 pointer at +2520 and past the 2548-byte object. That only happens while `Mgr+8` (the object-effect count) is not 0. Its one writer, 0x8067855C, is reached only through an indirect call. | **Checked Dec 13, 2026: dormant, no fix.** `Mgr+8` is a u16 count of object effects. The add function (PAL 0x8067C9E4, USA 0x8067855C; r3 = Mgr) appends to a list at +120. InitRace (PAL 0x8067CA4C, USA 0x806785C4; r3 = Mgr) and the draw helper (PAL 0x8067D90C, USA 0x80679484) loop over that count. **Method:** temporary hooks on the add function (after the call) and on InitRace (before it) read `Memory::Read16(mgr + 8)` and `Read32(mgr + 4)` (screens), logging once if the count is above 0 and once at InitRace when it is 0 (to show the check ran). Two rows in the hook table; a full LocalBuild. **Result:** in M8, M12, B12, C12 and SOLO12 InitRace logged count 0 (screens 8 / 12 / 12 / 12 / 1) and the add function never ran (MBBATTLE12 stops at the menus). The hooks were then removed (commit 8f6a334 on `w/effects-mgr-check` has them). Redo it if a course object with effects is suspected. |
| `Audio::SoundTriggerMgr::IsPlayerAheadOfOtherLocal` 0x807110B8 and `ApplyTrigger` 0x80711178 | The loop over local players stops at `+17` (4). For screens 4-7 the player's own position is never loaded, so a stale register is compared. | Shared sound-trigger zones can switch wrongly when players 5-12 enter them. Nothing is read past a table. | Run with `+17` = the screen count (the position buffer has room for 12), or skip the ahead test for screens 4-11. Needs a sound check by ear. |

## 4. What wasn't covered

- **The sweep is only as good as the playtests.** Items and objects that never came up in those races, or never
  tripped a check, are not in it. Most races were 8 screens; there were only 16 twelve-screen logs.
- **Battle at 12 screens** shows nothing in these logs. The B12, C12 and MBBATTLE12 checks are short.
- **No search covered the whole code for "index by camera screen" (camera +140 -> +104) or by `hudSlot`.** Doc 20
  is the audit of reads of the racer and screen counts. A table indexed by a screen number taken from somewhere else
  would only show up in a playtest.
