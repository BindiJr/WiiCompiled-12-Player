# Doc 115 section 7's mockups, second round (Dec 24): the Players screen as a card grid with the pick beside it, 1920x1080
# (1 px = 1 dp), from a real capture of Join and the game's empty page, its font and its icons. Example names and numbers.
# Pictures go to D:/mariokart_8_player/notes/scoring/build (game art: never in the repo).
# python mock_players.py <a Join picture, 1920x1080>
import os, sys, random
from PIL import Image, ImageDraw
sys.path[:0] = ['D:/mariokart_8_player/frontend-study/redo']
import mock2 as M
OUT = 'D:/mariokart_8_player/notes/scoring/build/'
SZ, T, W = M.SZ, M.text, M.F.width
GREY = (((178, 178, 184), (150, 150, 156)), (14, 14, 14))
CH = [c for c in M.CARDS if c[0] != 'mii_suit_a']
FEW = ['Alex', 'Casey', 'Jamie', 'Riley', 'Toni']
TWELVE = ['Alex', 'Avery', 'Casey', 'DJ Max', 'Drew', 'Jamie', 'Jordan', 'Morgan', 'Quinn', 'Riley', 'Toni', 'xXSpeedXx']
LONG = sorted(TWELVE + ['Ash', 'Bailey', 'Blake', 'Cam', 'Charlie', 'Dana', 'Eli', 'Emery', 'Finn', 'Frankie', 'Gray', 'Harper', 'Indigo', 'Jules', 'Kai', 'Kit',
                        'Lee', 'Logan', 'Max', 'Micah', 'Nico', 'Parker', 'Remy', 'Robin', 'Rowan', 'Sage', 'Sam', 'Skyler'], key=str.lower)
SEAT = {'Alex': 1, 'Jamie': 2, 'Riley': 4, 'Casey': 10, 'Toni': 12}
def person(n):
    r = random.Random(n); races = r.randint(24, 220); wins = int(races * r.uniform(.03, .22)); vr = r.randint(3400, 6400)
    return dict(face=r.choice(CH), races=races, wins=wins, top3=int(wins * 2.6), vr=vr, best=vr + r.randint(0, 420), last='Tonight' if n in SEAT else r.choice(['Dec 12', 'Nov 28', 'Oct 31']))
def fit(s, size, room):
    while W(s, size) > room: size -= .5
    return size
def card(im, x, y, w, h, n, by, on):  # by: the player steering, whose colour is the highlight
    s, seat = person(n), SEAT.get(n)
    M.plate(im, (x, y, x + w, y + h), M.PCOL[by] if on else None, lit=on)
    M.put(im, M.tex('tt_%s_64x64' % s['face'][0], h=h - 26), x + 54, y + h / 2)
    T(im, (x + 106, y + h / 2 - 17), n, NAME, M.LIT if on else M.WHITE, 'lm', room=w - 112)
    T(im, (x + 106, y + h / 2 + 24), '%d VR' % s['vr'], SZ(21), GREY, 'lm')
    if seat: M.tag(im, x + w - 48, y + h - 28, seat)
NAME = fit('xXSpeedXx', SZ(30), 214)
COLS, ROWS, CW, CHT, GAP, X0, Y0 = 3, 6, 330, 110, 8, 122, 146  # (18 a page; an arrow's room at each side)
RIGHT = X0 + (CW + GAP) * COLS - GAP
def arrow(im, cx, cy, left, on):  # the game's own arrow button (common_w016_yajirushi_left): 60x102 units, its arrow 45x105
    box = (cx - 36, cy - 61, cx + 36, cy + 61); M.plate(im, box, option=True, picked=on)
    t = M.tex('tt_yajirushi_type1').resize((54, 126), Image.LANCZOS)
    if not left: t = t.transpose(Image.FLIP_LEFT_RIGHT)
    al = t.split()[3]; sh = Image.new('RGBA', t.size, (0, 0, 0, 255)); sh.putalpha(al); M.put(im, sh, cx + 3, cy + 5)
    c = Image.new('RGBA', t.size, (255, 255, 255, 255) if on else (226, 228, 160, 255)); c.putalpha(al); M.put(im, c, cx, cy)
