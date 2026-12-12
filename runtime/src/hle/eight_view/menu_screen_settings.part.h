// Part of eight_view_menu.cpp: Screen Settings (docs/8-player/92-two-screen-menus.md, L6 step 1).
// Included once from eight_view_menu.cpp, in order, so it is compiled in that file (one translation unit). Not a
// standalone header: don't include it anywhere else.
//
// With dual display on (MKW_DUAL_DISPLAY=1) and a second display connected, a 5-12 player game gets a Screen
// Settings page after Controller Registration: one column per display, each player moves their box into one, as on
// the team page; a display takes no more players than its half of the race grid has cells. The race's split
// (screens.part.h DualDisplayCellOf) follows the choice. With nobody choosing it is doc 91's split (players 1 to
// N/2 left, the rest right).
namespace {

constexpr uint32_t kMaxDisplays = 2; // tested with 2; the columns come from the display count
struct ScreenSettings {
    bool chosen = false;                            // a choice is in effect for the next races
    std::array<int8_t, kMaxLocals> display{};       // per player: 0 = Screen 1 (left), 1 = Screen 2 (right)
};
ScreenSettings g_screenSettings;

// MKW_TEST_SCREEN_CHOICE=1,1,2,2,... (test switch): player 1's display, player 2's, ... (1 or 2), as if chosen on
// Screen Settings; for checking the race split without the page.
bool TestScreenChoice(std::array<int8_t, kMaxLocals>& out) {
    const char* v = EnvSwitches::Get("MKW_TEST_SCREEN_CHOICE");
    if (v == nullptr || *v == 0) {
        return false;
    }
    out.fill(-1);
    uint32_t p = 0;
    for (const char* c = v; *c != 0 && p < out.size(); ++c) {
        if (*c >= '1' && *c <= '0' + static_cast<char>(kMaxDisplays)) {
            out[p++] = static_cast<int8_t>(*c - '1');
        }
    }
    return p > 0;
}
} // namespace

// screens.part.h: the display player p (0-11) chose, or -1.
int32_t EightViewMenuScreenChoice(uint32_t player) {
    static const bool s_test = [] {
        std::array<int8_t, kMaxLocals> t{};
        if (!TestScreenChoice(t)) {
            return false;
        }
        g_screenSettings.display = t;
        g_screenSettings.chosen = true;
        RT_LOGF("eight-view", "screen settings: test choice from MKW_TEST_SCREEN_CHOICE%c", 10);
        return true;
    }();
    (void)s_test;
    if (!g_screenSettings.chosen || player >= kMaxLocals) {
        return -1;
    }
    return g_screenSettings.display[player];
}
