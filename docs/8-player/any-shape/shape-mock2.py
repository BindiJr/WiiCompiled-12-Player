"""Any-shape mockups, round 2 (doc 40 4y): Characters & Vehicles and Courses laid out anew for each window shape.
Real pieces: the game's backdrop captured at each shape, its font and icons, the course movies' frames, and the kart
models cut from 4K captures. 1 px = 1 dp (page 1080 dp tall). Pictures are not committed (game art)."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage
sys.path.insert(0, 'D:/mariokart_8_player/frontend-study/redo')
import mock2 as M
CAPS = 'D:/mariokart_8_player/menu-res-fixes-out/shapes2'
OUT = CAPS + '/mock'
os.makedirs(OUT, exist_ok=True)
BANDS = 'D:/mariokart_8_player/frontend-study/thp/bands'
CUPS = [('kinoko', 'kinoko', 'Mushroom', ['Luigi Circuit', 'Moo Moo Meadows', 'Mushroom Gorge', "Toad's Factory"]),
        ('koura', 'koura', 'Shell', ['GCN Peach Beach', 'DS Yoshi Falls', 'SNES Ghost Valley 2', 'N64 Mario Raceway']),
        ('flower', 'flower', 'Flower', ['Mario Circuit', 'Coconut Mall', 'DK Summit', "Wario's Gold Mine"]),
        ('banana', 'banana', 'Banana', ['N64 Sherbet Land', 'GBA Shy Guy Beach', 'DS Delfino Square', 'GCN Waluigi Stadium']),
        ('star', 'star', 'Star', ['Daisy Circuit', 'Koopa Cape', 'Maple Treeway', 'Grumble Volcano']),
        ('konoha', 'konoha', 'Leaf', ['DS Desert Hills', 'GBA Bowser Castle 3', "N64 DK's Jungle Parkway", 'GCN Mario Circuit']),
        ('oukan', 'special', 'Special', ['Dry Dry Ruins', 'Moonview Highway', "Bowser's Castle", 'Rainbow Road']),
        ('thunder', 'thunder', 'Lightning', ['SNES Mario Circuit 3', 'DS Peach Gardens', 'GCN DK Mountain', "N64 Bowser's Castle"])]
COURSES = [n for c in CUPS for n in c[3]]
CODES = ['baby_mario', 'baby_luigi', 'baby_peach', 'baby_daisy', 'kinopio', 'kinopico', 'noko', 'karon', 'mario', 'luigi',
         'peach', 'daisy', 'yoshi', 'catherine', 'didy', 'koopa_jr', 'wario', 'waluigi', 'donky', 'koopa', 'teresa',
         'roseta', 'funky', 'hone_koopa']
NAMES = [dict(M.CARDS)[c] for c in CODES]
OK, DRIFT, VEH, CHAR = 'ok', 'drift', 'veh', 'char'
# player: card, vehicle, stage, drift, vote (cup, row), vote in?
P = {1: (8, 'Standard Kart M', OK, 1, (2, 1), 0), 2: (9, 'Classic Dragster', DRIFT, 0, (4, 3), 1),
     3: (17, 'Piranha Prowler', OK, 1, (5, 3), 1), 4: (12, 'Wild Wing', DRIFT, 1, (2, 2), 0),
     5: (11, 'Daytripper', OK, 1, (1, 1), 1), 6: (4, 'Blue Falcon', DRIFT, 1, (6, 2), 1),
     7: (0, None, CHAR, 1, (2, 3), 0), 8: (5, 'Bullet Bike', VEH, 1, (1, 2), 1), 9: (19, 'Wario Bike', OK, 1, (7, 1), 1),
     10: (18, 'Shooting Star', DRIFT, 1, (2, 0), 0), 11: (16, None, CHAR, 1, (1, 3), 1), 12: (22, 'Phantom', VEH, 1, (7, 2), 1)}
VEHICLES = ['Standard Kart M', 'Classic Dragster', 'Piranha Prowler', 'Standard Bike M', 'Cheep Charger', 'Dolphin Dasher',
            'Super Blooper', 'Shooting Star', 'Tiny Titan', 'Magikruiser', 'Honeycoupe', 'Offroader', 'Flame Flyer', 'Jetsetter']
used = {}   # smallest cap height drawn, by picture


def fit(names, size, room):
    """One size for a role in a layout: the largest up to `size` at which every name it may hold fits `room`."""
    while max(M.F.width(n, size) for n in names) > room: size -= 0.5
    return size


def split2(n):
    """A name on two lines, at the space that leaves the widest line narrowest."""
    w = n.split(' ')
    if len(w) == 1: return w
    return min(([' '.join(w[:i]), ' '.join(w[i:])] for i in range(1, len(w))), key=lambda t: max(M.F.width(x, 20) for x in t))


def fit2(size, room): return fit([x for n in COURSES for x in split2(n)], size, room)


def T2(im, xy, s, size, style, room):
    if M.F.width(s, size) <= room: return T(im, xy, s, size, style)
    for k, x in enumerate(split2(s)): T(im, (xy[0], xy[1] + (k - 0.5) * cap(size) * 1.42), x, size, style)


def cap(size): return size * 27.0 / M.F.cellH


def T(im, xy, s, size, style, anchor='mm'):
    im.info['caps'] = min(im.info.get('caps', 99), cap(size))
    M.F.draw(im, xy, s, size, fill=style[0], outline=style[1], anchor=anchor)


def cut_models():
    """The model in each 16:9 panel: a panel's plate has one colour a row, so whatever differs from its row is model."""
    out = {}
    for src, n in (('p12', 12), ('p4', 4)):
        im = np.asarray(Image.open(f'{CAPS}/{src}/fe-chars-rml.bmp').convert('RGB')).astype(int)
        al = np.asarray(Image.open(f'{CAPS}/{src}/fe-chars-rml-alpha.bmp').convert('L')).astype(int)
        for p in range(1, n + 1):
            i = p - 1
            if n == 12:
                side, r = divmod(i, 6); row, col = divmod(r, 3)
                x0, y0 = (30, 1330)[side] + col * 190, 148 + row * 381
                box = (x0 + (44 if P[p][2] == VEH else 8), y0 + (0 if p == 11 else 38), x0 + (136 if P[p][2] == VEH else 172), y0 + (142 if p == 11 else 155))
            else:
                x0 = (30, 316, 1330, 1616)[i]
                box = (x0 + 10, 340, x0 + 264, 560)
            x0, y0, x1, y1 = [v * 2 for v in box]
            c, a = im[y0:y1, x0:x1], al[y0:y1, x0:x1]
            ref, refa = np.median(np.concatenate([c[:, :6], c[:, -6:]], 1), 1)[:, None], np.median(np.concatenate([a[:, :6], a[:, -6:]], 1), 1)[:, None]
            m = (np.abs(c - ref).max(2) > 16) | (a - refa > 14)
            if p == 11 and n == 12: m = m & (np.abs(c - ref).max(2) > 34); m[:80, :156] = False   # the page's P11 tag
            m = ndimage.binary_fill_holes(ndimage.binary_closing(m, iterations=2))
            lab, k = ndimage.label(m)
            if k == 0: continue
            sz = ndimage.sum(m, lab, range(1, k + 1)); keep = np.isin(lab, 1 + np.flatnonzero(sz > 60))
            if p == 11 and n == 12: keep = lab == 1 + int(np.argmax(sz))
            soft = ndimage.gaussian_filter(keep.astype(float), 0.7) * 255
            rgba = np.dstack([c, np.where(keep, np.maximum(soft, 200), 0)]).clip(0, 255).astype(np.uint8)
            ys, xs = np.where(keep)
            out[p] = Image.fromarray(rgba, 'RGBA').crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))
    return out


