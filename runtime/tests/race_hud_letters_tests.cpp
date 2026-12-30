// The race HUD's letter shapes (race_hud_letters.part.h) on made-up letters: no art from the disc.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <optional>
#include <stdexcept>
#include <vector>

namespace {
#include "race_hud_letters.part.h"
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
} // namespace

int main() {
    try {
        TestNumberKeepsCornersAndHole();
        TestTidy();
        TestOutlineIsSharp();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "race_hud_letters_tests: %s\n", e.what());
        return 1;
    }
    std::puts("race_hud_letters_tests: ok");
    return 0;
}
