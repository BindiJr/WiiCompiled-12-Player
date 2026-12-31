// The race HUD's letter shapes (race_hud_letters.part.h) on made-up letters: no art from the disc.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
#include "hud_typeface.h"
#include "race_hud_letters.part.h"
#include "race_hud_type.part.h"
#include "race_hud_paint.part.h"

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool Has(const std::vector<Loop>& loops, Point corner, float within) {
    for (const Loop& l : loops)
        for (const Point p : l)
            if (Length(p - corner) < within) return true;
    return false;
}

// A picture as the game draws them, at 128 texels: black outline, light edge, a face that goes dark in a band, a side down and
// to the right.
Picture Drawn(const Loop& out, const Loop& hole) {
    constexpr int kW = 140, kH = 128;
    const auto inside = [&](float x, float y) {
        Mask one(1, 0);
        const Point off{-x, -y};
        Loop a = out, b = hole;
        for (Loop* l : {&a, &b})
            for (Point& p : *l) p = p + off;
        Fill(one, 1, 1, a, 1);
        Fill(one, 1, 1, b, 0);
        return one[0] != 0;
    };
    Mask face(size_t(kW) * size_t(kH), 0);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) face[size_t(y) * kW + size_t(x)] = inside(static_cast<float>(x), static_cast<float>(y)) ? 1 : 0;
    const std::vector<float> in = Distance(Not(face), kW, kH);
    Mask solid = Over(Distance(face, kW, kH), 4.0f);
    solid = Not(solid);
    Sweep(solid, kW, kH, 10, 10);
    Picture p;
    p.art.Size(kW, kH);
    p.alpha.assign(face.size(), 0.0f);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const size_t k = size_t(y) * kW + size_t(x);
            p.alpha[k] = solid[k] != 0 ? 1.0f : 0.0f;
            p.art.l[k] = face[k] == 0 ? 0.03f : in[k] <= 2.5f ? 1.0f : y > 60 && y < 80 ? 0.2f : 0.55f;
        }
    return p;
}

void TestNumberKeepsCornersAndHole() {
    // An arrow with a sharp tip, a notch and a small four-sided hole.
    const Loop out{{20, 20}, {70, 12}, {104, 60}, {72, 108}, {24, 100}, {44, 64}}, hole{{62, 50}, {74, 50}, {74, 64}, {60, 62}};
    const Traced t = Trace(Drawn(out, hole), Lettering::kOutlined);
    const Letters l = FitNumber(t, 1);
    Require(l.sharp, "a plain straight-sided number is fitted, not copied");
    Require(l.out.size() == 1 && l.holes.size() == 1, "one letter with its hole");
    Require(l.out[0].size() == out.size(), "as many corners as it was drawn with");
    Require(l.holes[0].size() == hole.size(), "the hole's corners too");
    const Point corner{20, 12}; // (the shape starts at the letter's top left)
    for (const Point p : out) Require(Has(l.out, (p - corner) * kUp, 1.2f * kUp), "every corner where it was, within about a texel");
    const Solid s = SolidPlace({l, {}});
    const std::vector<Part> clear = PartsOf(Not(s.face), s.w, s.h);
    Require(std::count_if(clear.begin(), clear.end(), [](const Part& p) { return !p.border; }) == 1, "the hole is open in the plate");
    Require(Paint(ShapeOf(s), 98).inkH == 98, "it paints at the size asked for");
    // Told to expect another number of holes, it keeps the picture's border.
    Require(!FitNumber(t, 2).sharp, "not what was expected: the plain border");
}

void TestTidy() {
    // A double point becomes the corner its outer sides make; a point on a straight side goes; a nearly level side is level.
    const Loop p = Tidy({{0, 1}, {50, 0}, {98, 0}, {100, 2}, {100, 100}, {0, 100}}, 100.0f);
    Require(p.size() == 4, "four corners are left");
    Require(Has({p}, {100, 0}, 1.5f), "the double point is one sharp corner");
    Require(std::count_if(p.begin(), p.end(), [](Point a) { return a.y < 1.5f; }) == 2 && std::fabs(p[0].y - p[1].y) < 0.01f, "the top is level");
}

void TestOutlineIsSharp() {
    const Loop box{{20, 20}, {60, 20}, {60, 60}, {20, 60}};
    Mask in(100 * 100, 0);
    Fill(in, 100, 100, box, 1);
    Grow(in, 100, 100, box, 8.0f);
    Require(in[13 * 100 + 13] != 0 && in[11 * 100 + 11] == 0, "a square corner's outline is square");
    // The same into a hole.
    Mask ring(100 * 100, 1);
    Fill(ring, 100, 100, box, 0);
    Grow(ring, 100, 100, Facing(box, true), 8.0f);
    Require(ring[40 * 100 + 25] != 0 && ring[40 * 100 + 40] == 0, "a hole's outline goes into the hole");
}

