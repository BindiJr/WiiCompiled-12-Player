// Which side of its kart a name tag is on, and when it shows (name_tag_fit.h).
#include "name_tag_fit.h"

#include <cstdio>
#include <stdexcept>
#include <utility>

namespace {
using namespace name_tag;
void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
// A quarter-width cell of a 12-player race, in the units its layer has there, and the flatter tag.
constexpr float kHalfW = 104, kHalfH = 78;
Tag At(int32_t racer, float x, float y, float depth, float scale = 0.55f) { return {racer, x, y, depth, scale, {-2.5f, 136, 5.5f, 39}, {-0.6f, 8.6f, -3.5f, 10.5f}}; }
Screen Bare(uint32_t most = 1) {
    Screen s;
    s.cell = {-kHalfW, kHalfW, -kHalfH, kHalfH};
    s.marginX = s.marginY = 10, s.marginTop = 2.5f;
    s.most = most;
    return s;
}
Screen Cell(uint32_t most = 1) {
    Screen s = Bare(most);
    s.Take({-94, -52, 27, 68});  // the item frame
    s.Take({-94, -35, -68, -6}); // the place and the lap
    s.Take({72, 94, -68, -10});  // the coins
    return s;
}
struct Run {
    std::array<State, kMostTags> state{};
    std::array<Spot, kMostTags> spot{};
    void Step(const Screen& s, const std::array<Tag, 2>& t, uint32_t n, int times = 1) {
        for (; times > 0; --times) Placer::Place(s, t.data(), state.data(), spot.data(), n, 1);
    }
};

void TheGamesSideFirst() {
    Run r;
    r.Step(Cell(), {At(1, 0, 0, 50)}, 1, 30);
    Require(!r.spot[0].left && r.spot[0].alpha == 255, "a tag that fits on the game's side isn't there");
}
void MirroredNearTheRight() {
    Run r;
    r.Step(Cell(), {At(1, 60, 0, 50)}, 1, 30);
    Require(r.spot[0].left && r.spot[0].alpha == 255, "a tag near the right edge isn't mirrored");
    const Box a = name_tag::At(At(1, 0, 0, 50), At(1, 0, 0, 50).body, false), b = name_tag::At(At(1, 0, 0, 50), At(1, 0, 0, 50).body, true);
    Require(a.x0 == -b.x1 && a.x1 == -b.x0 && a.y0 == b.y0 && a.y1 == b.y1, "the mirror isn't exact");
}
void NeitherSide() {
    Run r;
    r.Step(Cell(), {At(1, 0, 60, 50)}, 1, 30);
    Require(r.spot[0].alpha == 0, "a tag past the top shows");
    int waited = 0;
    while (r.spot[0].alpha <= 0 && waited < 300) r.Step(Cell(), {At(1, 0, 0, 50)}, 1), ++waited;
    Require(waited > 4 && waited < 60, "a tag comes back at once, or not at all");
}
void HeldAcrossTheMiddle() {
    // From side to side within the band where both fit: it never turns.
    Run r;
    for (int f = 0; f < 3600; ++f) r.Step(Bare(), {At(1, 9 * std::sin(0.05f * static_cast<float>(f)), 0, 50)}, 1);
    Require(r.state[0].turns == 0 && r.spot[0].alpha == 255, "a tag turned where it fitted");
}
void FadesToTheOtherSide() {
    Run r;
    r.Step(Bare(), {At(1, -20, 0, 50)}, 1, 30);
    float last = 255;
    bool left = false, turned = false;
    for (int f = 0; f < 400; ++f) {
        const Tag t = At(1, -20 + 0.25f * static_cast<float>(f), 0, 50);
        r.Step(Bare(), {t}, 1);
        const Spot& p = r.spot[0];
        if (p.left != left) Require(last <= 0 || p.alpha <= 255.0f / kInFrames + 0.1f, "a tag swung across"), turned = true, left = p.left;
        Require(last - p.alpha <= 255.0f / kOutFrames + 0.1f, "a tag went out at once");
        Require(p.alpha <= 0 || InsideMargin(Bare(), t, p.left), "a tag passed the margin");
        last = p.alpha;
    }
    Require(turned && r.state[0].turns == 1, "a kart crossing the screen doesn't turn its tag once");
}
void OneUntilItDropsOut() {
    Run r;
    r.Step(Bare(), {At(1, 0, 0, 50), At(2, -10, -10, 90)}, 2, 30);
    Require(r.spot[0].alpha == 255 && r.spot[1].alpha == 0, "not the nearest one");
    for (int f = 0; f < 120; ++f) r.Step(Bare(), {At(1, 0, 0, 90), At(2, -10, -10, 40)}, 2);
    Require(r.spot[0].alpha == 255 && r.spot[1].alpha == 0, "a screen's tag went to a kart that came nearer");
    for (int f = 0; f < 60; ++f) r.Step(Bare(), {At(1, 0, 70, 90), At(2, -10, -10, 40)}, 2);
    Require(r.spot[0].alpha == 0 && r.spot[1].alpha == 255, "the next kart doesn't get the tag");
}
void TwoDontCover() {
    Run r;
    const Screen s = Bare(4);
    for (int f = 0; f < 60; ++f) {
        const std::array<Tag, 2> t{At(1, 0, 0, 40), At(2, -12, 5, 90)};
        r.Step(s, t, 2);
        Require(f < 30 || (r.spot[0].alpha == 255 && !r.spot[0].left), "the nearer kart's tag gave way");
        Require(r.spot[1].alpha <= 0 || r.spot[1].left, "two tags cover each other");
    }
    Require(r.spot[1].left && r.spot[1].alpha == 255, "the farther kart's tag isn't mirrored");
}
// Two karts wandering for two minutes, the item frame coming and going.
void OverTime() {
    Run r;
    uint32_t past = 0, shown = 0, gone = 0, turns = 0;
    std::array<float, 2> last{};
    constexpr int kFrames = 7200;
    for (int f = 0; f < kFrames; ++f) {
        const float t = static_cast<float>(f) / 60.0f;
        Screen s = Bare();
        const Screen full = Cell();
        for (uint32_t i = std::fmod(t, 9.0f) < 5.0f ? 0u : 1u; i < full.count; ++i) s.Take(full.taken[i]);
        const std::array<Tag, 2> tags{At(1, 80 * std::sin(0.7f * t), 10 + 25 * std::sin(0.43f * t), 60 + 20 * std::sin(0.31f * t)),
                                      At(2, 80 * std::sin(0.52f * t + 1), 10 + 22 * std::sin(0.61f * t + 2), 60 + 20 * std::sin(0.27f * t + 1))};
        r.Step(s, tags, 2);
        for (uint32_t i = 0; i < 2; ++i) {
            past += r.spot[i].alpha > 0 && !InsideMargin(s, tags[i], r.spot[i].left);
            gone += last[i] > 0 && r.spot[i].alpha <= 0, last[i] = r.spot[i].alpha;
        }
        Require(r.spot[0].alpha <= 0 || r.spot[1].alpha <= 0, "a small screen shows two tags");
        shown += r.spot[0].alpha > 64 || r.spot[1].alpha > 64;
    }
    turns = r.state[0].turns + r.state[1].turns;
    std::printf("two karts for 120 s: shown %u of %d, past the margin %u, gone %u times, turned %u times\n", shown, kFrames, past, gone, turns);
    Require(past == 0, "a tag passed the margin");
    Require(gone < 70, "tags blink");
}
} // namespace

int main() {
    try {
        TheGamesSideFirst();
        MirroredNearTheRight();
        NeitherSide();
        HeldAcrossTheMiddle();
        FadesToTheOtherSide();
        OneUntilItDropsOut();
        TwoDontCover();
        OverTime();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
    std::puts("name tag sides: ok");
    return 0;
}
