// Where a name tag goes (name_tag_fit.h): inside its screen, clear of the HUD and of nearer karts' tags, and steady.
#include "name_tag_fit.h"

#include <cstdio>
#include <stdexcept>

namespace {
using namespace name_tag;
void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
// A quarter-width cell of a 12-player race, in the units its layer has there, and the layout's own tag.
constexpr float kHalfW = 104, kHalfH = 78;
constexpr Shape kShape{{8, 158, 17, 62}, 3, 2, 17.5f, 21};
Tag At(int32_t racer, float x, float y, float depth, float scale = 0.5f) { return {racer, x, y, depth, scale, kShape}; }
Screen Cell() {
    Screen s;
    s.cell = {-kHalfW, kHalfW, -kHalfH, kHalfH};
    s.marginX = s.marginY = 10; // (the HUD's: its item frame, numbers and coins below end there)
    s.Take({-94, -52, 27, 68});   // the item frame
    s.Take({-94, -35, -68, -6});  // the place and the lap
    s.Take({72, 94, -68, -10});   // the coins
    s.ahead = {-0.28f * kHalfW, 0.28f * kHalfW, -kHalfH, 0.3f * kHalfH};
    return s;
}
Screen Bare() {
    Screen s = Cell();
    s.count = 0;
    return s;
}
bool Good(const Screen& s, const Tag& t, const Spot& p) {
    const Box b = BodyAt(t, p.size, p.dx, p.dy);
    if (!Within(b, s.Inside())) return false;
    for (uint32_t i = 0; i < s.count; ++i)
        if (Hits(b, s.taken[i])) return false;
    return true;
}
struct Run {
    std::array<State, kMostTags> state{};
    std::array<Spot, kMostTags> spot{};
    void Step(const Screen& s, const std::array<Tag, 2>& t, uint32_t n) { Placer::Place(s, t.data(), state.data(), spot.data(), n, 1); }
};

void HomeWhenThereIsRoom() {
    Run r;
    r.Step(Bare(), {At(1, -40, 0, 50)}, 1);
    Require(r.spot[0].dx == 0 && r.spot[0].dy == 0 && r.spot[0].size == 1 && r.spot[0].alpha == 255, "a tag with room was moved");
}
void InsideAtTheEdges() {
    for (const auto& [x, y] : {std::pair{95.0f, 0.0f}, std::pair{60.0f, 70.0f}, std::pair{-100.0f, 60.0f}, std::pair{-10.0f, 72.0f}, std::pair{100.0f, -75.0f}}) {
        Run r;
        const Tag t = At(1, x, y, 50);
        r.Step(Bare(), {t}, 1);
        Require(r.spot[0].alpha == 255 && Good(Bare(), t, r.spot[0]), "a tag at an edge is not inside");
    }
}
void ClearOfTheHud() {
    Run r;
    const Tag t = At(1, -85, 10, 50); // under the item frame
    r.Step(Cell(), {t}, 1);
    Require(r.spot[0].alpha == 255 && Good(Cell(), t, r.spot[0]), "a tag lies under the item frame");
}
void NearerKeepsItsSpot() {
    Run r;
    const std::array<Tag, 2> t{At(1, -8, 20, 90), At(2, 0, 16, 40)};
    r.Step(Bare(), t, 2);
    Require(r.spot[1].dx == 0 && r.spot[1].dy == 0, "the nearer kart's tag moved");
    Require(r.spot[0].alpha == 255 && !Hits(BodyAt(t[0], r.spot[0].size, r.spot[0].dx, r.spot[0].dy), BodyAt(t[1], 1, 0, 0)), "two tags overlap");
}
void NoRoomFades() {
    Screen s = Bare();
    s.Take({-kHalfW, kHalfW, -kHalfH, kHalfH});
    Run r;
    r.Step(Bare(), {At(1, 0, 0, 50)}, 1);
    float last = 255;
    for (int i = 0; i < 40; ++i) {
        r.Step(s, {At(1, 0, 0, 50)}, 1);
        Require(last - r.spot[0].alpha <= kOut + 0.01f, "a tag went out at once");
        last = r.spot[0].alpha;
    }
    Require(last == 0, "a tag without a spot is still there");
    for (int i = 0; i < 60; ++i) r.Step(Bare(), {At(1, 0, 0, 50)}, 1);
    Require(r.spot[0].alpha == 255, "a tag doesn't come back once there is room");
}
void OffScreenKartHasNoTag() {
    Run r;
    r.Step(Bare(), {At(1, 130, 0, 50)}, 1);
    Require(r.spot[0].alpha == 0, "a kart outside the screen has a tag");
}
// A kart driving off each side: its tag slides, then fades out, and passes the margin on no frame.
void InsideWhileItLeaves() {
    for (const auto& [vx, vy] : {std::pair{1.0f, 0.0f}, std::pair{-1.0f, 0.1f}, std::pair{0.3f, 1.0f}, std::pair{-0.2f, -1.0f}, std::pair{4.0f, 1.0f}}) {
        Run r;
        uint32_t fading = 0;
        for (int f = 0; f < 240; ++f) {
            const Tag t = At(1, vx * static_cast<float>(f), vy * static_cast<float>(f), 50);
            r.Step(Cell(), {t}, 1);
            const Spot& p = r.spot[0];
            if (p.alpha <= 0) continue;
            fading += p.alpha < 255;
            Require(Within(BodyAt(t, p.size, p.dx, p.dy), Cell().Inside()), "a tag passed the margin as its kart left");
        }
        Require(fading > 0 && r.spot[0].alpha == 0, "a tag stays after its kart left");
    }
}
void SmallerOnlyWhenNeeded() {
    Screen s = Bare();
    s.cell = {-kHalfW, kHalfW, -20, 78};
    s.marginX = s.marginY = 2;
    s.Take({-kHalfW, -36, -20, 78}); // 70 units wide are left, one tag is 75
    s.Take({34 + 6, kHalfW, -20, 78});
    Run r;
    const Tag t = At(1, 0, 10, 50);
    r.Step(s, {t}, 1);
    Require(r.spot[0].size < 1 && r.spot[0].size >= 0.8f && r.spot[0].alpha == 255 && Good(s, t, r.spot[0]), "a tag that fits smaller isn't shown");
}
// Two karts wandering for two minutes, the item frame coming and going.
void SteadyOverTime() {
    Run r;
    std::array<Box, 2> before{};
    uint32_t outside = 0, on = 0, overlaps = 0, jumps = 0, shown = 0;
    constexpr int kFrames = 7200;
    for (int f = 0; f < kFrames; ++f) {
        const float t = static_cast<float>(f) / 60.0f;
        Screen s = Bare();
        const Screen full = Cell();
        for (uint32_t i = std::fmod(t, 9.0f) < 5.0f ? 0u : 1u; i < full.count; ++i) s.Take(full.taken[i]);
        const std::array<Tag, 2> tags{At(1, 90 * std::sin(0.7f * t), 25 + 25 * std::sin(0.43f * t), 60 + 20 * std::sin(0.31f * t)),
                                      At(2, 90 * std::sin(0.52f * t + 1), 25 + 22 * std::sin(0.61f * t + 2), 60 + 20 * std::sin(0.27f * t + 1))};
        r.Step(s, tags, 2);
        std::array<Box, 2> now{};
        for (uint32_t i = 0; i < 2; ++i) {
            now[i] = BodyAt(tags[i], r.spot[i].size, r.spot[i].dx, r.spot[i].dy);
            outside += r.spot[i].alpha > 0 && !Within(now[i], s.Inside()); // (however faint)
            if (r.spot[i].alpha < 64) continue;
            ++shown;
            on += !Good(s, tags[i], r.spot[i]);
            if (f > 0 && std::hypot(now[i].x0 - before[i].x0, now[i].y0 - before[i].y0) > 26) ++jumps;
        }
        overlaps += r.spot[0].alpha >= 64 && r.spot[1].alpha >= 64 && Hits(now[0], now[1]);
        before = now;
    }
    const uint32_t moves = r.state[0].moves + r.state[1].moves;
    std::printf("two karts for 120 s: shown %u of %d, outside %u, on the HUD %u, on each other %u, jumps %u, spot changes %u\n", shown, 2 * kFrames, outside, on, overlaps,
                jumps, moves);
    Require(outside == 0, "a tag passed the margin");
    Require(on < 240 && overlaps < 400, "tags lie over the HUD or each other for longer than a change of spot takes");
    Require(jumps == 0, "a tag jumped");
    Require(moves < 120, "a tag changes its spot too often");
    Require(shown > 11000, "tags are hidden too much");
}
} // namespace

int main() {
    try {
        HomeWhenThereIsRoom();
        InsideAtTheEdges();
        ClearOfTheHud();
        NearerKeepsItsSpot();
        NoRoomFades();
        OffScreenKartHasNoTag();
        InsideWhileItLeaves();
        SmallerOnlyWhenNeeded();
        SteadyOverTime();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
    std::puts("name tag placing: ok");
    return 0;
}
