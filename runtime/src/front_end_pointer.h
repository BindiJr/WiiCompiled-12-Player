// Our own front end: the players' pointers (doc 112, the user's pick, Dec 22, 2026: Mario Kart Wii's own Wii Remote
// pointer, on every controller). Where things are on Join, shared by what the pointers hit (hle/eight_view/
// menu_front_end_pointer.part.h) and what the page draws (front_end_page.cpp, front_end_pointer.cpp). In dp of the
// 1920x1080 page.
#pragma once

#include <array>
#include <cstdint>

namespace front_end {
constexpr uint32_t kPointers = 12;
constexpr uint32_t kPointerTrail = 15; // the game's locus00-14: the last 15 frames' places

struct PointerRect {
    float x, y, w, h;
    constexpr bool Has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};
constexpr float kJoinBoxSize = 220.0f; // (426.3 dp drawn at 0.516)
constexpr int JoinBoxX(uint32_t port) { return 118 + static_cast<int>(port % 4) * 253; }
constexpr int JoinBoxY(uint32_t port) { return 168 + static_cast<int>(port / 4) * 216; }
constexpr PointerRect JoinBox(uint32_t port) {
    return {static_cast<float>(JoinBoxX(port)), static_cast<float>(JoinBoxY(port)), kJoinBoxSize, kJoinBoxSize};
}
constexpr PointerRect kGoRect{1212, 372, 570, 152};
constexpr PointerRect kRulesRect{1242, 562, 512, 134};
constexpr PointerRect kBackRect{136, 940, 306, 72};

struct PointerView {
    bool shown = false;
    float x = 0, y = 0;
    std::array<std::array<float, 2>, kPointerTrail> trail{};
};
// What a player's pointer is on.
enum : int { kPointNone = -1, kPointBox, kPointGo, kPointRules, kPointBack };
PointerView PointerOf(uint32_t port);
int PointerTarget(uint32_t port);
} // namespace front_end

namespace front_end_pointer {
void Register(); // the <pointers> element and its texture (once, before the page's document is loaded)
}