MODELS = cut_models()


def model(im, p, cx, floor, w, h):
    s = MODELS[p]; k = min(w / s.width, h / s.height)
    s = s.resize((round(s.width * k), round(s.height * k)), Image.LANCZOS)
    im.alpha_composite(s, (int(cx - s.width / 2), int(floor - s.height)))


def base(shape):
    src, W = {'4-3': ('g43', 1440), '21-9': ('g219', 2520), '32-9': ('g329', 3840)}[shape]
    return Image.open(f'{CAPS}/{src}/fe-chars.bmp').convert('RGB').resize((W, 1080), Image.LANCZOS).convert('RGBA')


SRC = None
def chrome(im, title, hint, x0, x1, facts=None):
    """Title and Back at the content's left edge, the hint and the race facts at its right one."""
    global SRC
    if SRC is None:
        SRC = Image.open(f'{CAPS}/p12/fe-chars-rml.bmp').convert('RGB'); SRC.putalpha(Image.open(f'{CAPS}/p12/fe-chars-rml-alpha.bmp').convert('L'))
    T(im, (x0 + 40, 74), title, M.TITLE, M.TITLE_STYLE, 'lm')
    if facts: T(im, (x1 - 20, 74), facts, M.TITLE, M.TITLE_STYLE, 'rm')
    back = SRC.crop((264, 1870, 904, 2046)).resize((320, 88), Image.LANCZOS)
    im.alpha_composite(back, (x0 + 60, 935))
    T(im, (x1 - 40, 960), hint, fit([hint], M.BODY, x1 - 40 - (x0 + 420)), M.WHITE, 'rm')


