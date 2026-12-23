# Doc 115 section 10's pictures (the cup twist), 1920x1080. Race pictures: coins drawn on real captures with the game's own
# digits (its battle font) and its coin icon; the piles of the alternative are drawn to match Coin Runners'; pages: mock.py's parts. Needs the local
# art folders and captures, like mock.py; pictures go to D:/mariokart_8_player/notes/scoring.
import os, random, sys
from PIL import Image, ImageDraw
sys.path.append('D:/mariokart_8_player/frontend-study'); sys.path[:0] = [os.path.dirname(os.path.abspath(__file__))]
import mock as K, night as N, tpl
from mock import M, T, SZ, WHITE, LIT, DIM, FOCUS, GREY, SEAT, FACE, ORD, name, OUT, save
TIMG = 'D:/mariokart_8_player/frontend-study/x/Race/game_image/timg/'
CAP4 = OUT + 'base/race-4p.png'  # Look-Matrix, daisy, 4 screens, step 3000, MKW_BOOT_SECTION=23 MKW_TEST_RESOLUTION=4
CAP12 = 'D:/mariokart_8_player/glow-caps/db2/w-hd-look/daisy-12p/main/step-002400.bmp'

def glyph(n, h):
    im = tpl.load(TIMG + n + '.tpl').convert('RGBA'); im = im.crop(im.getbbox())
    return im.resize((max(1, round(im.width * h / im.height)), max(1, round(h))), Image.LANCZOS)
digit = lambda n, h: glyph('tt_mario_battle_font_red_%02d' % n, h)
def pile(n, w):  # n flat coins, w wide, as Coin Runners draws them
    S = 6; W = int(w * S); e = W * .25; t = W * .15; H = int(e + t * n + 2 * S)
    im = Image.new('RGBA', (W + 2 * S, H + 2 * S)); d = ImageDraw.Draw(im); L = max(1, int(W * .012))
    for k in range(n):
        y = H - e - t * (k + 1); x0, x1 = S, S + W
        side = (222, 168, 10, 255)
        d.ellipse((x0, y + t, x1, y + t + e), fill=side, outline=(120, 80, 0, 255), width=L)
        d.rectangle((x0, y + e / 2, x1, y + t + e / 2), fill=side)
        for f in (.12, .3, .5, .7, .88):  # the light catches the edge
            d.rectangle((x0 + W * f - W * .02, y + e * .62, x0 + W * f + W * .02, y + t + e * .72), fill=(255, 226, 90, 255))
        d.line((x0, y + e / 2, x0, y + t + e / 2), fill=(120, 80, 0, 255), width=L); d.line((x1, y + e / 2, x1, y + t + e / 2), fill=(120, 80, 0, 255), width=L)
        d.ellipse((x0, y, x1, y + e), fill=(255, 222, 50, 255), outline=(150, 104, 0, 255), width=L)
        d.ellipse((x0 + W * .1, y + e * .14, x1 - W * .1, y + e * .8), fill=(255, 240, 120, 255), outline=(230, 180, 20, 255), width=L)
    return im.resize((round(im.width / S), round(im.height / S)), Image.LANCZOS)
def coin(h): c = M.tex('st_battle_icon_coin'); c = c.crop(c.getbbox()); return c.resize((round(c.width * h / c.height), round(h)), Image.LANCZOS)
def at_base(im, t, cx, y): im.alpha_composite(t, (max(0, round(cx - t.width / 2)), round(y - t.height)))  # bottom centre
def count(im, x, y, s, left, n, pop=False, piles=False):
    """a cell's coins. (x, y): the cell's corner, s: its scale (1: a 480x360 cell); at the bottom beside the lap counter"""
    X = (lambda v: x + v * s) if left else (lambda v: x + (480 - v) * s)
    a, b = ((130, 184) if left else (184, 130)) if piles else ((138, 180) if left else (180, 138))
    if not piles: M.put(im, coin(40 * s), X(a), y + 328 * s)
    elif n: at_base(im, pile(n, 46 * s), X(a), y + 349 * s)
    g = digit(n, 44 * s); M.put(im, g, X(b), y + 328 * s)
    if pop:
        M.put(im, glyph('tt_red_plus', 40 * s), X(246 if piles else 240), y + 328 * s)  # (its picture is the whole "+1")