def grid(im, names, page, pick, by, lit=None):  # whole pages; no arrow where there's no page, as the friend roster
    n = COLS * ROWS; pages = -(-(len(names) + 1) // n); items = names[page * n:page * n + n]
    for i, q in enumerate(items): card(im, X0 + (CW + GAP) * (i % COLS), Y0 + (CHT + GAP) * (i // COLS), CW, CHT, q, by, q == pick)
    if len(items) < n and page == pages - 1:  # the last card: the deleted names, for player 1 to bring back
        k = len(items); x, y = X0 + (CW + GAP) * (k % COLS), Y0 + (CHT + GAP) * (k // COLS)
        M.plate(im, (x, y, x + CW, y + CHT), option=True); T(im, (x + CW / 2, y + CHT / 2), 'Deleted (2)', NAME, M.DIM, 'mm', room=CW - 20)
    if pages == 1: return
    mid = Y0 + ((CHT + GAP) * ROWS - GAP) // 2
    if page > 0: arrow(im, X0 - 50, mid, True, lit == 'left')
    if page < pages - 1: arrow(im, RIGHT + 50, mid, False, lit == 'right')
    T(im, ((X0 + RIGHT) / 2, 874), '%d / %d' % (page + 1, pages), SZ(28), M.WHITE, 'mm')
def button(im, box, t, on, cap=36, dim=False):
    M.plate(im, box, option=True, picked=on); T(im, ((box[0] + box[2]) / 2, (box[1] + box[3]) / 2 + 2), t, SZ(cap), GREY if dim else M.LIT if on else M.DIM, 'mm', room=box[2] - box[0] - 20)
def panel(im, n, by, focus=None):
    s, seat = person(n), SEAT.get(n); x0, x1 = 1240, 1860
    M.plate(im, (x0, 146, x1, 896), M.PCOL[seat] if seat else None)
    M.put(im, M.tex('tt_%s_64x64' % s['face'][0], h=84), x0 + 66, 214)  # (as on the cards: the icon is small)
    T(im, (x0 + 120, 214), n, fit(n, SZ(54), 380 if seat else 480), M.LIT, 'lm')
    if seat: M.tag(im, x1 - 56, 214, seat)
    v = str(s['vr']); T(im, (x0 + 28, 310), v, SZ(50), M.WHITE, 'lm'); T(im, (x0 + 40 + W(v, SZ(50)), 320), 'VR', SZ(28), M.WHITE, 'lm')
    T(im, (x1 - 28, 318), 'best %d' % s['best'], SZ(24), GREY, 'rm')
    for k, (t, v) in enumerate((('Races', s['races']), ('Wins', s['wins']), ('Top 3s', s['top3']))):
        cx = x0 + 110 + 200 * k; T(im, (cx, 410), str(v), SZ(44), M.LIT, 'mm'); T(im, (cx, 462), t, SZ(23), GREY, 'mm')
    r = random.Random(n + 'x'); others = [q for q in TWELVE if q != n]
    for k, (t, v) in enumerate((('Last race', s['last']), ('Most picked', s['face'][1]), ('Beats most often', r.choice(others)), ('Hit most by', r.choice(others)))):
        y = 526 + 50 * k; T(im, (x0 + 28, y), t, SZ(25), GREY, 'lm'); T(im, (x1 - 28, y), v, SZ(27), M.WHITE, 'rm')
    may = seat == by or (seat is None and by == 1)
    button(im, (x0 + 24, 740, x0 + 303, 872), 'Rename', focus == 0, dim=not may); button(im, (x0 + 317, 740, x1 - 24, 872), 'Delete', focus == 1, dim=not may)
    return may
def save(im, n): im.convert('RGB').save(OUT + n); print(OUT + n)
def head(by, n):
    im = M.backdrop('Players (%d)' % n); return im
def side(names, pick, by, out, page=0, focus=None, msg=None, lit=None):
    im = head(by, len(names)); grid(im, names, page, pick, by, lit)
    panel(im, pick, by, focus); im = M.band(im, msg or 'A: rename or delete.  B: back to Join.')
    if out: save(im, out)
    return im
def join(src):
    im = Image.open(src).convert('RGBA')
    M.plate(im, (1236, 736, 1760, 868), option=True); T(im, (1498, 804), 'Players', SZ(44), M.DIM, 'mm'); save(im, '53-players-join.png')
def edges():  # what the D-pad and the pointer do at a page's edge
    im = side(LONG, LONG[8], 1, None); d = ImageDraw.Draw(im); c = (255, 60, 200, 255)
    y = Y0 + (CHT + GAP) * 2 + CHT // 2; F0 = SZ(24)
    d.rectangle((130, 612, 1120, 838), fill=(12, 12, 14, 240)); M.frame(im, (130, 612, 1120, 838), c[:3], 3)
    for k, t in enumerate(('D-pad right here: page 2, same row, first column.', 'D-pad left there: back here.',
                           'Pointer: A on an arrow flips the page.', 'No name in that spot: the nearest one.')):
        T(im, (156, 646 + 52 * k), t, F0, M.WHITE, 'lm', room=940)
    d.line((RIGHT - 60, y, RIGHT + 50, y), fill=c, width=8); d.polygon([(RIGHT + 50, y - 18), (RIGHT + 86, y), (RIGHT + 50, y + 18)], fill=c); save(im, '63-players-page-edges.png')
def taglist(src):  # Join's own name list, paged the same way: 3 names, New tag, then the arrows and the page
    im = Image.open(src).convert('RGBA'); d = ImageDraw.Draw(im); tags = ['No tag'] + LONG
    for p, page, on in ((2, 0, 0), (7, 4, 1), (12, 13, 3)):
        bx, by = 134 + 253 * ((p - 1) % 4) - 28, 184 + 216 * ((p - 1) // 4) - 10; pages = -(-len(tags) // 3)
        d.rectangle((bx, by, bx + 252, by + 216), fill=(12, 12, 16, 250)); M.frame(im, (bx, by, bx + 252, by + 216), M.PCOL[p], 3)
        rows = tags[page * 3:page * 3 + 3]; rows += [''] * (3 - len(rows)) + ['New tag']
        for k, t in enumerate(rows):
            y = by + 5 + 41 * k
            if k == on: d.rectangle((bx + 4, y, bx + 247, y + 39), fill=(157, 42, 0, 255))
            if k == 3: d.line((bx + 4, y - 1, bx + 247, y - 1), fill=(107, 105, 0, 255))
            if t: T(im, (bx + 16, y + 20), t, SZ(22), M.LIT if k == on else M.WHITE, 'lm', room=226)
        y = by + 190; T(im, (bx + 126, y), '%d / %d' % (page + 1, pages), SZ(20), M.WHITE, 'mm')
        a = M.tex('tt_yajirushi_type1').resize((21, 46), Image.LANCZOS); al = a.split()[3]; c = Image.new('RGBA', a.size, (226, 228, 160, 255)); c.putalpha(al)
        if page > 0: M.put(im, c, bx + 28, y)
        if page < pages - 1: M.put(im, c.transpose(Image.FLIP_LEFT_RIGHT), bx + 224, y)
    save(im, '64-join-name-list-pages.png')
if __name__ == '__main__':
    if len(sys.argv) > 1: join(sys.argv[1]); taglist(sys.argv[1])
    side(TWELVE, 'Drew', 1, '60-players-12.png', focus=0, msg="Nobody's using Drew tonight: player 1 can change it.")
    side(LONG, LONG[8], 1, '61-players-40-page-1.png')
    side(LONG, LONG[24], 1, '62-players-40-page-2.png', page=1)
    edges()
