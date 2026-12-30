// Part of eight_view_mode.cpp: the race HUD for small screens (5 players and up; docs/8-player/128-small-screen-hud.md).
// Included once from cup_twist_hud.part.h (after cup_twist_digits.part.h, whose pane helpers it uses), so it is compiled
// in eight_view_mode.cpp. Not a standalone header.
//
// The game's split-screen numbers are see-through with a see-through shadow; in a 480x360 panel that turns to mud (user,
// Dec 29). Here the place, the lap counter, the cup twist's count and the item window's frame are drawn from the game's
// ONE-PLAYER place numbers, which are solid, in each player's own HUD colour:
//   - The pictures (tt_position_no_st_64x64_01..12, RGB5A3) are read from the player's disc at run time; nothing of the
//     game's is in the repo. Their brightness becomes the player's colour: dark parts a dark shade of it, bright parts the
//     full colour, highlights towards white. Everything inside the outline is solid, and a thin black edge goes round it.
//   - The digits for the lap and the count are those pictures' own faces (cut at their black outlines, so without "st" and
//     "th"), given the pictures' black outline and side again. The slash, plus and minus aren't among them: drawn in the
//     same finish.
//   - Two layers a picture: the shade (grey, times the player's colour) and the highlights (white, over it), so one sheet
//     serves every player. Drawn once per size, on the system heap; each shown by two panes copied from the game's own,
//     hung on the game's pane, so they slide, pop, fade and pause with it. The game's own picture is drawn clear.
//   - Which number to show is read from the picture the game has set (its texels compared once with the disc's), so it
//     changes when the game's does, in the language the game shows.
// Kill switch MKW_SMALL_HUD=0. Test: MKW_TEST_SMALL_HUD_FROM=3 (or 4) turns it on from that many players.
namespace {
namespace small_hud {
using twist_coins::Bytes;

int From() { // the fewest players it is on for (0 = never)
    static const int from = [] {
        const char* v = EnvSwitches::Get("MKW_SMALL_HUD");
        if (v != nullptr && v[0] == '0') return 0;
        const char* t = EnvSwitches::Get("MKW_TEST_SMALL_HUD_FROM");
        const int n = t != nullptr ? std::atoi(t) : 0;
        return n == 3 || n == 4 ? n : static_cast<int>(kNativeLocals) + 1;
    }();
    return from;
}

// ---- the art ----
// A picture in texels: `l` its brightness (0-1), `m` 1 where it is solid.
struct Art {
    int w = 0, h = 0;
    std::vector<float> l, m;
    float L(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : l[size_t(y) * size_t(w) + size_t(x)]; }
    float M(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : m[size_t(y) * size_t(w) + size_t(x)]; }
    void Size(int ww, int hh) {
        w = ww, h = hh;
        l.assign(size_t(w) * size_t(h), 0.0f), m.assign(size_t(w) * size_t(h), 0.0f);
    }
};
constexpr float kFaceLevel = 0.33f; // a face is brighter than this, the outline and the side darker

// The archives' language letters, and how each names its place numbers: one player's, and the split screens'.
struct Language {
    char letter;
    const char* one;
    const char* split;
};
constexpr const char* kTt = "game_image/timg/tt_position_no_st_64x64_%02u.tpl";
constexpr const char* kTtSplit = "game_image/timg/tt_multi_position_no_st_64x64_%02u.tpl";
constexpr Language kLanguages[] = {
    {'U', kTt, kTtSplit}, {'E', kTt, kTtSplit}, {'J', kTt, kTtSplit}, {'G', kTt, kTtSplit}, {'I', kTt, kTtSplit},
    {'Q', "game_image/timg/fm_position_no_st_64x64_f_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_f_%02u.tpl"},
    {'F', "game_image/timg/fm_position_no_st_64x64_f_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_f_%02u.tpl"},
    {'M', "game_image/timg/fm_position_no_st_64x64_s_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_s_%02u.tpl"},
    {'S', "game_image/timg/fm_position_no_st_64x64_s_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_s_%02u.tpl"},
};
Bytes ReadArt(char letter, const char* pattern, uint32_t n) {
    char path[96];
    std::snprintf(path, sizeof(path), pattern, n);
    const std::string archive = letter == 0 ? std::string("/Scene/UI/Race.szs") : std::string("/Scene/UI/Race_") + letter + ".szs";
    return front_end_art::ReadFile(archive, path);
}

struct Tpl {
    uint32_t w = 0, h = 0, format = 0, data = 0, bytes = 0;
};
std::optional<Tpl> Header(const Bytes& d) {
    if (d.size() < 0x40 || twist_coins::Be32(d, 0) != 0x0020AF30u) return std::nullopt;
    const uint32_t header = twist_coins::Be32(d, twist_coins::Be32(d, 8));
    Tpl t;
    t.h = twist_coins::Be16(d, header), t.w = twist_coins::Be16(d, header + 2);
    t.format = twist_coins::Be32(d, header + 4), t.data = twist_coins::Be32(d, header + 8);
    if (t.w == 0 || t.h == 0 || t.w > 512 || t.h > 512) return std::nullopt;
    const bool byte = t.format == 1 || t.format == 2, word = t.format == 3 || t.format == 5;
    if (!byte && !word) return std::nullopt;
    t.bytes = byte ? ((t.w + 7) & ~7u) * ((t.h + 3) & ~3u) : ((t.w + 3) & ~3u) * ((t.h + 3) & ~3u) * 2;
    if (size_t(t.data) + t.bytes > d.size()) return std::nullopt;
    return t;
}
// The picture's texels as brightness and alpha (RGB5A3 or IA8).
bool Decode(const Bytes& d, Art& out, std::vector<float>& alpha) {
    const std::optional<Tpl> t = Header(d);
    if (!t || (t->format != 5 && t->format != 3)) return false;
    out.Size(static_cast<int>(t->w), static_cast<int>(t->h));
    alpha.assign(out.l.size(), 0.0f);
    const uint32_t bw = (t->w + 3) / 4;
    for (uint32_t y = 0; y < t->h; ++y)
        for (uint32_t x = 0; x < t->w; ++x) {
            const size_t at = t->data + (size_t(y / 4) * bw + x / 4) * 32 + ((y % 4) * 4 + x % 4) * 2;
            const uint32_t v = twist_coins::Be16(d, at);
            float r, g, b, a = 1.0f;
            if (t->format == 3) {
                a = static_cast<float>(v >> 8) / 255.0f, r = g = b = static_cast<float>(v & 255) / 255.0f;
            } else if (v & 0x8000u) {
                r = static_cast<float>((v >> 10) & 31) / 31.0f, g = static_cast<float>((v >> 5) & 31) / 31.0f, b = static_cast<float>(v & 31) / 31.0f;
            } else {
                a = static_cast<float>((v >> 12) & 7) / 7.0f;
                r = static_cast<float>((v >> 8) & 15) / 15.0f, g = static_cast<float>((v >> 4) & 15) / 15.0f, b = static_cast<float>(v & 15) / 15.0f;
            }
            const size_t k = size_t(y) * t->w + x;
            alpha[k] = a;
            out.l[k] = a > 0.02f ? 0.35f * r + 0.5f * g + 0.15f * b : 0.0f;
        }
    return true;
}
// Marks what `open` reaches from the picture's border (4 ways).
template <typename Open>
std::vector<uint8_t> FromOutside(int w, int h, Open&& open) {
    std::vector<uint8_t> seen(size_t(w) * size_t(h), 0);
    std::vector<std::pair<int, int>> todo;
    const auto visit = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= w || y >= h || seen[size_t(y) * size_t(w) + size_t(x)] != 0 || !open(x, y)) return;
        seen[size_t(y) * size_t(w) + size_t(x)] = 1;
        todo.push_back({x, y});
    };
    for (int x = 0; x < w; ++x) visit(x, 0), visit(x, h - 1);
    for (int y = 0; y < h; ++y) visit(0, y), visit(w - 1, y);
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        visit(x - 1, y), visit(x + 1, y), visit(x, y - 1), visit(x, y + 1);
    }
    return seen;
}
Art Crop(const Art& a) {
    int x0 = a.w, x1 = -1, y0 = a.h, y1 = -1;
    for (int y = 0; y < a.h; ++y)
        for (int x = 0; x < a.w; ++x)
            if (a.M(x, y) > 0.5f) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    Art out;
    if (x1 < x0) return out;
    out.Size(x1 - x0 + 1, y1 - y0 + 1);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x) {
            out.l[size_t(y) * size_t(out.w) + size_t(x)] = a.L(x + x0, y + y0);
            out.m[size_t(y) * size_t(out.w) + size_t(x)] = a.M(x + x0, y + y0);
        }
    return out;
}
// A whole picture (a place, or the word LAP): solid everywhere but outside its outline.
std::optional<Art> Whole(const Bytes& d) {
    Art a;
    std::vector<float> alpha;
    if (!Decode(d, a, alpha)) return std::nullopt;
    const auto out = FromOutside(a.w, a.h, [&](int x, int y) { return alpha[size_t(y) * size_t(a.w) + size_t(x)] < 0.12f; });
    for (size_t k = 0; k < out.size(); ++k) a.m[k] = out[k] != 0 ? 0.0f : 1.0f;
    a = Crop(a);
    if (a.w < 8 || a.h < 8) return std::nullopt;
    return a;
}

