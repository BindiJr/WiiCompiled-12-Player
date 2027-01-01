// Where our front end's pages put things at each window shape (doc 113): plain numbers, no drawing, so
// tests/front_end_layout_tests.cpp can check every width and player count.
//
// Units: dp, 1080 to the page's height. The page is a 1920 x 1080 box centred in the window: x 0 to 1920 is what a 16:9
// window shows; a wider one also shows x below 0 and past 1920 (32:9: -960 to 2880), a narrower one less (4:3: 240 to
// 1680). At 16:9 every number is the page's as it was before doc 113.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "two_tv_layout.h"

namespace front_end_layout {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    constexpr int Right() const { return x + w; }
    constexpr int Bottom() const { return y + h; }
};

enum class Kind : uint8_t {
    Narrow, // 4:3: the roster across the top, the panels under it; the courses a cup a row
    Normal, // 16:10 (tightened) and 16:9
    Wide,   // 21:9: bigger cards and panels; the courses' names under their pictures, the preview and votes at the right
    Ultra,  // 32:9: the players' own panels go out to the sides, further the more play; what all read in the middle
};

struct Shape {
    Kind kind = Kind::Normal;
    int width = 1920;             // the window's, in dp
    int left = 0, right = 1920;   // the window's edges on the page
    bool exact = true;            // 16:9: the page as it always was
    constexpr bool operator==(const Shape& o) const { return kind == o.kind && width == o.width; }
};

constexpr int kNarrowBelow = 1690, kWideFrom = 2200, kUltraFrom = 3000;
constexpr int kMinWidth = 1440; // (narrower than 4:3: the page is fitted by its width)

// The pages' dp at any shape: the height's, down to 4:3.
inline float PageScale(float width, float height) {
    if (width <= 0 || height <= 0) return 0.0f;
    return std::min(width / static_cast<float>(kMinWidth), height / 1080.0f);
}

inline Shape ShapeFor(float width, float height) {
    Shape s;
    const float scale = PageScale(width, height);
    if (scale <= 0.0f) return s;
    const int w = static_cast<int>(width / scale + 0.5f);
    // (1366 x 768 is 1921: a few dp either way is 16:9.)
    s.exact = w >= 1912 && w <= 1928;
    s.width = s.exact ? 1920 : w;
    s.kind = s.width < kNarrowBelow ? Kind::Narrow : s.width < kWideFrom ? Kind::Normal : s.width < kUltraFrom ? Kind::Wide : Kind::Ultra;
    s.left = 960 - s.width / 2;
    s.right = s.left + s.width;
    return s;
}

// How wide the players' panels may reach (doc 113): 21:9 the window (to 2520); 32:9 2520 with 4 players, 3140 with 12.
constexpr int Reach(const Shape& s, int players) {
    if (s.kind == Kind::Ultra) return std::min(s.width - 44, 2520 + 620 * (std::clamp(players, 4, 12) - 4) / 8);
    if (s.kind == Kind::Wide) return std::min(s.width, 2520) - 44;
    if (s.kind == Kind::Narrow) return s.width - 36;
    return std::min(s.width, 1920) - 60;
}

// The words round the pages: the title's left, the band's right, the Back button's left (its plate; the shadow is 2 dp
// right of it).
struct Frame {
    int title, bandRight, back;
};
constexpr Frame FrameFor(const Shape& s, int reach) {
    if (s.exact) return {94, 1824, 136};
    const int l = 960 - reach / 2, r = 960 + reach / 2;
    if (s.kind == Kind::Normal) return {l + 64, r - 66, l + 106};
    if (s.kind == Kind::Narrow) return {l + 22, r - 22, l + 40};
    return {l + 22, r - 22, l + 46};
}

// ---- Join ----------------------------------------------------------------------------------------------------------

// The 12 boxes (a list of names opens over its own box), the rules' summary, Go and Change rules, and the name keyboard,
// which opens over those. 4:3: the boxes in two rows of six, the rest under them. The pointers aim by these too
// (front_end_pointer.h).
struct Join {
    int columns = 4, boxX = 118, boxY = 168, pitchX = 253, pitchY = 216, box = 220;
    int plateX = 20, plateY = 146;                  // the name's plate in its box (180 x 50)
    int listW = 246, listH = 210, listY = 5, rowH = 40; // the list over it
    Rect keyboard{1122, 168, 776, 632};
    int keyTop = 92, keyH = 76;                     // the keys' top in it, a key's height
    float keyW = 66;
    Rect go{1212, 372, 570, 152}, rules{1242, 562, 512, 134}, players{1242, 736, 512, 134};
    Rect end{};                                     // End cup or End the night, when there is one (JoinWithEnd)
    int sumX = 1160, sumY = 168, sumW = 680;        // three lines: 84, 50, 50
    int reach = 1810;
    int left = 0, right = 1920, back = 136;
};
constexpr int kKeysWide = 752; // the keys' whole width at 66 a key
constexpr Join JoinFor(const Shape& s) {
    Join j;
    j.left = s.left;
    j.right = s.right;
    if (s.kind == Kind::Narrow) {
        const int in = s.width - 36, l = 960 - in / 2;
        j.reach = in;
        j.columns = 6;
        j.box = 200;
        j.pitchX = std::min(in / 6, 253);
        j.pitchY = 206;
        j.boxX = 960 - 3 * j.pitchX + (j.pitchX - j.box) / 2;
        j.boxY = 150;
        j.plateX = 10;
        j.plateY = 133;
        j.listW = std::min(j.pitchX - 4, 246);
        j.listH = 200;
        j.listY = 0;
        j.rowH = 38;
        const int kw = std::min(in, 1160);
        j.keyboard = {960 - kw / 2, 562, kw, 336};
        j.keyTop = 42;
        j.keyH = 52;
        j.keyW = 66.0f * static_cast<float>(kw - 24) / static_cast<float>(kKeysWide);
        j.go = {960 + (in / 2 - 600) / 2, 576, 600, 124};
        j.rules = {960 + (in / 2 - 512) / 2, 710, 512, 90};
        j.players = {j.rules.x, 808, 512, 90};
        j.sumX = l + 22;
        j.sumY = 640;
        j.sumW = in / 2 - 40;
    } else if (s.kind == Kind::Normal && !s.exact) {
        j.reach = std::min(s.width, 1920) - 60;
        if (s.width < 1890) { // (16:10: the same page, closer together)
            const int in = s.width - 36, l = 960 - in / 2, kw = 730;
            j.pitchX = std::min((in - kw - 12) / 4, 253);
            j.listW = std::min(j.pitchX - 4, 246);
            j.boxX = l + (j.listW - j.box) / 2;
            j.keyboard = {l + in - kw, 168, kw, 632};
            j.keyW = 66.0f * static_cast<float>(kw - 24) / static_cast<float>(kKeysWide);
            j.go.x = j.keyboard.x + 80;
            j.rules.x = j.keyboard.x + 109;
            j.players.x = j.rules.x;
            j.sumX = j.keyboard.x + 38;
        }
    }
    j.back = FrameFor(s, j.reach).back;
    return j;
}
// The same with a fourth button under the three, in the height they had.
constexpr Join JoinWithEnd(Join j) {
    const int top = j.go.y, span = j.players.Bottom() - top, gap = span / 40;
    j.go.h = (span - 3 * gap) * 30 / 100;
    j.rules.h = j.players.h = (span - 3 * gap - j.go.h) / 3;
    j.rules.y = j.go.Bottom() + gap;
    j.players.y = j.rules.Bottom() + gap;
    j.end = {j.players.x, j.players.Bottom() + gap, j.players.w, j.players.h};
    return j;
}
constexpr Rect JoinBoxRect(const Join& j, int p) { return {j.boxX + p % j.columns * j.pitchX, j.boxY + p / j.columns * j.pitchY, j.box, j.box}; }
constexpr Rect JoinListRect(const Join& j, int p) {
    const Rect b = JoinBoxRect(j, p);
    return {b.x + (j.box - j.listW) / 2, b.y + j.listY, j.listW, j.listH};
}

// ---- The Players screen (doc 115 section 7.3) -------------------------------------------------------------------------