def clipped(im, box, draw):  # draw on one cell without leaving it
    c = im.crop(box); draw(c); im.paste(c, box[:2])

COINS = dict(mario=2, luigi=3, peach=1, yoshi=4, daisy=0, toad=5, baby=1, koopa=2, bowser=2, dk=4, wario=0, funky=3)
CELLS = ['mario', 'luigi', 'peach', 'yoshi', 'daisy', 'toad', 'baby', 'koopa', 'bowser', 'dk', 'wario', 'funky']
# karts in each cell of CAP12 at 480x360: (who, x, top of the head, kart width)
SEEN = {0: [('yoshi', 118, 93, 24), ('luigi', 178, 86, 20)], 1: [('bowser', 238, 97, 44)], 3: [('bowser', 345, 84, 44), ('luigi', 432, 135, 72)],
        4: [('toad', 137, 126, 44)], 5: [('koopa', 319, 88, 18)], 8: [('dk', 162, 76, 20)], 11: [('mario', 287, 71, 16)]}
# the same cells' name balloons: (who, left edge of the name, its middle's height, how solid)
NAMES = {0: [('yoshi', 222, 47, 1)], 1: [('bowser', 311, 63, 1)], 3: [('bowser', 419, 50, .7)], 4: [('toad', 246, 78, 1)], 5: [('koopa', 331, 39, 1)],
         7: [('baby', 251, 30, .4)], 8: [('dk', 174, 37, .8), ('koopa', 437, 53, .6)], 11: [('mario', 391, 29, 1)]}
def tally(im, x, y, n, s=1.0, a=1.0):  # coin and number, in front of a balloon's name
    L = Image.new('RGBA', im.size, (0, 0, 0, 0)); w = M.F.width(str(n), SZ(20 * s))
    T(L, (x - 7 * s, y), str(n), SZ(20 * s), WHITE, 'rm'); M.put(L, coin(27 * s), x - 7 * s - w - 14 * s, y - s)
    if a < 1: L.putalpha(L.split()[3].point(lambda v: int(v * a)))
    im.alpha_composite(L)
def cell(im, i, s=1.0, pop=False, piles=False):
    if not piles:
        for who, x, y, a in NAMES.get(i, []): tally(im, x * s, y * s, COINS[who], s, a)
    for who, kx, ky, w in SEEN.get(i, []) if piles else []:
        if COINS[who]: at_base(im, pile(COINS[who], max(14, w * .82) * s), kx * s, (ky - 3) * s)
    count(im, 0, 0, s, i % 4 < 2, COINS[CELLS[i]], pop, piles)
def race12(piles=False):
    im = Image.open(CAP12).convert('RGBA').resize((1920, 1080), Image.LANCZOS)
    for i in range(12):
        x, y = i % 4 * 480, i // 4 * 360
        clipped(im, (x, y, x + 480, y + 360), lambda c: cell(c, i, 1.0, i in (1, 9), piles))
    save(im, '14-race-12-piles.png' if piles else '7-race-12.png'); return im
def race4():  # 960x540 cells: the lap counter is above the place, so the count goes beside the place
    im = Image.open(CAP4).convert('RGBA'); H = [4, 1, 3, 2]
    names = {0: [(2, 793, 184)], 3: [(3, 470, 133)]}
    for i in range(4):
        x, y = i % 2 * 960, i // 2 * 540
        def draw(c):
            for n, nx, ny in names.get(i, []): tally(c, nx, ny, n, 1.2)
            X = (lambda v: v) if i % 2 == 0 else (lambda v: 960 - v); a, b = (330, 392) if i % 2 == 0 else (392, 330)
            M.put(c, coin(60), X(a), 492); M.put(c, digit(H[i], 68), X(b), 492)
            if i in (0, 3): M.put(c, glyph('tt_red_plus', 62), X(484), 493)
        clipped(im, (x, y, x + 960, y + 540), draw)
    save(im, '9-race-4.png')