def numtag(im, cx, cy, p):
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((cx - 17, cy - 14, cx + 17, cy + 14), 6, fill=M.PCOL[p] + (255,), outline=(255, 255, 255, 255), width=2)
    T(im, (cx, cy + 1), str(p), M.SZ(20), M.WHITE)


def option(im, box, word, p, on, size):
    x0, y0, x1, y1 = [int(v) for v in box]
    M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=on, dim=not on)
    T(im, ((x0 + x1) / 2, (y0 + y1) / 2 + 1), word, size, M.LIT if on else M.DIM)


def panel(im, box, p, names, vehs):
    """A player's own panel: tag, the model as big as the panel allows, name, vehicle, then drift or OK!."""
    x0, y0, x1, y1 = [int(v) for v in box]; w, h = x1 - x0, y1 - y0; cx = (x0 + x1) / 2
    card, veh, stage, drift, *_ = P[p]
    M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=stage == OK, dim=stage != OK)
    small = h < 300
    foot, line_v, line_n = (44, 40, 46) if small else (62, 50, 58)
    yf = y1 - foot; yv = yf - line_v; yn = yv - line_n
    pad = 44 if stage == VEH else 14
    mw, mh = w - 2 * pad, yn - y0 - (18 if stage == CHAR else 34 if small else 50); m = MODELS[p]
    lift = max(0, mh - m.height * min(mw / m.width, mh / m.height)) * 0.42 if h > 500 else 0
    model(im, p, cx, yn - 6 - lift, mw, mh)
    M.tag(im, x0 + 48, y0 + 25, p)
    if stage == VEH:
        for left, ax in ((True, x0 + 24), (False, x1 - 24)): M.arrow(im, ax, (y0 + yn) / 2 + 10, left, M.PCOL[p], h=44)
    T(im, (cx, yn + line_n / 2), NAMES[card], names, M.WHITE)
    T(im, (cx, yv + line_v / 2 - 3), veh or 'Vehicle', vehs, M.LIT if veh else M.DIM)
    if stage == OK: T(im, (cx, yf + foot / 2 - 4), 'OK!', M.SZ(30 if small else 42), M.FOCUS)
    elif stage == DRIFT:
        g = 8; bw = min((w - 3 * g) / 2, 210); bx = cx - bw - g / 2; s = fit(['Classic', 'Modern'], M.SZ(28), bw - 14)
        option(im, (bx, yf, bx + bw, y1 - 10), 'Classic', p, drift == 1, s)
        option(im, (bx + bw + g, yf, bx + 2 * bw + g, y1 - 10), 'Modern', p, drift == 0, s)


