// Part of eight_view_mode.cpp: the shapes of the race HUD's letters (docs/8-player/128-small-screen-hud.md). Included once from
// small_hud.part.h, inside its namespace, before race_hud_paint.part.h. Plain arithmetic: no game memory, no files, so the
// test program can build it alone and any thread may run it.
//
// The game's numbers are all straight sides and sharp corners, its suffixes and the word LAP are curved. Both are worked out
// from the disc's pictures as the race HUD is first built: the numbers as polygons, each corner where its two sides cross, so
// they are as sharp at any size. Outline and side are made from those, not from the pictures.
struct Art { // a picture in texels: `l` its brightness (0-1)
    int w = 0, h = 0;
    std::vector<float> l;
    float L(int x, int y) const { return l[size_t(y) * size_t(w) + size_t(x)]; }
    void Size(int ww, int hh) { w = ww, h = hh, l.assign(size_t(w) * size_t(h), 0.0f); }
};
struct Picture {
    Art art;
    std::vector<float> alpha;
};

// ---- grids ----
constexpr int kUp = 4;                 // shapes are worked out at this many samples a texel
using Mask = std::vector<uint8_t>;     // (a grid's, row by row)
// Distance (samples) from every sample to the nearest one in `in`.
std::vector<float> Distance(const Mask& in, int w, int h) {
    constexpr float kFar = 1e9f;
    std::vector<float> d(in.size());
    const int n = std::max(w, h);
    std::vector<float> f(static_cast<size_t>(n)), z(static_cast<size_t>(n) + 1);
    std::vector<int> v(static_cast<size_t>(n));
    for (int x = 0; x < w; ++x) { // down the columns: steps to the nearest
        float since = kFar;
        for (int y = 0; y < h; ++y) {
            const size_t k = size_t(y) * size_t(w) + size_t(x);
            since = in[k] != 0 ? 0.0f : since + 1.0f;
            d[k] = since;
        }
        since = kFar;
        for (int y = h - 1; y >= 0; --y) {
            const size_t k = size_t(y) * size_t(w) + size_t(x);
            since = in[k] != 0 ? 0.0f : since + 1.0f;
            d[k] = std::min(d[k], since);
        }
    }
    for (int y = 0; y < h; ++y) { // along the rows: the lower envelope of the parabolas
        float* row = &d[size_t(y) * size_t(w)];
        int count = 0;
        for (int x = 0; x < w; ++x) {
            f[size_t(x)] = row[x] >= 1e8f ? kFar : row[x] * row[x];
            if (f[size_t(x)] >= kFar) continue;
            float at = -kFar;
            while (count > 0) {
                const int q = v[size_t(count) - 1];
                at = ((f[size_t(x)] + static_cast<float>(x) * static_cast<float>(x)) - (f[size_t(q)] + static_cast<float>(q) * static_cast<float>(q))) / static_cast<float>(2 * (x - q));
                if (at > z[size_t(count) - 1]) break;
                --count, at = -kFar;
            }
            v[size_t(count)] = x, z[size_t(count)] = at, ++count;
        }
        if (count == 0) {
            for (int x = 0; x < w; ++x) row[x] = 1e6f;
            continue;
        }
        for (int x = 0, k = 0; x < w; ++x) {
            while (k + 1 < count && z[size_t(k) + 1] < static_cast<float>(x)) ++k;
            const float dx = static_cast<float>(x - v[size_t(k)]);
            row[x] = std::sqrt(dx * dx + f[size_t(v[size_t(k)])]);
        }
    }
    return d;
}
Mask Not(const Mask& a) {
    Mask o(a.size());
    for (size_t i = 0; i < a.size(); ++i) o[i] = a[i] == 0 ? 1 : 0;
    return o;
}
// Joined parts of `in` (4 ways): each one's samples and box.
struct Part {
    std::vector<int> at;
    int x0 = 1 << 30, x1 = -1, y0 = 1 << 30, y1 = -1;
    bool border = false;
};
std::vector<Part> PartsOf(const Mask& in, int w, int h) {
    std::vector<Part> out;
    Mask seen(in.size(), 0);
    for (int s = 0; s < w * h; ++s) {
        if (in[size_t(s)] == 0 || seen[size_t(s)] != 0) continue;
        Part p;
        seen[size_t(s)] = 1;
        p.at.push_back(s);
        for (size_t i = 0; i < p.at.size(); ++i) {
            const int k = p.at[i], x = k % w, y = k / w;
            p.x0 = std::min(p.x0, x), p.x1 = std::max(p.x1, x), p.y0 = std::min(p.y0, y), p.y1 = std::max(p.y1, y);
            p.border |= x == 0 || y == 0 || x == w - 1 || y == h - 1;
            const auto visit = [&](int q) {
                if (in[size_t(q)] != 0 && seen[size_t(q)] == 0) seen[size_t(q)] = 1, p.at.push_back(q);
            };
            if (x > 0) visit(k - 1);
            if (x < w - 1) visit(k + 1);
            if (y > 0) visit(k - w);
            if (y < h - 1) visit(k + w);
        }
        out.push_back(std::move(p));
    }
    return out;
}
void FillHoles(Mask& in, int w, int h) {
    for (const Part& p : PartsOf(Not(in), w, h))
        if (!p.border)
            for (const int k : p.at) in[size_t(k)] = 1;
}
void Blur(std::vector<float>& a, int w, int h, float sx, float sy) {
    const auto kernel = [](float s) {
        std::vector<float> k;
        const int r = std::max(1, static_cast<int>(std::ceil(3.0f * s)));
        float sum = 0.0f;
        for (int i = -r; i <= r; ++i) k.push_back(std::exp(-0.5f * static_cast<float>(i * i) / (s * s))), sum += k.back();
        for (float& v : k) v /= sum;
        return k;
    };
    std::vector<float> line(static_cast<size_t>(std::max(w, h)));
    const auto run = [&](size_t start, int n, size_t step, const std::vector<float>& k) {
        const int r = static_cast<int>(k.size() / 2);
        for (int i = 0; i < n; ++i) line[size_t(i)] = a[start + size_t(i) * step];
        for (int i = 0; i < n; ++i) {
            float v = 0.0f;
            for (int j = std::max(-r, -i); j <= std::min(r, n - 1 - i); ++j) v += k[size_t(j + r)] * line[size_t(i + j)];
            a[start + size_t(i) * step] = v;
        }
    };
    if (sx > 0.0f)
        for (int y = 0; y < h; ++y) run(size_t(y) * size_t(w), w, 1, kernel(sx));
    if (sy > 0.0f)
        for (int x = 0; x < w; ++x) run(size_t(x), h, size_t(w), kernel(sy));
}
// `a` (w x h texels, with `pad` clear ones added round it) at kUp samples a texel, smoothly.
std::vector<float> Enlarge(const std::vector<float>& a, int w, int h, int pad) {
    const int W = (w + 2 * pad) * kUp, H = (h + 2 * pad) * kUp;
    float weight[kUp][4];
    for (int i = 0; i < kUp; ++i) {
        const float t = (static_cast<float>(i) + 0.5f) / kUp; // (from the texel before's centre, half a texel on)
        const float u = t < 0.5f ? t + 0.5f : t - 0.5f;
        weight[i][0] = ((-0.5f * u + 1.0f) * u - 0.5f) * u, weight[i][1] = (1.5f * u - 2.5f) * u * u + 1.0f;
        weight[i][2] = ((-1.5f * u + 2.0f) * u + 0.5f) * u, weight[i][3] = (0.5f * u - 0.5f) * u * u;
    }
    const auto from = [](int i) { return i / kUp - ((static_cast<float>(i % kUp) + 0.5f) / kUp < 0.5f ? 2 : 1); };
    std::vector<float> mid(size_t(W) * size_t(h), 0.0f), out(size_t(W) * size_t(H), 0.0f);
    for (int y = 0; y < h; ++y)
        for (int X = 0; X < W; ++X)
            for (int j = 0; j < 4; ++j) {
                const int x = from(X) + j - pad;
                if (x >= 0 && x < w) mid[size_t(y) * size_t(W) + size_t(X)] += weight[X % kUp][j] * a[size_t(y) * size_t(w) + size_t(x)];
            }
    for (int Y = 0; Y < H; ++Y)
        for (int j = 0; j < 4; ++j) {
            const int y = from(Y) + j - pad;
            if (y < 0 || y >= h) continue;
            for (int X = 0; X < W; ++X) out[size_t(Y) * size_t(W) + size_t(X)] += weight[Y % kUp][j] * mid[size_t(y) * size_t(W) + size_t(X)];
        }
    return out;
}
Mask Over(const std::vector<float>& a, float level) {
    Mask o(a.size());
    for (size_t i = 0; i < a.size(); ++i) o[i] = a[i] > level ? 1 : 0;
    return o;
}