def onecell(whole, i=1):
    src = Image.open(CAP12).convert('RGBA'); w, h = src.width / 4, src.height / 3; x, y = i % 4, i // 4
    big = src.crop((round(x * w), round(y * h), round(x * w + w), round(y * h + h))).resize((1440, 1080), Image.LANCZOS)
    cell(big, i, 3.0, True)
    im = Image.new('RGBA', (1920, 1080), (16, 16, 18, 255)); im.paste(big, (0, 0))
    im.paste(whole.crop((x * 480 + 3, y * 360, x * 480 + 480, y * 360 + 357)), (1443, 360))
    T(im, (1680, 326), 'Its real size', SZ(26), WHITE, 'mm')
    save(im, '8-one-cell-of-12.png')

# ---- cup 3 of the example night with Bounty's coins --------------------------------------------------------------------
LOG = K.LOG
def cup3():
    """race points and coins of cup 3, race by race; coins from the recorded race's Bounty row by place, as proposed"""
    pot = [5, 1, 2, 1, 4, 2, 1, 3, 0, 3, 4, 1]; rng = random.Random(4); tot = {}; out = []
    for r in range(8, 12):
        l = LOG[r]; c = {p: pot[max(0, min(11, round(i + rng.gauss(0, 1.5))))] for i, p in enumerate(l['order'])}
        for p in l['order']: a = tot.setdefault(p, [0, 0]); a[0] += l['pts'][p]; a[1] += c[p]
        rank = sorted(tot, key=lambda p: (-sum(tot[p]), l['order'].index(p)))
        out.append(dict(pts=l['pts'], coin=c, tot={p: tuple(v) for p, v in tot.items()}, rank=rank))
    return out
def noback(im):  # the page without a Back button
    im.paste(im.crop((60, 936, 120, 1030)).resize((330, 94), Image.NEAREST), (120, 936)); return im
def who(im, x, cy, p, i, st=WHITE, w=420):
    T(im, (x + 102, cy), ORD(i + 1), SZ(29), st, 'rm'); M.put(im, M.tex('tt_%s_64x64' % FACE[p], h=52), x + 146, cy - 1)
    M.tag(im, x + 216, cy, SEAT[p]); T(im, (x + 272, cy), name(p), SZ(31), st, 'lm', room=w)
def coins(im, cx, cy, n, sign='', st=WHITE):  # the coin and a number, right edge at cx
    T(im, (cx, cy), '%s%d' % (sign, n), SZ(28), st, 'rm'); w = M.F.width('%s%d' % (sign, 88 if n > 9 else n), SZ(28))
    M.put(im, M.tex('st_battle_icon_coin', h=46), cx - w - 28, cy - 1)
def standings(k=2):
    c = cup3(); l = c[k]; im = noback(M.backdrop('Cup 3: race %d of 4' % (k + 1))); top = sum(l['tot'][l['rank'][0]]); left = (3 - k) * 20
    can = [p for p in l['rank'] if top - sum(l['tot'][p]) <= left]
    x0, x1 = 60, 1860; old = c[k - 1]['rank']
    for i, p in enumerate(l['rank']):
        y = 148 + 62 * i; cy = y + 29; a, b = l['tot'][p]; live = p in can; st = LIT if live else WHITE
        M.plate(im, (x0, y, x1, y + 56), M.PCOL[SEAT[p]], lit=i == 0)
        who(im, x0, cy, p, i, st)
        T(im, (930, cy), '+%d' % l['pts'][p], SZ(29), WHITE, 'rm')
        coins(im, 1130, cy, l['coin'][p], '+')
        T(im, (1370, cy), str(a + b), SZ(35), st, 'rm'); T(im, (1379, cy + 4), 'pts', SZ(20), st, 'lm')
        d = top - a - b
        T(im, (1830, cy), 'leads' if i == 0 else '%d behind' % d if d else 'level', SZ(25), st if live else GREY, 'rm')
    if len(can) < 12:  # the line under the last one who can still win
        y = 148 + 62 * len(can) - 3; ImageDraw.Draw(im).line((x0, y, x1, y), fill=(255, 224, 60, 255), width=5)
    save(M.band(im, 'Bounty. One race left: the top %d can still win the cup.' % len(can)), '10-standings.png')