def panel_wide(im, box, p, names, vehs):
    """The same panel lying down: the model fills the left, the words the right."""
    x0, y0, x1, y1 = [int(v) for v in box]; w, h = x1 - x0, y1 - y0
    card, veh, stage, drift, *_ = P[p]; mw = int(w * 0.55); tx = x0 + mw + (w - mw) / 2 - 4; tw = w - mw - 16
    M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=stage == OK, dim=stage != OK)
    pad = 46 if stage == VEH else 12
    model(im, p, x0 + mw / 2, y1 - 14, mw - 2 * pad, h - (28 if stage == CHAR else 46)); M.tag(im, x0 + 48, y0 + 25, p)
    if stage == VEH:
        for left, ax in ((True, x0 + 24), (False, x0 + mw - 24)): M.arrow(im, ax, y0 + h / 2 + 12, left, M.PCOL[p], h=48)
    T(im, (tx, y0 + 56), NAMES[card], names, M.WHITE)
    v = [veh or 'Vehicle']
    if M.F.width(v[0], vehs) > tw: v = split2(v[0])
    for k, x in enumerate(v): T(im, (tx, y0 + 118 + (k - (len(v) - 1) / 2) * 32), x, vehs, M.LIT if veh else M.DIM)
    if stage == OK: T(im, (tx, y1 - 50), 'OK!', M.SZ(46), M.FOCUS)
    elif stage == DRIFT:
        bw = (tw - 8) / 2; s = fit(['Classic', 'Modern'], M.SZ(28), bw - 12); bx = tx - tw / 2
        option(im, (bx, y1 - 70, bx + bw, y1 - 18), 'Classic', p, drift == 1, s)
        option(im, (bx + bw + 8, y1 - 70, bx + tw, y1 - 18), 'Modern', p, drift == 0, s)


def panels(im, players, x0, y0, cols, w, h, gap=10):
    ns, vs = fit(NAMES, M.SZ(34 if h > 300 else 28), w - 28), fit(VEHICLES, M.SZ(26 if h > 300 else 22), w - 24)
    if w > h * 1.6: ns, vs = fit(NAMES, M.SZ(34), w * 0.45 - 14), fit([x for n in VEHICLES for x in (split2(n))], M.SZ(27), w * 0.45 - 14)
    vs = min(vs, ns * 0.92)
    for i, p in enumerate(players):
        r, c = divmod(i, cols)
        (panel_wide if w > h * 1.6 else panel)(im, (x0 + c * (w + gap), y0 + r * (h + gap), x0 + c * (w + gap) + w, y0 + r * (h + gap) + h), p, ns, vs)