// The names as cards, `columns` x kPlayerRows a page, an arrow at each side; the one chosen beside them.
constexpr int kPlayerRows = 6;
struct PlayersPage {
    int columns = 3, x = 122, y = 146, cardW = 330, cardH = 110, gap = 8;
    int arrowL = 72, arrowR = 1178, arrowY = 497; // (their middles)
    Rect panel{1240, 146, 620, 750};
    int reach = 1884;
    constexpr int CardsRight() const { return x + columns * (cardW + gap) - gap; }
};
constexpr PlayersPage PlayersFor(const Shape& s) {
    PlayersPage p;
    const int w = s.exact ? 1920 : std::min(s.width, 2560), l = 960 - w / 2;
    // (The widest panel that costs no column: 620 at 16:9, 490 at 4:3.)
    const auto columns = [&](int panel) { return (w - 60 - panel - 112 - 122 + p.gap) / (296 + p.gap); };
    int panel = 620;
    while (panel > 490 && columns(panel) < columns(490)) panel -= 10;
    p.columns = std::clamp(columns(panel), 1, 5);
    while (panel > 490 && (w - 60 - panel - 112 - 122 + p.gap) / p.columns - p.gap < 318) panel -= 10; // (the VR beside a P tag)
    p.cardW = std::min((w - 60 - panel - 112 - 122 + p.gap) / p.columns - p.gap, 330);
    p.x = l + 122;
    p.arrowL = p.x - 50;
    p.arrowR = p.CardsRight() + 50;
    p.panel.x = p.CardsRight() + 112;
    p.panel.w = l + w - 60 - p.panel.x;
    p.reach = w - 36;
    return p;
}
constexpr Rect PlayerCard(const PlayersPage& p, int i) { return {p.x + i % p.columns * (p.cardW + p.gap), p.y + i / p.columns * (p.cardH + p.gap), p.cardW, p.cardH}; }
// Join's keyboard over the panel, for a rename: 16:9's at every shape.
constexpr Join JoinForPlayers(const Shape& s) {
    Join j = JoinFor(s);
    const Join wide;
    const PlayersPage p = PlayersFor(s);
    j.keyboard = wide.keyboard;
    j.keyboard.x = std::min(p.panel.Right() + 48, s.right - 12) - wide.keyboard.w;
    j.keyTop = wide.keyTop;
    j.keyH = wide.keyH;
    j.keyW = wide.keyW;
    return j;
}

// ---- Characters & Vehicles -----------------------------------------------------------------------------------------

enum class Panel : uint8_t {
    Classic, // 16:9: the arrows by the vehicle's name, or under it at 9 or more, so the kart has the panel's width
    Slim,    // 16:10: the same, narrower
    Tall,    // the same, bigger: the arrows by the vehicle's name, so the kart has the panel's width
    Short,   // 4:3: one line for the vehicle, the drift side by side
    Lying,   // 32:9, 9 or more: the model at the left, the words at the right
};

// The model's picture for a standing character, in % of the one for the same character on a kart, so both are drawn at one
// size. The game draws a standing driver at scale 1.6 and a kart with its driver at 1.3, 1.2 or 1.1 (light, medium,
// heavy: MenuDriverModel::Update, MenuKartModel::Update) into textures of the same size.
constexpr int StandingPercent(uint32_t weight) { return weight == 0 ? 81 : weight == 1 ? 75 : 69; }

// How much of its picture's height a figure on its vehicle takes above the ground (measured, all 24 on their 12: 42 to
// 57%), and the few that take more: the Booster Seat's canopy, Dry Bowser. `card` as on the page (23 Dry Bowser).
constexpr int kTallPercent = 57;
constexpr uint32_t kBoosterSeat = 3;
constexpr int TallPercent(uint32_t card, uint32_t vehicle) {
    return vehicle == kBoosterSeat ? 71 : card == 23 ? 64 : kTallPercent;
}

// A page with this many players or fewer has room for the 12 vehicles at once and their bars in each panel (doc 119, the
// user's pick A, Dec 24).
constexpr int kGaragePlayers = 4;

struct Chars {
    // The cards: `columns` across; 24 characters, the two Mii outfits (`miiTiles`: ordinary cards at the rows' ends).
    int columns = 6, cardX = 622, cardY = 217, cardW = 106, cardH = 116, pitchX = 114, pitchY = 124;
    bool miiTiles = false;
    int outfitH = 116;
    // The panels: both sides (half the players each), or `below`: rows across the page.
    Panel style = Panel::Classic;
    bool below = false;
    int panelW = 180, panelH = 371, perRow = 3, gap = 10, top = 147;
    int sideW = 560, leftX = 30, rightX = 1330;
};

constexpr Chars CharsFor(const Shape& s, int players, bool miis) {
    Chars c;
    const int n = std::max(players, 1);
    if (s.kind == Kind::Normal) {
        const int in = std::min(s.width, 1920);
        c.sideW = s.exact || in == 1920 ? 560 : (in - 32 - 676 - 32) / 2;
        if (in != 1920) {
            c.style = n > 2 ? Panel::Slim : Panel::Classic;
            c.leftX = 960 - in / 2 + 16;
            c.rightX = 960 + in / 2 - 16 - c.sideW;
        }
        c.perRow = n > 8 ? 3 : n > 2 ? 2 : 1;
        c.panelW = (c.sideW - 10 * (c.perRow - 1)) / c.perRow;
        c.panelH = n > 4 ? 371 : 752;
        if (n == 3) { // (three of one width, two left and one right: the cards move right by what the third leaves)
            const int w = (2 * c.sideW - c.gap) / 3, end = c.rightX + c.sideW;
            c.cardX += 2 * w + c.gap - c.sideW;
            c.panelW = w;
            c.sideW = 2 * w + c.gap;
            c.rightX = end - w - (c.sideW - w) / 2;
        }
        return c;
    }
    if (s.kind == Kind::Narrow) {
        const int in = s.width - 36, x = 960 - in / 2;
        c.columns = miis ? 13 : 12;
        c.miiTiles = miis;
        c.cardW = 100;
        c.cardH = 108;
        c.pitchX = (in - c.cardW) / (c.columns - 1);
        c.pitchY = 116;
        c.cardX = x + (in - (c.columns - 1) * c.pitchX - c.cardW) / 2;
        c.cardY = 150;
        c.below = true;
        c.gap = 10;
        // (Two rows of up to 6; 6 or fewer players one row of tall ones.)
        const int rows = n > 6 ? 2 : 1;
        c.perRow = rows == 2 ? (n + 1) / 2 : n;
        c.panelH = rows == 2 ? 250 : 510;
        c.panelW = std::min((in - 10 * (c.perRow - 1)) / c.perRow, n <= kGaragePlayers ? 700 : 420);
        c.top = 392;
        c.leftX = x;
        c.sideW = in;
        c.style = rows == 2 ? Panel::Short : Panel::Tall;
        return c;
    }
    c.cardW = 132;
    c.cardH = 142;
    c.pitchX = 140;
    c.pitchY = 150;
    c.cardX = 960 - (5 * c.pitchX + c.cardW) / 2;
    c.cardY = 156;
    c.outfitH = 132;
    const int gridW = 5 * c.pitchX + c.cardW, reach = Reach(s, n);
    const int between = std::min(40, (reach - gridW) / 30);
    c.top = 148;
    c.sideW = (reach - gridW - 2 * between) / 2;
    c.leftX = 960 - reach / 2;
    c.rightX = 960 + reach / 2 - c.sideW;
    c.style = Panel::Tall;
    if (s.kind == Kind::Ultra && n > 8) {
        c.style = Panel::Lying;
        c.perRow = 2;
        c.panelH = 244;
    } else {
        c.perRow = n > 8 ? 3 : n > 2 ? 2 : 1;
        c.panelH = n > 4 ? 372 : 754;
    }
    c.panelW = (c.sideW - c.gap * (c.perRow - 1)) / c.perRow;
    if (n <= 2 && c.panelW > 640) { // (beside the cards, not out at the sides)
        c.sideW = c.panelW = 640;
        c.leftX = c.cardX - between - 640;
        c.rightX = c.cardX + gridW + between;
    }
    return c;
}

// The card's place: 0-23 the characters, 24-25 the Mii outfits.
constexpr Rect CardRect(const Chars& c, uint32_t card) {
    int col = static_cast<int>(card) % c.columns, row = static_cast<int>(card) / c.columns;
    if (c.miiTiles) { // (two rows of 12 characters, an outfit at each one's end)
        row = card >= 24 ? static_cast<int>(card) - 24 : static_cast<int>(card) / 12;
        col = card >= 24 ? 12 : static_cast<int>(card) % 12;
    } else if (card >= 24) {
        return {c.cardX + static_cast<int>(card - 24) * 3 * c.pitchX, c.cardY + 4 * c.pitchY, 2 * c.pitchX + c.cardW, c.outfitH};
    }
    return {c.cardX + col * c.pitchX, c.cardY + row * c.pitchY, c.cardW, c.cardH};
}

// Player `index` (of `players` shown, in port order).
constexpr Rect PanelRect(const Chars& c, int players, int index) {
    const int half = (players + 1) / 2;
    int within = index, onSide = players, x0 = c.leftX;
    if (!c.below) {
        const bool right = index >= half;
        within = right ? index - half : index;
        onSide = right ? players - half : half;
        x0 = right ? c.rightX : c.leftX;
    }
    const int line = within / c.perRow, inLine = std::min(c.perRow, onSide - line * c.perRow);
    int x = x0 + (c.sideW - (inLine * c.panelW + (inLine - 1) * c.gap)) / 2;
    // (A side narrower than its room stands by the cards, not in the middle of the gap.)
    return {x + (within % c.perRow) * (c.panelW + c.gap), c.top + line * (c.panelH + c.gap), c.panelW, c.panelH};
}

