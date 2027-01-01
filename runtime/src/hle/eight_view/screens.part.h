// Part of eight_view_mode.cpp: six-screen layout and the TV screen.
// Included once from eight_view_mode.cpp, in order, so it is compiled in that file (one translation
// unit, as before the split on Dec 3, 2026). Not a standalone header: don't include it anywhere else.
// Shared state and helpers are in eight_view_mode.cpp above the includes.

namespace {
// ---- Six-screen layout and the TV screen (docs/8-player/21-six-screen-layout.md) -----------------
// MKW_EIGHT_VIEW_SIX=1 (off by default until playtested): 5 and 6 players race on 6 screens in a 3x2
// grid, and a spare screen (5 players on 6 screens, 7 on 8) is a TV screen: its racer is the one the
// game itself would give a spare screen (the first present racer without one, as for the 3-player
// race's 4th screen), with the game's own automatic camera, no HUD controls and no Lakitu.
bool PadsForSpectators(); // with the pads 5-8 code below
uint32_t PadSlotCount();  // with the pads 5-8 code below

bool SixScreenSwitch() {
    // On by default since the user's playtest (Dec 3, 2026). Off ([eight_player] six_screen = false,
    // or MKW_EIGHT_VIEW_SIX=0) brings back the 4x2 grid with chase cameras on every spare screen.
    static bool s_kept = true;
    const bool on = RaceSetting(s_kept, EnvOrSetting("MKW_EIGHT_VIEW_SIX", EightPlayerSettingSixScreen()));
    static int s_logged = -1;
    if (s_logged != static_cast<int>(on)) {
        s_logged = static_cast<int>(on);
        RT_LOGF("eight-view", "six-screen layout %s%c",
                on ? "on: 5-6 players in 3x2, spare screens get the TV camera" : "off", 10);
    }
    return on;
}

// MKW_TWELVE_VIEW=1 (test switch, first 12-player milestone, docs/8-player/66-twelve-player-plan.md
// section 7): a 4-local-player race gets 12 screens in a 4x3 grid. Screens 5-8 are as in the 8-screen
// race (pads 5-8 or spectated CPUs); screens 9-12 follow the next CPUs with chase cameras.
// A 9-12 Players pick on the main menu turns it on too (main_menu.part.h).
// A 9-12 player pick in battle (balloon battle and Coin Runners) has 12 screens since Dec 11, 2026 (user's
// decision): the Lakitus load from MEM2 (B33), racers 9-12 have end-of-battle points and coin stacks, and both modes
// ran clean on all 10 arenas (doc 66). Before that it was capped at 8 screens (B24): players 9-12 sat it out as CPU
// racers (no screen, no pad). MKW_TWELVE_BATTLE=0 puts that cap back, should an arena run out of race memory.
bool TwelveBattleCapped() {
    static const bool s_capped = [] {
        const char* v = EnvSwitches::Get("MKW_TWELVE_BATTLE");
        return v != nullptr && v[0] == '0' && v[1] == 0;
    }();
    if (EightViewMenuTwelvePlayers() <= kEightLocals || !s_capped) {
        return false;
    }
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    const bool battle = menu.Valid() && menu.Settings().GameMode().Get() == mkw::Settings::kGameModeBattle;
    static bool s_logged = false;
    if (battle && !s_logged) {
        s_logged = true;
        RT_LOGF("eight-view", "twelve: a battle with %u players has 8 screens; players 9-%u sit it out (MKW_TWELVE_BATTLE=0)%c",
                EightViewMenuTwelvePlayers(), EightViewMenuTwelvePlayers(), 10);
    }
    return battle;
}

bool TwelveViewSwitch() {
    static bool s_kept = false;
    return RaceSetting(s_kept, EnvOrSetting("MKW_TWELVE_VIEW", false) || (EightViewMenuTwelvePlayers() != 0 && !TwelveBattleCapped()));
}

// The race grids this mode adds, one row per screen count: the only place a count becomes a shape.
// (2-4 screens are the game's own layouts.) Columns are equal widths; a grid's columns all have `rows` rows,
// unless columnRows gives each column its own (10 players as 3-2-3-2: cells of a column are equal heights).
// Screens fill row by row: in a uniform grid left to right then down, in a 3-2-3-2 grid by each cell's top
// edge, then left to right.
constexpr uint32_t kSixScreens = 6;
constexpr uint32_t kNineScreens = 9;
constexpr uint32_t kTenScreens = 10;
constexpr uint8_t kRows3232[4] = {3, 2, 3, 2};
// Each grid's HUD sizes too (docs/8-player/71-hud-scaling-study.md, options B and C, user's pick Dec 9, 2026):
// element = rank, lap, item window and battle points as a share of their 4-player size, from the game's own
// 1P -> 2P -> 4P curve capped by the cell; map and topCentre = the shared minimap and battle timer; balloon =
// the name balloons' pane scale; mapY = where the minimap's centre sits, as a share of the half height above
// the screen centre (0 = the centre: in 4x3 too, the user's pick on Dec 9, 2026, over the corner of cells 2,
// 3, 6 and 7); compact = "1/3" without the word LAP, name balloons for players only.
struct GridShape {
    uint32_t screens, columns, rows; // rows: the most rows any column has
    float element, map, topCentre, balloon, mapY;
    bool compact;
    const uint8_t* columnRows = nullptr; // per column, when they differ (nullptr: every column has `rows`)
};
constexpr GridShape kGrids[] = {
    {kSixScreens, 3, 2, 0.80f, 0.40f, 0.60f, 0.75f, 0.0f, false},          // 3x2 (MKW_EIGHT_VIEW_SIX); map 0.40: user, Dec 9
    {kBankedScreens, 4, 2, 0.72f, 0.55f, 0.55f, 0.70f, 0.0f, true},        // 4x2
    {kMaxScreens, 4, 3, 0.62f, 0.45f, 0.50f, 0.65f, 0.0f, true},           // 4x3: 152 x 152 EFB units a cell
    {kNineScreens, 3, 3, 0.66f, 0.45f, 0.50f, 0.65f, 0.0f, true},          // 3x3 (9 players): cells 16:9
    {kTenScreens, 4, 3, 0.62f, 0.45f, 0.50f, 0.65f, 0.0f, true, kRows3232}, // 3-2-3-2 (10 players, MKW_TWELVE_TEN=3232)
};
// Window shape (docs/8-player/74-aspect-ratios.md sections 2 and 7): on a 32:9-class window (wider than 2.9:1) the
// 4x3 and 3x3 cells pass 2.4 wide, so 9-10 players race in 5x2 (one TV screen at 9) and 11-12 in 6x2 (one at 11):
// cells 1.42 and 1.19 at 32:9. Their columns are listed so the dividers are drawn line by line (DrawGridDividers).
// Taken at race setup and kept for the race (cameras, banks and TV screens are per screen); a window dragged wider
// mid-race keeps its grid. MKW_EIGHT_VIEW_WIDE_GRIDS=0 keeps the 16:9 grids at every shape.
constexpr uint8_t kRows5x2[5] = {2, 2, 2, 2, 2};
constexpr uint8_t kRows6x2[6] = {2, 2, 2, 2, 2, 2};
constexpr GridShape kWideGrids[] = {
    {kTenScreens, 5, 2, 0.85f, 0.55f, 0.55f, 0.70f, 0.0f, true, kRows5x2}, // 32:9, 9-10 players: cells 1.42
    {kMaxScreens, 6, 2, 0.80f, 0.55f, 0.55f, 0.70f, 0.0f, true, kRows6x2}, // 32:9, 11-12 players: cells 1.19
};
constexpr float kWideGridAspect = 2.9f;
extern "C" void AuroraGetSurfaceSize(uint32_t* width, uint32_t* height); // aurora GXAurora.h
// The window's shape (width / height) as the game's canvas follows it (16:9 when unknown).
float SurfaceAspectNow() {
    uint32_t w = 0, h = 0;
    AuroraGetSurfaceSize(&w, &h);
    return w != 0 && h != 0 ? static_cast<float>(w) / static_cast<float>(h) : 16.0f / 9.0f;
}
// L5 dual display (docs/8-player/91-dual-display.md): MKW_DUAL_DISPLAY=1 (opt-in, off by default) splits a race's
// screens across two displays. The race renders one double-wide image (aurora's dual canvas, two window-shaped
// halves side by side); the player window shows the left half and the mirror window (doc 86) the right half,
// on the other display when there is one. Screens 1 to N/2 are on the left, the rest on the right, each half
// in that count's grid (12 screens: 3x2 a half; 8: 2x2). Menus stay one image (the mirror shows it whole).
// F10 > Players > "Two-screen menus: preview on one display" (doc 92) takes the same path on one display: aurora,
// with MKW_DUAL_DISPLAY unset, opens no mirror window and shows the double-wide race frame whole, letterboxed
// (mirror.cpp is_split_source, window.cpp get_present_aspect_ratio). Kept for a race once it has started.
extern "C" bool EightPlayerSettingTwoScreenPreview(); // settings_page_players.cpp
} // namespace
// Two linked games with own=1 (doc 130): which half of the screens this game shows, draws and plays the sound of (0 game
// 1's players, 1 game 2's: two TVs of one race), or -1. Both games run all the screens' cameras and culling, so the race is the same in both.
int32_t EightViewLinkedHalf(); // race_determinism.cpp
bool EightViewLinkOn();        // the same: two linked games
float RaceLinkSameAngle(float degrees); // the same: a camera angle both can agree on
bool EightViewLinkStands();    // the same: no race step in this frame
int32_t EightViewTwoScreensChosen(); // eight_view_menu.cpp (menu_screen_count.part.h): 1 two, 0 one, -1 not asked
namespace {
extern "C" void AuroraSetDualDisplayRequested(bool on); // aurora GXAurora.h: the second display's window
extern "C" uint32_t AuroraDisplayCount();                // aurora GXAurora.h
bool DualDisplay() {
    if (EightViewLinkedHalf() >= 0) {
        return true; // the race is laid out for two displays; this game's window is one of them, the other game's the other
    }
    static const bool env = [] {
        const char* v = EnvSwitches::Get("MKW_DUAL_DISPLAY");
        return v != nullptr && std::strcmp(v, "1") == 0;
    }();
    if (env) {
        return true;
    }
    // "How many screens?" (doc 92 7.12): Two Screens or One Screen for the session; the preview setting when the page
    // never asked (fewer than 5 players, or no second display and no preview). Kept for a race once it has started.
    static bool s_kept = false;
    if (!g_state.active) {
        const int32_t two = EightViewTwoScreensChosen();
        const bool kept = two > 0 || (two < 0 && EightPlayerSettingTwoScreenPreview()); // (no settings read in a race)
        if (kept != s_kept) {
            // Two real displays: the second display's window (aurora mirror.cpp) shows the right half. The preview on
            // one display shows both halves in this window instead.
            AuroraSetDualDisplayRequested(kept && AuroraDisplayCount() >= 2);
        }
        s_kept = kept;
    }
    return s_kept;
}
extern "C" void AuroraSetDualCanvas(bool on); // aurora GXAurora.h
extern "C" void AuroraSetShownCanvasHalf(int32_t half); // aurora GXAurora.h
bool WideGrids() {
    if (DualDisplay()) {
        return true; // the double-wide canvas is 32:9-class (it is switched on at Activate, after the grid is picked)
    }
    static const bool s_off = [] {
        const char* v = EnvSwitches::Get("MKW_EIGHT_VIEW_WIDE_GRIDS");
        return v != nullptr && std::strcmp(v, "0") == 0;
    }();
    static bool s_kept = false;
    return RaceSetting(s_kept, !s_off && SurfaceAspectNow() > kWideGridAspect);
}
const GridShape* GridFor(uint32_t screens) {
    if (WideGrids()) {
        for (const GridShape& g : kWideGrids) {
            if (g.screens == screens) {
                return &g;
            }
        }
    }
    for (const GridShape& g : kGrids) {
        if (g.screens == screens) {
            return &g;
        }
    }
    return nullptr;
}
// ---- Two displays, uneven (doc 91): each display its own grid ----
// Screen Settings can put more than half the screens on one display (8 on one, 4 on the other). Each display then
// gets the grid its count has on one display: 1 screen whole, 2 one above the other (the game's 2-player screen),
// 3-4 in 2x2, 5-6 in 3x2, 7-8 in 4x2 (a cell left over stays empty). The race grid is then the two side by side:
// the left display's columns, then the right's, each half of the double-wide canvas, so columns differ in width
// between the halves (ColumnFrac). Splits that fit the halves keep doc 91's even grid and code, unchanged.
constexpr uint32_t kDisplayMostScreens = kBankedScreens; // a display's most: 4x2 (Screen Settings' cap)
struct DualSplit {
    bool uneven = false;
    bool small = false;                  // 2-4 players, each display the game's own screen (ComputeSmallSplit)
    std::array<uint32_t, 2> players{};   // small and own (ComputeOwnSplit): the players on each display (count: + its camera)
    std::array<uint32_t, 2> count{}; // screens on each display
    std::array<uint32_t, 2> cols{};  // and their columns (0 for a display with none)
    std::array<uint8_t, kMaxScreens> side{}, index{}; // each screen's display and cell on it (row by row)
    std::array<uint8_t, 2 * 4> columnRows{};          // per column, the left display's then the right's
    GridShape grid{};
};
DualSplit g_split;
uint32_t DisplayGridColumns(uint32_t n) { return n == 0 ? 0u : n <= 2 ? 1u : (n + 1) / 2; }
uint32_t DisplayGridRows(uint32_t n) { return n <= 1 ? 1u : 2u; }
uint32_t DisplayGridCells(uint32_t n) { return DisplayGridColumns(n) * DisplayGridRows(n); }
bool UnevenSplit() { return g_split.uneven && g_state.active; }
// 2-4 players on two displays (ActivateSmallSplit): each display is the game's own 1-, 2- or 4-player screen.
bool SmallSplit() { return g_state.active && g_split.small; }
// Its fifth screen: the course camera in the empty quarter of the display with 3 of 4 players, as the game's own 3-player
// race shows one. It follows that display's players in turn, no CPU (its race table racer is -1).
bool SmallCourseCamera() { return SmallSplit() && g_state.screens > g_state.nativeScreens; }
// The screen count whose layouts (views, HUD variants "..._<count>_<slot>") a display of the small split has: 3 is 4's.
uint32_t SmallLayout(uint32_t display) { return g_split.count[display] <= 2 ? g_split.count[display] : kNativeLocals; }
// Where column `col` (0 to columns, the last the right edge) starts, as a share of the canvas width. Uneven split only.
float ColumnFrac(uint32_t col) {
    const uint32_t c0 = g_split.cols[0], c1 = g_split.cols[1];
    if (c0 > 0 && col <= c0) {
        return 0.5f * static_cast<float>(col) / static_cast<float>(c0);
    }
    return c1 > 0 ? 0.5f + 0.5f * static_cast<float>(col - c0) / static_cast<float>(c1) : 1.0f;
}

// This race's grid; the 4x2 one outside 8-view races (as before).
const GridShape& RaceGrid() {
    if (UnevenSplit() && g_split.grid.screens == g_state.screens) {
        return g_split.grid;
    }
    const GridShape* g = GridFor(g_state.screens);
    return g != nullptr ? *g : kGrids[1];
}
uint32_t GridColumns() { return RaceGrid().columns; }

// The race HUD's sizes and sides (not the grid: cells, cameras and dividers keep RaceGrid). On one display they are
// the race grid's row. On two displays (doc 91) each display shows half the grid's columns, a layout that exists on
// one display too: 8 screens are 2x2 a display, the game's own 4-player screen, and 12 are 3x2, the six-screen grid.
// The HUD then takes that layout's values, so a cell's HUD is the size the same cell has on one display (user,
// Dec 13, 2026: "Match one display"; doc 99). Before, the double-wide grid's row sized it: the countdown half size,
// the place, lap and item 72% at 8 screens, "1/3" without the word LAP.
struct HudShape {
    uint32_t columns; // across one display
    float element, map, topCentre, balloon, mapY;
    bool compact;
    const GridShape* row; // the kGrids row the values come from (F10 tunes its element), or nullptr
};
// A display's HUD in an uneven split (above): the values its count's grid has on one display. 1-4 screens the game's
// 4-player sizes (2 above each other: cells as tall as a quadrant), 5-6 the six-screen 3x2's, 7-8 the 4x2's.
HudShape DisplayHud(uint32_t n) {
    const uint32_t cols = DisplayGridColumns(n);
    if (cols <= 2) {
        return HudShape{2, 1.0f, 1.0f, 1.0f, 0.70f, 0.0f, false, nullptr};
    }
    const GridShape& row = cols == 3 ? kGrids[0] : kGrids[1];
    return HudShape{cols, row.element, row.map, row.topCentre, row.balloon, row.mapY, row.compact, &row};
}
// The display a screen is on in an uneven split (0 when not uneven).
uint32_t UnevenSide(uint32_t screen) { return UnevenSplit() && screen < kMaxScreens ? g_split.side[screen] : 0u; }
HudShape HudGrid() {
    if (UnevenSplit()) {
        // (The race-wide values, the map's and the balloons': the display with more screens.)
        return DisplayHud(std::max(g_split.count[0], g_split.count[1]));
    }
    const GridShape& g = RaceGrid();
    HudShape h{g.columns, g.element, g.map, g.topCentre, g.balloon, g.mapY, g.compact, &g};
    if (!(DualDisplay() && g.columns % 2 == 0 && g.screens % 2 == 0 && g_state.screens == g.screens)) { // as CellAt
        return h;
    }
    h.columns = g.columns / 2;
    if (g.rows == 2 && h.columns == 2) {
        // The 4-player screen: the game's own sizes. Name balloons 0.70: measured against a 4-player race's (Dec 13,
        // 2026 captures: names 0.68 to 0.70 as wide as at pane scale 1).
        h = HudShape{2, 1.0f, 1.0f, 1.0f, 0.70f, 0.0f, false, nullptr};
    } else if (g.rows == 2 && h.columns == 3) {
        const GridShape& six = kGrids[0];
        h = HudShape{3, six.element, six.map, six.topCentre, six.balloon, six.mapY, six.compact, &six};
    }
    return h;
}
uint32_t HudColumns() { return HudGrid().columns; }
// The same for screen `screen`'s own display: in an uneven split each display has its own; otherwise HudGrid().
HudShape HudGrid(uint32_t screen) { return UnevenSplit() ? DisplayHud(g_split.count[UnevenSide(screen)]) : HudGrid(); }
uint32_t HudColumns(uint32_t screen) { return HudGrid(screen).columns; }

// F10's live HUD tuning (eight_view_hud_tune.h, doc 40 T7): starts at the built-in values.
EightViewHudTuning MakeHudTune() {
    EightViewHudTuning t{0.066f, 6.0f, 0.02f, 0.85f, {}, {}};
    for (uint32_t i = 0; i < EightViewHudTuning::kGrids && i < std::size(kGrids); ++i) {
        t.gridScreens[i] = kGrids[i].screens;
        t.element[i] = kGrids[i].element;
    }
    return t;
}
EightViewHudTuning g_hudTune = MakeHudTune();
// This race's element size as tuned (the grid table's until F10 changes it).
float TunedElement(const HudShape& h) {
    for (uint32_t i = 0; i < EightViewHudTuning::kGrids && i < std::size(kGrids); ++i) {
        if (h.row == &kGrids[i] && g_hudTune.gridScreens[i] == kGrids[i].screens) {
            return g_hudTune.element[i];
        }
    }
    return h.element;
}
float TunedElement() { return TunedElement(HudGrid()); }
float TunedElement(uint32_t screen) { return TunedElement(HudGrid(screen)); }
uint32_t GridRows() { return RaceGrid().rows; }
bool GridUniform() { return RaceGrid().columnRows == nullptr; }
// Where a screen's cell is: its column, its row in that column, and how many rows that column has.
struct CellPos {
    uint32_t col = 0, row = 0, rows = 1;
};
// Screen Settings (doc 92, menu_screen_settings.part.h): the display (0 left, 1 right) player p (0-11) chose, or -1
// for a screen without a choice (no Screen Settings this race, a CPU's or a TV screen).
} // namespace
int32_t EightViewMenuScreenChoice(uint32_t player);
namespace {
// Dual display: which cell of the half-major order (0 to N/2 - 1 left, the rest right) screen `screen` (player
// screen + 1's) takes. The screens with a choice go to their half in screen order; the others fill the cells left,
// in order. With no choice at all it is the screen itself (doc 91's split).
uint32_t DualDisplayCellOf(uint32_t screens, uint32_t screen) {
    const uint32_t perHalf = screens / 2;
    if (screen >= screens || screens > kMaxScreens) {
        return screen;
    }
    std::array<int32_t, kMaxScreens> half{};
    std::array<uint32_t, 2> count{};
    for (uint32_t s = 0; s < screens; ++s) {
        const int32_t c = EightViewMenuScreenChoice(s);
        half[s] = c == 0 || c == 1 ? c : -1;
        if (half[s] >= 0) {
            ++count[static_cast<uint32_t>(half[s])];
        }
    }
    if (count[0] + count[1] == 0 || count[0] > perHalf || count[1] > perHalf) {
        return screen; // (Screen Settings never lets a half take more than its cells)
    }
    std::array<int32_t, kMaxScreens> cellOf{};
    std::array<bool, kMaxScreens> used{};
    std::array<uint32_t, 2> next{0, perHalf};
    for (uint32_t s = 0; s < screens; ++s) {
        if (half[s] >= 0) {
            cellOf[s] = static_cast<int32_t>(next[static_cast<uint32_t>(half[s])]++);
            used[static_cast<size_t>(cellOf[s])] = true;
        }
    }
    uint32_t free = 0;
    for (uint32_t s = 0; s < screens; ++s) {
        if (half[s] < 0) {
            while (used[free]) {
                ++free;
            }
            used[free] = true;
            cellOf[s] = static_cast<int32_t>(free);
        }
    }
    return static_cast<uint32_t>(cellOf[screen]);
}
// The split with n[d] screens on display d: screens with a choice (half) in screen order, the others in the cells left.
void FillDualSplit(const GridShape& base, const std::array<int32_t, kMaxScreens>& half, const std::array<uint32_t, 2>& n) {
    const uint32_t screens = base.screens;
    g_split.count = n;
    g_split.cols = {DisplayGridColumns(n[0]), DisplayGridColumns(n[1])};
    std::array<uint32_t, 2> next{0, 0};
    for (uint32_t s = 0; s < screens; ++s) {
        if (half[s] >= 0) {
            g_split.side[s] = static_cast<uint8_t>(half[s]);
            g_split.index[s] = static_cast<uint8_t>(next[static_cast<uint32_t>(half[s])]++);
        }
    }
    for (uint32_t s = 0; s < screens; ++s) {
        if (half[s] < 0) {
            const uint32_t d = next[0] < n[0] ? 0u : 1u;
            g_split.side[s] = static_cast<uint8_t>(d);
            g_split.index[s] = static_cast<uint8_t>(next[d]++);
        }
    }
    uint32_t col = 0;
    for (uint32_t d = 0; d < 2; ++d) {
        for (uint32_t c = 0; c < g_split.cols[d]; ++c) {
            g_split.columnRows[col++] = static_cast<uint8_t>(DisplayGridRows(n[d]));
        }
    }
    g_split.grid = base;
    g_split.grid.columns = col;
    g_split.grid.rows = std::max(DisplayGridRows(n[0]), DisplayGridRows(n[1]));
    g_split.grid.columnRows = g_split.columnRows.data(); // (so the dividers are drawn line by line, DrawGridDividers)
    g_split.uneven = true;
}
// The uneven split (above) for this race, from Screen Settings' choices: worked out at race setup (Activate), when
// a display's choices pass its half of the even grid (`base`, doc 91's 4x2 or 6x2). Screens with a choice go to their
// display in screen order; the others (CPUs' and TV screens) fill the left display's free cells, then the right's,
// then the display with fewer screens grows. A display takes at most kDisplayMostScreens; past that the even split.
void ComputeDualSplit(const GridShape& base) {
    g_split = {};
    const uint32_t screens = base.screens;
    if (!DualDisplay() || base.columns % 2 != 0 || screens % 2 != 0 || screens > kMaxScreens) {
        return;
    }
    std::array<int32_t, kMaxScreens> half{};
    std::array<uint32_t, 2> count{};
    for (uint32_t s = 0; s < screens; ++s) {
        const int32_t c = EightViewMenuScreenChoice(s);
        half[s] = c == 0 || c == 1 ? c : -1;
        if (half[s] >= 0) {
            ++count[static_cast<uint32_t>(half[s])];
        }
    }
    const uint32_t perHalf = screens / 2;
    if (count[0] <= perHalf && count[1] <= perHalf) {
        return; // the even split (DualDisplayCellOf)
    }
    if (count[0] > kDisplayMostScreens || count[1] > kDisplayMostScreens) {
        RT_LOGF("eight-view", "dual display: %u and %u screens chosen, more than %u on a display: the even split%c", count[0],
                count[1], kDisplayMostScreens, 10);
        return;
    }
    std::array<uint32_t, 2> n = count;
    for (uint32_t u = screens - count[0] - count[1]; u > 0; --u) {
        uint32_t d = n[0] < DisplayGridCells(n[0]) ? 0u : n[1] < DisplayGridCells(n[1]) ? 1u : n[0] <= n[1] ? 0u : 1u;
        if (n[d] >= kDisplayMostScreens) {
            d ^= 1u;
        }
        ++n[d];
    }
    FillDualSplit(base, half, n);
}
// 5-12 players on two displays who all chose one, unevenly: each display is laid out for its own players alone, as one
// display is (the game's own rule: 1 whole, 2 one above the other, 3-4 in quarters; then 3x2 and 4x2). A TV screen only
// takes a cell that is free anyway (3, 5 or 7 players on a display). Up to kMaxScreens: 7 + 5 keeps its two free cells.
// The other splits keep the even grid of 8 or 12 (DualDisplayCellOf): both displays then have 4, or 6, cells in use.
// Returns the players (their screens come first, then the TV screens), or 0 when the race isn't split this way.
uint32_t ComputeOwnSplit(const GridShape& base) {
    const uint32_t twelve = EightViewMenuTwelvePlayers();
    const uint32_t players = twelve != 0 ? twelve : EightViewMenuPlayers();
    if (!DualDisplay() || players <= kNativeLocals || players > kMaxScreens || TwelveBattleCapped()) {
        return 0;
    }
    std::array<int32_t, kMaxScreens> half{};
    std::array<uint32_t, 2> count{};
    for (uint32_t s = 0; s < players; ++s) {
        half[s] = EightViewMenuScreenChoice(s);
        if (half[s] != 0 && half[s] != 1) {
            return 0;
        }
        ++count[static_cast<uint32_t>(half[s])];
    }
    const uint32_t most = std::max(count[0], count[1]);
    if (count[0] == 0 || count[1] == 0 || most > kDisplayMostScreens) {
        return 0;
    }
    std::array<uint32_t, 2> n = count;
    GridShape shape = base;
    shape.screens = players;
    // (The display with more players first: its TV screen is the director's, a display with 3 has the game's rotation.)
    const uint32_t big = count[1] > count[0] ? 1u : 0u;
    for (const uint32_t d : {big, big ^ 1u}) {
        if (n[d] < DisplayGridCells(n[d]) && shape.screens < kMaxScreens && players != kMaxScreens) {
            half[shape.screens++] = static_cast<int32_t>(d);
            ++n[d];
        }
    }
    if (n[0] == n[1] && (n[0] == kBankedScreens / 2 || n[0] == kMaxScreens / 2)) {
        return 0; // the even grid
    }
    g_split = {};
    g_split.players = count;
    FillDualSplit(shape, half, n);
    return players;
}
// 2-4 players on two displays from our front end: only their own screens, each on the display its player chose, no CPU's
// or TV screen (ActivateSmallSplit). False when a display has nobody or a player has no choice: nothing is split.
bool ComputeSmallSplit(uint32_t players) {
    g_split = {};
    if (!DualDisplay() || EightViewMenuPlayers() > kNativeLocals || players < 2 || players > kNativeLocals) {
        return false;
    }
    std::array<int32_t, kMaxScreens> half{};
    std::array<uint32_t, 2> count{};
    for (uint32_t s = 0; s < players; ++s) {
        half[s] = EightViewMenuScreenChoice(s);
        if (half[s] != 0 && half[s] != 1) {
            return false;
        }
        ++count[static_cast<uint32_t>(half[s])];
    }
    if (count[0] == 0 || count[1] == 0) {
        return false;
    }
    g_split.players = count;
    uint32_t screens = players;
    for (uint32_t d = 0; d < 2 && players == kNativeLocals; ++d) {
        if (count[d] == 3) { // the empty quarter: the course camera (SmallCourseCamera)
            half[screens++] = static_cast<int32_t>(d);
            ++count[d];
            break;
        }
    }
    // (The game's own 4-player sizes: DisplayHud.)
    FillDualSplit(GridShape{screens, 2, 2, 1.0f, 1.0f, 1.0f, 0.70f, 0.0f, false}, half, count);
    g_split.small = true;
    return true;
}
CellPos CellAt(const GridShape& g, uint32_t screen) {
    if (UnevenSplit() && g.screens == g_state.screens && screen < g.screens) {
        // Uneven split: the screen's display, its cell there row by row in that display's own columns.
        const uint32_t d = g_split.side[screen], i = g_split.index[screen], cols = g_split.cols[d];
        return CellPos{(d == 1 ? g_split.cols[0] : 0u) + i % cols, i / cols, DisplayGridRows(g_split.count[d])};
    }
    if (DualDisplay() && g.columns % 2 == 0 && g.screens % 2 == 0 && g_state.screens == g.screens) {
        // Dual display: half-major order. Screens 1 to N/2 fill the left half's columns row by row, the rest the
        // right half's (columnRows grids here, 6x2, have equal columns); Screen Settings can move players across.
        const uint32_t perHalf = g.screens / 2, halfCols = g.columns / 2;
        const uint32_t cell = DualDisplayCellOf(g.screens, screen);
        const uint32_t half = cell / perHalf, i = cell % perHalf;
        return CellPos{half * halfCols + i % halfCols, i / halfCols, g.rows};
    }
    if (g.columnRows == nullptr) {
        return CellPos{screen % g.columns, screen / g.columns, g.rows};
    }
    // Every cell of the grid in screen order: by top edge (row / rows), then column.
    uint32_t index = 0;
    std::array<CellPos, kMaxScreens> cells{};
    for (uint32_t c = 0; c < g.columns; ++c) {
        for (uint32_t r = 0; r < g.columnRows[c] && index < cells.size(); ++r) {
            cells[index++] = CellPos{c, r, g.columnRows[c]};
        }
    }
    std::sort(cells.begin(), cells.begin() + index, [](const CellPos& a, const CellPos& b) {
        const uint32_t ta = a.row * b.rows, tb = b.row * a.rows; // a.row / a.rows vs b.row / b.rows
        return ta != tb ? ta < tb : a.col < b.col;
    });
    return screen < index ? cells[screen] : CellPos{};
}
CellPos CellAt(uint32_t screen) { return CellAt(RaceGrid(), screen); }
// Two displays (doc 91): which display a screen's cell is on, 0 the left half and 1 the right; -1 when the race is
// on one display. Screen Settings can move players across, so it is read from the cell, not the screen number.
int DisplayOfScreen(uint32_t screen) {
    if (UnevenSplit()) {
        return screen < g_state.screens ? static_cast<int>(g_split.side[screen]) : -1;
    }
    const GridShape& g = RaceGrid();
    if (!(DualDisplay() && g.columns % 2 == 0 && g.screens % 2 == 0 && g_state.screens == g.screens) || screen >= g.screens) {
        return -1; // (the split's condition, as CellAt)
    }
    return CellAt(g, screen).col >= g.columns / 2 ? 1 : 0;
}
uint32_t GridColumn(uint32_t screen) { return CellAt(screen).col; }
// A column's left edge and width as shares of the canvas width (1 / columns each, but for an uneven split).
float ColumnLeftShare(uint32_t col) {
    return UnevenSplit() ? ColumnFrac(col) : static_cast<float>(col) / static_cast<float>(GridColumns());
}
float ColumnWidthShare(uint32_t col) {
    return UnevenSplit() ? ColumnFrac(col + 1) - ColumnFrac(col) : 1.0f / static_cast<float>(GridColumns());
}
// A cell's width against a 4-player quadrant's (0.5 in 4x2, 2/3 in 3x2).
float CellScale() { return 2.0f / static_cast<float>(GridColumns()); }
// The same for screen `screen`'s cell (cells differ in width between the displays of an uneven split).
float CellScale(uint32_t screen) { return UnevenSplit() ? 2.0f * ColumnWidthShare(GridColumn(screen)) : CellScale(); }
// The same for sizing the HUD: against a quadrant of one display (HudGrid above). Equal to CellScale on one display.
float HudCellScale() { return 2.0f / static_cast<float>(HudColumns()); }
float HudCellScale(uint32_t screen) { return 2.0f / static_cast<float>(HudColumns(screen)); }
// Where column `col` starts (col = GridColumns(): the right edge), in EFB units, across a width of
// `total` starting at `left`. The 4x2 grid's 152-unit cells already fall on whole units; the 3x2
// grid's do not (608 / 3), and the game's whole-unit scissors then left uncovered black strips
// (4 and 7 px at 2560 wide, plus 4 px at the right edge) beside the divider. So 3x2 columns start
// on whole units (203, 202 and 203 wide). An uneven split's columns (ColumnFrac) too.
float CellEdge(float left, float total, uint32_t col) {
    if (UnevenSplit()) {
        return left + std::floor(total * ColumnFrac(col) + 0.5f);
    }
    const float exact = total * static_cast<float>(col) / static_cast<float>(GridColumns());
    return left + std::floor(exact + 0.5f);
}
// ---- The race grid's cells: the one place for "where is screen N" (docs/8-player/66, section 8) ----
// Layer units, y up: a cell spans [x, x + w] x [top - h, top] in a layer [-halfW, halfW] x [-halfH, halfH]
// (the HUD's orthographic layer). Columns and rows of equal size.
struct Rect {
    float x, top, w, h;
};
Rect CellInLayer(uint32_t screen, float halfW, float halfH) {
    const CellPos c = CellAt(screen);
    if (UnevenSplit()) {
        const float h = 2.0f * halfH / static_cast<float>(c.rows);
        return Rect{-halfW + 2.0f * halfW * ColumnFrac(c.col), halfH - static_cast<float>(c.row) * h,
                    2.0f * halfW * ColumnWidthShare(c.col), h};
    }
    const float w = 2.0f * halfW / static_cast<float>(GridColumns());
    const float h = 2.0f * halfH / static_cast<float>(c.rows);
    return Rect{-halfW + static_cast<float>(c.col) * w, halfH - static_cast<float>(c.row) * h, w, h};
}
// Viewport units, y down, for a scissor: columns start on whole units (CellEdge), rows are equal shares.
struct ViewRect {
    float x, y, w, h;
};
ViewRect CellInViewport(uint32_t screen, float vx, float vy, float vw, float vh) {
    const CellPos c = CellAt(screen);
    const float h = vh / static_cast<float>(c.rows);
    const float left = CellEdge(vx, vw, c.col);
    return ViewRect{left, vy + static_cast<float>(c.row) * h, CellEdge(vx, vw, c.col + 1) - left, h};
}
} // namespace
extern "C" void GX__SetScissor_80173430(uint32_t l, uint32_t t, uint32_t w, uint32_t h);
namespace {
// Clips the next draws to screen N's cell of the viewport (x, y, w, h).
void ScissorToCell(uint32_t screen, float vx, float vy, float vw, float vh) {
    const ViewRect c = CellInViewport(screen, vx, vy, vw, vh);
    GX__SetScissor_80173430(static_cast<uint32_t>(c.x + 0.5f), static_cast<uint32_t>(c.y + 0.5f),
                            static_cast<uint32_t>(c.w + 0.5f), static_cast<uint32_t>(c.h + 0.5f));
}

// Which side of the screen a column is on: -1 left, 0 middle (3x2's middle column), +1 right.
int ColumnSide(uint32_t screen) {
    if (UnevenSplit()) {
        const uint32_t col = GridColumn(screen); // (the canvas's sides: the displays; neither has a middle column)
        return col < g_split.cols[0] ? -1 : 1;
    }
    const uint32_t cols = GridColumns();
    const uint32_t col = GridColumn(screen);
    if (cols % 2 == 1 && col == cols / 2) {
        return 0;
    }
    return col < cols / 2 ? -1 : 1;
}
// The same within the cell's own display, for the HUD's outer edge (HudGrid). Equal to ColumnSide on one display.
int HudColumnSide(uint32_t screen) {
    if (UnevenSplit()) {
        // The cell's side of its own display (a display of one column: the left side, as the game's 2-player HUD).
        const uint32_t d = UnevenSide(screen), cols = g_split.cols[d];
        const uint32_t col = GridColumn(screen) - (d == 1 ? g_split.cols[0] : 0u);
        if (cols <= 1) {
            return -1;
        }
        return cols % 2 == 1 && col == cols / 2 ? 0 : col < cols / 2 ? -1 : 1;
    }
    const uint32_t cols = HudColumns();
    const uint32_t col = GridColumn(screen) % cols;
    if (cols % 2 == 1 && col == cols / 2) {
        return 0;
    }
    return col < cols / 2 ? -1 : 1;
}
// Stereo pan by column, as the per-player sounds are placed: 4 columns -1, -0.4, +0.4, +1 (the inner two kept
// nearer the middle than an even spread); otherwise evenly from -1 to +1 (3 columns: -1, 0, +1).
float ColumnPan(uint32_t screen) {
    if (UnevenSplit()) {
        // By the cell's centre across the canvas, the outermost cells at -1 and +1.
        const uint32_t col = GridColumn(screen), last = GridColumns() - 1;
        const float centre = ColumnFrac(col) + 0.5f * ColumnWidthShare(col);
        const float lo = 0.5f * ColumnWidthShare(0), hi = 1.0f - 0.5f * ColumnWidthShare(last);
        return hi > lo ? std::clamp(-1.0f + 2.0f * (centre - lo) / (hi - lo), -1.0f, 1.0f) : 0.0f;
    }
    const bool linked = EightViewLinkedHalf() >= 0; // (across this game's half)
    const uint32_t cols = GridColumns() / (linked ? 2u : 1u);
    const uint32_t col = GridColumn(screen) % cols;
    if (cols == 4) {
        static constexpr float kPan4[4] = {-1.0f, -0.4f, 0.4f, 1.0f};
        return kPan4[col & 3u];
    }
    return cols > 1 ? -1.0f + 2.0f * static_cast<float>(col) / static_cast<float>(cols - 1) : 0.0f;
}

// The first TV screen (screens from it to the last are TV screens), or 0xFF when there is none.
uint32_t g_tvFirst = 0xFF;
bool IsTvScreen(uint32_t screen) {
    const bool tv = g_state.active && screen >= g_tvFirst && screen < g_state.screens;
    if (TableCheckOn() && g_state.active) {
        const EightViewScreenInfo* e = RaceTableLive().At(screen);
        TableCheck("IsTvScreen", screen, tv, e != nullptr && e->kind == EightViewScreenKind::kTv);
    }
    return tv;
}
}
// Whether this game shows and plays the sound of `screen`: false only for the other game's players (EightViewLinkedHalf).
bool EightViewHere(uint32_t screen) {
    const int32_t half = g_state.active ? EightViewLinkedHalf() : -1;
    const int display = half >= 0 ? DisplayOfScreen(screen) : -1;
    return display < 0 || display == half;
}
// A screen that belongs to a player (not a TV screen, within this race's screen count): for the
// files outside the unity build (eight_view_audio.cpp), which can't see g_state.
bool EightViewIsPlayerScreen(uint32_t screen) {
    const bool player = g_state.active && screen < g_state.screens && !IsTvScreen(screen);
    if (TableCheckOn() && g_state.active) {
        TableCheck("EightViewIsPlayerScreen", screen, player, RaceTableLive().Has(screen, kEvPlayerAudio));
    }
    return player;
}
namespace {
// HUD slots: one per player screen (the TV screens get none, as the 3-player race's 4th screen).
// From the race table once it is built (end of Activate); the same count from g_state before that.
uint32_t HudSlots() {
    if (RaceTableLive().active) {
        return RaceTableLive().hudSlots;
    }
    const uint32_t all = std::min(g_state.nativeScreens + g_state.spectatedCount, kMaxScreens);
    return g_tvFirst < all ? g_tvFirst : all;
}

// Runs fn with the race screen count capped at four, for code that sizes fixed four-entry arrays
// from it. The old count is put back when fn returns, and also when a guest call in it throws
// (mkw::ScopedGuestWrite; before Dec 3, 2026 a throw left the count at 4).
template <typename Fn>
void WithScreenCountCapped(Fn&& fn) {
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || scenario == 0) {
        fn();
        return;
    }
    const mkw::ScopedGuestWrite<uint8_t> capped(mkw::RaceScenario(scenario).ScreenCount(),
                                                static_cast<uint8_t>(std::min(g_state.screens, kNativeLocals)));
    fn();
}