def cards(im, players, x0, y0, cols, w, h, gap, outfits='wide', oh=0):
    who = {}
    for p in players: who.setdefault(P[p][0], []).append(p)
    items = CODES + (['mii_suit_a', 'mii_suit_b'] if outfits == 'tiles' else [])
    if outfits == 'tiles': items = CODES[:12] + ['mii_suit_a'] + CODES[12:] + ['mii_suit_b']
    for i, code in enumerate(items):
        r, c = divmod(i, cols); bx, by = int(x0 + c * (w + gap)), int(y0 + r * (h + gap))
        ps = who.get(CODES.index(code), []) if code in CODES else []
        M.plate(im, (bx, by, bx + w, by + h), M.PCOL[ps[0]] if ps else None, lit=bool(ps))
        k = min(w, h) - 18
        M.put(im, M.tex(f'tt_{code}_64x64').resize((k, k), Image.LANCZOS), bx + w / 2, by + h / 2 + 2)
        for q in ps: numtag(im, bx + w / 2, by + 2, q)
    if outfits == 'wide':
        tw = cols * (w + gap) - gap; bw = (tw - gap) // 2; by = int(y0 + (24 // cols) * (h + gap))
        for k, (code, name) in enumerate((('mii_suit_a', 'Outfit A'), ('mii_suit_b', 'Outfit B'))):
            bx = int(x0 + k * (bw + gap)); M.plate(im, (bx, by, bx + bw, by + oh))
            M.put(im, M.tex(f'tt_{code}_64x64').resize((oh - 20, oh - 20), Image.LANCZOS), bx + 14 + oh / 2, by + oh / 2)
            T(im, (bx + oh + (bw - oh) / 2 + 4, by + oh / 2), name, M.SZ(32), M.WHITE)


HINT_CH, HINT_CO = 'Character, vehicle, then drift.  Everyone at once.', 'Everyone: pick a course, A to vote.  B: take it back.  Y: random.'
ALL, FOUR = list(range(1, 13)), [1, 2, 3, 4]
GRID = dict(cols=6, w=132, h=142, gap=8, oh=132)      # 832 wide, 732 tall
GW = 6 * 140 - 8


def chars_wide(shape, width, players, cols, pw, ph, rows):
    im = base(shape); cx = im.width / 2; y0 = 148
    side = cols * (pw + 10) - 10; g = (width - GW - 2 * side) / 2; g = min(g, 40)
    half = len(players) // 2
    cards(im, players, cx - GW / 2, y0 + 8, **GRID)
    xl, xr = cx - GW / 2 - g - side, cx + GW / 2 + g
    panels(im, players[:half], xl, y0, cols, pw, ph); panels(im, players[half:], xr, y0, cols, pw, ph)
    cw = max(width, 1880) if width < 2000 else width
    chrome(im, 'Characters & Vehicles', HINT_CH, int(cx - cw / 2), int(cx + cw / 2))
    return im


def chars_43(players=ALL):
    im = base('4-3')
    cards(im, players, 18, 150, 13, 100, 108, 8.7, outfits='tiles')
    panels(im, players, 18, 392, 6, 226, 250, gap=9.6 and 9)
    chrome(im, 'Characters & Vehicles', HINT_CH, 0, 1440)
    return im


_mov = {}
def movie(cup, row, w, h, t=20):
    f = CUPS[cup][1]
    if f not in _mov: _mov[f] = np.fromfile(f'{BANDS}/{f}.rgb', np.uint8).reshape(-1, 432, 300, 3)
    m = _mov[f]; im = Image.fromarray(m[t % len(m), row * 108:(row + 1) * 108]).convert('RGBA')
    iw, ih = 300, 300 * 144 / 400                       # a band's true shape is 400 x 144; 108 rows hold it
    im = im.resize((400, 144), Image.LANCZOS)
    k = max(w / 400, h / 144); cw, ch = w / k, h / k    # cropped to the tile, never stretched
    return im.crop((round((400 - cw) / 2), round((144 - ch) / 2), round((400 + cw) / 2), round((144 + ch) / 2))).resize((int(w), int(h)), Image.LANCZOS)


def tile(im, box, cup, row, ps, size, under=0):
    x0, y0, x1, y1 = [int(v) for v in box]; w = x1 - x0; ph = y1 - y0 - under
    pic = movie(cup, row, w, ph)
    if not ps: pic = Image.blend(pic, Image.new('RGBA', pic.size, (26, 24, 10, 255)), 0.5)
    im.alpha_composite(pic, (x0, y0))
    if under: M.plate(im, (x0, y1 - under, x1, y1))
    M.frame(im, (x0, y0, x1, y1), M.PCOL[ps[0]] if ps else (120, 108, 30), 4 if ps else 2)
    T2(im, ((x0 + x1) / 2, y1 - under / 2 if under else (y0 + y1) / 2 + (8 if ps else 0)), CUPS[cup][3][row], size, M.LIT if ps or under else M.DIM, w - 14)
    for i, p in enumerate(ps): numtag(im, (x0 + x1) / 2 + (i - (len(ps) - 1) / 2) * 38, y0 + 2, p)


