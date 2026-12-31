// Part of eight_view_mode.cpp: how the race HUD's numbers and frame are painted (docs/8-player/128-small-screen-hud.md).
// Included once from small_hud.part.h, inside its namespace. Plain arithmetic: no game memory, no files, so the test
// program can build it alone and any thread may run it.
//
// The finish is brushed metal, the same for every piece at every size: one curve of light from top to bottom, faint long
// streaks, a thin light rim (brighter at the top), a dark steel side in flat planes, a thin black outline and a soft shadow
// down and to the left. The shapes are race_hud_letters.part.h's.
struct Shape {                         // a piece ready to paint, at kUp samples a texel
    int w = 0, h = 0;
    std::vector<float> face, solid;    // texels inside (+) or outside (-) the face's edge and the whole piece's
    std::vector<float> side;           // how lit the side is, 1 as a plain one
    Mask tail;                         // the suffix's face
    float top = 0, bottom = 1;         // the face's rows
    float line = 1, rim = 1;           // its black lines' and light edge's weight
};
Shape ShapeOf(const Solid& from) {
    constexpr int kPad = 2; // (its solid part goes to the grid's border)
    const int w = from.w + 2 * kPad, h = from.h + 2 * kPad;
    Shape s;
    s.w = from.w, s.h = from.h, s.line = from.line, s.rim = from.rim, s.side = from.side;
    Mask face(size_t(w) * size_t(h), 0), solid = face;
    int top = from.h, bottom = 0;
    for (int y = 0; y < from.h; ++y)
        for (int x = 0; x < from.w; ++x) {
            const size_t k = size_t(y) * size_t(from.w) + size_t(x), o = size_t(y + kPad) * size_t(w) + size_t(x + kPad);
            face[o] = from.face[k], solid[o] = from.solid[k];
            if (from.face[k] != 0) top = std::min(top, y), bottom = std::max(bottom, y);
        }
    const std::vector<float> fi = Distance(Not(face), w, h), fo = Distance(face, w, h), si = Distance(Not(solid), w, h);
    s.tail.resize(from.face.size());
    for (size_t k = 0; k < from.face.size(); ++k) s.tail[k] = from.face[k] == 2 ? 1 : 0;
    s.face.resize(from.face.size()), s.solid.resize(from.face.size());
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            const size_t k = size_t(y + kPad) * size_t(w) + size_t(x + kPad), o = size_t(y) * size_t(s.w) + size_t(x);
            s.face[o] = (face[k] != 0 ? fi[k] - 0.5f : 0.5f - fo[k]) / kUp;
            s.solid[o] = solid[k] != 0 ? (si[k] - 0.5f) / kUp : -1.0f;
        }
    s.top = static_cast<float>(top), s.bottom = static_cast<float>(std::max(bottom, top + 1));
    return s;
}