// Two TVs (16:9, 16:10 and 21:9): TV 1's players at the left and TV 2's at the right on both, as on Screen Settings, each
// side's panels sized by its own number. With as many on each TV, in port order, that is CharsFor and PanelRect's page. A TV
// with more than a side holds (7 or more) has its players on both sides, as on one TV, and the other's few in a row under the
// cards, which move up for it.
constexpr int kSideMost = 6, kSmallPanelH = 371; // (a panel lower than that: the driver and the name alone)
struct TvChars {
    Chars c;                     // the cards, and this TV's panels (their style)
    std::array<Rect, 12> own{};  // in port order
    std::array<Rect, 12> other{}; // the other TV's
    bool ownGarage = false, otherGarage = false;
};
constexpr bool TvCharsFit(const Shape& s) { return s.kind == Kind::Normal || s.kind == Kind::Wide; }
constexpr void FillSide(std::array<Rect, 12>& out, int x, int w, int top, int high, int gap, int n) {
    const int perRow = n > 4 ? 3 : n > 1 ? 2 : 1, rows = n <= 2 ? 1 : (std::max(n, 4) + perRow - 1) / perRow;
    const int pw = (w - gap * (perRow - 1)) / perRow, ph = (high - gap * (rows - 1)) / rows;
    for (int i = 0; i < n; ++i) {
        const int line = i / perRow, inLine = std::min(perRow, n - line * perRow);
        out[static_cast<size_t>(i)] = {x + (w - inLine * pw - (inLine - 1) * gap) / 2 + i % perRow * (pw + gap), top + line * (ph + gap), pw, ph};
    }
}
constexpr TvChars TvCharsFor(const Shape& s, int own, int others, bool right, bool miis) {
    TvChars t;
    if (own > kSideMost) {
        t.c = CharsFor(s, own, miis);
        for (int i = 0; i < own; ++i) t.own[static_cast<size_t>(i)] = PanelRect(t.c, own, i);
        const Chars normal{}; // (16:9's cards at every shape: the row needs the height)
        t.c.cardX = normal.cardX;
        t.c.cardY = t.c.top;
        t.c.cardW = normal.cardW;
        t.c.cardH = normal.cardH;
        t.c.pitchX = normal.pitchX;
        t.c.pitchY = normal.pitchY;
        t.c.outfitH = normal.outfitH;
        const int wide = 5 * normal.pitchX + normal.cardW, y = t.c.cardY + 4 * normal.pitchY + normal.outfitH + 10;
        const int h = t.c.top + 2 * t.c.panelH + t.c.gap - y, w = std::min(150, (wide - 10 * (others - 1)) / std::max(others, 1));
        const int x = normal.cardX + (wide - others * w - (others - 1) * 10) / 2;
        for (int i = 0; i < others; ++i) t.other[static_cast<size_t>(i)] = {x + i * (w + 10), y, w, h};
        return t;
    }
    t.c = CharsFor(s, 12, miis); // (both sides at their full width)
    const int high = 2 * t.c.panelH + t.c.gap;
    FillSide(t.own, right ? t.c.rightX : t.c.leftX, t.c.sideW, t.c.top, high, t.c.gap, own);
    FillSide(t.other, right ? t.c.leftX : t.c.rightX, t.c.sideW, t.c.top, high, t.c.gap, others);
    t.c.panelW = t.own[0].w;
    t.c.panelH = t.own[0].h;
    if (s.kind == Kind::Normal && own <= 2) t.c.style = Panel::Classic;
    t.ownGarage = own <= 2;
    t.otherGarage = others <= 2;
    return t;
}

// A panel with the garage (2 to 4 players): the model over the names, the 12 vehicles, the seven stats, the drift buttons;
// a low, wide panel (4:3 with two players) has the names under the model at the left and the rest at the right. In the
// panel's own dp.
// The stats are the game's own (common_w099_machine_ability: a slanted word on a grey plate, a line in its groove) arranged
// for these panels (the user's pick, doc 119 section 4a): the word stands down on its plate, the plate as wide as its
// column, the line thick. One column of seven; a low panel's two columns read across, as the game's two-player page's do.
constexpr int kGarageSlots = 12, kGarageBars = 7;
constexpr float kStatCap = 28.3f; // a capital's height on the game's one-player page at 1080 lines: Garage::statSize 1
struct StatRow { // a stat's pieces, from its row's top left
    int cap = 0, plateY = 0, plateH = 0, shadow = 0, inset = 0, grooveY = 0, grooveH = 0, height = 0;
};
constexpr StatRow StatRowFor(float size) {
    const auto round = [](float v) { return static_cast<int>(v + 0.5f); };
    StatRow r;
    const float cap = kStatCap * size;
    r.cap = round(cap);
    r.plateH = round(cap * 0.93f);
    const int over = round(cap * 0.15f); // (the word's feet on the plate)
    r.plateY = r.cap - over;
    r.shadow = std::max(2, round(static_cast<float>(r.plateH) * 0.13f));
    r.inset = round(static_cast<float>(r.plateH) * 0.42f);
    r.grooveY = std::max(over + 1, round(static_cast<float>(r.plateH) * 0.24f));
    r.grooveH = round(static_cast<float>(r.plateH) * 0.52f);
    r.height = r.plateY + r.plateH + r.shadow;
    return r;
}
struct Garage {
    Rect model, name, vehicle;  // the model's area; the character's name; the vehicle's
    Rect grid, bars, drift;
    int columns = 6, cellH = 60; // the vehicles
    int statColumns = 1, statPitch = 43;
    float statSize = 0.78f;      // the words, of the game's
    int gap = 6;
    float nameText = 64, vehicleText = 42;
};
constexpr Garage GarageFor(int W, int H) {
    Garage g;
    const bool low = H < 600, lying = low && W >= 600, beside = !low && W >= 480;
    const int pad = W > 400 ? 12 : 8, driftH = low ? 38 : 42;
    const int x = lying ? W / 2 : pad, w = W - pad - x;
    g.columns = lying ? 4 : low || W >= 350 ? 6 : 4;
    g.cellH = lying ? 50 : low ? 40 : W >= 480 ? 60 : W >= 350 ? 44 : 36;
    g.gap = low || W < 480 ? 4 : 6;
    const int nameH = low && !lying ? 38 : W >= 340 ? 52 : 44, vehicleH = low && !lying ? 30 : W >= 340 ? 36 : 32;
    g.nameText = low && !lying ? 40.0f : W >= 340 ? 58.0f : 48.0f;
    g.vehicleText = low && !lying ? 30.0f : W >= 340 ? 38.0f : 33.0f;
    const int rows = kGarageSlots / g.columns, gridH = rows * (g.cellH + g.gap) - g.gap;
    g.drift = {x, H - pad - driftH, w, driftH};
    g.statColumns = low && !lying ? 2 : 1;
    g.statSize = beside ? 0.92f : lying ? 0.62f : low ? 0.52f : 0.78f;
    g.statPitch = beside ? 56 : lying ? 34 : low ? 30 : 43;
    const int lines = (kGarageBars + g.statColumns - 1) / g.statColumns;
    const int barsH = (lines - 1) * g.statPitch + StatRowFor(g.statSize).height, barsW = beside ? 246 : w;
    if (beside) {
        g.grid = {x, g.drift.y - 8 - gridH, w, gridH};
        g.bars = {x + 4, 54, barsW, barsH};
    } else {
        g.bars = {x, g.drift.y - 7 - barsH, barsW, barsH};
        g.grid = {x, g.bars.y - 7 - gridH, w, gridH};
    }
    const int foot = lying ? H - pad : g.grid.y - 8, nx = pad, nw = lying ? x - 2 * pad : w;
    g.vehicle = {nx, foot - vehicleH, nw, vehicleH};
    g.name = {nx, g.vehicle.y - 2 - nameH, nw, nameH};
    // (Under the player's tag and name tag; in a tall narrow panel beside the tag, where only the tallest heads reach.)
    const int modelY = low || beside ? 44 : 18;
    g.model = {nx, modelY, nw, g.name.y - 6 - modelY};
    if (beside) {
        g.model.x = g.bars.Right() + 4;
        g.model.w = W - pad - g.model.x;
        g.model.h -= 22;
    }
    return g;
}
// Vehicle `slot`'s cell: 0-5 the karts, 6-11 the bikes, read in rows. With only the standard kart and bike allowed
// (battle), those two share the whole place.
constexpr Rect GarageCell(const Garage& g, int slot, bool two = false) {
    const int columns = two ? 2 : g.columns, at = two ? slot / 6 : slot;
    const int c = at % columns, left = (g.grid.w + g.gap) * c / columns, right = (g.grid.w + g.gap) * (c + 1) / columns;
    return {g.grid.x + left, g.grid.y + (two ? 0 : at / columns * (g.cellH + g.gap)), right - left - g.gap, two ? g.grid.h : g.cellH};
}
// Stat `i`'s row: its word and the plate it stands on.
constexpr Rect GarageBar(const Garage& g, int i) {
    const int w = (g.bars.w - (g.statColumns - 1) * 10) / g.statColumns;
    return {g.bars.x + i % g.statColumns * (w + 10), g.bars.y + i / g.statColumns * g.statPitch, w, StatRowFor(g.statSize).height};
}
// The stick on the vehicle step: across a row round to its other end, up and down a column round.
constexpr int GarageMove(int columns, int slot, int across, int down) {
    const int rows = kGarageSlots / columns;
    const int c = (slot % columns + across + columns) % columns, r = (slot / columns + down + rows) % rows;
    return r * columns + c;
}

