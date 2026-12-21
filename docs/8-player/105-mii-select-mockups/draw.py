"""Doc 105: picking a Mii on our Characters & Vehicles page, options B (the game's Mii panel in the middle, shared)
and C (the game's look in each player's own row), drawn at the page's true sizes (1920x1080; doc 103's rows: usual
560 x 116, pitch 125, top 146; big rows on two TVs 560 x 182, pitch 192; columns at x 30 and x 1330).
Plain shapes only: no game art. Faces are drawn heads; the panel copies the game's colours (dark blue, stripes, white
rim, gold frames) by eye from a capture of the game's own Mii page.
Usage: python draw.py <out dir>"""
import sys
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1]
F = lambda s: ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', s)
PCOL = {1: (240, 200, 0), 2: (20, 130, 240), 3: (225, 30, 30), 4: (40, 190, 70), 5: (150, 70, 255), 6: (255, 130, 0),
        7: (0, 200, 200), 8: (255, 90, 170), 9: (150, 150, 150), 10: (120, 80, 40), 11: (180, 230, 40), 12: (90, 90, 230)}
GOLD, GOLD_DIM = (225, 190, 40), (150, 125, 30)
PANEL, STRIPE, RIM = (12, 48, 72), (8, 36, 56), (235, 235, 240)
SKIN = [(235, 200, 165), (190, 135, 95), (120, 80, 55), (245, 215, 185), (215, 170, 130), (160, 110, 75)]
HAIR = [(60, 40, 25), (150, 100, 50), (30, 25, 20), (200, 160, 80), (90, 55, 30), (20, 20, 20)]
CHARS = {1: 'Mario', 2: 'Luigi', 4: 'Daisy', 5: 'Funky Kong', 7: 'Baby Mario', 8: 'Dry Bowser', 10: 'King Boo',
         11: 'Toad', 12: 'Rosalina'}
VEH = {1: 'Standard Kart M', 2: 'Classic Dragster', 4: 'Daytripper', 5: 'Phantom', 8: 'Flame Runner', 10: 'Offroader',
       12: 'Quacker'}
# The Mii players in every picture: 3 choosing on the console tab, 6 choosing a guest, 9 done (a Mii, outfit B).
MIIS = ['Alex', 'Sam', 'Jordan', 'Riley', 'Casey', 'Taylor', 'Morgan', 'Jamie', 'Drew', 'Quinn', 'Avery', 'Kai']
CHOOSE = {3: ('Wii Console', 4, 12, 'A'), 6: ('Guest', 1, 6, 'A')}
DONE_MII = {9: ('Jamie', 'B')}
CHOOSE_B = {3: ('Wii Console', 4, 12, 'A'), 6: ('Wii Console', 1, 12, 'A')}  # one panel: one tab for all


def page(title, note):
    im = Image.new('RGB', (1920, 1080), (34, 34, 40))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 1919, 130), fill=(60, 60, 68))
    d.text((960, 52), title, font=F(40), fill=(235, 235, 235), anchor='mm')
    d.text((960, 104), note, font=F(24), fill=(190, 190, 200), anchor='mm')
    d.rectangle((0, 916, 1919, 1000), fill=(20, 20, 24))
    d.text((960, 958), 'Character, vehicle, then drift.  Everyone at once.', font=F(36), fill=(255, 255, 255), anchor='mm')
    return im, d