// One picture at its size on screen. Its colours are left open: each pixel says how it is mixed from a player's three (shaded,
// lit and rim: small_hud.part.h's kTones), so one picture serves them all: from shaded to lit by `lit`, from there to the rim
// by `rim`, times `level` (0: the black outline). The shadow is apart.
struct Tile {
    int w = 0, h = 0;             // pixels, with room for the shadow
    int inkX = 0, inkY = 0;       // the piece's corner in it
    int inkW = 0, inkH = 0;       // the piece's own size: to its outline, without the shadow
    std::vector<float> lit, rim, level, cover, shadow, tail; // (tail: how much of a pixel is the suffix's face)
    void Size(int ww, int hh) {
        w = ww, h = hh;
        for (std::vector<float>* v : {&lit, &rim, &level, &cover, &shadow, &tail}) v->assign(size_t(w) * size_t(h), 0.0f);
    }
};
struct Mixed { // the samples of one pixel: their average is exact in any three colours
    float n = 0.0f, level = 0.0f, rim = 0.0f, lit = 0.0f;
    void Add(float l, float r, float b) { n += 1.0f, level += b, rim += b * r, lit += b * (1.0f - r) * l; }
    void Set(Tile& t, size_t o, float of) const {
        if (n <= 0.0f) return;
        t.cover[o] = n / of, t.level[o] = level / n;
        t.rim[o] = level > 0.0f ? rim / level : 0.0f;
        t.lit[o] = level - rim > 1e-5f ? lit / (level - rim) : 0.0f;
    }
};
constexpr float kShadowX = 0.085f, kShadowY = 0.075f, kShadowDark = 0.50f; // of the height: to the left, down
float ShadowBlur(float high) { return std::max(0.6f, 0.012f * high); }
// The shadow of what `cover` holds, cast (dx, dy) pixels.
void Cast(Tile& t, std::vector<float> cover, float dx, float dy, float blur) {
    Blur(cover, t.w, t.h, blur, blur);
    const int ix = static_cast<int>(std::floor(dx)), iy = static_cast<int>(std::floor(dy));
    const float fx = dx - static_cast<float>(ix), fy = dy - static_cast<float>(iy);
    const auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= t.w || y >= t.h ? 0.0f : cover[size_t(y) * size_t(t.w) + size_t(x)]; };
    for (int y = 0; y < t.h; ++y)
        for (int x = 0; x < t.w; ++x) {
            const int sx = x - ix, sy = y - iy;
            t.shadow[size_t(y) * size_t(t.w) + size_t(x)] =
                kShadowDark * ((at(sx, sy) * (1 - fx) + at(sx - 1, sy) * fx) * (1 - fy) + (at(sx, sy - 1) * (1 - fx) + at(sx - 1, sy - 1) * fx) * fy);
        }
}
// The face is a player's shaded colour where the metal is this bright, the lit one at 1, and over 1 on its way to their light
// colour, which lies this far from the lit one towards the rim's.
constexpr float kDeepAt = 0.60f, kBandToRim = 0.66f;
// How bright the metal is from the top of a face (0) to its bottom (1).
float Ramp(float t) {
    constexpr float kAt[] = {0.0f, 0.12f, 0.40f, 0.50f, 0.53f, 0.72f, 1.0f}, kTo[] = {0.62f, 0.74f, 1.0f, 1.16f, 0.60f, 0.70f, 0.98f};
    if (t <= 0.0f) return kTo[0];
    for (int i = 1; i < 7; ++i)
        if (t <= kAt[i]) return kTo[i - 1] + (kTo[i] - kTo[i - 1]) * (t - kAt[i - 1]) / (kAt[i] - kAt[i - 1]);
    return kTo[6];
}
// The metal's streaks: about 1 either way, long across and thin down. In shares of the piece's height.
struct Streaks {
    static constexpr int kW = 256, kH = 256;
    std::vector<float> v;
    Streaks() : v(size_t(kW) * kH) {
        uint32_t seed = 0x2545F491u;
        const auto next = [&] {
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5;
            return static_cast<float>(seed & 0xFFFFu) / 65535.0f - 0.5f;
        };
        for (float& f : v) f = next() + next() + next();
        Blur(v, kW, kH, 14.0f, 0.9f);
        double sum = 0.0;
        for (const float f : v) sum += double(f) * double(f);
        const float k = 1.0f / static_cast<float>(std::sqrt(sum / static_cast<double>(v.size())));
        for (float& f : v) f *= k;
    }
    float At(float x, float y) const { // (160 samples the height)
        const int ix = static_cast<int>(x * 160.0f), iy = static_cast<int>(y * 160.0f);
        const int px = ix % (2 * kW), py = iy % (2 * kH);
        return v[size_t(py < kH ? py : 2 * kH - 1 - py) * kW + size_t(px < kW ? px : 2 * kW - 1 - px)];
    }
};
// `high` pixels tall.
Tile Paint(const Shape& s, int high) {
    static const Streaks streaks;
    Tile t;
    const float step = static_cast<float>(s.h) / static_cast<float>(high); // samples a pixel
    const float hf = static_cast<float>(high), blur = ShadowBlur(hf);
    const int spread = static_cast<int>(std::ceil(2.5f * blur));
    const int left = static_cast<int>(std::ceil(kShadowX * hf)) + spread + 1, below = static_cast<int>(std::ceil(kShadowY * hf)) + spread + 1;
    t.inkW = std::max(1, static_cast<int>(std::lround(static_cast<float>(s.w) / step))), t.inkH = high;
    t.inkX = left, t.inkY = 2;
    t.Size(left + t.inkW + 2, 2 + high + below);
    const float stepX = static_cast<float>(s.w) / static_cast<float>(t.inkW);
    const float tall = static_cast<float>(s.h) / kUp;              // texels
    const float small = std::max(1.0f, std::pow(72.0f / hf, 0.35f)); // the thin lines stay visible on small pieces
    const float rim = 0.020f * tall * small * s.rim, edge = 0.022f * tall * s.line, gap = 0.013f * tall * small * s.line;
    const float soft = std::max(0.5f, 0.5f * step / kUp);          // a line's edge, texels
    const int n = std::clamp(static_cast<int>(std::ceil(step)), 2, 6);
    for (int y = 0; y < high; ++y)
        for (int x = 0; x < t.inkW; ++x) {
            Mixed mix;
            float tail = 0.0f;
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const float fx = (static_cast<float>(x) + (static_cast<float>(i) + 0.5f) / static_cast<float>(n)) * stepX;
                    const float fy = (static_cast<float>(y) + (static_cast<float>(j) + 0.5f) / static_cast<float>(n)) * step;
                    const size_t k = size_t(std::min(s.h - 1, static_cast<int>(fy))) * size_t(s.w) + size_t(std::min(s.w - 1, static_cast<int>(fx)));
                    if (s.solid[k] < 0.0f) continue;
                    const float down = std::clamp((fy - s.top) / (s.bottom - s.top), 0.0f, 1.0f);
                    if (s.face[k] > 0.0f) {
                        tail += s.tail[k] != 0 ? 1.0f : 0.0f;
                        const float r = Ramp(std::clamp(down + 0.05f * fx / static_cast<float>(s.w) - 0.02f, 0.0f, 1.0f)) *
                                        (1.0f + 0.03f * streaks.At(fx / static_cast<float>(s.h), fy / static_cast<float>(s.h)));
                        const float band = kBandToRim * std::clamp((r - 1.0f) * 4.4f, 0.0f, 0.75f);
                        const float line = std::clamp((rim - s.face[k]) / soft + 0.5f, 0.0f, 1.0f) * std::clamp(1.0f - 0.42f * down, 0.0f, 1.0f);
                        mix.Add(std::clamp((r - kDeepAt) / (1.0f - kDeepAt), 0.0f, 1.0f), 1.0f - (1.0f - band) * (1.0f - line), 1.0f);
                    } else {
                        const float lit = (1.0f - std::clamp((edge - s.solid[k]) / soft + 0.5f, 0.0f, 1.0f)) * (1.0f - std::clamp((gap + s.face[k]) / soft + 0.5f, 0.0f, 1.0f));
                        mix.Add(0.0f, 1.0f, (34.0f + 30.0f * (1.0f - down)) / 255.0f * lit * s.side[k]);
                    }
                }
            mix.Set(t, size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX), static_cast<float>(n * n));
            t.tail[size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX)] = tail / static_cast<float>(n * n);
        }
    Cast(t, t.cover, -kShadowX * hf, kShadowY * hf, blur);
    return t;
}
// `b` set into `a`'s tile with its piece's corner (x, y) from `a`'s; the result's height is `a`'s.
Tile Beside(const Tile& a, const Tile& b, int x, int y) {
    Tile t;
    const int ax = std::max(a.inkX, b.inkX - x), ay = std::max(a.inkY, b.inkY - y);
    t.inkX = ax, t.inkY = ay, t.inkH = std::max(a.inkH, y + b.inkH), t.inkW = std::max(a.inkW, x + b.inkW);
    t.Size(std::max(ax - a.inkX + a.w, ax + x - b.inkX + b.w), std::max(ay - a.inkY + a.h, ay + y - b.inkY + b.h));
    const auto lay = [&](const Tile& s, int dx, int dy) {
        for (int yy = 0; yy < s.h; ++yy)
            for (int xx = 0; xx < s.w; ++xx) {
                const size_t k = size_t(yy) * size_t(s.w) + size_t(xx), o = size_t(yy + dy) * size_t(t.w) + size_t(xx + dx);
                if (s.cover[k] > t.cover[o]) t.cover[o] = s.cover[k], t.level[o] = s.level[k], t.rim[o] = s.rim[k], t.lit[o] = s.lit[k];
                t.shadow[o] = std::max(t.shadow[o], s.shadow[k]);
            }
    };
    lay(a, ax - a.inkX, ay - a.inkY), lay(b, ax + x - b.inkX, ay + y - b.inkY);
    return t;
}
// The item window's frame, `high` pixels across: a raised metal band lit from the top left between two black lines.
constexpr float kFrameOpen = 0.10f; // the band and its lines, of its width: what is inside is clear
Tile PaintFrame(int high) {
    Tile t;
    const float hf = static_cast<float>(high), blur = ShadowBlur(hf), cast = 0.05f * hf;
    const int spread = static_cast<int>(std::ceil(2.5f * blur)) + static_cast<int>(std::ceil(cast)) + 1;
    t.inkW = t.inkH = high, t.inkX = spread, t.inkY = 2;
    t.Size(spread + high + 2, 2 + high + spread);
    std::vector<float> full(t.cover.size(), 0.0f);
    const float a = 0.018f * hf, b = 0.082f * hf, g = kFrameOpen * hf, shine = std::max(1.0f, 0.012f * hf);
    for (int y = 0; y < high; ++y)
        for (int x = 0; x < high; ++x) {
            Mixed mix;
            for (int i = 0; i < 16; ++i) {
                const float l = static_cast<float>(x) + (static_cast<float>(i % 4) + 0.5f) / 4.0f, u = static_cast<float>(y) + (static_cast<float>(i / 4) + 0.5f) / 4.0f;
                const float r = hf - l, d = hf - u, m = std::min({l, r, u, d});
                if (m >= g) continue;
                if (m >= a && m < a + shine && (m == u || m == l)) mix.Add(1.0f, 0.85f, 1.0f);
                else if (m < a || m >= b) mix.Add(0.0f, 1.0f, 0.035f);
                else if (m == u) mix.Add(1.0f, 0.08f, 1.0f);
                else mix.Add(0.0f, 0.0f, m == l ? 1.0f : m == d ? 0.55f : 0.71f); // (the shaded colour, not the lit one darkened)
            }
            const size_t o = size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX);
            full[o] = 1.0f;
            mix.Set(t, o, 16.0f);
        }
    Cast(t, std::move(full), -cast, cast, blur);
    // (Not through the window: only what falls outside the frame.)
    for (int y = static_cast<int>(a); y < high - static_cast<int>(a); ++y)
        for (int x = static_cast<int>(a); x < high - static_cast<int>(a); ++x) t.shadow[size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX)] = 0.0f;
    return t;
}