// ---- Courses and Arenas ---------------------------------------------------------------------------------------------

struct Courses {
    bool rows = false;       // 4:3: a cup a row, its four courses across
    bool under = false;      // the names under the pictures
    bool ownPanels = false;  // 32:9: each player's vote in their own panel; no preview until the winner's
    // (A cup's courses closer to each other than to the next cup's.)
    int gridX = 39, gridY = 195, tileW = 218, tileH = 86, stepX = 232, stepY = 96, nameH = 0;
    int cupY = 99;
    Rect preview{38, 604, 400, 150};
    int previewNameY = 760;
    bool previewShown = true;
    int voteX = 458, voteY = 604, voteW = 690, voteH = 38, voteStepX = 724, voteStepY = 40, voteColumns = 2;
    Rect winner{};           // where the drawn course's picture goes big (ownPanels)
    // The own panels: half the players each side, as on Characters & Vehicles.
    int ownW = 0, ownH = 0, ownPerRow = 1, ownLeft = 0, ownRight = 0, ownTop = 148, ownGap = 10;
    int factsRight = 1860;
};

constexpr void VotesBelow(Courses& c, const Shape& s, int y, int players) { // (4:3: three columns, up to four rows)
    const int in = s.width - 36;
    c.voteX = 960 - in / 2;
    c.voteStepX = (in + 8) / 3;
    c.voteW = c.voteStepX - 8;
    c.voteY = y;
    c.voteColumns = 3;
    c.voteStepY = std::min(188 / std::max((players + 2) / 3, 1), 64);
    c.voteH = c.voteStepY - 5;
}
// 16:9 and 16:10: two columns beside the preview, the plates as tall as the players leave room for.
constexpr void VotesBeside(Courses& c, int room, int columns, int players) {
    c.voteColumns = columns;
    c.voteStepY = std::min(room / std::max((players + columns - 1) / columns, 1), 72);
    c.voteH = c.voteStepY - (c.voteStepY >= 48 ? 6 : 2);
}
constexpr void OwnPanels(Courses& c, int players, int inner, int reach) {
    const int half = (std::max(players, 1) + 1) / 2, side = (reach - inner) / 2 - 30;
    c.ownPanels = true;
    c.ownPerRow = half > 3 ? 2 : 1;
    const int lines = (half + c.ownPerRow - 1) / c.ownPerRow;
    c.ownH = lines >= 3 ? 244 : lines == 2 ? 372 : 440;
    c.ownTop = lines == 1 ? 148 + (754 - 440) / 2 : 148;
    c.ownW = std::min((side - c.ownGap * (c.ownPerRow - 1)) / c.ownPerRow, 400);
    const int used = c.ownW * c.ownPerRow + c.ownGap * (c.ownPerRow - 1);
    c.ownLeft = 960 - inner / 2 - 30 - used;
    c.ownRight = 960 + inner / 2 + 30;
    c.previewShown = false;
}

constexpr Courses CoursesFor(const Shape& s, int players) {
    Courses c;
    if (s.kind == Kind::Normal) {
        const int in = std::min(s.width, 1920);
        VotesBeside(c, 240, 2, players);
        if (in == 1920) return c;
        const int l = 960 - in / 2 + 16, room = in - 32;
        c.gridX = l;
        c.stepX = (room + 14) / 8;
        c.tileW = c.stepX - 14;
        c.preview = {l, 604, 380, 143};
        c.voteX = l + 396;
        c.voteStepX = (room - 396 + 16) / 2;
        c.voteW = c.voteStepX - 16;
        c.factsRight = 960 + in / 2 - 40;
        return c;
    }
    if (s.kind == Kind::Narrow) {
        const int in = s.width - 36, l = 960 - in / 2;
        c.rows = true;
        c.gridX = l + 184; // (the cup's icon and name before its row)
        c.stepX = (in - 184 + 6) / 4;
        c.tileW = c.stepX - 6;
        c.gridY = 151;
        c.tileH = 60;
        c.stepY = 70;
        c.cupY = c.gridY;
        c.previewShown = false;
        VotesBelow(c, s, 718, players);
        c.winner = {960 - 600, 250, 1200, 432};
        c.factsRight = l + in - 6;
        return c;
    }
    const int reach = Reach(s, players);
    c.under = true;
    c.nameH = 64;
    c.gridY = 204;
    c.tileH = 164;
    c.stepY = 174;
    c.cupY = 148;
    if (s.kind == Kind::Ultra) {
        c.stepX = 230;
        c.tileW = 222;
        const int inner = 7 * c.stepX + c.tileW;
        c.gridX = 960 - inner / 2;
        OwnPanels(c, players, inner, reach);
        c.winner = {360, 300, 1200, 432};
        c.factsRight = 960 + reach / 2 - 22;
        return c;
    }
    const int l = 960 - reach / 2, votes = reach * 252 / 1000;
    c.gridX = l;
    c.stepX = (reach - votes - 36 + 8) / 8;
    c.tileW = c.stepX - 8;
    c.voteX = l + reach - votes;
    c.voteW = votes;
    c.preview = {c.voteX, 148, votes, votes * 144 / 400};
    c.previewNameY = c.preview.Bottom() - 62; // (on the picture)
    c.voteY = c.preview.Bottom() + 10;
    c.voteColumns = 1;
    c.voteStepX = 0;
    c.voteStepY = std::min(64, (904 - c.voteY) / std::max(players, 1));
    c.voteH = c.voteStepY - 4;
    c.factsRight = l + reach - 22;
    return c;
}

// Course `row` (0-3) of the cup in `column` (0-7, the page's order).
constexpr Rect TileRect(const Courses& c, int column, int row) {
    if (c.rows) return {c.gridX + row * c.stepX, c.gridY + column * c.stepY, c.tileW, c.tileH};
    return {c.gridX + column * c.stepX, c.gridY + row * c.stepY, c.tileW, c.tileH};
}
constexpr Rect VoteRect(const Courses& c, int k) { // (left and right in turn, as the game's twelve)
    return {c.voteX + k % c.voteColumns * c.voteStepX, c.voteY + k / c.voteColumns * c.voteStepY, c.voteW, c.voteH};
}
constexpr Rect OwnRect(const Courses& c, int players, int index) {
    const int half = (players + 1) / 2;
    const bool right = index >= half;
    const int k = right ? index - half : index;
    return {(right ? c.ownRight : c.ownLeft) + k % c.ownPerRow * (c.ownW + c.ownGap), c.ownTop + k / c.ownPerRow * (c.ownH + c.ownGap), c.ownW,
            c.ownH};
}

