# 109: Who is on which character: cursors on the roster (study and mockups)

Dec 22, 2026. Docs only. The question comes from the user: on Characters & Vehicles "you can't actually see what folks are
hovering over or selecting". They also asked how to show several players on one character without it looking silly.

Pictures are in [109-pick-cursors/](109-pick-cursors/). The `-x2` copies are the same drawings at twice the size, to
make them easier to read. `draw.py` redraws all of them from a capture of the page.

## 1. Can two players pick the same character?

**In the game: no, not on one console.** The game's character buttons are *exclusive*: while one player's cursor is on a
button, another cursor jumps past it.
- This is in the game's `ControlsManipulatorManager`, which our players 5-8 copy. See `menu_character_select.part.h`:
  `Occupied` and the comment at "character buttons are 'exclusive'".
- A player who has chosen stays on their button until everyone has chosen, so a character chosen by one player can't be
  chosen by another.
- The Mii buttons are the exception. Several players can be Miis, and `Occupied` returns false for them.
- I read this in the code and didn't try it in play. Online play is a different case (each console picks for its own
  players).

**On our page: yes** (and now decided: see below).
- Characters & Vehicles has no such rule. Any number of players can hover a card and pick it, and they then share one
  model (`menu_front_end_models.part.h`: "a model shared with another player on the same character").
- At an event, two people wanting the same driver is likely, and blocking it would be a new argument at the table.
  **Recommendation: keep duplicates allowed and make them readable.** The rest of this doc works on that.

**Decided (the user, Dec 22):** "for my mod I want us to be able to". Any number of players can pick the same
character.

### Does it already work? Yes, on the page and in the race

**On the page:**
- Characters & Vehicles has no lock per character. `CharsStep` moves a cursor over every card. The game's exclusive
  `Occupied` rule is only on the game's own pages (`MKW_FRONT_END=0`).
- The one cap is on Miis, `kMaxGameMiis`, and it's 12 (`eight_view_picks.h`), so it never bites.

**In the race**, from test runs that raced with duplicates:
- **FE12, Dec 21** (TestRuns 20261221-060018): character 0x0B twice (players 3 and 11). It reached the race and was
  racing (race stage 2), with no errors in the log.
- **FEMII3D, Dec 22** (TestRuns 20261222-084829): 4 racers on Mii character 0x1E, 4 on 0x20, 2 on 0x21, and 2 on 0x1F.
  It also reached the race with no errors.
- **Models:** racers on one character share a driver model (`menu_front_end_models.part.h` on the page; the race
  loads each racer's own as usual).
- **Voices:** voices are the character's, so two Marios sound alike. Miis past four get their own Mii's voice
  (`eight_view_mii_voices.cpp`).
- **The game's own online play** puts several racers on one character in a race every day. The race code was built for it.

**What isn't checked:**
- No playtest with duplicates, by eye or ear.
- In the HUD, two racers on one character have the same face in the position list. Each player's own screen is told
  apart by its tag and colour, but the list isn't. It's worth a look in a duplicate playtest. A fix, if needed, would
  be the player's colour behind the face, as the tags have.

## 2. What the roster shows today, and why you can't see it

Today's code is in `front_end_page.cpp` DrawChars, "Cards: lit in the colour of the first player choosing on it":
- **A tag while choosing.** A player who is still choosing a character gets a *mini* tag (50 x 26 dp, text 27 dp,
  "P7") at the card's top-left. The cards are 106 x 116 dp and their pictures 80 x 80. Tags stack down the card, and a
  card shows at most 4.
- **A wash.** The card is washed in the colour of the first player choosing on it, at a low alpha. In the game's dark
  stripes this barely shows.
- **Nothing once picked.** Once a player has picked (stage 1 and on: vehicle, drift, done), their tag goes and the card
  shows nothing. You can't tell from the roster who took what, only from their own panel.

Why it can't be seen:
1. **There's no frame.** The game's cursors are a coloured frame round the button (`GradientCorner`, the corners in the
   player's colour). Ours is only a small tag.
2. **The tag is small and covers the face.** At 1080 lines it's about 2.5% of the screen's width, it sits on the
   picture, and four of them cover most of it.
3. **Picked players vanish**, which is what the user means by "or selecting".

The page today: [now-page.png](109-pick-cursors/now-page.png) (FE8's capture: the small "P7" at the first card's top-left
is the only cursor on the grid). Today's rules drawn at the true size: [today.png](109-pick-cursors/today.png).

## 3. Options for 1 to 12 players on one card

All three use the page's own player colours (`kColours`: the game's four, then ours for 5-12) and its tag style: the
`.tag` look, rounded, a dark edge, white text. Per doc 78, nothing new is borrowed from another game's art.
- **Choosing and picked look different the same way in all three.** A player who has picked keeps their mark with a
  white edge, the page's existing `.tag.locked` style, and it stays until they go back.
- **Every option also needs the frame.** It's what the game uses as its cursor, and it's what makes the card stand out.
- **The idea taken from Mario Kart 8 Deluxe** is only that several players on one icon line up their small player
  markers side by side on the icon's edge, rather than piling them on the face. None of its art is used.

Each picture shows 4 cases: 1 player on a card, 4 on one card, 12 on one card, and 4 on one card with P1 and P7 picked.
All are drawn at the page's 1080-line size, among the neighbouring cards.

### A: split frame and numbered tabs on the top edge (recommended)

![A](109-pick-cursors/A-x2.png)

- **The frame:** 4 dp round the card, split into equal runs in the colours of everyone on it. One player gets the whole
  frame, 4 players a quarter each, 12 a twelfth each.
- **The tabs:** 26 x 24 dp, the number only, sitting half above the card's top edge, so they cover the gap and not the
  face. Up to 4 fit side by side across the card's 106 dp. From 5 players on, the first 3 show plus a grey "+N", the
  page's `.tag.more`.
- **Why it's recommended:**
  - the face stays clear;
  - the frame tells "someone is here" from across the room;
  - the frame's colours tell "who" at any count, even past 4, where the tabs give up;
  - it grows the game's own cursor (a frame in the player's colour) instead of inventing a new one.