// ---- what the pictures show ----
// The game draws a black outline round every letter, a light edge inside that, and the letter's shading inside the edge (as
// dark as the side in places). So a face is what the outline encloses and an edge runs round, with the holes it has.
struct Traced { // a picture's letters and its whole solid part, at kUp samples a texel
    int w = 0, h = 0;
    Mask face, solid;
};
enum class Lettering {
    kOutlined, // black between the letters and their side everywhere
    kEdged,    // 1st: the side touches the letter, but its light edge is unbroken
    kWord,     // LAP, TOUR, VUELTA: small, bright all over, a shade a row
    kClock,    // the clock's digits: black all round each face, their sides one dull shade; faces as thin as two texels
};
Traced Trace(const Picture& picture, Lettering how) {
    const Art& a = picture.art;
    constexpr int kPad = 4;             // clear texels round it
    constexpr float kTexel = kUp * kUp; // samples
    Traced t;
    const int w = t.w = (a.w + 2 * kPad) * kUp, h = t.h = (a.h + 2 * kPad) * kUp;
    t.solid = Over(Enlarge(picture.alpha, a.w, a.h, kPad), 0.4f);
    FillHoles(t.solid, w, h);
    std::vector<float> texels = a.l;
    if (how == Lettering::kWord)
        for (int y = 0; y < a.h; ++y) {
            float most = 0.5f;
            for (int x = 0; x < a.w; ++x) most = std::max(most, a.L(x, y));
            for (int x = 0; x < a.w; ++x) texels[size_t(y) * size_t(a.w) + size_t(x)] /= most;
        }
    if (how == Lettering::kClock) // (how much of a texel is inside: by the brightest beside it)
        for (int y = 0; y < a.h; ++y)
            for (int x = 0; x < a.w; ++x) {
                float most = 0.3f;
                for (int j = std::max(0, y - 1); j <= std::min(a.h - 1, y + 1); ++j)
                    for (int i = std::max(0, x - 1); i <= std::min(a.w - 1, x + 1); ++i) most = std::max(most, a.L(i, j));
                texels[size_t(y) * size_t(a.w) + size_t(x)] /= most;
            }
    std::vector<float> light = Enlarge(texels, a.w, a.h, kPad);
    for (size_t i = 0; i < light.size(); ++i)
        if (t.solid[i] == 0) light[i] = 0.0f;
    Mask& face = t.face;
    if (how == Lettering::kClock) {
        // A face's shading goes up to white somewhere, a side's never does.
        const std::vector<float> as = Enlarge(a.l, a.w, a.h, kPad);
        face = Over(light, 0.5f);
        for (const Part& p : PartsOf(face, w, h)) {
            const auto white = std::count_if(p.at.begin(), p.at.end(), [&](int k) { return as[size_t(k)] > 0.72f; });
            if (static_cast<float>(white) < 3.0f * kTexel)
                for (const int k : p.at) face[size_t(k)] = 0;
        }
        std::vector<float> smooth(face.begin(), face.end());
        Blur(smooth, w, h, 0.3f * kUp, 0.3f * kUp);
        face = Over(smooth, 0.5f);
        return t;
    }
    if (how == Lettering::kOutlined) {
        const Mask bright = Over(light, 0.6f), some = Over(light, 0.115f);
        face.assign(light.size(), 0);
        for (const Part& p : PartsOf(some, w, h)) {
            const auto edge = std::count_if(p.at.begin(), p.at.end(), [&](int k) { return bright[size_t(k)] != 0; });
            if (static_cast<float>(p.at.size()) > 60.0f * kTexel && static_cast<float>(edge) > 0.1f * static_cast<float>(p.at.size()))
                for (const int k : p.at) face[size_t(k)] = 1;
        }
        // Its border back to half way up the edge's brightness.
        const std::vector<float> in = Distance(Not(face), w, h), lit = Distance(bright, w, h);
        for (size_t i = 0; i < face.size(); ++i)
            if (in[i] < 1.0f * kUp && lit[i] < 1.1f * kUp && light[i] < 0.42f) face[i] = 0;
        // A gap thinner than the outline is a crack in the shading.
        const std::vector<float> clear = Distance(face, w, h);
        for (const Part& p : PartsOf(Not(face), w, h)) {
            float wide = 0.0f;
            for (const int k : p.at) wide = std::max(wide, clear[size_t(k)]);
            if (!p.border && wide < 1.3f * kUp)
                for (const int k : p.at) face[size_t(k)] = 1;
        }
    } else {
        const float blur = (how == Lettering::kWord ? 0.2f : 0.22f) * kUp;
        Blur(light, w, h, blur, blur);
        face = Over(light, how == Lettering::kWord ? 0.5f : 0.42f);
        if (how == Lettering::kEdged) {
            for (const Part& p : PartsOf(face, w, h))
                if (static_cast<float>(p.at.size()) <= 22.0f * kTexel)
                    for (const int k : p.at) face[size_t(k)] = 0;
            FillHoles(face, w, h);
        }
    }
    // Slivers and thin lines off, the grid's steps rounded; corners stay.
    const std::vector<float> in = Distance(Not(face), w, h);
    Mask core(face.size());
    for (size_t i = 0; i < core.size(); ++i) core[i] = in[i] > 1.1f * kUp ? 1 : 0;
    const std::vector<float> reach = Distance(core, w, h);
    for (size_t i = 0; i < face.size(); ++i) face[i] = face[i] != 0 && reach[i] < 1.75f * kUp ? 1 : 0;
    for (const Part& p : PartsOf(face, w, h))
        if (static_cast<float>(p.at.size()) <= 90.0f * kTexel)
            for (const int k : p.at) face[size_t(k)] = 0;
    std::vector<float> smooth(face.begin(), face.end());
    Blur(smooth, w, h, 0.5f * kUp, 0.5f * kUp);
    face = Over(smooth, 0.5f);
    return t;
}