// Runs fn with the race scenario's real cupId in place of hudPlayerIds[4..7], put back the same way.
template <typename Fn>
void WithRealCupId(Fn&& fn) {
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || scenario == 0) {
        fn();
        return;
    }
    const mkw::ScopedGuestWrite<uint32_t> realCup(mkw::RaceScenario(scenario).Settings().CupId(), g_state.savedCupId);
    fn();
}

} // namespace
void ClearExtraPads();     // with the pads 5-8 code below
void ResetPerRaceState();  // at the end of the file: per-race globals pointing into the race heap
void RestoreRacerTypes();  // with the pads 5-8 code below
namespace {

// Called when a race is set up and when the race scene exits: the cup id and the spectated racers'
// screens go back. The race scenario's screen count is left at the race's (6 or 8) on purpose: the
// race scene's teardown, which runs after this at scene exit, then still frees every screen's objects
// (cameras, per-screen managers) the race built; the next Racedata::InitRace copies the menu scenario's
// count over it (audit A8, reviewed Dec 6). (Per-race globals are cleared by ResetPerRaceState.)
void Deactivate(const char* why) {
    RestoreRacerTypes();
    ClearExtraPads();
    if (!g_state.active) {
        if (std::strcmp(why, "race scene exit") != 0) {
            g_lastRaceTable = {};
        }
        return;
    }
    const uint32_t scenario = RaceScenario();
    if (scenario != 0 && g_state.assigned) {
        const mkw::RaceScenario race(scenario);
        race.Settings().CupId().Set(g_state.savedCupId);
        for (uint32_t i = 0; i < g_state.spectatedCount; ++i) {
            race.Player(g_state.spectated[i]).Screen().Set(-1);
        }
    }
    // The race table is kept for the screens after the race (RaceTableForResults), dropped when the
    // next race starts.
    RetireRaceTable(why);
    g_state = {};
    g_split = {};
    // Menus and results: one image, shown whole on both windows. Unconditional: the F10 preview can be turned
    // off during a race, and DualDisplay() reads it again once g_state is cleared.
    AuroraSetDualCanvas(false);
    AuroraSetShownCanvasHalf(-1);
    g_tvFirst = 0xFF;
    ClearHudControls();
    RT_LOGF("eight-view", "deactivated (%s)\n", why);
}

// Gives the spectated racers their screens. Deferred until the camera manager is built: archive
// loading and kart/driver setup treat any racer with a screen (racer+0x5 or hudPlayerIds) as one
// that has hi-detail data loaded, which these CPUs do not.
void AssignSpectatorScreens() {
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || g_state.assigned || scenario == 0) {
        return;
    }
    const mkw::RaceScenario race(scenario);
    g_state.savedCupId = race.Settings().CupId().Get();
    for (uint32_t i = 0; i < g_state.spectatedCount; ++i) {
        const uint32_t slot = g_state.nativeScreens + i;
        race.Player(g_state.spectated[i]).Screen().Set(static_cast<int8_t>(slot));
        // Screens 4-7 write past hudPlayerIds[4], over the cup id (09-audit A5; saved above). Screens 8-11
        // stay off the game's array (they would land on RaceNumber, LapCount and the teams flag): their
        // cameras are given their racers while RaceCameraMgr::__ct runs (below), and the race table
        // answers the mod's own questions.
        if (slot < mkw::Settings::kHudPlayerIdsWithOverlap) {
            race.Settings().HudPlayerId(slot).Set(static_cast<int8_t>(g_state.spectated[i]));
        }
    }
    if (SmallCourseCamera()) { // nobody's screen, as the 3-player race's 4th
        race.Settings().HudPlayerId(g_tvFirst).Set(-1);
    }
    g_state.assigned = true;
    if (g_state.spectatedCount == 0) {
        return;
    }
    RT_LOGF("eight-view", "assigned screens %u-%u to spectated racers\n", g_state.nativeScreens,
            g_state.nativeScreens + g_state.spectatedCount - 1);
}

