# Doc 119's mockups, 1920x1080 (1 px = 1 dp): real captures of our pages at 2, 4 and 12 players (Dec 23), the models cut out of
# them, the game's own font, icons and vehicle pictures, and the vehicle numbers off the disc (machine_para.bin). The pictures
# hold game art, so they stay out of the repo: D:/mariokart_8_player/notes/small-groups. python mock.py [name ...]
import sys, struct
import numpy as np
from PIL import Image, ImageDraw
sys.path[:0] = ['D:/mariokart_8_player/frontend-study/redo']
import mock2 as M
ROOT = 'D:/mariokart_8_player/'
OUT = ROOT + 'notes/small-groups/'
CAPS = ROOT + 'character-size-caps/'
SZ, T, W = M.SZ, M.text, M.F.width
GREY = (((178, 178, 184), (150, 150, 156)), (14, 14, 14))
CARDS = [c for c, _ in M.CARDS[:4]] + ['kinopio', 'kinopico', 'noko', 'karon', 'mario', 'luigi', 'peach', 'daisy', 'yoshi', 'catherine', 'didy', 'koopa_jr',
         'wario', 'waluigi', 'donky', 'koopa', 'teresa', 'roseta', 'funky', 'hone_koopa']
def fit(s, size, room):
    while W(s, size) > room: size -= .5
    return size

# ---- the captures -----------------------------------------------------------------------------------------------------
class Cap:
    def __init__(self, path):
        self.back = Image.open(path + '.bmp').convert('RGB').resize((1920, 1080), Image.LANCZOS)
        self.rml = np.asarray(Image.open(path + '-rml.bmp').convert('RGB').resize((1920, 1080), Image.LANCZOS)).astype(float)
        self.a = np.asarray(Image.open(path + '-rml-alpha.bmp').convert('L').resize((1920, 1080), Image.LANCZOS)).astype(float)
    def page(self):
        a = self.a[..., None] / 255
        return Image.fromarray((np.asarray(self.back) * (1 - a) + self.rml).clip(0, 255).astype(np.uint8)).convert('RGBA')
    def model(self, box, col):  # out of its plate: column `col` of the page is the bare plate
        x0, y0, x1, y1 = box
        a, c = self.a[y0:y1, x0:x1], self.rml[y0:y1, x0:x1]
        pa, pc = self.a[y0:y1, col:col + 1], self.rml[y0:y1, col:col + 1]
        k = ((a - pa) / (255 - pa)).clip(0, 1); k[k < .08] = 0
        rgb = np.where(k[..., None] > 0, (c - pc * (1 - k[..., None])) / np.maximum(k[..., None], .02), 0).clip(0, 255)
        im = Image.fromarray(np.dstack([rgb, k * 255]).astype(np.uint8), 'RGBA'); return im.crop(im.getbbox())
C2, C4 = Cap(CAPS + 'final-1920-1080-2/fe-chars'), Cap(CAPS + 'final-1920-1080-4/fe-chars')

# ---- the vehicles: the page's names, the disc's pictures and numbers --------------------------------------------------
NAMES = ['Standard Kart S', 'Standard Kart M', 'Standard Kart L', 'Booster Seat', 'Classic Dragster', 'Offroader', 'Mini Beast', 'Wild Wing', 'Flame Flyer',
         'Cheep Charger', 'Super Blooper', 'Piranha Prowler', 'Tiny Titan', 'Daytripper', 'Jetsetter', 'Blue Falcon', 'Sprinter', 'Honeycoupe',
         'Standard Bike S', 'Standard Bike M', 'Standard Bike L', 'Bullet Bike', 'Mach Bike', 'Flame Runner', 'Bit Bike', 'Sugarscoot', 'Wario Bike', 'Quacker',
         'Zip Zip', 'Shooting Star', 'Magikruiser', 'Sneakster', 'Spear', 'Jet Bubble', 'Dolphin Dasher', 'Phantom']