// ---- lines ----
struct Point {
    float x = 0, y = 0;
    Point operator+(Point b) const { return {x + b.x, y + b.y}; }
    Point operator-(Point b) const { return {x - b.x, y - b.y}; }
    Point operator*(float k) const { return {x * k, y * k}; }
};
float Dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
float Cross(Point a, Point b) { return a.x * b.y - a.y * b.x; }
float Length(Point a) { return std::hypot(a.x, a.y); }
using Loop = std::vector<Point>; // a closed line, in samples (a whole number is a sample's middle)
float Area(const Loop& p) {      // (positive: clockwise on screen)
    float a = 0.0f;
    for (size_t i = 0; i < p.size(); ++i) a += Cross(p[i], p[(i + 1) % p.size()]);
    return 0.5f * a;
}
float TurnAt(Point into, Point out) { return std::fabs(std::atan2(Cross(into, out), Dot(into, out))) * 57.29578f; } // degrees
std::optional<Point> Meet(Point p, Point u, Point q, Point v) { // the line from p along u with q's along v
    const float d = Cross(u, v);
    if (std::fabs(d) < 1e-6f) return std::nullopt;
    return p + u * (Cross(q - p, v) / d);
}
// The samples round a part's outer border, in order.
Loop Walk(const Part& part, int w, int h) {
    Mask in(size_t(w) * size_t(h), 0);
    for (const int k : part.at) in[size_t(k)] = 1;
    constexpr int kX[] = {1, 1, 0, -1, -1, -1, 0, 1}, kY[] = {0, 1, 1, 1, 0, -1, -1, -1};
    const int first = *std::min_element(part.at.begin(), part.at.end());
    int x = first % w, y = first / w, d = 0;
    Loop out{{static_cast<float>(x), static_cast<float>(y)}};
    for (size_t step = 0; step < 4 * part.at.size(); ++step) {
        int e = -1;
        for (int i = 0; i < 8 && e < 0; ++i) {
            const int t = (d + 5 + i) % 8, qx = x + kX[t], qy = y + kY[t];
            if (qx >= 0 && qy >= 0 && qx < w && qy < h && in[size_t(qy) * size_t(w) + size_t(qx)] != 0) e = t;
        }
        if (e < 0) break;
        x += kX[e], y += kY[e], d = e;
        if (y * w + x == first) break;
        out.push_back({static_cast<float>(x), static_cast<float>(y)});
    }
    return out;
}
// Marks in `keep` the points of `p` between a and b that a line through the kept ones misses by more than `off`.
void Reduce(const Loop& p, size_t a, size_t b, float off, std::vector<size_t>& keep) {
    float most = 0.0f;
    size_t at = a;
    const Point t = p[b] - p[a];
    const float l = Length(t);
    for (size_t i = a + 1; i < b; ++i)
        if (const float d = l > 0.0f ? std::fabs(Cross(t, p[i] - p[a])) / l : Length(p[i] - p[a]); d > most) most = d, at = i;
    if (most < off || at == a) return;
    Reduce(p, a, at, off, keep);
    keep.push_back(at);
    Reduce(p, at, b, off, keep);
}
// A border's corners, each where the lines fitted to its two sides cross.
Loop Corners(Loop p, float off) {
    if (p.size() < 8) return p;
    Point mid;
    for (const Point q : p) mid = mid + q * (1.0f / static_cast<float>(p.size()));
    std::rotate(p.begin(), std::max_element(p.begin(), p.end(), [&](Point a, Point b) { return Length(a - mid) < Length(b - mid); }), p.end());
    p.push_back(p[0]);
    const size_t half = (p.size() - 1) / 2;
    std::vector<size_t> at{0};
    Reduce(p, 0, half, off, at);
    at.push_back(half);
    Reduce(p, half, p.size() - 1, off, at);
    const size_t n = at.size();
    std::vector<std::pair<Point, Point>> side; // a point on it, and its way
    for (size_t k = 0; k < n; ++k) {
        size_t a = at[k], b = k + 1 < n ? at[k + 1] : p.size() - 1;
        const Point ends = p[b] - p[a];
        if (const size_t m = std::max<size_t>(1, (b - a + 1) / 6); b - a + 1 > 6) a += m, b -= m; // (its ends are rounded)
        const float count = static_cast<float>(b - a + 1);
        Point c;
        for (size_t i = a; i <= b; ++i) c = c + p[i] * (1.0f / count);
        float xx = 0, xy = 0, yy = 0;
        for (size_t i = a; i <= b; ++i) xx += (p[i].x - c.x) * (p[i].x - c.x), xy += (p[i].x - c.x) * (p[i].y - c.y), yy += (p[i].y - c.y) * (p[i].y - c.y);
        const float angle = 0.5f * std::atan2(2.0f * xy, xx - yy);
        side.push_back({c, b - a + 1 > 2 ? Point{std::cos(angle), std::sin(angle)} : ends * (1.0f / std::max(Length(ends), 1e-6f))});
    }
    Loop out;
    for (size_t k = 0; k < n; ++k) {
        const auto& [c1, u1] = side[(k + n - 1) % n];
        const auto& [c2, u2] = side[k];
        const float across = std::fabs(Cross(u1, u2));
        const std::optional<Point> x = across > 0.15f ? Meet(c1, u1, c2, u2) : std::nullopt;
        out.push_back(x && Length(*x - p[at[k]]) < (across < 0.5f ? 1.6f : 3.0f) * kUp ? *x : p[at[k]]);
    }
    return out;
}
// One point a corner: a double point becomes the corner its outer sides make, points on a straight side go, and sides that are
// almost level are level. `high`: the letter's height.
Loop Tidy(Loop p, float high) {
    for (int round = 0; round < 60; ++round) {
        size_t n = p.size(), i = 0;
        for (size_t k = 1; k < n; ++k)
            if (Length(p[(k + 1) % n] - p[k]) < Length(p[(i + 1) % n] - p[i])) i = k;
        if (n > 4 && Length(p[(i + 1) % n] - p[i]) < 0.034f * high) {
            const Point a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n], d = p[(i + 2) % n], m = (b + c) * 0.5f;
            const std::optional<Point> x = Meet(a, b - a, d, c - d);
            p[i] = x && Length(*x - m) < 0.05f * high ? *x : m;
            p.erase(p.begin() + static_cast<std::ptrdiff_t>((i + 1) % n));
            continue;
        }
        bool straight = false;
        for (size_t k = 0; k < n && n > 3 && !straight; ++k)
            if (TurnAt(p[k] - p[(k + n - 1) % n], p[(k + 1) % n] - p[k]) < 9.0f) p.erase(p.begin() + static_cast<std::ptrdiff_t>(k)), straight = true;
        if (!straight) break;
    }
    for (size_t i = 0; i < p.size(); ++i) {
        Point &a = p[i], &b = p[(i + 1) % p.size()];
        if (std::fabs(a.y - b.y) < 0.045f * std::fabs(a.x - b.x)) a.y = b.y = 0.5f * (a.y + b.y);
    }
    return p;
}
// A border whose sides all run level, upright or half way between (the clock's digits): which of the eight ways each stretch
// goes, a line through each, and the corners where they cross.
Loop Eighths(const Loop& p) {
    const size_t n = p.size(), r = kUp + 1;
    if (n < 8 * r) return p;
    std::vector<int> way(n);
    for (size_t i = 0; i < n; ++i) {
        const Point d = p[(i + r) % n] - p[(i + n - r) % n];
        way[i] = static_cast<int>(std::lround(std::atan2(d.y, d.x) / 0.785398f) + 8) % 8;
    }
    struct Side {
        int way;
        size_t from, count;
    };
    std::vector<Side> sides;
    size_t first = 0;
    while (first < n && way[first] == way[(first + n - 1) % n]) ++first;
    for (size_t k = 0; k < n; ++k) {
        const size_t i = (first + k) % n;
        if (sides.empty() || sides.back().way != way[i]) sides.push_back({way[i], first + k, 0});
        ++sides.back().count;
    }
    // Stretches too short to be a side go, and what they parted is one again.
    std::erase_if(sides, [](const Side& s) { return s.count < static_cast<size_t>(kUp / 2 + 1); });
    for (size_t k = 0; k + 1 < sides.size();)
        if (sides[k].way == sides[k + 1].way) sides[k].count = sides[k + 1].from + sides[k + 1].count - sides[k].from, sides.erase(sides.begin() + static_cast<std::ptrdiff_t>(k) + 1);
        else ++k;
    if (sides.size() > 3 && sides.front().way == sides.back().way) sides.front().count += first + n - sides.back().from, sides.front().from = sides.back().from, sides.pop_back();
    if (sides.size() < 3) return p;
    const auto line = [&](const Side& s) { // its middle (the ends are rounded) and its way
        const size_t cut = s.count / 5;
        Point c;
        for (size_t i = cut; i < s.count - cut; ++i) c = c + p[(s.from + i) % n];
        const float a = static_cast<float>(s.way) * 0.785398f;
        return std::pair{c * (1.0f / static_cast<float>(s.count - 2 * cut)), Point{std::cos(a), std::sin(a)}};
    };
    // (A square corner's rounding isn't a side either.)
    for (size_t k = 0; k < sides.size() && sides.size() > 4;) {
        const int before = sides[(k + sides.size() - 1) % sides.size()].way, after = sides[(k + 1) % sides.size()].way;
        const bool corner = sides[k].way % 2 == 1 && before % 2 == 0 && after % 2 == 0 && (after - before) % 4 != 0;
        if (corner && sides[k].count < static_cast<size_t>(2 * kUp + kUp / 2)) sides.erase(sides.begin() + static_cast<std::ptrdiff_t>(k));
        else ++k;
    }
    Loop out;
    for (size_t k = 0; k < sides.size(); ++k) {
        const auto [c1, u1] = line(sides[(k + sides.size() - 1) % sides.size()]);
        const auto [c2, u2] = line(sides[k]);
        const std::optional<Point> x = Meet(c1, u1, c2, u2);
        out.push_back(x ? *x : p[sides[k].from % n]);
    }
    return out;
}
// A curved letter's border: its corners stay, what lies between them runs smoothly.
Loop Curve(const Loop& p) {
    const Loop c = Corners(p, 0.8f * kUp);
    const size_t n = c.size(), size = p.size();
    std::vector<size_t> keep;
    for (size_t i = 0; i < n && n >= 3; ++i)
        if (TurnAt(c[i] - c[(i + n - 1) % n], c[(i + 1) % n] - c[i]) > 52.0f)
            keep.push_back(static_cast<size_t>(std::min_element(p.begin(), p.end(), [&](Point a, Point b) { return Length(a - c[i]) < Length(b - c[i]); }) - p.begin()));
    std::sort(keep.begin(), keep.end());
    keep.erase(std::unique(keep.begin(), keep.end()), keep.end());
    constexpr float kSoft = 1.5f * kUp;
    const auto smooth = [&](size_t i, std::ptrdiff_t from, std::ptrdiff_t to) { // (points `from` to `to`, the last ones repeated)
        Point sum;
        float all = 0.0f;
        for (std::ptrdiff_t j = -static_cast<std::ptrdiff_t>(4 * kSoft); j <= static_cast<std::ptrdiff_t>(4 * kSoft); ++j) {
            const std::ptrdiff_t at = std::clamp(static_cast<std::ptrdiff_t>(i) + j, from, to), m = static_cast<std::ptrdiff_t>(size);
            const float k = std::exp(-0.5f * static_cast<float>(j * j) / (kSoft * kSoft));
            sum = sum + p[static_cast<size_t>((at % m + m) % m)] * k, all += k;
        }
        return sum * (1.0f / all);
    };
    Loop out;
    if (keep.size() < 2) {
        for (size_t i = 0; i < size; ++i) out.push_back(smooth(i, -static_cast<std::ptrdiff_t>(size), 2 * static_cast<std::ptrdiff_t>(size)));
        return out;
    }
    for (size_t k = 0; k < keep.size(); ++k) {
        const size_t a = keep[k], b = k + 1 < keep.size() ? keep[k + 1] : keep[0] + size;
        for (size_t i = a; i < b; ++i)
            if (i == a || b - a < 8) out.push_back(p[i % size]);
            else if (i - a >= 2 && b - i >= 2) out.push_back(smooth(i, static_cast<std::ptrdiff_t>(a), static_cast<std::ptrdiff_t>(b)));
    }
    return out;
}
// Half a sample outwards: Walk goes through the border samples' middles.
Loop ToEdge(const Loop& p) {
    const float way = Area(p) < 0.0f ? -0.5f : 0.5f;
    const size_t n = p.size();
    Loop out;
    for (size_t i = 0; i < n; ++i) {
        const Point u = p[i] - p[(i + n - 1) % n], v = p[(i + 1) % n] - p[i];
        const float lu = Length(u), lv = Length(v);
        if (lu < 1e-4f || lv < 1e-4f) continue;
        const Point a{u.y / lu, -u.x / lu}, b{v.y / lv, -v.x / lv};
        out.push_back(p[i] + (a + b) * (way / std::max(1.0f + Dot(a, b), 0.4f)));
    }
    return out;
}

