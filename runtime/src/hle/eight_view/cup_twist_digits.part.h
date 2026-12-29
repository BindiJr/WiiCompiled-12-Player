// Part of eight_view_mode.cpp: the cup twist count's digits and its "+1" / "-1", in the place number's finish.
// Included once from cup_twist_hud.part.h (after cup_twist_coins.part.h, whose pane helpers it uses), so it is compiled
// in eight_view_mode.cpp. Not a standalone header. docs/8-player/114 section 7.4.
//
// The user's picks: Coin Runners' digit shapes (Dec 24, "B"), finished as the place number is (Dec 29). So:
//   - The shapes: Coin Runners' own pictures, read from the player's disc at run time (Race.szs game_image/timg:
//     tt_mario_battle_font_red_00..05 for the count; for the pop, the sign of tt_red_plus / tt_red_minus (which are "+1"
//     and "-1" whole, at half the digits' detail) beside the digits' own sharper 1; RGB5A3, nothing of the game's in the
//     repo). Of each, only its fill's outline is kept, a little grown: the place number's kind of digit. Their own thick
//     rim, their black lines, their colours and their soft drop shadow are dropped.
//   - The finish: all of it the place number's (tt_multi_position_no_st_64x64_04..09, fitted to their texels), grey,
//     tinted by the lap pane's colours. The fill is one grey (10/15) at every height; what shades it is its see-through,
//     clear at the top and bottom and solid in the middle (kFillAlpha), over whatever is behind. A thin bright rim lies
//     straight on the fill, brightest facing up and left; a thin black outline round that. (1st, 2nd and 3rd have ramps
//     of their own in the colour; 4th to 9th do not.)
//   - The 3D side: down and to the right, 0.091 of the outlined digit's height each way, near black (0.235 facing right
//     or on a diagonal, 0.12 facing down) inside a black line as thin as the outline.
//   - The shadow: the layout's position_sha, the whole picture again in black at alpha 150, 6 units left and 7 down on a
//     digit 51 high. It is as clear as the digit where the fill is, so its lines show in it and through the clear top of the
//     digit (the light facet there). Drawn into the same picture under the digit.
//   - Drawn once per game at the size the lap's digit has on screen (4x supersampled), into one grey IA8 picture of
//     the eight tiles on the system heap; nothing with the twist Off.
//   - Each count and pop gets a picture pane copied from that screen's lap digit (its race_null: material, GX setup),
//     appended to the count's text pane so it moves, scales and pops with it; every frame it takes the lap pane's own
//     colours (its corners' vertex colours and its material colours), so the player's gradient runs top to bottom as on
//     the lap, and the text's alpha (fades, pause). The text itself is kept (the layout's box, the game's pop
//     animation) but drawn clear. Same height on screen as the lap digit (1.5 times it on the compact grids, 8 screens
//     and up, where the lap shrinks to "1/3": cup_twist_hud's kCompactDigits); the count centred under the coins by its
//     ink. The picture is drawn at the size shown.
//   - kArt below names the pictures: another set (say the lap's own tt_d_number_3d_0x) is a change of names there.
namespace {
namespace twist_digits {
using twist_coins::Bytes;

constexpr const char* kArchive = "/Scene/UI/Race.szs";
constexpr uint32_t kTiles = 8, kPlusOne = 6, kMinusOne = 7; // 0-5, "+1", "-1"
constexpr std::array<const char*, kTiles> kArt{
    "game_image/timg/tt_mario_battle_font_red_00.tpl", "game_image/timg/tt_mario_battle_font_red_01.tpl",
    "game_image/timg/tt_mario_battle_font_red_02.tpl", "game_image/timg/tt_mario_battle_font_red_03.tpl",
    "game_image/timg/tt_mario_battle_font_red_04.tpl", "game_image/timg/tt_mario_battle_font_red_05.tpl",
    "game_image/timg/tt_red_plus.tpl",                 "game_image/timg/tt_red_minus.tpl"};

constexpr float kInkSide = 0.12f;                          // the ink's height is the face and this share of it (the size and place shown)
// The place number's finish (tt_multi_position_no_st_64x64_04..09's texels, Dec 29), in outlined digit heights (103 texels).
constexpr float kOutline = 0.030f;                         // the black line round the digit, and round its side
constexpr float kRim = 2.6f / 103.0f;                      // the bright line inside it
constexpr float kSideX = 0.091f, kSideY = 0.091f;          // the 3D side's depth, right and down
constexpr float kSideLit = 0.235f, kSideDown = 0.12f;      // its grey facing right or on a diagonal, and facing down
constexpr float kShadowX = 6.0f / 51.0f, kShadowY = 7.0f / 51.0f; // the shadow, left and down
constexpr float kShadowAlpha = 150.0f / 255.0f;
constexpr float kFillGrey = 10.0f / 15.0f;                 // the fill's grey, the same all over: its shading is its see-through
constexpr float kGlyphGrow = 1.2f;                         // Coin Runners' texels: its fill to the middle of the black line round it
constexpr float kLapInk = 54.0f / 64.0f;                   // the lap digit's ink (face and side): rows 4-57 of its 64
constexpr uint32_t kSuper = 4;

float Smooth(float x, float e0, float e1) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
// The fill's alpha at `t` down the outlined digit: the place number's, every 5 rows of its picture from row 10 to row 110
// (the outlined digit is rows 8.5 to 111.5), in 15ths (its pictures are IA4).
constexpr std::array<float, 21> kFillAlpha{0.0f,  1.5f,  3.25f, 5.75f, 8.25f, 10.75f, 13.0f, 14.2f, 15.0f, 15.0f, 15.0f,
                                           15.0f, 15.0f, 14.3f, 12.9f, 10.5f, 8.0f,   5.5f,  3.3f,  1.0f,  0.0f};
float FillAlpha(float t) {
    const float x = std::clamp((8.5f + 103.0f * t - 10.0f) / 5.0f, 0.0f, static_cast<float>(kFillAlpha.size() - 1));
    const size_t i = std::min(static_cast<size_t>(x), kFillAlpha.size() - 2);
    const float f = x - static_cast<float>(i);
    return (kFillAlpha[i] * (1.0f - f) + kFillAlpha[i + 1] * f) / 15.0f;
}
// The rim's grey for the way its edge faces (nx, ny outward; y down): lit from the upper left.
float RimGrey(float nx, float ny) { return 0.76f + 0.21f * std::max(0.0f, -0.7071f * (nx + ny)); }
// The side's grey for the face edge it comes from, its outward direction (nx, ny; y down): 0 degrees facing right,
// 90 facing down. Lit up to 55 degrees, darkest from 78.
float SideGrey(float nx, float ny) {
    const float deg = std::atan2(ny, nx) * 57.29578f;
    return kSideLit + (kSideDown - kSideLit) * Smooth(deg, 55.0f, 78.0f);
}

// One picture's shape: per texel, solid (its outline, rim and fill), fill and rim, 0 or 1. What is drawn is its fill alone, a
// little grown (`dist`: texels from that shape's edge, inside negative): the place number's kind of digit, which Coin
// Runners put its own thick rim and lines round.
struct Shape {
    uint32_t w = 0, h = 0;
    std::vector<float> solid, fill, rim, dist;
    uint32_t x0 = 0, x1 = 0, y0 = 0, y1 = 0;     // the solid part's box (texels, inclusive)
    float gx0 = 0, gx1 = 0, gy0 = 0, gy1 = 0;    // the drawn shape's box (texel edges)
};
uint16_t Be16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? static_cast<uint16_t>(b[at] << 8 | b[at + 1]) : 0; }

// The solid part's box and the drawn shape's distances, once the masks are set; none when it has no solid part or fill.
std::optional<Shape> Finish(Shape s) {
    const size_t n = size_t(s.w) * s.h;
    const int w = static_cast<int>(s.w), h = static_cast<int>(s.h);
    s.x0 = s.w, s.y0 = s.h, s.x1 = 0, s.y1 = 0;
    int fx0 = w, fx1 = -1, fy0 = h, fy1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t k = size_t(y) * s.w + size_t(x);
            const uint32_t ux = static_cast<uint32_t>(x), uy = static_cast<uint32_t>(y);
            if (s.solid[k] >= 0.5f) {
                s.x0 = std::min(s.x0, ux), s.x1 = std::max(s.x1, ux);
                s.y0 = std::min(s.y0, uy), s.y1 = std::max(s.y1, uy);
            }
            if (s.fill[k] >= 0.5f) fx0 = std::min(fx0, x), fx1 = std::max(fx1, x), fy0 = std::min(fy0, y), fy1 = std::max(fy1, y);
        }
    if (s.x0 > s.x1 || s.y0 > s.y1 || fx0 > fx1) return std::nullopt;
    s.gx0 = static_cast<float>(fx0) - kGlyphGrow, s.gx1 = static_cast<float>(fx1 + 1) + kGlyphGrow;
    s.gy0 = static_cast<float>(fy0) - kGlyphGrow, s.gy1 = static_cast<float>(fy1 + 1) + kGlyphGrow;
    // Exact distances up to kReach texels (all the rim, outline and side's tones need), then softened a little: the texels' steps.
    constexpr int kReach = 9;
    s.dist.assign(n, 0.0f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const bool in = s.fill[size_t(y) * s.w + size_t(x)] >= 0.5f;
            int best = kReach * kReach;
            for (int dy = -kReach; dy <= kReach; ++dy)
                for (int dx = -kReach; dx <= kReach; ++dx) {
                    const int xx = x + dx, yy = y + dy, d = dx * dx + dy * dy;
                    if (d >= best) continue;
                    const bool there = xx >= 0 && yy >= 0 && xx < w && yy < h && s.fill[size_t(yy) * s.w + size_t(xx)] >= 0.5f;
                    if (there != in) best = d;
                }
            s.dist[size_t(y) * s.w + size_t(x)] = (in ? -1.0f : 1.0f) * (std::sqrt(static_cast<float>(best)) - 0.5f) - kGlyphGrow;
        }
    std::vector<float> tmp(n);
    { // (3-texel box blurs, across then down)
        const auto blur = [&](const std::vector<float>& from, std::vector<float>& to, int sx, int sy) {
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    const auto v = [&](int xx, int yy) {
                        return from[size_t(std::clamp(yy, 0, h - 1)) * s.w + size_t(std::clamp(xx, 0, w - 1))];
                    };
                    to[size_t(y) * s.w + size_t(x)] = (v(x - sx, y - sy) + v(x, y) + v(x + sx, y + sy)) / 3.0f;
                }
        };
        blur(s.dist, tmp, 1, 0);
        blur(tmp, s.dist, 0, 1);
    }
    return s;
}
std::optional<Shape> LoadShape(const char* path) {
    const Bytes d = front_end_art::ReadFile(kArchive, path);
    if (d.size() < 0x40 || twist_coins::Be32(d, 0) != 0x0020AF30u) return std::nullopt;
    const uint32_t header = twist_coins::Be32(d, twist_coins::Be32(d, 8));
    Shape s;
    s.h = Be16(d, header), s.w = Be16(d, header + 2);
    const uint32_t format = twist_coins::Be32(d, header + 4), data = twist_coins::Be32(d, header + 8);
    if (format != 5 || s.w == 0 || s.h == 0 || s.w > 512 || s.h > 512) return std::nullopt; // (RGB5A3)
    const size_t n = size_t(s.w) * s.h;
    s.solid.assign(n, 0.0f), s.fill.assign(n, 0.0f), s.rim.assign(n, 0.0f);
    const uint32_t bw = (s.w + 3) / 4, bh = (s.h + 3) / 4;
    for (uint32_t by = 0; by < bh; ++by) {
        for (uint32_t bx = 0; bx < bw; ++bx) {
            for (uint32_t i = 0; i < 16; ++i) {
                const uint32_t x = bx * 4 + i % 4, y = by * 4 + i / 4;
                const size_t at = data + ((size_t(by) * bw + bx) * 16 + i) * 2;
                if (x >= s.w || y >= s.h || at + 2 > d.size()) continue;
                const uint16_t v = Be16(d, at);
                uint32_t r, g, b, a;
                if (v & 0x8000u) {
                    r = ((v >> 10) & 31) * 255 / 31, g = ((v >> 5) & 31) * 255 / 31, b = (v & 31) * 255 / 31, a = 255;
                } else {
                    a = ((v >> 12) & 7) * 255 / 7, r = ((v >> 8) & 15) * 17, g = ((v >> 4) & 15) * 17, b = (v & 15) * 17;
                }
                if (a <= 200) continue; // (clear, or the soft drop shadow)
                const uint32_t hi = std::max({r, g, b}), lo = std::min({r, g, b});
                const size_t k = size_t(y) * s.w + x;
                s.solid[k] = 1.0f;
                if (hi - lo > 25) {
                    s.fill[k] = 1.0f;
                } else if (hi > 95) {
                    s.rim[k] = 1.0f;
                }
            }
        }
    }
    return Finish(std::move(s));
}
// Bilinear, texel centres at i + 0.5; 0 outside.
float At(const Shape& s, const std::vector<float>& m, float x, float y) {
    const float fx = x - 0.5f, fy = y - 0.5f;
    const int ix = static_cast<int>(std::floor(fx)), iy = static_cast<int>(std::floor(fy));
    const float ax = fx - static_cast<float>(ix), ay = fy - static_cast<float>(iy);
    const auto v = [&](int cx, int cy) {
        return cx < 0 || cy < 0 || cx >= static_cast<int>(s.w) || cy >= static_cast<int>(s.h) ? 0.0f : m[size_t(cy) * s.w + size_t(cx)];
    };
    return (v(ix, iy) * (1 - ax) + v(ix + 1, iy) * ax) * (1 - ay) + (v(ix, iy + 1) * (1 - ax) + v(ix + 1, iy + 1) * ax) * ay;
}