ART = ['sdf', 'mdf', 'ldf', 'sa', 'ma', 'la', 'sb', 'mb', 'lb', 'sc', 'mc', 'lc', 'sd', 'md', 'ld', 'se', 'me', 'le']
def ride(i): return M.tex('st_%s_%s' % (ART[i % 18], 'kart' if i < 18 else 'bike'))
_v = struct.unpack('>441h', open(ROOT + 'frontend-study/x/MenuMulti/parameter/machine_para.bin', 'rb').read())
PARA = [_v[i * 7:i * 7 + 7] for i in range(63)]  # the 24 characters and 3 Mii sizes, then the 36 vehicles
STATS = ['Speed', 'Weight', 'Acceleration', 'Handling', 'Drift', 'Off-Road', 'Mini-Turbo']  # (the game's own words, its order)
CHAR = {'hone_koopa': 21, 'mario': 0, 'waluigi': 2, 'luigi': 7, 'yoshi': 10}
def stats(ch, v): return [(PARA[CHAR[ch]][k] + PARA[27 + v][k] + (10 if k == 0 else 5)) / (35 if k == 0 else 30) for k in range(7)]  # (CtrlMenuMachineGraph::OnLoad)

# ---- the page ---------------------------------------------------------------------------------------------------------
def plate(im, box, p, lit=False):  # a panel's plate, as captured: 4 rows of tint over the page's own backdrop
    M.plate(im, box, M.PCOL[p], lit=lit)
def clear(im, cap, box): im.paste(cap.back.crop(box), box[:2])
def band(im, msg, cap=None, l=640, r=1820):  # the page's line at the bottom, over the page's own backdrop
    cap = cap or C2; clear(im, cap, (l - 40, 920, r + 10, 985)); T(im, (r, 962), msg, fit(msg, M.BODY, r - l), M.WHITE, 'rm'); return im
def badge(im, x, y, p, name=None):
    M.tag(im, x + 40, y + 18, p)
    if name: T(im, (x + 90, y + 20), name, SZ(24), M.WHITE, 'lm')
