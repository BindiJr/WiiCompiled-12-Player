# Doc 119's stats, second try (the user, Dec 24: they should look like the game's own one-player vehicle page). The game's
# control common_w099_machine_ability at its own proportions, measured off its page at 1080 lines and read off its layout:
# the word in grey, slanted, over a grey plate 246 x 24; a dark groove in it; the line, thin, along the groove's top edge,
# in the player's colour, light at the left; a black shadow under the plate; a row every 71. `s` shrinks all of it evenly.
# Pictures to D:/mariokart_8_player/notes/small-groups. python stats_mock.py <the game's one-player page>.png <its two-player page>.png
import sys
sys.argv, ARGS = sys.argv[:1], sys.argv[1:]
from mock import *
ROW, PLATE, CAP = 71, (246, 24), 25.6
WORD = ((203, 203, 203), (203, 203, 203)), (0, 0, 0)
def row(im, x, y, s, p, word, v):  # (x, y): the plate's top left; the word stands on it
    k = 4; W4, H4 = int(PLATE[0] * s * k), int(PLATE[1] * s * k); u = s * k
    t = Image.new('RGBA', (W4 + 8 * k, H4 + 8 * k), (0, 0, 0, 0)); d = ImageDraw.Draw(t)
    def plate4(oy, c):  # (the frame's corners: 9.6 x 2.4 of the layout's units, wider than tall)
        rx, ry = 18 * u, 6 * u
        pts = []
        for cx, cy, a0 in ((W4 - rx, ry, -90), (W4 - rx, H4 - ry, 0), (rx, H4 - ry, 90), (rx, ry, 180)):
            for a in range(a0, a0 + 91, 15): pts.append((cx + rx * np.cos(np.radians(a)), oy + cy + ry * np.sin(np.radians(a))))
        d.polygon(pts, fill=c)
    plate4(5 * u, (0, 0, 0, 255)); plate4(0, (81, 81, 81, 255))
    gx0, gx1, gy0, gy1 = 21.5 * u, W4 - 22 * u, 5.8 * u, 18.6 * u
    for i in range(int(gx0), int(gx1)):
        q = int(62 - 51 * (i - gx0) / (gx1 - gx0)); d.line((i, gy0, i, gy1), fill=(q, q, q, 255))
    c = M.PCOL[p]; end = gx0 + (gx1 - gx0) * min(v, 1.0); full = [min(255, a * .9) for a in c]; pale = [a + (232 - a) * .62 for a in full]
    for i in range(int(gx0), int(end)):
        f = max(0, ((i - gx0) / (end - gx0) - .4) / .6); col = tuple(int(a * (1 - f) + b * f) for a, b in zip(pale, full))
        d.line((i, 5.8 * u, i, 11 * u), fill=col + (255,)); d.line((i, 9.8 * u, i, 11 * u), fill=tuple(int(a * .74) for a in col) + (255,))
    t = t.resize((t.width // k, t.height // k), Image.LANCZOS); im.alpha_composite(t, (round(x), round(y)))
    # the word: the game's font, slanted
    sz = SZ(CAP * s); w = int(W(word, sz)) + 40; h = int(60 * s) + 20; g = Image.new('RGBA', (w, h), (0, 0, 0, 0)); T(g, (12, h // 2), word, sz, WORD, 'lm')
    sh = .2; g = g.transform((w + 12, h), Image.AFFINE, (1, sh, -sh * h / 2, 0, 1, 0), Image.BICUBIC)
    room = PLATE[0] * s; tw = W(word, sz)
    if tw > room: g = g.resize((int(g.width * room / tw), g.height), Image.LANCZOS)
    im.alpha_composite(g, (round(x - 14), round(y - CAP * s / 2 - h / 2 - 5 * s)))
def block(im, x, y, s, p, ch, v, pitch=ROW):  # one column of seven, as the one-player page
    for i, (n, q) in enumerate(zip(STATS, stats(ch, v))): row(im, x, y + CAP * s + 4 * s + i * pitch * s, s, p, n, q)
def staggered(im, x, y, s, p, ch, v, dx):  # the two-player page's: the four odd ones, the three even ones half a row lower
    q = stats(ch, v)
    for i in range(7): row(im, x + i % 2 * dx, y + CAP * s + 4 * s + i * ROW * s / 2, s, p, STATS[i], q[i])

def frame(im, p, box):
    q = WHO[p]; plate(im, box, p, lit=q['step'] == 'done'); badge(im, box[0] + 6, box[1] + 8, p)
def foot(im, p, x, w, y, h=42):
    if WHO[p]['step'] == 'done': ok(im, x + w / 2, y + h / 2)
    else: drift(im, x, y, w, h, p, 1 if p != 4 else 0, WHO[p]['step'] == 'drift')
def two():
    im = rosterless(C2, SIDES)
    for p, b in zip((1, 2), SIDES):
        q = WHO[p]; x0, y0, x1, y1 = b; frame(im, p, b); ix, iw = x0 + 14, x1 - x0 - 28; s = .87
        dy = y1 - 12 - 42; vy = dy - 8 - 126; ty = vy - 88
        block(im, ix + 6, y0 + 50, s * .96, p, q['ch'], q['v'])
        paste(im, MODEL[p], (ix + 6 + 246 * s + x1 - 8) / 2 + 2, ty - 34, w=x1 - ix - 246 * s - 22)
        titles(im, p, x0 + 6, x1 - 6, ty); vehicles(im, ix, vy, iw, 6, 60, p, q['cls'], q['v'], q['step'] == 'vehicle'); foot(im, p, ix, iw, dy)
    return band(im, HINT)
def four(kart):  # kart: the kart stays, the words small; else the words big and no kart
    im = rosterless(C4, [SIDES[0], SIDES[1]])
    for p, b in zip((1, 2, 3, 4), B4):
        q = WHO[p]; x0, y0, x1, y1 = b; frame(im, p, b); ix, iw = x0 + 8, x1 - x0 - 16
        dy = y1 - 8 - 42; s = .60 if kart else .80
        sy = dy - 6 - int(7 * ROW * s); cols, vh = (4, 38) if kart else (3, 44); vy = sy - 6 - (12 // cols * (vh + 4) - 4) + (4 if kart else 0); ty = vy - 84
        if kart: paste(im, MODEL[p], (x0 + x1) / 2, ty - 4, w=iw - 36, h=ty - y0 - 28)
        titles(im, p, x0 + (6 if kart else 88), x1 - 6, ty - (0 if kart else 4), small=22 if kart else 19); vehicles(im, ix, vy, iw, cols, vh, p, q['cls'], q['v'], q['step'] == 'vehicle', gap=4)
        block(im, x0 + (x1 - x0 - 246 * s) / 2, sy + (14 if kart else 0), s, p, q['ch'], q['v'], 67.5 if kart else ROW);  # (closed up a little: room under the vehicles)
        foot(im, p, ix, iw, dy)
    return band(im, HINT, C4)
if __name__ == '__main__':
    a, b, c = two(), four(True), four(False)
    save(a, 'stats-2p.png'); save(b, 'stats-4p-kart.png'); save(c, 'stats-4p-big.png')
    if ARGS:
        w, h = 1600, 900; o = Image.new('RGB', (2 * w + 20, 2 * h + 140), (24, 24, 28)); d = ImageDraw.Draw(o)
        g = [Image.open(f).convert('RGB') for f in ARGS]
        cells = [(g[0], "The game, one player"), (a.convert('RGB'), 'Ours, 2 players'), (b.convert('RGB'), 'Ours, 4 players, A: everything stays, the words small'), (c.convert('RGB'), 'Ours, 4 players, B: words as big as at 2, no kart')]
        for i, (m, t) in enumerate(cells):
            x, y = i % 2 * (w + 20), i // 2 * (h + 70); o.paste(m.resize((w, h), Image.LANCZOS), (x, y + 70)); l = Image.new('RGBA', (w, 70), (0, 0, 0, 0)); T(l, (20, 37), t, SZ(26), M.WHITE, 'lm'); o.paste(l, (x, y), l)
        o.save(OUT + 'stats-compare.png')