// The faces of a place picture (its bright parts, each inside its own black outline), left to right, the big ones only
// (the digits; "st" and "th" are smaller). Kept at the picture's height, so the digits stay level with each other.
std::vector<Art> Faces(const Bytes& d) {
    Art a;
    std::vector<float> alpha;
    std::vector<Art> out;
    if (!Decode(d, a, alpha)) return out;
    std::vector<int> label(a.l.size(), 0);
    int n = 0;
    std::vector<std::tuple<int, int, int>> found; // left edge, label, texels
    for (int y = 0; y < a.h; ++y)
        for (int x = 0; x < a.w; ++x) {
            if (label[size_t(y) * size_t(a.w) + size_t(x)] != 0 || a.L(x, y) <= kFaceLevel) continue;
            ++n;
            int left = x, count = 0;
            std::vector<std::pair<int, int>> todo{{x, y}};
            label[size_t(y) * size_t(a.w) + size_t(x)] = n;
            while (!todo.empty()) {
                const auto [px, py] = todo.back();
                todo.pop_back();
                ++count;
                left = std::min(left, px);
                for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                    const int qx = px + dx, qy = py + dy;
                    if (qx < 0 || qy < 0 || qx >= a.w || qy >= a.h || a.L(qx, qy) <= kFaceLevel) continue;
                    int& q = label[size_t(qy) * size_t(a.w) + size_t(qx)];
                    if (q == 0) q = n, todo.push_back({qx, qy});
                }
            }
            if (count > 1500) found.push_back({left, n, count});
        }
    std::sort(found.begin(), found.end());
    for (const auto& [left, id, count] : found) {
        Art f = a;
        for (size_t k = 0; k < label.size(); ++k) {
            f.m[k] = label[k] == id ? 1.0f : 0.0f;
            if (label[k] != id) f.l[k] = 0.0f;
        }
        out.push_back(std::move(f));
    }
    return out;
}
void Bounds(const Art& f, int& x0, int& x1, int& y0, int& y1) {
    x0 = f.w, x1 = -1, y0 = f.h, y1 = -1;
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x)
            if (f.M(x, y) > 0.5f) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
}
// The brightness of texels added to a face where the suffix's outline lay over it: the row's own, bright at the new edge.
void Shade(Art& f, const std::vector<uint8_t>& added) {
    for (int y = 0; y < f.h; ++y) {
        float sum = 0.0f;
        int n = 0;
        for (int x = 0; x < f.w; ++x) {
            const size_t k = size_t(y) * size_t(f.w) + size_t(x);
            if (added[k] == 0 && f.m[k] > 0.5f && f.M(x - 3, y) > 0.5f && f.M(x + 3, y) > 0.5f) sum += f.l[k], ++n;
        }
        for (int x = 0; x < f.w; ++x) {
            const size_t k = size_t(y) * size_t(f.w) + size_t(x);
            if (added[k] == 0) continue;
            const bool edge = f.M(x + 2, y) < 0.5f || f.M(x, y + 2) < 0.5f;
            f.l[k] = edge ? 0.95f : n > 0 ? sum / static_cast<float>(n) : 0.8f;
        }
    }
}
// Fills a face's corner that the suffix's outline cut into: the convex hull of its texels right of `x0` and from row `y0`
// to `y1`, row by row (its right edge).
void Mend(Art& f, int x0, int y0, int y1) {
    std::vector<std::pair<int, int>> right; // (row, last texel)
    for (int y = y0; y <= y1; ++y) {
        int last = -1;
        for (int x = x0; x < f.w; ++x)
            if (f.M(x, y) > 0.5f) last = x;
        if (last >= 0) right.push_back({y, last});
    }
    std::vector<std::pair<int, int>> hull;
    for (const auto& p : right) {
        while (hull.size() >= 2) {
            const auto& a = hull[hull.size() - 2];
            const auto& b = hull.back();
            if ((b.first - a.first) * (p.second - a.second) - (b.second - a.second) * (p.first - a.first) < 0) break;
            hull.pop_back();
        }
        hull.push_back(p);
    }
    std::vector<uint8_t> added(f.m.size(), 0);
    for (size_t i = 0; i + 1 < hull.size(); ++i) {
        const auto [ya, xa] = hull[i];
        const auto [yb, xb] = hull[i + 1];
        for (int y = ya; y <= yb; ++y) {
            const int edge = xa + static_cast<int>(std::lround(static_cast<float>((xb - xa) * (y - ya)) / static_cast<float>(yb - ya)));
            int last = -1;
            for (int x = x0; x < f.w; ++x)
                if (f.M(x, y) > 0.5f) last = x;
            for (int x = last + 1; last >= 0 && x <= edge && x < f.w; ++x) {
                const size_t k = size_t(y) * size_t(f.w) + size_t(x);
                f.m[k] = 1.0f;
                added[k] = 1;
            }
        }
    }
    Shade(f, added);
}
// The 2: "2nd" is dark in its lower half and its foot is under the "n"; "12" has it whole, in the other digits' shading,
// but joined to the 1. So its shape is "2nd"'s with "12"'s foot, its shading "12"'s.
std::optional<Art> Two(const Bytes& second, const Bytes& twelfth) {
    const std::vector<Art> a = Faces(second), b = Faces(twelfth);
    Art raw;
    std::vector<float> alpha;
    if (a.empty() || b.empty() || !Decode(second, raw, alpha)) return std::nullopt;
    int ax0, ax1, ay0, ay1, bx0, bx1, by0, by1;
    Bounds(a.front(), ax0, ax1, ay0, ay1);
    Bounds(b.front(), bx0, bx1, by0, by1);
    // The whole 2 of "2nd": its face and the dark texels inside it (not its black outline).
    Art shape = a.front();
    const auto out = FromOutside(raw.w, raw.h, [&](int x, int y) { return a.front().M(x, y) < 0.5f; });
    for (int y = ay0; y <= ay1; ++y)
        for (int x = ax0; x <= ax1; ++x) {
            const size_t k = size_t(y) * size_t(raw.w) + size_t(x);
            if (out[k] == 0 && raw.l[k] > 0.12f) shape.m[k] = 1.0f;
        }
    // "12"'s 2 over it: the best fit of the right edges, rows of the upper half (texels off, both ways).
    int bestX = bx1 - ax1, bestY = 0;
    long best = -1;
    for (int dy = -6; dy <= 6; ++dy)
        for (int dx = bx1 - ax1 - 8; dx <= bx1 - ax1 + 8; ++dx) {
            long miss = 0;
            for (int y = ay0; y < ay0 + (ay1 - ay0) * 2 / 3; ++y)
                for (int x = ax0 + (ax1 - ax0) / 2; x < shape.w; ++x)
                    miss += (shape.M(x, y) > 0.5f) != (b.front().M(x + dx, y + dy) > 0.5f) ? 1 : 0;
            if (best < 0 || miss < best) best = miss, bestX = dx, bestY = dy;
        }
    Art two;
    two.Size(raw.w, raw.h);
    const int footX = ax0 + (ax1 - ax0) / 2, footY = ay0 + (ay1 - ay0) * 55 / 100;
    for (int y = 0; y < raw.h; ++y)
        for (int x = 0; x < raw.w; ++x) {
            const bool there = b.front().M(x + bestX, y + bestY) > 0.5f;
            const bool in = shape.M(x, y) > 0.5f || (there && x >= footX && y >= footY && x <= ax1 + 3);
            if (!in) continue;
            const size_t k = size_t(y) * size_t(raw.w) + size_t(x);
            two.m[k] = 1.0f;
            two.l[k] = there ? b.front().L(x + bestX, y + bestY) : -1.0f;
        }
    // Its rim where "12" had the 1 joined on, and the few texels "12" doesn't have.
    for (int y = 0; y < raw.h; ++y)
        for (int x = 0; x < raw.w; ++x) {
            const size_t k = size_t(y) * size_t(raw.w) + size_t(x);
            if (two.m[k] < 0.5f) continue;
            const bool edge = two.M(x - 2, y) < 0.5f || two.M(x + 2, y) < 0.5f || two.M(x, y - 2) < 0.5f || two.M(x, y + 2) < 0.5f;
            if (edge) two.l[k] = std::max(two.l[k], 0.95f);
            if (two.l[k] < 0.0f) two.l[k] = 0.8f;
        }
    return two;
}
// The slash, plus and minus: in the digits' finish (a bright band across the middle, a bright rim), rows as the digits'.
constexpr int kFaceTop = 10, kFaceBottom = 108; // the digits' faces, in the pictures' rows
Art Drawn(char which) {
    Art f;
    f.Size(70, 128);
    const float mid = 0.5f * static_cast<float>(kFaceTop + kFaceBottom);
    const auto in = [&](float x, float y) {
        const float t = (y - static_cast<float>(kFaceTop)) / static_cast<float>(kFaceBottom - kFaceTop);
        if (which == '/') {
            const float left = 44.0f - 31.0f * t;
            return t >= 0.0f && t <= 1.0f && x >= left && x <= left + 14.0f;
        }
        const float sx = x - 32.0f + 0.12f * (y - mid), sy = y - mid; // (leaning as the digits do)
        const bool bar = std::fabs(sy) <= 10.0f && std::fabs(sx) <= 27.0f;
        const bool post = which == '+' && std::fabs(sx) <= 10.0f && std::fabs(sy) <= 27.0f;
        return bar || post;
    };
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            if (!in(px, py)) continue;
            const size_t k = size_t(y) * size_t(f.w) + size_t(x);
            const float t = (py - static_cast<float>(kFaceTop)) / static_cast<float>(kFaceBottom - kFaceTop);
            bool edge = false;
            for (const auto& [dx, dy] : {std::pair{2.2f, 0.0f}, std::pair{-2.2f, 0.0f}, std::pair{0.0f, 2.2f}, std::pair{0.0f, -2.2f}}) edge |= !in(px + dx, py + dy);
            f.m[k] = 1.0f;
            f.l[k] = edge ? 0.97f : 0.60f + 0.28f * std::exp(-((t - 0.5f) / 0.24f) * ((t - 0.5f) / 0.24f));
        }
    return f;
}