// 2 to 4 players (doc 119): a card each where the vote list and its one preview are, with their own preview. (32:9 has its
// own panels at every count.)
constexpr int kVoteCards = 4;
constexpr bool VoteCardsFor(const Courses& c, int players) { return players >= 1 && players <= kVoteCards && !c.ownPanels; }
constexpr Rect VoteCardRect(const Shape& s, const Courses& c, bool battle, int players, int k) {
    const bool down = s.kind == Kind::Wide || (battle && s.kind == Kind::Normal);
    const Rect area = s.kind == Kind::Narrow ? Rect{c.voteX, c.voteY, 3 * c.voteStepX - 8, 904 - c.voteY}
                      : s.kind == Kind::Wide ? Rect{c.voteX, 148, c.voteW, 756}
                      : battle               ? Rect{c.voteX, 136, c.voteW, 760}
                                             : Rect{c.gridX, 604, 7 * c.stepX + c.tileW, 292};
    constexpr int kGap = 12;
    if (down) {
        const int h = (area.h - kGap * (players - 1)) / players;
        return {area.x, area.y + k * (h + kGap), area.w, h};
    }
    const int w = (area.w - kGap * (players - 1)) / players;
    return {area.x + k * (w + kGap), area.y, w, area.h};
}
// What is in a card: beside each other when it is wide (the preview left), else the preview between the player and the course.
struct VoteCard {
    bool beside = false;
    Rect picture{}, face{}, tag{}, who{}, voted{}, name{};
};
constexpr VoteCard VoteCardFor(int w, int h) { // (inside the card's 2 dp border)
    VoteCard v;
    v.beside = w >= 3 * h && w >= 600;
    const auto shaped = [](int most, int tall) { // (400 x 150: today's preview)
        const int pw = std::min(most, tall * 400 / 150);
        return Rect{0, 0, pw, pw * 150 / 400};
    };
    if (v.beside) {
        v.picture = shaped(std::min(400, w * 44 / 100), h - 24);
        v.picture.x = 20;
        v.picture.y = (h - v.picture.h) / 2;
        const int x = v.picture.Right() + 28, line = std::min(62, (h - 12) / 3), mid = h / 2;
        const int face = std::min(64, line);
        v.face = {x, mid - line - face / 2, face, face};
        v.tag = {x + face + 10, mid - line - 17, 78, 34};
        v.who = {v.tag.Right() + 14, mid - line - 28, w - v.tag.Right() - 26, 56};
        v.name = {x, mid - 28, w - x - 12, 56};
        v.voted = {x, mid + line * 3 / 4 - 22, w - x - 12, 44};
        return v;
    }
    const int head = h >= 240 ? 56 : 42, foot = h >= 240 ? 64 : 46;
    v.picture = shaped(std::min(400, w - 24), h - head - foot - 4);
    v.picture.x = (w - v.picture.w) / 2;
    v.picture.y = head + (h - head - foot - v.picture.h) / 2;
    const int face = head - 10;
    v.face = {14, (head - face) / 2, face, face};
    v.tag = {v.face.Right() + 8, (head - 34) / 2, 78, 34};
    const int said = w < 400 ? 82 : 96;
    v.voted = {w - 12 - said, 0, said, head};
    v.who = {v.tag.Right() + 10, 0, v.voted.x - v.tag.Right() - 16, head};
    v.name = {10, h - foot, w - 20, foot};
    return v;
}

// The arenas: the battle cups as two columns of five.
struct Arenas {
    int x = 152, y = 236, stepX = 600, stepY = 132, w = 584, h = 124;
    int cupY = 140, cupSize = 84;
};
constexpr Arenas ArenasFor(const Shape& s, int players, Courses& c) {
    Arenas a;
    if (s.kind == Kind::Normal) {
        const int in = std::min(s.width, 1920), r = 960 + in / 2;
        c.voteW = in == 1920 ? 480 : 440;
        c.voteX = in == 1920 ? 1380 : r - 20 - c.voteW;
        c.voteY = 380;
        VotesBeside(c, 480, 1, players);
        c.voteStepX = 0;
        c.preview = {c.voteX, 136, c.voteW, in == 1920 ? 173 : 158};
        c.previewNameY = in == 1920 ? 314 : 300;
        if (in != 1920) {
            a.x = 960 - in / 2 + 20;
            a.stepX = (c.voteX - 24 - a.x) / 2;
            a.w = a.stepX - 16;
        }
        return a;
    }
    if (s.kind == Kind::Narrow) {
        const int in = s.width - 36;
        c = CoursesFor(s, players);
        a.x = 960 - in / 2;
        a.stepX = (in + 16) / 2;
        a.w = a.stepX - 16;
        a.cupY = 142;
        a.cupSize = 62;
        a.y = 212;
        a.stepY = 98;
        a.h = 90;
        return a;
    }
    c = CoursesFor(s, players);
    a.h = 132;
    a.stepY = 140;
    a.y = 208;
    a.cupY = 144;
    a.cupSize = 58;
    const int l = s.kind == Kind::Ultra ? c.gridX : 960 - Reach(s, players) / 2, r = s.kind == Kind::Ultra ? c.gridX + 1832 : c.voteX - 36;
    a.x = l;
    a.stepX = (r - l + 16) / 2;
    a.w = a.stepX - 16;
    return a;
}
// ---- Rules, Teams and Screens ---------------------------------------------------------------------------------------

// The rows (the same at every shape): 8 of them down to OK (the cup twist's row, doc 115, made them a little closer).
constexpr int kRowY = 150, kRowPitch = 78, kRowH = 66, kRowGrownH = 82, kOkH = 104;
constexpr int RowTop(int slot) { return kRowY + slot * kRowPitch; }
constexpr int OkTop(int rows) { return RowTop(rows) + 6; }
// The rows a mode uses, packed from the top: battle has no Class, Items or Cup twist (the user, Dec 23, 2026).
constexpr int kRuleRows = 8, kRuleClass = 1, kRuleTwist = 6;
constexpr bool RuleRowShown(int row, bool battle) { return !battle || (row != kRuleClass && row != kRuleTwist); }
constexpr int RuleRowsShown(bool battle) {
    int n = 0;
    for (int r = 0; r < kRuleRows; ++r) n += RuleRowShown(r, battle) ? 1 : 0;
    return n;
}
struct Rules {
    int labelX = 95, labelW = 435, lineW = 1300; // the label's plate, its underline running on past it
    int optX = 538, optW = 275, pitch = 332;     // the options
    int grow = 38;                               // how far the focused pick grows each side
    int racesX = 965, racesW = 415, arrowL = 647, arrowR = 1600;
    int okX = 442, okW = 1036;
    int reach = 1860;
};
constexpr Rules RulesFor(const Shape& s) {
    Rules r;
    if (s.exact) return r;
    if (s.kind == Kind::Narrow || s.width < 1890) { // (in from the sides, the options closer)
        const int in = std::min(s.width, 1890) - 36, l = 960 - in / 2, labelW = 320 + (in - 1404) / 6;
        r.labelX = l;
        r.labelW = labelW;
        r.optX = l + labelW + 8;
        const int room = in - labelW - 8, gap = 18 + (in - 1404) / 12;
        r.optW = (room - 3 * gap) / 4;
        r.pitch = r.optW + gap;
        r.grow = gap - 6;
        r.reach = in;
        const int middle = r.optX + room / 2;
        r.racesX = middle - r.racesW / 2;
        r.arrowL = r.optX + room / 14;
        r.arrowR = r.optX + room - room / 14 - 90;
        r.lineW = room + 8;
        return r;
    }
    if (s.kind == Kind::Normal) return r;
    r.labelX = -120;
    r.labelW = 540;
    r.optX = 430;
    r.optW = 350;
    r.pitch = 412;
    r.lineW = 1620;
    r.racesX = 1016;
    r.arrowL = 600;
    r.arrowR = 1757;
    r.reach = 2160;
    return r;
}

struct Panels {
    int left = 70, right = 1000, w = 850;     // the two panels (178 to 662 dp down)
    int head = 195, headW = 460, flag = 96;   // the head's plate and flag, from the panel's left
    int leftKey = 24, leftKeyAlone = 120, rightKey = 665; // L (beside the flag, or without one), R
    int random = 330, ok = 1055;              // the two buttons (540 wide)
    int reach = 1860;
};
constexpr Panels PanelsFor(const Shape& s) {
    Panels p;
    if (s.exact) return p;
    if (s.kind == Kind::Narrow || s.width < 1890) {
        const int in = std::min(s.width, 1890) - 36;
        p.w = (in - 16) / 2;
        p.left = 960 - in / 2;
        p.right = 968;
        p.head = 166;
        p.headW = 444;
        p.flag = 82;
        p.leftKey = 12;
        p.leftKeyAlone = 92;
        p.rightKey = 620;
        p.random = 410;
        p.ok = 970;
        p.reach = in;
        return p;
    }
    if (s.kind == Kind::Normal) return p;
    p.w = 1040;
    p.left = -120;
    p.reach = 2160;
    p.head = 290;
    p.flag = 191;
    p.leftKey = 119;
    p.leftKeyAlone = 215;
    p.rightKey = 760;
    return p;
}
// A panel's boxes: how many across, their size (196, 160 or 124 dp) and the gaps.
struct Boxes {
    int columns, size, gapX, gapY;
};
constexpr Boxes BoxesFor(const Panels& p, int n) {
    if (p.w > 1000) { // (wide: two rows whatever the number)
        const int columns = n > 10 ? 6 : n > 8 ? 5 : n > 6 ? 4 : 3, size = n > 10 ? 160 : 196;
        return {columns, size, columns > 4 ? 8 : 60, 22};
    }
    const int columns = n > 6 ? 4 : 3, size = n > 8 ? 124 : n > 6 ? 160 : 196;
    return {columns, size, std::min(columns == 3 ? 60 : 30, (p.w - 24 - columns * size) / (columns - 1)), n > 8 ? 14 : 22};
}

