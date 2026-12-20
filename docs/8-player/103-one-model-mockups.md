# 103: One model per player on the pick rows (mockups, options A and B)

Mockups only; no game code until the user picks one. The shapes are drawn by hand: no game art. A red-and-blue figure
stands for the game's own model, and two flat squares stand for the face and vehicle pictures. The sizes are the
Characters & Vehicles page's own (`front_end_page.cpp` DrawChars, 1080p, with 1 dp equal to 1 px):

- **Usual rows:** 560 × 116, pitch 125, top 146. Columns start at x 30 and x 1330, and the character grid sits between
  them. This size is used for 12 players on one TV, 8 players on one TV, and 12 players on two TVs (6 a side, more than
  5 per column).
- **Big rows, two TVs:** 560 × 182, pitch 192. This size is used at 4 players a side. This TV's players are down the
  left; the other TV's are down the right, dimmed (the "small cards" of the other screen).
- **Text sizes:** names 36 px. Vehicle and drift 28 px (the pick pages' one size). Option B's plate is 22 px.

Every name was measured against its room, and all fit, "Classic Dragster" included. `draw.py` redraws the pictures
and prints any text that runs past its room.

## The rows

| | A: model only | B: model plus a name plate |
|---|---|---|
| Model spot | 92 to 280 in the row, full height | 92 to 280, above a 30 px plate |
| Arrows | either side of the model, while choosing a vehicle | the same |
| Name | in a dark strip at the right, with the vehicle under it in yellow while choosing it | at the right, with no strip; the plate under the model holds the character's name, then the vehicle's |
| Once the vehicle is picked | the vehicle line gives way to the drift box (the model shows the vehicle) | the plate keeps the vehicle's name, with drift at the right |

The flat face and vehicle picture shows only while the vehicle's model loads (P4), and always when
`MKW_FRONT_END_MODELS=0` (P8).

Each player's stage in the pictures:

| Stage | Players |
|---|---|
| Choosing a character | P7, P11 |
| Choosing a vehicle | P3, P5, P10 |
| Choosing drift | P2, P9 |
| Done | P1, P6, P12 |
| Model loading | P4 |
| Models off | P8 |

## Pictures

| | A | B |
|---|---|---|
| One TV, 12 players | ![](103-one-model-mockups/A-12-one-tv.png) | ![](103-one-model-mockups/B-12-one-tv.png) |
| One TV, 8 players | ![](103-one-model-mockups/A-8-one-tv.png) | ![](103-one-model-mockups/B-8-one-tv.png) |
| Two TVs, 8 players (big rows) | ![](103-one-model-mockups/A-8-two-tv.png) | ![](103-one-model-mockups/B-8-two-tv.png) |
| Two TVs, 12 players | ![](103-one-model-mockups/A-12-two-tv.png) | ![](103-one-model-mockups/B-12-two-tv.png) |