// Screens for a VS race with this many local players: the game's 2x2 layout for 2, the 4x2 grid
// for 3 or 4; with MKW_EIGHT_VIEW_SIX, the 3x2 grid for a 5 or 6 player pick (4 local players on the
// menus, players 5-6 on pads 5-6).
// The players of a 9-12 game: the main menu's pick (or MKW_TEST_MENU_PLAYERS=9..12), 12 for the MKW_TWELVE_VIEW
// test without a pick.
uint32_t TwelvePlayers() {
    const uint32_t picked = EightViewMenuTwelvePlayers();
    return picked != 0 ? picked : kMaxScreens;
}
// Their grid (user, Dec 9, 2026; doc 66 section 10): 9 players 3x3; 10 players 4x3 with 2 TV screens, or 3-2-3-2
// with the test switch MKW_TWELVE_TEN=3232 (to compare; the user decides); 11 players 4x3 with 1 TV screen;
// 12 players 4x3.
uint32_t TwelveGridScreens(uint32_t players) {
    static const bool s_ten3232 = [] {
        const char* v = EnvSwitches::Get("MKW_TWELVE_TEN");
        return v != nullptr && std::strcmp(v, "3232") == 0;
    }();
    if (DualDisplay()) {
        return kMaxScreens; // 6x2: 3x2 a display; 9-11 players get TV screens on the right (doc 91)
    }
    if (WideGrids()) {
        return players <= kTenScreens ? kTenScreens : kMaxScreens; // 5x2 or 6x2 (doc 74)
    }
    if (players <= kNineScreens) {
        return kNineScreens;
    }
    return players == kTenScreens && s_ten3232 ? kTenScreens : kMaxScreens;
}

