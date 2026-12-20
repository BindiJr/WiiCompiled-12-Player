"""Doc 103: the one-model pick row, options A and B, plain drawn at the page's true sizes (1920x1080, rows 560 wide,
116 high at the usual rows, 182 high as two-TV big rows at 4 a side; pitch 125 / 192; top 146; columns x 30 and 1330).
No game art: shapes stand for the models and pictures."""
import sys
from PIL import Image, ImageDraw, ImageFont
OUT = sys.argv[1]
F = lambda s: ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', s)
NAME, SMALL, LABEL = F(36), F(28), F(20)
PCOL = {1: (240, 200, 0), 2: (20, 130, 240), 3: (225, 30, 30), 4: (40, 190, 70), 5: (150, 70, 255), 6: (255, 130, 0),
        7: (0, 200, 200), 8: (255, 90, 170), 9: (150, 150, 150), 10: (120, 80, 40), 11: (180, 230, 40), 12: (90, 90, 230)}
CHAR, VEH, DRIFT, DONE, LOAD, OFF = range(6)
P = {1: ('Mario', 'Standard Kart M', DONE), 2: ('Luigi', 'Classic Dragster', DRIFT), 3: ('Wario', 'Flame Flyer', VEH),
     4: ('Daisy', 'Daytripper', LOAD), 5: ('Funky Kong', 'Phantom', VEH), 6: ('Bowser', 'Wario Bike', DONE),
     7: ('Baby Mario', None, CHAR), 8: ('Dry Bowser', 'Flame Runner', OFF), 9: ('Peach', 'Mach Bike', DRIFT),
     10: ('King Boo', 'Offroader', VEH), 11: ('Toad', None, CHAR), 12: ('Rosalina', 'Quacker', DONE)}
STAGE = {CHAR: 'choosing character', VEH: 'choosing vehicle', DRIFT: 'choosing drift', DONE: 'done',
         LOAD: 'vehicle model loading', OFF: 'models off (=0)'}


def page(title):
    im = Image.new('RGB', (1920, 1080), (34, 34, 40))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 1919, 130), fill=(60, 60, 68))
    d.text((960, 66), title, font=F(44), fill=(235, 235, 235), anchor='mm')
    d.rectangle((0, 916, 1919, 1000), fill=(20, 20, 24))
    d.text((960, 958), 'Character, vehicle, then drift.  Everyone at once.', font=NAME, fill=(255, 255, 255), anchor='mm')
    return im, d