// The drawn shape's distance at a point (bilinear; the picture's edge carried on outside it), and the way its edge faces.
float Dist(const Shape& s, float x, float y) {
    return At(s, s.dist, std::clamp(x, 0.5f, static_cast<float>(s.w) - 0.5f), std::clamp(y, 0.5f, static_cast<float>(s.h) - 0.5f));
}
std::pair<float, float> Facing(const Shape& s, float x, float y) {
    const float gx = Dist(s, x + 1.0f, y) - Dist(s, x - 1.0f, y), gy = Dist(s, x, y + 1.0f) - Dist(s, x, y - 1.0f);
    const float len = std::sqrt(gx * gx + gy * gy);
    return len > 1e-4f ? std::pair{gx / len, gy / len} : std::pair{1.0f, 0.0f};
}

// "+1" / "-1": the sign of `art` (tt_red_plus / minus: its left shape, each solid texel going to the nearer of the
// picture's two inner shapes) scaled to `one` (the digits' 1) as much as that picture's own 1 is smaller, and put where it
// sits beside that 1; the 1 is `one` itself.
std::optional<Shape> Signed(const Shape& art, const Shape& one) {
    const uint32_t w = art.w, h = art.h;
    const auto inner = [&](uint32_t x, uint32_t y) { const size_t k = size_t(y) * w + x; return art.fill[k] + art.rim[k] > 0.0f; };
    std::vector<uint32_t> occ(w, 0);
    uint32_t xa = w, xb = 0;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x)
            if (inner(x, y)) ++occ[x], xa = std::min(xa, x), xb = std::max(xb, x);
    if (xa + 12 > xb) return std::nullopt;
    uint32_t mid = xa + 5;
    for (uint32_t x = xa + 5; x < xb - 5; ++x)
        if (occ[x] < occ[mid]) mid = x;
    std::vector<std::pair<int, int>> left, right;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x)
            if (inner(x, y)) (x < mid ? left : right).push_back({static_cast<int>(x), static_cast<int>(y)});
    if (left.empty() || right.empty()) return std::nullopt;
    const auto nearest = [](const std::vector<std::pair<int, int>>& pts, int x, int y) {
        int best = 1 << 30;
        for (const auto& [px, py] : pts) best = std::min(best, (px - x) * (px - x) + (py - y) * (py - y));
        return best;
    };
    Shape sign = art;
    uint32_t sx0 = w, r0 = h, r1 = 0, c0 = w;
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            const size_t k = size_t(y) * w + x;
            if (art.solid[k] < 0.5f) continue;
            const bool isSign = nearest(left, int(x), int(y)) < nearest(right, int(x), int(y));
            if (isSign) {
                sx0 = std::min(sx0, x);
            } else {
                sign.solid[k] = sign.fill[k] = sign.rim[k] = 0.0f;
                r0 = std::min(r0, y), r1 = std::max(r1, y), c0 = std::min(c0, x);
            }
        }
    if (sx0 >= c0 || r0 > r1) return std::nullopt;
    const float k = static_cast<float>(one.y1 - one.y0 + 1) / static_cast<float>(r1 - r0 + 1);
    const uint32_t pad = static_cast<uint32_t>(std::ceil(static_cast<float>(c0 - sx0) * k)) + 4;
    Shape out;
    out.w = one.w + pad, out.h = one.h;
    const size_t n = size_t(out.w) * out.h;
    out.solid.assign(n, 0.0f), out.fill.assign(n, 0.0f), out.rim.assign(n, 0.0f);
    for (uint32_t y = 0; y < out.h; ++y)
        for (uint32_t x = 0; x < out.w; ++x) {
            const size_t o = size_t(y) * out.w + x;
            if (x >= pad && one.solid[size_t(y) * one.w + (x - pad)] >= 0.5f) {
                const size_t q = size_t(y) * one.w + (x - pad);
                out.solid[o] = one.solid[q], out.fill[o] = one.fill[q], out.rim[o] = one.rim[q];
                continue;
            }
            const float sx = static_cast<float>(c0) + (static_cast<float>(x) + 0.5f - static_cast<float>(pad) - static_cast<float>(one.x0)) / k;
            const float sy = static_cast<float>(r0) + (static_cast<float>(y) + 0.5f - static_cast<float>(one.y0)) / k;
            const float oneSolid = x >= pad ? one.solid[size_t(y) * one.w + (x - pad)] : 0.0f;
            out.solid[o] = std::max(oneSolid, At(sign, sign.solid, sx, sy));
            out.fill[o] = std::max(x >= pad ? one.fill[size_t(y) * one.w + (x - pad)] : 0.0f, At(sign, sign.fill, sx, sy));
            out.rim[o] = std::max(x >= pad ? one.rim[size_t(y) * one.w + (x - pad)] : 0.0f, At(sign, sign.rim, sx, sy));
        }
    return Finish(std::move(out));
}