// L2 (doc 40, user's question): 8 players in 3x3 with the ninth cell a TV screen, against the 4x2 default, on a
// 16:9 window. MKW_EIGHT_VIEW_EIGHT_3X3=1 (test switch, for the comparison only) gives a race of 7-8 players (or the
// boot test race, with no menu pick) nine screens; the screens past the players are TV screens.
bool EightIn3x3() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_EIGHT_VIEW_EIGHT_3X3");
        return v != nullptr && std::strcmp(v, "1") == 0;
    }();
    if (!on) {
        return false;
    }
    const uint32_t players = EightViewMenuPlayers();
    return players == 0 || players == 7 || players == kBankedScreens;
}
uint32_t EightIn3x3Players() {
    const uint32_t players = EightViewMenuPlayers();
    return players == 0 ? kBankedScreens : players;
}

uint32_t ScreensFor(uint32_t locals) {
    if (locals == 2) {
        return kNativeLocals; // the game's own 2x2
    }
    if (locals == kNativeLocals && !TwelveViewSwitch() && EightIn3x3()) {
        return kNineScreens;
    }
    if (TwelveViewSwitch() && locals == kNativeLocals) {
        return TwelveGridScreens(TwelvePlayers());
    }
    const uint32_t players = EightViewMenuPlayers();
    if (SixScreenSwitch() && !DualDisplay() && locals == kNativeLocals && players > kNativeLocals &&
        players <= kSixScreens) { // dual display: 3 columns don't split in two, so 5-6 players race in 4x2
        return kSixScreens;
    }
    return kBankedScreens;
}

// The racers the extra screens follow, in screen order; returns how many (at most `extra`). The one
// rule for both Activate and the archive prediction (WillBeSpectated), which runs before the race
// scenario has its screens. By default the first racers in racer order that are neither local nor
// absent, which start at the back of the grid. MKW_EIGHT_VIEW_SPECTATE=front takes them from the
// other end of the order; a comma-separated list of racer numbers (1-12, e.g. "7,9,10,12") picks
// them (for testing mid-pack cases such as POW or Lightning).
// `screensSet`: the scenario has its screens (Activate), so racers that already have one are passed
// over too; the prediction runs before that and goes by type alone.
uint32_t PickSpectated(uint32_t scenario, uint32_t extra, std::array<uint8_t, kPlayerCount>& out,
                       bool screensSet = true) {
    static const std::vector<uint32_t> s_order = [] {
        std::vector<uint32_t> order;
        if (const char* pick = EnvSwitches::Get("MKW_EIGHT_VIEW_SPECTATE"); pick != nullptr && *pick != '\0') {
            if (std::strcmp(pick, "front") == 0) {
                for (uint32_t i = kPlayerCount; i-- > 0;) {
                    order.push_back(i);
                }
            } else {
                for (const char* p = pick; *p != '\0' && order.size() < kPlayerCount;) {
                    char* end = nullptr;
                    const long n = std::strtol(p, &end, 10);
                    if (end == p) {
                        ++p;
                        continue;
                    }
                    if (n >= 1 && n <= static_cast<long>(kPlayerCount)) {
                        order.push_back(static_cast<uint32_t>(n - 1));
                    }
                    p = end;
                }
            }
        }
        if (order.empty()) {
            for (uint32_t i = 0; i < kPlayerCount; ++i) {
                order.push_back(i);
            }
        }
        return order;
    }();
    uint32_t count = 0;
    for (const uint32_t i : s_order) {
        if (count >= extra || count >= out.size()) {
            break;
        }
        const mkw::ScenarioPlayer player = mkw::RaceScenario(scenario).Player(i);
        const uint32_t type = player.PlayerType().Get();
        if (type == mkw::ScenarioPlayer::kTypeNone || type == mkw::ScenarioPlayer::kTypeLocal ||
            (screensSet && player.Screen().Get() >= 0)) {
            continue;
        }
        bool taken = false;
        for (uint32_t k = 0; k < count; ++k) {
            taken |= out[k] == i;
        }
        if (!taken) {
            out[count++] = static_cast<uint8_t>(i);
        }
    }
    return count;
}

void MakeSpectatorsLocalAtBuild(); // with the pads 5-8 code