// ---- letters as lines ----
struct Letters {
    std::vector<Loop> out, holes;
    float high = 0;     // the number's height, samples
    bool sharp = true;  // straight sides and corners (else a curved border)
};
struct PlaceArt {
    Letters number, tail; // "2" and "nd", on one grid: (0, 0) is the number's corner
};
// Fills `loop` in a grid with `value`.
void Fill(Mask& in, int w, int h, const Loop& loop, uint8_t value) {
    float top = 1e9f, bottom = -1e9f;
    for (const Point p : loop) top = std::min(top, p.y), bottom = std::max(bottom, p.y);
    std::vector<float> at;
    for (int y = std::max(0, static_cast<int>(std::ceil(top))); y < h && static_cast<float>(y) < bottom; ++y) {
        at.clear();
        for (size_t i = 0; i < loop.size(); ++i) {
            const Point a = loop[i], b = loop[(i + 1) % loop.size()];
            const float fy = static_cast<float>(y);
            if ((a.y <= fy) != (b.y <= fy)) at.push_back(a.y < b.y ? a.x + (b.x - a.x) * ((fy - a.y) / (b.y - a.y)) : b.x + (a.x - b.x) * ((fy - b.y) / (a.y - b.y)));
        }
        std::sort(at.begin(), at.end());
        for (size_t i = 0; i + 1 < at.size(); i += 2)
            for (int x = std::max(0, static_cast<int>(std::ceil(at[i]))); x < w && static_cast<float>(x) < at[i + 1]; ++x) in[size_t(y) * size_t(w) + size_t(x)] = value;
    }
}
Mask FaceOf(const Letters& l, int w, int h) {
    Mask face(size_t(w) * size_t(h), 0);
    for (const Loop& p : l.out) Fill(face, w, h, p, 1);
    for (const Loop& p : l.holes) Fill(face, w, h, p, 0);
    for (const Part& p : PartsOf(Not(face), w, h)) // (single samples at the tip of a notch)
        if (!p.border && p.at.size() < size_t(4 * kUp * kUp))
            for (const int k : p.at) face[size_t(k)] = 1;
    return face;
}
float Overlap(const Mask& a, const Mask& b) { // the share of either that both hold
    size_t both = 0, either = 0;
    for (size_t i = 0; i < a.size(); ++i) both += (a[i] & b[i]) != 0 ? 1 : 0, either += (a[i] | b[i]) != 0 ? 1 : 0;
    return either == 0 ? 0.0f : static_cast<float>(both) / static_cast<float>(either);
}
// A picture's letters, big (its number) and small, with the holes of each.
struct Found {
    struct One {
        Part part;
        std::vector<Part> holes;
        bool big = false;
    };
    std::vector<One> all; // left to right
    int x = 0, y = 0;     // the number's corner
    float high = 0;
};
Found FindLetters(const Traced& t) {
    Found f;
    int tall = 0;
    std::vector<Part> parts = PartsOf(t.face, t.w, t.h);
    for (const Part& p : parts) tall = std::max(tall, p.y1 - p.y0 + 1);
    std::sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.x0 < b.x0; });
    f.high = static_cast<float>(tall), f.x = t.w, f.y = t.h;
    for (Part& p : parts) {
        Mask in(t.face.size(), 0);
        for (const int k : p.at) in[size_t(k)] = 1;
        Found::One one;
        one.big = static_cast<float>(p.y1 - p.y0 + 1) >= 0.7f * f.high;
        if (one.big) f.x = std::min(f.x, p.x0), f.y = std::min(f.y, p.y0);
        for (Part& hole : PartsOf(Not(in), t.w, t.h))
            if (!hole.border && hole.at.size() > size_t(11 * kUp * kUp)) one.holes.push_back(std::move(hole));
        one.part = std::move(p);
        f.all.push_back(std::move(one));
    }
    return f;
}
Letters Moved(Letters l, Point by, float scale) {
    for (std::vector<Loop>* v : {&l.out, &l.holes})
        for (Loop& loop : *v)
            for (Point& p : loop) p = (p + by) * scale;
    return l;
}
// The number in a picture as polygons. Where that isn't the shape in the picture (`holes` are how many it must have) its
// border as it is. `clock`: its sides are level,
// upright or half way between. `corner`: where in the picture its corner was.
Letters FitNumber(const Traced& t, size_t holes, bool clock = false, Point* corner = nullptr) {
    const Found f = FindLetters(t);
    Letters l, plain;
    l.high = plain.high = f.high, plain.sharp = false;
    Mask want(t.face.size(), 0);
    bool good = true;
    for (const Found::One& one : f.all) {
        if (!one.big) continue;
        const auto add = [&](const Part& part, std::vector<Loop> Letters::*to, float off) {
            const Loop walk = Walk(part, t.w, t.h);
            (l.*to).push_back(ToEdge(clock ? Eighths(walk) : Tidy(Corners(walk, off * kUp), f.high)));
            (plain.*to).push_back(ToEdge(Curve(walk)));
            good = good && (l.*to).back().size() >= 3 && (l.*to).back().size() <= 40;
        };
        add(one.part, &Letters::out, 1.0f);
        for (const Part& h : one.holes) add(h, &Letters::holes, 0.9f);
        for (const int k : one.part.at) want[size_t(k)] = 1;
    }
    good = good && !l.out.empty() && l.holes.size() == holes && Overlap(FaceOf(l, t.w, t.h), want) >= (clock ? 0.93f : 0.97f); // (a point is small)
    if (corner != nullptr) *corner = {static_cast<float>(f.x), static_cast<float>(f.y)};
    return Moved(good ? l : plain, {-static_cast<float>(f.x), -static_cast<float>(f.y)}, 1.0f);
}
// The letters after the number in a picture, where they stand from it, for a number `high` samples tall.
Letters FitTail(const Traced& t, float high) {
    const Found f = FindLetters(t);
    Letters l;
    l.high = high, l.sharp = false;
    for (const Found::One& one : f.all) {
        if (one.big) continue;
        l.out.push_back(ToEdge(Curve(Walk(one.part, t.w, t.h))));
        for (const Part& h : one.holes) l.holes.push_back(ToEdge(Curve(Walk(h, t.w, t.h))));
    }
    return Moved(l, {-static_cast<float>(f.x), -static_cast<float>(f.y)}, high / f.high);
}
constexpr size_t kGlyphs = 15; // 0-9, '/', '+', '-', ':', '.'
// Digit `n` out of its place's number (0 out of 10's).
Letters DigitOf(const Letters& place, int n) {
    Letters l = place;
    float left = 0.0f;
    if (n == 0 && place.out.size() == 2) {
        const auto x0 = [](const Loop& p) { return std::min_element(p.begin(), p.end(), [](Point a, Point b) { return a.x < b.x; })->x; };
        l.out = {x0(place.out[0]) > x0(place.out[1]) ? place.out[0] : place.out[1]};
        left = x0(l.out[0]);
        std::erase_if(l.holes, [&](const Loop& h) { return x0(h) < left; });
    }
    return Moved(l, {-left, 0.0f}, 1.0f);
}
// The slash, plus, minus, colon and point: ours, in shares of a digit's height, leaning as the digits do.
Letters SignOf(int glyph, float high) {
    const auto dot = [](float right, float top) { return Loop{{right - 0.18f, top}, {right, top}, {right - 0.03f, top + 0.18f}, {right - 0.21f, top + 0.18f}}; };
    Letters l;
    switch (glyph) {
    case 10: l.out = {{{0.31f, 0.0f}, {0.47f, 0.0f}, {0.16f, 1.0f}, {0.0f, 1.0f}}}; break;
    case 11: l.out = {{{0.24f, 0.2f}, {0.43f, 0.2f}, {0.40f, 0.4f}, {0.59f, 0.4f}, {0.56f, 0.6f}, {0.37f, 0.6f}, {0.34f, 0.8f}, {0.15f, 0.8f}, {0.18f, 0.6f}, {0.0f, 0.6f}, {0.03f, 0.4f}, {0.21f, 0.4f}}}; break;
    case 12: l.out = {{{0.03f, 0.4f}, {0.5f, 0.4f}, {0.47f, 0.6f}, {0.0f, 0.6f}}}; break;
    case 13: l.out = {dot(0.23f, 0.27f), dot(0.19f, 0.72f)}; break;
    default: l.out = {dot(0.21f, 0.82f)}; break;
    }
    l.high = high;
    return Moved(l, {}, high);
}