// One tile: grey and alpha, its ink `ph` pixels high (the face and kInkSide), 1 clear pixel round what is drawn.
struct Tile {
    uint32_t w = 0, h = 0;
    float inkH = 0;                 // the ink's height in pixels
    float offX = 0, offY = 0;       // the tile's centre from the ink's (pixels, right and down): the shadow's room
    std::vector<float> grey, alpha;
};
Tile Render(const Shape& s, float ph) {
    // The outlined digit's height and width in texels (hs, ws), its outline and rim.
    const float hs = (s.gy1 - s.gy0) / (1.0f - 2.0f * kOutline), line = kOutline * hs, rim = kRim * hs;
    const float ws = s.gx1 - s.gx0 + 2.0f * line, x0 = s.gx0 - line, y0 = s.gy0 - line;
    const float ex = kSideX * hs, ey = kSideY * hs;
    const float f = ph / (hs * (1.0f + kInkSide)); // pixels a texel
    const float left = std::ceil(kShadowX * hs * f); // the shadow's room, in whole pixels
    Tile t;
    t.w = static_cast<uint32_t>(left + std::ceil((ws + ex) * f)) + 2;
    t.h = static_cast<uint32_t>(std::ceil((hs + ey + kShadowY * hs) * f)) + 2;
    const float inkW = std::ceil((ws + kInkSide * hs) * f);
    t.inkH = std::ceil(hs * (1.0f + kInkSide) * f);
    t.offX = 0.5f * (static_cast<float>(t.w - 2) - inkW) - left;
    t.offY = 0.5f * (static_cast<float>(t.h - 2) - t.inkH);
    t.grey.assign(size_t(t.w) * t.h, 0.0f), t.alpha.assign(size_t(t.w) * t.h, 0.0f);
    // Supersampled: the face first, then the side (the outlined face swept down and right, nearest first), then averaged.
    const uint32_t W = t.w * kSuper, H = t.h * kSuper;
    const float fs = f * static_cast<float>(kSuper); // samples a texel
    const auto srcX = [&](uint32_t X) { return x0 + ((static_cast<float>(X) + 0.5f) / fs - (1.0f + left) / f); };
    const auto srcY = [&](uint32_t Y) { return y0 + ((static_cast<float>(Y) + 0.5f) / fs - 1.0f / f); };
    std::vector<uint8_t> state(size_t(W) * H, 0); // 1 the outline, 2 rim or fill, 3 the side's black line, 4 the side
    std::vector<float> grey(size_t(W) * H, 0.0f), alpha(size_t(W) * H, 1.0f);
    for (uint32_t Y = 0; Y < H; ++Y) {
        for (uint32_t X = 0; X < W; ++X) {
            const float x = srcX(X), y = srcY(Y), d = Dist(s, x, y);
            if (d > line) continue;
            const size_t k = size_t(Y) * W + X;
            state[k] = d > 0.0f ? 1 : 2;
            if (d > 0.0f) continue;
            if (d > -rim) {
                const auto [nx, ny] = Facing(s, x, y);
                grey[k] = RimGrey(nx, ny);
            } else {
                grey[k] = kFillGrey;
                alpha[k] = FillAlpha((y - y0) / hs);
            }
        }
    }
    // (The side with its line is the outlined face swept; inside the line, the face without its outline swept.)
    const uint32_t steps = std::clamp(static_cast<uint32_t>(std::ceil(std::max(ex, ey) * fs)), 2u, 512u);
    for (uint32_t j = 1; j <= steps; ++j) {
        const float d = static_cast<float>(j) / static_cast<float>(steps);
        const uint32_t dx = static_cast<uint32_t>(std::lround(d * ex * fs)), dy = static_cast<uint32_t>(std::lround(d * ey * fs));
        for (uint32_t Y = dy; Y < H; ++Y) {
            for (uint32_t X = dx; X < W; ++X) {
                const size_t k = size_t(Y) * W + X;
                const uint8_t from = state[size_t(Y - dy) * W + (X - dx)];
                if (state[k] == 1 || state[k] == 2 || state[k] == 4 || (from != 1 && from != 2)) continue;
                state[k] = 3;
                if (from != 2) continue;
                const auto [nx, ny] = Facing(s, srcX(X - dx), srcY(Y - dy)); // (its tone from the edge it comes from)
                state[k] = 4;
                grey[k] = SideGrey(nx, ny);
            }
        }
    }
    // The shadow: the digit's own alpha moved left and down, in black under it (so as clear as the fill inside its lines).
    const uint32_t shadowX = static_cast<uint32_t>(std::lround(kShadowX * hs * fs)), shadowY = static_cast<uint32_t>(std::lround(kShadowY * hs * fs));
    const auto shadow = [&](uint32_t X, uint32_t Y) {
        if (X + shadowX >= W || Y < shadowY) return 0.0f;
        const size_t k = size_t(Y - shadowY) * W + (X + shadowX);
        return state[k] == 0 ? 0.0f : kShadowAlpha * alpha[k];
    };
    for (uint32_t py = 0; py < t.h; ++py) {
        for (uint32_t px = 0; px < t.w; ++px) {
            float sum = 0.0f, cover = 0.0f;
            for (uint32_t sy = 0; sy < kSuper; ++sy) {
                for (uint32_t sx = 0; sx < kSuper; ++sx) {
                    const uint32_t X = px * kSuper + sx, Y = py * kSuper + sy;
                    const size_t k = size_t(Y) * W + X;
                    const float a = state[k] == 0 ? 0.0f : alpha[k];
                    sum += grey[k] * a;
                    cover += a + shadow(X, Y) * (1.0f - a);
                }
            }
            const size_t k = size_t(py) * t.w + px;
            t.alpha[k] = cover / static_cast<float>(kSuper * kSuper);
            t.grey[k] = cover > 0.0f ? sum / cover : 0.0f;
        }
    }
    return t;
}