TWISTS = [('Bounty', 'tt_item_kame_red'), ('Giant killer', 'tt_item_kame_wing'), ('Revenge', 'tt_item_bomb_hei'), ('Slipstream', 'tt_item_kinoko_3'), ('Untouchable', 'tt_item_star')]
def announce(pick=0):
    im = noback(M.backdrop('Cup 3: the twist'))
    for i, (t, art) in enumerate(TWISTS):
        x = 60 + 364 * i; on = i == pick; box = (x, 170, x + 344, 420)
        M.plate(im, box, option=True, picked=on); a = M.tex(art, h=130); 
        if not on: a.putalpha(a.split()[3].point(lambda v: v * .4))
        M.put(im, a, x + 172, 268); T(im, (x + 172, 380), t, SZ(32), LIT if on else DIM, 'mm', room=330)
    M.plate(im, (60, 460, 1860, 880), option=True)
    T(im, (960, 548), 'Bounty', SZ(64), LIT, 'mm')
    T(im, (960, 660), 'Hit anyone with an item: 1 coin.', SZ(42), WHITE, 'mm', room=1700)
    M.put(im, coin(84), 452, 784)
    T(im, (520, 786), '1 coin = 1 point in the cup.  Up to 5 a race.', SZ(34), WHITE, 'lm', room=1300)
    save(M.band(im, 'All 4 races of this cup.'), '11-twist.png')

def rules():
    im = M.backdrop('Rules'); d = ImageDraw.Draw(im)
    rows = [('Mode', ['VS', 'Team VS', 'Balloon Battle', 'Coin Runners'], 0), ('Class', ['50cc', '100cc', '150cc', 'Mirror'], 2), ('CPU', ['Easy', 'Normal', 'Hard', 'None'], 1),
            ('Items', ['Balanced', 'Aggressive', 'Strategic', 'None'], 0), ('Courses', ['Choose', 'Random', 'In Order'], 0), ('Races', 'Races: 4', 0), ('Cup twist', 'Random', 0), ('Screens', ['One TV', 'Two TVs'], 1)]
    OFF = (((112, 104, 86), (100, 92, 74)), (22, 20, 14)); LAB = (((190, 180, 150), (160, 150, 122)), (30, 26, 16))
    for r, (t, o, pick) in enumerate(rows):
        y = 150 + 78 * r; f = t == 'Cup twist'; H = 66
        shade = Image.new('RGBA', (435, H), (0, 0, 0, 170)); im.alpha_composite(shade, (95, y)); d = ImageDraw.Draw(im)
        d.line((95, y + H - 4, 1809, y + H - 4), fill=(96, 92, 0, 255), width=2); T(im, (124, y + 32), t, SZ(36), FOCUS if f else LAB, 'lm')
        if isinstance(o, str):
            g = 6 if f else 0; box = (965 - 2 * g, y - g, 1380 + 2 * g, y + H + g); M.plate(im, box, option=True, picked=True)
            if f: M.frame(im, box, (255, 240, 0), 3, inner=False)
            T(im, (1172, y + 34), o, SZ(40 if f else 36), WHITE, 'mm')
            for x, left in ((647, True), (1600, False)):
                d = ImageDraw.Draw(im); d.rectangle((x, y + 8, x + 89, y + 57), fill=(16, 16, 22, 255), outline=(214, 214, 250, 255), width=2)
                cx = x + 45; q = 9 if left else -9; d.polygon([(cx - q, y + 33), (cx + q, y + 20), (cx + q, y + 46)], fill=(236, 236, 255, 255))
        else:
            for k, v in enumerate(o):
                x = 538 + 332 * k; M.plate(im, (x, y, x + 275, y + H), option=True, picked=k == pick)
                T(im, (x + 137, y + 34), v, K.fitsize(v, SZ(34), 246), WHITE if k == pick else OFF, 'mm')
    y = 780; M.plate(im, (442, y, 1478, y + 104), option=True); T(im, (960, y + 54), 'OK', SZ(52), GREY, 'mm')
    save(M.band(im, 'Each cup pays coins for one thing, picked at random.'), '12-rules.png')

