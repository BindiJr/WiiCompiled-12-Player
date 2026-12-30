// Part of eight_view_mode.cpp: how the race HUD's numbers and frame are painted (docs/8-player/128-small-screen-hud.md).
// Included once from small_hud.part.h, inside its namespace. Plain arithmetic: no game memory, no files, so the test
// program can build it alone and any thread may run it.
//
// The finish is brushed metal, the same for every piece at every size: one curve of light from top to bottom, faint long
// streaks, a thin light rim (brighter at the top), a dark steel side, a thin black outline and a soft shadow down and to
// the left. The game's pictures give the shapes only.
struct Art { // a picture in texels: `l` its brightness (0-1), `m` 1 where it is solid
    int w = 0, h = 0;
    std::vector<float> l, m;
    float L(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : l[size_t(y) * size_t(w) + size_t(x)]; }
    float M(int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : m[size_t(y) * size_t(w) + size_t(x)]; }
    void Size(int ww, int hh) {
        w = ww, h = hh;
        l.assign(size_t(w) * size_t(h), 0.0f), m.assign(size_t(w) * size_t(h), 0.0f);
    }
};

struct Picture {
    Art art;
    std::vector<float> alpha;
};
constexpr float kFaceLevel = 0.33f; // a face is brighter than this, the outline and the side darker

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
// The faces of a place picture (its bright parts, each inside its own black outline), left to right, the big ones only
// (the digits; "st" and "th" are smaller). Kept at the picture's height, so the digits stay level with each other.
std::vector<Art> Faces(const Picture& picture) {
    const Art& a = picture.art;
    std::vector<Art> out;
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
            }
        }
    }
}
// The 2: "2nd" is dark in its lower half and its foot is under the "n"; "12" has it whole, but joined to the 1. So its
// shape is "2nd"'s with "12"'s foot.
std::optional<Art> Two(const Picture& second, const Picture& twelfth) {
    const std::vector<Art> a = Faces(second), b = Faces(twelfth);
    const Art& raw = second.art;
    if (a.empty() || b.empty()) return std::nullopt;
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
        }
    // (A 2 has no hole: what is dark inside it is its shading.)
    const auto clear = FromOutside(two.w, two.h, [&](int x, int y) { return two.M(x, y) < 0.5f; });
    for (size_t k = 0; k < two.m.size(); ++k)
        if (clear[k] == 0) two.m[k] = 1.0f;
    return two;
}
// The slash, colon, point, plus and minus: ours, in the digits' rows and leaning as they do.
constexpr int kFaceTop = 10, kFaceBottom = 108; // the digits' faces, in the pictures' rows
Art Drawn(char which) {
    Art f;
    f.Size(70, 128);
    const float mid = 0.5f * static_cast<float>(kFaceTop + kFaceBottom);
    for (int y = 0; y < f.h; ++y)
        for (int x = 0; x < f.w; ++x) {
            const float px = static_cast<float>(x) + 0.5f, py = static_cast<float>(y) + 0.5f;
            const float t = (py - static_cast<float>(kFaceTop)) / static_cast<float>(kFaceBottom - kFaceTop);
            const float sx = px - 32.0f + 0.12f * (py - mid), sy = py - mid;
            bool in = false;
            if (which == '/') {
                const float left = 44.0f - 31.0f * t;
                in = t >= 0.0f && t <= 1.0f && px >= left && px <= left + 14.0f;
            } else if (which == ':' || which == '.') {
                in = std::fabs(sx) <= 8.5f && ((py >= 91.0f && py < 108.0f) || (which == ':' && py >= 45.0f && py < 62.0f));
            } else {
                in = (std::fabs(sy) <= 10.0f && std::fabs(sx) <= 27.0f) || (which == '+' && std::fabs(sx) <= 10.0f && std::fabs(sy) <= 27.0f);
            }
            f.m[size_t(y) * size_t(f.w) + size_t(x)] = in ? 1.0f : 0.0f;
        }
    return f;
}
constexpr float kDigitRows = 114.0f; // a digit's height with its outline and side, texels
constexpr float kGlyphGap = 10.0f; // texels between two faces set side by side
constexpr size_t kGlyphs = 15;      // 0-9, '/', '+', '-', ':', '.'
// Glyphs side by side (indices into `all`), their faces only.
Art Compose(const std::array<Art, kGlyphs>& all, std::initializer_list<int> glyphs) {
    Art line;
    line.Size(128 * static_cast<int>(glyphs.size()) + 64, 128);
    std::vector<int> right(size_t(line.h), -1000); // per row, the last face texel so far
    bool first = true;
    for (const int g : glyphs) {
        const Art& f = all[static_cast<size_t>(g)];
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
                    const int row = y + r;
                    if (row < 0 || row >= line.h || right[size_t(row)] < 0) continue;
                    at = std::max(at, right[size_t(row)] + 1 + static_cast<int>(kGlyphGap) - l);
                }
            }
        }
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (f.M(x, y) < 0.5f || x + at < 0 || x + at >= line.w) continue;
                const size_t k = size_t(y) * size_t(line.w) + size_t(x + at);
                line.m[k] = 1.0f;
                right[size_t(y)] = std::max(right[size_t(y)], x + at);
            }
        first = false;
    }
    return line;
}