// The eight tiles one above the other in guest memory (IA8: 4x4 tiles of alpha, intensity); in two columns of four when one
// would be taller than a GX texture can be (2 players at 1080p: 1056, which wrapped to 32 and drew a black bar).
constexpr uint32_t kMaxTexSide = 1024;
struct Atlas {
    uint32_t image = 0, w = 0, h = 0;
    float ph = 0;                       // the tiles' ink height in pixels
    struct Slot {
        uint32_t x = 0, y = 0, w = 0, h = 0; // texels, all that is drawn and 1 clear texel round it
        float inkH = 0, offX = 0, offY = 0;  // as Tile's
    };
    std::array<Slot, kTiles> slots{};
};
std::vector<Atlas> g_atlases; // by size (a few at most: the sizes a game's player counts need)
bool g_failed = false;
std::array<std::optional<Shape>, kTiles> g_shapes;

// The atlas for an ink height of `ph` pixels (made once per size, within 12% of it; at most 4 sizes a game).
const Atlas* AtlasFor(CpuContext* ctx, float ph) {
    ph = std::clamp(ph, 16.0f, 128.0f);
    const Atlas* best = nullptr;
    for (const Atlas& a : g_atlases) {
        if (best == nullptr || std::fabs(a.ph - ph) < std::fabs(best->ph - ph)) best = &a;
    }
    if (best != nullptr && (std::fabs(best->ph - ph) <= 0.12f * ph || g_atlases.size() >= 4 || g_failed)) return best;
    if (g_failed) return nullptr;
    const auto t0 = std::chrono::steady_clock::now();
    for (uint32_t i = 0; i < kTiles; ++i) {
        if (!g_shapes[i]) {
            g_shapes[i] = LoadShape(kArt[i]);
            if (g_shapes[i] && (i == kPlusOne || i == kMinusOne) && g_shapes[1]) g_shapes[i] = Signed(*g_shapes[i], *g_shapes[1]);
        }
        if (!g_shapes[i]) {
            RT_LOGF("cup-twist", "digits: %s not read from the disc (or not RGB5A3): the game's own text%c", kArt[i], 10);
            g_failed = true;
            return best;
        }
    }
    std::array<Tile, kTiles> tiles;
    Atlas a;
    a.ph = ph;
    uint32_t w = 0, h = 0, column = 0;
    for (uint32_t i = 0; i < kTiles; ++i) {
        tiles[i] = Render(*g_shapes[i], ph);
        column += tiles[i].h + 2;
    }
    const uint32_t perColumn = column > kMaxTexSide ? kTiles / 2 : kTiles;
    for (uint32_t i = 0, x = 0, y = 0; i < kTiles; ++i) {
        if (i != 0 && i % perColumn == 0) x = w + 2, y = 0;
        a.slots[i] = {x, y, tiles[i].w, tiles[i].h, tiles[i].inkH, tiles[i].offX, tiles[i].offY};
        w = std::max(w, x + tiles[i].w);
        y += tiles[i].h + 2;
        h = std::max(h, y);
    }
    w = (w + 3) & ~3u;
    h = (h + 3) & ~3u;
    const uint32_t bytes = w * h * 2;
    const uint32_t heap = twist_coins::SystemHeap(ctx);
    const uint32_t room = IsGuestPointer(heap) && (Memory::Read16(heap + 28) & 1u) == 0 ? twist_coins::HeapCall(ctx, heap, 36, 4) : 0u;
    const uint32_t image = room > bytes * 2 ? twist_coins::HeapAlloc(ctx, heap, bytes, 32) : 0u;
    if (image == 0) {
        RT_LOGF("cup-twist", "digits: no room for the digits' picture (%u bytes, %u free on the system heap %08X)%c", bytes, room, heap, 10);
        g_failed = true;
        return best;
    }
    std::vector<uint8_t> tex(bytes, 0);
    for (uint32_t i = 0; i < kTiles; ++i) {
        const Tile& t = tiles[i];
        for (uint32_t yy = 0; yy < t.h; ++yy) {
            for (uint32_t xx = 0; xx < t.w; ++xx) {
                const uint32_t X = a.slots[i].x + xx, Y = a.slots[i].y + yy;
                const size_t at = ((size_t(Y / 4) * (w / 4) + X / 4) * 16 + (Y % 4) * 4 + X % 4) * 2;
                const size_t k = size_t(yy) * t.w + xx;
                tex[at] = static_cast<uint8_t>(std::lround(std::clamp(t.alpha[k], 0.0f, 1.0f) * 255.0f));
                tex[at + 1] = static_cast<uint8_t>(std::lround(std::clamp(t.grey[k], 0.0f, 1.0f) * 255.0f));
            }
        }
    }
    for (uint32_t i = 0; i < bytes; ++i) Memory::Write8(image + i, tex[i]);
    a.image = image, a.w = w, a.h = h;
    g_atlases.push_back(a);
    RT_LOGF("cup-twist", "digits: 0-5, +1 and -1 drawn from Coin Runners' pictures at %.0f px: %ux%u texels, %u bytes at %08X (%.0f ms)%c", ph, w, h,
            bytes, image, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), 10);
    return &g_atlases.back();
}