constexpr uint32_t kPlaces = 12;
std::array<std::optional<Art>, kPlaces> g_place;      // 1st-12th, whole
std::array<Art, 13> g_glyph;                          // faces: 0-9, '/', '+', '-'
std::optional<Art> g_word;                            // the word LAP (or TOUR, VUELTA), whole
std::array<uint64_t, kPlaces> g_placeKey{};           // the split screens' pictures' texels, to know which one the game shows
std::array<std::array<uint64_t, 10>, 2> g_digitKey{}; // the lap digits' (two archives have them)
uint32_t g_placeBytes = 0, g_digitBytes = 0;
char g_letter = 0;

uint64_t Mix(uint64_t h, uint8_t b) { return (h ^ b) * 1099511628211ull; }
constexpr uint64_t kSeed = 1469598103934665603ull;
uint64_t KeyOf(const Bytes& d, const Tpl& t) {
    uint64_t h = kSeed;
    for (uint32_t i = 0; i < t.bytes; ++i) h = Mix(h, d[t.data + i]);
    return h;
}
uint64_t KeyOfGuest(uint32_t at, uint32_t bytes) {
    uint64_t h = kSeed;
    for (uint32_t i = 0; i < bytes; ++i) h = Mix(h, Memory::Read8(at + i));
    return h;
}
// The texels a picture pane shows now.
uint32_t ImageOf(uint32_t pane) {
    const uint32_t mat = Memory::Read32(pane + 0x28);
    const uint32_t gx = IsGuestPointer(mat) ? Memory::Read32(mat + twist_coins::kMatGxMem) : 0u;
    const uint32_t image = IsGuestPointer(gx) ? Memory::Read32(gx) : 0u;
    return IsGuestPointer(image) ? image : 0u;
}

// The digits (from whichever language's archive has the English places) and the slash and signs. Once a game.
bool LoadGlyphs() {
    static int s_state = 0;
    if (s_state != 0) return s_state > 0;
    s_state = -1;
    for (const Language& lang : kLanguages) {
        if (lang.one != kTt || ReadArt(lang.letter, kTt, 12).empty()) continue;
        bool ok = true;
        for (uint32_t n = 3; n <= 9 && ok; ++n) {
            const std::vector<Art> f = Faces(ReadArt(lang.letter, kTt, n));
            ok = f.size() == 1;
            if (ok) g_glyph[n] = f[0];
        }
        const std::vector<Art> ten = Faces(ReadArt(lang.letter, kTt, 10));
        const std::optional<Art> two = Two(ReadArt(lang.letter, kTt, 2), ReadArt(lang.letter, kTt, 12));
        if (!ok || ten.size() != 2 || !two) continue;
        g_glyph[1] = ten[0], g_glyph[0] = ten[1], g_glyph[2] = *two;
        // The corners under "rd" and "th" (3, 4 and 6).
        int x0, x1, y0, y1;
        for (const auto& [n, from, to] : {std::tuple{3, 60, 100}, std::tuple{4, 50, 80}, std::tuple{6, 55, 99}}) {
            Art& f = g_glyph[static_cast<size_t>(n)];
            Bounds(f, x0, x1, y0, y1);
            Mend(f, x0 + (x1 - x0) / 2, y0 + (y1 - y0) * from / 100, y0 + (y1 - y0) * to / 100);
        }
        g_glyph[10] = Drawn('/'), g_glyph[11] = Drawn('+'), g_glyph[12] = Drawn('-');
        RT_LOGF("eight-view", "small hud: digits cut from Race_%c's one-player places%c", lang.letter, 10);
        s_state = 1;
        return true;
    }
    RT_LOGF("eight-view", "small hud: no one-player places on this disc as expected: the game's own numbers%c", 10);
    return false;
}
// The places in the language the game shows: the one whose split-screen pictures hold what `position` shows.
bool LoadPlaces(uint32_t position) {
    const uint32_t image = ImageOf(position);
    if (image == 0) return false;
    uint32_t shownBytes = 0;
    uint64_t shown = 0;
    for (const Language& lang : kLanguages) {
        std::array<uint64_t, kPlaces> keys{};
        uint32_t bytes = 0;
        bool match = false;
        for (uint32_t n = 1; n <= kPlaces; ++n) {
            const Bytes d = ReadArt(lang.letter, lang.split, n);
            const std::optional<Tpl> t = Header(d);
            if (!t) break;
            bytes = t->bytes;
            keys[n - 1] = KeyOf(d, *t);
            if (shownBytes != bytes) shownBytes = bytes, shown = KeyOfGuest(image, bytes);
            match |= keys[n - 1] == shown;
        }
        if (!match) continue;
        for (uint32_t n = 1; n <= kPlaces; ++n) {
            g_place[n - 1] = Whole(ReadArt(lang.letter, lang.one, n));
            if (!g_place[n - 1]) return false;
        }
        g_placeKey = keys, g_placeBytes = bytes, g_letter = lang.letter;
        return true;
    }
    return false;
}

// ---- drawing them ----
constexpr float kOutline = 3.6f;         // the pictures' black outline round a face, texels
constexpr int kSideX = 9, kSideY = 9;    // their side, right and down
constexpr float kSideLit = 0.19f, kSideDown = 0.08f;
constexpr float kGlyphGap = 12.0f;        // between two faces set side by side
constexpr float kKnee = 0.80f;           // brightness: the full colour here, towards white above

// Glyphs side by side (indices into g_glyph) with the pictures' outline and side: one solid picture.
Art Compose(std::initializer_list<int> glyphs) {
    Art line;
    line.Size(128 * static_cast<int>(glyphs.size()) + 64, 128 + 24);
    constexpr int kTop = 8;
    std::vector<int> right(size_t(line.h), -1000); // per row, the last face texel so far
    bool first = true;
    for (const int g : glyphs) {
        const Art& f = g_glyph[static_cast<size_t>(g)];
        int x0, x1, y0, y1;
        Bounds(f, x0, x1, y0, y1);
        int at = first ? 8 - x0 : -1000;
        if (!first) {
            for (int y = y0; y <= y1; ++y) {
                int l = -1;
                for (int x = x0; x <= x1 && l < 0; ++x)
                    if (f.M(x, y) > 0.5f) l = x;
                // (the rows within the outline's reach too: diagonals mustn't touch)
                for (int r = -6; l >= 0 && r <= 6; ++r) {
                    const int row = y + kTop + r;
                    if (row < 0 || row >= line.h || right[size_t(row)] < 0) continue;
                    at = std::max(at, right[size_t(row)] + 1 + static_cast<int>(kGlyphGap) - l);
                }
            }
        }
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (f.M(x, y) < 0.5f || x + at < 0 || x + at >= line.w) continue;
                const size_t k = size_t(y + kTop) * size_t(line.w) + size_t(x + at);
                line.m[k] = 1.0f, line.l[k] = f.L(x, y);
                right[size_t(y + kTop)] = std::max(right[size_t(y + kTop)], x + at);
            }
        first = false;
    }
    // State: 1 face, 2 outline, 3 the side's line, 4 the side.
    const size_t n = line.m.size();
    std::vector<uint8_t> state(n, 0);
    const int reach = static_cast<int>(std::ceil(kOutline));
    for (int y = 0; y < line.h; ++y)
        for (int x = 0; x < line.w; ++x) {
            const size_t k = size_t(y) * size_t(line.w) + size_t(x);
            if (line.m[k] > 0.5f) {
                state[k] = 1;
                continue;
            }
            for (int dy = -reach; dy <= reach && state[k] == 0; ++dy)
                for (int dx = -reach; dx <= reach; ++dx)
                    if (static_cast<float>(dx * dx + dy * dy) <= kOutline * kOutline && line.M(x + dx, y + dy) > 0.5f) {
                        state[k] = 2;
                        break;
                    }
        }
    const std::vector<uint8_t> front = state;
    const int steps = std::max(kSideX, kSideY);
    for (int s = 1; s <= steps; ++s) {
        const int dx = s * kSideX / steps, dy = s * kSideY / steps;
        for (int y = dy; y < line.h; ++y)
            for (int x = dx; x < line.w; ++x) {
                const size_t k = size_t(y) * size_t(line.w) + size_t(x);
                if (state[k] == 1 || state[k] == 2 || state[k] == 4) continue;
                const uint8_t from = front[size_t(y - dy) * size_t(line.w) + size_t(x - dx)];
                if (from == 0) continue;
                state[k] = 3;
                if (from != 1) continue;
                state[k] = 4;
                // Lit where the face's edge there looks right, dark where it looks down.
                const bool down = line.M(x - dx, y - dy + 3) < 0.5f && line.M(x - dx + 3, y - dy) > 0.5f;
                line.l[k] = down ? kSideDown : kSideLit;
            }
    }
    for (size_t k = 0; k < n; ++k) {
        line.m[k] = state[k] != 0 ? 1.0f : 0.0f;
        if (state[k] == 2 || state[k] == 3) line.l[k] = 0.0f;
    }
    return Crop(line);
}

