# 112. Profiles v1: name tags

Row 4n of doc 40, Dec 22, 2026. In the user's words (Dec 21): "I don't think it's just names as much as names which
are also profiles". A profile is a name tag. You pick it on the Join screen, from the saved list or by making a new
one, and it is saved on the PC. This is the first version only. Sections 1-7 are the mockups and
the picks; section 8 is what was built, and where it differs.

## 1. What a tag holds (v1)

- **The name:** up to 10 letters.
- **Last picks:** character, kart or bike, and drift. On Characters & Vehicles they start already picked (row 4c),
  so A then Go takes you into the race with your own picks.
- **Controls:** Simple/Modern or Manual, and the button layout.
- **Optionally a Mii.**
- **Saved:** in `UserData` (one small file, all tags), so a portable build carries them.
- **Later, not v1:** VR, a night's standings, wins (row 4e).

## 2. Picking a tag on Join: two options

Both work like this:
- Joining puts your last-used tag on your box (that controller's), or "No tag".
- Your box's P# plate becomes a name plate with the small P# tag in the corner.
- With no tag, everything stays as today (P#).

**A: the tag on your box, left/right to change it** (`mock-A.png`).
- Left/right on your box runs through the saved tags A to Z, then "No tag", then "New tag...".
- A on "New tag..." opens the keyboard.
- Cost: small. It uses the same plate and arrows as the Join box.
- Drawback: with 20 or more saved tags, cycling one at a time is slow.

**B: a list in your box, as Smash's name tags (recommended)** (`mock-B.png`).
- Y on your box opens your list over it, at your current tag.
- The list holds "No tag", then the saved tags A to Z, then "+ New tag".
- Up/down moves one row; left/right jumps a letter; A takes the tag; B closes the list.
- Cost: a little more than A (the list drawn over the boxes, and its scroll).
- It stays quick with many tags, which an event night will have.

## 3. Making a tag: the keyboard (`mock-K.png`)

- A window over the rules side of Join, in the player's colour: "New name tag", a name plate, and the keys.
- The keys are digits, QWERTY rows and `- . ! ?`, plus Shift, Space, Delete and OK.
- The look is our option buttons (the game's friend-code keys, `common_w044_id_key`, are the same family). The focused
  key is gold, and OK is the gold plate.
- A real keyboard types into it too. Start is OK. B deletes, then backs out.
- Up to 10 letters. A name already saved is refused with a line in the band.
- One window at a time. A second player's window opens when the first closes; until then their box says "Waiting
  for the keyboard".

## 4. Where the name shows (`mock-W.png`)

Everywhere the name appears, it goes beside or under the P# tag, never in its place: the colours and numbers are how
players find themselves.
- Join box: the name plate.
- Characters & Vehicles: the panel's tab (P# and the name).
- Course vote rows: between the tag and the course.
- Screens and Teams boxes: under the P#.
- In the race: the game's name balloons (Mii names today) show the tag.
- Results rows.

## 5. Cost and order

- About 2-3 days for B with the keyboard. Most of it is the Join page, and a small file for the tags.
- The race's name balloons need the racer's name set before the race (the game reads Mii names); that's small.
- Files: `front_end_page.cpp`, `menu_front_end.part.h` (Join, the list and the keyboard), and the results page.
  It is sequenced after `w/fe-feel`.

Mockup script: `D:\mariokart_8_player\notes\front-end-3\profiles\tools\mock.py`.

## 6. The user's pick (Dec 22, 2026)

(Changed after the playtest: only the list is left, section 8.)

**A with B's list as a fallback.** The user's words: "Cycle on the box methinks with an abiltiy to opena list if you
ain't on the list idk".
- Left/right on your box cycles the tags, as in A.
- Y on your box opens the full list, as in B (A to Z, letters jump with left/right), to reach a tag far from the one
  you're on.
- "New tag..." can be reached either way.
- The keyboard and where the name shows are as in sections 3 and 4.
- The build waits for `w/fe-feel`.

## 7. Who points at what on Join (Focus 2 picked, Dec 22, 2026)

The user: P1 also has to reach Go and Change rules, so each player needs a way to move from their own box to those
buttons ("once they get their name they will press A and then they can pan over there"). They asked whether Smash-style
cursors are the logical way, since Smash keeps picking a slot apart from picking a name.
- **Focus 1** (`mock-F1.png`): no pointers.
  - A on your tag sets it.
  - Only P1 can then go right from their box to Go / Change rules (up/down between them), and left goes back.
  - Everyone else's left/right stops at their box; B reopens the tag.
  - Quick on pads, with nothing to steer.
- **Focus 2** (`mock-F2.png`): a pointer each, as Smash.
  - Each pad steers its own pointer anywhere. A on your plate opens your tags; P1's pointer on Go starts the race.
  - Familiar from Smash and keeps the steps apart. Slower with a stick, and 12 pointers at once is busy.
  - It also needs a rule for one player's pointer on another's plate (nothing happens).
- **Picked: Focus 2, with Mario Kart Wii's own pointer.** The user: "a Smash style pointer is acceptable, only thing is
  MKWii already has a pointer we can draw from, both for behaviour and the look of it".

## 8. As built (`w/profiles`, Dec 22, 2026)

**Naming is part of joining.** The user, on seeing the pointer: "people won't actually change their names unless they are
almost made to do it, I don't want it to feel like work". So:
- A controller that has played before gets its last tag back as it joins (known by its serial number, else its port).
- Any other controller's list opens on its own box as it joins, on New tag. Go waits, saying for whom, until everyone has
  a name or No tag. B closes the list: No tag.
- The letters are one big keyboard that everyone naming types on at once (section 9), each name in the plate on its
  player's own box. Y is Shift, for everyone; Start is OK; a real keyboard types too, for whoever opened it last. A name that exists is refused.
- A on your box, or Y, opens the list. Left/right never changes the name (the user, Dec 22, after playing: "that should
  be controlling the cursor"), so the box has no arrows: the D-pad's right hops player 1's pointer to Go, left back to
  their box, and does nothing for anyone else. This replaces section 6's cycling. Another player's tag can't be taken.
- Everything works with the D-pad alone, so the pointers could go if they aren't liked.

**The pointer** (`front_end_pointer.cpp`, `menu_front_end_pointer.part.h`): the game's own pin art, pulse and trail; players
5-12 the same art in their colours. The number is see-through light inside the pin's solid disc (the user: the plate
looked grafted on, then: "labeled with the player number so folks know"). The pin never tilts, so the number stays upright.
Where two overlap, the colour and the pin's point tell them apart (`pointer-overlap-12.png`). About 1.3 s across the page at full tilt, slower the less it is tilted; 0.4 of that and half size
over a name panel. Only player 1's can press Go and Change rules.

**A tag keeps** the character, vehicle, drift and, on a Mii card, the Mii (by its place in the list), saved as the race
starts. Characters & Vehicles then starts on them, one A from done. The button layout isn't kept.

**Where it shows.** Ours: the box on Join, the pick panels, the vote rows, Screens and Teams. The game's own, drawn by
its own text code (`ShowPlayerTag` sets a custom message on the control's name pane, after the game has):

| Place | How | Checked |
|---|---|---|
| Balloon over a racer | `CtrlRaceNameBalloon::UpdateInfo`, pane `chara_name` | FETAG12, 12 players on two TVs |
| Race results, total points (VS and battle rows) | new hook `CtrlRaceResult::FillName` (PAL 807F52F4), `player_name` | FETAG12, VS |
| Team totals | new hook `CtrlRaceResultTeam::InitSelf` (PAL 807F69E4), `mii_name` | FETEAM12 with tags: in the log, no picture of the page |
| End-of-cup award rows | `AwardDemoResultItem::SetValues`, `mii_name` | not run: no check reaches the end of a cup |
| TV tower, TV caption | their rows call the same `FillName` | not run |
| The results files (doc 94) | still `Player N` | a follow-up |

- The tag wins over the character's and the Mii's name. No tag, or a CPU: the game's own text, untouched.
- A tag goes with its player when seats close up (`SwapTags`), and is dropped when the player leaves.
- **Length:** 10 letters, and no wider than 265 units of the game's name font (`kart_kanji_font`). The results row
  squashes a name from 268 on. That is 8 W's or 9 M's; "xXSpeedXx" is 199.

**The file:** `UserData/name-tags.txt`, written beside and moved over. Test runs don't touch it: they need
`MKW_TEST_FRONT_END_TAGS=<file>`. Checks: `FETAGMAKE`, then `FETAGFIND` (a second run of the game on the same file).

## 9. The keyboard, after the Wii's (the user's pick: B)

The user: "can we see if we can find what the Wii OS's keyboard looks like and think about how we can adapt that to make it
feel Mario Kart-esque". The user picked B on Dec 22.

**The Wii's keyboard** (pictures: https://docs.oscwii.org/wii-shop-channel/js/keyboard; the manual, pp. 62-63:
https://www.nintendo.com/eu/media/downloads/support_1/wii_21/Wii_Channels_Settings_RVK_MAN_UK_NFRP.pdf):
- A whole page: the text on top, 5 staggered rows of nearly touching keys, Delete at the top right, Shift at the lower
  left, a wide Space, then Quit at the bottom left and OK at the bottom right.
- Letter keys are about 7% of the width by 7% of the height. The special keys are wider and tinted.
- Minus deletes; holding B is Shift. There is also a phone layout, 3 by 4.
- Not found: how a key looks under the pointer.

**The game's own keyboard:** its friend code page (`RegisterFriendKeyboard`, `common_w044_id_key` in `Channel.szs`): digits
3 by 4, Delete and OK in a column on the right.
- A key is a moving checker edge round a black base, with dim letters, at 0.9 size.
- Under the pointer it goes to full size and its letters light up, over 3 frames.
- Pressed, its letter flashes lime, stretched wide, and settles over 30 frames.
- The box typed into (`FriendCodeEditBox`) has the same edge and a yellow cursor.

**Two adaptations,** both with the game's key and the Wii's order of things (`mock-kb-A.png`, `mock-kb-B.png`):
- **A:** a small keyboard in each player's own box, A to Z. As built, with the game's keys. Letters about 25 dp.
- **B (recommended):** one big keyboard with the Wii's rows, over the rules side. Everyone who is naming types on it at
  once, each with their own pointer, into their own box. Keys 65 by 72 dp, letters 42: readable from a couch. A key
  takes the colour of whoever is on it. Go waits anyway, so nothing needed is covered. The risk is a crowd of pointers
  when many people are new at once.
- Section 3's one keyboard at a time is dropped: with 12 new players it is a queue.

**As built (B):** `kKeyboard` and `KeyRect` in `front_end_pointer.h` (its place is one constant), `DrawKeyboard` in
`front_end_page.cpp`. Pictures: `keyboard-2.png`, `keyboard-12.png`.
- The keys as the game's: checker edge (its own texture, still, not scrolling), the grow over 3 frames, the lime flash
  over 30. The wide keys grow less, to stay off their neighbours.
- Twelve different first keys (`kFirstKeys`), so players opening it together don't start in a pile.
- Each player has their own Shift (Dec 28; it was one for everyone until then): it, or Y, flips capitals for their letters
  only, and they are on when a player's letters open. A key under someone's pointer shows as they would type it, the others as
  everyone typing would (capitals where they differ). Nothing else changes them (no small letters by themselves after the first).
- The pointers are drawn over the keys, the grown one too (the user's correction).
- The D-pad goes key to key, round at the edges; up and down take the nearest key.
- It covers Go and Change rules while anyone types. Player 1's Start then says who is still naming, and a pointer that
  was under it goes back to its box.
- Back leaves for the list. Del, or B, takes a letter; B with nothing typed also leaves.

## 10. The Players button and a rename (Dec 24, 2026)

Join has a third button, Players, under Change rules: player 1's D-pad goes box, Go, Change rules, Players. A name is
renamed there on this same keyboard, for one player at a time (doc 115 section 7.4). Join's own list of names is unchanged:
five rows and small up / down arrows, no scroll bar.