// ---- the panes ----
constexpr const char* kPaneName = "twist_digit";
constexpr uint32_t kGlbMtx = 0x84;     // nw4r::lyt::Pane: its global matrix (3x4 floats, row by row)
constexpr uint32_t kGlbAlpha = 0xB9;
constexpr uint32_t kMatColours = 0x10, kMatColoursSize = 0x28; // Material: its 3 TEV colours (s10) and 4 constant colours
struct Mtx2 {
    float a = 1, b = 0, tx = 0, c = 0, d = 1, ty = 0; // x' = a x + b y + tx, y' = c x + d y + ty
};
Mtx2 Glb(uint32_t pane) {
    Mtx2 m;
    m.a = Memory::ReadFloat32(pane + kGlbMtx + 0), m.b = Memory::ReadFloat32(pane + kGlbMtx + 4), m.tx = Memory::ReadFloat32(pane + kGlbMtx + 12);
    m.c = Memory::ReadFloat32(pane + kGlbMtx + 16), m.d = Memory::ReadFloat32(pane + kGlbMtx + 20), m.ty = Memory::ReadFloat32(pane + kGlbMtx + 28);
    return m;
}
float ScaleY(const Mtx2& m) { return std::sqrt(m.b * m.b + m.d * m.d); }
// A global point in `m`'s local units.
void ToLocal(const Mtx2& m, float gx, float gy, float& x, float& y) {
    const float det = m.a * m.d - m.b * m.c;
    if (std::fabs(det) < 1e-9f) {
        x = y = 0.0f;
        return;
    }
    const float dx = gx - m.tx, dy = gy - m.ty;
    x = (m.d * dx - m.b * dy) / det;
    y = (-m.c * dx + m.a * dy) / det;
}
// The centre of a pane's box in its own units (its origin per its base position: +0xBA, 3 across x 3 down).
void BoxCentre(uint32_t pane, float& x, float& y) {
    const uint32_t base = Memory::Read8(pane + 0xBA);
    const float w = Pane(pane).Width().Get(), h = Pane(pane).Height().Get();
    x = (base % 3 == 0) ? 0.5f * w : (base % 3 == 2) ? -0.5f * w : 0.0f;
    y = (base / 3 == 0) ? -0.5f * h : (base / 3 == 2) ? 0.5f * h : 0.0f;
}
bool ChainVisible(uint32_t pane) {
    for (uint32_t p = pane, i = 0; IsGuestPointer(p) && i < 12; p = Memory::Read32(p + 0x0C), ++i) {
        if ((Pane(p).Flags().Get() & Pane::kFlagVisible) == 0) return false;
    }
    return true;
}