// One picture at its size on screen: how much of the player's colour, how much white over it, and where it is.
struct Tile {
    uint32_t w = 0, h = 0;        // pixels, the black edge and one clear pixel round it included
    float inkW = 0, inkH = 0;     // the art's own size in pixels
    std::vector<float> shade, light, cover;
};
constexpr uint32_t kSuper = 4;
// `lift` its brightness times this; `edge` the extra black edge in pixels.
Tile Paint(const Art& a, float ph, float edge, float lift) {
    Tile t;
    const float f = ph / static_cast<float>(a.h); // pixels a texel
    const int pad = static_cast<int>(std::ceil(edge)) + 1;
    t.inkH = ph, t.inkW = static_cast<float>(a.w) * f;
    t.w = static_cast<uint32_t>(std::ceil(t.inkW)) + 2 * static_cast<uint32_t>(pad);
    t.h = static_cast<uint32_t>(std::ceil(t.inkH)) + 2 * static_cast<uint32_t>(pad);
    const int W = static_cast<int>(t.w * kSuper), H = static_cast<int>(t.h * kSuper);
    std::vector<uint8_t> in(size_t(W) * size_t(H), 0);
    std::vector<float> l(size_t(W) * size_t(H), 0.0f);
    for (int Y = 0; Y < H; ++Y)
        for (int X = 0; X < W; ++X) {
            const float x = ((static_cast<float>(X) + 0.5f) / kSuper - static_cast<float>(pad)) / f - 0.5f;
            const float y = ((static_cast<float>(Y) + 0.5f) / kSuper - static_cast<float>(pad)) / f - 0.5f;
            const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
            const float ax = x - static_cast<float>(ix), ay = y - static_cast<float>(iy);
            const auto mix = [&](float p, float q, float r, float s) { return (p * (1 - ax) + q * ax) * (1 - ay) + (r * (1 - ax) + s * ax) * ay; };
            if (mix(a.M(ix, iy), a.M(ix + 1, iy), a.M(ix, iy + 1), a.M(ix + 1, iy + 1)) < 0.5f) continue;
            const size_t k = size_t(Y) * size_t(W) + size_t(X);
            in[k] = 1;
            l[k] = mix(a.L(ix, iy), a.L(ix + 1, iy), a.L(ix, iy + 1), a.L(ix + 1, iy + 1));
        }
    // The edge: samples within `edge` pixels of the picture (across by row, then down).
    const int R = static_cast<int>(std::lround(edge * kSuper));
    std::vector<int> across(in.size(), 1 << 20);
    for (int Y = 0; Y < H; ++Y) {
        int since = 1 << 20;
        for (int X = 0; X < W; ++X) {
            const size_t k = size_t(Y) * size_t(W) + size_t(X);
            since = in[k] != 0 ? 0 : since + 1;
            across[k] = since;
        }
        since = 1 << 20;
        for (int X = W - 1; X >= 0; --X) {
            const size_t k = size_t(Y) * size_t(W) + size_t(X);
            since = in[k] != 0 ? 0 : since + 1;
            across[k] = std::min(across[k], since);
        }
    }
    const size_t n = size_t(t.w) * t.h;
    t.shade.assign(n, 0.0f), t.light.assign(n, 0.0f), t.cover.assign(n, 0.0f);
    for (int Y = 0; Y < H; ++Y)
        for (int X = 0; X < W; ++X) {
            const size_t k = size_t(Y) * size_t(W) + size_t(X), o = size_t(Y / int(kSuper)) * t.w + size_t(X / int(kSuper));
            if (in[k] == 0) {
                bool near = false;
                for (int d = -R; d <= R && !near; ++d)
                    if (Y + d >= 0 && Y + d < H) {
                        const int reach = across[size_t(Y + d) * size_t(W) + size_t(X)];
                        near = reach * reach + d * d <= R * R;
                    }
                t.cover[o] += near ? 1.0f : 0.0f;
                continue;
            }
            const float v = std::clamp(l[k] * lift, 0.0f, 1.0f);
            t.cover[o] += 1.0f;
            t.shade[o] += v < kKnee ? std::pow(v / kKnee, 0.92f) : 1.0f;
            t.light[o] += v < kKnee ? 0.0f : 0.85f * (v - kKnee) / (1.0f - kKnee);
        }
    for (size_t o = 0; o < n; ++o) {
        t.shade[o] = t.cover[o] > 0.0f ? t.shade[o] / t.cover[o] : 0.0f;
        t.light[o] /= static_cast<float>(kSuper * kSuper);
        t.cover[o] /= static_cast<float>(kSuper * kSuper);
    }
    return t;
}
// The item window's frame, `px` across: a black line, a raised metal band lit from the top left, a black line; clear inside.
Tile PaintFrame(float px) {
    Tile t;
    const int n = static_cast<int>(std::lround(px));
    t.w = t.h = static_cast<uint32_t>(n) + 2;
    t.inkW = t.inkH = static_cast<float>(n);
    const size_t count = size_t(t.w) * t.h;
    t.shade.assign(count, 0.0f), t.light.assign(count, 0.0f), t.cover.assign(count, 0.0f);
    const float unit = static_cast<float>(n) / 98.0f; // (drawn at 98 pixels for a 480x360 panel)
    const float black = std::max(1.0f, 2.0f * unit), band = black + 7.0f * unit, inner = band + std::max(1.0f, 1.8f * unit);
    for (uint32_t y = 0; y < t.h; ++y)
        for (uint32_t x = 0; x < t.w; ++x) {
            const size_t o = size_t(y) * t.w + x;
            for (uint32_t s = 0; s < 16; ++s) {
                const float px0 = static_cast<float>(x) - 1.0f + (static_cast<float>(s % 4) + 0.5f) / 4.0f;
                const float py0 = static_cast<float>(y) - 1.0f + (static_cast<float>(s / 4) + 0.5f) / 4.0f;
                const float l = px0, r = static_cast<float>(n) - px0, u = py0, d = static_cast<float>(n) - py0;
                const float m = std::min({l, r, u, d});
                if (m < 0.0f || m >= inner) continue;
                t.cover[o] += 1.0f;
                if (m < black || m >= band) continue;
                const float across = (m - black) / (band - black); // 0 outside, 1 inside
                const bool lit = m == u || m == l;
                const float base = m == u ? 1.0f : m == l ? 0.92f : m == r ? 0.62f : 0.5f;
                t.shade[o] += base * (lit ? 1.0f - 0.12f * across : 0.88f + 0.12f * across);
                t.light[o] += m == u ? 0.34f * (1.0f - across) + 0.06f : m == l ? 0.16f * (1.0f - across) : 0.0f;
            }
            if (t.cover[o] > 0.0f) t.shade[o] /= t.cover[o];
            t.cover[o] /= 16.0f, t.light[o] /= 16.0f;
        }
    return t;
}

// Pictures of one kind and size in one IA8 texture on the system heap: each one's shade and its highlights.
struct Sheet {
    uint32_t kind = 0;             // Kind, and for the lap its lap count and word
    float ph = 0;                  // the height asked for, pixels
    uint32_t image = 0, w = 0, h = 0;
    struct Slot {
        uint32_t x = 0, y = 0, lx = 0, ly = 0, w = 0, h = 0; // the shade's corner, the highlights', the size
        float inkW = 0, inkH = 0;
    };
    std::array<Slot, 12> slots{};
    std::vector<uint8_t> texels;   // kept: put in guest memory again each race (`image` 0 until then)
};
constexpr uint32_t kSheetPlace = 1, kSheetCount = 2, kSheetFrame = 3, kSheetLap = 16; // + laps, + 128 with the word
constexpr uint32_t kMaxSheets = 24;
std::vector<Sheet> g_sheets;