void Activate() {
    const uint32_t scenario = RaceScenario();
    if (scenario == 0) {
        return;
    }
    const mkw::RaceScenario raceScenario(scenario);
    const uint32_t screens = raceScenario.ScreenCount().Get();
    const uint32_t locals = raceScenario.LocalCount().Get();
    const uint32_t gameMode = raceScenario.Settings().GameMode().Get();
    if (!ModeSupported(gameMode) || locals < 2 || screens < 2 || screens > kNativeLocals) {
        RT_LOGF("eight-view", "not applied: gameMode=%u locals=%u screens=%u (needs VS, or battle with the [eight_player] "
                "battle setting on, with 2-4 local players)\n",
                gameMode, locals, screens);
        return;
    }
    State state;
    state.nativeScreens = screens;
    state.spectatedCount = PickSpectated(scenario, ScreensFor(screens) - screens, state.spectated);
    const uint32_t slot = screens + state.spectatedCount;
    if (slot == screens) {
        RT_LOGF("eight-view", "not applied: no racer without a screen to spectate\n");
        return;
    }
    // CalcDimensions has layouts for 1, 2, 3-4 and (ours) the grid table's 6, 8, 9, 10 and 12 screens; pad 5-7
    // up to the 8-grid (or 5-6 up to the 6-grid when that is the rule's count; past 8, the rule's grid).
    const uint32_t want = ScreensFor(screens);
    state.screens = slot <= kNativeLocals                            ? slot
                    : want == kSixScreens && slot <= kSixScreens     ? kSixScreens
                    : want > kBankedScreens && slot > kBankedScreens ? want
                                                                     : kBankedScreens;
    // Only +0x5 changes. +0x7 (the raw count the kart and driver loaders read) keeps its 2-4 value:
    // setting it to 8 crashed DriverController::LoadBones on a table read past its end.
    raceScenario.ScreenCount().Set(static_cast<uint8_t>(state.screens));
    state.active = true;
    g_state = state;
    g_split = {};
    uint32_t own = 0; // the players, with each display laid out for its own (ComputeOwnSplit)
    if (const GridShape* base = GridFor(state.screens); base != nullptr) {
        // (Before anything asks for a cell: RaceGrid and CellAt follow it.)
        own = screens == kNativeLocals ? ComputeOwnSplit(*base) : 0u;
        if (own - screens > state.spectatedCount) { // (0 too)
            own = 0;
            g_split = {};
            ComputeDualSplit(*base);
        }
    }
    if (own != 0) { // only the players' screens and the free cells', which follow no CPU
        state.screens = g_split.grid.screens;
        state.spectatedCount = own - screens;
        g_state = state;
        raceScenario.ScreenCount().Set(static_cast<uint8_t>(state.screens));
    }
    AuroraSetShownCanvasHalf(EightViewLinkedHalf());
    if (DualDisplay() && g_split.uneven) {
        AuroraSetDualCanvas(true);
        RT_LOGF("eight-view", "dual display: %u screens, uneven: %u left (%ux%u), %u right (%ux%u)%c", state.screens,
                g_split.count[0], g_split.cols[0], DisplayGridRows(g_split.count[0]), g_split.count[1], g_split.cols[1],
                DisplayGridRows(g_split.count[1]), 10);
        char cells[kMaxScreens * 5 + 1] = {}; // each screen's display and cell there
        for (uint32_t s = 0, at = 0; s < state.screens && s < kMaxScreens; ++s) {
            at += static_cast<uint32_t>(std::snprintf(cells + at, sizeof(cells) - at, "%u.%u ", g_split.side[s] + 1u, g_split.index[s]));
        }
        RT_LOGF("eight-view", "dual display: screens 1-%u on display.cell %s%c", state.screens, cells, 10);
    } else if (DualDisplay()) {
        AuroraSetDualCanvas(true); // from the next frame: double-wide render, halves on the two windows
        RT_LOGF("eight-view", "dual display: %u screens, %u-%u left, %u-%u right%c", state.screens, 1u,
                state.screens / 2, state.screens / 2 + 1, state.screens, 10);
        char cells[kMaxScreens * 4 + 1] = {}; // Screen Settings' choice: each screen's cell (0 to N/2 - 1 left)
        for (uint32_t s = 0, at = 0; s < state.screens && s < kMaxScreens; ++s) {
            at += static_cast<uint32_t>(std::snprintf(cells + at, sizeof(cells) - at, "%u ", DualDisplayCellOf(state.screens, s)));
        }
        RT_LOGF("eight-view", "dual display: screens 1-%u in cells %s%c", state.screens, cells, 10);
    }
    // The TV screens: with the six-screen switch, every screen past players 5-N's. Past 8 screens, every screen
    // past the 9-12 pick's players (10 players on 12 screens: 2, 11 players: 1).
    g_tvFirst = 0xFF;
    if (own != 0) {
        g_tvFirst = own < state.screens ? own : 0xFFu;
    } else if (SixScreenSwitch() && PadsForSpectators() && state.screens <= kBankedScreens) {
        const uint32_t first = state.nativeScreens + PadSlotCount();
        if (first < state.screens) {
            g_tvFirst = first;
        }
    } else if (state.screens == kNineScreens && !TwelveViewSwitch() && EightIn3x3()) {
        g_tvFirst = EightIn3x3Players(); // L2: 8 players in 3x3, screen 9 (and 8 with 7 players) a TV screen
    } else if (state.screens > kBankedScreens && TwelvePlayers() < state.screens) {
        g_tvFirst = TwelvePlayers();
    }
    RT_LOGF("eight-view", "race screens %u -> %u (%u local players, %u spectated CPUs)\n", screens,
            state.screens, locals, state.spectatedCount);
    if (g_tvFirst != 0xFF) {
        RT_LOGF("eight-view", "%s: %ux%u grid, screens %u-%u are TV screens (automatic camera, no HUD)%c",
                state.screens > kBankedScreens ? "twelve-screen" : "six-screen", GridColumns(), GridRows(), g_tvFirst + 1,
                state.screens, 10);
    } else if (state.screens == kSixScreens) {
        RT_LOGF("eight-view", "six-screen: 3x2 grid, no TV screen%c", 10);
    } else if (state.screens > kBankedScreens) {
        std::string racers;
        for (uint32_t s = kBankedScreens; s < state.screens; ++s) {
            racers += " " + std::to_string(state.spectated[s - screens] + 1u);
        }
        RT_LOGF("eight-view", "twelve-screen: %ux%u grid, screens %u-%u follow racers%s with chase cameras%c", GridColumns(),
                GridRows(), kBankedScreens + 1, state.screens, racers.c_str(), 10);
    }
    // Team races (battle, team VS): each racer's team as the race was set up, so a playtest log shows
    // whether players 5-8's teams arrived (docs/8-player/24-battle-mode.md).
    if (const mkw::RaceScenario race(scenario);
        (race.Settings().ModeFlags().Get() & mkw::Settings::kModeFlagTeams) != 0) {
        char teams[3 * mkw::kRacerCount + 1] = {};
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t team = race.Player(r).Team().Get();
            std::snprintf(teams + 3 * r, 4, "%c%c ", team == 0 ? '0' : team == 1 ? '1' : '?',
                          r < state.screens ? '*' : ' ');
        }
        RT_LOGF("eight-view", "teams (racers 1-12, * = has a screen): %s%c", teams, 10);
    }
    BuildRaceTable(g_state, g_tvFirst);
    MakeSpectatorsLocalAtBuild();
}

// 2-4 players on two TVs (ComputeSmallSplit): the race keeps the game's own racers and as many screens as players (the
// game's fourth screen of a 3-player race too), each a cell of its player's display. False: not split, as before.
bool ActivateSmallSplit() {
    const mkw::RaceScenario race(RaceScenario());
    if (!race.Valid() || !ModeSupported(race.Settings().GameMode().Get()) || !ComputeSmallSplit(race.LocalCount().Get())) {
        return false;
    }
    State state;
    state.nativeScreens = race.LocalCount().Get();
    state.screens = g_split.grid.screens;
    state.active = true;
    g_state = state;
    race.ScreenCount().Set(static_cast<uint8_t>(state.screens));
    AuroraSetShownCanvasHalf(EightViewLinkedHalf());
    AuroraSetDualCanvas(true);
    g_tvFirst = state.screens > state.nativeScreens ? state.nativeScreens : 0xFF;
    std::string cells;
    for (uint32_t s = 0; s < state.nativeScreens; ++s) {
        cells += std::to_string(g_split.side[s] + 1u) + "." + std::to_string(g_split.index[s]) + " ";
    }
    RT_LOGF("eight-view", "dual display: %u screens, players only: %u left (%ux%u), %u right (%ux%u), on display.cell %s%c", state.nativeScreens,
            g_split.players[0], g_split.cols[0], DisplayGridRows(g_split.count[0]), g_split.players[1], g_split.cols[1],
            DisplayGridRows(g_split.count[1]), cells.c_str(), 10);
    if (g_tvFirst != 0xFF) {
        RT_LOGF("eight-view", "dual display: the course camera in display.cell %u.%u%c", g_split.side[g_tvFirst] + 1u,
                g_split.index[g_tvFirst], 10);
    }
    BuildRaceTable(g_state, g_tvFirst);
    return true;
}

int32_t CurrentScreenIndex(uint32_t renderer) {
    const mkw::GameScreen screen = mkw::RendererNode(renderer).Screen();
    return screen.Valid() ? screen.Index().Get() : -1;
}

// For screens 4-7 the ModelDirector mask bits collide with unrelated flags. Map them onto screen
// 0-3: a model visible on every human screen maps to one it is visible on, a screen-exclusive model
// (a player's own Lakitu, ink, ...) maps to a screen it is hidden on.
uint32_t RemapModelScreen(uint32_t modelDirector, uint32_t screen) {
    const uint32_t bits =
        (mkw::ModelDirector(modelDirector).Flags().Get() >> mkw::ModelDirector::kScreenBitShift) & 0xFu;
    if (bits == 0xFu) {
        return 0;
    }
    for (uint32_t i = 0; i < kNativeLocals; ++i) {
        if ((bits & (1u << i)) == 0) {
            return i;
        }
    }
    return screen & 3u;
}

} // namespace

void AwardsRacersLocal(); // below
bool g_twistRace = false; // a cup twist is on in this race: read once, as the race is set up (MapOffThisRace, hud.part.h)
// Racedata::InitRace copies the menu scenario into the race scenario; the race is set up from
// that copy, so this is the last point before RaceScene loads anything.
void EightViewPicksBeforeInitRace(CpuContext* ctx, uint32_t racedata); // eight_view_picks.cpp
void EightViewCpuPicksAfterInitRace(uint32_t racedata);                 // eight_view_cpu_picks.cpp
void RaceSeedsAfterInitRace(); // race_determinism.cpp
extern "C" void Racedata_InitRace_805302c4(CpuContext* ctx) {
    // Players 5-8's character, vehicle (eight_view_picks.cpp) into the menu scenario before it is copied.
    const uint32_t racedata = ctx->gpr[3];
    EightViewPicksBeforeInitRace(ctx, racedata);
    Deactivate("new race");
    MKW_GUEST_NEXT(805302C4)(ctx);
    EightViewCpuPicksAfterInitRace(racedata); // (logs a CPU with a player's character in the race's copy)
    AwardsRacersLocal();
    // Coins are counted in VS and team VS only (as TwistShown, cup_twist_hud.part.h). (At RaceScene::OnEnter's start the
    // race scenario does not have this race's game mode yet.)
    const uint32_t raceNow = RaceScenario();
    g_twistRace = cup_twist::CurrentTwist() != cup_twist::Twist::Off && raceNow != 0 &&
                  mkw::RaceScenario(raceNow).Settings().GameMode().Get() == mkw::Settings::kGameModeVs;
    if (g_twistRace) {
        RT_LOGF("cup-twist", "race set up with a twist: no minimap%c", 10);
    }
    if (!ActivateSmallSplit() && Enabled()) {
        Activate();
    }
    // aurora sizes its per-frame uniform staging for this race's screens now, while the race loads, so a race
    // with frame interpolation never stalls to grow it (B15, docs/8-player/59).
    if (const uint32_t scenario = RaceScenario(); scenario != 0) {
        aurora_set_view_count(mkw::RaceScenario(scenario).ScreenCount().Get());
    }
    RaceSeedsAfterInitRace(); // MKW_RACE_SEEDS
}
REGISTER_NATIVE_WRAPPER_AS(0x805302C4, Racedata_InitRace_805302c4, "Racedata_InitRace_805302c4");

// Racedata::InitAwards (USA 0x8052BD1C, PAL 0x80530864) picks the racers of the end-of-cup award
// scene from the race scenario, right after its own InitRace copy: with teams, the winning team's
// local players (type 0) by place, then its CPUs; without, the local players only. Players 5-8 were
// local only in the race scenario (MakeSpectatorsLocalAtBuild), so here they were CPUs again: on the
// team victory screen they came after the CPUs or not at all (playtest, Dec 5 2026). While InitAwards
// runs, the last race's pad racers read local, as in the races. A VS award can then hold up to 8
// local players (the game's own VS award never had more than 4; first tried Dec 5 2026).
namespace {
std::array<uint8_t, kExtraLocals> g_awardsLocals{};
uint32_t g_awardsLocalCount = 0;
} // namespace
void AwardsRacersLocal() {
    if (g_awardsLocalCount == 0) {
        return;
    }
    const mkw::RaceScenario race = Scenario();
    if (race.Valid()) {
        for (uint32_t i = 0; i < g_awardsLocalCount; ++i) {
            race.Player(g_awardsLocals[i]).PlayerType().Set(mkw::ScenarioPlayer::kTypeLocal);
        }
        RT_LOGF("eight-view", "awards: players 5-8 (%u racers) count as local players for the award scene%c",
                g_awardsLocalCount, 10);
    }
    g_awardsLocalCount = 0;
}
void PodiumInitAwards(bool before); // menu_front_end_podium.part.h (our cup's order and winners)
bool PodiumLoser(uint32_t racer);
extern "C" void Racedata_InitAwards_80530864(CpuContext* ctx) {
    g_awardsLocalCount = 0;
    for (uint32_t r = kNativeLocals; r < kPlayerCount && g_awardsLocalCount < g_awardsLocals.size(); ++r) {
        if (g_lastRaceTable.RacerHas(r, kEvLocalAtBuild) && !PodiumLoser(r)) {
            g_awardsLocals[g_awardsLocalCount++] = static_cast<uint8_t>(r);
        }
    }
    PodiumInitAwards(true);
    MKW_GUEST_NEXT(80530864)(ctx);
    PodiumInitAwards(false);
    g_awardsLocalCount = 0;
}
REGISTER_NATIVE_WRAPPER_AS(0x80530864, Racedata_InitAwards_80530864, "Racedata_InitAwards_80530864");

