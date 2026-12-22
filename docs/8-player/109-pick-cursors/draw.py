# Doc 109 mockups: players on one character card (Characters & Vehicles, 6 x 4 roster), at the page's true sizes
# (1080-line dp: cards 106 x 116, pitch 114 x 124, picture 80 x 80). Usage: python pick_cursors.py <capture.png> <outdir>
import sys, os
from PIL import Image, ImageDraw, ImageFont

CAP, OUT = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)
COL = [(240, 200, 0), (20, 130, 240), (225, 30, 30), (40, 190, 70), (150, 70, 255), (255, 130, 0),
       (0, 190, 160), (255, 80, 170), (150, 90, 40), (170, 240, 30), (235, 235, 240), (110, 110, 125)]
W, H, PX, PY = 106, 116, 114, 124
BG = (18, 18, 22)


def font(size):
    for f in ["C:/Windows/Fonts/arialbd.ttf", "arialbd.ttf"]:
        try:
            return ImageFont.truetype(f, size)
        except OSError:
            pass
    return ImageFont.load_default()


# The faces: crops of the page's own cards from a capture (the composite of fe-chars, 892 wide for 1920).
cap = Image.open(CAP).convert("RGB")
kx, ky = cap.width / 1920.0, cap.height / 1080.0
faces = []
for i in range(9):
    x, y = 622 + (i % 6) * PX + 13, 217 + (i // 6) * PY + 18
    # (the capture's grid is at the page's place: crop the picture and bring it to 80 x 80)
    faces.append(cap.crop((int(x * kx), int(y * ky), int((x + 80) * kx), int((y + 80) * ky))).resize((80, 80), Image.LANCZOS))


def card(d, img, x, y, lit=None):
    d.rectangle((x, y, x + W - 1, y + H - 1), fill=(34, 34, 40), outline=(70, 70, 78), width=1)
    if lit is not None:  # the card light: a wash of the colour
        ov = Image.new("RGBA", (W, H), lit + (60,))
        img.paste(ov, (x, y), ov)


def tag(d, x, y, w, h, c, text, size, locked=False, more=False):
    fill = (60, 60, 68) if more else c
    d.rounded_rectangle((x, y, x + w, y + h), radius=5, fill=fill, outline=(255, 255, 255) if locked else (20, 20, 20),
                        width=3 if locked else 2)
    f = font(size)
    tw = d.textlength(text, font=f)
    d.text((x + (w - tw) / 2, y + (h - size) / 2 - 2), text, font=f, fill=(255, 255, 255) if sum(fill) < 600 else (20, 20, 20))


def neighbourhood(draw_on_centre, title):
    # 3 x 2 cards; the middle top card holds the players.
    img = Image.new("RGB", (3 * PX + 40, 2 * PY + 70), BG)
    d = ImageDraw.Draw(img)
    for i in range(6):
        x, y = 20 + (i % 3) * PX, 44 + (i // 3) * PY
        card(d, img, x, y)
        img.paste(faces[i], (x + 13, y + 18))
    draw_on_centre(img, d, 20 + PX, 44)
    d.text((20, 10), title, font=font(18), fill=(230, 230, 230))
    return img


def frame_segments(d, x, y, players, width=4):
    # The card's outline split into len(players) equal runs, clockwise from the top left, each in a player's colour.
    pts = []
    per = 2 * (W + H)
    n = len(players)
    for s, p in enumerate(players):
        a, b = per * s / n, per * (s + 1) / n
        t = a
        while t < b:
            step = min(b, t + 1)
            def at(u):
                if u < W: return (x + u, y)
                u -= W
                if u < H: return (x + W, y + u)
                u -= H
                if u < W: return (x + W - u, y + H)
                return (x, y + H - (u - W))
            d.line([at(t), at(step)], fill=COL[p], width=width)
            t = step


# Option A: a split frame and numbered tabs on the top edge (4 fit; past 4: 3 and "+N").
def opt_a(players, picked=()):
    def f(img, d, x, y):
        frame_segments(d, x - 2, y - 2, players)
        shown = players if len(players) <= 4 else players[:3]
        tw = 26
        x0 = x + (W - tw * (len(shown) + (1 if len(players) > 4 else 0))) // 2
        for j, p in enumerate(shown):
            tag(d, x0 + j * tw, y - 13, tw - 2, 24, COL[p], str(p + 1), 18, locked=p in picked)
        if len(players) > 4:
            tag(d, x0 + 3 * tw, y - 13, tw + 8, 24, None, "+%d" % (len(players) - 3), 16, more=True)
    return f


# Option B: corner tags (P-numbers in the four corners; past 4: the fourth corner "+N"); the frame in the first's colour.
def opt_b(players, picked=()):
    def f(img, d, x, y):
        d.rectangle((x - 2, y - 2, x + W + 1, y + H + 1), outline=COL[players[0]], width=4)
        corners = [(x - 6, y - 8), (x + W - 40, y - 8), (x - 6, y + H - 18), (x + W - 40, y + H - 18)]
        shown = players if len(players) <= 4 else players[:3]
        for j, p in enumerate(shown):
            tag(d, *corners[j], 46, 26, COL[p], "P%d" % (p + 1), 18, locked=p in picked)
        if len(players) > 4:
            tag(d, *corners[3], 46, 26, None, "+%d" % (len(players) - 3), 18, more=True)
    return f


# Option C: one badge, the count in a ring split into the players' colours; one player: their tag.
def opt_c(players, picked=()):
    def f(img, d, x, y):
        d.rectangle((x - 2, y - 2, x + W + 1, y + H + 1), outline=COL[players[-1]], width=4)
        if len(players) == 1:
            p = players[0]
            tag(d, x + W - 44, y + H - 20, 50, 26, COL[p], "P%d" % (p + 1), 18, locked=p in picked)
            return
        cx, cy, r = x + W - 6, y + H - 6, 22
        n = len(players)
        for j, p in enumerate(players):
            d.pieslice((cx - r, cy - r, cx + r, cy + r), -90 + 360 * j / n, -90 + 360 * (j + 1) / n, fill=COL[p])
        d.ellipse((cx - r + 6, cy - r + 6, cx + r - 6, cy + r - 6), fill=(20, 20, 24))
        f2 = font(16)
        t = "%d" % n
        d.text((cx - d.textlength(t, font=f2) / 2, cy - 9), t, font=f2, fill=(255, 255, 255))
    return f


# Today: the mini tag (50 x 26) at the top left, stacked down (up to 4), the card washed in the first's colour,
# and nothing once a player has picked.
def today(players, picked=()):
    def f(img, d, x, y):
        choosing = [p for p in players if p not in picked]
        if choosing:
            ov = Image.new("RGBA", (W, H), COL[choosing[0]] + (60,))
            img.paste(ov, (x, y), ov)
        for j, p in enumerate(choosing[:4]):
            tag(d, x + 3, y + 3 + j * 27, 50, 26, COL[p], "P%d" % (p + 1), 18)
    return f


cases = [("1", [0]), ("4", [0, 3, 6, 9]), ("12", list(range(12)))]
for name, fn in [("today", today), ("A", opt_a), ("B", opt_b), ("C", opt_c)]:
    tiles = [neighbourhood(fn(pl), "%s players on one card" % n if n != "1" else "1 player on a card") for n, pl in cases]
    # and one with two of four having picked (white-edged tags): the "selected" state
    tiles.append(neighbourhood(fn([0, 3, 6, 9], picked=(0, 6)), "4 on it, P1 and P7 picked"))
    out = Image.new("RGB", (sum(t.width for t in tiles) + 10 * (len(tiles) - 1), tiles[0].height), (8, 8, 10))
    xx = 0
    for t in tiles:
        out.paste(t, (xx, 0))
        xx += t.width + 10
    out.save(os.path.join(OUT, "%s.png" % name))
    out.resize((out.width * 2, out.height * 2), Image.NEAREST).save(os.path.join(OUT, "%s-x2.png" % name))
print("ok")