// Box `i` of a panel's `n`: the rows in the middle of the panel, a short one in the middle of its row.
constexpr int kPanelMiddle = 436;
constexpr Rect PanelBox(const Panels& p, const Boxes& b, int panelX, int n, int i) {
    const int rows = (std::max(n, 1) + b.columns - 1) / b.columns, row = i / b.columns, inRow = std::min(b.columns, n - row * b.columns);
    return {panelX + (p.w - inRow * b.size - (inRow - 1) * b.gapX) / 2 + i % b.columns * (b.size + b.gapX),
            kPanelMiddle - (rows * b.size + (rows - 1) * b.gapY) / 2 + row * (b.size + b.gapY), b.size, b.size};
}

// Screens: a panel is that TV, in the cells its race has (two_tv_layout.h: its players in order; a free cell is a camera's),
// each player's box in the middle of theirs.
struct ScreenCells {
    int columns = 1, rows = 1, size = 196; // (the box: 196, 160 or 124 dp)
    Rect first{};                          // the first cell; the next ones w + kCellGap on
};
constexpr int kCellGap = 8;
constexpr ScreenCells ScreenCellsFor(const Shape& s, const Panels& p, int panelX, int n) {
    ScreenCells c;
    const uint32_t players = static_cast<uint32_t>(std::max(n, 1));
    c.columns = static_cast<int>(two_tv::Columns(players));
    c.rows = static_cast<int>(two_tv::Rows(players));
    if (n == 2 && s.width * 10 >= 1080 * 21) c.columns = 2, c.rows = 1; // (side by side: screens.part.h TwoPlayerVertical)
    const int x = panelX + 14, y = 222, w = p.w - 28, h = 428;
    c.first = {x, y, (w - (c.columns - 1) * kCellGap) / c.columns, (h - (c.rows - 1) * kCellGap) / c.rows};
    const int room = std::min(c.first.w, c.first.h) - 8;
    c.size = room >= 196 ? 196 : room >= 160 ? 160 : 124;
    return c;
}
constexpr Rect ScreenCell(const ScreenCells& c, int i) {
    return {c.first.x + i % c.columns * (c.first.w + kCellGap), c.first.y + i / c.columns * (c.first.h + kCellGap), c.first.w, c.first.h};
}

constexpr Rect ArenaTile(const Arenas& a, int i) { return {a.x + i / 5 * a.stepX, a.y + i % 5 * a.stepY, a.w, a.h}; }

// ---- The cup's pages (doc 115): the twist, the standings, Cup is over ------------------------------------------------