def votes_on(players):
    v = {}
    for p in players: v.setdefault(P[p][4], []).append(p)
    return v


def cup_grid(im, players, x0, y0, tw, th, gap, rgap, under=0, size=26):
    v = votes_on(players); s = fit2(M.SZ(size), tw - 14)
    for c, (icon, _, name, _) in enumerate(CUPS):
        x = x0 + c * (tw + gap)
        M.put(im, M.tex(f'tt_cup_icon_{icon}_00').resize((54, 54), Image.LANCZOS), x + 30, y0 + 24)
        T(im, (x + 62, y0 + 26), name, M.SZ(23), M.LIT, 'lm')
        for r in range(4):
            y = y0 + 58 + r * (th + rgap); tile(im, (x, y, x + tw, y + th), c, r, v.get((c, r), []), s, under)


def vote_row(im, box, p, size):
    x0, y0, x1, y1 = [int(v) for v in box]; h = y1 - y0; card, *_, v, done = P[p]
    M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=bool(done), dim=not done)
    M.put(im, M.tex(f'tt_{CODES[card]}_64x64').resize((h - 4, h - 4), Image.LANCZOS), x0 + h / 2 + 4, y0 + h / 2)
    M.tag(im, x0 + h + 50, y0 + h / 2, p)
    T(im, (x0 + h + 102, y0 + h / 2 + 1), CUPS[v[0]][3][v[1]] if done else 'Choosing...', size, M.WHITE if done else M.DIM, 'lm')


def vote_panel(im, box, p, size):
    """Courses, one player: the same place as their Characters panel; the course they're on, big."""
    x0, y0, x1, y1 = [int(v) for v in box]; w = x1 - x0; card, *_, v, done = P[p]
    M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=bool(done), dim=not done)
    top = 54; foot = 74
    M.tag(im, x0 + 48, y0 + top / 2 + 2, p)
    M.put(im, M.tex(f'tt_{CODES[card]}_64x64').resize((top - 4, top - 4), Image.LANCZOS), x0 + 96 + top / 2, y0 + top / 2 + 2)
    if done: T(im, (x1 - 20, y0 + top / 2 + 3), 'OK!', M.SZ(28), M.FOCUS, 'rm')
    pw, ph = w - 20, y1 - y0 - top - foot
    ph2 = min(ph, pw * 0.75); py = y0 + top + (ph - ph2) / 2
    im.alpha_composite(movie(*v, pw, ph2), (x0 + 10, int(py))); M.frame(im, (x0 + 10, int(py), x1 - 10, int(py) + int(ph2)), M.PCOL[p], 2)
    T2(im, ((x0 + x1) / 2, y1 - foot / 2 - 3), CUPS[v[0]][3][v[1]], size, M.LIT if done else M.WHITE, w - 20)


def preview(im, x, y, w, name_right=False):
    h = round(w * 144 / 400); im.alpha_composite(movie(2, 1, w, h), (int(x), int(y))); M.frame(im, (int(x), int(y), int(x + w), int(y + h)), (236, 204, 70), 4)
    if not name_right: T(im, (x + w / 2, y + h + 34), 'Coconut Mall', M.LARGE, M.LIT)
    return h