// The sheets' guest memory: one block of the race scene's MEM2 heap (150 MB free there at 12 players; the system heap has
// under 1), taken as the HUD is built, while the heap is open. It goes with the scene.
constexpr uint32_t kArena = 6u * 1024u * 1024u;
uint32_t g_arena = 0, g_arenaUsed = 0;
void TakeArena(CpuContext* ctx) {
    g_arena = 0, g_arenaUsed = 0;
    for (Sheet& s : g_sheets) s.image = 0;
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(8051BED0)(ctx); // GameScene::GetCurrent
    const uint32_t scene = ctx->gpr[3];
    *ctx = saved;
    const uint32_t heap = IsGuestPointer(scene) ? Memory::Read32(scene + 3224) : 0u; // (as lakitu.part.h's SceneMem2Heap)
    const bool open = IsGuestPointer(heap) && (Memory::Read16(heap + 28) & 1u) == 0;
    const uint32_t room = open ? twist_coins::HeapCall(ctx, heap, 36, 4) : 0u;
    if (room > kArena * 4) g_arena = twist_coins::HeapAlloc(ctx, heap, kArena, 32);
    if (!IsGuestPointer(g_arena)) g_arena = 0;
    if (g_arena == 0) RT_LOGF("eight-view", "small hud: no memory for its pictures (heap %08X %s, %u free): the game's own HUD%c", heap, open ? "open" : "locked", room, 10);
}
bool PutInGuest(Sheet& s) {
    const uint32_t bytes = (static_cast<uint32_t>(s.texels.size()) + 31u) & ~31u;
    if (g_arena == 0 || g_arenaUsed + bytes > kArena) return false;
    s.image = g_arena + g_arenaUsed;
    g_arenaUsed += bytes;
    for (size_t i = 0; i < s.texels.size(); ++i) Memory::Write8(s.image + static_cast<uint32_t>(i), s.texels[i]);
    return true;
}

float SurfaceHeight() {
    uint32_t w = 0, h = 0;
    AuroraGetSurfaceSize(&w, &h);
    return static_cast<float>(h != 0 ? h : 1080u);
}
const Sheet* SheetFor(uint32_t kind, float ph) {
    ph = std::clamp(ph, 14.0f, kind == kSheetPlace ? 140.0f : 128.0f);
    Sheet* best = nullptr;
    for (Sheet& s : g_sheets)
        if (s.kind == kind && (best == nullptr || std::fabs(s.ph - ph) < std::fabs(best->ph - ph))) best = &s;
    if (best != nullptr && best->image == 0 && !PutInGuest(*best)) return nullptr;
    if (best != nullptr && std::fabs(best->ph - ph) <= 0.08f * ph) return best;
    if (g_arena == 0 || g_sheets.size() >= kMaxSheets) return best;
    const auto t0 = std::chrono::steady_clock::now();
    const float edge = std::max(1.0f, 1.3f * SurfaceHeight() / 1080.0f);
    std::vector<Tile> tiles;
    if (kind == kSheetPlace) {
        // (All at one scale, set by the tallest: the pictures differ by a few rows.)
        int tall = 1;
        for (const auto& a : g_place) tall = std::max(tall, a->h);
        for (const auto& a : g_place) tiles.push_back(Paint(*a, ph * static_cast<float>(a->h) / static_cast<float>(tall), edge, 1.0f));
    } else if (kind == kSheetCount) {
        for (int n = 0; n <= 5; ++n) tiles.push_back(Paint(Compose({n}), ph, edge, 1.0f));
        tiles.push_back(Paint(Compose({11, 1}), ph, edge, 1.0f));
        tiles.push_back(Paint(Compose({12, 1}), ph, edge, 1.0f));
    } else if (kind == kSheetFrame) {
        tiles.push_back(PaintFrame(ph));
    } else {
        const int laps = static_cast<int>((kind & 127u) - kSheetLap);
        for (int n = 1; n <= laps; ++n) {
            Art a = Compose({n, 10, laps});
            if ((kind & 128u) != 0 && g_word) {
                // The word before it, level with the digits' feet, at the height it has beside the game's own (0.62).
                const float k = 0.62f * static_cast<float>(a.h) / static_cast<float>(g_word->h);
                const int ww = static_cast<int>(std::lround(static_cast<float>(g_word->w) * k)), wh = static_cast<int>(std::lround(static_cast<float>(g_word->h) * k));
                Art all;
                all.Size(ww + 10 + a.w, a.h);
                for (int y = 0; y < all.h; ++y)
                    for (int x = 0; x < all.w; ++x) {
                        const size_t o = size_t(y) * size_t(all.w) + size_t(x);
                        if (x >= ww + 10) {
                            all.l[o] = a.L(x - ww - 10, y), all.m[o] = a.M(x - ww - 10, y);
                        } else if (y >= a.h - wh && x < ww) {
                            const int sx = static_cast<int>((static_cast<float>(x) + 0.5f) / k), sy = static_cast<int>((static_cast<float>(y - a.h + wh) + 0.5f) / k);
                            all.l[o] = g_word->L(sx, sy), all.m[o] = g_word->M(sx, sy);
                        }
                    }
                a = std::move(all);
            }
            tiles.push_back(Paint(a, ph, edge, 1.08f));
        }
    }
    // Side by side in rows, each picture's shade and then its highlights.
    Sheet s;
    s.kind = kind, s.ph = ph;
    uint32_t x = 0, y = 0, row = 0;
    const auto put = [&](const Tile& t, uint32_t& tx, uint32_t& ty) {
        if (x + t.w > 1024) x = 0, y += row + 1, row = 0;
        tx = x, ty = y;
        x += t.w + 1, row = std::max(row, t.h);
        s.w = std::max(s.w, tx + t.w), s.h = std::max(s.h, ty + t.h);
    };
    for (size_t i = 0; i < tiles.size() && i < s.slots.size(); ++i) {
        Sheet::Slot& o = s.slots[i];
        put(tiles[i], o.x, o.y), put(tiles[i], o.lx, o.ly);
        o.w = tiles[i].w, o.h = tiles[i].h, o.inkW = tiles[i].inkW, o.inkH = tiles[i].inkH;
    }
    s.w = (s.w + 3) & ~3u, s.h = (s.h + 3) & ~3u;
    const uint32_t bytes = s.w * s.h * 2;
    std::vector<uint8_t>& tex = s.texels;
    tex.assign(bytes, 0);
    const auto write = [&](uint32_t X, uint32_t Y, float grey, float a) {
        const size_t at = ((size_t(Y / 4) * (s.w / 4) + X / 4) * 16 + (Y % 4) * 4 + X % 4) * 2;
        tex[at] = static_cast<uint8_t>(std::lround(std::clamp(a, 0.0f, 1.0f) * 255.0f));
        tex[at + 1] = static_cast<uint8_t>(std::lround(std::clamp(grey, 0.0f, 1.0f) * 255.0f));
    };
    for (size_t i = 0; i < tiles.size() && i < s.slots.size(); ++i) {
        const Tile& t = tiles[i];
        for (uint32_t yy = 0; yy < t.h; ++yy)
            for (uint32_t xx = 0; xx < t.w; ++xx) {
                const size_t o = size_t(yy) * t.w + xx;
                write(s.slots[i].x + xx, s.slots[i].y + yy, t.shade[o], t.cover[o]);
                write(s.slots[i].lx + xx, s.slots[i].ly + yy, 1.0f, t.light[o]);
            }
    }
    if (s.h > 1024 || !PutInGuest(s)) {
        RT_LOGF("eight-view", "small hud: no room for a sheet (%ux%u, %u of %u bytes used)%c", s.w, s.h, g_arenaUsed, kArena, 10);
        g_arena = best != nullptr ? g_arena : 0u; // (not again this race)
        return best;
    }
    g_sheets.push_back(std::move(s));
    const Sheet& made = g_sheets.back();
    RT_LOGF("eight-view", "small hud: sheet %u at %.0f px: %zu pictures, %ux%u, %u bytes (%.0f ms)%c", kind, ph, tiles.size(), made.w, made.h, bytes,
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), 10);
    return &made;
}

// ---- the panes ----
constexpr const char* kName = "small_hud";
constexpr uint8_t kPassesAlpha = 0x02; // nw4r::lyt::Pane's flag: its alpha is its children's too
struct Pair {
    uint32_t shade = 0, light = 0;
};
enum Element : uint32_t { kPlace, kFlash, kLap, kFrameNext, kFrameCurr, kCount, kPop, kElements };
struct Screen {
    uint32_t place = 0, lap = 0, item = 0; // the controls
    std::array<Pair, kElements> panes{};
};
std::array<Screen, kMaxScreens> g_screens{};
uint32_t g_page = 0;      // the HUD page the controls belong to (0: off)
struct Seen {             // the game's textures met this race, and the number each shows
    uint32_t image = 0;
    int32_t number = -1;
};
std::array<Seen, 48> g_seen{};
uint32_t g_seenCount = 0;