constexpr int kCupTop = 148, kCupBottom = 892, kCupRowsMost = 16;
struct CupPage {
    int x = 60, w = 1800;                     // the page's own width
    int cardW = 344, cardPitch = 364;         // the five twists (y 170 to 420), and the plate under them (460 to 880)
    int tableW = 1190, sideX = 1290, sideW = 570; // Cup is over: the table, and tonight's plate and buttons beside it
    constexpr int At(int x16) const { return x16 * w / 1800; } // (a place across the standings' rows)
};
constexpr CupPage CupFor(const Shape& s) {
    CupPage c;
    if (s.exact) return c;
    c.w = s.kind == Kind::Narrow ? s.width - 36 : s.kind == Kind::Normal ? std::min(s.width, 1920) - 60 : 2100;
    if (s.kind == Kind::Normal && c.w > 1800) c.w = 1800;
    c.x = 960 - c.w / 2;
    c.cardPitch = (c.w + 20) / 5;
    c.cardW = c.cardPitch - 20;
    c.sideW = std::max(c.w * 570 / 1800, 450);
    c.sideX = c.x + c.w - c.sideW;
    c.tableW = c.w - c.sideW - (s.kind == Kind::Narrow ? 24 : 40);
    return c;
}
// The table between races, for 5 to 12 (the user, Dec 24: as the cards): past the name the coin with its number close beside it,
// a clear gap, the race's points with its coins, then the cup's total. `h`: the rows' height, one for all.
struct TableColumns {
    int coin, icon, number, numberW; // left edges; the number up to two digits (a team's)
    int points, pointsW, total;      // right edges; the points up to three digits
    bool gains = true;               // the race's points are shown
    int change = 0, vr = 0, unit = 0, gap = 0; // with VR: its change and its number (right edges), "VR" and how far behind (left)
};
// With names in the race their VR has its own group between the total and how far behind (the user, Dec 28). A narrow page (4:3)
// has no room for the race's points beside it: the game's results page has just shown them.
constexpr int kVrW = 112, kVrChangeW = 100, kVrUnitW = 44;
constexpr TableColumns TableColumnsFor(const CupPage& c, int h, bool vr = false) {
    TableColumns t{};
    if (vr) {
        t.gains = c.w >= 1700;
        const auto at = [&](int wide, int narrow) { return t.gains ? wide * c.w / 1800 : narrow * c.w / 1404; };
        t.coin = at(744, 588);
        t.icon = h * 46 / 56;
        t.number = t.coin + t.icon + 5;
        t.numberW = 54 * h / 56;
        t.points = at(1014, 0);
        t.pointsW = 100 * h / 56;
        t.total = at(1156, 832);
        t.change = at(1362, 1006);
        t.vr = at(1488, 1126);
        t.unit = t.vr + 7;
        t.gap = t.unit + kVrUnitW + 12;
        return t;
    }
    t.gap = c.At(1310) + 90;
    t.coin = c.At(800) + 8;
    t.icon = h * 46 / 56;
    t.number = t.coin + t.icon + 5;
    t.numberW = 54 * h / 56;
    t.points = c.At(1100);
    t.pointsW = 100 * h / 56;
    t.total = c.At(1310);
    return t;
}
// The table's rows: 62 apart for 12, closer for more (teams have a row each; someone who left keeps theirs).
struct CupRows {
    int pitch, h;
};
// Sudden death: a card a player (2 to 12), one row for up to 6, else two; the words' plate under them.
struct SuddenCards {
    int across, w, h, step, model; // (step: from one card, or row, to the next, past its size: 20; model: its square picture)
    int plate = 776, plateH = 116;
};
constexpr int kSuddenStrip = 84;   // the name's, along the card's foot
constexpr int kSuddenIcon = 112;   // (without a model: the 64 px icon, near its own size)
constexpr int kWinnerHigh = 178;   // the night's winner on the side plate, over the wheels
constexpr SuddenCards SuddenCardsFor(const CupPage& at, int players, int tall = 71) { // (tall: the tallest one's TallPercent)
    const int across = players > 6 ? (players + 1) / 2 : std::max(players, 1), rows = players > 6 ? 2 : 1;
    const int w = std::min(440, (at.w + 20) / across - 20), h = rows == 2 ? 294 : 440;
    // (A figure on its vehicle takes up to 74% of its picture's width, and `tall`% of its height over the wheels.)
    return {across, w, h, 20, std::min(w * 100 / 78, (h - kSuddenStrip - 14) * 100 / tall)};
}
constexpr Rect SuddenCard(const CupPage& at, const SuddenCards& c, int players, int i) {
    const int row = i / c.across, inRow = std::min(c.across, players - row * c.across), wide = inRow * (c.w + c.step) - c.step;
    const int top = players > 6 ? kCupTop : kCupTop + 80;
    return {at.x + (at.w - wide) / 2 + i % c.across * (c.w + c.step), top + row * (c.h + c.step), c.w, c.h};
}
// 2 to 4 players (doc 119): a card each in place of the table: the place and the tag, the model, the name, the cup's races
// (up to five; a longer cup's last ones), the total. A race's numbers (the user, Dec 24): the place, then the coin with its
// number close beside it, then the points at the edge, the largest: they are what adds up. A card with the width for it has
// each race on one line; else every race has two, the course's name alone on the upper one (a name never breaks).
constexpr int kCupCardRaces = 5;
// More of them than rows fit: all of them as squares in the rows' place, the first to the last, as large as fill it (the user, Dec 28).
constexpr int kCardSquares = 32;
struct Squares {
    int across = 1, w = 0, h = 0, gap = 6, x = 0, y = 0; // (x, y: how far in the first one is)
    float text = 0;
    bool number = false; // too small for "1st": "1"
};
constexpr Squares SquaresFor(int wide, int high, int count) {
    Squares best;
    if (count < 1) return best;
    int most = 0, empty = 0;
    for (int across = 1; across <= count; ++across) {
        const int down = (count + across - 1) / across, gap = across > 5 || down > 5 ? 4 : 6;
        const int w = (wide - (across - 1) * gap) / across, h = (high - (down - 1) * gap) / down, side = std::min(w * 43, h * 62) / 100; // (the letters' size)
        if (side < most || (side == most && across * down - count > empty)) continue; // (as large letters: the fullest last row, then more to a row)
        most = side;
        empty = across * down - count;
        best = {across, std::min(w, h * 17 / 10), std::min(h, w * 3 / 2), gap, 0, 0, 0.0f, false};
        best.x = (wide - across * best.w - (across - 1) * gap) / 2;
        best.y = (high - down * best.h - (down - 1) * gap) / 2;
    }
    best.number = best.w < 50;
    best.text = static_cast<float>(std::min(best.w * (best.number ? 70 : 43) / 100, best.h * 62 / 100));
    return best;
}
// Cup is over with cards: the plate beside them narrower than beside the table.
constexpr CupPage CardsPage(CupPage at, int players) {
    const int gap = at.sideX - at.x - at.tableW, side = std::min(at.sideW, players == 2 ? 500 : 450);
    at.sideX += at.sideW - side;
    at.sideW = side;
    at.tableW = at.sideX - gap - at.x;
    return at;
}
// Top to bottom: place, name and tag; the vehicle and the total; the races, a row for each of the cup's from its start (up to
// kCupCardRaces), so nothing moves as it goes on. A card with the width has the total beside the vehicle, else under it.
struct CupCards {
    int w = 0, h = kCupBottom - kCupTop, step = 20;
    int inset = 14;                // the texts' distance from the card's sides
    bool side = false;             // the total beside the vehicle
    bool two = false;              // each race on two lines: the course, then the numbers
    int nameLine = 0;              // (two) the upper one's height
    bool under = false;            // (not side) how far behind under the total, not beside it
    bool vrShort = false;          // the VR's change alone ("+130 VR")
    float placeText = 68, nameText = 53;
    int nameX = 14, nameY = 60, nameW = 0, nameH = 56; // beside the place, or a line of its own
    int kartX = 8, kartW = 0, kartY = 0, kartH = 0;    // the vehicle's area
    int totalX = 0, totalW = 0, totalY = 0, totalH = 0, numberW = 0, unitW = 0; // the number and its unit
    float totalText = 0, unitText = 0;
    int behindX = 0, behindY = 0, behindW = 0, behindH = 0; // how far behind
    float behindText = 45;
    int vrY = 0, vrH = 0;          // the VR's line (0: none)
    float vrText = 42;
    bool vrTwo = false;            // its change under it
    int rows = 1, rowY = 0, pitch = 52, rowH = 46;
    int courseW = 0;               // the course's room
    int place = 0, placeW = 76, points = 0, pointsW = 76; // the columns' right edges, and their boxes
    int coins = 0, coinW = 0;      // the coin's left edge (0: none), and the pair's width, up to two digits
    int squares = 0;               // that many in place of the rows (0: rows)
    int icon = 28;
    float courseText = 36, racePlaceText = 36, coinText = 31, pointsText = 40;
};
// `rows`: the cup's races (the night's cups); `digits`: the largest total's. `night`: a cup has one line, and the night's points and
// VR are small under them, the cups won alone over them.
constexpr CupCards CupCardsFor(int wide, int players, bool withCoins, bool withVr = false, int rows = 4, int digits = 2, bool night = false) {
    CupCards c;
    c.w = (wide - c.step * (players - 1)) / players;
    const int in = c.w - 4;
    const bool big = c.w >= 840, beside = c.w >= 600, tight = c.w < 400, tiny = c.w < 280;
    c.side = c.w >= 560;
    c.two = !big && !night;
    const int full = beside ? kCupCardRaces : kCupCardRaces - 1; // (two lines each: four fit under a narrow card's vehicle)
    c.rows = std::clamp(rows, 1, full);
    c.squares = rows > full ? std::min(rows, kCardSquares) : 0;
    c.vrShort = withVr && c.w < 300;
    c.inset = big ? 28 : beside ? 20 : tiny ? 10 : 14;
    const int right = in - c.inset;
    // The races' columns.
    c.points = right;
    if (big) {
        constexpr int gain = 98, apart = 26, before = 26, name = 114; // (the points' own width, then the gaps)
        c.icon = 46, c.courseText = 60, c.racePlaceText = 58, c.coinText = 52, c.pointsText = 66, c.placeW = 110, c.pointsW = 112;
        if (withCoins) {
            c.coinW = c.icon + 3 + 56;
            c.coins = right - gain - apart - c.coinW;
        }
        c.place = (withCoins ? c.coins : right - gain) - before;
        c.courseW = c.place - name - c.inset;
    } else { // (the place at the left, the coin in the middle of what is left, the points at the edge)
        c.icon = tiny ? 25 : 34, c.racePlaceText = tiny ? 38 : 45, c.coinText = tiny ? 36 : 42, c.pointsText = tiny ? 42 : 50;
        c.placeW = tiny ? 62 : 76, c.pointsW = tiny ? 68 : 86;
        c.courseText = tight ? 42 : 45;
        c.place = c.inset + c.placeW;
        c.courseW = right - c.inset;
        if (withCoins) {
            c.coinW = c.icon + 3 + (tiny ? 22 : 40);
            c.coins = (c.place + right - c.pointsW - c.coinW) / 2;
        }
    }
    if (night) { // (the cup, the place, its points)
        c.courseText = tiny ? 36.0f : tight ? 42.0f : 50.0f, c.racePlaceText = c.courseText, c.pointsText = tiny ? 38.0f : tight ? 44.0f : 54.0f;
        c.pointsW = tiny ? 52 : tight ? 74 : 100;
        c.placeW = tiny ? 58 : 80;
        c.place = right - c.pointsW - (tiny ? 2 : 10);
        c.courseW = c.place - c.placeW - 4 - c.inset;
    }
    // The top.
    if (tight) c.placeText = 60;
    if (beside) c.placeText = 76, c.nameText = 66, c.nameX = c.inset + 144, c.nameY = 10, c.nameH = 74;
    if (big) c.placeText = 92, c.nameText = 84, c.nameX = c.inset + 176, c.nameH = 90;
    c.nameW = (beside ? in - 132 : right) - c.nameX;
    const int head = big ? 102 : beside ? 88 : 116;
    // The heights: the vehicle's by its width, the rows as high as is left, then the vehicle has the rest.
    c.kartW = big ? in * 56 / 100 : c.side ? in * 52 / 100 : in - 16;
    const int want = c.kartW * kTallPercent / 78;
    const auto fits = [&](int width, int cap) { return std::min(cap, (width - 6) * 100 / (digits * 58)); };
    if (!c.side) { // (the total under the vehicle, and how far behind beside it with room for "28 behind")
        c.unitText = tight ? 42.0f : 45.0f;
        c.unitW = tight ? 66 : 86;
        c.totalText = static_cast<float>(fits(right - c.inset - c.unitW - 6, !night ? 84 : c.w >= 440 ? 124 : 100)); // (the night's cups: as large as the points between races)
        c.behindX = c.inset + digits * static_cast<int>(c.totalText) * 58 / 100 + 12 + c.unitW + 8;
        c.under = right - c.behindX < 176;
    }
    const int tail = !night ? 0 : c.side ? 60 : withVr ? 90 : 50; // (under the rows)
    const int foot = c.side ? 0 : night ? 82 : 82 + (c.under ? 40 : 0) + (withVr ? 42 : 0);
    const int room = c.h - 4 - head - foot - tail - 8;
    const int least = night ? 60 : big ? 60 : 74, most = big ? 86 : 96;
    c.pitch = std::clamp((room - want) / c.rows, least, most);
    c.rowH = c.pitch - 6;
    c.nameLine = c.two ? c.rowH / 2 : 0;
    c.rowY = c.h - 4 - 2 - tail - c.rows * c.pitch;
    c.kartY = head;
    const int taller = night && !c.side ? std::max(static_cast<int>(c.totalText) - 84, 0) : 0; // (from the vehicle's area, not the rows)
    c.kartH = c.rowY - foot - taller - 6 - head;
    // The total, how far behind, the VR.
    if (c.side) {
        c.totalX = c.kartX + c.kartW + 8;
        c.totalW = right - c.totalX;
        c.unitText = big ? 60.0f : 48.0f;
        c.unitW = big ? 98 : 80;
        c.behindText = big ? 60.0f : 48.0f;
        c.behindH = big ? 62 : 50;
        c.vrText = big ? 50.0f : 42.0f;
        c.vrTwo = withVr && c.totalW < 290;
        c.vrH = !withVr ? 0 : c.vrTwo ? 84 : 52;
        const int text = std::min({fits(c.totalW - c.unitW - 8, big ? 200 : 150), c.kartH * (night ? 62 : 48) / 100, c.kartH - (night ? 0 : c.behindH + c.vrH) - 6});
        c.totalText = static_cast<float>(text);
        c.totalH = text;
        c.totalY = head + (c.kartH - c.totalH - c.behindH - c.vrH) / 2;
        c.behindX = c.totalX, c.behindW = c.totalW, c.behindY = c.totalY + c.totalH;
        c.vrY = withVr ? c.behindY + c.behindH + 2 : 0;
    } else {
        const int from = c.rowY - foot - taller;
        c.totalX = c.inset, c.totalW = right - c.inset;
        c.totalY = from, c.totalH = 80 + taller;
        c.behindText = c.under ? 42.0f : 45.0f;
        if (c.under) c.behindX = c.inset;
        c.behindY = c.under ? from + 80 : from + 2;
        c.behindH = c.under ? 40 : 78;
        c.behindW = right - c.behindX;
        c.vrH = withVr ? 40 : 0;
        c.vrY = withVr ? from + (c.under ? 121 : 81) : 0;
    }
    if (night) {
        const int at = c.h - 4 - tail + 6, line = c.side ? 46 : 38;
        c.behindText = c.vrText = c.side ? 48.0f : tiny ? 36.0f : 42.0f;
        c.behindX = c.inset, c.behindY = at, c.behindH = line;
        c.behindW = c.side && withVr ? c.totalX - 8 - c.inset : right - c.inset;
        c.vrTwo = false;
        c.vrH = withVr ? line : 0;
        c.vrY = !withVr ? 0 : c.side ? at : at + line + 1;
        if (c.side) c.totalY = head + (c.kartH - c.totalH) / 2;
    }
    c.numberW = digits * static_cast<int>(c.totalText) * 58 / 100 + 6;
    return c;
}

