# Doc 115's mockups, 1920x1080 (1 px = 1 dp). Bases: two real captures (the 12-player results page and Courses, Dec 22)
# and the game's empty page; the game's own font. The numbers are night.py's example night (seed 1) and, on the profile
# pages, ten simulated nights. The pictures hold game art, so they stay out of the repo: D:/mariokart_8_player/notes/scoring.
import os, sys, random
import numpy as np
from PIL import Image, ImageDraw
sys.path[:0] = ['D:/mariokart_8_player/frontend-study/redo', os.path.dirname(os.path.abspath(__file__))]
import mock2 as M, night as N
OUT = 'D:/mariokart_8_player/notes/scoring/'
SZ, T = M.SZ, M.text
WHITE, LIT, DIM, FOCUS = M.WHITE, M.LIT, M.DIM, M.FOCUS
GREY = (((178, 178, 184), (150, 150, 156)), (14, 14, 14))
SEAT = {'Alex': 1, 'Jamie': 2, 'Jordan': 3, 'Riley': 4, 'Guest': 5, 'DJ Max': 6, 'Morgan': 7, 'Sam': 8, 'xXSpeedXx': 9, 'Casey': 10, 'Quinn': 11, 'Toni': 12}
FACE = {'Alex': 'mario', 'Jamie': 'luigi', 'Jordan': 'waluigi', 'Riley': 'yoshi', 'Guest': 'daisy', 'DJ Max': 'kinopio', 'Morgan': 'baby_mario',
        'Sam': 'kinopico', 'xXSpeedXx': 'koopa', 'Casey': 'donky', 'Quinn': 'wario', 'Toni': 'funky'}
name = lambda p: 'Daisy' if p == 'Guest' else p  # (no tag: the game's own name, as today)
ORD = lambda n: '%d%s' % (n, {1: 'st', 2: 'nd', 3: 'rd'}.get(n, 'th'))
LOG = N.night(random.Random(1))

def fitsize(s, size, room):
    while M.F.width(s, size) > room: size -= 0.5
    return size
def save(im, n): im.convert('RGB').save(OUT + n); print(OUT + n)

# ---- 1. the game's results page, its two numbers the VR change and the new VR -----------------------------------------
def results(race=11):
    src = Image.open(OUT + 'base/results-1.bmp').convert('RGB')
    a = np.asarray(src.crop((0, 0, 891, 456)).resize((1920, 1080), Image.LANCZOS)).astype(float).copy()
    sx, sy = 1920 / 891, 1080 / 456
    was = ['Alex', 'Guest', 'Toni', 'Casey', 'Morgan', 'Quinn', 'xXSpeedXx', 'Jamie', 'DJ Max', 'Jordan', 'Riley', 'Sam']
    X = lambda v: int(v * sx)
    Y = lambda i: int((22.3 + 33.95 * i) * sy)
    H = int(33.95 * sy)
    rows = {}
    for i, p in enumerate(was):
        r = a[Y(i):Y(i) + H, X(119):X(769)].copy()
        for l, e in ((178, 262), (321, 503), (528, 602), (622, 718)):  # the texts out: each line of the row bridged across
            x0, x1 = X(l) - X(119), X(e) - X(119)
            L, R = r[:, x0 - 6:x0].mean(1), r[:, x1:x1 + 6].mean(1)
            t = np.linspace(0, 1, x1 - x0)[None, :, None]
            r[:, x0:x1] = L[:, None] * (1 - t) + R[:, None] * t
        rows[p] = r
    l = LOG[race - 1]
    for i, p in enumerate(l['order']): a[Y(i):Y(i) + H, X(119):X(769)] = rows[p]
    im = Image.fromarray(a.clip(0, 255).astype(np.uint8)).convert('RGBA')
    for i, p in enumerate(l['order']):
        y = Y(i) + H / 2 + 1
        T(im, (X(221), y), ORD(i + 1), SZ(33), WHITE, 'mm')
        T(im, (X(411), y), name(p), SZ(33), WHITE, 'mm', room=X(182))
        if p == 'Guest': T(im, (X(672), y), '-', SZ(33), WHITE, 'mm'); continue
        T(im, (X(596), y), '%+d' % l['ch'][p], SZ(33), WHITE, 'rm')
        T(im, (X(691), y), '%d' % l['vr'][p], SZ(33), WHITE, 'rm')
        T(im, (X(693), y + 6), 'VR', SZ(21), WHITE, 'lm')
    save(im, '1-results-vr.png')