def face(d, cx, cy, s, k, frame=None, lit=False, dim=False):
    """A Mii head of size s (the cell), with the game's gold frame; lit = the cursor's face (gold wash, as the game)."""
    if frame:
        d.rectangle((cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2), fill=(70, 70, 20) if lit else (10, 30, 45),
                    outline=frame, width=3 if lit else 2)
    sk, hr = SKIN[k % 6], HAIR[k % 6]
    if dim:
        sk, hr = tuple(c // 2 for c in sk), tuple(c // 2 for c in hr)
    r = s * 0.36
    d.ellipse((cx - r, cy - r * 1.05, cx + r, cy + r * 0.95), fill=hr)  # hair
    d.ellipse((cx - r * 0.82, cy - r * 0.7, cx + r * 0.82, cy + r * 0.95), fill=sk)  # face
    e = max(2, r * 0.1)
    for ex in (-0.32, 0.32):
        d.ellipse((cx + ex * r - e, cy + r * 0.1 - e, cx + ex * r + e, cy + r * 0.1 + e), fill=(20, 20, 20))
    d.rectangle((cx - r * 0.25, cy + r * 0.55, cx + r * 0.25, cy + r * 0.6), fill=(120, 50, 50))


def arrow(d, cx, cy, left, col, h):
    w = h * 0.55
    pts = [(cx + w / 2, cy - h / 2), (cx - w / 2, cy), (cx + w / 2, cy + h / 2)] if left else \
          [(cx - w / 2, cy - h / 2), (cx + w / 2, cy), (cx - w / 2, cy + h / 2)]
    d.polygon(pts, fill=col, outline=(255, 255, 255))


def tag(d, x, y, p, dim=False):
    col = PCOL[p] if not dim else tuple(c // 2 for c in PCOL[p])
    d.rounded_rectangle((x, y, x + 56, y + 30), 5, fill=col)
    d.text((x + 28, y + 15), f'P{p}', font=F(22), fill=(0, 0, 0) if sum(col) > 400 else (255, 255, 255), anchor='mm')


def plate(d, x0, y0, x1, y1, text, size):
    """The game's name plate: a dark bar with a gold glow in the middle."""
    d.rectangle((x0, y0, x1, y1), fill=(25, 30, 30))
    w = x1 - x0
    for i in range(12):
        a = 1 - i / 12
        d.rectangle((x0 + w * (0.5 - 0.42 * a), y0 + 2, x1 - w * (0.5 - 0.42 * a), y1 - 2),
                    fill=(int(25 + 90 * (1 - a) ** 0.3 * 0.6), int(30 + 80 * (1 - a) ** 0.3 * 0.6), 20))
    d.text(((x0 + x1) / 2, (y0 + y1) / 2), text, font=F(size), fill=(255, 255, 255), anchor='mm', stroke_width=2,
           stroke_fill=(0, 0, 0))


def outfit(d, x, y, which, col, size=22):
    for i, o in enumerate('AB'):
        on = o == which
        bx = x + i * 52
        d.rounded_rectangle((bx, y, bx + 46, y + 30), 5, fill=col if on else (40, 40, 46),
                            outline=(255, 255, 255) if on else (90, 90, 100), width=2)
        d.text((bx + 23, y + 15), o, font=F(size), fill=(0, 0, 0) if on and sum(col) > 400 else (255, 255, 255), anchor='mm')


def row_plain(d, x0, y0, w, h, p, dim=False, waiting=False):
    col = PCOL[p]
    bg = tuple(int(c * 0.35) for c in col)
    if dim:
        bg = tuple(c // 2 for c in bg)
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=bg, outline=col if not dim else bg, width=3)
    tag(d, x0 + 8, y0 + 8, p, dim)
    fc = (255, 255, 255) if not dim else (130, 130, 130)
    if p in DONE_MII:
        name, o = DONE_MII[p]
        face(d, x0 + 150, y0 + h * 0.45, min(h - 30, 110), MIIS.index(name), frame=GOLD_DIM if dim else GOLD, dim=dim)
        d.text((x0 + 290, y0 + 34), name, font=F(36), fill=fc, anchor='lm')
        d.text((x0 + 290, y0 + h - 30), f'Mii, outfit {o}', font=F(28), fill=(200, 200, 200) if not dim else fc, anchor='lm')
        return
    s = min(h - 30, 90)
    d.ellipse((x0 + 150 - s / 2, y0 + 14, x0 + 150 + s / 2, y0 + 14 + s * 0.5), fill=(230, 200, 170) if not dim else (110, 95, 80))
    d.rounded_rectangle((x0 + 100, y0 + 14 + s * 0.45, x0 + 200, y0 + 14 + s * 0.85), 10, fill=(70, 90, 200) if not dim else (40, 50, 100))
    d.text((x0 + 290, y0 + 34), CHARS.get(p, 'Peach'), font=F(36), fill=fc, anchor='lm')
    if waiting:
        d.text((x0 + 290, y0 + h - 30), 'waits for the Miis', font=F(26), fill=(255, 210, 90), anchor='lm')
    elif p in VEH:
        d.text((x0 + 290, y0 + h - 30), VEH[p], font=F(28), fill=(200, 200, 200) if not dim else fc, anchor='lm')


def row_c(d, x0, y0, w, h, p, dim=False):
    """Option C: the player's own row becomes the game's Mii strip while they choose."""
    tab, idx, count, o = CHOOSE[p]
    col = PCOL[p] if not dim else tuple(c // 2 for c in PCOL[p])
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=PANEL if not dim else (8, 24, 36), outline=col, width=3)
    for yy in range(y0 + 4, y0 + h - 3, 6):
        d.line((x0 + 3, yy, x0 + w - 3, yy), fill=STRIPE)
    tag(d, x0 + 8, y0 + 8, p, dim)
    big = h > 150
    c, n = (118, 78) if big else (74, 44)
    gap = 8 if big else 6
    cy = y0 + (16 + c / 2 if big else 6 + c / 2)
    cx = x0 + (215 if big else 230)
    order = [-1, 0, 1] if big else [-2, -1, 0, 1, 2]
    xs, x = [], cx
    for k in order:
        if k == 0:
            xs.append(cx)
        else:
            sgn = 1 if k > 0 else -1
            xs.append(cx + sgn * (c / 2 + gap + n / 2 + (abs(k) - 1) * (n + gap)))
    base = 0 if tab == 'Wii Console' else 6
    for k, xx in zip(order, xs):
        i = idx - 1 + k
        if 0 <= i < count:
            face(d, xx, cy, c if k == 0 else n, base + i, frame=GOLD if k == 0 else GOLD_DIM, lit=k == 0, dim=dim)
    span = c / 2 + gap + n + (0 if big else gap + n)
    arrow(d, cx - span - 16, cy, True, col, 30 if big else 24)
    arrow(d, cx + span + 16, cy, False, col, 30 if big else 24)
    name = MIIS[(base + idx - 1) % 12] if tab == 'Wii Console' else 'Player'
    rx = x0 + (412 if big else 402)
    if big:
        plate(d, cx - 150, y0 + h - 44, cx + 150, y0 + h - 8, name, 32)
        d.text((rx + 70, y0 + 30), tab, font=F(22), fill=(230, 230, 230), anchor='mm')
        d.text((rx + 70, y0 + 60), f'{idx} / {count}', font=F(22), fill=(200, 200, 200), anchor='mm')
        d.text((rx + 70, y0 + 104), 'outfit', font=F(20), fill=(200, 200, 200), anchor='mm')
        outfit(d, rx + 22, y0 + 120, o, col)
    else:
        plate(d, cx - 150, y0 + h - 32, cx + 150, y0 + h - 4, name, 24)
        d.text((rx + 74, y0 + 18), f'{tab} {idx}/{count}', font=F(18), fill=(230, 230, 230), anchor='mm')
        d.text((rx + 70, y0 + 46), 'outfit', font=F(18), fill=(200, 200, 200), anchor='mm')
        outfit(d, rx + 22, y0 + 62, o, col)


def row_b(d, x0, y0, w, h, p, dim=False):
    """Option B: a choosing player's row shows the Mii under their cursor in the middle panel and the outfit."""
    tab, idx, count, o = CHOOSE_B[p]
    col = PCOL[p] if not dim else tuple(c // 2 for c in PCOL[p])
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=tuple(int(c * 0.35) for c in col), outline=col, width=3)
    tag(d, x0 + 8, y0 + 8, p, dim)
    base = 0 if tab == 'Wii Console' else 6
    s = min(h - 30, 110)
    face(d, x0 + 150, y0 + h * 0.45, s, base + idx - 1, frame=GOLD_DIM if dim else GOLD, lit=not dim, dim=dim)
    name = MIIS[(base + idx - 1) % 12] if tab == 'Wii Console' else 'Player'
    plate(d, x0 + 260, y0 + 14, x0 + w - 14, y0 + 58, name, 30)
    d.text((x0 + 300, y0 + h - 30), 'outfit', font=F(24), fill=(220, 220, 220), anchor='mm')
    outfit(d, x0 + 350, y0 + h - 45, o, col)


def grid(d, x0, x1, top=160):
    cols, w, h, g = 5, 128, 128, 8
    left = (x0 + x1 - (cols * w + (cols - 1) * g)) // 2
    for i in range(25):
        x, y = left + (i % cols) * (w + g), top + (i // cols) * (h + g)
        d.rectangle((x, y, x + w, y + h), fill=(70, 70, 82), outline=(110, 110, 125))
    x, y = left + 4 * (w + g), top + 4 * (h + g)
    d.rectangle((x, y, x + w, y + h), fill=(170, 30, 30), outline=(255, 255, 255), width=2)
    d.ellipse((x + 24, y + 24, x + w - 24, y + h - 24), fill=(40, 190, 230))
    d.text((x + w / 2, y + h / 2), 'Mii', font=F(34), fill=(255, 255, 255), anchor='mm')
    d.text(((x0 + x1) // 2, top + 5 * (h + g) + 14), 'character cards (unchanged); the Mii card last', font=F(20),
           fill=(150, 150, 160), anchor='mm')


def panel(d, x0, x1, cursors):
    """Option B: the game's Mii panel in the grid's place: tabs, 5 x 2 faces a sheet, P tags on the faces players are on."""
    y0, y1 = 150, 900
    d.rounded_rectangle((x0, y0, x1, y1), 14, fill=PANEL, outline=RIM, width=6)
    for yy in range(y0 + 8, y1 - 6, 7):
        d.line((x0 + 8, yy, x1 - 8, yy), fill=STRIPE)
    tw = 240
    for i, (t, on) in enumerate((('Wii Console', True), ('Guest', False))):
        tx = x0 + 70 + i * (tw + 80)
        d.rectangle((tx, y0 + 26, tx + tw, y0 + 84), fill=(150, 40, 20) if on else (50, 45, 35), outline=GOLD, width=3)
        d.text((tx + tw / 2, y0 + 55), t, font=F(32), fill=(255, 245, 220) if on else (180, 170, 150), anchor='mm',
               stroke_width=2, stroke_fill=(0, 0, 0))
    d.text(((x0 + x1) / 2, y0 + 560), 'sheet 1 / 2', font=F(26), fill=(230, 230, 230), anchor='mm')
    cell, gap = 112, 18
    left = (x0 + x1 - (5 * cell + 4 * gap)) / 2
    for i in range(10):
        cx = left + (i % 5) * (cell + gap) + cell / 2
        cy = y0 + 180 + (i // 5) * (cell + 70) + cell / 2
        on = [p for p, j in cursors if j == i]
        face(d, cx, cy, cell, i, frame=GOLD if on else GOLD_DIM, lit=bool(on))
        for k, p in enumerate(on):
            tag(d, cx - cell / 2 + k * 58, cy - cell / 2 - 26, p)
    arrow(d, x0 + 30, y0 + 360, True, (230, 230, 230), 44)
    arrow(d, x1 - 30, y0 + 360, False, (230, 230, 230), 44)
    d.text(((x0 + x1) / 2, y0 + 640), 'Left / right: Mii.  L / R: sheet or tab.', font=F(26), fill=(230, 230, 230), anchor='mm')
    d.text(((x0 + x1) / 2, y0 + 680), 'Up / down: outfit A or B.  A: take it.  B: back.', font=F(26), fill=(230, 230, 230), anchor='mm')


def layout(option, players, two_tv, tv_players, other):
    n = len(players)
    big = two_tv and len(tv_players) <= 4
    h, pitch = (182, 192) if big else (116, 125)
    note = {('C', False): 'Option C: each player chooses in their own row (P3 on the Wii Console tab, P6 a guest; P9 done)',
            ('C', True): 'Option C: each player chooses in their own row; right: the other TV, dimmed',
            ('B', False): "Option B: the game's Mii panel in the middle, shared; the others wait",
            ('B', True): "Option B: the panel shows on this TV only; the other TV keeps its cards"}[(option, two_tv)]
    tvs = 'two TVs, TV 1' if two_tv else 'one TV'
    im, d = page(f'Option {option}: {n} players, {tvs} (rows 560 x {h})', note)
    if two_tv:
        left, right = tv_players, other
    else:
        left, right = players[0::2], players[1::2]
    choosing_here = any(p in CHOOSE for p in (left if two_tv else players))
    for col, (x0, group) in enumerate(((30, left), (1330, right))):
        dim = two_tv and col == 1
        for k, p in enumerate(group):
            y0 = 146 + k * pitch
            if p in CHOOSE and option == 'C':
                row_c(d, x0, y0, 560, h, p, dim)
            elif p in CHOOSE:
                row_b(d, x0, y0, 560, h, p, dim)
            else:
                row_plain(d, x0, y0, 560, h, p, dim, waiting=option == 'B' and choosing_here and not dim and p not in DONE_MII and p not in VEH)
    if option == 'B' and choosing_here:
        panel(d, 610, 1310, [(p, CHOOSE_B[p][1] - 1) for p in (left if two_tv else players) if p in CHOOSE])
    else:
        grid(d, 590, 1330)
    return im


for option in 'CB':
    for n in (12, 8):
        ps = list(range(1, n + 1))
        layout(option, ps, False, None, None).save(f'{OUT}/{option}-{n}-one-tv.png')
        half = n // 2
        layout(option, ps, True, ps[:half], ps[half:]).save(f'{OUT}/{option}-{n}-two-tv.png')
print('ok')
