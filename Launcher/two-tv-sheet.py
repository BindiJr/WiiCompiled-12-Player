"""Every way 2 to 12 players can sit at two TVs, as one picture to look over (doc 131).
  mkw_two_tv_layout_tests --list > splits.txt
  python Launcher/two-tv-sheet.py splits.txt sheet.png
Each number is a player's screen (TV 1's players first), a grey box a spare camera, black an empty cell."""
import sys
from PIL import Image, ImageDraw, ImageFont

COLOURS = ["#e8c020", "#3080e0", "#e04040", "#30b050", "#9050d8", "#f08020", "#20b0a0", "#e060a8", "#90c030", "#7088d0", "#b07848", "#58b8e8"]


def font(size):
    for name in ("segoeuib.ttf", "DejaVuSans-Bold.ttf", "Arial Bold.ttf"):
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default()


splits = {}
for line in open(sys.argv[1], encoding="ascii"):
    a, b, *cells = line.split()
    splits.setdefault(int(a) + int(b), []).append((int(a), int(b), [(int(c.split(":")[0]), *map(int, c.split(":")[1].split(","))) for c in cells]))

W, H, GAP, PADX, PADY, LEFT, TOP = 112, 63, 5, 22, 34, 120, 74
across = max(len(v) for v in splits.values())
im = Image.new("RGB", (LEFT + across * (2 * W + GAP + PADX) + 10, TOP + len(splits) * (H + PADY) + 10), "#18181c")
d = ImageDraw.Draw(im)
d.text((20, 16), f"Two TVs: all {sum(map(len, splits.values()))} splits", font=font(28), fill="white")
d.text((420, 24), "number = a player's screen     grey = spare camera     black = empty", font=font(18), fill="#b8b8c0")
for row, players in enumerate(sorted(splits)):
    y = TOP + row * (H + PADY) + 20
    d.text((18, y + 8), str(players), font=font(32), fill="white")
    d.text((62, y + 22), "players", font=font(13), fill="#b8b8c0")
    for k, (a, b, cells) in enumerate(sorted(splits[players], key=lambda s: -s[0])):
        x = LEFT + k * (2 * W + GAP + PADX)
        d.text((x + W + GAP // 2, y - 11), f"{a} and {b}", font=font(14), fill="#d8d8e0", anchor="mm")
        for tv in (0, 1):
            d.rectangle((x + tv * (W + GAP), y, x + tv * (W + GAP) + W, y + H), fill="black", outline="#70707c")
        for player, tv, col, line, cols, rows in cells:
            l, t = x + tv * (W + GAP) + col * W // cols, y + line * H // rows
            r, u = x + tv * (W + GAP) + (col + 1) * W // cols, y + (line + 1) * H // rows
            d.rectangle((l + 1, t + 1, r - 1, u - 1), fill=COLOURS[player - 1] if player else "#55555e")
            if player:
                d.text(((l + r) // 2, (t + u) // 2), str(player), font=font(17), fill="#101014", anchor="mm")
im.save(sys.argv[2])
