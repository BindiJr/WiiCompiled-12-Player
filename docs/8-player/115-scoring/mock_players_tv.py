# Doc 115 section 7.3's mockups (Dec 24): the Players screen with everyone browsing at once, on one TV and on two. Uses
# mock_players.py's cards and font; example names and numbers. Pictures go to D:/mariokart_8_player/notes/scoring/build
# (game art: never in the repo).   python mock_players_tv.py
import random
from PIL import Image, ImageDraw
import mock_players as P
M, SZ, T, W = P.M, P.SZ, P.T, P.W
SEATS = ['Alex', 'Jamie', 'Toni', 'Riley', 'Quinn', 'Morgan', 'Avery', 'DJ Max', 'Drew', 'Casey', 'xXSpeedXx', 'Jordan']  # P1 to P12
SEAT = {n: k + 1 for k, n in enumerate(SEATS)}; P.SEAT.clear(); P.SEAT.update(SEAT)
NAMES = SEATS + [n for n in P.LONG if n not in SEAT]  # tonight's players first, in player order; then A to Z
class Shape:  # a window's width in dp: columns, card width, the panel
    def __init__(s, width, cols, cw, px, pw): s.width, s.cols, s.cw, s.px, s.pw = width, cols, cw, px, pw; s.right = P.X0 + (cw + P.GAP) * cols - P.GAP
WIDE, OLD, ULTRA = Shape(1920, 3, 330, 1240, 620), Shape(1440, 2, 330, 890, 490), Shape(2560, 5, 318, 1864, 636)
def back(title, sh):  # 16:9's empty page; other shapes: its two ends (the middle is stretched or cut, only for the mockup)
    im = M.band(M.backdrop(title), ' ')
    if sh.width == 1920: return im
    out = Image.new('RGBA', (sh.width, 1080)); r = 420
    if sh.width < 1920: out.paste(im.crop((0, 0, sh.width - r, 1080)), (0, 0))
    else: out.paste(im.crop((0, 0, 1000, 1080)), (0, 0)); out.paste(im.crop((1000, 0, 1920 - r, 1080)).resize((sh.width - r - 1000, 1080)), (1000, 0))
    out.paste(im.crop((1920 - r, 0, 1920, 1080)), (sh.width - r, 0)); return out
def edge(im, box, who, t=5):  # one cursor: its colour all round; several: the edge shared out (as Courses' tiles do)
    x0, y0, x1, y1 = box; d = ImageDraw.Draw(im); w, h = x1 - x0, y1 - y0; per = 2 * (w + h)
    for k, p in enumerate(who):
        a, b = per * k / len(who), per * (k + 1) / len(who)
        for s, n, f in ((0, w, lambda u, v: (x0 + u, y0, x0 + v, y0 + t)), (w, h, lambda u, v: (x1 - t, y0 + u, x1, y0 + v)),
                        (w + h, w, lambda u, v: (x1 - v, y1 - t, x1 - u, y1)), (2 * w + h, h, lambda u, v: (x0, y1 - v, x0 + t, y1 - u))):
            u, v = max(a - s, 0), min(b - s, n)
            if v > u: d.rectangle([int(q) for q in f(u, v)], fill=M.PCOL[p] + (255,))
def tabs(im, box, who):  # Courses' number tabs on the top edge: a card is wide enough for all 12, so no "+3"
    ws = [25 if p < 10 else 35 for p in who]; x = (box[0] + box[2]) / 2 - sum(ws) / 2; d = ImageDraw.Draw(im)
    for k, p in enumerate(who):
        a = int(x + sum(ws[:k])); b = (a, box[1] - 14, a + ws[k] - 2, box[1] + 11)
        d.rounded_rectangle(b, 5, fill=M.PCOL[p] + (255,), outline=(255, 255, 255, 255), width=2)
        T(im, ((b[0] + b[2]) / 2, (b[1] + b[3]) / 2 + 1), str(p), SZ(17), M.WHITE, 'mm')
def card(im, sh, x, y, n, who):
    s, seat = P.person(n), SEAT.get(n); w, h = sh.cw, P.CHT
    M.plate(im, (x, y, x + w, y + h), M.PCOL[who[0]] if len(who) == 1 else (120, 120, 126) if who else None, lit=bool(who))
    M.put(im, M.tex('tt_%s_64x64' % s['face'][0], h=h - 26), x + 54, y + h / 2)
    T(im, (x + 106, y + h / 2 - 13), n, P.fit('xXSpeedXx', SZ(30), w - 116), M.LIT if who else M.WHITE, 'lm', room=w - 112)
    T(im, (x + 106, y + h / 2 + 26), '%d VR' % s['vr'], SZ(21), P.GREY, 'lm')
    if seat: M.tag(im, x + w - 48, y + h - 28, seat)
    if who: edge(im, (x - 3, y - 3, x + w + 3, y + h + 3), who); tabs(im, (x, y, x + w, y + h), who)