def grid(d, x0, x1):
    cols, w, h, g = 5, 128, 128, 8
    left = (x0 + x1 - (cols * w + (cols - 1) * g)) // 2
    for i in range(25):
        x, y = left + (i % cols) * (w + g), 160 + (i // cols) * (h + g)
        d.rectangle((x, y, x + w, y + h), fill=(70, 70, 82), outline=(110, 110, 125))
    d.text(((x0 + x1) // 2, 160 + 5 * (h + g) + 14), 'character cards (unchanged)', font=LABEL, fill=(150, 150, 160), anchor='mm')


def arrow(d, cx, cy, left, col, h):
    w = h * 0.55
    pts = [(cx + w / 2, cy - h / 2), (cx - w / 2, cy), (cx + w / 2, cy + h / 2)] if left else \
          [(cx - w / 2, cy - h / 2), (cx + w / 2, cy), (cx - w / 2, cy + h / 2)]
    d.polygon(pts, fill=col, outline=(255, 255, 255))


def model(d, box, stage):
    """The model spot: a stand-in shape for the game's model (standing driver, or driver on the kart); loading and
    models off: the flat face + vehicle picture instead."""
    x0, y0, x1, y1 = box
    cx, w, h = (x0 + x1) / 2, x1 - x0, y1 - y0
    if stage in (LOAD, OFF):
        s = min(h, w / 2) - 4
        d.rectangle((cx - s - 2, y1 - s, cx - 2, y1), fill=(200, 170, 120), outline=(255, 255, 255))
        d.rectangle((cx + 2, y1 - s, cx + s + 2, y1), fill=(120, 160, 200), outline=(255, 255, 255))
        d.text((cx, y0 + 2), 'flat picture', font=F(16), fill=(255, 230, 120), anchor='mt')
        return
    if stage == CHAR:  # standing driver
        hh = h * 0.92
        d.ellipse((cx - hh * 0.18, y1 - hh, cx + hh * 0.18, y1 - hh * 0.64), fill=(230, 200, 170))
        d.rounded_rectangle((cx - hh * 0.22, y1 - hh * 0.66, cx + hh * 0.22, y1), 8, fill=(200, 60, 60))
    else:  # on the kart, side-on
        kw, kh = min(w * 0.9, h * 1.7), h * 0.5
        d.rounded_rectangle((cx - kw / 2, y1 - kh * 0.95, cx + kw / 2, y1 - kh * 0.25), 10, fill=(90, 120, 210))
        for wx in (cx - kw * 0.32, cx + kw * 0.32):
            r = kh * 0.3
            d.ellipse((wx - r, y1 - 2 * r, wx + r, y1), fill=(25, 25, 25))
        hr = kh * 0.42
        d.ellipse((cx - hr, y1 - kh - 2 * hr, cx + hr, y1 - kh), fill=(230, 200, 170))
        d.rounded_rectangle((cx - hr * 0.9, y1 - kh * 1.05, cx + hr * 0.9, y1 - kh * 0.7), 5, fill=(200, 60, 60))


def plate(d, box, col, lit):
    d.rounded_rectangle(box, 10, fill=tuple(int(c * (0.55 if lit else 0.32)) + 18 for c in col),
                        outline=(255, 255, 255) if lit else col, width=3)


def option(d, box, text, col, focus, font=SMALL):
    d.rounded_rectangle(box, 8, fill=(46, 46, 54), outline=(255, 236, 60) if focus else (150, 150, 150), width=3)
    d.text(((box[0] + box[2]) / 2, (box[1] + box[3]) / 2 + 1), text, font=font, fill=(255, 240, 200), anchor='mm')
    if focus:
        arrow(d, box[0] - 16, (box[1] + box[3]) / 2, True, col, 34)
        arrow(d, box[2] + 16, (box[1] + box[3]) / 2, False, col, 34)


def fits(d, text, font, room, what):
    w = d.textlength(text, font=font)
    if w > room:
        print('PAST', what, text, w, room)
    return w <= room


def row(im, p, x0, y0, W, H, kind, far=False):
    name, veh, stage = P[p]
    col = PCOL[p]
    layer = Image.new('RGB', (W, H))
    d = ImageDraw.Draw(layer)
    plate(d, (0, 0, W - 1, H - 1), col, stage == DONE)
    # the tag
    d.rounded_rectangle((8, 8, 64, 40), 6, fill=col)
    d.text((36, 24), f'P{p}', font=F(22), fill=(0, 0, 0), anchor='mm')
    vstage = stage in (VEH, LOAD, OFF) or (stage == OFF)
    choosing_veh = stage in (VEH, LOAD) or (stage == OFF and veh)
    shown_veh = veh if stage != CHAR else None
    # the model spot, arrows either side while choosing a vehicle
    sx0, sx1 = 92, 280
    if kind == 'A':
        spot = (sx0, 6, sx1, H - 8)
    else:
        spot = (sx0, 6, sx1, H - 8 - 34)
        pb = (sx0 - 20, H - 8 - 30, sx1 + 20, H - 8)  # B: the smaller name plate under it
        d.rounded_rectangle(pb, 6, fill=(30, 30, 36), outline=(150, 150, 150), width=2)
        label = shown_veh or name
        f = F(22)
        fits(d, label, f, pb[2] - pb[0] - 8, f'B plate P{p}')
        d.text(((pb[0] + pb[2]) / 2, (pb[1] + pb[3]) / 2 + 1), label, font=f, fill=(255, 255, 255), anchor='mm')
    model(d, spot, stage if stage != OFF else OFF)
    if choosing_veh:
        cy = (spot[1] + spot[3]) / 2
        arrow(d, sx0 - 12, cy, True, col, 40)
        arrow(d, sx1 + 12, cy, False, col, 40)
    # right of the spot: the name strip (A) / the character's name (B), then drift
    tx = sx1 + 30
    room = W - 20 - tx
    if kind == 'A':
        ny = 30 if H < 150 else 48
        d.rectangle((tx - 6, ny - 22, W - 14, ny + 22), fill=(24, 24, 30))
        fits(d, name, NAME, room, f'A name P{p}')
        d.text((tx, ny), name, font=NAME, fill=(255, 255, 255) if stage != CHAR else (180, 180, 180), anchor='lm')
        if shown_veh and choosing_veh:  # (once picked, the model shows it; the line gives way to drift)
            fits(d, shown_veh, SMALL, room, f'A vehicle P{p}')
            d.text((tx, ny + 38), shown_veh, font=SMALL, fill=(255, 236, 60) if choosing_veh else (220, 220, 220), anchor='lm')
    else:
        ny = 30 if H < 150 else 48
        fits(d, name, NAME, room, f'B name P{p}')
        d.text((tx, ny), name, font=NAME, fill=(255, 255, 255) if stage != CHAR else (180, 180, 180), anchor='lm')
    ly = H - 30 if H < 150 else H - 46
    if stage == DRIFT:
        option(d, (tx + 22, ly - 19, W - 36, ly + 19), 'Modern', col, True)
    elif stage == DONE:
        option(d, (tx + 22, ly - 19, W - 36, ly + 19), 'Classic', col, False)
    # what the row shows (outside the drawn game page, for the reader)
    if far:
        layer = Image.blend(layer, Image.new('RGB', (W, H), (34, 34, 40)), 0.45)
    im.paste(layer, (x0, y0))


def one_tv(kind, n, out):
    im, d = page(f'Option {kind}: one TV, {n} players (rows 560 x 116)')
    grid(d, 600, 1320)
    for p in range(1, n + 1):
        x0 = 30 if p % 2 else 1330
        y0 = 146 + ((p - 1) // 2) * 125
        row(im, p, x0, y0, 560, 116, kind)
    im.save(out)


def two_tv(kind, n, out):
    per = n // 2
    big = per <= 5
    H = (760 - (per - 1) * 10) // per if big else 116
    pitch = H + 10 if big else 125
    im, d = page(f'Option {kind}: two TVs, {n} players, TV 1 (rows 560 x {H}; right: TV 2, dimmed)')
    grid(d, 600, 1320)
    for i in range(per):
        row(im, 1 + 2 * i, 30, 146 + i * pitch, 560, H, kind)
        row(im, 2 + 2 * i, 1330, 146 + i * pitch, 560, H, kind, far=True)
    im.save(out)


for k in 'AB':
    one_tv(k, 12, f'{OUT}/{k}-12-one-tv.png')
    one_tv(k, 8, f'{OUT}/{k}-8-one-tv.png')
    two_tv(k, 8, f'{OUT}/{k}-8-two-tv.png')
    two_tv(k, 12, f'{OUT}/{k}-12-two-tv.png')
print('done')