// ---- the clock ----
// The upright digits every time is shown in, and its ':' and '.': where each stands in its cell matters (a 1 stays at the
// right of a digit's), so none is trimmed.
struct Clock {
    std::array<Letters, 12> glyph;                // 0-9, ':', '.', each on its cell: (0, 0) is the cell's corner
    float high = 0, digit = 0, sign = 0, low = 0; // the digits' height and width, the signs' width, and how far down the lowest goes
    bool Good() const { return high > 0.0f; }
};
constexpr int kColon = 10, kPoint = 11;
// A sign's dot made to reach from `top` to `bottom`: its points as they are, only its straight sides get shorter.
void Between(Loop& dot, float top, float bottom) {
    float y0 = dot[0].y, y1 = dot[0].y;
    for (const Point p : dot) y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    const float middle = 0.5f * (y0 + y1);
    for (Point& p : dot) p.y += p.y < middle ? top - y0 : bottom - y1;
}
constexpr float kDotsApart = 0.13f; // of the digits' height: between the colon's two dots
// From the twelve pictures, all drawn at one place in theirs.
Clock ClockOf(const std::array<Traced, 12>& pictures) {
    constexpr size_t kHoles[12] = {1, 0, 0, 0, 0, 0, 1, 0, 2, 1, 0, 0};
    Clock c;
    std::array<Point, 12> at;
    for (size_t i = 0; i < 12; ++i) {
        c.glyph[i] = FitNumber(pictures[i], kHoles[i], true, &at[i]);
        if (c.glyph[i].out.empty()) return {};
    }
    const auto right = [&](size_t i) {
        float x = 0.0f;
        for (const Loop& p : c.glyph[i].out)
            for (const Point q : p) x = std::max(x, q.x);
        return x;
    };
    c.high = c.glyph[8].high, c.digit = right(8), c.sign = std::max(right(kColon), right(kPoint));
    for (size_t i = 0; i < 12; ++i) {
        c.glyph[i] = Moved(c.glyph[i], {i < 10 ? at[i].x - at[8].x : 0.5f * (c.sign - right(i)), at[i].y - at[8].y}, 1.0f);
        c.low = std::max(c.low, at[i].y - at[8].y + c.glyph[i].high), c.glyph[i].high = c.high;
    }
    // The picture's colon hangs under the digits, and its two dots are held together by a thick outline. With our thin one it
    // read as a semicolon: here it is as far from the digits' bottom as from their top. The "." has dots of the same size.
    std::vector<Loop>&colon = c.glyph[kColon].out, &point = c.glyph[kPoint].out;
    if (colon.size() == 2 && point.size() == 1) {
        const auto ends = [](const Loop& l) {
            const auto [a, b] = std::minmax_element(l.begin(), l.end(), [](Point p, Point q) { return p.y < q.y; });
            return std::pair{a->y, b->y};
        };
        if (ends(colon[1]).first < ends(colon[0]).first) std::swap(colon[0], colon[1]);
        const float top = ends(colon[0]).first, tall = 0.5f * (c.high - 2.0f * top - kDotsApart * c.high), foot = ends(point[0]).second;
        Between(colon[0], top, top + tall), Between(colon[1], c.high - top - tall, c.high - top), Between(point[0], foot - tall, foot);
    }
    return c;
}

