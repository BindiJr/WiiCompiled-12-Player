// Part of small_hud.part.h: letters from our own typeface (hud_typeface.h) as the race HUD and the name tags use them.
// Included once from small_hud.part.h, inside its namespace, after race_hud_letters.part.h. Plain arithmetic: no game memory,
// no files, so the test (runtime/tests/race_hud_letters_tests.cpp) includes it as it is.
//
// The typeface has the shapes of the game's own; the game draws its letters a little heavier, so here every side is moved out.

const hud_typeface::Glyph* TypeOf(char16_t c) {
    for (const hud_typeface::Glyph& g : hud_typeface::glyphs)
        if (g.code == c) return &g;
    return nullptr;
}
// A closed line with every side moved out by `r`, its corners sharp.
Loop MovedOut(const Loop& p, float r) {
    const size_t n = p.size();
    Loop out;
    for (size_t i = 0; i < n; ++i) {
        const Point u = p[i] - p[(i + n - 1) % n], v = p[(i + 1) % n] - p[i];
        const float lu = Length(u), lv = Length(v);
        const Point a{u.y / lu, -u.x / lu}, b{v.y / lv, -v.x / lv};
        out.push_back(p[i] + (a + b) * (r / std::max(1.0f + Dot(a, b), 0.4f)));
    }
    return out;
}
// A letter's lines, its origin at (0, 0), 1000 to a capital's height; holes run the other way round.
std::vector<Loop> LinesOf(const hud_typeface::Glyph& g) {
    constexpr int kSteps = 10; // a curve
    std::vector<Loop> out;
    const auto to = [&](Point p) {
        if (out.back().empty() || Length(p - out.back().back()) > 0.01f) out.back().push_back(p);
    };
    for (unsigned i = 0; i < g.count; ++i) {
        const hud_typeface::Command& c = g.commands[i];
        const Point p{static_cast<float>(c.x), static_cast<float>(c.y)}, q{static_cast<float>(c.x2), static_cast<float>(c.y2)};
        if (c.op == 'M') out.push_back({p});
        if (c.op == 'L') to(p);
        if (c.op == 'Q') {
            const Point from = out.back().back();
            for (int k = 1; k <= kSteps; ++k) {
                const float t = static_cast<float>(k) / kSteps, s = 1.0f - t;
                to(from * (s * s) + p * (2.0f * s * t) + q * (t * t));
            }
        }
        if (c.op == 'Z' && out.back().size() > 1 && Length(out.back().front() - out.back().back()) <= 0.01f) out.back().pop_back();
    }
    return out;
}
struct Bounds {
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    void Take(const Loop& l) {
        for (const Point p : l) x0 = std::min(x0, p.x), x1 = std::max(x1, p.x), y0 = std::min(y0, p.y), y1 = std::max(y1, p.y);
    }
};
Bounds BoundsOf(const Letters& l) {
    Bounds b;
    for (const Loop& p : l.out) b.Take(p);
    return b;
}
// `text` side by side, `apart` more than the typeface sets it, each side moved out by `heavier` (of a capital's height).
// Empty where a letter is missing.
Letters Typeset(std::u16string_view text, float heavier, float apart = 0.0f) {
    Letters l;
    l.high = 1000.0f, l.sharp = false;
    float x = 0.0f;
    for (const char16_t c : text) {
        const hud_typeface::Glyph* g = TypeOf(c);
        if (g == nullptr) return {};
        for (Loop& loop : LinesOf(*g)) {
            loop = MovedOut(loop, 1000.0f * heavier);
            for (Point& p : loop) p.x += x;
            (Area(loop) > 0.0f ? l.out : l.holes).push_back(std::move(loop));
        }
        x += static_cast<float>(g->advance) + 1000.0f * apart;
    }
    return l;
}

// A place's suffix `text` in our letters, where the game's (`tail`, from its picture) stands, as tall and its letters as far apart; as it is where the game's
// isn't those letters (the Spanish dot and ring). `like`: how much of the two is the same.
constexpr float kSuffixHeavier = 0.035f, kSuffixLike = 0.70f;
constexpr std::u16string_view SuffixText(int place, bool french) {
    if (french) return place == 1 ? u"er" : u"e";
    return place == 1 ? u"st" : place == 2 ? u"nd" : place == 3 ? u"rd" : u"th";
}
Letters SuffixOver(const Letters& tail, std::u16string_view text, float& like) {
    const Bounds to = BoundsOf(tail);
    Letters l = Typeset(text, kSuffixHeavier);
    Bounds from = BoundsOf(l);
    like = 0.0f;
    if (tail.out.empty() || l.out.empty()) return tail;
    const float scale = (to.y1 - to.y0) / (from.y1 - from.y0);
    // (Heavier letters need more room between them: the game leaves its black line there.)
    l = Typeset(text, kSuffixHeavier, std::clamp(((to.x1 - to.x0) / scale - (from.x1 - from.x0)) / 1000.0f, 2.0f * kSuffixHeavier, 0.25f));
    from = BoundsOf(l);
    l = Moved(l, {0.5f * (to.x0 + to.x1) / scale - 0.5f * (from.x0 + from.x1), to.y0 / scale - from.y0}, scale);
    l.high = tail.high;
    const Point in{4.0f - to.x0 + 0.1f * (to.x1 - to.x0), 4.0f - to.y0};
    const int w = static_cast<int>(1.2f * (to.x1 - to.x0)) + 9, h = static_cast<int>(to.y1 - to.y0) + 9;
    like = Overlap(FaceOf(Moved(l, in, 1.0f), w, h), FaceOf(Moved(tail, in, 1.0f), w, h));
    return like >= kSuffixLike ? l : tail;
}