FACTS = 'Race 1 of 4   150cc VS'
def courses_side(shape, width, players):
    """21:9 (and 32:9 held in): cups with the name under each picture, the race's column on the right."""
    im = base(shape); cx = im.width / 2; x0, x1 = int(cx - width / 2), int(cx + width / 2)
    tw, gap = 218, 8; gw = 8 * (tw + gap) - gap; gx = x0 + 30
    cup_grid(im, players, gx, 146, tw, 164, gap, 10, under=66, size=27)
    px = gx + gw + 36; pw = x1 - 30 - px
    h = preview(im, px, 146, pw, True); T(im, (px + pw / 2, 146 + h - 36), 'Coconut Mall', M.LARGE, M.LIT); y = 146 + h + 10; n = len(players); rh = min(66, (902 - y) / n - 4)
    s = fit(COURSES, M.SZ(27), pw - rh - 112)
    for i, p in enumerate(players): vote_row(im, (px, y + i * (rh + 4), px + pw, y + i * (rh + 4) + rh), p, s)
    chrome(im, 'Courses', HINT_CO, x0, x1, FACTS)
    return im


def courses_core(width, players, cols, pw, ph):
    """32:9 with the sides used: cups and the shared preview in the middle 1840, each player's vote at their own place."""
    im = base('32-9'); cx = im.width / 2; y0 = 148
    tw, gap = 222, 8; gw = 8 * (tw + gap) - gap; half = len(players) // 2
    cup_grid(im, players, cx - gw / 2, 146, tw, 98, gap, 8, size=26)
    h = preview(im, cx - 275, 640, 550, True)
    T(im, (cx - 275 - 330, 738), 'Coconut Mall', M.LARGE, M.LIT)
    done = sum(P[p][5] for p in players)
    T(im, (cx + 275 + 330, 738), f'{done} of {len(players)} voted', M.LARGE, M.WHITE)
    side = cols * (pw + 10) - 10; s = fit(COURSES, M.SZ(26), pw - 16) if pw > 400 else fit2(M.SZ(26), pw - 20)
    for k, group in enumerate((players[:half], players[half:])):
        xs = cx - gw / 2 - 30 - side if k == 0 else cx + gw / 2 + 30
        for i, p in enumerate(group):
            r, c = divmod(i, cols); x, y = xs + c * (pw + 10), y0 + r * (ph + 10)
            vote_panel(im, (x, y, x + pw, y + ph), p, s)
    chrome(im, 'Courses', HINT_CO, int(cx - width / 2), int(cx + width / 2), FACTS)
    return im


def courses_held4(players):
    im = base('32-9'); cx = im.width / 2; tw, gap = 222, 8; gw = 8 * (tw + gap) - gap
    cup_grid(im, players, cx - gw / 2, 146, tw, 98, gap, 8, size=26)
    preview(im, cx - gw / 2, 640, 520, True); T(im, (cx - gw / 2 + 260, 862), 'Coconut Mall', M.LARGE, M.LIT)
    x = cx - gw / 2 + 550; w = (cx + gw / 2 - x - 10) / 2; s = fit(COURSES, M.SZ(30), w - 200)
    for i, p in enumerate(players):
        r, c = divmod(i, 2); vote_row(im, (x + c * (w + 10), 640 + r * 124, x + c * (w + 10) + w, 640 + r * 124 + 112), p, s)
    chrome(im, 'Courses', HINT_CO, int(cx - 960), int(cx + 960), FACTS)
    return im


def courses_43(players=ALL):
    """4:3: a cup a row (cup, then its four courses), the votes in three columns under them."""
    im = base('4-3'); v = votes_on(players); x0, y0, rh = 18, 146, 70
    tw = (1404 - 176 - 3 * 8) / 4; s = fit(COURSES, M.SZ(26), tw - 16)
    for c, (icon, _, name, _) in enumerate(CUPS):
        y = y0 + c * rh
        M.put(im, M.tex(f'tt_cup_icon_{icon}_00').resize((50, 50), Image.LANCZOS), x0 + 26, y + 31)
        T(im, (x0 + 54, y + 32), name, fit([k[2] for k in CUPS], M.SZ(24), 116), M.LIT, 'lm')
        for r in range(4):
            x = x0 + 176 + r * (tw + 8); tile(im, (x, y, x + tw, y + 62), c, r, v.get((c, r), []), s)
    y = y0 + 8 * rh + 8; w = (1404 - 16) / 3; vh = 44; s = fit(COURSES, M.SZ(24), w - vh - 112)
    for i, p in enumerate(players):
        c, r = divmod(i, 4); vote_row(im, (x0 + c * (w + 8), y + r * (vh + 4), x0 + c * (w + 8) + w, y + r * (vh + 4) + vh), p, s)
    chrome(im, 'Courses', HINT_CO, 0, 1440, FACTS)
    return im