- **Cost:** the tabs rise 13 dp above the card, and the gap between rows is 8 dp, so they cover about 5 dp of the bottom
  of the card above, under its picture. The 12-way frame's runs are short,
  about 37 dp each, but still distinct.

### B: corner tags

![B](109-pick-cursors/B-x2.png)

- **The frame:** whole, in the first player's colour.
- **The tags:** up to 4 "P1"-style tags (46 x 26) on the card's corners, half off the card. From 5 on, the fourth corner
  becomes "+N".
- **Good:** "P1" reads exactly as it does everywhere else on the page.
- **Bad:**
  - the corners reach into all four neighbours, which looks busy when the next card has its own;
  - the frame shows only one colour, so who else is there depends on the tags alone;
  - past 4 the "+9" hides 9 players.

### C: one count badge

![C](109-pick-cursors/C-x2.png)

- **One player:** their tag at the bottom-right.
- **Two or more:** a round badge (44 dp) with the count, in a ring split into the players' colours. The frame is in the
  colour of the latest to arrive.
- **Good:** the calmest at 12, with one small mark per card.
- **Bad:**
  - you can't read *who* from a ring of 12 thin slices at a glance; you have to look at your own panel;
  - picked and choosing look the same, unless the ring's slices get edges, which is too small to see;
  - the badge covers the card's bottom-right corner and the one diagonally below.

### Next steps if A is picked

- The frame's split goes in `front_end_page.cpp` as a decorator per card, or as 4 border sides per player for up to 4
  and a gradient past that. The tabs reuse `.tag.mini`, made 26 dp wide with the number only.
- The first row's tabs rise 13 dp above the grid's top (217). Check that they clear the title band, or move the grid
  down by that much.
- Picked players' tabs stay, with the white edge, so the roster shows every choice made.
- A player's card lights up when they lock in, on every page (the user, Dec 28): Characters, Teams and Screens (`.pk`), as the
  rows on Courses once voted. Lit is a fuller fill and a frame in a light tint of the color (so P11's white and P12's gray show it).
  Still choosing is a quieter fill and frame only; the character, the name and the options stay as bright.
- The game's own cursor light (the select light on a move) runs on the frame, as it does on the cards today.
- One check: FE12 with the test's 12 players spread over a few cards, and a picture.

Not covered: the Mii outfit cards (wide, 334 dp, up to 10 tags in two lines today). Their tags already sit beside the
picture rather than on it, and the same split frame would fit them.