int32_t NumberOf(uint32_t pane, bool place) {
    const uint32_t image = ImageOf(pane);
    if (image == 0) return -1;
    for (uint32_t i = 0; i < g_seenCount; ++i)
        if (g_seen[i].image == image) return g_seen[i].number;
    int32_t number = -1;
    const uint64_t key = KeyOfGuest(image, place ? g_placeBytes : g_digitBytes);
    if (place) {
        for (uint32_t n = 0; n < kPlaces; ++n)
            if (g_placeKey[n] == key) number = static_cast<int32_t>(n) + 1;
    } else {
        for (const auto& keys : g_digitKey)
            for (uint32_t n = 0; n < 10; ++n)
                if (keys[n] == key) number = static_cast<int32_t>(n);
    }
    if (number < 0) RT_LOGF("eight-view", "small hud: %s picture %08X not known: the game's own%c", place ? "place" : "lap", image, 10);
    if (g_seenCount < g_seen.size()) g_seen[g_seenCount++] = {image, number};
    return number;
}

bool HasName(uint32_t p) {
    for (uint32_t i = 0; kName[i] != 0; ++i)
        if (Memory::Read8(p + 0xBC + i) != static_cast<uint8_t>(kName[i])) return false;
    return true;
}
// Shows slot `s` of `sheet` on two panes hung on `parent` (made from `source`), its art's box from (x, y) (left, bottom),
// `unit` of the parent's units a pixel, in `top` over `bottom` (RGB), with `alpha`.
bool Put(CpuContext* ctx, uint32_t ctrl, uint32_t parent, uint32_t source, Pair& panes, const Sheet& sheet, const Sheet::Slot& s, float x, float y, float unit,
         uint32_t top, uint32_t bottom, uint8_t alpha, bool shown) {
    for (uint32_t* p : {&panes.shade, &panes.light}) {
        if (*p != 0 && (Memory::Read32(*p + 0x0C) != parent || !HasName(*p))) *p = 0; // (its layout gone)
        if (*p == 0) {
            *p = twist_coins::MakePicture(ctx, ctrl, parent, source, sheet.image, sheet.w, sheet.h, 3 /*IA8*/, kName, false);
            if (*p == 0) return false;
        }
    }
    const float pw = static_cast<float>(s.w), ph = static_cast<float>(s.h);
    for (const bool light : {false, true}) {
        const uint32_t pane = light ? panes.light : panes.shade;
        Pane p(pane);
        p.Flags().Set(static_cast<uint8_t>(shown ? p.Flags().Get() | Pane::kFlagVisible : p.Flags().Get() & ~Pane::kFlagVisible));
        if (!shown) continue;
        const uint32_t gx = Memory::Read32(Memory::Read32(pane + 0x28) + twist_coins::kMatGxMem);
        if (IsGuestPointer(gx) && Memory::Read32(gx) != sheet.image) {
            Memory::Write32(gx + 0x00, sheet.image);
            Memory::Write16(gx + 0x08, static_cast<uint16_t>(sheet.w));
            Memory::Write16(gx + 0x0A, static_cast<uint16_t>(sheet.h));
        }
        for (uint32_t i = 0; i < 4; ++i)
            Memory::Write32(pane + twist_coins::kPicVtxColours + i * 4, light ? 0xFFFFFFFFu : ((i < 2 ? top : bottom) | 0xFFu));
        p.Width().Set(pw * unit);
        p.Height().Set(ph * unit);
        p.TransX().Set(x + 0.5f * s.inkW * unit);
        p.TransY().Set(y + 0.5f * s.inkH * unit);
        p.ScaleX().Set(1.0f);
        p.ScaleY().Set(1.0f);
        // (The layout works the drawn alpha out again after this: a parent that doesn't pass its own on, like the flash, has it copied.)
        p.Alpha().Set((Pane(parent).Flags().Get() & kPassesAlpha) != 0 ? 255 : Pane(parent).Alpha().Get());
        Memory::Write8(pane + twist_digits::kGlbAlpha, alpha);
        const float tx = static_cast<float>(light ? s.lx : s.x), ty = static_cast<float>(light ? s.ly : s.y);
        const float u0 = tx / static_cast<float>(sheet.w), u1 = (tx + pw) / static_cast<float>(sheet.w);
        const float v0 = ty / static_cast<float>(sheet.h), v1 = (ty + ph) / static_cast<float>(sheet.h);
        const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
        const uint32_t tc = Memory::Read32(pane + twist_coins::kPicTexCoords + 4);
        for (uint32_t i = 0; i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
    }
    return true;
}
void Hide(Pair& panes) {
    for (const uint32_t p : {panes.shade, panes.light})
        if (p != 0 && HasName(p)) Pane(p).Flags().Set(static_cast<uint8_t>(Pane(p).Flags().Get() & ~Pane::kFlagVisible));
}
// The game's own picture `pane`, hidden or put back: by its corners' alpha when ours hang on it, else by its own flag (drawn
// clear, the lap's slash and total still filled the depth ours are tested against).
void SetClear(uint32_t pane, bool clear, bool holdsOurs) {
    if (!holdsOurs) {
        Pane p(pane);
        p.Flags().Set(static_cast<uint8_t>(clear ? p.Flags().Get() & ~Pane::kFlagVisible : p.Flags().Get() | Pane::kFlagVisible));
        return;
    }
    for (uint32_t i = 0; i < 4; ++i) Memory::Write8(pane + twist_coins::kPicVtxColours + i * 4 + 3, clear ? 0 : 255);
}
// The player's colour: the top of the game's gradient on its own numbers (the bottom is that plus a lot of light). The
// twelfth player's is a near-black grey: lifted, or its number is black on black.
uint32_t Colour(uint32_t pane) {
    const uint32_t v = Memory::Read32(pane + twist_coins::kPicVtxColours);
    float c[3] = {static_cast<float>(v >> 24), static_cast<float>((v >> 16) & 255), static_cast<float>((v >> 8) & 255)};
    const float most = std::max({c[0], c[1], c[2], 1.0f});
    constexpr float kLeast = 150.0f;
    const float k = most < kLeast ? kLeast / most : 1.0f;
    uint32_t out = 0;
    for (const float f : c) out = out << 8 | static_cast<uint32_t>(std::lround(std::min(255.0f, f * k)));
    return out << 8;
}

// ---- where they go ----
// In the control's root units. The place and lap sit in the bottom outer corner: against its side, on their bottom.
struct Box {
    float x0, x1, y0, y1;
};
constexpr float kPlaceTall = 75.6f, kPlaceTall4 = 68.0f; // the grid's solver; the game's own 4-player spots (the lap close above it)
constexpr float kLapTall = 56.0f;
// (Both hang on panes that rest at the root's origin once their slide in is done.)
constexpr float kFrameHalf = 22.6f, kFrameY = 0.75f;       // round the glass box (ink 42 x 41.5)
constexpr float kCountTall = 35.6f;                        // the count's, in its root's units

// Screens whose HUD is the game's own one-, two- or four-player arrangement (not the grid's solver).
bool OwnSpots() { return !g_state.active || FourPlayerHud() || SmallSplit(); }
Box PlaceBox() {
    float aspect = 1.0f;
    for (const auto& a : g_place) aspect = std::max(aspect, static_cast<float>(a->w) / 120.0f);
    const float tall = OwnSpots() ? kPlaceTall4 : kPlaceTall, half = 0.5f * aspect * tall;
    if (OwnSpots()) return {-42.0f, -42.0f + 2.0f * half, -27.0f, -27.0f + tall};
    return {-half, half, -24.0f, -24.0f + tall};
}
uint32_t Laps() {
    const uint32_t scenario = RaceScenario();
    return scenario != 0 ? mkw::RaceScenario(scenario).Settings().LapCount().Get() : 0u;
}
bool Word(uint32_t owner) { return g_word.has_value() && !HudGrid(owner).compact; }
Box LapBox(uint32_t owner) {
    static uint32_t s_laps = 0;
    static float s_aspect = 0.0f;
    const uint32_t laps = std::clamp(Laps(), 1u, 9u);
    if (s_laps != laps) {
        s_laps = laps, s_aspect = 0.0f;
        for (uint32_t n = 1; n <= laps; ++n) {
            const Art a = Compose({static_cast<int>(n), 10, static_cast<int>(laps)});
            s_aspect = std::max(s_aspect, static_cast<float>(a.w) / static_cast<float>(a.h));
        }
    }
    float wide = s_aspect * kLapTall;
    if (Word(owner)) wide += (0.62f * static_cast<float>(g_word->w) / static_cast<float>(g_word->h) + 10.0f / 118.0f) * kLapTall;
    return {35.6f - wide, 35.6f, -14.0f, -14.0f + kLapTall};
}
bool LeftSide(uint32_t owner) {
    if (OwnSpots()) return !g_state.active ? (owner & 1u) == 0 : (QuadrantOf(owner) & 1u) == 0;
    return HudColumns(owner) == 3 || HudColumnSide(owner) < 0;
}

// Which control, on which screen; -1 when it isn't one of ours or the small HUD is off.
int32_t OwnerOf(uint32_t ctrl, Element& what) {
    if (g_page == 0 || !g_inRaceScene || (g_page != g_hudPage && g_page != g_hud14Page)) return -1;
    for (uint32_t o = 0; o < kMaxScreens; ++o) {
        const Screen& s = g_screens[o];
        if (ctrl == s.place) return what = kPlace, static_cast<int32_t>(o);
        if (ctrl == s.lap) return what = kLap, static_cast<int32_t>(o);
        if (ctrl == s.item) return what = kFrameNext, static_cast<int32_t>(o);
    }
    return -1;
}
bool OnFor(uint32_t owner) { return g_page != 0 && g_inRaceScene && owner < kMaxScreens && g_screens[owner].place != 0; }

// The page asks every control to draw in every layer and every cell's turn: true when `ctrl` really draws in this one.
bool Drawing(CpuContext* ctx, uint32_t ctrl) { return UIControl(ctrl).Pass().Get() == ctx->gpr[4] && UIControl(ctrl).Hidden().Get() == 0; }

float RootScale(uint32_t ctrl) { return std::fabs(Pane(UIControl(ctrl).RootPanePointer().Get()).ScaleY().Get()); }

// Where the place, the lap and the twist's count with its coins are drawn on each screen, as shares of its cell (from the left, from the bottom): the
// incoming-item badge keeps clear of them (ClearOfNumbers).
struct Drawn2 {
    bool on = false;
    Box place{}, lap{}, count{};
};
std::array<Drawn2, kMaxScreens> g_drawn{};
Box InCell(uint32_t owner, uint32_t ctrl, float x0, float x1, float y0, float y1) {
    const Rect c = CellInLayer(owner, g_hudHalfW, g_hudHalfH);
    const Pane root(UIControl(ctrl).RootPanePointer().Get());
    const float tx = root.TransX().Get() - c.x, ty = root.TransY().Get() - (c.top - c.h), sx = root.ScaleX().Get(), sy = root.ScaleY().Get();
    return {(tx + x0 * sx) / c.w, (tx + x1 * sx) / c.w, (ty + y0 * sy) / c.h, (ty + y1 * sy) / c.h};
}

void DrawPlace(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t root = UIControl(s.place).RootPanePointer().Get();
    const uint32_t null = FindChildPane(root, "race_null");
    const uint32_t position = null != 0 ? FindChildPane(null, "position") : 0u;
    if (position == 0 || KindOf(position) != PaneKind::Picture) return;
    const uint32_t shadow = FindChildPane(null, "position_sha"), flash = FindChildPane(null, "position_l_00");
    const int32_t n = NumberOf(position, true);
    const Box b = PlaceBox();
    const float tall = b.y1 - b.y0;
    const Sheet* sheet = n >= 1 ? SheetFor(kSheetPlace, tall * RootScale(s.place) * SurfaceHeight() / 456.0f) : nullptr;
    bool ok = false;
    const uint32_t colour = Colour(position);
    if (sheet != nullptr) {
        const Sheet::Slot& slot = sheet->slots[static_cast<size_t>(n) - 1];
        const float unit = tall / sheet->ph, wide = slot.inkW * unit;
        const float x = LeftSide(owner) ? b.x0 : b.x1 - wide;
        ok = Put(ctx, s.place, position, position, s.panes[kPlace], *sheet, slot, x, b.y0, unit, colour, colour,
                 Memory::Read8(position + twist_digits::kGlbAlpha), twist_digits::ChainVisible(position));
        if (g_state.active) g_drawn[owner].place = InCell(owner, s.place, x, x + wide, b.y0, b.y0 + slot.inkH * unit), g_drawn[owner].on = true;
        // The game's flash when a place is won or lost: a white ghost of the number, growing and fading. Its white is its
        // material's colours, so ours takes them; its shade alone, or it would be drawn twice as strong.
        if (ok && flash != 0) {
            const uint8_t a = Pane(flash).Alpha().Get();
            if (a != 0) {
                Pair& ghost = s.panes[kFlash];
                const uint32_t top = Memory::Read32(flash + twist_coins::kPicVtxColours), bottom = Memory::Read32(flash + twist_coins::kPicVtxColours + 8);
                // (it grows from its pane's origin, where the game's number is centred: ours kept centred on our number)
                const float k = std::max(0.1f, Pane(flash).ScaleX().Get() / std::max(0.1f, Pane(position).ScaleX().Get()));
                const float gx = (x + 0.5f * wide) / k - 0.5f * wide, half = 0.5f * slot.inkH * unit, gy = (b.y0 + half) / k - half;
                if (Put(ctx, s.place, flash, flash, ghost, *sheet, slot, gx, gy, unit, top, bottom, Memory::Read8(flash + twist_digits::kGlbAlpha),
                        twist_digits::ChainVisible(flash))) {
                    const uint32_t from = Memory::Read32(flash + 0x28), to = Memory::Read32(ghost.shade + 0x28);
                    if (IsGuestPointer(from) && IsGuestPointer(to)) twist_coins::Copy(to + twist_digits::kMatColours, from + twist_digits::kMatColours, twist_digits::kMatColoursSize);
                    Pane(ghost.shade).Alpha().Set(static_cast<uint8_t>(0.6f * a)); // (the game's ghost is see-through inside its edge, ours is solid)
                    Pane light(ghost.light);
                    light.Flags().Set(static_cast<uint8_t>(light.Flags().Get() & ~Pane::kFlagVisible));
                }
            } else {
                Hide(s.panes[kFlash]);
            }
        }
    }
    if (!ok) Hide(s.panes[kPlace]), Hide(s.panes[kFlash]);
    for (const uint32_t p : {position, shadow, flash})
        if (p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, p != shadow);
}
void DrawLap(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t root = UIControl(s.lap).RootPanePointer().Get();
    const uint32_t digit = FindChildPane(root, "race_null");
    if (digit == 0 || KindOf(digit) != PaneKind::Picture) return;
    const uint32_t slash = FindChildPane(digit, "slash"), total = FindChildPane(digit, "lap_riight"), word = FindChildPane(digit, "lap_text");
    const int32_t n = NumberOf(digit, false);
    const uint32_t laps = Laps();
    bool ok = false;
    if (n >= 1 && laps >= 1 && laps <= 9 && static_cast<uint32_t>(n) <= laps) {
        const Box b = LapBox(owner);
        const float tall = b.y1 - b.y0;
        const uint32_t kind = kSheetLap + laps + (Word(owner) ? 128u : 0u);
        if (const Sheet* sheet = SheetFor(kind, tall * RootScale(s.lap) * SurfaceHeight() / 456.0f); sheet != nullptr) {
            const Sheet::Slot& slot = sheet->slots[static_cast<size_t>(n) - 1];
            const float unit = tall / slot.inkH, wide = slot.inkW * unit;
            const float x = LeftSide(owner) ? b.x0 : b.x1 - wide;
            const uint32_t colour = Colour(digit);
            if (g_state.active) g_drawn[owner].lap = InCell(owner, s.lap, x, x + wide, b.y0, b.y1);
            ok = Put(ctx, s.lap, digit, digit, s.panes[kLap], *sheet, slot, x, b.y0, unit, colour, colour,
                     Memory::Read8(digit + twist_digits::kGlbAlpha), twist_digits::ChainVisible(digit));
        }
    }
    if (!ok) Hide(s.panes[kLap]);
    for (const uint32_t p : {digit, slash, total, word})
        if (p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, p == digit);
}
void DrawFrame(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t root = UIControl(s.item).RootPanePointer().Get();
    const uint32_t null = FindChildPane(root, "race_null");
    const uint32_t digit = FindChildPane(UIControl(s.lap).RootPanePointer().Get(), "race_null");
    if (null == 0 || digit == 0) return;
    const Sheet* sheet = SheetFor(kSheetFrame, 2.0f * kFrameHalf * RootScale(s.item) * SurfaceHeight() / 456.0f);
    if (sheet == nullptr) return;
    const uint32_t colour = Colour(digit);
    const std::tuple<Element, const char*, const char*> kBoxes[] = {{kFrameNext, "item_next_null", "hilight_next"}, {kFrameCurr, "item_curr_null", "hilight_curr"}};
    for (const auto& [element, group, glass] : kBoxes) {
        const uint32_t g = FindChildPane(null, group);
        const uint32_t box = g != 0 ? FindChildPane(g, glass) : 0u;
        if (box == 0 || KindOf(box) != PaneKind::Picture) continue;
        Put(ctx, s.item, box, digit, s.panes[element], *sheet, sheet->slots[0], -kFrameHalf, kFrameY - kFrameHalf, 2.0f * kFrameHalf / sheet->slots[0].inkH,
            colour, colour, Memory::Read8(box + twist_digits::kGlbAlpha), twist_digits::ChainVisible(box));
    }
}
// Before a control draws (CupTwistBeforeControlDraw).
void BeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    Element what = kElements;
    const int32_t owner = OwnerOf(ctrl, what);
    if (owner < 0 || !Drawing(ctx, ctrl)) return;
    if (what == kPlace) DrawPlace(ctx, static_cast<uint32_t>(owner));
    if (what == kLap) DrawLap(ctx, static_cast<uint32_t>(owner));
    if (what == kFrameNext) DrawFrame(ctx, static_cast<uint32_t>(owner));
}
// The cup twist's count or "+1" / "-1" (twist_digits::Show's place and rules, for the small HUD's screens).
bool ShowCount(CpuContext* ctx, uint32_t ctrl, uint32_t text, uint32_t tile, float centreX, size_t owner, bool pop) {
    if (!OnFor(static_cast<uint32_t>(owner)) || tile >= twist_digits::kTiles || !IsGuestPointer(text)) return false;
    if (!Drawing(ctx, ctrl)) return true;
    const uint32_t digit = FindChildPane(UIControl(g_screens[owner].lap).RootPanePointer().Get(), "race_null");
    if (digit == 0 || KindOf(digit) != PaneKind::Picture) return false;
    static std::array<float, kMaxScreens> s_tall{}, s_text{};
    const twist_digits::Mtx2 m = twist_digits::Glb(text);
    const float textTall = Memory::ReadFloat32(text + kTextBoxFontH) * twist_digits::ScaleY(m);
    float tall = kCountTall * RootScale(ctrl);
    if (pop) {
        if (s_tall[owner] <= 0.0f || s_text[owner] <= 0.0f) return false; // (the count first)
        tall = s_tall[owner] * textTall / s_text[owner];
    } else {
        s_tall[owner] = tall, s_text[owner] = textTall;
    }
    if (!(tall > 0.0f) || twist_digits::ScaleY(m) <= 1e-6f) return false;
    const Sheet* sheet = SheetFor(kSheetCount, s_tall[owner] * SurfaceHeight() / 456.0f);
    if (sheet == nullptr) return false;
    const Sheet::Slot& slot = sheet->slots[tile];
    const float unit = tall / slot.inkH / twist_digits::ScaleY(m);
    float cx = 0.0f, cy = 0.0f;
    twist_digits::BoxCentre(text, cx, cy);
    if (!std::isnan(centreX)) {
        float lx = 0.0f, ly = 0.0f;
        twist_digits::ToLocal(m, centreX, m.c * cx + m.d * cy + m.ty, lx, ly);
        cx = lx;
    }
    if (!pop && g_state.active) { // (its digit and, over it, as much as a full stack: 14 units either side of the coins' centre)
        const float half = std::max(14.0f, 0.5f * slot.inkW * kCountTall / slot.inkH), up = 0.5f * kCountTall;
        g_drawn[owner].count = InCell(static_cast<uint32_t>(owner), ctrl, twist_coins::kPointX - half, twist_coins::kPointX + half, 2.0f - up,
                                      tile == 0 ? 2.0f + up : std::max(2.0f + up, twist_coins::FullTop()));
    }
    const uint32_t colour = Colour(digit);
    if (!Put(ctx, ctrl, text, digit, g_screens[owner].panes[pop ? kPop : kCount], *sheet, slot, cx - 0.5f * slot.inkW * unit, cy - 0.5f * slot.inkH * unit, unit,
             colour, colour, Memory::Read8(text + twist_digits::kGlbAlpha), twist_digits::ChainVisible(text))) {
        return false;
    }
    Memory::Write32(text + kTextBoxColorTop, Memory::Read32(text + kTextBoxColorTop) & 0xFFFFFF00u);
    Memory::Write32(text + kTextBoxColorBottom, Memory::Read32(text + kTextBoxColorBottom) & 0xFFFFFF00u);
    return true;
}
} // namespace small_hud
} // namespace