constexpr int kUp = 4;                 // shapes are worked out at this many samples a texel
using Mask = std::vector<uint8_t>;     // (a grid's, row by row)
struct Shape {                         // a piece ready to paint, at kUp samples a texel
    int w = 0, h = 0;
    std::vector<float> face, solid;    // texels inside (+) or outside (-) the face's edge and the whole piece's
    float top = 0, bottom = 1;         // the face's rows
    float row = 0;                     // the solid part's top in its picture, samples
};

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
// Fills holes smaller than `texels` (< 0: all of them).
void FillHoles(Mask& in, int w, int h, float texels) {
    for (const Part& p : PartsOf(Not(in), w, h))
        if (!p.border && (texels < 0.0f || static_cast<float>(p.at.size()) < texels * kUp * kUp))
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
// Takes the art's leftovers off a face: small holes filled (all of them when `whole`), slivers and thin lines gone.
void Clean(Mask& face, int w, int h, bool whole, float tall) {
    FillHoles(face, w, h, whole ? -1.0f : 70.0f);
    const std::vector<float> in = Distance(Not(face), w, h);
    Mask core(face.size());
    for (size_t i = 0; i < core.size(); ++i) core[i] = in[i] > 1.75f * kUp ? 1 : 0;
    const std::vector<float> reach = Distance(core, w, h);
    for (size_t i = 0; i < face.size(); ++i) face[i] = face[i] != 0 && reach[i] <= 2.83f * kUp ? 1 : 0;
    for (const Part& p : PartsOf(face, w, h))
        if (static_cast<float>(p.at.size()) <= 130.0f * kUp * kUp || static_cast<float>(p.x1 - p.x0 + 1) <= 0.1f * tall)
            for (const int k : p.at) face[size_t(k)] = 0;
}
Shape Finish(const Mask& face, const Mask& solid, int w, int h) {
    int x0 = w, x1 = -1, y0 = h, y1 = -1;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (solid[size_t(y) * size_t(w) + size_t(x)] != 0) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    Shape s;
    if (x1 < x0) return s;
    const std::vector<float> fi = Distance(Not(face), w, h), fo = Distance(face, w, h), si = Distance(Not(solid), w, h);
    s.w = x1 - x0 + 1, s.h = y1 - y0 + 1, s.row = static_cast<float>(y0);
    s.face.resize(size_t(s.w) * size_t(s.h)), s.solid.resize(s.face.size());
    int top = s.h, bottom = 0;
    for (int y = 0; y < s.h; ++y)
        for (int x = 0; x < s.w; ++x) {
            const size_t k = size_t(y + y0) * size_t(w) + size_t(x + x0), o = size_t(y) * size_t(s.w) + size_t(x);
            s.face[o] = (face[k] != 0 ? fi[k] - 0.5f : 0.5f - fo[k]) / kUp;
            s.solid[o] = solid[k] != 0 ? (si[k] - 0.5f) / kUp : -1.0f;
            if (face[k] != 0) top = std::min(top, y), bottom = std::max(bottom, y);
        }
    s.top = static_cast<float>(top), s.bottom = static_cast<float>(std::max(bottom, top + 1));
    return s;
}
constexpr float kFaceAt = 0.31f; // a face is brighter than this
// A whole picture of the game's (a place, or the word LAP): its own outline, its faces cleaned. `two`: 2nd's digit, whole
// (its own is dark in the lower half and lies under the "n"), else null. `whole`: every hole in it is a leftover.
Shape FromPicture(const Picture& picture, const Art* two, bool whole) {
    const Art& a = picture.art;
    const std::vector<float>& alpha = picture.alpha;
    constexpr int kPad = 2;
    const int w = (a.w + 2 * kPad) * kUp, h = (a.h + 2 * kPad) * kUp;
    Mask solid = Over(Enlarge(alpha, a.w, a.h, kPad), 0.4f);
    FillHoles(solid, w, h, -1.0f);
    const std::vector<float> light = Enlarge(a.l, a.w, a.h, kPad), depth = Distance(Not(solid), w, h);
    const auto faceOver = [&](float level) {
        std::vector<float> f(light.size());
        for (size_t i = 0; i < f.size(); ++i) f[i] = light[i] > level ? 1.0f : 0.0f;
        Blur(f, w, h, 0.35f * kUp, 0.35f * kUp);
        Mask m = Over(f, 0.5f);
        for (size_t i = 0; i < m.size(); ++i) m[i] = m[i] != 0 && depth[i] > 0.5f * kUp ? 1 : 0;
        return m;
    };
    Mask face = faceOver(kFaceAt);
    int x0 = w, x1 = 0, y0 = h, y1 = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (solid[size_t(y) * size_t(w) + size_t(x)] != 0) x0 = std::min(x0, x), x1 = std::max(x1, x), y0 = std::min(y0, y), y1 = std::max(y1, y);
    const float tall = static_cast<float>(y1 - y0 + 1), wide = static_cast<float>(x1 - x0 + 1);
    if (two != nullptr) {
        const Mask low = faceOver(0.2f);
        Mask ends(face.size(), 0);
        for (int y = y0 + static_cast<int>(0.60f * tall); y <= y1; ++y)
            for (int x = x0 + static_cast<int>(0.47f * wide); x <= x1; ++x) {
                const size_t k = size_t(y) * size_t(w) + size_t(x);
                ends[k] = face[k] != 0 || low[k] != 0 ? 1 : 0;
            }
        for (const Part& p : PartsOf(ends, w, h))
            if (static_cast<float>(p.x1 - x0) <= 0.66f * wide || static_cast<float>(p.x0 - x0) <= 0.45f * wide)
                for (const int k : p.at) ends[size_t(k)] = 0;
        const std::vector<float> clear = Distance(ends, w, h);
        std::vector<float> digit = Enlarge(two->m, two->w, two->h, kPad);
        Blur(digit, w, h, 0.6f * kUp, 0.6f * kUp);
        for (size_t i = 0; i < face.size(); ++i) face[i] = ends[i] != 0 || (digit[i] > 0.5f && clear[i] > 3.7f * kUp && depth[i] > 0.5f * kUp) ? 1 : 0;
    }
    Clean(face, w, h, whole, tall);
    return Finish(face, solid, w, h);
}
// Faces set side by side (`a.m`), given the pictures' outline and side.
constexpr float kOutline = 3.2f, kSide = 9.0f; // texels
Shape FromFaces(const Art& a) {
    constexpr int kPad = 14;
    const int w = (a.w + 2 * kPad) * kUp, h = (a.h + 2 * kPad) * kUp;
    std::vector<float> f = Enlarge(a.m, a.w, a.h, kPad);
    Blur(f, w, h, 0.6f * kUp, 0.6f * kUp);
    Mask face = Over(f, 0.5f);
    FillHoles(face, w, h, 70.0f);
    const std::vector<float> out = Distance(face, w, h);
    Mask solid(face.size(), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int s = 0; s <= static_cast<int>(kSide) * kUp; s += 2) {
                if (x - s < 0 || y - s < 0) break;
                const float d = out[size_t(y - s) * size_t(w) + size_t(x - s)];
                if (d <= kOutline * kUp) {
                    solid[size_t(y) * size_t(w) + size_t(x)] = 1;
                    break;
                }
            }
    FillHoles(solid, w, h, -1.0f);
    return Finish(face, solid, w, h);
}

// One picture at its size on screen, in the layers it is drawn in: the shadow (black), the shade (grey, times the player's
// colour) and the light (grey: highlights, rim, side and outline).
struct Tile {
    int w = 0, h = 0;             // pixels, with room for the shadow
    int inkX = 0, inkY = 0;       // the piece's corner in it
    int inkW = 0, inkH = 0;       // the piece's own size: to its outline, without the shadow
    std::vector<float> shade, shadeA, light, lightA, shadow;
    void Size(int ww, int hh) {
        w = ww, h = hh;
        for (std::vector<float>* v : {&shade, &shadeA, &light, &lightA, &shadow}) v->assign(size_t(w) * size_t(h), 0.0f);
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
    const float rim = 0.020f * tall * small, edge = 0.022f * tall, gap = 0.013f * tall * small;
    const float soft = std::max(0.5f, 0.5f * step / kUp);          // a line's edge, texels
    const int n = std::clamp(static_cast<int>(std::ceil(step)), 2, 6);
    std::vector<float> cover(t.shade.size(), 0.0f);
    for (int y = 0; y < high; ++y)
        for (int x = 0; x < t.inkW; ++x) {
            float in = 0.0f, colour = 0.0f, under = 0.0f, white = 0.0f, over = 0.0f;
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const float fx = (static_cast<float>(x) + (static_cast<float>(i) + 0.5f) / static_cast<float>(n)) * stepX;
                    const float fy = (static_cast<float>(y) + (static_cast<float>(j) + 0.5f) / static_cast<float>(n)) * step;
                    const size_t k = size_t(std::min(s.h - 1, static_cast<int>(fy))) * size_t(s.w) + size_t(std::min(s.w - 1, static_cast<int>(fx)));
                    if (s.solid[k] < 0.0f) continue;
                    in += 1.0f;
                    const float down = std::clamp((fy - s.top) / (s.bottom - s.top), 0.0f, 1.0f);
                    float p, q, a; // the colour's share, the grey's, and how much the light layer covers
                    if (s.face[k] > 0.0f) {
                        const float r = Ramp(std::clamp(down + 0.05f * fx / static_cast<float>(s.w) - 0.02f, 0.0f, 1.0f)) *
                                        (1.0f + 0.03f * streaks.At(fx / static_cast<float>(s.h), fy / static_cast<float>(s.h)));
                        const float shine = std::clamp((r - 1.0f) * 2.6f, 0.0f, 0.6f);
                        const float line = std::clamp((rim - s.face[k]) / soft + 0.5f, 0.0f, 1.0f) * std::clamp(1.0f - 0.42f * down, 0.0f, 1.0f);
                        p = std::min(r, 1.0f) * (1.0f - shine) * (1.0f - line) + 0.22f * line;
                        q = a = shine * (1.0f - line) + 0.78f * line;
                    } else {
                        const float lit = (1.0f - std::clamp((edge - s.solid[k]) / soft + 0.5f, 0.0f, 1.0f)) * (1.0f - std::clamp((gap + s.face[k]) / soft + 0.5f, 0.0f, 1.0f));
                        p = 0.045f * lit, q = (26.0f + 30.0f * (1.0f - down)) / 255.0f * lit, a = 1.0f - p;
                    }
                    colour += p, white += q, over += a, under += 1.0f - a;
                }
            if (in <= 0.0f) continue;
            const size_t o = size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX);
            const float c = in / static_cast<float>(n * n);
            cover[o] = c;
            t.lightA[o] = c * over / in, t.light[o] = over > 0.0f ? white / over : 0.0f;
            t.shade[o] = under > 0.001f ? std::min(1.0f, colour / under) : 0.0f;
            t.shadeA[o] = t.lightA[o] < 0.999f ? 1.0f - (1.0f - c) / (1.0f - t.lightA[o]) : c;
        }
    Cast(t, std::move(cover), -kShadowX * hf, kShadowY * hf, blur);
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
                if (s.lightA[k] > t.lightA[o]) t.lightA[o] = s.lightA[k], t.light[o] = s.light[k];
                if (s.shadeA[k] > t.shadeA[o]) t.shadeA[o] = s.shadeA[k], t.shade[o] = s.shade[k];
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
    std::vector<float> full(t.shade.size(), 0.0f);
    const float a = 0.018f * hf, b = 0.082f * hf, g = kFrameOpen * hf, shine = std::max(1.0f, 0.012f * hf);
    for (int y = 0; y < high; ++y)
        for (int x = 0; x < high; ++x) {
            float in = 0.0f, colour = 0.0f, under = 0.0f, white = 0.0f, over = 0.0f;
            for (int i = 0; i < 16; ++i) {
                const float l = static_cast<float>(x) + (static_cast<float>(i % 4) + 0.5f) / 4.0f, u = static_cast<float>(y) + (static_cast<float>(i / 4) + 0.5f) / 4.0f;
                const float r = hf - l, d = hf - u, m = std::min({l, r, u, d});
                if (m >= g) continue;
                in += 1.0f;
                float f = 0.0f;
                if (m >= a && m < b) f = m == u ? 1.05f : m == l ? 0.82f : m == d ? 0.45f : 0.58f;
                if (m >= a && m < a + shine && (m == u || m == l)) f = 1.75f;
                const float q = std::max(0.0f, f - 1.0f);
                const float p = f > 0.0f ? std::min(1.0f, f) * (1.0f - q) : 0.0f, k = f > 0.0f ? q : 1.0f;
                colour += p, white += f > 0.0f ? q : 0.03f, over += k, under += 1.0f - k;
            }
            const size_t o = size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX);
            full[o] = 1.0f;
            if (in <= 0.0f) continue;
            const float c = in / 16.0f;
            t.lightA[o] = c * over / in, t.light[o] = over > 0.0f ? white / over : 0.0f;
            t.shade[o] = under > 0.001f ? std::min(1.0f, colour / under) : 0.0f;
            t.shadeA[o] = t.lightA[o] < 0.999f ? 1.0f - (1.0f - c) / (1.0f - t.lightA[o]) : c;
        }
    Cast(t, std::move(full), -cast, cast, blur);
    // (Not through the window: only what falls outside the frame.)
    for (int y = static_cast<int>(a); y < high - static_cast<int>(a); ++y)
        for (int x = static_cast<int>(a); x < high - static_cast<int>(a); ++x) t.shadow[size_t(y + t.inkY) * size_t(t.w) + size_t(x + t.inkX)] = 0.0f;
    return t;
}