PICS = {
    'chars-4-3-12p': lambda: chars_43(), 'courses-4-3-12p': lambda: courses_43(),
    'chars-21-9-12p': lambda: chars_wide('21-9', 2520, ALL, 3, 254, 372, 2), 'courses-21-9-12p': lambda: courses_side('21-9', 2520, ALL),
    'chars-32-9-A-12p': lambda: chars_wide('32-9', 2520, ALL, 3, 254, 372, 2), 'chars-32-9-B-12p': lambda: chars_wide('32-9', 3140, ALL, 2, 547, 244.6, 3),
    'chars-32-9-A-4p': lambda: chars_wide('32-9', 1920, FOUR, 1, 480, 372, 2), 'chars-32-9-B-4p': lambda: chars_wide('32-9', 2520, FOUR, 2, 384, 754, 1),
    'courses-32-9-A-12p': lambda: courses_side('32-9', 2520, ALL), 'courses-32-9-B-12p': lambda: courses_core(3140, ALL, 2, 300, 244),
    'courses-32-9-A-4p': lambda: courses_held4(FOUR), 'courses-32-9-B-4p': lambda: courses_core(2520, FOUR, 1, 300, 372),
}
def sheets():
    """What the user gets: one sheet a shape, each picture labelled."""
    f = ImageFont.truetype('C:/Windows/Fonts/segoeuib.ttf', 34)
    def sheet(name, items, w, cols=1):
        ims = [(t, Image.open(f'{OUT}/{n}.png')) for n, t in items]; ims = [(t, i.resize((w, round(i.height * w / i.width)), Image.LANCZOS)) for t, i in ims]
        rh = ims[0][1].height + 64; S = Image.new('RGB', (cols * (w + 20) - 20, rh * ((len(ims) + cols - 1) // cols)), (24, 24, 28)); d = ImageDraw.Draw(S)
        for k, (t, i) in enumerate(ims):
            x, y = (k % cols) * (w + 20), (k // cols) * rh; d.text((x + 12, y + 8), t, font=f, fill=(255, 255, 255)); S.paste(i, (x, y + 56))
        S.save(f'{OUT}/{name}.png')
    sheet('sheet-1-4-3', [('chars-4-3-12p', '4:3, 12 players'), ('courses-4-3-12p', '4:3, 12 players')], 1440, 2)
    sheet('sheet-2-21-9', [('chars-21-9-12p', '21:9, 12 players'), ('courses-21-9-12p', '21:9, 12 players')], 2520)
    A, B = 'A: held to the middle', 'B: sides used, growing with the players'
    for k, (n, t) in enumerate((('12p', '12 players'), ('4p', '4 players'))):
        sheet(f'sheet-{k + 3}-32-9-{n}', [(f'{pg}-32-9-{v}-{n}', f'32:9, {t}.  {lab}') for pg in ('chars', 'courses') for v, lab in (('A', A), ('B', B))], 2400, 2)


if __name__ == '__main__':
    want = sys.argv[1:] or list(PICS)
    for n in want:
        im = PICS[n](); im.convert('RGB').save(f'{OUT}/{n}.png'); print(n, im.size, 'smallest capital %.1f dp' % im.info.get('caps', 0))
    if not sys.argv[1:]: sheets()