// The race HUD's controls are built (RaceHUD::InitCtrlRaceBase): the small HUD's art read, its screens noted, and the
// solver's boxes for them set (hud_layout.part.h).
void SmallHudBuilt(CpuContext* ctx, uint32_t page) {
    using namespace small_hud;
    g_page = 0;
    g_screens = {};
    g_drawn = {};
    g_seenCount = 0;
    const uint32_t scenario = RaceScenario();
    if (From() == 0 || scenario == 0) return;
    const bool grid = g_state.active && !SmallSplit();
    const uint32_t screens = grid ? g_state.screens : mkw::RaceScenario(scenario).ScreenCount().Get();
    if (screens < static_cast<uint32_t>(From())) return;
    for (const HudControl& c : grid ? g_hudControls : g_hud14Controls) {
        if (c.owner < 0 || c.owner >= static_cast<int32_t>(kMaxScreens)) continue;
        // (A TV with one or two players is the game's own one- or two-player screen, its big solid numbers included.)
        if (grid && OwnHud(UnevenSide(static_cast<uint32_t>(c.owner)))) continue;
        Screen& s = g_screens[static_cast<size_t>(c.owner)];
        if (c.name.rfind("CtrlRaceRankNum", 0) == 0) s.place = c.ctrl;
        if (c.name.rfind("CtrlRaceLap", 0) == 0) s.lap = c.ctrl;
        if (c.name.rfind("CtrlRaceItemWindow", 0) == 0) s.item = c.ctrl;
    }
    uint32_t position = 0, digit = 0;
    for (Screen& s : g_screens) {
        if (s.place == 0 || s.lap == 0 || s.item == 0) { // (battle: no place or lap)
            s = {};
            continue;
        }
        if (position == 0) position = FindPaneDeep(UIControl(s.place).RootPanePointer().Get(), "position");
        if (digit == 0) digit = FindChildPane(UIControl(s.lap).RootPanePointer().Get(), "race_null");
    }
    if (position == 0 || digit == 0) return;
    if (g_letter == 0 || NumberOf(position, true) < 0) {
        g_seenCount = 0;
        if (!LoadGlyphs() || !LoadPlaces(position)) {
            RT_LOGF("eight-view", "small hud: the place pictures aren't as expected: the game's own HUD%c", 10);
            return;
        }
        for (size_t i = 0; i < 2; ++i)
            for (uint32_t n = 0; n < 10; ++n) {
                const Bytes d = ReadArt(i == 0 ? 0 : g_letter, "game_image/timg/tt_d_number_3d_%02u.tpl", n);
                if (const auto t = Header(d); t) g_digitKey[i][n] = KeyOf(d, *t), g_digitBytes = t->bytes;
            }
        // The word: the picture the game shows for it.
        const uint32_t word = FindChildPane(digit, "lap_text");
        const uint32_t image = word != 0 ? ImageOf(word) : 0u;
        g_word.reset();
        for (const char* name : {"game_image/timg/tt_lap_E.tpl", "game_image/timg/tt_lap_F.tpl", "game_image/timg/tt_lap_S.tpl", "game_image/timg/tt_lap_G.tpl",
                                 "game_image/timg/tt_lap_I.tpl", "game_image/timg/tt_lap_J.tpl"}) {
            const Bytes d = ReadArt(g_letter, name, 0);
            const auto t = Header(d);
            if (t && image != 0 && KeyOfGuest(image, t->bytes) == KeyOf(d, *t)) g_word = Whole(d);
        }
        RT_LOGF("eight-view", "small hud: places from Race_%c, word %s%c", g_letter, g_word ? "found" : "not found", 10);
    }
    TakeArena(ctx);
    if (g_arena == 0) return;
    g_page = page;
    if (!grid) return;
    for (MeasuredControl& m : g_inkBoxes) {
        for (uint32_t o = 0; o < kMaxScreens; ++o) {
            const Screen& s = g_screens[o];
            if (s.place == 0 || (m.ctrl != s.place && m.ctrl != s.lap && m.ctrl != s.item)) continue;
            const Box b = m.ctrl == s.place ? PlaceBox() : m.ctrl == s.lap ? LapBox(o) : Box{-kFrameHalf, kFrameHalf, kFrameY - kFrameHalf, kFrameY + kFrameHalf};
            m.box.x0 = b.x0, m.box.x1 = b.x1, m.box.y0 = b.y0, m.box.y1 = b.y1;
            m.compact = m.box;
        }
    }
}
// The incoming-item badge of a screen, its centre at share (x, y) of the cell and (hw, hh) half its size: moved sideways,
// towards the middle, by the least that clears the place and the lap, or the count on the other side. Its height and when it shows stay the game's.
void SmallHudClearOfNumbers(uint32_t owner, float& x, float y, float hw, float hh) {
    if (!small_hud::OnFor(owner) || !small_hud::g_drawn[owner].on) return;
    const small_hud::Drawn2& d = small_hud::g_drawn[owner];
    constexpr float kGap = 0.012f;
    for (int n = 0; n < 2; ++n)
        for (const auto& [b, inward] : {std::pair{d.place, small_hud::LeftSide(owner)}, std::pair{d.lap, small_hud::LeftSide(owner)},
                                        std::pair{d.count, !small_hud::LeftSide(owner)}}) {
            if (b.x1 <= b.x0 || y + hh <= b.y0 || y - hh >= b.y1 || x + hw <= b.x0 - kGap || x - hw >= b.x1 + kGap) continue;
            x = inward ? b.x1 + kGap + hw : b.x0 - kGap - hw;
        }
}
bool SmallHudOn(uint32_t owner) { return small_hud::OnFor(owner); }
