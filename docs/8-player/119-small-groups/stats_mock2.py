# Doc 119's stats, third try (the user, Dec 24: "use those base game designs but make them more space efficient or readable").
# The game's parts (slanted words, grey rounded plate, dark groove, line fading to the player's colour), arranged for our
# panels: tucked: the word stands down on its plate, the plate as wide as the panel, the line thick; oneline: the word on the
# plate, the groove right of it. Word sizes are of the game's own (a capital 28.3 high at 1080 lines).
# python stats_mock2.py <the game's one-player page>.png -> notes/small-groups/stats2-*.png
import sys
sys.argv, ARGS = sys.argv[:1], sys.argv[1:]
import stats_mock as O
from mock import *
CAP = 28.3; O.CAP = CAP; O.WORD = ((203,) * 3, (203,) * 3), (0, 0, 0)
WORD = ((250, 250, 250), (228, 228, 228)), (0, 0, 0)
def poly(d, x0, y0, x1, y1, rx, ry, c):
    d.polygon([(cx + rx * np.cos(np.radians(a)), cy + ry * np.sin(np.radians(a))) for cx, cy, a0 in ((x1 - rx, y0 + ry, -90), (x1 - rx, y1 - ry, 0), (x0 + rx, y1 - ry, 90), (x0 + rx, y0 + ry, 180)) for a in range(a0, a0 + 91, 10)], fill=c)
def bar(im, x, y, w, h, gx, gw, gy, gh, p, v, shadow):  # the plate w x h at (x, y); its groove; the line fills it to v
    k = 4; t = Image.new('RGBA', (w * k, (h + shadow) * k), (0, 0, 0, 0)); d = ImageDraw.Draw(t); rx, ry = min(14, h * .6) * k, h * .28 * k
    poly(d, 0, shadow * k, w * k - 1, (h + shadow) * k - 1, rx, ry, (0, 0, 0, 255)); poly(d, 0, 0, w * k - 1, h * k, rx, ry, (81, 81, 81, 255))
    a, b, y0, y1 = gx * k, (gx + gw) * k, gy * k, (gy + gh) * k - 1
    for i in range(int(a), int(b)): q = int(50 - 42 * (i - a) / (b - a)); d.line((i, y0, i, y1), fill=(q, q, q, 255))
    e = a + (b - a) * min(v, 1); full = [min(255, c * 1.04 + 6) for c in M.PCOL[p]]; pale = [c + (255 - c) * .7 for c in full]
    for i in range(int(a), int(e)):
        f = min(1, max(0, ((i - a) / (e - a) - .15) / .6)); col = [m * (1 - f) + n * f for m, n in zip(pale, full)]
        for j in range(int(y0), int(y1) + 1):
            u = (j - y0) / (y1 - y0); s = 1 - .42 * max(0, abs(u - .42) / .58) ** 2.2; t.putpixel((i, j), tuple(int(c * s) for c in col) + (255,))
    t = t.resize((w, h + shadow), Image.LANCZOS); im.alpha_composite(t, (round(x), round(y)))