def cupover():
    im = noback(M.backdrop('Cup 3 is over')); c = cup3()[-1]; vr, before = LOG[11]['vr'], LOG[7]['vr']
    most = max(c['tot'], key=lambda p: c['tot'][p][1])
    for i, p in enumerate(c['rank']):
        y = 148 + 62 * i; cy = y + 29; a, b = c['tot'][p]; st = LIT if i < 3 else WHITE
        M.plate(im, (60, y, 1250, y + 56), M.PCOL[SEAT[p]], lit=i == 0); who(im, 60, cy, p, i, st, 270)
        coins(im, 716, cy, b, '', FOCUS if p == most else WHITE)
        T(im, (846, cy), str(a + b), SZ(33), st, 'rm'); T(im, (854, cy + 4), 'pts', SZ(20), st, 'lm')
        if p == 'Guest': T(im, (1230, cy), 'no tag, no VR', SZ(22), GREY, 'rm'); continue
        T(im, (1040, cy), '%+d' % (vr[p] - before.get(p, 5000)), SZ(26), WHITE, 'rm'); T(im, (1170, cy), str(vr[p]), SZ(26), WHITE, 'rm'); T(im, (1178, cy + 3), 'VR', SZ(19), WHITE, 'lm')
    M.plate(im, (1290, 148, 1860, 640), option=True); T(im, (1575, 192), 'Tonight', SZ(34), LIT, 'mm')
    won = {}
    for k, w in enumerate(('Alex', 'Casey', c['rank'][0])):
        won[w] = won.get(w, 0) + 1; y = 258 + 60 * k
        T(im, (1320, y), 'Cup %d' % (k + 1), SZ(27), GREY, 'lm'); M.put(im, M.tex('tt_%s_64x64' % FACE[w], h=52), 1500, y); T(im, (1550, y), name(w), SZ(29), WHITE, 'lm')
    d = ImageDraw.Draw(im); d.line((1320, 420, 1830, 420), fill=(150, 140, 70, 255), width=2); T(im, (1320, 456), 'Cups won', SZ(27), GREY, 'lm')
    for k, (w, n) in enumerate(sorted(won.items(), key=lambda t: -t[1])): T(im, (1550, 456 + 44 * k), '%s %d' % (name(w), n), SZ(29), FOCUS if k == 0 else WHITE, 'lm')
    d = ImageDraw.Draw(im); d.line((1320, 540, 1830, 540), fill=(150, 140, 70, 255), width=2)
    T(im, (1320, 588), 'Most coins', SZ(27), GREY, 'lm'); T(im, (1550, 588), '%s %d' % (name(most), c['tot'][most][1]), SZ(29), FOCUS, 'lm', room=290)
    M.plate(im, (1290, 656, 1860, 766), option=True, picked=True); T(im, (1575, 712), 'Next cup', SZ(46), LIT, 'mm')
    M.plate(im, (1290, 776, 1860, 886), option=True); T(im, (1575, 832), 'Last cup: counts double', SZ(33), DIM, 'mm', room=550)
    save(M.band(im, 'Player 1: another cup, or the last one?'), '13-cup-over-coins.png')

if __name__ == '__main__':
    onecell(race12()); race4(); race12(piles=True); standings(); announce(); rules(); cupover()
    for r in cup3(): print([(p, r['pts'][p], r['coin'][p], sum(r['tot'][p])) for p in r['rank'] if p in r['pts']])