void LogRaceEndSettings(const char* when);
void ClearResultRows();
void EightViewHeapCheckAtExit(CpuContext* ctx); // heap_check.part.h (MKW_GUEST_HEAP_CHECK)
bool g_inRaceScene = false; // between RaceScene::OnEnter and OnExit (any race, 8-view or not)
void ResetDivider();         // divider.part.h
namespace {
void ClearHud14(); // hud.part.h
}
extern "C" void RaceScene_OnExit_805549b0(CpuContext* ctx) {
    g_inRaceScene = false;
    EightViewHeapCheckAtExit(ctx); // before anything here drops the race's managers
    LogRaceEndSettings("race scene exit");
    ClearResultRows();
    Deactivate("race scene exit");
    ClearHud14(); // hud.part.h: the 1-4 player HUD's controls go with the race
    // The race heap is torn down by OnExit, so pointers into it are dropped first. (State that the
    // teardown itself still needs, the spectator Lakitu holder and the 8-warning ItemWarningMgr, is
    // released by their destructor hooks.)
    ResetPerRaceState();
    MKW_GUEST_NEXT(805549B0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805549B0, RaceScene_OnExit_805549b0, "RaceScene_OnExit_805549b0");

// One log line with the race settings the post-race pages choose from (team mode, cup, the
// screen/player-id table), at race finish and when the race scene exits.
void LogRaceEndSettings(const char* when) {
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || scenario == 0) {
        return;
    }
    const mkw::RaceScenario race(scenario);
    const mkw::Settings settings = race.Settings();
    // All 8 entries: [4..7] are the cup id's bytes while screens 4-7 are assigned (09-audit A5).
    const auto hud = [&](uint32_t i) { return static_cast<uint8_t>(settings.HudPlayerId(i).Get()); };
    RT_LOGF("eight-view", "%s: gameMode %u gameType %u battleType %u modeFlags %08X cupId %08X race# %u "
            "screens %u locals %u hudIds %02X %02X %02X %02X | %02X %02X %02X %02X%c",
            when, settings.GameMode().Get(), settings.GameType().Get(), settings.BattleType().Get(),
            settings.ModeFlags().Get(), settings.CupId().Get(), settings.RaceNumber().Get(),
            race.ScreenCount().Get(), race.LocalCount().Get(), hud(0), hud(1), hud(2), hud(3), hud(4), hud(5),
            hud(6), hud(7), 10);
}

// Racedata::HandleRaceFinish? reads the race cupId, which hudPlayerIds[4..7] overwrite.
extern "C" void Racedata_HandleRaceFinish_80531f80(CpuContext* ctx) {
    LogRaceEndSettings("race finish");
    WithRealCupId([&] { MKW_GUEST_NEXT(80531F80)(ctx); });
}
REGISTER_NATIVE_WRAPPER_AS(0x80531F80, Racedata_HandleRaceFinish_80531f80, "Racedata_HandleRaceFinish_80531f80");

// Racedata helper (MAP name "LoadNextGPTrack", PAL 0x80531FC8), called only by RaceCamera::Update
// with the camera's screen index: it returns 1 ("automatic camera") unless hudPlayerIds[screen] is
// a local racer. The automatic camera is the race-end TV camera that cuts between fixed track
// cameras, so the spectated CPUs on screens 4-7 were often tiny or out of shot. Give them the
// normal chase camera.
extern "C" void Racedata_IsAutoCameraSlot_80531fc8(CpuContext* ctx) {
    const uint32_t screen = ctx->gpr[4] & 0xFFu;
    MKW_GUEST_NEXT(80531FC8)(ctx);
    // A TV screen (MKW_EIGHT_VIEW_SIX) keeps the game's answer: its racer is a CPU, so automatic.
    if (g_state.active && screen >= g_state.nativeScreens && screen < g_state.screens && !IsTvScreen(screen)) {
        ctx->gpr[3] = 0;
    }
    // A TV screen past 8 (10-11 players): the game read RaceNumber and the next bytes as its racer, so it is
    // given the answer its CPU gets: automatic.
    if (IsTvScreen(screen) && (screen >= mkw::Settings::kHudPlayerIdsWithOverlap || SmallSplit())) {
        ctx->gpr[3] = 1;
    }
    static bool s_tvLogged = false;
    if (IsTvScreen(screen) && !s_tvLogged) {
        s_tvLogged = true;
        RT_LOGF("eight-view", "six-screen: TV screen %u camera: %s%c", screen + 1,
                ctx->gpr[3] != 0 ? "automatic (the game's own)" : "chase (the game said not automatic)", 10);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80531FC8, Racedata_IsAutoCameraSlot_80531fc8, "Racedata_IsAutoCameraSlot_80531fc8");

// Racedata::GetPlayerIdOfLocalPlayer(racedata, slot) (USA 0x8052D428, PAL 0x80531F70) returns hudPlayerIds[slot]
// with no bound: the HUD controls of slots 8-11 (12 screens) read RaceNumber, LapCount and the next bytes as their
// racer, so screens 9-12 showed other racers' places (Dec 9, 2026). Slots 8-11 answer from the race table.
extern "C" void Racedata_GetPlayerIdOfLocalPlayer_80531f70(CpuContext* ctx) {
    const uint32_t slot = ctx->gpr[4];
    MKW_GUEST_NEXT(80531F70)(ctx);
    if (g_state.active && slot >= mkw::Settings::kHudPlayerIdsWithOverlap && slot < g_state.screens) {
        const int32_t racer = ScreenRacerAt(slot);
        if (racer >= 0) {
            ctx->gpr[3] = static_cast<uint32_t>(racer);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80531F70, Racedata_GetPlayerIdOfLocalPlayer_80531f70, "Racedata_GetPlayerIdOfLocalPlayer_80531f70");

// GameScreen::CalcDimensions(screen, count): add a 4x2 grid for 8 screens, (MKW_EIGHT_VIEW_SIX) a 3x2
// grid for 6 and (MKW_TWELVE_VIEW) a 4x3 grid for 12: 152 x 152 EFB units a cell, whole units.
constexpr float kEfbWidth = 608.0f; // the race EFB's width (its full-screen viewport is 608 x 456)
// L3 (doc 40): MKW_TWO_PLAYER_VERTICAL=1 puts the game's own 2-player race side by side: two tall screens, left
// and right, instead of top and bottom. Off by default. Step 1: the screens and the camera (the cells are 0.91 wide,
// so the per-cell camera rule widens the view to 64 degrees across, as in 4x2); the HUD stays the game's 2-player one.
bool TwoPlayerVertical() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_TWO_PLAYER_VERTICAL");
        return v != nullptr && std::strcmp(v, "1") == 0;
    }();
    return on;
}

extern "C" void GameScreen_CalcDimensions_80566e38(CpuContext* ctx) {
    const uint32_t screen = ctx->gpr[3];
    const uint32_t count = ctx->gpr[4];
    if (count == 2 && !g_state.active && TwoPlayerVertical()) {
        ctx->gpr[4] = 1; // full-screen layout first: the TV-mode width and height
        MKW_GUEST_NEXT(80566E38)(ctx);
        const mkw::GameScreen gameScreen(screen);
        const int32_t index = gameScreen.Index().Get();
        if (index < 0 || index > 1) {
            return;
        }
        // Columns on whole EFB units (608 / 2 = 304), converted back to the screen canvas as the grid code does.
        const float total = gameScreen.Width().Get();
        const float toCanvas = total / kEfbWidth;
        const float left = index == 0 ? 0.0f : kEfbWidth * 0.5f;
        gameScreen.Width().Set((kEfbWidth * 0.5f + 0.25f) * toCanvas);
        gameScreen.X().Set((left + 0.001f) * toCanvas);
        gameScreen.Y().Set(0.0f);
        gameScreen.Flags().SetBits(mkw::GameScreen::kFlagDirty);
        return;
    }
    // The 4x2 grid for any count of 8 (as before); the others only in an 8-view race of that count.
    const GridShape* grid = UnevenSplit() && count == g_state.screens ? &g_split.grid : GridFor(count);
    if (grid == nullptr || (count != kBankedScreens && !(g_state.active && g_state.screens == count))) {
        MKW_GUEST_NEXT(80566E38)(ctx);
        return;
    }
    ctx->gpr[4] = 1; // full-screen layout: fills in the TV-mode width and height
    MKW_GUEST_NEXT(80566E38)(ctx);
    const mkw::GameScreen gameScreen(screen);
    const int32_t index = gameScreen.Index().Get();
    if (index < 0 || index >= static_cast<int32_t>(count)) {
        return;
    }
    const float total = gameScreen.Width().Get();
    const CellPos cell = CellAt(*grid, static_cast<uint32_t>(index));
    const float height = gameScreen.Height().Get() / static_cast<float>(cell.rows);
    const uint32_t col = cell.col;
    // These fields are in the screen canvas (880 wide); the game scales them to the 608-unit EFB,
    // keeping x's fraction but cutting the width to whole units (293.33 -> 202.44 at x, 202 wide).
    // So columns are placed by their EFB edges (CellEdge), converted back with a small margin:
    // x lands just past its edge and the width just over its whole-unit size.
    const float toCanvas = total / kEfbWidth;
    const float left = CellEdge(0.0f, kEfbWidth, col);
    const float right = CellEdge(0.0f, kEfbWidth, col + 1);
    const bool exact = std::floor(left) == left && std::floor(right) == right;
    const float x = exact ? (left + 0.001f) * toCanvas : left * toCanvas;
    gameScreen.Width().Set(exact ? (right - left + 0.25f) * toCanvas : (right - left) * toCanvas);
    gameScreen.Height().Set(height);
    gameScreen.X().Set(x);
    gameScreen.Y().Set(height * static_cast<float>(cell.row));
    gameScreen.Flags().SetBits(mkw::GameScreen::kFlagDirty);
    // The near and far of a screen's flat (orthographic) projection start at 0 and 1, and Section::Draw (USA 0x805F18B0)
    // widens them when it draws the screen's HUD layer. The course camera's screens draw no HUD (RendererRaceUIScreen_Draw),
    // so they kept 0 to 1 and the game's own lightning flash and sun glare, drawn flat over every screen, were clipped away
    // there. They get the values the HUD layer gives the players' screens, as the 3-player race's fourth screen has them.
    if (IsTvScreen(static_cast<uint32_t>(index))) {
        constexpr uint32_t kFlatNear = 0x100, kFlatFar = 0x104;
        Memory::WriteFloat32(screen + kFlatNear, -1000.5f);
        Memory::WriteFloat32(screen + kFlatFar, 1000.5f);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80566E38, GameScreen_CalcDimensions_80566e38, "GameScreen_CalcDimensions_80566e38");

namespace {
void ClearHiddenDriverModels();                 // with the full-detail code below
void MakeSpectatorDriverSingle(uint32_t ctrl);  // with the full-detail code below
bool g_driverLoading = false; // DriverController::Load runs with four screens (stale_view.part.h: the view rings)
bool SpectatorDetail();                         // with the full-detail code below
bool HasFullArchive(uint32_t player);           // with the full-detail code below
bool FullDetailDriver(uint32_t player);         // with the full-detail code below
// For screens 4-7: where the screen check reads a model's camera distance, and the real one.
bool SpectatorDistance(uint32_t md, uint32_t screen, uint32_t& addr, uint32_t& value);
} // namespace

// Kart::Manager::__ct builds every kart and driver. Kart, model and driver setup check "does this
// racer have a screen" in several places (BRRESHandle, DriverController::Load/LoadModels/
// LoadBones, Kart::Part::CreateModelDirectors) and pick hi-detail data that RaceScene::OnEnter only
// loaded for local humans. Build the spectated CPUs as the screenless CPUs they were loaded as, and
// give them their screens back afterwards; cameras follow hudPlayerIds, not this field.
// ---- The race camera per cell (docs/8-player/74-aspect-ratios.md sections 3 and 10) ---------------------------
// The chase camera's numbers come from Race/Common.szs kartCameraParam.bin: 36 tuples of (vertical field of view,
// distance, height, aim height), read by the game when it builds karts and cameras. The vertical view is fixed (55
// degrees at rest), so with Hor+ a cell's horizontal view follows its shape: 50 degrees across in a 4x2 cell at
// 16:9, 123 in a 1-player 32:9 window. Before the race builds its karts the table is scaled for this race's cells,
// from a copy of the original kept here (the archive can outlive a race), so the game's own camera code does
// everything else (speed widening, the projection, the culling frustum):
//   - every race: at most 110 degrees across (wider cells are cropped top and bottom instead of smeared);
//   - 5-12 screens: at least 64 degrees across (the 21:9 4x2 cell's view: tall cells see the track's curve), and
//     the camera 1.35x higher at 8-12 screens, 1.2x at 6, aim point unchanged (pitched down: more road ahead).
// MKW_EIGHT_VIEW_CAMERA = full (default) / fov (only the field of view) / off (the game's numbers).
// Below 16:9 the canvas widens the vertical view itself (Vert+), so the horizontal one is the 16:9 cell's.
bool MkwWidescreenInUse(); // dynamic_aspect.cpp: the 16:9 / 4:3 setting in use
namespace {
constexpr uint32_t kCameraFloats = 144; // 36 tuples x (fov, distance, height, aim)
constexpr float kCameraBaseFov = 55.0f;
constexpr float kCameraMinAcross = 64.0f;
constexpr float kCameraMaxAcross = 110.0f;
struct CameraTable {
    uint32_t addr = 0;
    std::array<float, kCameraFloats> original{};
    std::array<float, kCameraFloats> written{};
};
std::vector<CameraTable> g_cameraTables;

int CameraMode() { // 0 off, 1 field of view only, 2 full
    static const int s_mode = [] {
        const char* v = EnvSwitches::Get("MKW_EIGHT_VIEW_CAMERA");
        if (v != nullptr && (std::strcmp(v, "off") == 0 || std::strcmp(v, "0") == 0)) {
            return 0;
        }
        return v != nullptr && std::strcmp(v, "fov") == 0 ? 1 : 2;
    }();
    return s_mode;
}

bool TableMatches(uint32_t addr, const std::array<float, kCameraFloats>& values) {
    if (!Memory::Contains(addr, kCameraFloats * 4u)) {
        return false;
    }
    for (uint32_t i = 0; i < kCameraFloats; ++i) {
        if (Memory::ReadFloat32(addr + i * 4u) != values[i]) {
            return false;
        }
    }
    return true;
}

// Finds the loaded table(s) by the original first tuple (65, 540, 350, 165), big-endian, in MEM1 and the first
// 64 MB of MEM2. Tables written in an earlier race are recognised by what was written.
void FindCameraTables() {
    g_cameraTables.erase(std::remove_if(g_cameraTables.begin(), g_cameraTables.end(),
                                        [](const CameraTable& t) {
                                            return !TableMatches(t.addr, t.written) && !TableMatches(t.addr, t.original);
                                        }),
                         g_cameraTables.end());
    static constexpr uint8_t kSig[16] = {0x42, 0x82, 0x00, 0x00, 0x44, 0x07, 0x00, 0x00,
                                         0x43, 0xAF, 0x00, 0x00, 0x43, 0x25, 0x00, 0x00};
    const std::pair<uint32_t, uint32_t> regions[] = {{0x80000000u, 24u << 20}, {0x90000000u, 64u << 20}};
    for (const auto& [base, size] : regions) {
        const uint8_t* host = Memory::GetPointer(base, size);
        if (host == nullptr) {
            continue;
        }
        const uint8_t* end = host + size;
        for (const uint8_t* p = host; (p = std::search(p, end, std::begin(kSig), std::end(kSig))) != end; p += 4) {
            const uint32_t addr = base + static_cast<uint32_t>(p - host);
            if ((addr & 3u) != 0 || !Memory::Contains(addr, kCameraFloats * 4u)) {
                continue;
            }
            const bool known = std::any_of(g_cameraTables.begin(), g_cameraTables.end(),
                                           [&](const CameraTable& t) { return t.addr == addr; });
            if (known) {
                continue;
            }
            CameraTable t;
            t.addr = addr;
            for (uint32_t i = 0; i < kCameraFloats; ++i) {
                t.original[i] = Memory::ReadFloat32(addr + i * 4u);
            }
            // Plausible: every tuple a field of view 20-90, distance and heights positive.
            bool ok = true;
            for (uint32_t i = 0; i < kCameraFloats && ok; i += 4) {
                ok = t.original[i] > 20.0f && t.original[i] < 90.0f && t.original[i + 1] > 0.0f && t.original[i + 2] > 0.0f;
            }
            if (ok) {
                t.written = t.original;
                g_cameraTables.push_back(t);
            }
        }
    }
}

// This race's cells: columns and rows, the game's own layouts below 5 screens.
std::pair<uint32_t, uint32_t> RaceCellGrid() {
    if (UnevenSplit()) {
        // (One camera table for the race: as if both displays had the grid of the one with more columns.)
        const uint32_t cols = std::max(g_split.cols[0], g_split.cols[1]);
        return {2u * cols, std::max(DisplayGridRows(g_split.count[0]), DisplayGridRows(g_split.count[1]))};
    }
    if (g_state.active && GridFor(g_state.screens) != nullptr) { // (2-4 split players: UnevenSplit, above)
        const GridShape& g = RaceGrid();
        return {g.columns, g.rows};
    }
    const uint32_t scenario = RaceScenario();
    const uint32_t locals = scenario != 0 ? mkw::RaceScenario(scenario).LocalCount().Get() : 1u;
    if (locals <= 1) {
        return {1u, 1u};
    }
    if (locals == 2) {
        return TwoPlayerVertical() ? std::pair<uint32_t, uint32_t>{2u, 1u} : std::pair<uint32_t, uint32_t>{1u, 2u};
    }
    return {2u, 2u};
}

void ApplyRaceCamera() {
    FindCameraTables();
    if (g_cameraTables.empty()) {
        static bool s_warned = false;
        if (!s_warned) {
            s_warned = true;
            RT_LOGF("eight-view", "camera: kartCameraParam table not found in memory; the game's camera is used%c", 10);
        }
        return;
    }
    const int mode = CameraMode();
    const auto [cols, rows] = RaceCellGrid();
    // (The small split's players keep the game's own view with the course camera too.)
    const uint32_t screens = SmallSplit() ? g_state.nativeScreens : g_state.active ? g_state.screens : cols * rows;
    const float reference = MkwWidescreenInUse() ? 16.0f / 9.0f : 4.0f / 3.0f;
    // (Two linked games: 16:9 whatever each window is, so the cameras and what they show are the same in both.)
    const float window = EightViewLinkOn() ? (DualDisplay() ? 2.0f : 1.0f) * 16.0f / 9.0f : std::max(SurfaceAspectNow(), reference); // below the reference: Vert+, width as at it
    // In canvas units: the game's 16:9 canvas is 832 x 456, 2.6% wider than the 16:9 picture it is shown as, and
    // each camera projects with its cell's canvas width / height (GameScreen +8 / +12), so that is the view's shape.
    constexpr float kCanvasStretch = 832.0f / (456.0f * 16.0f / 9.0f);
    const float cell = window * kCanvasStretch * static_cast<float>(rows) / static_cast<float>(cols);
    const float deg = 3.14159265f / 180.0f;
    const float baseTan = std::tan(kCameraBaseFov * 0.5f * deg);
    float scale = 1.0f; // on tan(vertical / 2)
    if (mode >= 1) {
        // The cap never narrows a view below what the same cells show on a 16:9 window: the game's own layouts keep
        // their look at 16:9 and below (its 2-player top/bottom cells are 123 degrees across at 16:9), and only a wider
        // window is held at the larger of 110 degrees and that 16:9 view.
        // (The 2-4 player split: 16:9 is each display's shape, and the canvas has two.)
        const float cell169 = (SmallSplit() ? 2.0f : 1.0f) * (16.0f / 9.0f) * kCanvasStretch * static_cast<float>(rows) / static_cast<float>(cols);
        const float most = std::max(std::tan(kCameraMaxAcross * 0.5f * deg) / (baseTan * cell), cell169 / cell);
        const bool tallTwo = !g_state.active && cols == 2 && rows == 1; // L3: side-by-side 2 players
        const float least = screens > kNativeLocals || tallTwo ? std::tan(kCameraMinAcross * 0.5f * deg) / (baseTan * cell) : 0.0f;
        scale = std::min(std::max(1.0f, least), most);
    }
    const float height = mode >= 2 && screens > kSixScreens ? 1.35f : mode >= 2 && screens > kNativeLocals ? 1.2f : 1.0f;
    for (CameraTable& t : g_cameraTables) {
        for (uint32_t i = 0; i < kCameraFloats; i += 4) {
            t.written[i] = ::RaceLinkSameAngle(2.0f * std::atan(std::tan(t.original[i] * 0.5f * deg) * scale) / deg);
            t.written[i + 1] = t.original[i + 1];
            t.written[i + 2] = t.original[i + 2] * height;
            t.written[i + 3] = t.original[i + 3];
        }
        for (uint32_t i = 0; i < kCameraFloats; ++i) {
            Memory::WriteFloat32(t.addr + i * 4u, t.written[i]);
        }
    }
    const float across = 2.0f * std::atan(baseTan * scale * cell) / deg;
    RT_LOGF("eight-view", "camera: %ux%u cells %.2f wide, %u screens: vertical %.1f -> %.1f, across %.1f, height x%.2f (%s, %zu table%s)%c",
            cols, rows, cell, screens, kCameraBaseFov, 2.0f * std::atan(baseTan * scale) / deg, across, height,
            mode == 0 ? "off" : mode == 1 ? "fov" : "full", g_cameraTables.size(), g_cameraTables.size() == 1 ? "" : "s", 10);
}
} // namespace
void AllocateDistanceScratch(CpuContext* ctx); // per_race_state.part.h
extern "C" void Kart_Manager_ct_8058fb2c(CpuContext* ctx) {
    ApplyRaceCamera(); // before the karts read kartCameraParam.bin
    ClearHiddenDriverModels();
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || scenario == 0) {
        MKW_GUEST_NEXT(8058FB2C)(ctx);
        return;
    }
    // Normally the screens are not assigned yet (see AssignSpectatorScreens); if the camera manager
    // was built first, hide them for the duration.
    // The screens and hudPlayerIds[4..7] come back when this returns, also if the call throws.
    const mkw::RaceScenario race(scenario);
    std::array<std::optional<mkw::ScopedGuestWrite<int8_t>>, kPlayerCount> screenless;
    std::optional<mkw::ScopedGuestWrite<uint32_t>> realCup;
    if (g_state.assigned) {
        for (uint32_t i = 0; i < g_state.spectatedCount; ++i) {
            screenless[i].emplace(race.Player(g_state.spectated[i]).Screen(), -1);
        }
        realCup.emplace(race.Settings().CupId(), g_state.savedCupId);
    }
    WithScreenCountCapped([&] { MKW_GUEST_NEXT(8058FB2C)(ctx); });
    AllocateDistanceScratch(ctx); // per_race_state.part.h: screens 5-8's model distances (audit A7)
}

// RaceScene::OnEnter loads the kart archives by racer type: local racers get the hi-detail archive
// plus the "_4" one, CPUs only "_4". Spectated CPUs get a camera, and kart/driver setup then
// treats them like screen owners (via the camera link, not just racer+0x5), so load their
// archives as a local racer's. Native screen count for the rest of the LOD choice.
extern "C" void RaceScene_OnEnter_80553c50(CpuContext* ctx) {
    g_inRaceScene = true;
    if (!g_state.active) {
        ResetDivider(); // the 1-4 player race's own divider is looked up again (wide windows, divider.part.h)
    }
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || scenario == 0) {
        MKW_GUEST_NEXT(80553C50)(ctx);
        return;
    }
    std::array<std::optional<mkw::ScopedGuestWrite<uint32_t>>, kPlayerCount> local;
    for (uint32_t i = 0; i < g_state.spectatedCount; ++i) {
        local[i].emplace(mkw::RaceScenario(scenario).Player(g_state.spectated[i]).PlayerType(),
                         mkw::ScenarioPlayer::kTypeLocal);
    }
    WithScreenCountCapped([&] { MKW_GUEST_NEXT(80553C50)(ctx); });
}
REGISTER_NATIVE_WRAPPER_AS(0x80553C50, RaceScene_OnEnter_80553c50, "RaceScene_OnEnter_80553c50");