def word(im, x, cy, s, size, sh=.2):  # slanted, its left foot at x
    sz = SZ(CAP * size); w = int(W(s, sz)) + 60; h = 80; g = Image.new('RGBA', (w, h), (0, 0, 0, 0)); T(g, (20, h // 2), s, sz, WORD, 'lm')
    im.alpha_composite(g.transform((w, h), Image.AFFINE, (1, sh, -sh * h / 2, 0, 1, 0), Image.BICUBIC), (round(x - 20 + 2), round(cy - h / 2)))
def tucked(im, x, y, w, pitch, size, p, q):
    c = CAP * size; ph = round(c * .93); over = round(c * .15); sh = max(2, round(ph * .13))
    for i, (n, v) in enumerate(zip(STATS, stats(q['ch'], q['v']))):
        t = y + i * pitch; py = round(t + c - over); gy = max(over + 1, round(ph * .24)); gh = round(ph * .52)
        bar(im, x, py, w, ph, round(ph * .42), w - 2 * round(ph * .42), gy, gh, p, v, sh); word(im, x + 2, t + c / 2, n, size)
def oneline(im, x, y, w, pitch, size, p, q):
    c = CAP * size; ph = pitch - 5; gx = int(W('Acceleration', SZ(c))) + 17
    for i, (n, v) in enumerate(zip(STATS, stats(q['ch'], q['v']))):
        t = y + i * pitch; gh = round(ph * .5); bar(im, x, t, w, ph, gx, w - gx - 8, round((ph - gh) / 2), gh, p, v, 3); word(im, x + 9, t + ph / 2, n, size)
def two(draw, size, w, pitch):
    im = rosterless(C2, SIDES)
    for p, b in zip((1, 2), SIDES):
        q = WHO[p]; x0, y0, x1, y1 = b; O.frame(im, p, b); ix, iw = x0 + 14, x1 - x0 - 28; dy = y1 - 54; vy = dy - 134; ty = vy - 88
        draw(im, ix + 2, y0 + 54, w, pitch, size, p, q)
        paste(im, MODEL[p], (ix + 2 + w + x1 - 6) / 2 + 2, ty - 26, w=x1 - ix - w - 22)
        titles(im, p, x0 + 6, x1 - 6, ty); vehicles(im, ix, vy, iw, 6, 60, p, q['cls'], q['v'], q['step'] == 'vehicle'); O.foot(im, p, ix, iw, dy)
    return band(im, HINT)
def four(draw, size, pitch):
    im = rosterless(C4, [SIDES[0], SIDES[1]])
    for p, b in zip((1, 2, 3, 4), B4):
        q = WHO[p]; x0, y0, x1, y1 = b; O.frame(im, p, b); ix, iw = x0 + 8, x1 - x0 - 16; dy = y1 - 50
        sy = dy - 6 - 7 * pitch; vy = sy - 8 - 118; ty = vy - 80
        paste(im, MODEL[p], (x0 + x1) / 2, ty - 4, w=iw - 36, h=ty - y0 - 24)
        titles(im, p, x0 + 6, x1 - 6, ty); vehicles(im, ix, vy, iw, 4, 36, p, q['cls'], q['v'], q['step'] == 'vehicle', gap=4)
        draw(im, ix, sy, iw, pitch, size, p, q); O.foot(im, p, ix, iw, dy)
    return band(im, HINT, C4)
def head(o, xy, s, size=24):
    l = Image.new('RGBA', (1900, 60), (0, 0, 0, 0)); T(l, (0, 30), s, SZ(size), M.WHITE, 'lm'); o.paste(l, xy, l)
if __name__ == '__main__':
    a4 = four(tucked, .78, 43); b4 = four(oneline, .66, 37); a2 = two(tucked, .92, 246, 56); old = O.four(True)
    for im, n in ((a4, '4p-1'), (b4, '4p-2'), (a2, '2p-1'), (old, '4p-A')): save(im, 'stats2-%s.png' % n)
    if ARGS:
        g = Image.open(ARGS[0]).convert('RGB').resize((1920, 1080), Image.LANCZOS); H = 60
        o = Image.new('RGB', (1920, 5 * H + 540 + 3 * 1080 + 495), (24, 24, 28)); y = 0
        head(o, (20, y), "The game, one player"); head(o, (1000, y), 'The same parts, all at full size'); o.paste(g.resize((960, 540), Image.LANCZOS), (0, y + H))
        crops = [('The game', g.crop((70, 205, 330, 735))), ('1', a4.convert('RGB').crop((34, 505, 301, 850))), ('2', b4.convert('RGB').crop((34, 545, 301, 850)))]
        for i, (n, c) in enumerate(crops): o.paste(c, (1000 + i * 300, y + H + 40 if i else y + H)); (head(o, (1000 + i * 300, y + H - 14), n, 20) if i else None)
        y += H + 540
        for s, im in (('1 (our pick): words 78% of the game\'s size, on full-width bars', a4), ('2: one line a stat, words 66%', b4), ('1 with 2 players: words 92%', a2)):
            head(o, (20, y), s); o.paste(im.convert('RGB'), (0, y + H)); y += H + 1080
        head(o, (20, y), 'From 3 metres, a 55 inch TV: 1'); head(o, (980, y), 'The one you saw before (A)')
        for x, im in ((20, a4), (980, old)): o.paste(im.convert('RGB').resize((880, 495), Image.LANCZOS), (x, y + H))
        o.save(OUT + 'stats2-compare.png')
