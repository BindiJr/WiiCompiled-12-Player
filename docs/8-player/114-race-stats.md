# 114. Race stats: what happens in each race, per named player (study, Dec 23, 2026)

Branch `w/race-stats`. Builds on [94](94-results-export.md) (results files) and [112](112-profiles-v1.md) (name tags).
The user's ask: "in race interactions, as many things as possible that wouldn't hurt performance ... for analytics later
on, or ridiculous stuff that can be mined to fuck with folks".

Section 1 is every stat worth having and where it comes from; section 2 the recorder's design and cost; section 3 the
files; section 4 the tag id; section 5 what step 2 builds first. Addresses are PAL (the map `projects/mkwii/MAP.txt`;
names are the community's). **Sure:** *high* = the game's own number or a function whose name and arguments are known
and used elsewhere in this repo; *medium* = the function is right by name, its arguments or a field offset still need
the probe run (section 5); *low* = a guess or a heuristic.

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

## 2. The recorder

- `MKW_RACE_STATS=1` turns it on; off by default until its cost is measured (section 6).
- **Read only.** Hooks call the game's function first or last and change nothing: no register, no guest write. Test-SimDiff
  with it on and off proves the race is identical.
- **No allocation during a race.** One fixed buffer, set up once: 8192 events of 16 bytes (128 KB), filled by the game
  thread only (the karts update on the game thread; doc 64). A full buffer stops recording events and counts the overflow;
  totals keep counting.
- An event: `step (u32), kind (u8), racer (u8), other (u8: thrower, target, -1), item (u8), place (u8), other place (u8),
  value (u16)`, padding to 16.
- **Per racer totals** are a fixed array of counters updated in place (no buffer needed for them).
- At race end (the doc 94 UpdatePoints hook, or the race scene exit for a race that didn't finish), the buffer and totals
  are copied (one memcpy) to the writer thread, which formats and writes. The game thread does no formatting.

## 3. The files

Under `UserData/Stats/` (the portable folder, else `%LOCALAPPDATA%\WiiCompiled12P\Stats`, as doc 94):

```
Stats/
  races/2026-12/2026-12-23_21-04-33_vs_luigi-circuit.jsonl   one race: a header line, then one line per event
  tags/<tag id>.jsonl                                       one line per race the tag played: that race's summary
  unnamed.jsonl                                             the same for players with no tag (by P#) and CPUs
```

**JSON Lines** (one JSON object per line), every line with `"v": 1`:
- Readable by hand, by Python/pandas and by a spreadsheet import; a new field doesn't break old readers.
- **Raw events are kept** in the race file, so a stat thought of later is worked out from old races.
- The race header carries course, mode, cc, players, the set's race number, the build version and, per racer, slot, P#,
  tag id and name at that race, character, vehicle, drift, place, points, time, laps.
- An event line: `{"v":1,"t":1234,"k":"hit","r":3,"o":7,"item":"green","p":2,"op":5}` (step, kind, racer, other, places).
- A tag line: that racer's totals for the race and the race file's name, so a profile screen reads one small file per tag
  and never has to open race files.

**A crash mid-write loses at most the race being written, and never damages older ones:**
- A race file is written as `.tmp` and renamed over: it is whole or absent.
- Tag lines are appended with one write of the whole line, then flushed. A reader skips a last line with no newline or that
  doesn't parse. The race is in the race file anyway: a tool can rebuild any tag file from the race files.
- A game crash during a race loses that race only (the buffer is in memory until the end).

Size: an 12-player race is about 300-1,500 events, 30-150 KB of text. 1,000 races a year is under 150 MB; old months can
be zipped. A compact binary was considered (5x smaller) and rejected: these files are for people and tools to read.

**A deleted tag** keeps its history: `tags/<id>.jsonl` stays, and its lines carry the name it had. Its id is never given to
a new tag, so a new tag with the same name starts fresh (a merge tool can join them later). The profile screens show only
live tags; nothing is ever deleted by the game.

## 4. The tag id

Tags are keyed by name today (`name-tags.txt`), so a rename would orphan the history. Proposed to the menu worker (who owns
`front_end_profiles.*`, Dec 23): each tag gets a permanent id, 16 hex digits (random 64-bit), made once when the tag is made
and written as a new last field of its `tag` line; a tag read without one gets one on the next save. The recorder asks the
front end for player N's tag (name and id) at race end through one read-only function. Agreed: *pending*.

## 5. Step 2: first recorder

Cheapest and exact first: the race-end totals (E), then item uses (H), then hits with thrower and target (H), with the step
sample for places, boost, air time and distance. The probe run (a one-time dump of the item object, damage arguments and
the battle GMData arguments in a 12-player race, removed after) settles the *medium* rows before they are recorded.

## 6. Cost

Target: too small to measure; never over 0.05 ms a frame at 12 screens. Measured: *pending* (timing pair, on against off).