namespace {
// Screens 8-11 have no entry in the game's hudPlayerIds (doc 66 section 1: the bytes after [4..7] are
// RaceNumber, LapCount and two more settings bytes). For a game call that reads the array per screen
// (RaceCameraMgr::__ct, Lakitu::Manager::CreatePlayers), those 4 bytes hold screens 8-11's racers while
// fn runs and are put back when it returns (also if it throws). No-op below 9 screens.
template <typename Fn>
void WithRacersPastEightLent(Fn&& fn) {
    const uint32_t scenario = RaceScenario();
    if (!g_state.active || !g_state.assigned || g_state.screens <= kBankedScreens || scenario == 0) {
        fn();
        return;
    }
    const uint32_t past = mkw::RaceScenario(scenario).Settings().Address() + 0x1C + mkw::Settings::kHudPlayerIdsWithOverlap;
    std::array<std::optional<mkw::ScopedGuestWrite<int8_t>>, kMaxScreens - kBankedScreens> lent;
    for (uint32_t s = kBankedScreens; s < g_state.screens; ++s) {
        lent[s - kBankedScreens].emplace(mkw::GuestRef<int8_t>(past + (s - kBankedScreens)),
                                         static_cast<int8_t>(ScreenRacerAt(s)));
    }
    fn();
}
} // namespace

