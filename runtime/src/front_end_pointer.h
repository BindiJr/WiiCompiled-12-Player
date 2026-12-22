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
// The name panel over a player's own box (all 12 can be open at once): the tag list.
constexpr PointerRect NamePanel(uint32_t port) { return {static_cast<float>(JoinBoxX(port)) - 13, static_cast<float>(JoinBoxY(port)) + 5, 246, 210}; }
// The list: 5 rows, the last always New tag.
constexpr int kListRows = 5;
constexpr float kListRowH = 40, kListEdge = 5;
// The name keyboard (doc 112 section 9, the user's pick B, Dec 22): one for everyone who is naming, over the rules side,
// in the order of the Wii's own: digits and Del; QWERTY's three rows, each further in; Shift before the last; Back, Space
// and OK. Keys 0-39 type kKeyChars. (KeyRect is a key's whole place, no gaps; it is drawn a little inside.)
constexpr char kKeyChars[] = "1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM.!?";
constexpr int kKeyLetters = 40, kKeyDelete = 40, kKeyShift = 41, kKeyBack = 42, kKeySpace = 43, kKeyOk = 44, kKeys = 45;
constexpr PointerRect kKeyboard{1122, 168, 776, 632};
constexpr float kKeyW = 66, kKeyH = 76, kKeyRowInset[4] = {0, 0.4f, 0.8f, 1.45f}; // (insets in keys)
constexpr PointerRect KeyRect(int key) {
    constexpr float x = kKeyboard.x + 14, y = kKeyboard.y + 92;
    if (key < kKeyLetters) {
        const int row = key / 10;
        return {x + (kKeyRowInset[row] + static_cast<float>(key % 10)) * kKeyW, y + static_cast<float>(row) * kKeyH, kKeyW, kKeyH};
    }
    constexpr float at[5] = {660, 0, 0, 156, 536}, w[5] = {92, 95.7f, 156, 380, 220};
    const int k = key - kKeyLetters;
    return {x + at[k], y + (k == 0 ? 0.0f : k == 1 ? 3.0f : 4.0f) * kKeyH, w[k], kKeyH};
}
constexpr PointerRect kGoRect{1212, 372, 570, 152};
constexpr PointerRect kRulesRect{1242, 562, 512, 134};
constexpr PointerRect kBackRect{136, 940, 306, 72};

struct PointerView {
    bool shown = false;
    float x = 0, y = 0;
    float scale = 1; // (half in a name list or on the keyboard, which it would cover)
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
    bool refused = false; // the name is there already
};
KeyboardView KeyboardOf(uint32_t port);
bool Capitals(); // the Shift everyone shares
uint32_t KeyPresses(int key); // how often a key has been pressed (each starts its flash)
uint32_t Naming();        // the players whose panel is open (bits): Go waits for them
bool NamingRefused();     // Go was just pressed while it waits
} // namespace front_end

namespace front_end_pointer {
void Register(); // the <pointers> element and its texture (once, before the page's document is loaded)
}