def shade(im, box, k): im.alpha_composite(Image.new('RGBA', (box[2] - box[0], box[3] - box[1]), (0, 0, 0, k)), box[:2])
def vehicles(im, x, y, w, cols, h, p, cls, pick, on, gap=6):  # the 12 of a weight class: the karts, then the bikes
    cw = (w - gap * (cols - 1)) // cols; ids = [cls + 3 * k for k in range(6)] + [18 + cls + 3 * k for k in range(6)]
    x += (w - cw * cols - gap * (cols - 1)) // 2
    for i, v in enumerate(ids):
        bx = (x + i % cols * (cw + gap), y + i // cols * (h + gap)); box = (*bx, bx[0] + cw, bx[1] + h)
        ImageDraw.Draw(im).rectangle(box, fill=(10, 10, 12, 255))
        if v == pick: M.plate(im, box, M.PCOL[p], lit=True)
        else: M.frame(im, box, (108, 108, 114) if on else (70, 70, 74), 2)
        t = ride(v); s = min((cw - 8) / t.width, (h - 6) / t.height, 1.35); t = t.resize((int(t.width * s), int(t.height * s)), Image.LANCZOS)
        if not on and v != pick: t.putalpha(t.split()[3].point(lambda a: a * 45 // 100))
        M.put(im, t, (box[0] + box[2]) / 2, (box[1] + box[3]) / 2)
    return y + (12 // cols) * (h + gap) - gap
def bars(im, x, y, w, cols, h, p, ch, v, cap=18, gap=6):  # the game's own way: the word on its plate, the bar under it
    s = stats(ch, v); bw = (w - gap * (cols - 1)) // cols; per = -(-7 // cols); size = min(fit(t, SZ(cap), bw - 20) for t in STATS)
    for i, t in enumerate(STATS):
        bx, by = x + i // per * (bw + gap), y + i % per * (h + gap); d = ImageDraw.Draw(im)
        d.rectangle((bx, by, bx + bw - 1, by + h - 1), fill=(8, 8, 10, 255)); n = int((bw - 6) * s[i])
        im.alpha_composite(M.stripes(h - 6, n, tuple(c * .80 for c in M.PCOL[p]), 255), (bx + 3, by + 3)); M.frame(im, (bx, by, bx + bw, by + h), (108, 108, 114), 2, inner=False)
        T(im, (bx + 12, by + h / 2 + 1), t, size, M.WHITE, 'lm')
    return y + per * (h + gap) - gap
def drift(im, x, y, w, h, p, pick, on, gap=6):  # pick 0 Classic, 1 Modern; the words inside their buttons
    bw = (w - gap) // 2; size = min(fit(t, SZ(min(24, h * .5)), bw - 24) for t in ('Classic', 'Modern'))
    for k, t in enumerate(('Classic', 'Modern')):
        box = (x + k * (bw + gap), y, x + k * (bw + gap) + bw, y + h); lit = on and k == pick
        ImageDraw.Draw(im).rectangle(box, fill=(10, 10, 12, 255)); M.plate(im, box, M.PCOL[p], lit=lit, dim=not lit)
        T(im, ((box[0] + box[2]) / 2, y + h / 2 + 1), t, size, M.LIT if lit else M.DIM, 'mm')
def ok(im, cx, cy): T(im, (cx, cy), 'OK!', SZ(28), M.FOCUS, 'mm')
def paste(im, t, cx, foot, w=None, h=None):
    s = min((w or 9e9) / t.width, (h or 9e9) / t.height, 1.0)
    if abs(s - 1) > .02: t = t.resize((round(t.width * s), round(t.height * s)), Image.LANCZOS)
    im.alpha_composite(t, (round(cx - t.width / 2), round(foot - t.height)))
MODEL = {1: C2.model((45, 350, 575, 720), 40), 2: C2.model((1345, 300, 1875, 720), 1340),
         3: C4.model((1345, 260, 1595, 720), 1338), 4: C4.model((1630, 260, 1880, 720), 1623)}
WHO = {1: dict(ch='mario', n='Mario', v=1, cls=1, step='vehicle'), 2: dict(ch='luigi', n='Luigi', v=4, cls=1, step='drift'),
       3: dict(ch='hone_koopa', n='Dry Bowser', v=11, cls=2, step='done'), 4: dict(ch='yoshi', n='Yoshi', v=7, cls=1, step='vehicle')}
def rosterless(cap, sides):  # the page with the players' panels taken off
    im = cap.page()
    for b in sides: clear(im, cap, b)
    return im
def titles(im, p, x0, x1, y, big=28, small=22, one=True):  # the name on the game's strip, the vehicle under it
    q = WHO[p]; cx = (x0 + x1) / 2; ImageDraw.Draw(im)
    g = Image.new('RGBA', (x1 - x0, 44), (0, 0, 0, 0)); a = np.zeros((44, x1 - x0, 4), np.uint8); t = 1 - abs(np.linspace(-1, 1, x1 - x0)); a[..., 3] = (t * 150).clip(0, 120)[None]
    im.alpha_composite(Image.fromarray(a, 'RGBA'), (x0, y)); T(im, (cx, y + 23), q['n'], fit(q['n'], SZ(big), x1 - x0 - 20), M.WHITE, 'mm')
    T(im, (cx, y + 62), NAMES[q['v']], fit(NAMES[q['v']], SZ(small), x1 - x0 - 16), M.LIT, 'mm')

def garage(im, p, box, cols, vh, bh, bc, model_h):  # option A: the kart, the 12 vehicles, the numbers
    x0, y0, x1, y1 = box; q = WHO[p]; w = x1 - x0; pad = 12 if w > 400 else 8; ix, iw = x0 + pad, w - 2 * pad; st = q['step']; g = 4 if bc == 1 else 6
    plate(im, box, p, lit=st == 'done'); badge(im, x0 + 6, y0 + 8, p)
    dh = 42; dy = y1 - pad - dh
    sy = dy - 8 - (-(-7 // bc) * (bh + g) - g); vy = sy - 8 - (12 // cols * (vh + g) - g); ty = vy - 88
    foot = ty - 6; paste(im, MODEL[p], (x0 + x1) / 2, foot, w=iw - 14, h=foot - y0 - (22 if w < 300 else 46 if w < 400 else 14))
    titles(im, p, x0 + 6, x1 - 6, ty)
    vehicles(im, ix, vy, iw, cols, vh, p, q['cls'], q['v'], st == 'vehicle', gap=g); bars(im, ix, sy, iw, bc, bh, p, q['ch'], q['v'], cap=16 if bc == 1 else 18, gap=g)
    if st == 'done': ok(im, (x0 + x1) / 2, dy + dh / 2)
    else: drift(im, ix, dy, iw, dh, p, 1 if p != 4 else 0, st == 'drift')
def save(im, n): im.convert('RGB').save(OUT + n); print(OUT + n)
SIDES = [(30, 147, 590, 899), (1330, 147, 1890, 899)]

HINT = 'Modern: Mario Kart 8 controls.  Classic: Wii controls.'
PICK = 'Character, vehicle, then drift.  Everyone at once.'
def a2():
    im = rosterless(C2, SIDES)
    for p, b in zip((1, 2), SIDES): garage(im, p, b, 6, 60, 36, 2, 0)
    save(band(im, HINT), '2-A-garage-2p.png')
# 4 players: today's four panels; 3: three of one width, the cards between them
B4 = [(30, 147, 305, 899), (315, 147, 590, 899), (1330, 147, 1605, 899), (1615, 147, 1890, 899)]
def a4():
    im = rosterless(C4, [SIDES[0], SIDES[1]])
    for p, b in zip((1, 2, 3, 4), B4): garage(im, p, b, 3, 44, 28, 1, 0)
    save(band(im, HINT, C4), '4-A-garage-4p.png')
def a3():
    im = Image.fromarray(np.asarray(C4.back)).convert('RGBA'); src = C2.page()
    im.paste(src.crop((0, 0, 1920, 135)), (0, 0)); im.paste(src.crop((0, 905, 600, 1080)), (0, 905))
    w = 370; d = 812 - 622  # the cards move right by what the third panel leaves
    for i in range(24):
        x, y = 622 + 114 * (i % 6), 217 + 124 * (i // 6); card(im, x + d, y, CARDS[i], {8: 1, 9: 2, 23: 3}.get(i))
    im.alpha_composite(src.crop((620, 712, 1300, 831)), (620 + d, 712))
    for p, x in ((1, 30), (2, 410), (3, 1520)): garage(im, p, (x, 147, x + w, 899), 4, 52, 30, 2, 0)
    save(band(im, HINT), '3-A-garage-3p.png')
def card(im, x, y, c, p=None, w=106, h=116, seat=None):
    ImageDraw.Draw(im).rectangle((x, y, x + w - 1, y + h - 1), fill=(8, 8, 10, 235))
    if p: M.plate(im, (x, y, x + w, y + h), M.PCOL[p], lit=True)
    else: M.frame(im, (x, y, x + w, y + h), (128, 128, 136), 2, inner=False)
    M.put(im, M.tex('tt_%s_64x64' % c, h=min(82, h - 24)), x + w / 2, y + h / 2 + 5)
    if p:
        ImageDraw.Draw(im).rounded_rectangle((x + w / 2 - 13, y - 10, x + w / 2 + 13, y + 14), 5, fill=M.PCOL[p] + (255,), outline=(255, 255, 255, 255), width=2)
        T(im, (x + w / 2, y + 3), str(p), SZ(15), M.WHITE, 'mm')
# ---- option B: the game's own 2-player vehicle page: the kart, arrows, the seven numbers
def arrowkey(im, cx, cy, left, p):
    box = (cx - 26, cy - 34, cx + 26, cy + 34); ImageDraw.Draw(im).rectangle(box, fill=(10, 10, 12, 255)); M.plate(im, box, M.PCOL[p], lit=True)
    t = M.tex('tt_yajirushi_type1').resize((34, 66), Image.LANCZOS); t = t if left else t.transpose(Image.FLIP_LEFT_RIGHT); c = Image.new('RGBA', t.size, (255, 255, 255, 255)); c.putalpha(t.split()[3]); M.put(im, c, cx, cy)
def b2():
    im = rosterless(C2, SIDES)
    for p, (x0, y0, x1, y1) in zip((1, 2), SIDES):
        q = WHO[p]; plate(im, (x0, y0, x1, y1), p); badge(im, x0 + 6, y0 + 8, p); paste(im, MODEL[p], (x0 + x1) / 2, 450)
        titles(im, p, x0 + 6, x1 - 6, 462)
        if q['step'] == 'vehicle': arrowkey(im, x0 + 60, 510, True, p); arrowkey(im, x1 - 60, 510, False, p)
        bars(im, x0 + 12, 560, 536, 1, 34, p, q['ch'], q['v'], cap=18, gap=6); drift(im, x0 + 12, 845, 536, 42, p, 1, q['step'] == 'drift')
    save(band(im, HINT), '2-B-numbers-only-2p.png')
# ---- option C: the cards in two rows across the top, each player's own wide panel under them
def c2():
    im = Image.fromarray(np.asarray(C2.back)).convert('RGBA'); src = C2.page()
    im.paste(src.crop((0, 0, 1920, 135)), (0, 0)); im.paste(src.crop((0, 905, 600, 1080)), (0, 905))
    for i in range(24): card(im, 30 + 143 * (i % 12), 150 + 116 * (i // 12), CARDS[i], {8: 1, 9: 2}.get(i), 132, 108)
    for k, c in enumerate(('mii_suit_a', 'mii_suit_b')): card(im, 30 + 143 * 12, 150 + 116 * k, c, None, 144, 108)
    for p, x0 in ((1, 30), (2, 965)):
        q = WHO[p]; box = (x0, 392, x0 + 925, 899); plate(im, box, p); badge(im, x0 + 6, 400, p)
        paste(im, MODEL[p], x0 + 215, 750); titles(im, p, x0 + 10, x0 + 420, 768); rx, rw = x0 + 440, 473
        y = vehicles(im, rx, 404, rw, 4, 72, p, q['cls'], q['v'], q['step'] == 'vehicle'); bars(im, rx, y + 12, rw, 2, 38, p, q['ch'], q['v'], cap=19); drift(im, rx, 843, rw, 44, p, 1, q['step'] == 'drift')
    save(band(im, HINT), '2-C-cards-on-top-2p.png')
# ---- the drift hint on today's pages: the words inside their buttons, the line while anyone is on that step --------------
def redrift(im, cap, off, rows):  # rows: (player, box, word, lit) in the capture's own pixels
    d = ImageDraw.Draw(im)
    for p, (x0, y0, x1, y1), t, lit in rows:
        d.rectangle((x0, y0, x1, y1), fill=(10, 10, 12, 255)); M.plate(im, (x0, y0, x1, y1), M.PCOL[p], lit=lit, dim=not lit)
        T(im, ((x0 + x1) / 2, (y0 + y1) / 2 + 1), t, fit('Modern', SZ(min(22, (y1 - y0) * .52)), x1 - x0 - 16), M.LIT if lit else M.DIM, 'mm')
def pair(p, x0, y, x1, h, pick, stacked):
    if stacked: return [(p, (x0, y, x1, y + h), 'Classic', pick == 0), (p, (x0, y + h + 6, x1, y + 2 * h + 6), 'Modern', pick == 1)]
    w = (x1 - x0 - 6) // 2; return [(p, (x0, y, x0 + w, y + h), 'Classic', pick == 0), (p, (x1 - w, y, x1, y + h), 'Modern', pick == 1)]
def hint2():
    im = C2.page(); redrift(im, C2, 0, pair(2, 1339, 852, 1884, 42, 1, False)); save(band(im, HINT), 'hint-2p-today.png')
def hint12():
    c = Cap(CAPS + 'final-1920-1080-12/fe-chars'); im = c.page()
    redrift(im, c, 0, pair(2, 229, 426, 394, 40, 1, True) + pair(4, 39, 807, 204, 40, 0, True) + pair(6, 419, 807, 584, 40, 0, True) + pair(10, 1339, 807, 1504, 40, 0, True)); save(band(im, HINT, c), 'hint-12p.png')
def hint43():
    p = CAPS + 'final-1440-1080-12/fe-chars'; get = lambda s, m: np.asarray(Image.open(p + s).convert(m).resize((1440, 1080), Image.LANCZOS)).astype(float)
    b, a = get('.bmp', 'RGB'), get('-rml-alpha.bmp', 'L')[..., None] / 255
    im = Image.fromarray((b * (1 - a) + get('-rml.bmp', 'RGB')).clip(0, 255).astype(np.uint8)).convert('RGBA')
    redrift(im, None, 0, pair(2, 262, 603, 475, 36, 1, False) + pair(4, 732, 603, 945, 36, 0, False) + pair(6, 1202, 603, 1415, 36, 0, False) + pair(10, 732, 863, 945, 36, 0, False))
    im.paste(Image.fromarray(b.astype(np.uint8)).crop((470, 920, 1410, 985)), (470, 920)); T(im, (1396, 962), HINT, fit(HINT, M.BODY, 910), M.WHITE, 'rm'); save(im, 'hint-12p-4x3.png')

# ---- Courses at 2 to 4: a card a player, each with their own preview ----------------------------------------------------
FOUR = ROOT + 'podium-caps/vs2-four/'
VOTES = {1: ('Coconut Mall', False), 2: ('Grumble Volcano', True), 3: ('GCN Mario Circuit', True), 4: ('DK Summit', False)}
FACES = {1: 'mario', 2: 'luigi', 3: 'waluigi', 4: 'yoshi'}; NAMED = {1: 'Mario', 2: 'Luigi', 3: 'Waluigi', 4: 'Yoshi'}
SHOT = {1: 'fe-courses', 2: 'fe-roulette-080', 3: 'fe-roulette-020', 4: 'fe-roulette-040'}
def preview(p):
    c = Cap(FOUR + SHOT[p]); return c.page().crop((41, 607, 435, 751))
def votes(n):
    cap = Cap(FOUR + 'fe-courses'); im = cap.page()
    if n == 2:  # (the same page without cursors 3 and 4: those two tiles from the 2-player capture)
        two = Cap(ROOT + 'podium-caps/vs2/fe-courses'); two.back = cap.back; two = two.page()
        for t in ((500, 380, 724, 480), (1196, 480, 1422, 580)): im.paste(two.crop(t), t[:2])
    clear(im, cap, (30, 596, 1900, 900)); w = (1844 - 12 * (n - 1)) // n
    for k in range(n):
        p = k + 1; x = 38 + k * (w + 12); course, voted = VOTES[p]; pic = preview(p)
        M.plate(im, (x, 604, x + w, 896), M.PCOL[p], lit=voted); st = M.LIT if voted else M.WHITE
        if n == 2:
            im.alpha_composite(pic, (x + 24, 604 + 74)); M.frame(im, (x + 21, 675, x + 421, 825), M.PCOL[p], 3); tx = x + 450
            M.put(im, M.tex('tt_%s_64x64' % FACES[p], h=64), tx + 30, 694); M.tag(im, tx + 104, 694, p); T(im, (tx + 156, 696), NAMED[p], SZ(28), M.WHITE, 'lm')
            T(im, (tx, 764), course, SZ(26), st, 'lm', room=w - 460); T(im, (tx, 812), 'Voted' if voted else 'Choosing', SZ(22), M.FOCUS if voted else GREY, 'lm')
        else:
            cx = x + w // 2; M.put(im, M.tex('tt_%s_64x64' % FACES[p], h=44), x + 38, 632); M.tag(im, x + 102, 632, p); T(im, (x + 152, 634), NAMED[p], SZ(24), M.WHITE, 'lm')
            T(im, (x + w - 16, 634), 'Voted' if voted else 'Choosing', SZ(20), M.FOCUS if voted else GREY, 'rm')
            im.alpha_composite(pic, (cx - 197, 664)); M.frame(im, (cx - 200, 661, cx + 200, 811), M.PCOL[p], 3); T(im, (cx, 852), course, SZ(26), st, 'mm', room=w - 20)
    save(im, 'courses-%dp.png' % n)
def courses2(): votes(2)
def courses4(): votes(4)

# ---- between races, and Cup is over, at 2 to 4: a card a player, race by race -------------------------------------------
RACES = ['Luigi Circuit', 'Coconut Mall', 'DK Summit', 'Grumble Volcano']
DONE = {1: [(1, 2), (4, 1), (2, 0), (3, 1)], 2: [(3, 1), (1, 3), (5, 0), (1, 2)], 3: [(6, 2), (2, 0), (3, 1), (4, 0)], 4: [(5, 0), (7, 1), (1, 2), (9, 0)]}
GP = [15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1, 0]; ORD = lambda n: '%d%s' % (n, {1: 'st', 2: 'nd', 3: 'rd'}.get(n, 'th'))
def total(p, r): return sum(GP[a - 1] + c for a, c in DONE[p][:r])
def coin(im, cx, cy, h=30): M.put(im, M.tex('tt_coin_type1_000', h=h), cx, cy)
def cards(im, n, r, x0, wide, over=False):
    rank = sorted(range(1, n + 1), key=lambda p: -total(p, r)); w = (wide - 20 * (n - 1)) // n; y0, y1 = 148, 892; top = total(rank[0], r); R = SZ(22)
    for k, p in enumerate(rank):
        x = x0 + k * (w + 20); q = WHO[p]; M.plate(im, (x, y0, x + w, y1), M.PCOL[p], lit=k == 0); st = M.LIT if k == 0 else M.WHITE
        T(im, (x + 22, y0 + 40), ORD(k + 1), SZ(36), st, 'lm'); M.tag(im, x + w - 58, y0 + 38, p)
        paste(im, MODEL[p], x + w / 2, y0 + 316, w=w - 40); T(im, (x + w / 2, y0 + 350), q['n'], SZ(28), st, 'mm')
        narrow = w < 700; cn, cp, cg, cc = (x + 14, x + w - 146, x + w - 82, x + w - 14) if narrow else (x + 40, x + w - 230, x + w - 135, x + w - 40)
        R = SZ(19) if narrow else SZ(22); cs = min(fit(c, R, cp - 54 - cn) for c in RACES)
        for i, c in enumerate(RACES):
            y = y0 + 410 + 52 * i; ran = i < r
            im.alpha_composite(Image.new('RGBA', (w - 16, 46), (0, 0, 0, 120)), (x + 8, y - 23))
            T(im, (cn, y + 1), c if ran else 'Race %d' % (i + 1), cs, M.WHITE if ran else GREY, 'lm')
            if not ran: continue
            a, co = DONE[p][i]; T(im, (cp, y + 1), ORD(a), R, M.FOCUS if a == 1 else M.WHITE, 'rm'); T(im, (cg, y + 1), '+%d' % GP[a - 1], R, M.WHITE, 'rm'); coin(im, cc - (32 if narrow else 46), y, 26); T(im, (cc, y + 1), str(co), R, M.WHITE, 'rm')
        y = y1 - 62; t = total(p, r); T(im, (x + (16 if narrow else 40), y), str(t), SZ(44), st, 'lm'); T(im, (x + (24 if narrow else 48) + W(str(t), SZ(44)), y + 8), 'pts', SZ(24), st, 'lm')
        T(im, (x + w - (16 if narrow else 40), y + 4), ('Wins the cup' if over else 'leads') if k == 0 else '%d behind' % (top - t), SZ(24), M.FOCUS if k == 0 else M.WHITE, 'rm')
def between(n):
    im = M.backdrop('Cup 1: race 3 of 4'); cards(im, n, 3, 60, 1800)
    im = M.band(im, 'Bounty.  One race left: %s can still win the cup.' % ('both' if n == 2 else 'all 4')); save(im, 'between-races-%dp.png' % n)
def between2(): between(2)
def between4(): between(4)
def over2():
    im = M.backdrop('Cup 1 is over'); cards(im, 2, 4, 60, 1190, True); M.plate(im, (1290, 148, 1860, 640), option=True)
    T(im, (1575, 192), 'Tonight', SZ(34), M.LIT, 'mm'); T(im, (1320, 262), 'Cup 1', SZ(27), GREY, 'lm'); w = max((1, 2), key=lambda p: total(p, 4))
    M.put(im, M.tex('tt_%s_64x64' % FACES[w], h=54), 1500, 262); T(im, (1550, 262), NAMED[w], SZ(29), M.WHITE, 'lm'); d = ImageDraw.Draw(im)
    for y, a, b in ((440, 'Cups won', NAMED[w] + ' 1'), (570, 'Most coins', '%s %d' % (NAMED[2], sum(c for _, c in DONE[2])))): d.line((1320, y - 40, 1830, y - 40), fill=(150, 140, 70, 255), width=2); T(im, (1320, y), a, SZ(27), GREY, 'lm'); T(im, (1550, y), b, SZ(29), M.FOCUS, 'lm')
    M.plate(im, (1290, 656, 1860, 766), option=True, picked=True); T(im, (1575, 712), 'Next cup', SZ(44), M.LIT, 'mm'); M.plate(im, (1290, 776, 1860, 886), option=True); T(im, (1575, 832), 'Last cup: counts double', SZ(32), M.DIM, 'mm', room=550)
    save(M.band(im, 'Another cup?  B: join or change characters.'), 'cup-over-2p.png')

# ---- Teams at 2 to 4: the places the CPUs fill --------------------------------------------------------------------------
def teams2():
    cap = Cap(ROOT + 'cup-pages-caps/cuptie2/fe-teams'); im = cap.page()
    for side, p in ((0, 1), (1, 2)):
        x0 = (70, 1000)[side]; clear(im, cap, (x0 + 6, 226, x0 + 844, 655))
        for i in range(6):
            x, y = x0 + 71 + 256 * (i % 3), 240 + 218 * (i // 3); box = (x, y, x + 196, y + 196)
            if i == 0: M.plate(im, box, M.PCOL[p], lit=True); M.put(im, M.tex('tt_%s_64x64' % FACES[p], h=120), x + 98, y + 88); M.tag(im, x + 98, y + 172, p)
            else: M.plate(im, box); T(im, (x + 98, y + 100), 'CPU', SZ(28), GREY, 'mm')
        n = Image.new('RGBA', (110, 44), (10, 10, 12, 255)); im.alpha_composite(n, (x0 + 535, 160)); T(im, (x0 + 640, 183), '1 / 6', SZ(24), M.WHITE, 'rm')
    save(im, 'teams-2p.png')
if __name__ == '__main__':
    for n in sys.argv[1:] or ['a2', 'a3', 'a4', 'b2', 'c2', 'hint2', 'hint12', 'hint43', 'courses2', 'courses4', 'between2', 'between4', 'over2', 'teams2']: globals()[n]()