// ---- letters as plates ----
struct Solid { // the face, the whole piece (face, outline and side), and how lit its side is (1: as a plain one)
    int w = 0, h = 0;
    Mask face, solid;
    std::vector<float> side;
    float line = 1, rim = 1; // its black lines' and light edge's weight
};
constexpr float kOutlineWide = 0.040f, kDeep = 0.105f; // of the number's height
Solid Cropped(const Solid& s, int x0, int y0, int x1, int y1) {
    Solid o;
    o.w = x1 - x0, o.h = y1 - y0, o.line = s.line, o.rim = s.rim;
    o.face.resize(size_t(o.w) * size_t(o.h)), o.solid.resize(o.face.size()), o.side.resize(o.face.size());
    for (int y = 0; y < o.h; ++y) {
        const size_t from = size_t(y + y0) * size_t(s.w) + size_t(x0), to = size_t(y) * size_t(o.w);
        std::copy_n(&s.face[from], o.w, &o.face[to]), std::copy_n(&s.solid[from], o.w, &o.solid[to]), std::copy_n(&s.side[from], o.w, &o.side[to]);
    }
    return o;
}
// To its solid part; its rows `top` to `bottom` when given.
Solid Trimmed(const Solid& s, int top = -1, int bottom = -1) {
    int x0 = s.w, x1 = -1, y0 = s.h, y1 = -1;
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x)
            if (s.solid[size_t(y) * size_t(s.w) + size_t(x)] != 0) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    if (x1 < x0) return {};
    return top >= 0 ? Cropped(s, x0, top, x1 + 1, std::min(bottom, s.h)) : Cropped(s, x0, y0, x1 + 1, y1 + 1);
}
// `loop` running so that its sides' left is away from the letter.
Loop Facing(Loop loop, bool hole) {
    if ((Area(loop) < 0.0f) != hole) std::reverse(loop.begin(), loop.end());
    return loop;
}
// The outline: every side moved out by `r`, its corners sharp, very sharp ones cut flat.
void Grow(Mask& in, int w, int h, const Loop& p, float r) {
    const size_t n = p.size();
    std::vector<Point> way(n), out(n);
    for (size_t i = 0; i < n; ++i) {
        const Point d = p[(i + 1) % n] - p[i];
        way[i] = d * (1.0f / std::max(Length(d), 1e-6f)), out[i] = {way[i].y, -way[i].x};
    }
    for (size_t i = 0; i < n; ++i) {
        const Point a = p[i], b = p[(i + 1) % n], u = way[(i + n - 1) % n], v = way[i], nu = out[(i + n - 1) % n], nv = out[i];
        Fill(in, w, h, {a, b, b + nv * r, a + nv * r}, 1);
        if (Cross(u, v) <= 1e-4f) continue;
        const Point sum = nu + nv, m = sum * (1.0f / std::max(Length(sum), 1e-6f)), A = a + nu * r, B = a + nv * r;
        const float c = std::max(Dot(m, nv), 0.05f);
        if (c * 1.75f >= 1.0f) {
            Fill(in, w, h, {a, A, a + m * (r / c), B}, 1);
        } else {
            const Point e = a + m * (r * 1.15f), along{-m.y, m.x};
            const std::optional<Point> q1 = Meet(A, u, e, along), q2 = Meet(B, v, e, along);
            if (q1 && q2) Fill(in, w, h, {a, A, *q1, *q2, B}, 1);
        }
    }
}
void Sweep(Mask& in, int w, int h, int dx, int dy) { // `in` and all it passes over on its way
    const Mask from = in;
    const int n = std::max(dx, dy);
    for (int i = 1; i <= n; ++i) {
        const int sx = (dx * i + n / 2) / n, sy = (dy * i + n / 2) / n;
        for (int y = sy; y < h; ++y) {
            const uint8_t* a = &from[size_t(y - sy) * size_t(w)];
            uint8_t* b = &in[size_t(y) * size_t(w) + size_t(sx)];
            for (int x = 0; x < w - sx; ++x) b[x] |= a[x];
        }
    }
}
// Clear spots inside a piece too small to be seen through: only a black dot would show.
std::vector<int> Specks(const Mask& solid, int w, int h, float area) {
    std::vector<int> out;
    for (const Part& p : PartsOf(Not(solid), w, h))
        if (!p.border && static_cast<float>(p.at.size()) < area) out.insert(out.end(), p.at.begin(), p.at.end());
    return out;
}
// The number `l` as a plate, on a grid with room round it: (margin, margin) is its corner.
Solid PlateOf(const Letters& l, int margin, int w, int h) {
    Solid s;
    s.w = w, s.h = h;
    const Point to{static_cast<float>(margin), static_cast<float>(margin)};
    const Letters at = Moved(l, to, 1.0f);
    s.face = FaceOf(at, w, h), s.solid = s.face, s.side.assign(s.face.size(), 1.0f);
    const int deep = static_cast<int>(std::lround(kDeep * l.high));
    if (!l.sharp) {
        const std::vector<float> d = Distance(s.face, w, h);
        for (size_t i = 0; i < d.size(); ++i) s.solid[i] = d[i] <= kOutlineWide * l.high ? 1 : 0;
        Sweep(s.solid, w, h, deep, deep);
        return s;
    }
    std::vector<Loop> loops;
    for (const Loop& p : at.out) loops.push_back(Facing(p, false));
    for (const Loop& p : at.holes) loops.push_back(Facing(p, true));
    for (const Loop& p : loops) Grow(s.solid, w, h, p, kOutlineWide * l.high);
    Sweep(s.solid, w, h, deep, deep);
    // One flat plane an edge, lit by the way it faces, the nearest on top, with a fine dark line where two meet.
    struct Plane {
        Point a, b, out;
        float far;
    };
    std::vector<Plane> planes;
    for (const Loop& p : loops)
        for (size_t i = 0; i < p.size(); ++i) {
            const Point a = p[i], b = p[(i + 1) % p.size()], d = b - a, n = Point{d.y, -d.x} * (1.0f / std::max(Length(d), 1e-6f));
            if (n.x + n.y > 0.0f) planes.push_back({a, b, n, a.x + a.y + b.x + b.y});
        }
    std::sort(planes.begin(), planes.end(), [](const Plane& a, const Plane& b) { return a.far < b.far; });
    constexpr float kLevels[] = {1.0f, 0.12f}; // (what no plane covers; the lines)
    Mask on(s.face.size(), 0);
    for (const int k : Specks(s.solid, w, h, 0.002f * l.high * l.high)) s.solid[size_t(k)] = 1, on[size_t(k)] = 1;
    const Point v{static_cast<float>(deep), static_cast<float>(deep)};
    const float half = 0.35355f * std::max(2.0f, 0.009f * l.high);
    for (size_t i = 0; i < planes.size() && i < 250; ++i) {
        const Plane& p = planes[i];
        Fill(on, w, h, {p.a, p.b, p.b + v, p.a + v}, static_cast<uint8_t>(i + 2));
        for (const Point q : {p.a, p.b}) Fill(on, w, h, {q + Point{half, -half}, q + v + Point{half, -half}, q + v + Point{-half, half}, q + Point{-half, half}}, 1);
    }
    for (size_t i = 0; i < on.size(); ++i) {
        if (on[i] < 2) {
            s.side[i] = kLevels[on[i]];
        } else {
            const Point n = planes[size_t(on[i]) - 2].out;
            s.side[i] = 0.62f + 1.05f * std::max(0.0f, n.x) * (1.0f - 0.35f * std::max(0.0f, n.y));
        }
    }
    return s;
}
int MarginOf(float high) { return static_cast<int>(0.2f * high) + 4; }
void Reach(const Letters& l, float& x, float& y) {
    for (const Loop& p : l.out)
        for (const Point q : p) x = std::max(x, q.x), y = std::max(y, q.y);
}
// A whole place: its number, and its suffix before it with a black ring that cuts into it, on a short dark side straight down.
Solid SolidPlace(const PlaceArt& a) {
    const float high = a.number.high;
    float right = 0, bottom = 0;
    Reach(a.number, right, bottom), Reach(a.tail, right, bottom);
    const int margin = MarginOf(high), w = static_cast<int>(right) + 2 * margin, h = static_cast<int>(bottom) + 2 * margin;
    Solid s = PlateOf(a.number, margin, w, h);
    if (a.tail.out.empty()) return Trimmed(s);
    const Mask letters = FaceOf(Moved(a.tail, {static_cast<float>(margin), static_cast<float>(margin)}, 1.0f), w, h);
    const std::vector<float> d = Distance(letters, w, h);
    Mask ring(letters.size());
    for (size_t i = 0; i < d.size(); ++i) ring[i] = d[i] <= 0.036f * high ? 1 : 0;
    Mask under = ring;
    Sweep(under, w, h, static_cast<int>(std::lround(0.004f * high)), static_cast<int>(std::lround(0.060f * high)));
    for (const int k : Specks(under, w, h, 0.004f * high * high)) under[size_t(k)] = 1;
    for (size_t i = 0; i < d.size(); ++i) {
        s.face[i] = letters[i] != 0 ? 2 : s.face[i] != 0 && ring[i] == 0 ? 1 : 0; // (2: the suffix)
        if (under[i] != 0) s.solid[i] = 1, s.side[i] = 0.45f;
    }
    return Trimmed(s);
}
// A digit or a sign (Compose sets them side by side), in a digit's rows: `rows` of them.
Solid SolidGlyph(const Letters& l, int rows) {
    float right = 0, bottom = l.high;
    Reach(l, right, bottom);
    const int margin = MarginOf(l.high), top = margin - static_cast<int>(kOutlineWide * l.high);
    return Trimmed(PlateOf(l, margin, static_cast<int>(right) + 2 * margin, static_cast<int>(bottom) + 2 * margin), top, top + rows);
}
// A clock's digit or sign with its whole cell, outline and side: all as tall, every digit as wide.
Solid SolidClock(const Clock& c, int glyph) {
    const int line = static_cast<int>(std::ceil(kOutlineWide * c.high)), margin = MarginOf(c.high), room = 2 * line + static_cast<int>(std::lround(kDeep * c.high));
    const int w = static_cast<int>(std::ceil(glyph < 10 ? c.digit : c.sign)) + room, h = static_cast<int>(std::ceil(c.low)) + room, at = margin - line;
    return Cropped(PlateOf(c.glyph[size_t(glyph)], margin, at + w + margin, at + h + margin), at, at, at + w, at + h);
}
// The same without the empty sides of its cell (a 1's), for a lap: every digit as tall. kSlash: ours, two pointed bars one
// over the other as the digits are made of, as heavy as the 1's.
constexpr int kSlash = 12;
Solid SolidLap(const Clock& c, int glyph) {
    const int rows = static_cast<int>(std::ceil(c.high)) + 2 * static_cast<int>(std::ceil(kOutlineWide * c.high)) + static_cast<int>(std::lround(kDeep * c.high));
    if (glyph != kSlash) {
        Solid s = SolidClock(c, glyph);
        s.line = 1.4f; // (small on screen: its black line as heavy as the game's)
        return Trimmed(s, 0, std::min(rows, s.h));
    }
    float x0 = 1e9f, x1 = 0.0f;
    for (const Loop& p : c.glyph[1].out)
        for (const Point q : p) x0 = std::min(x0, q.x), x1 = std::max(x1, q.x);
    const float t = 0.62f * std::clamp(x1 - x0, 0.10f * c.high, 0.26f * c.high), lean = 0.42f; // (half its weight; across for each down)
    Letters l;
    l.high = c.high, l.sharp = true;
    const float gap = 0.035f * c.high, mid = 0.5f * c.high;
    const auto bar = [&](float top, float bottom) {
        const auto at = [&](float y, float dx) { return Point{t + lean * (c.high - y) + dx, y}; };
        l.out.push_back({at(top, 0), at(top + t, t), at(bottom - t, t), at(bottom, 0), at(bottom - t, -t), at(top + t, -t)});
    };
    bar(0.0f, mid - 0.5f * gap), bar(mid + 0.5f * gap, c.high);
    Solid s = SolidGlyph(l, rows);
    s.line = 1.4f;
    return s;
}
int GlyphRows(float high) { return static_cast<int>(std::lround((1.0f + 2.0f * kOutlineWide + kDeep) * high)); }
// LAP and its like: the picture's own outline and side, every border made smooth. (It is a third of the places' height: drawn
// larger, so it is as fine as they are.)
Solid SolidWord(const Traced& t) {
    constexpr float kLarger = 2.5f;
    Solid s;
    s.w = static_cast<int>(static_cast<float>(t.w) * kLarger), s.h = static_cast<int>(static_cast<float>(t.h) * kLarger);
    s.line = 1.9f, s.rim = 0.8f; // (its black line as heavy as the numbers')
    s.face.assign(size_t(s.w) * size_t(s.h), 0), s.solid = s.face, s.side.assign(s.face.size(), 1.0f);
    const auto fill = [&](Mask& in, const Part& part, uint8_t value) {
        Loop loop = ToEdge(Curve(Walk(part, t.w, t.h)));
        for (Point& q : loop) q = q * kLarger;
        Fill(in, s.w, s.h, loop, value);
    };
    std::vector<float> soft(t.solid.begin(), t.solid.end());
    Blur(soft, t.w, t.h, 0.8f * kUp, 0.8f * kUp);
    for (const Part& p : PartsOf(Over(soft, 0.5f), t.w, t.h)) fill(s.solid, p, 1);
    for (const Found::One& one : FindLetters(t).all) {
        fill(s.face, one.part, 1);
        for (const Part& h : one.holes) fill(s.face, h, 0);
    }
    return Trimmed(s);
}
// Glyphs side by side, none over another: each has the room of its whole piece, outline and side.
Solid Compose(const std::array<Letters, kGlyphs>& all, std::initializer_list<int> glyphs) {
    const float high = all[3].high;
    const int rows = GlyphRows(high);
    std::vector<Solid> one;
    int w = 0;
    for (const int g : glyphs) one.push_back(SolidGlyph(Moved(all[size_t(g)], {}, high / all[size_t(g)].high), rows)), one.back().h = rows, w += one.back().w;
    Solid s;
    s.w = w, s.h = rows;
    s.face.assign(size_t(w) * size_t(rows), 0), s.solid = s.face, s.side.assign(s.face.size(), 1.0f);
    int at = 0;
    for (const Solid& g : one) {
        for (int y = 0; y < rows && size_t(y) * size_t(g.w) < g.solid.size(); ++y)
            for (int x = 0; x < g.w; ++x) {
                const size_t k = size_t(y) * size_t(g.w) + size_t(x), o = size_t(y) * size_t(w) + size_t(x + at);
                if (g.solid[k] != 0) s.solid[o] = 1, s.face[o] = g.face[k], s.side[o] = g.side[k];
            }
        at += g.w;
    }
    return Trimmed(s, 0, rows);
}
