"""Any-shape mockups (doc 40 4y): the real 16:9 page pieces (captured RmlUi layer) rearranged over the game layer
captured at each window shape. Page is 1080 dp tall at every shape; width = 1080 * aspect."""
import os
from PIL import Image, ImageDraw

D = 'D:/mariokart_8_player/menu-res-fixes-out/shapes'
OUT = os.path.join(D, 'mock')
os.makedirs(OUT, exist_ok=True)


def layer(page):
    rgb = Image.open(f'{D}/s169/fe-{page}-rml.bmp').convert('RGB')
    a = Image.open(f'{D}/s169/fe-{page}-rml-alpha.bmp').convert('L')
    rgb.putalpha(a)
    return rgb


def game(page, W):
    src = {1440: 's169', 2520: 's219', 3840: 's329', 1920: 's169'}[W]
    return Image.open(f'{D}/{src}/fe-{page}.bmp').convert('RGB').resize((W, 1080), Image.LANCZOS).convert('RGBA')


def put(dst, src, box, at, scale=1.0):
    piece = src.crop(box)
    if scale != 1.0:
        piece = piece.resize((round(piece.width * scale), round(piece.height * scale)), Image.LANCZOS)
    dst.alpha_composite(piece, (round(at[0]), round(at[1])))


def chrome(dst, L, W, band_box):
    """Title top-left, Back bottom-left, the help line bottom-right (shrunk only if it would meet Back)."""
    put(dst, L, (86, 40, 620, 115), (86, 40))
    put(dst, L, (128, 932, 452, 1024), (128, 932))
    bw = band_box[2] - band_box[0]
    room = W - 90 - 480
    s = min(1.0, room / bw)
    put(dst, L, band_box, (W - 90 - bw * s, band_box[1] + (1 - s) * 35), s)


CARD_W, CARD_H = 184, 376
def card_box(p):  # P1..P12 in the 16:9 capture
    i = p - 1
    side, rest = divmod(i, 6)
    row, col = divmod(rest, 3)
    x = (26 if side == 0 else 1326) + col * 190
    y = 144 + row * 381
    return (x, y, x + CARD_W, y + CARD_H)

def tile_box(i):  # the 24 character tiles, 6 x 4, with the number tags above
    r, c = divmod(i, 6)
    x = 616 + c * 114.4
    y = 201 + r * 124
    return (round(x), round(y), round(x + 116), round(y + 128))

OUTFITS = (618, 708, 1302, 832)


def chars(W):
    L, im = layer('chars'), game('chars', W)
    chrome(im, L, W, (820, 928, 1832, 1002))
    if W == 1440:  # 4:3: the content between the bands as one block at 0.75, centred in the band area
        s = 1340 / 1864
        block = L.crop((26, 140, 1890, 902))
        block = block.resize((round(block.width * s), round(block.height * s)), Image.LANCZOS)
        im.alpha_composite(block, ((W - block.width) // 2, 140 + (762 - block.height) // 2))
        return im
    gap = (W - 2 * 570 - (684 if W < 3000 else 12 * 114.4)) / 4
    left = gap
    for p in range(1, 7):
        b = card_box(p); i = p - 1; row, col = divmod(i, 3)
        put(im, L, b, (left + col * 190, 144 + row * 381))
    right = W - gap - 570
    for p in range(7, 13):
        b = card_box(p); i = p - 7; row, col = divmod(i, 3)
        put(im, L, b, (right + col * 190, 144 + row * 381))
    if W < 3000:  # 21:9: the grid as it is, centred; the gaps share the extra width
        gx = (W - 684) / 2
        for i in range(24):
            b = tile_box(i); r, c = divmod(i, 6)
            put(im, L, b, (gx + c * 114.4, 201 + r * 124))
        put(im, L, OUTFITS, (gx + 2, 708))
    else:  # 32:9: twelve columns, two rows; the outfits under them
        gx = (W - 12 * 114.4) / 2
        for i in range(24):
            b = tile_box(i); r, c = divmod(i, 12)
            put(im, L, b, (gx + c * 114.4, 300 + r * 124))
        put(im, L, OUTFITS, ((W - 684) / 2, 300 + 2 * 124 + 20))
    return im


def courses(W):
    L, im = layer('courses'), game('courses', W)
    put(im, L, (86, 44, 290, 103), (86, 44))
    tb = (1072, 44, 1876, 103)
    put(im, L, tb, (W - 44 - (tb[2] - tb[0]), 44))
    put(im, L, (128, 932, 452, 1024), (128, 932))
    band = (526, 932, 1826, 1000)
    bw = band[2] - band[0]; s = min(1.0, (W - 90 - 480) / bw)
    put(im, L, band, (W - 90 - bw * s, band[1] + (1 - s) * 34), s)
    col = lambda c: (34 + c * 232, 97, 34 + c * 232 + 230, 584)
    preview, lists = (32, 598, 444, 822), [(454, 598, 1154, 848), (1178, 598, 1878, 848)]
    if W == 1440:
        s = 1340 / 1846
        block = L.crop((32, 97, 1878, 848))
        block = block.resize((round(block.width * s), round(block.height * s)), Image.LANCZOS)
        im.alpha_composite(block, ((W - block.width) // 2, 140 + (770 - block.height) // 2))
        return im
    if W < 3000:  # 21:9: the cup columns spread; the vote panel spread the same way
        pitch = (W - 68 - 230) / 7
        for c in range(8):
            put(im, L, col(c), (34 + c * pitch, 97))
        put(im, L, preview, (34, 598))
        put(im, L, lists[0], (34 + 412 + (W - 68 - 412 - 1400) / 2 * 0.5, 598))
        put(im, L, lists[1], (W - 34 - 700, 598))
        return im
    # 32:9: the cups on the left two thirds, the vote panel a column on the right (preview, then both lists)
    gridW = 8 * 232
    gx = 120
    for c in range(8):
        put(im, L, col(c), (gx + c * 260, 200))
    px = gx + 8 * 260 + 140
    put(im, L, preview, (px + (700 - 412) / 2, 130))
    put(im, L, lists[0], (px, 370))
    put(im, L, lists[1], (px, 370 + 6 * 40 + 20))
    return im


shapes = [(1440, '4-3'), (2520, '21-9'), (3840, '32-9')]
for page, fn in (('chars', chars), ('courses', courses)):
    for W, name in shapes:
        im = fn(W).convert('RGB')
        im.save(f'{OUT}/{page}-{name}.png')
        im.resize((W // 2, 540), Image.LANCZOS).save(f'{OUT}/{page}-{name}-half.png')
print('ok')
