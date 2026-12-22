// Our own front end: the players' pointers (doc 112, the user's pick, Dec 22, 2026: Mario Kart Wii's own Wii Remote
// pointer, on every controller). Where things are on Join, shared by what the pointers hit (hle/eight_view/
// menu_front_end_pointer.part.h) and what the page draws (front_end_page.cpp, front_end_pointer.cpp). In dp of the
// 1920x1080 page.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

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
// The name panel over a player's own box (all 12 can be open at once): the tag list, or the letters.
constexpr PointerRect NamePanel(uint32_t port) { return {static_cast<float>(JoinBoxX(port)) - 13, static_cast<float>(JoinBoxY(port)) + 5, 246, 210}; }
// The list: 5 rows, the last always New tag.
constexpr int kListRows = 5;
constexpr float kListRowH = 40, kListEdge = 5;
// The letters: the name on top, 4 rows of 7 keys (two sets: letters; digits and marks), then the other set, Space, Delete, OK.
constexpr char kKeySets[2][29] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ-.", "1234567890!?-.              "};
constexpr int kKeySet = 28, kKeySpace = 29, kKeyDelete = 30, kKeyOk = 31, kKeys = 32;
constexpr float kNameH = 36;
constexpr PointerRect KeyRect(uint32_t port, int key) {
    const PointerRect p = NamePanel(port);
    if (key < 28) return {p.x + 4 + static_cast<float>(key % 7) * 34, p.y + 3 + kNameH + static_cast<float>(key / 7) * 33, 34, 33};
    constexpr float x[4] = {4, 62, 130, 188}, w[4] = {56, 66, 56, 54};
    return {p.x + x[key - 28], p.y + 3 + kNameH + 4 * 33 + 2, w[key - 28], 33};
}
constexpr PointerRect kGoRect{1212, 372, 570, 152};
constexpr PointerRect kRulesRect{1242, 562, 512, 134};
constexpr PointerRect kBackRect{136, 940, 306, 72};

struct PointerView {
    bool shown = false;
    float x = 0, y = 0;
    float scale = 1; // (half in a name panel, whose keys it would cover)
    std::array<std::array<float, 2>, kPointerTrail> trail{};
};
// What a player's pointer is on.
enum : int { kPointNone = -1, kPointBox, kPointGo, kPointRules, kPointBack, kPointKey = 100, kPointRow = 200 };
PointerView PointerOf(uint32_t port);
int PointerTarget(uint32_t port);

// The name tags (menu_front_end_tags.part.h).
std::string TagOf(uint32_t port);     // the player's name tag, or empty
std::string TagBoxText(uint32_t port); // their Join box's words: the tag, No tag, New tag...
struct TagListView {
    bool open = false;
    struct Row {
        std::string text;
        bool on = false, taken = false;
    };
    std::array<Row, kListRows> rows;
    bool above = false, below = false; // more that way
};
TagListView TagListOf(uint32_t port);
struct KeyboardView {
    bool open = false;
    std::string text;
    int set = 0;          // kKeySets
    bool capital = false;
    bool refused = false; // the name is there already
};
KeyboardView KeyboardOf(uint32_t port);
uint32_t Naming();        // the players whose panel is open (bits): Go waits for them
bool NamingRefused();     // Go was just pressed while it waits
} // namespace front_end

namespace front_end_pointer {
void Register(); // the <pointers> element and its texture (once, before the page's document is loaded)
}