# ---- 2. Courses, with the cup in the vote rows ------------------------------------------------------------------------
def courses(race=11):
    im = Image.open(OUT + 'base/t-fe-courses.png').convert('RGBA')
    a = np.asarray(im).copy()
    a[50:108, 1072:1366] = a[50:108, 1060:1061]
    im = Image.fromarray(a)
    T(im, (1082, 92), 'Race 4 of 4', M.TITLE, M.TITLE_STYLE, 'ls')
    votes = [('Jordan', 'GCN Mario Circuit'), ('Guest', 'DS Yoshi Falls'), ('DJ Max', "Bowser's Castle"), ('Sam', 'SNES Ghost Valley 2'), ('xXSpeedXx', 'DS Peach Gardens'),
             ('Quinn', 'N64 Mario Raceway'), ('Toni', 'GCN DK Mountain'), ('Jamie', 'Grumble Volcano'), ('Alex', None), ('Riley', None), ('Morgan', None), ('Casey', None)]
    l = LOG[race - 1]; rank, cup = l['rank'], l['cup']
    d = ImageDraw.Draw(im); VS = fitsize("N64 DK's Jungle Parkway", SZ(24), 250)  # one size for every course name
    for i, (p, v) in enumerate(votes):
        x, y = (459, 1183)[i // 6], 605 + 40 * (i % 6)
        d.rectangle((x, y, x + 688, y + 37), fill=(10, 10, 12, 255))
        M.plate(im, (x, y, x + 689, y + 38), M.PCOL[SEAT[p]] if v else None, dim=True)
        M.put(im, M.tex('tt_%s_64x64' % FACE[p], h=36), x + 24, y + 19)
        M.tag(im, x + 85, y + 19, SEAT[p])
        T(im, (x + 128, y + 20), name(p), fitsize(name(p), SZ(23), 150), LIT, 'lm')
        T(im, (x + 286, y + 20), v or '...', VS, WHITE if v else GREY, 'lm')
        k = rank.index(p) + 1; st = FOCUS if k <= 3 else WHITE
        T(im, (x + 622, y + 20), ORD(k), SZ(23), st, 'rm'); T(im, (x + 679, y + 20), str(cup[p]), SZ(23), st, 'rm')
    top = cup[rank[0]]; alive = [p for p in rank if top - cup[p] <= 15]
    s = 'Last race of the cup: %d can still win it.   ' % len(alive) + ',  '.join('%s %s' % (name(p), top if p == rank[0] else '-%d' % (top - cup[p])) for p in alive)
    d.rectangle((459, 849, 1871, 897), fill=(10, 10, 12, 235)); M.frame(im, (459, 849, 1872, 898), (150, 140, 70), 2)
    T(im, (1165, 874), s, fitsize(s, SZ(26), 1380), FOCUS, 'mm')
    save(im, '2-courses-cup.png')

# ---- 3. the cup is over -----------------------------------------------------------------------------------------------
def cupover(c=3):
    im = M.backdrop('Cup %d is over' % c)
    l = LOG[c * 4 - 1]; before = LOG[c * 4 - 5]['vr']
    for i, p in enumerate(l['rank']):
        y = 148 + 62 * i; big = i == 0
        box = (60, y, 1250, y + 56)
        M.plate(im, box, M.PCOL[SEAT[p]], lit=big)
        st = LIT if i < 3 else WHITE; cy = y + 29
        T(im, (162, cy), ORD(i + 1), SZ(29), st, 'rm')
        M.put(im, M.tex('tt_%s_64x64' % FACE[p], h=52), 206, cy - 1); M.tag(im, 276, cy, SEAT[p])
        T(im, (332, cy), name(p), SZ(31), st, 'lm', room=420)
        T(im, (840, cy), str(l['cup'][p]), SZ(33), st, 'rm'); T(im, (848, cy + 4), 'pts', SZ(20), st, 'lm')
        if p == 'Guest': T(im, (1230, cy), 'no tag, no VR', SZ(22), GREY, 'rm'); continue
        T(im, (1040, cy), '%+d' % (l['vr'][p] - before.get(p, 5000)), SZ(26), WHITE, 'rm'); T(im, (1170, cy), str(l['vr'][p]), SZ(26), WHITE, 'rm'); T(im, (1178, cy + 3), 'VR', SZ(19), WHITE, 'lm')
    M.plate(im, (1290, 148, 1860, 640), option=True)
    T(im, (1575, 192), 'Tonight', SZ(34), LIT, 'mm')
    won = {}
    for k, cu in enumerate(N.cups(LOG)[:c]):
        w = cu['rank'][0]; won[w] = won.get(w, 0) + 1; y = 262 + 66 * k
        T(im, (1320, y), 'Cup %d' % (k + 1), SZ(27), GREY, 'lm'); M.put(im, M.tex('tt_%s_64x64' % FACE[w], h=54), 1500, y); T(im, (1550, y), name(w), SZ(29), WHITE, 'lm')
    y = 262 + 66 * c + 22
    ImageDraw.Draw(im).line((1320, y - 34, 1830, y - 34), fill=(150, 140, 70, 255), width=2)
    T(im, (1320, y + 6), 'Cups won', SZ(27), GREY, 'lm')
    for k, (w, n) in enumerate(sorted(won.items(), key=lambda t: -t[1])): T(im, (1550, y + 6 + 50 * k), '%s %d' % (name(w), n), SZ(29), FOCUS if k == 0 else WHITE, 'lm')
    M.plate(im, (1290, 656, 1860, 766), option=True, picked=True); T(im, (1575, 712), 'Next cup', SZ(46), LIT, 'mm')
    M.plate(im, (1290, 776, 1860, 886), option=True); T(im, (1575, 832), 'Last cup: counts double', SZ(33), DIM, 'mm', room=550)
    save(M.band(im, 'Player 1: another cup, or the last one?'), '3-cup-over.png')

# ---- the profile pages: ten nights, everyone keeping their VR ---------------------------------------------------------
def career(nights=10):
    vr, st = None, {p: dict(races=0, wins=0, top3=0, cups=0, vr=[5000], h={}) for p in N.SKILL if p != 'Guest'}
    for k in range(nights):
        log = N.night(random.Random(9000 + k), vr); vr = log[-1]['vr']
        for l in log:
            o = [p for p in l['order'] if p != 'Guest']
            for i, p in enumerate(l['order']):
                if p == 'Guest': continue
                s = st[p]; s['races'] += 1; s['wins'] += i == 0; s['top3'] += i < 3
                for q in o:
                    if q != p: h = s['h'].setdefault(q, [0, 0]); h[o.index(p) > o.index(q)] += 1
        for c in N.cups(log):
            if c['rank'][0] in st: st[c['rank'][0]]['cups'] += 1
        for p in st: st[p]['vr'].append(vr[p])
    return st
def pin(im, x, y, p, s=1.0):  # a player's pointer, as built (doc 112)
    d = ImageDraw.Draw(im); r = 26 * s; cy = y + 62 * s; c = M.PCOL[p]
    d.polygon([(x, y), (x - r * .9, cy - r * .3), (x + r * .9, cy - r * .3)], fill=c + (255,), outline=(255, 255, 255, 255))
    d.ellipse((x - r, cy - r, x + r, cy + r), fill=tuple(v * 2 // 3 for v in c) + (255,), outline=(255, 255, 255, 255), width=3)
    T(im, (x, cy + 1), str(p), SZ(24 * s), WHITE, 'mm')
HERE = {'Alex', 'Casey', 'Toni', 'Quinn', 'Riley', 'Jamie', 'Morgan'}
def roster():
    im = M.backdrop('Players'); st = career()
    more = {'Avery': (4712, 1, 'Nov 28'), 'Drew': (5188, 2, 'Nov 28'), 'Kai': (4966, 0, 'Oct 31')}
    people = sorted(list(st) + list(more), key=str.lower)
    for x in (60, 980):
        for t, dx, an in (('VR', 560, 'rm'), ('Cups', 675, 'rm'), ('Last race', 860, 'rm')): T(im, (x + dx, 168), t, SZ(24), GREY, an)
    for i, p in enumerate(people):
        x, y = (60, 980)[i // 7], 194 + 88 * (i % 7); cy = y + 40; on = p == 'Casey'
        seat = SEAT[p] if p in HERE else None
        M.plate(im, (x, y, x + 880, y + 78), M.PCOL[seat] if seat else None, lit=on)
        if seat: M.tag(im, x + 60, cy, seat)
        T(im, (x + 116, cy), p, SZ(34), LIT if on else WHITE, 'lm', room=350)
        v, c, last = (st[p]['vr'][-1], st[p]['cups'], 'Tonight' if p in HERE else 'Dec 12') if p in st else more[p]
        for t, dx in ((v, 560), (c, 675), (last, 860)): T(im, (x + dx, cy), str(t), SZ(28), WHITE, 'rm')
    M.plate(im, (980, 822, 1860, 890), option=True); T(im, (1420, 857), 'Deleted names (2)', SZ(28), DIM, 'mm')
    pin(im, 450, 392, 10)
    save(M.band(im, 'A: look at a player.  B: back to Join.'), '4-players.png')
def player(p='Casey', confirm=False):
    im = M.backdrop('Players'); st = career(); s = st[p]; seat = SEAT[p]; d = ImageDraw.Draw(im)
    # who
    M.plate(im, (60, 146, 640, 486), M.PCOL[seat], lit=True)
    M.put(im, M.tex('tt_%s_64x64' % FACE[p]).resize((190, 190), Image.LANCZOS), 175, 268); M.tag(im, 120, 176, seat)
    T(im, (290, 212), p, fitsize(p, SZ(48), 330), LIT, 'lm')
    T(im, (290, 290), str(s['vr'][-1]), SZ(44), WHITE, 'lm'); T(im, (290 + M.F.width(str(s['vr'][-1]), SZ(44)) + 8, 298), 'VR', SZ(26), WHITE, 'lm')
    T(im, (290, 346), 'best %d' % max(s['vr']), SZ(24), GREY, 'lm')
    T(im, (88, 412), 'Last picks', SZ(24), GREY, 'lm'); T(im, (88, 452), 'Donkey Kong, Offroader, Classic', SZ(24), WHITE, 'lm', room=540)
    # numbers
    for k, (t, v) in enumerate((('Races', s['races']), ('Wins', s['wins']), ('Top 3s', s['top3']), ('Cups won', s['cups']))):
        x = 670 + 300 * (k % 4)
        M.plate(im, (x, 146, x + 290, 286)); T(im, (x + 145, 196), str(v), SZ(46), LIT, 'mm'); T(im, (x + 145, 256), t, SZ(24), GREY, 'mm')
    # VR by night
    M.plate(im, (670, 300, 1860, 486)); T(im, (694, 326), 'VR, night by night', SZ(24), GREY, 'lm')
    v = s['vr']; lo, hi = min(v) - 60, max(v) + 60
    pt = [(730 + (1740 - 730) * i / (len(v) - 1), 466 - 112 * (q - lo) / (hi - lo)) for i, q in enumerate(v)]
    d.line(pt, fill=M.PCOL[seat] + (255,), width=6, joint='curve')
    for q in pt: d.ellipse((q[0] - 7, q[1] - 7, q[0] + 7, q[1] + 7), fill=(255, 255, 255, 255))
    T(im, (1762, pt[-1][1]), str(v[-1]), SZ(24), WHITE, 'lm')
    # head to head
    M.plate(im, (60, 500, 1420, 896)); T(im, (84, 530), 'Finished ahead of', SZ(26), GREY, 'lm')
    for k, (q, (a, b)) in enumerate(sorted(s['h'].items(), key=lambda t: -t[1][0] / sum(t[1]))):
        x, y = 84 + 670 * (k // 5), 576 + 64 * (k % 5)
        T(im, (x, y), q, SZ(28), WHITE, 'lm', room=270); w = 150; f = a / (a + b)
        d.rectangle((x + 280, y - 15, x + 280 + w, y + 15), fill=(60, 60, 66, 255)); d.rectangle((x + 280, y - 15, x + 280 + int(w * f), y + 15), fill=M.PCOL[seat] + (255,))
        T(im, (x + 640, y), '%d of %d' % (a, a + b), SZ(25), WHITE, 'rm')
    for k, t in enumerate(('Rename', 'Delete')):
        y = 640 + 134 * k; M.plate(im, (1450, y, 1860, y + 122), option=True, picked=(t == 'Delete') == confirm); T(im, (1655, y + 62), t, SZ(42), LIT if (t == 'Delete') == confirm else DIM, 'mm')
    T(im, (1655, 560), 'Best time, Coconut Mall', SZ(24), GREY, 'mm'); T(im, (1655, 602), '2:14.617', SZ(26), WHITE, 'mm', room=410)
    msg = 'Only %s can rename or delete %s.  B: back.' % ('P%d' % seat, p)
    if not confirm: pin(im, 1812, 664, seat); return save(M.band(im, msg), '5-player.png')
    im = Image.alpha_composite(im, Image.new('RGBA', im.size, (0, 0, 0, 150)))
    d = ImageDraw.Draw(im); d.rectangle((440, 250, 1480, 800), fill=(12, 12, 14, 255)); M.frame(im, (440, 250, 1480, 800), M.PCOL[seat], 5)
    T(im, (960, 322), 'Delete %s?' % p, SZ(52), LIT, 'mm')
    T(im, (960, 414), 'The name leaves every list.', SZ(30), WHITE, 'mm', room=980)
    T(im, (960, 466), 'Everyone else keeps their results against %s.' % p, SZ(28), WHITE, 'mm', room=1000)
    T(im, (960, 518), 'Player 1 can bring it back from Players.', SZ(28), WHITE, 'mm', room=980)
    M.plate(im, (500, 590, 940, 740), option=True); T(im, (720, 666), 'Keep', SZ(48), DIM, 'mm')
    M.plate(im, (980, 590, 1420, 740), option=True, picked=True); d = ImageDraw.Draw(im)
    d.rectangle((990, 712, 1410, 730), fill=(30, 14, 8, 255)); d.rectangle((990, 712, 990 + 175, 730), fill=(255, 224, 90, 255))
    T(im, (1200, 656), 'Hold A: delete', SZ(38), LIT, 'mm', room=420)
    save(M.band(im, 'Only P%d can answer.  B: keep.' % seat), '6-delete.png')

if __name__ == '__main__':
    results(); courses(); cupover(); roster(); player(); player(confirm=True)
