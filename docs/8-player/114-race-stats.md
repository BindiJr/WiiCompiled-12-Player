# 114. Race stats: what happens in each race, per named player (study, Dec 23, 2026)

Branch `w/race-stats`. Builds on [94](94-results-export.md) (results files) and [112](112-profiles-v1.md) (name tags).
The user's ask: "in race interactions, as many things as possible that wouldn't hurt performance ... for analytics later
on, or ridiculous stuff that can be mined to fuck with folks".

Section 1 is every stat worth having and where it comes from; section 2 the recorder's design and cost; section 3 the
files; section 4 the tag id; section 5 what step 2 builds first. Addresses are PAL (the map `projects/mkwii/MAP.txt`;
names are the community's). **Sure:** *high* = the game's own number or a function whose name and arguments are known
and used elsewhere in this repo; *medium* = the function is right by name, its arguments or a field offset still need
the probe run (section 5); *low* = a guess or a heuristic.

Section 1 is the study as written before building. **Section 5 is what was built and what the probe runs settled**; where
they differ, section 5 is right.

## 1. The stats

Three ways to get a stat, cheapest first:
- **End read (E):** a number the game already keeps, read once at race end (the doc 94 hook). Free.
- **Step sample (S):** one read-only pass over the racers once per race step (60 a second), inside a hook that already
  runs every step (`tv_tower.part.h`'s step hook). A few guest reads per racer: about 12 x 10 reads, well under 1 us a step.
- **Event hook (H):** a native wrapper on a game function that runs only when the thing happens (an item used, a kart
  hit). Costs nothing between events; a few hundred ns when it fires.
Never: a hook on a function that runs every step for every kart (UpdateOffroad, UpdateBoost, UpdateSlipStream ...). The
step sample reads the same state for a fraction of the cost.

### Per racer, per race

| Stat | Source | How | Exact? | Cost | Sure |
|---|---|---|---|---|---|
| Races, place, points, total | RacedataScenario::UpdatePoints (8052E950, doc 94) | E | exact | none | high |
| Finish time | RaceinfoPlayer +0x40 `Timer*` (doc 94) | E | exact | none | high |
| Lap times | RaceinfoPlayer +0x3C, lap split `Timer`s (seen in doc 94's dump; layout per lap to probe) | E | exact | none | medium |
| Character, vehicle, team, course, mode, player count, cc, mirror | race scenario (doc 94) | E | exact | none | high |
| Drift type (Classic/Modern) | KartStatus +0x14 bit 0x20 auto drift (guest_types.h), or the menu pick | E | exact | none | high |
| Name tag (id and name) | the front end's tag of the player (section 4) | E | exact | none | high |
| Distance driven | sum of the kart's speed each step (KartMove speed, +0x20 region; field to probe) | S | exact to the game's own speed | ~12 reads/step | medium |
| Race progress per lap | RaceinfoPlayer +0x0C completion (guest_types.h) | S | exact | in sample | high |
| Top speed | max of the same speed field | S | exact | in sample | medium |
| Time in each place, time in first, places gained/lost, worst place | RaceinfoPlayer +0x20 position, each step; a change is an event | S | exact | in sample | high |
| Offroad time | KartStatus state bit (Kinoko `KartState` offroad; bit to probe) or Kart::Movement::UpdateOffroad's speed factor < 1 | S | exact once the bit is found | in sample | medium |
| Boost time | KartStatus +0x4 bit 0x100000 (any boost; guest_types.h "seen") | S | exact | in sample | high |
| Mushroom boost vs mini-turbo vs pad | Kart::Boost type slots (Kart::Boost::Activate 80588DB0 has the type) | H | exact | per boost | medium |
| Mini-turbos (and super) | Kart::Movement::ReleaseMT (80582F9C); the charge says MT or SMT | H | exact | per MT | medium |
| Start boost | Kart::Status::ApplyStartBoost (80595AF8) | H | exact | once | medium |
| Tricks | Kart::Trick::Start (80575EE8), or KartStatus +0x8 bit 0x20 trick start in the sample | S or H | exact | tiny | high (the bit is checked) |
| Air time | KartStatus +0x1C airtime (checked) | S | exact | in sample | high |
| Wheelies | KartStatus +0x4 bit 0x20000000 (checked) | S | exact | in sample | high |
| Drafting time, and behind whom | Kinoko slipstream charge in Kart::Move (field to probe); "whom" = the nearest kart ahead within the slipstream cone when charging (ClipInfo positions, as the TV director reads) | S | time exact; whom a good guess | in sample, only while drafting | medium / low for whom |
| Wall bumps | Kart::Movement::ComputeWallCollisionSpeedFactor (8057B108) runs on wall contact | H | exact count of contacts (one bump can last steps: count rising edges) | per contact | medium |
| Kart bumps, with whom | Kart::Collision::CheckKartCollision (8056F7F0) runs every step: too hot. GMData vf OnKartCollision (battle 80538994 / coin 80539B30; the base one for VS to probe) gives both karts | H | exact | per bump | medium |
| Falls (off course) | Kart::Collision::ActivateOOB (80573B00) | H | exact | per fall | medium |
| Lakitu pickups | Lakitu::Manager::DoEnableRespawnAction (8071E734, already hooked in lakitu.part.h) / Kart::Movement::DoRespawn (80584334) | H | exact | per respawn | high |
| Distance to winner at the finish, average gap to the leader | completion difference at each finish / sample | S | exact | in sample | high |

### Items

| Stat | Source | How | Exact? | Sure |
|---|---|---|---|---|
| Items got, by type, with place when got | Item::PlayerRoulette::OnRouletteEnd (807BA2D8) or the step sample on Item::Player +0x8C item id going none -> X | H or S | exact | high (the fields are in guest_types.h) |
| Items used, by type (mushrooms, golden presses, stars, megas, bullets, thunder, blooper, POW) | Item::Player::UseMushroom (807A9D3C), UseGoldenMushroom (807A9F64), UseStar (807B706C), UseMegaMushroom (807A9E50), UseBullet (807A9AFC), UseThunder (807B7B7C), UseBlooper (807A81B4), UsePow (807B1B2C) | H | exact | high |
| Items thrown / dropped (shells, bananas, fakes, bombs, blue shells) | Item::PlayerObj::UseItem (80791910): the object kind in it | H | exact | medium |
| Blue shells sent, with sender's place and the target | the same, kind blue shell; target = Object::ShellTarget (guest_types.h) a few steps later | H + S | exact sender; target exact | high |
| Items lost to a hit (dragged or held) | Item::Player::LoseItemFromDmg (80798A30) | H | exact | medium |
| Items held at the finish | Item::Player +0x8C/+0x90 at race end | E | exact | high |
| Lightning: who used it, who lost items | UseThunder + the shrink damage on each kart | H | exact | medium |

### Hits

| Stat | Source | How | Exact? | Sure |
|---|---|---|---|---|
| Hit taken: victim, damage kind | Kart::Damage::SetDamage (805675DC): the kart's damage object and the damage type | H | exact | medium |
| Thrower and item of a hit | Item::Obj::OnPlayerCollision (807A3790) runs as an item meets a kart: the object (its kind, its owner) and the kart. Owner offset to probe (the object keeps its player like the shell keeps its target) | H | exact | medium |
| A hit only counts if it hurt | pair OnPlayerCollision with SetDamage on the same kart in the same step; an item that meets a starred kart is "blocked" | H+H | exact | medium |
| Place of each at the hit | positions from the step sample | S | exact | high |
| Self-hits | thrower == victim | derived | exact | medium |
| Star, Mega, Bullet kills | SetDamage with the star/mega/bullet damage kinds (ApplyStarDamage 80568718, ApplyMegaDamage 80569818, ApplyBulletDamage 80569024) and the kart that hit them (OnKartCollision) | H | exact | medium |
| Course hazards (Chain Chomp, Thwomp, cars, Goombas, fire) | their Apply*Damage (80568CB8, 80569774, 80568FA4, 80567FB4, 80568000) without an item owner | H | exact | medium |
| Blue shell hit: who, and who it passed | the blue shell's explosion hits (several karts): OnPlayerCollision with the blue-shell kind | H | exact | medium |
| POW: who used it, who dodged | UsePow, then Kart::Damage::ShouldReceivePOWDamage (8056754C) per kart | H | exact | medium |

### Battle

| Stat | Source | How | Exact? | Sure |
|---|---|---|---|---|
| Balloons taken, from whom, by what | GMDataBalloonBattle::OnItemCollision (80538770), OnKartCollision (80538994) | H | exact | medium (arguments to probe) |
| Balloons lost to falls | GMDataBalloonBattle::OnOOBCollision (80538BC0) | H | exact | medium |
| Coins taken from whom, coins lost | GMDataCoinBattle::OnItemCollision (80539A90), OnKartCollision (80539B30), OnOOBCollision (80539BE8) | H | exact | medium |
| Coins picked up | GMDataCoinBattle::OnObjectCollision (8053D8BC) or the score in the step sample | H or S | exact | medium |
| Final score, team score | race scenario totals at the end (doc 94) | E | exact | high |

### Mined later from the raw events (no extra recording)

Nemesis (who hit you most), victim, revenge (hit someone back within 10 s), blue shell magnet, banana dropped and slipped on
by its own owner, longest time in first lost on the last lap, closest finish, most places lost to one item, time spent
spinning, mushroom wasted (used while already boosting), shells thrown into walls (thrown, never hit), how often each
course makes someone fall, best lap ever per tag and course, head-to-head records between two tags.

### Too expensive or not worth it

- Anything that needs a hook on a per-kart per-step function (offroad, boost, slipstream, collision checks): the step sample
  reads the same state.
- Exact draft partner: the game doesn't keep who you draft (it tests a cone against every kart). The nearest kart ahead in
  the cone, read only while drafting, is the guess.
- Inputs (button presses, drift direction): the race file recorder (doc 29) already exists for that; not here.

## 2. The recorder (`runtime/src/hle/race_stats.cpp`)

- On by default since Dec 23, 2026 (the user's decision); `MKW_RACE_STATS=0` turns it off (kill switch, doc 47). `MKW_RACE_STATS=probe` is the same plus raw dumps of
  the hooks' registers and a count of every kart-state bit's rising edges, for settling an unconfirmed row.
- **Read only.** Every hook calls the game's function unchanged and only reads guest memory. Test-SimDiff with it on and
  off gives the same race (section 6).
- **No allocation and no file work on the game thread during a race.** Totals are a fixed array of counters; events go in
  one fixed buffer of 8192 × 16 bytes (128 KB). A full buffer drops further events and counts them: the race file then says
  `"cutShort": true` with `"eventsDropped"`. Totals keep counting. Never a wait or a write mid-race.
- An event: `step (u32), kind, racer, other (thrower / attacker, or none), item, place, other's place (u8 each), value
  (u16), extra (u32)`.
- **The step sample** runs after Item::Manager::Update (PAL 80799850), once per race step on the game thread.
  (Item::Manager::UpdatePlayers, 80799ACC, is not called in an offline race.) It reads, per racer, place, finish, the
  kart's state bits, speed, surface factor, slipstream charge and the held item: about 12 reads a racer.
- **At race end** (doc 94's UpdatePoints hook) the state and the used part of the buffer are copied to a snapshot with the
  names, points and times (about 20-40 µs on the game thread, logged as `race end: ... game thread N us`); a writer thread
  formats and writes it.
- **After the line nothing counts:** a finished racer's kart is driven on by the game; the step sample and every hook
  skip a racer from the step it finished (checked: no event but place changes after any racer's line in a full race).
- **A race left from the pause menu is not kept** (no UpdatePoints, no record: the same rule as doc 94's results). The next
  race starts a fresh recording.

## 3. The files

Under `UserData/Stats/` (the portable folder, else `%LOCALAPPDATA%\WiiCompiled12P\Stats`, as doc 94):

```
Stats/
  races/2026-12/2026-12-23_01-57-24_vs_dk-summit.jsonl   one race: a header line, one summary line per racer, then events
  tags/<tag id>.jsonl                                    one line per race the tag played: that racer's summary line
```

**JSON Lines** (one JSON object per line), every line with `"v": 1`:
- Readable by hand, by Python/pandas and by a spreadsheet import; a new field doesn't break old readers.
- **Raw events are kept** in the race file, so a stat thought of later is worked out from old races.
- Header: mode, course, course id, cc, race number, `set`, `setRace`, `laps`, racers, players, steps, events,
  `eventsDropped`, `cutShort`, `stepsPerSecond` (60).
- **Set id**: the results export's set (its files' name, `<set start>_<mode>`, e.g. `2026-12-23_02-53-59_vs`), the same
  for every race of one set, with `setRace` its number in the set. A set starts at the game's race number 0, a change of
  mode or a race number that doesn't follow (doc 94); the same rule is kept here when the results export is off. A cup id
  waits for the user's picks (doc 115).
- Racer summary: racer, player (P#), `tag {id, name}` or `"guest": "Guest P5"` or `"cpu": true`, character, vehicle,
  drift, team, place, points, total, time, and the stats of section 5.
- Event: `{"t":2512,"k":"hit","r":12,"o":6,"op":11,"item":"blue","p":1,"n":7}`: step, kind, racer, other, other's place,
  item, racer's place, value (here the damage type). `"from":"timing"` marks an attacker matched by timing (section 5).
- **A guest or a CPU has no tag id**: its summary says so and no tag file is written for it.

**A crash mid-write loses at most the race being written, and never damages older ones:**
- A race file is written as `.tmp` and renamed over: it is whole or absent.
- Tag lines are appended with one write of the whole line, then flushed. A reader skips a last line with no newline or that
  doesn't parse. The race is in the race file anyway: a tool can rebuild any tag file from the race files.
- A game crash during a race loses that race only (the buffer is in memory until the end).

Size: a 90-second 12-player race was 400-1,000 events, about 60-120 KB. 1,000 races a year is under 150 MB.

**A deleted tag** keeps its history (proposed; the user decides, doc 115 question 6): `tags/<id>.jsonl` stays, and its
lines carry the name it had. Its id is never given to a new tag, so a new tag with the same name starts fresh (a merge
tool can join them later). Nothing is ever deleted by the game.

## 4. The tag id

Agreed with the menu worker (doc 115). Each tag gets a permanent id, 16 hex digits (random 64-bit), kept in a **separate
file beside the tags file**: `name-tag-ids.txt` (a test's `MKW_TEST_FRONT_END_TAGS=<x>.txt` gets `<x>-ids.txt`):

```
ids	1
id	55200da09e5be3ba	Alex
gone	<id>	<name>          (a deleted tag, once deleting is built: its id is never reused)
```

- Why a separate file: today's builds read `tag` lines with extra fields but their Save drops them, so an id written into
  `name-tags.txt` would be lost the first time an older build saved. The tags file is not changed at all.
- **An ids file that exists but doesn't read cleanly** (can't be opened, a bad line, cut short: every line SaveIds writes
  ends in a newline) is never written over that session. It is copied aside to `name-tag-ids.txt.unreadable-<unix
  time>` and the log says so; the ids that did read are used and no new ids are given, so a tag whose id was lost records
  `"tag": {"id": null, "name": ...}` and no tag file until someone repairs the file. A missing file is a first run.
  Checked Dec 23 with the last line cut: the file was left byte for byte, 10 of 11 ids kept.
- At load, each tag gets its live id from the ids file, or a new one; new ids are saved at once (the ids file only), so a
  crash before the next save can't hand a tag a different id. Log: `name tags: 11 loaded (11 new ids)`.
- Adding a tag whose name still has a live id reuses it (a tag removed and made again keeps its history). Only a real
  delete would mark an id `gone`. A rename (not built yet) must carry the id.
- The recorder reads player N's tag at race end through `front_end_profiles::IdOf(name)`, read only.

## 5. What step 2 records, and what the probes showed

Probe runs, Dec 23 (`MKW_RACE_STATS=probe`): 12-player VS on Luigi Circuit (60 s and 90 s) and DK Summit (90 s, our front
end, 11 tags), 8-player balloon and coin battle on Block Plaza (90 s). Only rows the probes confirmed are written in
normal mode; the rest are recorded in probe mode only.

| Stat (summary field) | How | Status |
|---|---|---|
| place, points, total, timeMs, character, vehicle, drift, team | race end, as doc 94 | exact; matched the results page (12 of 12) |
| finished, finishEstimated | the game marks every racer finished when the race ends; one who really crossed has race completion ≥ laps + 1. Below that the time is the game's estimate (or MKW_TEST_END_RACE's): `"finished": false, "finishEstimated": true` | checked: natural 3-lap race (11 of 12 crossed, 1 estimated at 3.01) and a cut race (all estimated) |
| lapsMs | the game's lap splits (RaceinfoPlayer +0x3C, a Timer per lap: race time at each line), laps completed only | exact: the last split equals the finish time |
| raceSec, firstSec (time in 1st) | step sample, Raceinfo place, up to the racer's line | exact |
| bestPlace, worstPlace, placesGained, placesLost | a place counts once **held for 1 s (60 steps)**; the start and close fights change places every step. The raw `place` events keep every change | rule, not a game number |
| boostSec, mushroomBoostSec, airSec, wheelieSec | state bits 0x100000, 0x4000000; airtime > 0; 0x20000000 | exact |
| offroadSec | on the ground, not boosting, surface factor (KartMove +184) < 0.95 | exact to the game's factor |
| draftSec | slipstream charge (KartMove +240) rising | exact; **who** is not recorded (the game doesn't keep it) |
| distance, topSpeed | sum and max of the engine speed (KartMove +0x20), game units per step | exact to the game's speed |
| walls | rising edge of state bit 14 (WallCollisionStart) | confirmed: rose with bit 6 (WallCollision) in every probe; 0 on Luigi Circuit, 30 on DK Summit, 25 in the arena |
| miniTurbos, falls | Kart::Movement::ReleaseMT, Kart::Collision::ActivateOOB | exact |
| itemsGot, itemsUsed, itemsLost, used {by item}, blueShellsSent | the held item's id and count each step; a drop within a step of LoseItemFromDmg is lost, not used | confirmed: item ids follow the game's list (0 green ... 7 blue ... 18 triple banana), matched in every probe |
| hitsTaken | Kart::Damage::SetDamage, **one per run**: SetDamage repeats every step while the cause lasts (a star or mega kart overlapping) | confirmed |
| hitBy {what} | adds up to hitsTaken: the item (as below), `kart` (damage type 3, a star, mega or bullet kart's contact; who isn't recorded), `cloud` (type 17, the thundercloud's strike), or `other` with `otherHitTypes` {damage type: count} (types 1, 6, 13 seen; not named yet) | exact count; `other` not named |
| hitsDealt, selfHits, hitBy {item}, hitWith {item}, nemesis | Item::Obj::OnPlayerCollision in the same or last step: the object's kind (obj +4) and owner (**obj +0xC, u8, 0-based racer**) | confirmed: every item hit's owner used that item (VS and battle, 50+ hits) |
| lightning and POW hits | no item touch: SetDamage type 10 (lightning) and 11 (POW); the writer gives them to the racer who used lightning within 3 steps, or the last POW in the 4 s before | matched by timing, marked `"from":"timing"` |
| balloonsPopped / balloonsLost, coinHitsDealt / coinHitsTaken | GMDataBalloonBattle / GMDataCoinBattle::OnItemCollision: r4 attacker, r5 victim (0-based) | confirmed: 21 of 21 balloon and 11 of 11 coin calls matched an item hit |

| tricks | Kart::Trick::Start (80575EE8) and Kart::TrickBike::Start (80576758), one per racer per step | confirmed: 0 a racer on Luigi Circuit, 5-15 a racer over 3 laps of DK Summit (karts and bikes) |

Not written in normal mode (probe only):
- **battle kart bumps and falls** (OnKartCollision, OnOOBCollision): one call each in the probes, not enough to confirm.
- Kart bumps in VS, the start boost, boost-pad vs mushroom split, course hazards by kind (in `other`): not built yet.

Damage types seen (SetDamage r4, the `n` of a hit event): 0 banana spin, 2 shell hit, 3 kart contact (star, mega), 6, 7
blue shell blast, 10 lightning, 11 POW, 13, 17 thundercloud. Recorded raw.

## 6. Cost and checks

Target: too small to measure; never over 0.05 ms a frame at 12 screens.
- Game thread at race end: 15-40 µs once.
- Timing, Dec 23, alone on the machine (Test-Slot timing slot), Bench-Race interleaved, 12 screens (boot section 27,
  `MKW_TWELVE_VIEW=1`), 4 runs × 75 s each, all undisturbed. Game-thread busy ms per frame (mean / median frame):
  base (MergePlay b3466be, no race-stats hooks) 5.20 / 5.17; this build, switch off 5.20 / 5.18; switch on 5.20 / 5.18.
  The differences (≤ 0.01 ms) are inside the run-to-run spread (5.15-5.20): **too small to measure**, hooks in or on.
- Same race on and off: Test-SimDiff (seeded all-CPU race, 40 s) run twice, with `MKW_RACE_STATS=1` and without. Each
  passed on its own (8-view on = on2 = off), and the traces of the two runs are identical over all 2811 compared ticks,
  8-view on and off. The probe and normal runs of the same test race also came out identical (places, walls, hits).
- Again after the review fixes (609af11): both SimDiffs pass and their traces are identical over 2811 ticks; M8, B8, M12,
  FETAGMAKE then FETAGFIND pass with the switch on. A full 3-lap 12-player race on DK Summit came out the same in probe and
  normal mode; its laps add up to each finish time to the millisecond. Game thread at race end 26 µs (probe mode logs
  more and takes ~0.9 ms). The trick hooks run per trick, not per step: no new timing.
- placesGained/Lost with the 1 s rule, 3 laps of a 12-CPU pack: 14-34 gained a racer (it was 34 in 90 s before).

## 7. Cup twist: live coins (feasibility study, Dec 23, 2026)

The idea (doc 40): an optional twist per cup that pays up to 5 coins a race, shown live above your kart and on your own
screen. Twists: **Bounty** (an item hit on anyone), **Giant killer** (hit someone ahead of you; 2 if they're 1st),
**Revenge** (hit back the last racer who hit you), **Slipstream** (every 2 s of drafting), **Untouchable** (start with 5,
lose 1 per hit taken). Study only: the prototype on `w/cup-twist-study` is not to be merged.

**[run]** = confirmed by running; **[code]** = read from the code or the disc files, not run.

### 7.1 Can Coin Runners' coins appear in a VS race?

**The real ones: not without changing what the race loads.**
- **[code]** The pile over a kart (USA ctor `0x8088395C`) and the per-screen stack beside the count (USA ctor
  `0x808841F0`) are made only by the coin builder (USA `0x8086ED74`). Its first test returns at once unless the game mode
  (manager `+17272`) is 3, 9 or 10 (the battle modes), and it is called once per coin object in the course's object list.
  VS courses have no coin objects, so in VS there is no pile, no stack and no counts in the coin manager.
- **[code]** Both objects load a model named `coin` (`coin.brres`: models `pile_coin`, `pile_coin_shadow`, `coin`).
  It is only in the battle arenas' archives (`block_battle`, `venice_battle`, the other arenas, and the three retro arenas
  `old_CookieLand_gc`, `old_House_ds`, `old_matenro_64`). It is not in `Race/Common.szs` and not in any VS course.
- **[code]** The count (`CtrlRaceBattlePoint`) has its layout and 2D coin texture in `Scene/UI/Race.szs`
  (`game_image/blyt/coin.brlyt`, `game_image/timg/tt_coin_type1_000.tpl`), which every race loads, VS too. But the VS
  HUD page never creates the control, and the control shows the coin manager's counts.
- So real piles in VS would need all of these: `coin.brres` added to what a VS course loads (an archive or
  resource-manager change), piles built outside the builder (the battle mode gate), their show/hide driven by our
  count, and a count control on the VS HUD page. None of it changes how the race runs, but it is four new hooks into
  object and HUD building, with a heap cost per race. **Not the cheap way.**

**The cheap look-alike: the game's own coin glyph, in the name balloon.** **[run]**
- The game font has the Coin Runners coin as a character: **U+F068** in `tt_kart_extension_font.brfnt` (sheet 5, next
  to the balloons U+F069 and the gold, silver and bronze cups). Any text box draws it, and every race has the font.
- The name balloon over each kart (`CtrlRaceNameBalloon`, name_balloons.part.h) already works on all 12 screens, is
  shrunk to fit a cell, and its text comes from our custom message slots (the name tags do the same, doc 112).
- Prototype (`MKW_CUP_TWIST_PROTO=1`, `eight_view/cup_twist_proto.part.h`): every balloon reads "coin glyph ×N"
  (N = racer % 6 as a stand-in). In a 12-screen VS race on Luigi Circuit the gold coin and count showed in every balloon
  on every screen, at the balloon's text size (capture `step-001200`, shared notes folder
  `cup-twist-coin-balloons-12screens.png`).
- Limits:
  - A racer's own balloon is never shown on its own screen.
  - In the compact 8- and 12-screen grids only players' balloons show (CPUs' are hidden, doc 71).
  - The prototype replaces the name. The real thing would show name and coins together: one message "Name  ●×3",
    rebuilt when the count changes (the balloon only sets its text when its racer changes, so a count change needs one
    `SetTextBoxMessage` call from us).
- **Your own screen: not prototyped.** It needs one text box per screen in the HUD's own layer, e.g. a second
  balloon-style control or a text control like the TV caption's, placed by the HUD layout code (hud.part.h) next to
  the lap counter. **[code]**

### 7.2 Cost

- **Look-alike** **[run]**: the same 12-screen VS race (Luigi Circuit, 40 s, 12 players driven by CPU, all balloons
  shown) with the prototype on and off, `MKW_PERF_STATS=2` (aurora's draw calls per frame, averaged over each window;
  the race is identical in both, so the windows line up). Off: 3,470-4,046 draws a frame. On: **+20 to +40 in most
  windows** (the median of 15 windows is +25; two windows read about -25 and -33, which is noise). That is under 1% more
  draws, about 0.1 ms a frame at about 3 µs a draw. It comes from the glyph's second font texture: a balloon's text
  takes one more draw where the coin sits. Nothing else is new. The pair was counted, not timed (no timing slot).
- **Real piles** **[code]**, estimated from the model: `pile_coin` has two materials plus a shadow model, so about
  3 draws a pile on each screen that shows it. The pile shows on every screen but its own racer's, so 12 piles × 11
  screens × 3 is about **400 draws**. The 12 stacks (10 coin pieces each, one draw a piece) add about **120**. That is
  about 520 more draws on top of the ~3,900 above (+13%; doc 25 counts ~2,300 of the game's own), and at about 3 µs a
  draw **about 1.5 ms a frame** on the game thread, plus the GX worker's share. That is 15 times the look-alike's cost.

### 7.3 Live counting

Counting would read only what the recorder already reads, in the same hooks, and keep its numbers in our memory. The
display writes one HUD text box. Neither writes to the race. **[run]**: `Test-SimDiff` with `MKW_CUP_TWIST_PROTO=1`
passes (on = on2 = off over 2,811 ticks). Its racer states also match a SimDiff run without the prototype, tick for tick,
over the same 2,811 ticks. The one extra random draw in the plain run (object `80864D50`) also differs between that run's
own two copies, so it is run-to-run noise, not the prototype.

| Twist | When it is known | Live from the existing hooks? |
|---|---|---|
| **Bounty** (item hit on anyone) | `SetDamage`: the item that touched the victim in this or the last step and its owner (obj `+0xC`) | **yes**, for every item that touches: shells, bananas, fakes, bombs, blue shell blast, bullet's item hits |
| **Giant killer** (hit someone ahead; 2 if 1st) | the same moment; both places are read from Raceinfo in the same step | **yes**, same as Bounty |
| **Revenge** (hit back the last who hit you) | keep "last attacker" per racer; pay when the victim's last attacker is hit by them | **yes**, same as Bounty |
| **Slipstream** (every 2 s drafting) | the step sample: slipstream charge (KartMove `+240`) rising, 120 rising steps = 2 s | **yes**, already sampled every step |
| **Untouchable** (5, minus 1 per hit taken) | `SetDamage`, one per run | **yes**. Decide whether course hazards (`other`) and kart contact count |

What the gaps need:
- **Lightning and POW** (today matched at race end). Both can be matched live with the same rule: a lightning hit goes
  to whoever used lightning within 3 steps of it, so keep the last lightning use (step, racer) and settle a hit up to
  3 steps late (50 ms: nobody sees the delay). A POW is used before it hits, so the last POW used in the 4 s before is
  known at the hit. No new hook. **[code]**
- **Star, mega and bullet kart contact** (damage type 3, attacker not recorded). Option 1: at the hit, take the racer
  in star, mega or bullet state nearest to the victim (state bits and positions, which the step sample already reads;
  the state bits for those three are not probed yet). Option 2: a hook on the kart-against-kart collision, which gets
  both karts; it runs per colliding pair, not per step for every kart. Option 1 needs a short probe (one race with stars
  and megas); option 2 needs the function found. **[code]**
- **Unnamed hits** (`other`: types 1, 6, 13): course hazards. (17 is the thundercloud's strike, `cloud` since Dec 27.) For Bounty, Giant killer and Revenge they never pay
  (no attacker). For Untouchable it's a rule to pick.


### 7.4 As built (`w/cup-twist-race`, Dec 23, 2026)

**The twist.** `runtime/src/hle/cup_twist.h`: `Twist` (Off, Bounty, GiantKiller, Revenge, Slipstream, Untouchable),
`SetTwist` (the menus call it, after resolving Random), `CurrentTwist`, `TwistName`, `CoinsThisRace(racer)` (the final
count stays readable after the race until the next one starts). Test switch `MKW_CUP_TWIST=<name>` forces one;
`MKW_CUP_TWIST_PROBE=1` logs every coin and the HUD placement. VS and team VS only: off in battle.

**Counting** (`runtime/include/cup_twist_rules.h`, pure, unit-tested by `runtime/tests/cup_twist_rules_tests.cpp`).
Read only: it runs in the race recorder's hooks (`race_stats.cpp`), which now also run with `MKW_RACE_STATS=0` when a
twist is set. The rules as built:
- One throw pays once, at the most any of its hits is worth. A pooled item object's address seen again more than
  3 s (`kThrowSpan`, 180 steps) after its last hit is a new throw.
- Self-hits never pay. A teammate's hit (team VS) neither pays nor costs. 5 coins at most a race, 0 at least.
- Bounty 1 an item hit. Giant killer 1 for hitting someone ahead, 2 if they are 1st (places read in the same step).
  Revenge 2 for hitting anyone who hit you and whom you haven't paid back since (paying back clears it; their hit on
  you is owed back). Slipstream 1 per 120 steps of rising slipstream charge.
- Untouchable starts at 5 and loses 1 per item hit taken, a star/mega/bullet bump included and a self-hit included;
  lightning and course hazards don't cost.
- Lightning: paid to whoever used lightning within 3 steps of the hit (settled up to 3 steps late). POW: the last POW
  used in the 4 s before. Star, mega and bullet bumps (damage type 3): the racer who used one of the three in the last
  11 s and is nearest the victim by race completion, within 0.006 laps. **[run]** In a 12-player Bounty race with the
  three given to everyone every 5 s, the chosen racer was 0.0001-0.0027 laps from the victim, other candidates
  usually 0.01 or more: reliable enough to pay.
- The race file gets `"twist"` in its header and `"twist","coins"` in each racer's summary when a twist is set.

**Display** (`eight_view/cup_twist_hud.part.h`; nothing runs with the twist Off).
- Your own count is the game's own Coin Runners count (`CtrlRaceBattlePoint`, its digits) and its "+1" pop
  (`CtrlRaceBattleAddPoint`), built on the VS HUD pages by bit 0x80 of `GetEnabledCtrlRaceBases`, as battle builds them.
  Both read RaceinfoPlayer `+0x22` (the battle score, unused in VS): during their update each racer's `+0x22` holds
  its coins and is put back right after. The pop reads it only in a battle game mode (else a leftover register: junk
  numbers), so its update runs with the mode set to battle and put back. The same bit builds the team score bar:
  hidden. A fall in the count (Untouchable) pops "-1" by the game's own rule.
- Placement (the user's rules, Dec 23): there is **no minimap while a twist is on** (doc 117), so every count goes
  flush in the **bottom corner opposite the place**, at every player count, one TV or two: as far in from the side
  and the bottom as the lower of the place and lap is from its own side and the bottom (level with the lap in the
  small grids). Where a lap or item window is in that corner (2 players' bottom screen: the lap), it goes directly
  above it, as long as the number and a full 5-coin stack fit in the cell (give or take a tenth of it). The number
  sits at the same place whatever the coins; the stack rises above it, the "+1" pop-up above the stack. 1-4 screens:
  the game's own controls, moved through their inner pane (the place measured as if its slide-in were done, the lap
  and item window as drawn once the race runs); 5-12: the HUD solver's cells and obstacles. Not avoided: the name
  balloons, which move with the karts. `MKW_TEST_TWIST_COINS=0,1,3,5` shows those counts instead (pictures).
- **Player colours and look** (user, Dec 24, mockup "B"; `cup_twist_digits.part.h`): the number and its "+1"/"-1"
  are Coin Runners' digit shapes in the lap counter's finish, players 1-12 and Team VS alike: no colour of ours.
  - Shapes: Coin Runners' own pictures, read from the disc's Race.szs at run time (game_image/timg:
    `tt_mario_battle_font_red_00..05`). The pop's "+1" and "-1" take only the sign from `tt_red_plus` / `tt_red_minus`
    (which are "+1"/"-1" whole at half the digits' detail; the sign split from its 1 by which inner shape each texel is
    nearer), scaled as that picture's 1 is to the digits' 1, beside the digits' own sharper 1. Of each only its shape
    is kept: the black outline, the pale rim and the fill. Its red-to-yellow colours and its soft drop shadow (the
    texels at alpha 200 or less) are dropped. Each sample takes the nearest of the three bands rather than a blend,
    so the thin line between rim and fill stays whole.
  - Finish: the lap digits' (`tt_d_number_3d_0x`, measured from their texels Dec 24: face 115 at the top, 238 in the
    middle, 115 at the bottom; the side 156 facing right and on its diagonal facets, black facing straight down,
    about 6 texels deep under a 46-high face).
    The fill is grey 0.47 at the top, easing to 0.96 in the middle and 0.56 at the bottom, no steps, its highlight
    leaning slightly across the digit. The rim is 0.8-1.0, the outline black.
  - Side and shadow (Dec 29, 2026): the **place number's**, no longer the lap's (its player-coloured side stood out too
    much at this size). Fitted to the texels of the place digits 4-9, as shares of the outlined digit's height: the side
    runs 0.091 down and to the right, near black (grey 0.235 facing right or diagonally, 0.12 facing down, tinted as the
    rest) inside a black line 0.041 thick. The shadow is the layout's `position_sha`: the whole digit again in black at
    alpha 150, 6 units left and 7 down on a digit 51 high. It goes into the same picture, under the digit; the face keeps
    its size and place on screen.
  - See-through (Dec 29, 2026): the fill takes the **place number's** fade. Measured: the lap digit is solid (its fill's texels,
    layout colours and live vertex, material and pane alphas are all 255), while the place digits 4-9
    (`tt_multi_position_no_st_64x64_0x`) share one fade row for row: clear at the top and bottom, solid through the middle
    fifth or more (`kFillAlpha`, 21 points of it). The outline, the rim and the side stay solid. The coins are solid, as in Coin Runners;
    `MKW_CUP_TWIST_STACK=2` draws them at the fill's mean (0.62) for comparison pictures.
  - Colour: the grey picture is tinted exactly as the lap digit is. Each count's and pop's picture pane is a copy of
    that screen's lap `race_null` (its material and GX setup); every frame it takes the lap pane's corner vertex
    colours and material colours, so the player's gradient runs top to bottom as on the lap. The text drawer couldn't
    do this: MKW's Text::GlyphDrawer draws every glyph in the text's top colour only.
  - Drawing: once per game, at the lap digit's size on screen (4x supersampled), the eight tiles go into one IA8
    picture on the system heap. A new size (another player count) draws another, at most 4 a game.
  - Placement: the pane is a child of the count's (or pop's) own text pane, so it moves, scales and pops with it, and
    it takes the text's alpha (fades, pause). The text stays (the layout's box, the game's pop animation) but is drawn
    clear (colour alpha 0). Same height on screen as the lap digit, its ink centred across under the coins and
    vertically on the text's box; the pop is as much smaller as its text is than the count's. The pop's "-1" is set
    in message 1902's style, like the game's "+1".
  - Coin Runners itself is untouched: nothing runs outside a twist race. If the pictures can't be read, the game's own
    text is shown. To use another set (say the lap's own digits) change the names in `kArt`.
  - Replaces the place-style digits of Dec 23 (the recoloured font sheets, `MKW_CUP_TWIST_GREY`) and the drop shadow
    (`MKW_CUP_TWIST_SHADOW`); both switches are gone.
- **Coin stack** (Coin Runners' own coins): a stack of 1 to 5 coins over the count (none at 0). The game's own stack
  can't be built in VS (a VS race has no coin manager: `CoinMgr_Init` never runs), so it is drawn the way that object
  draws it, once, into a picture (`cup_twist_coins.part.h`):
  - The model and its textures are read from the player's own disc at the first twist race's count
    (`Race/Course/block_battle.szs`, `coin.brres`, model `pile_coin`; nothing of the game's in the repo): one flat
    cylinder whose rim shows one coin; the stack is it scaled up by the count, the rim tiled once per coin.
  - The game's numbers, read from its stack in Coin Runners (ctor USA 0x808841F0, at 4 and 8 screens): orthographic,
    turned 17.19 degrees about x, 0.25 across and 0.32 per coin at 4 screens, its centre 1.14 + 2.45 per coin above the
    HUD point (the count's root + (1, 30)), so the bottom stays put as it grows. Unlit; the face or rim texture plus half
    of `metal_4` as a sphere map through each material's own texture matrix (read as (0.5 nx + 0.5, 0.5 - 0.5 nz),
    which gives the game's own face colour: 255, 239, 96 against 255, 250, 100).
  - Rendered 4x supersampled, at the window's size (2 to 7 texels per root unit), into one RGBA8 picture of the five
    stacks (64x228 at 456 lines) on the system heap: about 15 ms once per game.
  - Shown by a picture pane per count, a copy of the place's `position` picture (its material passes texture and
    vertex colour through) made with the layouts' own allocator and hung under the count's `race_null`, so it moves,
    scales, fades and pauses with the count; its texture coordinates pick the stack. MainLayout draws through its pane
    managers, not the pane tree, so the copy also gets a `PicturePaneManager` entry at the end of the count layout's
    list (MainLayout +0x7C/+0x80); the holder's destructor frees only its own arrays.
  - Room above the count is kept for a full 5-coin stack, so
    the "+1"/"-1" doesn't jump. Beside coin-3600.png at the same scale: same size, tilt and shine; ours sits about
    3 px (at 1600x900) higher over the digits, since the lift is the game's 4-screen one. Twist Off: nothing loaded or
    drawn. `MKW_CUP_TWIST_STACK=0` turns the stack off.
- **The cup's score on the results page** (doc 115 section 13): after a VS race of a cup each row shows what the race gave
  the racer in `get_point` (the place's points; then the coins, a copy of that field with the game font's coin, `MakeCoinsPane`), and the cup's total in `total_score`, before the game's own "pts". Until Dec 28
  these two fields had the VR; that is on our standings now. The game counts its points up in those fields
  (CtrlRaceResult::OnUpdate), so the texts are set again with `SetTextBoxMessage` just before each row draws (the
  draw hook in wipe.part.h), for rows filled by `CtrlRaceResult::Fill` while the race scene is live: not the TV
  tower's rows, not battle, not the standings after the scene. Shared custom text entries, one a field.
  `MKW_VR_RESULTS=0` turns it off (the game's own points).
- **The VR file** `UserData\Stats\vr.txt` (`vr_file.h`, unit test `mkw_vr_file_tests`): a `vr\t1` header, then
  "tag id, race VR, battle VR" a line, every line ending in a newline. Written whole to `vr.txt.new` and renamed over
  the old one as the race ends, so closing the game right after the results loses nothing. A file that doesn't read
  cleanly (a bad line, cut short) is copied to `vr.txt.unreadable-<time>`; once that copy is on disk at full size it is
  repaired: the ratings that read are kept, a tag whose line didn't gets its last VR from its own race history (each
  summary line in `Stats/tags/<id>.jsonl` carries `"vr"` and `"vrChange"` when the race counted for the tag: the last
  "vs" line for race VR, the last "battle" line for battle VR), else 5000 (logged per tag), and the next race saves a
  clean file. A later version's file, or one that couldn't be read or copied aside, is never written over that session.
  (The tag ids file keeps its stricter rule: it says who is who.) Checked Dec 23 on copies: a second game started from
  the first one's VR for every tag; a tag that sat out kept its VR; a file cut short (two tags lost) came back from the
  history (4896 and 5026), the race built on them and saved a clean file, and a restart read it and went on.
  Not avoided: the name balloons, which move with the karts.
- The name balloon over each kart reads "name <coin>N": the player's tag (doc 112) if they have one, else the
  character's name (English; a Mii reads "Medium Mii" and so on: its own name isn't read yet), the font's coin U+F068,
  the count. One custom text entry per racer, rewritten when the count changes. (The balloon's second text box was
  tried first: its message never lands, the coin seen there is its default glyph.)
- Pictures: `D:/mariokart_8_player/notes/scoring/build/twist-bounty-*` (2, 4, 8, 12 players, Bounty,
  `MKW_TEST_HUD_POPUP=1`).