// A clock digit as the game draws them, 64 texels: its face runs from grey to white, black round it, one dull side.
Picture DrawnClock(const std::vector<Loop>& out, const std::vector<Loop>& holes) {
    constexpr int kSize = 64;
    Mask face(size_t(kSize) * size_t(kSize), 0);
    for (const Loop& l : out) Fill(face, kSize, kSize, l, 1);
    for (const Loop& l : holes) Fill(face, kSize, kSize, l, 0);
    Mask solid = Not(Over(Distance(face, kSize, kSize), 2.0f)), side(face.size(), 0);
    for (int y = 3; y < kSize; ++y)
        for (int x = 3; x < kSize; ++x) side[size_t(y) * kSize + size_t(x)] = face[size_t(y - 3) * kSize + size_t(x - 3)];
    const Mask nearFace = Not(Over(Distance(face, kSize, kSize), 1.5f));
    Sweep(solid, kSize, kSize, 3, 3);
    Picture p;
    p.art.Size(kSize, kSize);
    p.alpha.assign(face.size(), 0.0f);
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x) {
            const size_t k = size_t(y) * kSize + size_t(x);
            p.alpha[k] = solid[k] != 0 ? 1.0f : 0.0f;
            p.art.l[k] = face[k] != 0 ? 0.55f + 0.45f * std::fabs(static_cast<float>(y % 20) - 10.0f) / 10.0f : side[k] != 0 && nearFace[k] == 0 ? 0.32f : 0.02f;
        }
    return p;
}

void TestClockDigitsKeepTheirCell() {
    // A digit's border with 45 degree corners and a notch each side where two bars meet; a bar with two points on the right.
    const Loop digit{{20, 12}, {36, 12}, {44, 20}, {44, 28}, {40, 32}, {40, 34}, {44, 38}, {44, 46}, {36, 54}, {20, 54}, {12, 46}, {12, 38}, {16, 34}, {16, 32}, {12, 28}, {12, 20}};
    const Loop upper{{21, 21}, {35, 21}, {35, 29}, {21, 29}}, lower{{21, 37}, {35, 37}, {35, 45}, {21, 45}};
    const std::vector<Loop> one{{{39, 16}, {41, 16}, {44, 19}, {44, 29}, {41, 32}, {39, 32}, {35, 28}, {35, 20}}, {{39, 35}, {41, 35}, {44, 38}, {44, 48}, {41, 51}, {39, 51}, {35, 47}, {35, 39}}};
    const auto mark = [](float y) { return Loop{{16, y}, {18, y}, {22, y + 4}, {22, y + 12}, {18, y + 16}, {16, y + 16}, {12, y + 12}, {12, y + 4}}; };
    std::array<Traced, 12> art;
    for (size_t i = 0; i < 12; ++i) {
        const std::vector<Loop> out = i == 1 ? one : i == 10 ? std::vector<Loop>{mark(16), mark(40)} : i == 11 ? std::vector<Loop>{mark(40)} : std::vector<Loop>{digit};
        const std::vector<Loop> holes = i == 8 ? std::vector<Loop>{upper, lower} : i == 0 || i == 6 || i == 9 ? std::vector<Loop>{lower} : std::vector<Loop>{};
        art[i] = Trace(DrawnClock(out, holes), Lettering::kClock);
    }
    const Clock c = ClockOf(art);
    Require(c.Good(), "twelve pictures make a clock");
    for (size_t i = 0; i < 12; ++i) Require(c.glyph[i].sharp, "every clock digit is fitted, not copied");
    Require(c.glyph[8].out.size() == 1 && c.glyph[8].holes.size() == 2, "the dull side is no part of the digit, its holes are open");
    for (const Point p : digit) Require(Has(c.glyph[8].out, (p - Point{12, 12}) * kUp, 1.2f * kUp), "every corner and both notches are kept");
    Require(c.glyph[8].out[0].size() == digit.size(), "and there are no others");
    for (const Point p : one[0]) Require(Has(c.glyph[1].out, (p - Point{12, 12}) * kUp, 1.2f * kUp), "a 1 stays at the right of its cell");
    const auto eight = Paint(ShapeOf(SolidClock(c, 8)), 64), bar = Paint(ShapeOf(SolidClock(c, 1)), 64);
    Require(eight.inkW == bar.inkW && eight.inkH == bar.inkH, "every digit takes the same room");
    // The colon's dots are inside the digits' height, as far from the bottom as from the top, with a small gap between.
    const auto span = [](const Loop& l) {
        float a = 1e9f, b = -1e9f;
        for (const Point p : l) a = std::min(a, p.y), b = std::max(b, p.y);
        return std::pair{a / kUp, b / kUp};
    };
    Require(c.glyph[kColon].out.size() == 2, "a colon is two dots");
    const auto [t0, t1] = span(c.glyph[kColon].out[0]);
    const auto [b0, b1] = span(c.glyph[kColon].out[1]);
    Require(std::fabs(t0 - 4.0f) < 1.0f && std::fabs(b1 - 38.0f) < 1.0f, "the colon stands in the middle of the digits' height");
    Require(b0 - t1 > 4.0f && b0 - t1 < 7.0f, "its dots are close together, but apart");
    const auto [p0, p1] = span(c.glyph[kPoint].out[0]);
    Require(std::fabs(p1 - 44.0f) < 1.0f && std::fabs((p1 - p0) - (b1 - b0)) < 0.1f, "the point stands where the picture has it, a dot of the same size");
    Require(Paint(ShapeOf(SolidClock(c, kColon)), 64).inkW == Paint(ShapeOf(SolidClock(c, kPoint)), 64).inkW, "both signs too");
    // A lap's digits: as tall as each other, without the empty side of a 1's cell. Our slash is as tall, and leans.
    const auto lapEight = Paint(ShapeOf(SolidLap(c, 8)), 64), lapOne = Paint(ShapeOf(SolidLap(c, 1)), 64), slash = Paint(ShapeOf(SolidLap(c, kSlash)), 64);
    Require(lapOne.inkW * 3 < lapEight.inkW * 2, "a lap's 1 is only as wide as its bar");
    Require(slash.inkW > lapOne.inkW && slash.inkW < 2 * lapEight.inkW, "the slash leans, no wider than the digits allow");
}