def grid(im, sh, page, cur, keys=False):  # cur: {player: name}
    n = sh.cols * P.ROWS; pages = -(-(len(NAMES) + 1) // n)
    for i, q in enumerate(NAMES[page * n:page * n + n]):
        card(im, sh, P.X0 + (sh.cw + P.GAP) * (i % sh.cols), P.Y0 + (P.CHT + P.GAP) * (i // sh.cols), q, [p for p in sorted(cur) if cur[p] == q])
    mid = P.Y0 + ((P.CHT + P.GAP) * P.ROWS - P.GAP) // 2
    if page > 0: P.arrow(im, P.X0 - 50, mid, True, False)
    if page < pages - 1 and not keys: P.arrow(im, sh.right + 50, mid, False, False)
    T(im, ((P.X0 + sh.right) / 2, 876), '%d / %d' % (page + 1, pages), SZ(28), M.WHITE, 'mm')
def panel(im, sh, n, by, focus=None, busy=False):  # by: whose choice it shows
    s, seat = P.person(n), SEAT.get(n); x0, x1 = sh.px, sh.px + sh.pw; k = sh.pw / 620
    M.plate(im, (x0, 146, x1, 896)); edge(im, (x0 - 3, 143, x1 + 3, 899), [by])
    M.tag(im, x0 + 62, 180, by); T(im, (x0 + 106, 181), 'is looking at', SZ(25), P.GREY, 'lm')
    M.put(im, M.tex('tt_%s_64x64' % s['face'][0], h=84), x0 + 66, 256)
    T(im, (x0 + 120, 256), n, P.fit(n, SZ(54), sh.pw - (240 if seat else 140)), M.LIT, 'lm')
    if seat: M.tag(im, x1 - 56, 256, seat)
    v = str(s['vr']); T(im, (x0 + 28, 344), v, SZ(50), M.WHITE, 'lm'); T(im, (x0 + 40 + W(v, SZ(50)), 354), 'VR', SZ(28), M.WHITE, 'lm')
    T(im, (x1 - 28, 352), 'best %d' % s['best'], SZ(24), P.GREY, 'rm')
    for i, (t, v) in enumerate((('Races', s['races']), ('Wins', s['wins']), ('Top 3s', s['top3']))):
        cx = x0 + sh.pw * (1 + 2 * i) / 6; T(im, (cx, 428), str(v), SZ(44), M.LIT, 'mm'); T(im, (cx, 478), t, SZ(23), P.GREY, 'mm')
    r = random.Random(n + 'x'); others = [q for q in P.TWELVE if q != n]
    for i, (t, v) in enumerate((('Last race', s['last']), ('Most picked', s['face'][1]), ('Beats most often', r.choice(others)), ('Hit most by', r.choice(others)))):
        y = 540 + 48 * i; T(im, (x0 + 28, y), t, SZ(25 * min(1, k + .08)), P.GREY, 'lm'); T(im, (x1 - 28, y), v, SZ(27 * min(1, k + .08)), M.WHITE, 'rm')
    ren = not busy and (seat == by or (seat is None and by == 1)); dele = not busy and seat is None and by == 1; m = (x0 + x1) // 2
    P.button(im, (x0 + 24, 744, m - 7, 872), 'Rename', focus == 0, cap=36 * min(1, k + .06), dim=not ren); P.button(im, (m + 7, 744, x1 - 24, 872), 'Delete', focus == 1, cap=36 * min(1, k + .06), dim=not dele)
def keyboard(im, by, old, typed, on):  # Join's keyboard where it already is, over the panel: every name stays in view
    ox = 14; box = (1124 + ox, 168, 1896, 800); d = ImageDraw.Draw(im)
    M.plate(im, box, option=True); M.plate(im, box, option=True); cx = (box[0] + box[2]) / 2; f = 760 / 776
    T(im, (cx, 222), 'Rename %s' % old, SZ(38), M.LIT, 'mm')
    rows = [[(1142 + 66 * k, 56, c) for k, c in enumerate('1234567890')] + [(1803, 78, 'Del')], [(1168 + 66 * k, 56, c) for k, c in enumerate('qwertyuiop')],
            [(1195 + 66 * k, 56, c) for k, c in enumerate('asdfghjkl-')], [(1143, 78, 'Shift')] + [(1238 + 66 * k, 56, c) for k, c in enumerate('zxcvbnm.!?')],
            [(1145, 138, 'Back'), (1309, 346, 'Space'), (1683, 198, 'OK')]]
    for r, row in enumerate(rows):
        for x, w, c in row:
            x = int(box[0] + (x - 1124) * f); w = int(w * f); y = 267 + 76 * r; lit = c == on; col = M.PCOL[by] if lit else (150, 146, 124)
            d.rectangle((x, y, x + w, y + 62), fill=(110, 62, 0, 255) if lit else (20, 19, 15, 255))
            for q in range(x, x + w, 14): d.rectangle((q, y, min(q + 7, x + w), y + 3), fill=col + (255,)); d.rectangle((q, y + 59, min(q + 7, x + w), y + 62), fill=col + (255,))
            for q in range(y, y + 62, 14): d.rectangle((x, q, x + 3, min(q + 7, y + 62)), fill=col + (255,)); d.rectangle((x + w - 3, q, x + w, min(q + 7, y + 62)), fill=col + (255,))
            T(im, (x + w / 2, y + 32), c, SZ(27 if len(c) > 1 else 32), M.LIT if lit or len(c) > 1 else M.WHITE, 'mm')
    b = (int(cx) - 210, 658, int(cx) + 210, 722); d.rectangle(b, fill=(10, 10, 12, 255)); M.frame(im, b, M.PCOL[by], 3); M.tag(im, b[0] + 48, 690, by)
    T(im, (b[0] + 92, 691), typed, SZ(34), M.WHITE, 'lm'); e = b[0] + 98 + W(typed, SZ(34)); d.rectangle((e, 670, e + 3, 710), fill=M.PCOL[by] + (255,))
    T(im, (cx, 764), 'A: press   B: delete   Y: Shift   Start: OK', SZ(24), M.WHITE, 'mm')
LINE = "A: your name's buttons.  B: cursor off.  P1's B: back to Join."
def page(sh, pg, cur, by, msg=LINE, keys=None, busy=False, focus=None):
    im = back('Players (%d)' % len(NAMES), sh); grid(im, sh, pg, cur, keys is not None)
    if keys: keyboard(im, by, cur[by], *keys)
    else: panel(im, sh, cur[by], by, focus, busy)
    T(im, (sh.width - 100, 958), msg, P.fit(msg, M.BODY, sh.width - 740), M.WHITE, 'rm'); return im
def pair(a, b, out):
    w = Image.new('RGB', (a.width + b.width + 40, 1160), (30, 30, 34)); w.paste(a.convert('RGB'), (0, 80)); w.paste(b.convert('RGB'), (a.width + 40, 80))
    T(w := w.convert('RGBA'), (20, 42), 'TV 1:  players 1 to 6', SZ(36), M.WHITE, 'lm'); T(w, (a.width + 60, 42), 'TV 2:  players 7 to 12', SZ(36), M.WHITE, 'lm'); P.save(w, out)
if __name__ == '__main__':
    spread = {1: 'Bailey', 2: 'Jamie', 3: 'Alex', 4: 'Alex', 5: 'Alex', 6: 'Alex', 7: 'DJ Max', 8: 'DJ Max', 9: 'Casey', 10: 'Casey', 11: 'Casey', 12: 'Cam'}
    P.save(page(WIDE, 0, spread, 9), '67-players-12-cursors.png')
    P.save(page(WIDE, 0, {p: 'Drew' for p in range(1, 13)}, 9, focus=0), '68-players-12-on-one-card.png')
    one = {1: 'Ash', 2: 'Jamie', 3: 'Casey', 4: 'Riley', 5: 'Casey', 6: 'Morgan'}; two = {7: 'Finn', 8: 'Finn', 9: 'Kai', 10: 'Lee', 11: 'Lee', 12: 'Lee'}
    pair(page(WIDE, 0, one, 4, 'P4 is renaming Riley.  Everyone else can look around.', keys=('Rile', 'e')),
         page(WIDE, 1, two, 10, 'P4 is renaming Riley.  Everyone else can look around.', busy=True), '69-players-two-tvs-renaming.png')
    P.save(page(OLD, 0, spread | {1: 'Quinn', 12: 'Jordan'}, 9, 'A: your name.  B: cursor off.'), '70-players-4x3.png')
    P.save(page(ULTRA, 0, spread, 9), '71-players-21x9.png')
