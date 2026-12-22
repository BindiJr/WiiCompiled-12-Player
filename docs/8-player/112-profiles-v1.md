# 112. Profiles v1: name tags (mockups)

Row 4n of doc 40, Dec 22, 2026. In the user's words (Dec 21): "I don't think it's just names as much as names which
are also profiles". A profile is a name tag. You pick it on the Join screen, from the saved list or by making a new
one, and it is saved on the PC. This is the first version only. Mockups first; no code until the user picks.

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

**A with B's list as a fallback.** The user's words: "Cycle on the box methinks with an abiltiy to opena list if you
ain't on the list idk".
- Left/right on your box cycles the tags, as in A.
- Y on your box opens the full list, as in B (A to Z, letters jump with left/right), to reach a tag far from the one
  you're on.
- "New tag..." can be reached either way.
- The keyboard and where the name shows are as in sections 3 and 4.
- The build waits for `w/fe-feel`.

## 7. Who points at what on Join (open, Dec 22, 2026)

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
- Waiting for the user's pick.