// RaceCameraMgr::__ct makes one camera per screen, following hudPlayerIds[screen]: screens 8-11's racers are
// lent for the call (WithRacersPastEightLent). Each camera keeps its racer at RaceCamera +0x9C (as the TV
// screen's does, tv_director.part.h), written again afterwards.
extern "C" void RaceCameraMgr_ct_805a8468(CpuContext* ctx) {
    AssignSpectatorScreens();
    WithRacersPastEightLent([&] { MKW_GUEST_NEXT(805A8468)(ctx); });
    if (SmallCourseCamera()) { // the first of its display's players, until the rotation starts (RotateTvCamera)
        for (uint32_t s = g_state.nativeScreens; s-- > 0;) {
            const mkw::RaceCamera camera = mkw::RaceCameraMgr::Get().Camera(g_tvFirst);
            if (camera && g_split.side[s] == g_split.side[g_tvFirst] && ScreenRacerAt(s) >= 0) {
                camera.Racer().Set(static_cast<int8_t>(ScreenRacerAt(s)));
            }
        }
    }
    if (!g_state.active || g_state.screens <= kBankedScreens) {
        return;
    }
    const mkw::RaceCameraMgr mgr = mkw::RaceCameraMgr::Get();
    std::string racers;
    for (uint32_t s = kBankedScreens; s < g_state.screens; ++s) {
        int32_t racer = ScreenRacerAt(s);
        if (racer < 0 && IsTvScreen(s)) {
            racer = ScreenRacerAt(0); // (no CPU of its own: player 1 until the director's first shot)
        }
        if (const mkw::RaceCamera camera = mgr.Camera(s); camera && racer >= 0) {
            camera.Racer().Set(static_cast<int8_t>(racer));
        }
        racers += " " + std::to_string(racer + 1);
    }
    RT_LOGF("eight-view", "twelve-screen: cameras 9-%u built for racers%s%c", g_state.screens, racers.c_str(), 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x805A8468, RaceCameraMgr_ct_805a8468, "RaceCameraMgr_ct_805a8468");
REGISTER_NATIVE_WRAPPER_AS(0x8058FB2C, Kart_Manager_ct_8058fb2c, "Kart_Manager_ct_8058fb2c");

// RouteHolder::Init (USA 0x806DC884, PAL 0x806F0AD8) makes two arrays with new[], both with 8 spare slots:
// routes (+4: the KMP section's routes + 8, count at +12) and route controllers (+8: routes x screens + 8,
// count at +14). OpeningPan::Init (the course flyover camera) adds one route and its controller per screen
// into the spares: with 12 screens routes 9-12 were written past both arrays, over the next heap blocks
// (MKW_GUEST_HEAP_CHECK, Dec 9, 2026). So while Init runs, its two new[] get one more slot per screen past 8.
// (Raising the section's count instead made Init read past the course's routes.)
namespace {
uint32_t g_routeArrayExtra = 0;  // bytes to add to each of the next new[] (armed by RouteHolder::Init only)
uint32_t g_routeArraysLeft = 0;  // how many new[] still get them
}
extern "C" void RouteHolder_Init_806f0ad8(CpuContext* ctx) {
    const uint32_t extra = g_state.active && g_state.screens > kBankedScreens ? g_state.screens - kBankedScreens : 0u;
    if (extra == 0) {
        MKW_GUEST_NEXT(806F0AD8)(ctx);
        return;
    }
    {
        const mkw::ScopedValue<uint32_t> armed(g_routeArrayExtra, extra * 4u); // off again even if Init throws
        const mkw::ScopedValue<uint32_t> arrays(g_routeArraysLeft, 2u);
        MKW_GUEST_NEXT(806F0AD8)(ctx);
        if (g_routeArraysLeft != 0) {
            RT_LOGF("eight-view", "twelve-screen: ERROR: RouteHolder::Init made %u of its 2 arrays; flyover routes 9-%u lack room%c",
                    2u - g_routeArraysLeft, g_state.screens, 10);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x806F0AD8, RouteHolder_Init_806f0ad8, "RouteHolder_Init_806f0ad8");

// B35 (doc 40): Moonview Highway with 8-12 screens broke the race heap (heap check at 8 and 9 screens: the next
// block's header overwritten with u32 1s) and then crashed in ScnGroup::G3dProc at 10-12. A course object class
// (vtable USA 0x808CD128, unnamed) keeps one u32 per screen at +0x74, room for 4 screens in its 0x84 bytes, and is
// written for every race screen. Its factory (USA 0x807851A4, PAL 0x8078E1B0) allocates it with operator new(0x84)
// (USA 0x80229A48, PAL 0x80229DCC): while the factory runs in a race of more than 4 screens, that allocation is made
// 0x74 + 4 * 12 bytes and the 8 extra slots are zeroed, as the constructor (USA 0x80784DF8) zeroes the first 4.
namespace {
constexpr uint32_t kPerScreenObjSize = 0x84;
constexpr uint32_t kPerScreenObjSlots = 0x74;
constexpr uint32_t kPerScreenObjGrown = kPerScreenObjSlots + 4u * kMaxScreens; // 0xA4
bool g_perScreenObjArmed = false; // inside the factory: its first operator new(0x84) is grown
uint32_t g_perScreenObjGrown = 0;
}
extern "C" void PerScreenObj_Create_8078e1b0(CpuContext* ctx) {
    const mkw::ScopedValue<bool> armed(g_perScreenObjArmed, g_state.active && g_state.screens > kNativeLocals);
    MKW_GUEST_NEXT(8078E1B0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x8078E1B0, PerScreenObj_Create_8078e1b0, "PerScreenObj_Create_8078e1b0");

// operator new (USA 0x80229A48, PAL 0x80229DCC; the wrapper is in audio_2d.part.h): grows the object above.
bool GrowPerScreenObjAllocation(CpuContext* ctx) {
    if (!g_perScreenObjArmed || ctx->gpr[3] != kPerScreenObjSize) {
        return false;
    }
    g_perScreenObjArmed = false;
    ctx->gpr[3] = kPerScreenObjGrown;
    return true;
}
void PerScreenObjAllocated(uint32_t obj) {
    if (obj == 0 || !Memory::Contains(obj, kPerScreenObjGrown)) {
        return;
    }
    for (uint32_t off = kPerScreenObjSize; off < kPerScreenObjGrown; off += 4) {
        Memory::Write32(obj + off, 0);
    }
    if (g_perScreenObjGrown++ == 0) {
        RT_LOGF("eight-view", "per-screen course object (B35): grown to %u bytes for %u screens (first at %08X)%c",
                kPerScreenObjGrown, g_state.screens, obj, 10);
    }
}

// operator new[] (USA 0x80229A6C, PAL 0x80229DF0): unchanged except for the route array above.
extern "C" void OperatorNewArray_80229df0(CpuContext* ctx) {
    if (g_routeArraysLeft != 0) {
        --g_routeArraysLeft;
        ctx->gpr[3] += g_routeArrayExtra;
        RT_LOGF("eight-view", "twelve-screen: route%s array grown by %u slots to %u bytes (one flyover route per screen)%c",
                g_routeArraysLeft == 1 ? "" : " controller", g_routeArrayExtra / 4u, ctx->gpr[3], 10);
    }
    MKW_GUEST_NEXT(80229DF0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80229DF0, OperatorNewArray_80229df0, "OperatorNewArray_80229df0");

// DriverController::Load: driver limb setup reads the global screen count too and panicked in
// DriverLimbs::__ct at 8. Load drivers with the global count at four.
extern "C" void DriverController_Load_807c8758(CpuContext* ctx) {
    const uint32_t global = g_state.active ? mkw::GlobalScreenCount().Get() : 0;
    const uint32_t ctrl = ctx->gpr[3];
    if (global != g_state.screens || global <= kNativeLocals) {
        MKW_GUEST_NEXT(807C8758)(ctx);
        MakeSpectatorDriverSingle(ctrl);
        return;
    }
    {
        const mkw::ScopedGuestWrite<uint32_t> fourScreens(mkw::GlobalScreenCount(), 4);
        // The models made in there still get a view ring for every screen (ModelDirector_CreateScn_8055bf10).
        struct Loading {
            Loading() { g_driverLoading = true; }
            ~Loading() { g_driverLoading = false; } // (also when a guest call throws)
        } loading;
        MKW_GUEST_NEXT(807C8758)(ctx);
    }
    MakeSpectatorDriverSingle(ctrl);
}
REGISTER_NATIVE_WRAPPER_AS(0x807C8758, DriverController_Load_807c8758, "DriverController_Load_807c8758");

// Kart::BRRESHandle::__ct(handle, ..., playerId in r6). A screen owner gets two kart models, one
// shown only on its own screen and one on every other screen, toggled with ModelDirector screen
// bits that collide with flag bits above screen 3. Other CPUs get the LOD model only (+0x11). A
// spectated racer gets the single full-detail model drawn on every screen (neither flag, as in
// single player); its full archive is loaded by ArchiveMgr_LoadKartArchive below.
extern "C" void Kart_BRRESHandle_ct_80576b3c(CpuContext* ctx) {
    const uint32_t handle = ctx->gpr[3];
    const uint32_t player = ctx->gpr[6] & 0xFFu;
    MKW_GUEST_NEXT(80576B3C)(ctx);
    // Spectated racers too, as they are built as local players: their
    // screen is hidden while Kart::Manager::__ct runs, so the game picks the LOD body for them.
    if (g_state.active && (!IsLocalRacer(player) || IsSpectated(player))) {
        Memory::Write8(handle + 0x12, 0); // no second (owner-screen) model
        Memory::Write8(handle + 0x11, FullDetailDriver(player) ? 0 : 1);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80576B3C, Kart_BRRESHandle_ct_80576b3c, "Kart_BRRESHandle_ct_80576b3c");

// Kart end-of-battle placement (USA 0x8057DF18, PAL 0x8058473C): at time-up each local kart is put
// on its end-of-battle point, MSPT[racer] (KMP::Manager::GetHolder<MSPT>). An arena has those points
// for 4 local players; players 5-8 are local from the build (pads), so their point doesn't exist,
// GetHolder answers 0 and the game read the disc id at address 0 as a point (unmapped read at
// 0x524D434D at the end of every 8-view battle raced from the menus; doc 24, parity gap 1).
// Skipping the placement for them (Dec 5 build #6) left their karts falling through the arena
// floor until Lakitu picked them up (playtest, Dec 5 2026). So they get the point of the player
// above them (MSPT[racer - 4]), moved sideways so the two karts don't overlap: while the call
// runs, GetHolder<MSPT> below answers with a copy of that point in scratch space under the stack.
namespace {
uint32_t g_battleEndScratch = 0; // fake MSPT holder (+0 -> point copy at +0x20) while racers 5-8 are placed
constexpr float kBattleEndSideways = 300.0f; // about two kart widths

float ReadGuestFloat(uint32_t a) {
    const uint32_t v = Memory::Read32(a);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
void WriteGuestFloat(uint32_t a, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    Memory::Write32(a, v);
}
} // namespace

extern "C" void Kart_PlaceAtBattleEndPoint_8058473c(CpuContext* ctx) {
    const uint32_t kart = ctx->gpr[3];
    const uint32_t a = IsGuestPointer(kart) ? Memory::Read32(kart) : 0;
    const uint32_t b = IsGuestPointer(a) ? Memory::Read32(a) : 0;
    const uint32_t racer = IsGuestPointer(b) ? Memory::Read8(b + 16) : 0xFFu; // the kart's player id
    if (!g_state.active || racer < kNativeLocals || racer >= kPlayerCount || !EightViewRacerHas(racer, kEvLocalAtBuild)) {
        MKW_GUEST_NEXT(8058473C)(ctx);
        return;
    }
    const uint32_t sp = ctx->gpr[1];
    const uint32_t scratch = (sp - 0x100u) & ~0xFu;
    g_battleEndScratch = scratch;
    ctx->gpr[1] = scratch - 0x100u;
    MKW_GUEST_NEXT(8058473C)(ctx);
    ctx->gpr[1] = sp;
    g_battleEndScratch = 0;
}
REGISTER_NATIVE_WRAPPER_AS(0x8058473C, Kart_PlaceAtBattleEndPoint_8058473c, "Kart_PlaceAtBattleEndPoint_8058473c");

// KMP::Manager::GetHolder<MSPT> (USA 0x805146B8, PAL 0x80518B2C; index in r4, 0 past the arena's
// count). Only changed while the placement above runs for racers 5-12. A holder's first word points
// at the raw KMP entry: position (3 floats), rotation in degrees (3 floats), id.
// Racers 9-12 share players 1-4's points too, on the other side (it stopped at racer 8, so a 12-screen battle
// read address 0 as a point for racer 9 at time-up: the "12-player battle crash", B24, once its Lakitus loaded).
extern "C" void KMP_GetHolderMSPT_80518b2c(CpuContext* ctx) {
    const uint32_t scratch = g_battleEndScratch;
    const uint32_t index = ctx->gpr[4];
    if (scratch == 0 || index < kNativeLocals || index >= kPlayerCount) {
        MKW_GUEST_NEXT(80518B2C)(ctx);
        return;
    }
    const CpuContext saved = *ctx;
    MKW_GUEST_NEXT(80518B2C)(ctx);
    if (ctx->gpr[3] != 0) {
        return; // the arena has this point after all
    }
    *ctx = saved;
    const uint32_t beside = index % kNativeLocals; // the player whose point it shares
    ctx->gpr[4] = beside;
    MKW_GUEST_NEXT(80518B2C)(ctx);
    const uint32_t holder = ctx->gpr[3];
    const uint32_t entry = IsGuestPointer(holder) ? Memory::Read32(holder) : 0;
    *ctx = saved;
    if (!IsGuestPointer(entry)) {
        ctx->gpr[3] = 0;
        return;
    }
    const uint32_t copy = scratch + 0x20;
    for (uint32_t o = 0; o < 0x20; o += 4) {
        Memory::Write32(copy + o, Memory::Read32(entry + o));
    }
    const float ry = ReadGuestFloat(entry + 0x10) * 3.14159265f / 180.0f;
    const float side = index < 2 * kNativeLocals ? kBattleEndSideways : -kBattleEndSideways; // 5-8 one side, 9-12 the other
    const float x = ReadGuestFloat(entry) + std::cos(ry) * side;
    const float z = ReadGuestFloat(entry + 8) - std::sin(ry) * side;
    WriteGuestFloat(copy, x);
    WriteGuestFloat(copy + 8, z);
    Memory::Write32(scratch, copy);
    ctx->gpr[3] = scratch;
    static uint32_t s_logged = 0;
    if (s_logged++ < 8) {
        RT_LOGF("eight-view", "battle end: racer %u placed beside player %u's end point (%.0f, %.0f, %.0f)%c", index + 1,
                beside + 1, x, ReadGuestFloat(entry + 4), z, 10);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80518B2C, KMP_GetHolderMSPT_80518b2c, "KMP_GetHolderMSPT_80518b2c");