void TestOurLetters() {
    for (int c = 0x20; c < 0x180; ++c) {
        const hud_typeface::Glyph* g = TypeOf(static_cast<char16_t>(c));
        if (g == nullptr || g->count == 0) continue;
        for (const Loop& l : LinesOf(*g)) Require(l.size() >= 3 && std::fabs(Area(l)) > 100.0f, "every line of a letter closes round something");
    }
    Require(Typeset(u"e", 0.02f).holes.size() == 1 && Typeset(u"8", 0.02f).holes.size() == 2 && Typeset(u"i", 0.02f).out.size() == 2, "holes and dots are kept apart");
    Require(Typeset(u"\x7f", 0.0f).out.empty(), "a letter we don't have is none");
    // The game's "th", wider apart than the typeface sets it: ours is as tall, as wide, and its two letters don't touch.
    const Letters game = Moved(Typeset(u"th", 0.05f, 0.12f), {700.0f, 300.0f}, 0.2f);
    float like = 0;
    const Letters ours = SuffixOver(game, u"th", like);
    const Bounds a = BoundsOf(game), b = BoundsOf(ours);
    Require(like > 0.85f && ours.out.size() == 2 && ours.holes.empty(), "it is taken for ours");
    Require(std::fabs(a.x0 - b.x0) < 2 && std::fabs(a.x1 - b.x1) < 2 && std::fabs(a.y0 - b.y0) < 2 && std::fabs(a.y1 - b.y1) < 2, "it stands where the game's does");
    Bounds t, h;
    t.Take(ours.out[0]), h.Take(ours.out[1]);
    Require(h.x0 - t.x1 > 4.0f, "there is a black line between its letters");
    Letters other = Typeset(u"o", 0.05f); // (another language's)
    Require(SuffixOver(other, u"th", like).out.size() == 1 && like < kSuffixLike, "another language keeps its own");
    // A cell of the text font: white inside, black round it, clear at its corners.
    const CellArt m = CellOf('M', 33.0f, 2.0f);
    const auto at = [&](float x, float y) { return size_t(y * 2) * size_t(m.w) + size_t(x * 2); };
    Require(m.w >= 66 && m.h >= 102 && m.cover[0] == 0 && m.light[at(6, 30)] > 250 && m.cover[at(6, 30)] > 250, "its stem is white");
    Require(m.cover[at(2.5f, 30)] > 200 && m.light[at(2.5f, 30)] < 40 && m.cover[at(16, 48)] == 0, "and has a black outline");
    const CellArt g = CellOf('g', 25.0f, 2.0f);
    Require(std::all_of(g.cover.begin() + 98 * g.w, g.cover.end(), [](uint8_t v) { return v == 0; }), "a tail stays clear of the line under a name");
    for (const char16_t c : {u'\u00C9', u'\u00C5', u'\u00D1', u'\u0178'}) { // an accent fits over its capital, which still stands on the line
        const CellArt e = CellOf(c, 32.0f, 2.0f);
        Require(std::all_of(e.cover.begin(), e.cover.begin() + 14 * e.w, [](uint8_t v) { return v == 0; }), "room is left over an accent");
        Require(std::any_of(e.light.begin() + 78 * e.w, e.light.begin() + 80 * e.w, [](uint8_t v) { return v > 250; }), "its capital stands on the line");
    }
    Require(SuffixText(1, true) == u"er" && SuffixText(2, true) == u"e" && SuffixText(12, false) == u"th", "each language has its suffixes");
    Require(CellOf(' ', 10.0f, 2.0f).w == 0, "a space has nothing to draw");
}
} // namespace

int main() {
    try {
        TestNumberKeepsCornersAndHole();
        TestTidy();
        TestOutlineIsSharp();
        TestClockDigitsKeepTheirCell();
        TestOurLetters();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "race_hud_letters_tests: %s\n", e.what());
        return 1;
    }
    std::puts("race_hud_letters_tests: ok");
    return 0;
}
