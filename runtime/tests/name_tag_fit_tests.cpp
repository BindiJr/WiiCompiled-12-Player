// Which name tag a small screen shows, and on which side of its kart (name_tag_fit.h).
#include "name_tag_fit.h"

#include <array>
#include <cstdio>
#include <stdexcept>

namespace {
using namespace name_tag;
void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
// A quarter-width cell of a 12-player race, in the units its layer has there, and the flatter tag.
constexpr Box kCell{-104, 104, -78, 78};
Tag At(int32_t racer, float x, float y = 0, float depth = 50) { return {racer, x, y, depth, 0.55f, {-2.5f, 136, 5.5f, 39}, {-2.5f, 77.5f, 12, 35}}; }
bool Left(float x, float y = 0) {
    Screen s;
    const Tag t = At(1, x, y);
    Require(s.Pick(kCell, &t, 1, 1) == 0, "a tag the game has up isn't shown");
    return s.left;
}

void Side() {
    Require(!Left(0) && !Left(-150) && !Left(60), "a tag that is mostly on the screen isn't on the game's side");
    // Its name reaches from 1.4 units left of the kart to 42.6 right of it: half of it is past the edge from 83.4 on.
    Require(!Left(83), "a tag with less than half its name past the edge is mirrored");
    Require(Left(84) && Left(104), "a tag with most of its name past the right edge isn't mirrored");
    Require(!Left(300), "a tag is mirrored where neither side shows any of the name");
    Require(!Left(84, 90), "a tag is mirrored for a name past the top");
}
void Mirror() {
    const Tag t = At(1, 0);
    Require(t.body.x0 + MirrorShift(t.body) == -t.body.x1 && t.body.x1 + MirrorShift(t.body) == -t.body.x0, "the mirror isn't exact");
    Require(NameShown(kCell, t, false) == 1 && NameShown(kCell, t, true) == 1, "a name in the middle isn't all there");
}
void KeepsItsSide() {
    Screen s;
    for (float x = 0; x < 140; ++x) {
        const Tag t = At(1, x);
        Require(s.Pick(kCell, &t, 1, 1) == 0 && !s.left, "a tag changed sides, or went, as its kart left the screen");
    }
    s = {};
    for (float x = 100; x > -140; --x) {
        const Tag t = At(1, x);
        Require(s.Pick(kCell, &t, 1, 1) == 0 && s.left, "a mirrored tag changed sides, or went");
    }
}
void OneUntilItDropsOut() {
    Screen s;
    std::array<Tag, 2> t{At(1, 0, 0, 50), At(2, 95, 0, 90)};
    for (int f = 0; f < 40; ++f) Require(s.Pick(kCell, t.data(), 2, 1) == 0, "not the nearest one");
    Require(s.alpha == 255, "a tag didn't come up");
    t[0].depth = 200;
    Require(s.Pick(kCell, t.data(), 2, 1) == 0, "a screen's tag went to a kart that came nearer");
    Require(s.Pick(kCell, &t[1], 1, 1) == 0 && s.racer == 2 && s.left, "the next kart doesn't get the tag, on its own side");
    Require(s.alpha == kFade, "the next tag was there at once");
    Require(s.Pick(kCell, nullptr, 0, 1) == -1 && s.racer == -1, "a tag stayed after the game took it away");
}
} // namespace

int main() {
    try {
        Side();
        Mirror();
        KeepsItsSide();
        OneUntilItDropsOut();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
    std::puts("name tag sides: ok");
    return 0;
}