// ---- the name tags' letters ----
// The game's text font holds each letter in a cell 51 dots tall: white, in a black outline. Ours stand in the same cells, so
// the game's spacing, squeezing, colours and fades stay as they are. All in its dots, from its own cells:
constexpr float kCellTall = 51.0f, kCellCap = 26.5f, kCellBase = 40.5f, kCellHeavier = 0.5f, kCellLine = 3.05f;
// The rows the tallest letters fill (0: as they are). The game squeezes them: those with a tail, so that a name stays clear
// of the line under it, and capitals with an accent, so that they fit.
struct Rows {
    float top = 0, bottom = 0;
};
constexpr Rows RowsOf(char16_t c) {
    switch (c) {
    case u'g': return {0, 45};
    case u'y': case u'\u00FD': case u'\u00FF': return {0, 44};
    case u'p': case u'q': return {0, 42};
    case u'j': return {0, 41};
    case u'\u00C7': return {16, 47}; // C cedilla
    case u'\u0178': return {11, 0};
    case u'\u00C6': case u'\u00D0': case u'\u00D7': case u'\u00D8': return {};
    default: return c >= 0xC0 && c <= 0xDD ? Rows{11, 0} : Rows{};
    }
}
struct CellArt { // brightness and cover
    int w = 0, h = 0;
    std::vector<uint8_t> light, cover;
};
// `c` in a cell `wide` dots wide, at `k` pixels a dot.
CellArt CellOf(char16_t c, float wide, float k) {
    constexpr int kFine = 4;
    CellArt a;
    Letters l = Typeset({&c, 1}, 0.0f);
    if (l.out.empty()) return a;
    a.w = static_cast<int>(std::ceil(wide * k)) + 1, a.h = static_cast<int>(std::ceil(kCellTall * k)) + 1;
    const int w = a.w * kFine, h = a.h * kFine;
    const float scale = kCellCap / 1000.0f * k * kFine;
    const Bounds b = BoundsOf(l);
    // (its ink in the middle of the cell, half a dot to the right as the game's; a C cedilla's cell has room at its right)
    l = Moved(l, {(0.5f * (wide + 1.0f) - (c == u'\u00C7' ? 2.5f : 0.0f)) * k * kFine / scale - 0.5f * (b.x0 + b.x1), kCellBase * k * kFine / scale}, scale);
    const Bounds at = BoundsOf(l);
    const Rows rows = RowsOf(c);
    const float y0 = rows.top > 0.0f ? (rows.top + kCellHeavier) * k * kFine : at.y0, y1 = rows.bottom > 0.0f ? (rows.bottom - kCellHeavier) * k * kFine : at.y1;
    const float squeeze = (y1 - y0) / (at.y1 - at.y0);
    for (std::vector<Loop>* v : {&l.out, &l.holes})
        for (Loop& loop : *v)
            for (Point& p : loop) p = Point{p.x, y0 + (p.y - at.y0) * squeeze} - Point{0.5f, 0.5f}; // (a whole number is a sample's middle)
    Mask face(size_t(w) * size_t(h), 0);
    for (const Loop& p : l.out) Fill(face, w, h, p, 1);
    for (const Loop& p : l.holes) Fill(face, w, h, p, 0);
    // Heavier, and the outline, by how far from the letter a sample is: nothing crosses in the notches of an M.
    const std::vector<float> d = Distance(face, w, h);
    const float heavier = kCellHeavier * k * kFine, line = heavier + kCellLine * k * kFine;
    a.light.resize(size_t(a.w) * size_t(a.h)), a.cover.resize(a.light.size());
    for (int y = 0; y < a.h; ++y)
        for (int x = 0; x < a.w; ++x) {
            float white = 0.0f, all = 0.0f;
            for (int i = 0; i < kFine * kFine; ++i) {
                const size_t s = size_t(y * kFine + i / kFine) * size_t(w) + size_t(x * kFine + i % kFine);
                white += std::clamp(heavier - d[s] + 0.5f, 0.0f, 1.0f), all += std::clamp(line - d[s] + 0.5f, 0.0f, 1.0f);
            }
            const size_t to = size_t(y) * size_t(a.w) + size_t(x);
            a.cover[to] = static_cast<uint8_t>(std::lround(255.0f * all / (kFine * kFine)));
            a.light[to] = all > 0.0f ? static_cast<uint8_t>(std::lround(255.0f * std::min(1.0f, white / all))) : uint8_t{0};
        }
    return a;
}