std::map<uint32_t, uint32_t> g_panes;   // by control: its digit pane
std::array<float, kMaxScreens> g_countH{}, g_countTextH{}; // per screen: the count's digit and text heights (global units)

// Before `ctrl` draws: its text pane `text` shown as `tile` in the lap's finish, coloured as `lap` (that screen's lap
// digit, its race_null picture), `scale` times the lap digit's height. `centreX`: a global x to centre on (the coins),
// else NaN. `owner` the screen, `pop` for the "+1" / "-1". False (the text left as the game draws it) when the digits
// can't be shown.
bool Show(CpuContext* ctx, uint32_t ctrl, uint32_t text, uint32_t lap, uint32_t tile, float centreX, size_t owner, bool pop, float scale) {
    if (!IsGuestPointer(text) || !IsGuestPointer(lap) || KindOf(lap) != PaneKind::Picture || tile >= kTiles || owner >= kMaxScreens) return false;
    // The size: the lap digit's ink on screen; the pop as much smaller as its text is than the count's.
    const Mtx2 lapM = Glb(lap), textM = Glb(text);
    const float lapH = kLapInk * Pane(lap).Height().Get() * ScaleY(lapM) * scale;
    float h = lapH;
    if (pop) {
        const float popTextH = Memory::ReadFloat32(text + kTextBoxFontH) * ScaleY(textM);
        if (g_countH[owner] <= 0.0f || g_countTextH[owner] <= 0.0f) return false; // (the count first)
        h = g_countH[owner] * popTextH / g_countTextH[owner];
    } else {
        g_countH[owner] = lapH;
        g_countTextH[owner] = Memory::ReadFloat32(text + kTextBoxFontH) * ScaleY(textM);
    }
    if (!(h > 0.0f) || ScaleY(textM) <= 1e-6f) return false;
    uint32_t sw = 0, sh = 0;
    AuroraGetSurfaceSize(&sw, &sh);
    const Atlas* atlas = AtlasFor(ctx, g_countH[owner] * static_cast<float>(sh != 0 ? sh : 1080u) / 456.0f);
    if (atlas == nullptr) return false;
    uint32_t& pane = g_panes[ctrl];
    const auto named = [](uint32_t p) {
        for (uint32_t i = 0; kPaneName[i] != 0; ++i) {
            if (Memory::Read8(p + 0xBC + i) != static_cast<uint8_t>(kPaneName[i])) return false;
        }
        return true;
    };
    if (pane != 0 && (Memory::Read32(pane + 0x0C) != text || !named(pane))) pane = 0; // (its layout gone)
    if (pane == 0) {
        pane = twist_coins::MakePicture(ctx, ctrl, text, lap, atlas->image, atlas->w, atlas->h, 3 /*IA8*/, kPaneName, true);
        RT_LOGF("cup-twist", "digits: pane %08X on %s %08X (from the lap's %08X)%c", pane, pop ? "pop" : "count", ctrl, lap, 10);
        if (pane == 0) return false;
    }
    // The texture (the atlas for this size may be a new one).
    const uint32_t gx = Memory::Read32(Memory::Read32(pane + 0x28) + twist_coins::kMatGxMem);
    if (IsGuestPointer(gx) && Memory::Read32(gx) != atlas->image) {
        Memory::Write32(gx + 0x00, atlas->image);
        Memory::Write16(gx + 0x08, static_cast<uint16_t>(atlas->w));
        Memory::Write16(gx + 0x0A, static_cast<uint16_t>(atlas->h));
    }
    // The lap's colours: its corners and its material's.
    for (uint32_t i = 0; i < 16; i += 4) Memory::Write32(pane + twist_coins::kPicVtxColours + i, Memory::Read32(lap + twist_coins::kPicVtxColours + i));
    const uint32_t lapMat = Memory::Read32(lap + 0x28), mat = Memory::Read32(pane + 0x28);
    if (IsGuestPointer(lapMat) && IsGuestPointer(mat)) twist_coins::Copy(mat + kMatColours, lapMat + kMatColours, kMatColoursSize);
    // Size and place, in the text's units: `h` high, centred on the text's box (across: on `centreX` when given).
    const Atlas::Slot& s = atlas->slots[tile];
    const float unit = h / s.inkH / ScaleY(textM); // text units a texel
    float cx = 0.0f, cy = 0.0f;
    BoxCentre(text, cx, cy);
    if (!std::isnan(centreX)) {
        const float gy = textM.c * cx + textM.d * cy + textM.ty;
        float lx = 0.0f, ly = 0.0f;
        ToLocal(textM, centreX, gy, lx, ly);
        cx = lx;
    }
    Pane p(pane);
    p.Width().Set(static_cast<float>(s.w) * unit);
    p.Height().Set(static_cast<float>(s.h) * unit);
    p.TransX().Set(cx + s.offX * unit);
    p.TransY().Set(cy - s.offY * unit);
    p.ScaleX().Set(1.0f);
    p.ScaleY().Set(1.0f);
    const uint32_t tc = Memory::Read32(pane + twist_coins::kPicTexCoords + 4);
    const float u0 = static_cast<float>(s.x) / atlas->w, u1 = static_cast<float>(s.x + s.w) / atlas->w;
    const float v0 = static_cast<float>(s.y) / atlas->h, v1 = static_cast<float>(s.y + s.h) / atlas->h;
    const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
    for (uint32_t i = 0; i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
    // Shown as the text is, with its alpha (written to the pane's global alpha too: this frame's is already worked out).
    const bool shown = ChainVisible(text);
    p.Flags().Set(static_cast<uint8_t>(shown ? (p.Flags().Get() | Pane::kFlagVisible) : (p.Flags().Get() & ~Pane::kFlagVisible)));
    p.Alpha().Set(255);
    Memory::Write8(pane + kGlbAlpha, Memory::Read8(text + kGlbAlpha));
    // The text drawn clear (the glyph drawer multiplies its colour's alpha in).
    Memory::Write32(text + kTextBoxColorTop, Memory::Read32(text + kTextBoxColorTop) & 0xFFFFFF00u);
    Memory::Write32(text + kTextBoxColorBottom, Memory::Read32(text + kTextBoxColorBottom) & 0xFFFFFF00u);
    return true;
}
void Forget(uint32_t ctrl) { g_panes.erase(ctrl); }
} // namespace twist_digits
} // namespace