constexpr CupRows CupRowsFor(int rows, int gap = 0) { // (gap: left free somewhere between them)
    const int pitch = std::min(62, (kCupBottom - kCupTop - gap) / std::max(rows, 1));
    return {pitch, pitch - 6};
}
// The end tables (a cup's, the night's): three heights by weight, the winners' most, then on the night's anyone else with a cup,
// then the rest; the lowest there are weigh 1 (everyone with a cup: one size, only the winner larger). They share the table's
// height, a weight-1 row at most today's 56. Where that would make one lower than kRowLeast (names 38 px at 1080 lines, a
// 16-row table with many cups), the differences shrink evenly for all; everyone won: all alike.
constexpr int kWinnerOut = 8, kCupOut = 4;           // (and wider: this far out on each side)
constexpr int kWinnerWeight = 125, kCupWeight = 112; // (%)
constexpr int kRowLeast = 38;
struct EndRows {
    int low, cup, win; // heights; each row 6 above the next
};
constexpr EndRows EndRowsFor(int winners, int cups, int rest, int gap) {
    const int rows = winners + cups + rest, room = kCupBottom - kCupTop - gap - 6 * rows;
    if (cups == 0 && rest == 0) winners = 0; // (nothing to stand out from)
    for (int spread = 100; spread > 0; spread -= 5) {
        const int win = 100 + (kWinnerWeight - 100) * spread / 100, cup = rest > 0 ? 100 + (kCupWeight - 100) * spread / 100 : 100;
        const int low = std::min(56, room * 100 / std::max(winners * win + cups * cup + rest * 100, 1));
        if (low >= kRowLeast && winners > 0) return {low, low * cup / 100, low * win / 100};
    }
    const int even = CupRowsFor(rows, gap).h;
    return {even, even, even};
}
// Cup is over, with VR in it: the coins, the total, then the last race's VR. A narrow table has the change alone.
struct EndColumns {
    int coins, total, change, vr, unit; // right edges, but the unit's left; vr 0: not shown
};
constexpr bool NarrowTable(int tableW) { return tableW < 1170; }
constexpr EndColumns EndColumnsFor(int tableW, bool withVr) {
    const auto at = [&](int x) { return x * tableW / 1190; };
    if (!withVr) return {at(860), at(1080), 0, 0, 0};
    if (NarrowTable(tableW)) return {580 * tableW / 930, 706 * tableW / 930, 869 * tableW / 930, 0, 869 * tableW / 930 + 7};
    return {at(682), at(810), at(988), at(1112), at(1112) + 7};
}
// A number and the word after it ("2 cups", "58 pts"), in boxes of one height: the number's ink ends at `edge` and the word's
// starts at `from` whatever their sizes and letters (a 1 has more room beside it than a 0), both standing on one line (a line
// centres each size on itself: a smaller word would hang above the number's feet).
struct FontInk {
    float left = 0, right = 0; // the word's clear room before its ink, the number's after its own (shares of their sizes)
    float feet = 0;            // how far below a line's middle letters stand (a share of their size)
};
struct NumberWord {
    int edge, from, down; // the number's box's right edge, the word's left edge, how much lower the word's box is
};
constexpr int Nearest(float v) { return static_cast<int>(v < 0 ? v - 0.5f : v + 0.5f); }
constexpr NumberWord NumberWordAt(int edge, int from, float number, float word, const FontInk& ink) {
    return {edge + Nearest(ink.right * number), from - Nearest(ink.left * word), Nearest((number - word) * ink.feet)};
}
// The night is over: across a row past the name, what ordered those level on cups (points, or words), then the cups, big.
constexpr int kNightGap = 16; // (between those who won a cup and those who didn't)
struct NightColumns {
    int name = 272, points, unit, words, right, cups, cupsUnit; // (points and cups: their numbers' right edges)
    int change = 0, vr = 0, vrUnit = 0; // the last race's VR, as EndColumns
    static constexpr int kPointsW = 76, kUnitW = 46, kCupsW = 66, kCupsUnitW = 86;
};
constexpr NightColumns NightColumnsFor(int tableW, bool withVr = false) {
    NightColumns c{};
    c.cups = std::min(1080 * tableW / 1190, tableW - NightColumns::kCupsUnitW - 18);
    c.cupsUnit = c.cups + 9;
    c.right = std::max(850 * tableW / 1190, std::min(850, c.cups - NightColumns::kCupsW - 10));
    if (withVr && !NarrowTable(tableW)) {
        c.right = c.cups - NightColumns::kCupsW - 12;
        c.change = 640 * tableW / 1190, c.vr = 758 * tableW / 1190, c.vrUnit = c.vr + 7;
    }
    c.unit = c.right - 34; // ("pts" ends where the words do; its box has some to spare)
    c.points = c.unit - 7;
    if (withVr && NarrowTable(tableW)) c.vrUnit = c.points - 60 - kVrUnitW, c.change = c.vrUnit - 7;
    c.words = c.right - std::min(250, (c.right - c.name) * 47 / 100);
    if (c.vr != 0) c.words = std::max(c.words, c.vrUnit + kVrUnitW + 10);
    return c;
}
// The same with every cup of the night as a square in the rows (the user, Dec 28), in place of the last race's VR: the points (or
// words) move next to the cups, the squares have the width between them and the names. While a square can stay NightSquareLeast
// wide, one a cup with its place; more cups than that: only the cups won, lit, side by side from the left, a tally.
// (A long night's places only while they stay large, from a couch: 8 cups at 16:9, 9 are the tally. A short one's down to "12" at 23 px of
// 1080 lines: 5 cups at 4:3.)
constexpr int NightSquareLeast(int cups) { return cups > 8 ? 48 : 33; }
constexpr int kTableSquares = 32;     // (a row's: that many cups won by one player)
constexpr NightColumns NightSquareColumnsFor(int tableW) {
    NightColumns c = NightColumnsFor(tableW);
    c.right = c.cups - NightColumns::kCupsW - 24; // (clear of a larger row's "10")
    c.unit = c.right - 34;
    c.points = c.unit - 7;
    c.words = c.right - std::min(250, (c.right - c.name) * 47 / 100);
    return c;
}
struct NightSquares {
    bool tally = false; // the cups won alone, without places
    int count = 0;      // a row's most
    int x = 0, w = 0, gap = 3; // the first one's left edge
    float text = 0;
};
// `low`: the lowest rows' height; `most`: the most cups one player has; `words`: a row has words in place of its points.
constexpr NightSquares NightSquaresFor(int tableW, int low, int cups, int most, bool words) {
    const NightColumns c = NightSquareColumnsFor(tableW);
    const int end = (words ? c.words : c.points - NightColumns::kPointsW) - 12;
    const int room = end - c.name - std::min(156, (end - c.name) / 2); // (the names keep that much)
    NightSquares s;
    s.tally = (room + s.gap) / std::max(cups, 1) - s.gap < NightSquareLeast(cups);
    s.count = std::clamp(s.tally ? most : cups, 0, kTableSquares);
    if (s.count == 0) return s;
    const int pitch = (room + s.gap) / s.count;
    if (pitch < 12) s.gap = pitch < 6 ? 1 : 2;
    s.w = std::max(std::min(pitch - s.gap, low + 4), 1);
    s.x = end - s.count * (s.w + s.gap) + s.gap;
    s.text = s.tally ? 0.0f : static_cast<float>(std::min(s.w * 72 / 100, (low - 8) * 74 / 100));
    return s;
}

} // namespace front_end_layout
