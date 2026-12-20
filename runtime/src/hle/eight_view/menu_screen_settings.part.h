// Part of eight_view_menu.cpp: Screen Settings (docs/8-player/92-two-screen-menus.md, L6 step 1).
// Included once from eight_view_menu.cpp, in order, so it is compiled in that file (one translation unit). Not a
// standalone header: don't include it anywhere else.
//
// With dual display on (MKW_DUAL_DISPLAY=1) and a second display connected, a 5-12 player game gets Screen Settings
// after Controller Registration (user, Dec 12: "a team select kind of thing"). It is the team page (MultiTeamSelect,
// 131) in a screens mode: each player's box has one button a display, "Screen 1" (left) and "Screen 2" (right), the
// drivers are hidden (nobody has a character yet), and a display takes no more players than its half of the race
// grid has cells (4 at 5-8 players, 6 at 9-12), as a team takes no more than 6. Players 1-4 use the game's own
// cursors, players 5-12 the team page's input (menu_team_select.part.h). Then the menus go on where Controller
// Registration was going (VS / Battle). The race split follows the choice (screens.part.h DualDisplayCellOf); with
// nobody choosing it is doc 91's split. The choice stays until Screen Settings is next confirmed: screens change
// only there (user, Dec 12).
//
// How it stays out of team games: the mode is set only when Controller Registration's OK sends the menus here, and
// cleared when any page loads the team page (the team flow arrives from the character select). Players 1-4's team
// starts (SectionParams +372, which the page reads) are put back the next time the page shows as the team page,
// and the page's words, title and drivers too. Players 5-12's team picks (the picks store) are never touched.
namespace {

constexpr uint32_t kMaxDisplays = 2; // tested with 2; one button a display
struct ScreenSettings {
    bool chosen = false;                      // a choice is in effect for the races
    std::array<int8_t, kMaxLocals> display{}; // per player: 0 = Screen 1 (left), 1 = Screen 2 (right)
};
ScreenSettings g_screenSettings;

struct ScreensPage {
    bool mode = false;          // the team page is Screen Settings now
    uint32_t after = 0;         // the page Controller Registration was going to
    bool teamsSaved = false;    // players 1-4's team starts (SectionParams +372) saved while in screens mode
    std::array<uint32_t, kNativeLocals> teams{}, racerTeams{}; // SectionParams +372 and menu racers 1-4's team
    bool wordsChanged = false;  // the page shows Screen Settings' words and hidden drivers
    uint32_t title = 0;         // the page's title control and its own message (noted when built / shown)
    uint32_t titleMessage = 0;
    bool testBack = false;      // MKW_TEST_SCREEN_CHOICE has a 'b': player 1 backs out once, after the page shows
    bool backDone = false;
    uint32_t backTo = 0;        // the page B went back to (RegisteredPads)
    uint32_t okTicks = 0;       // test: after B, OK on ConfirmPads again
    uint32_t backTicks = 0;
    bool raceFlagsSeen = false; // the menu scenario's ModeFlags while Courses / Start Race was up (ScreensNoteRaceFlags)
    uint32_t raceFlags = 0;
    std::array<uint32_t, mkw::kRacerCount> raceTeams{}; // and the menu racers' teams then
};
ScreensPage g_screens;

// MKW_TEST_SCREEN_CHOICE=1,1,2,2,... (test switch): player 1's display, player 2's, ... (1 or 2), as if chosen on
// Screen Settings; for checking the race split without the page.
bool TestScreenChoice(std::array<int8_t, kMaxLocals>& out) {
    const char* v = EnvSwitches::Get("MKW_TEST_SCREEN_CHOICE");
    if (v == nullptr || *v == 0) {
        return false;
    }
    out.fill(-1);
    uint32_t p = 0;
    for (const char* c = v; *c != 0; ++c) {
        if (*c >= '1' && *c < '1' + static_cast<char>(kMaxDisplays) && p < out.size()) {
            out[p++] = static_cast<int8_t>(*c - '1');
        } else if (*c == 'b') {
            g_screens.testBack = true;
        }
    }
    return p > 0;
}

uint32_t PagePlayers() { return kNativeLocals + ExtraPlayers(); }
// A display's most players: 8, a 4x2 grid (past half the race's screens the two displays get uneven grids,
// screens.part.h ComputeDualSplit). The even split's half: 6 past 8 players, else 4.
uint32_t DisplayCells() { return kBankedScreens; }
uint32_t DisplayHalf() { return PagePlayers() > kEightLocals ? kMaxScreens / 2 : kBankedScreens / 2; }
// The display a player starts on: MKW_TEST_SCREEN_CHOICE's (the stand-ins then pick it: a moved split, tested through the
// page), their last choice, else doc 91's split (screens 1 to N/2 left).
uint32_t StartDisplay(uint32_t player) {
    static const std::array<int8_t, kMaxLocals> s_test = [] {
        std::array<int8_t, kMaxLocals> t{};
        if (!TestScreenChoice(t)) {
            t.fill(-1);
        }
        return t;
    }();
    if (player < kMaxLocals && s_test[player] >= 0) {
        return static_cast<uint32_t>(s_test[player]);
    }
    if (g_screenSettings.chosen && player < kMaxLocals && g_screenSettings.display[player] >= 0) {
        return static_cast<uint32_t>(g_screenSettings.display[player]);
    }
    return player < DisplayHalf() ? 0u : 1u;
}

// Whether a 5-12 player game gets Screen Settings: dual display on and a second display (MKW_TEST_DISPLAYS=2 fakes
// one for headless tests), and the team page built for players 5-N.
extern "C" uint32_t AuroraDisplayCount(); // aurora GXAurora.h
uint32_t DisplayCount() {
    if (const char* v = EnvSwitches::Get("MKW_TEST_DISPLAYS"); v != nullptr && *v != 0) {
        return static_cast<uint32_t>(std::strtoul(v, nullptr, 10));
    }
    return AuroraDisplayCount();
}
// F10 > Players > "Two-screen menus: preview on one display" (doc 92): the flow as if a second display were there.
extern "C" bool EightPlayerSettingTwoScreenPreview(); // settings_page_players.cpp
// A 5-12 player game whose Controller Registration has boxes for players 5-N (Screen Settings is that page since
// Dec 13, menu_screen_panels.part.h).
bool ScreenSettingsPossible() {
    return ExtraPlayers() > 0 && IsGuestPointer(g_connect.page) && g_connect.extras == ExtraPlayers();
}
// MKW_DUAL_DISPLAY=1 with two displays (or the preview): straight to Screen Settings, as before "How many screens?"
// (menu_screen_count.part.h), which otherwise comes first and leads here for Two Screens.
bool ScreenSettingsWanted() {
    const char* dual = EnvSwitches::Get("MKW_DUAL_DISPLAY");
    const bool dualOn = dual != nullptr && std::strcmp(dual, "1") == 0;
    const bool preview = !dualOn && EightPlayerSettingTwoScreenPreview();
    if ((!dualOn && !preview) || !ScreenSettingsPossible()) {
        return false;
    }
    return preview || DisplayCount() >= 2;
}

// The button's four text panes (common_w112_team_select_multi_4P.brlyt: the words, their shadow and the two glows
// of the pick animations); only "text" left the team words showing faintly under ours.
void SetButtonWords(CpuContext* ctx, uint32_t button, uint32_t message) {
    if (!IsGuestPointer(button)) {
        return;
    }
    static constexpr const char* kPanes[] = {"text", "text_shadow", "text_light_01", "text_light_02"};
    const CpuContext saved = *ctx;
    const uint32_t name = (ctx->gpr[1] - 0x200u) & ~0xFu; // (scratch below the stack, as ModelNullPane)
    for (const char* pane : kPanes) {
        PutString(name, pane);
        ctx->gpr[1] = name - 0x100u;
        ctx->gpr[3] = button;
        ctx->gpr[4] = name;
        ctx->gpr[5] = message;
        ctx->gpr[6] = 0;
        MKW_GUEST_FUNC(8063DCBC)(ctx); // LayoutUIControl::SetTextBoxMessage
        *ctx = saved;
    }
}
// Every box's two buttons, players 1-4's (the page's) then 5-N's (ours).
// A button's flag picture ("flag_set_p" in common_w112_team_select_multi_4P.brlyt: the red or blue team flag) shown or
// hidden: Screen Settings' buttons are screens, not teams. MainLayout::GetPaneByName(control +168, name) (USA
// 0x805D1C7C), as ModelNullPane; nw4r::lyt::Pane +0xBB bit 0 is visible.
void SetFlagShown(CpuContext* ctx, uint32_t button, bool shown) {
    if (!IsGuestPointer(button)) {
        return;
    }
    const CpuContext saved = *ctx;
    const uint32_t name = (ctx->gpr[1] - 0x200u) & ~0xFu;
    PutString(name, "flag_set_p");
    ctx->gpr[1] = name - 0x100u;
    ctx->gpr[3] = button + 168;
    ctx->gpr[4] = name;
    MKW_GUEST_FUNC(805E8368)(ctx);
    const uint32_t pane = ctx->gpr[3];
    *ctx = saved;
    if (IsGuestPointer(pane)) {
        const uint8_t flags = Memory::Read8(pane + kPaneFlags);
        Memory::Write8(pane + kPaneFlags, static_cast<uint8_t>(shown ? (flags | 1u) : (flags & ~1u)));
    }
}

template <typename F> void ForEachTeamButton(uint32_t page, F f) {
    const uint32_t boxes = Memory::Read32(page + kTeamPageBoxes);
    for (uint32_t p = 0; p < kNativeLocals && IsGuestPointer(boxes); ++p) {
        const uint32_t group = Memory::Read32(boxes + p * kKartBoxSize + 104);
        for (uint32_t sub = 0; sub < 2 && IsGuestPointer(group); ++sub) {
            f(Memory::Read32(group + sub * 4), sub);
        }
    }
    for (uint32_t i = 0; i < ExtraPlayers(); ++i) {
        for (uint32_t sub = 0; sub < 2; ++sub) {
            f(g_team.player[i].button[sub], sub);
        }
    }
}
void SetDriversHidden(uint32_t page, bool hidden) {
    const uint32_t models = Memory::Read32(page + kTeamPageModels);
    for (uint32_t p = 0; p < kNativeLocals && IsGuestPointer(models); ++p) {
        mkw::ui::UIControl(models + p * kDriverModelSize).Hidden().Set(hidden ? 1u : 0u);
    }
    for (uint32_t i = 0; i < ExtraPlayers(); ++i) {
        if (IsGuestPointer(g_team.player[i].model)) {
            mkw::ui::UIControl(g_team.player[i].model).Hidden().Set(hidden ? 1u : 0u);
        }
    }
}
void SetTitle(CpuContext* ctx, uint32_t message) {
    if (!IsGuestPointer(g_screens.title) || message == 0) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = g_screens.title;
    ctx->gpr[4] = message;
    ctx->gpr[5] = 0;
    MKW_GUEST_NEXT(807E987C)(ctx); // CtrlMenuPageTitleText::SetMessage (past our wrapper below: it ignores our messages)
    *ctx = saved;
}
} // namespace

namespace {
bool ScreensMode() { return g_screens.mode; }
uint32_t TeamCap() { return g_screens.mode ? DisplayCells() : kTeamMax; }

// Before the page's OnActivate / OnResume (which start players 1-4 on SectionParams +372): their display in screens
// mode (their team starts saved first), else their own team starts back.
// (Both places the game may start them from: SectionParams +372 and the menu racers' team.)
void PutTeamStarts(const std::array<uint32_t, kNativeLocals>& teams, const std::array<uint32_t, kNativeLocals>& racers) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    for (uint32_t p = 0; p < kNativeLocals; ++p) {
        if (params.Valid()) {
            params.Team(p).Set(teams[p]);
        }
        if (menu.Valid()) {
            menu.Player(p).Team().Set(racers[p]);
        }
    }
}
void ScreensBeforeActivate() {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    if (!params.Valid() || !menu.Valid()) {
        return;
    }
    if (g_screens.mode) {
        if (!g_screens.teamsSaved) {
            for (uint32_t p = 0; p < kNativeLocals; ++p) {
                g_screens.teams[p] = params.Team(p).Get();
                g_screens.racerTeams[p] = menu.Player(p).Team().Get();
            }
            g_screens.teamsSaved = true;
        }
        std::array<uint32_t, kNativeLocals> starts{};
        for (uint32_t p = 0; p < kNativeLocals; ++p) {
            starts[p] = StartDisplay(p);
        }
        PutTeamStarts(starts, starts);
    } else if (g_screens.teamsSaved) {
        // Saved before the game's first team page of the section when Screen Settings came first: the game hadn't given
        // the menu racers 1-4 their starts yet (0 0 0 0, though SectionParams had 0 1 0 1), and putting those back
        // started players 1-4 all on one team, which the game refuses ("All players are on the same team", a loop with
        // test pads). Alike starts get the game's alternating ones (red, blue, red, blue, as on a first visit).
        auto teams = g_screens.teams;
        auto racers = g_screens.racerTeams;
        const auto alike = [](const std::array<uint32_t, kNativeLocals>& t) {
            return std::all_of(t.begin(), t.end(), [&](uint32_t v) { return v == t[0]; });
        };
        for (auto* t : {&teams, &racers}) {
            if (alike(*t)) {
                for (uint32_t p = 0; p < kNativeLocals; ++p) {
                    (*t)[p] = p & 1u;
                }
            }
        }
        PutTeamStarts(teams, racers);
        g_screens.teamsSaved = false;
    }
}

// After the page's OnActivate / OnResume: Screen Settings' starts for players 5-N, words and hidden drivers; or, as the
// team page again, its own words and drivers back.
void ScreensAfterActivate(CpuContext* ctx, uint32_t page) {
    if (!g_screens.mode) {
        if (g_screens.wordsChanged) {
            ForEachTeamButton(page, [&](uint32_t button, uint32_t sub) {
                SetButtonWords(ctx, button, sub == 0 ? kTeamBlueMessage : kTeamRedMessage);
                SetFlagShown(ctx, button, true);
            });
            SetTitle(ctx, g_screens.titleMessage);
            SetDriversHidden(page, false);
            g_screens.wordsChanged = false;
        }
        return;
    }
    for (uint32_t i = 0; i < ExtraPlayers(); ++i) {
        TeamPlayer& tp = g_team.player[i];
        tp.hover = StartDisplay(kNativeLocals + i);
        tp.shown = -1;
        ResetExtraSlot(tp.slot);
        for (uint32_t sub = 0; sub < 2; ++sub) {
            if (IsGuestPointer(tp.button[sub])) {
                PlaySelectAnim(ctx, tp.button[sub], 0); // Free
                Memory::Write8(tp.button[sub] + 128, 0);
            }
        }
    }
    const uint32_t words[kMaxDisplays] = {EightViewCustomMessage(kTeamRedMessage, "Screen 1"),
                                          EightViewCustomMessage(kTeamRedMessage, "Screen 2")};
    ForEachTeamButton(page, [&](uint32_t button, uint32_t sub) {
        SetButtonWords(ctx, button, words[sub]);
        SetFlagShown(ctx, button, false);
    });
    g_screens.backTicks = 0;
    SetTitle(ctx, EightViewCustomMessage(g_screens.titleMessage != 0 ? g_screens.titleMessage : kTeamRedMessage, "Screen Settings"));
    SetDriversHidden(page, true);
    g_screens.wordsChanged = true;
    char starts[kMaxLocals * 2 + 1] = {};
    for (uint32_t p = 0; p < PagePlayers() && p < kMaxLocals; ++p) {
        starts[p * 2] = static_cast<char>('1' + StartDisplay(p));
        starts[p * 2 + 1] = ' ';
    }
    RT_LOGF("eight-view", "screen settings: shown for players 1-%u, %u a screen at most; they start on %s%c", PagePlayers(),
            DisplayCells(), starts, 10);
}

// Everyone has picked: the displays chosen. Players 1-4's are their menu racers' teams (the page writes them at the
// pick: 0 the first button); players 5-N move off a display with more players than cells, the last of them first.
void ScreensCommit(CpuContext* ctx) {
    (void)ctx;
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    std::array<int8_t, kMaxLocals> display{};
    display.fill(-1);
    for (uint32_t p = 0; p < kNativeLocals; ++p) {
        display[p] = static_cast<int8_t>(menu.Valid() && menu.Player(p).Team().Get() == 1 ? 1 : 0);
    }
    for (uint32_t i = 0; i < ExtraPlayers() && kNativeLocals + i < kMaxLocals; ++i) {
        display[kNativeLocals + i] = static_cast<int8_t>(g_team.player[i].hover & 1u);
    }
    for (uint32_t d = 0; d < kMaxDisplays; ++d) {
        uint32_t on = 0;
        for (uint32_t p = 0; p < PagePlayers(); ++p) {
            on += display[p] == static_cast<int8_t>(d) ? 1u : 0u;
        }
        for (int32_t p = static_cast<int32_t>(PagePlayers()) - 1; p >= static_cast<int32_t>(kNativeLocals) && on > DisplayCells(); --p) {
            if (display[static_cast<uint32_t>(p)] == static_cast<int8_t>(d)) {
                display[static_cast<uint32_t>(p)] = static_cast<int8_t>(d ^ 1u);
                --on;
                RT_LOGF("eight-view", "screen settings: screen %u would have more than %u players; player %d moves%c", d + 1,
                        DisplayCells(), p + 1, 10);
            }
        }
    }
    g_screenSettings.display = display;
    g_screenSettings.chosen = true;
    char text[kMaxLocals * 2 + 1] = {};
    for (uint32_t p = 0; p < PagePlayers(); ++p) {
        text[p * 2] = static_cast<char>('1' + display[p]);
        text[p * 2 + 1] = ' ';
    }
    RT_LOGF("eight-view", "screen settings: players 1-%u on screens %s%c", PagePlayers(), text, 10);
}

// Once a menu frame (menu_extra_players.part.h): with Screen Settings in the flow, the menu scenario's ModeFlags while
// the course select (111) or Start Race (75) is the top page, for ScreensForget.
void ScreensNoteRaceFlags() {
    if (g_screens.after == 0) {
        return;
    }
    const uint32_t top = mkw::SectionMgr::Get().Section().TopPage();
    const uint32_t id = IsGuestPointer(top) ? Memory::Read32(top + 4) : 0;
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    if ((id == 111 || id == 75) && menu.Valid()) {
        g_screens.raceFlags = menu.Settings().ModeFlags().Get();
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            g_screens.raceTeams[r] = menu.Player(r).Team().Get();
        }
        g_screens.raceFlagsSeen = true;
    }
}

void ScreensNextPage(CpuContext* ctx) {
    if (g_screens.after != 0) {
        ctx->gpr[4] = g_screens.after;
    }
}

void ScreensForget() {
    // The section's pages go (SectionMgr::ExitSection); players 1-4's team starts back if Screen Settings had them.
    if (g_screens.teamsSaved) {
        PutTeamStarts(g_screens.teams, g_screens.racerTeams);
    }
    // The race's teams. With Screen Settings in the flow, Start Race's OK brings VS / Battle (page 128) up once more
    // before the section ends (without it, the model page 127), and that page clears the menu scenario's teams bit and
    // the racers' teams: the race came out with no teams (racers all team 2, doc 92 7.10). Racedata::InitRace copies
    // the menu scenario after this, so both as they were on Courses / Start Race go back.
    constexpr uint32_t kTeams = mkw::Settings::kModeFlagTeams;
    const mkw::RaceScenario menu = mkw::Racedata::Get().Menu();
    if (g_screens.raceFlagsSeen && (g_screens.raceFlags & kTeams) != 0 && menu.Valid() &&
        (menu.Settings().ModeFlags().Get() & kTeams) == 0) {
        menu.Settings().ModeFlags().Set(menu.Settings().ModeFlags().Get() | kTeams);
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            menu.Player(r).Team().Set(g_screens.raceTeams[r]);
        }
        RT_LOGF("eight-view", "screen settings: the race's teams back (VS / Battle cleared them after Start Race)%c", 10);
    }
    g_screens = {};
}
// From RegisteredPads' update (menu_texts.part.h): after the test B, OK on ConfirmPads again once it has been up a
// second: Screen Settings should come back (the log's "shown for players" a second time). Only player 1's A presses
// it and port 1's walk has ended, so the OK handler (through its hook) with the first OK's button and player. (Ending
// the page as TestJumpFromConfirmPads does left the controller grid drawn over Screen Settings: the handler does more.)
void ScreensTestOkAfterBack(CpuContext* ctx) {
    if (!g_screens.testBack || !g_screens.backDone || g_screens.mode) {
        return;
    }
    const uint32_t confirm = mkw::SectionMgr::Get().Section().Page(mkw::page::kConfirmPads);
    if (!IsGuestPointer(confirm) || Memory::Read32(confirm + kPageState) != 4) {
        g_screens.okTicks = 0;
        return;
    }
    if (++g_screens.okTicks == 60 && Memory::Read8(confirm + kPageEndRequested) == 0 && IsGuestPointer(g_confirmOkButton)) {
        RT_LOGF("eight-view", "screen settings: test: OK on Controller Registration again (next page field %d)%c",
                static_cast<int32_t>(Memory::Read32(confirm + 3264)), 10);
        const CpuContext saved = *ctx;
        ctx->gpr[3] = confirm;
        ctx->gpr[4] = g_confirmOkButton;
        ctx->gpr[5] = g_confirmOkPlayer;
        ConfirmPads_OnOkButtonClick_80605260(ctx);
        *ctx = saved;
    }
}
} // namespace
extern "C" void MultiTeamSelect_OnBackPress_8084cc24(CpuContext* ctx);
namespace {
// From the team page's update, in screens mode: MKW_TEST_SCREEN_CHOICE's 'b' (test): player 1's B, once, two seconds
// after the page shows: MultiTeamSelect::OnBackPress(page, player 0) (USA 0x80857408), the handler B reaches (the
// stand-ins can't press for player 1).
void ScreensTestBack(CpuContext* ctx, uint32_t page) {
    if (!g_screens.mode || !g_screens.testBack || g_screens.backDone || ++g_screens.backTicks < 120) {
        return;
    }
    g_screens.backDone = true;
    RT_LOGF("eight-view", "screen settings: test: player 1 presses B%c", 10);
    const CpuContext saved = *ctx;
    ctx->gpr[3] = page;
    ctx->gpr[4] = 0;
    MultiTeamSelect_OnBackPress_8084cc24(ctx);
    *ctx = saved;
}

} // namespace

// Screen Settings comes up next, then the page `after` (How many screens?'s Two Screens: menu_screen_count.part.h).
void ScreensEnter(uint32_t after) {
    g_screens.after = after;
    g_screens.mode = true;
}
bool ScreenCountAfterOk(uint32_t confirm); // menu_screen_count.part.h

// Controller Registration's OK (menu_texts.part.h, after the game's): the page it goes on to becomes Screen Settings,
// or, with no MKW_DUAL_DISPLAY=1, asks how many screens first (menu_screen_count.part.h).
void EightViewMenuScreenSettingsAfterOk(uint32_t confirm) {
    constexpr uint32_t kConfirmNext = 3264; // Pages::ConfirmPads: the page it goes on to (menu_texts.part.h)
    if (ScreenCountAfterOk(confirm)) {
        return;
    }
    // (MKW_DUAL_DISPLAY=1: Controller Registration was Screen Settings itself, menu_screen_panels.part.h. The team page's
    // screens mode below is no longer entered; it goes with the next clean-up.)
    if (ScreenSettingsPossible()) {
        return;
    }
    const char* dual = EnvSwitches::Get("MKW_DUAL_DISPLAY");
    if (!IsGuestPointer(confirm) || !ScreenSettingsWanted() || dual == nullptr || std::strcmp(dual, "1") != 0) {
        return;
    }
    const uint32_t next = Memory::Read32(confirm + kConfirmNext);
    if (next == mkw::page::kMultiTeamSelect && !g_screens.mode && g_screens.after != 0) {
        // OK again after backing out of Screen Settings: the field still holds the team page we wrote; back on.
        g_screens.mode = true;
        RT_LOGF("eight-view", "screen settings: Controller Registration goes on to Screen Settings again, then page %u%c",
                g_screens.after, 10);
        return;
    }
    if (next == mkw::page::kMultiTeamSelect || next == 98 || next == 0) {
        return; // (98: back to the join screen for a player still missing)
    }
    // -1: the page's own way on, VS / Battle (page 128), as every menu boot shows ("page 100: A", "page 128 up").
    constexpr uint32_t kVsBattlePage = 128;
    g_screens.after = next == 0xFFFFFFFFu ? kVsBattlePage : next;
    g_screens.mode = true;
    Memory::Write32(confirm + kConfirmNext, mkw::page::kMultiTeamSelect);
    RT_LOGF("eight-view", "screen settings: Controller Registration goes on to Screen Settings, then page %u%c", g_screens.after, 10);
}

// Menu::LoadNextPageById / WithDelayById / ChangeSectionById (eight_view_picks.cpp, first): a page loading the team
// page is the team flow (the character select's way on), so the page is the team page again.
bool EightViewMenuScreenSettingsRoute(CpuContext* ctx) {
    if (ctx->gpr[4] == mkw::page::kMultiTeamSelect && g_screens.mode && ctx->gpr[3] != g_team.page) {
        g_screens.mode = false;
        RT_LOGF("eight-view", "screen settings: the team page is the team page again%c", 10);
    }
    return false;
}

// Pages::MultiTeamSelect::OnBackPress(page, player) (USA 0x80857408): player 1's B on Screen Settings leaves it for
// Controller Registration (ConfirmPads' OK / Change), out of screens mode; the players' team starts come back on the team
// page's next showing. Other players' B (their pick undone) and the team page's are the game's.
extern "C" void MultiTeamSelect_OnBackPress_8084cc24(CpuContext* ctx) {
    if (!g_screens.mode || ctx->gpr[3] != g_team.page || ctx->gpr[4] != 0) {
        MKW_GUEST_NEXT(8084CC24)(ctx);
        return;
    }
    // (The game's own back from the team page goes on to VS / Battle, 128, the page after; not through
    // LoadPrevPage(WithDelay)ById by that id, nor from a page field: +0x678, the page it came from, holds 100.)
    g_screens.mode = false;
    const CpuContext saved = *ctx;
    // The controller grid's page, Pages::RegisteredPads (menu_texts.part.h's g_connect.page): its OnActivate puts
    // ConfirmPads' OK / Revise on it as a layer. Loaded alone, ConfirmPads (100) came back with no grid, and through
    // RegisterPad (98) the same: both are layers on RegisteredPads.
    const uint32_t padsPage = IsGuestPointer(g_connect.page) ? Memory::Read32(g_connect.page + 4) : 0u;
    ctx->gpr[4] = padsPage != 0 && padsPage < 0x100u ? padsPage : mkw::page::kConfirmPads;
    ctx->fpr[1].d = 0.0; // delay
    MKW_GUEST_FUNC(80837830)(ctx); // Pages::Menu::LoadPrevPageWithDelayById(page, id, delay) (USA 0x8081F938)
    // The back sound (6, as B everywhere in the menus; Page::PlaySound(page, sound, player -1)).
    ctx->gpr[3] = saved.gpr[3];
    ctx->gpr[4] = 6;
    ctx->gpr[5] = 0xFFFFFFFFu;
    MKW_GUEST_FUNC(80602CF8)(ctx);
    *ctx = saved;
    g_screens.backTo = padsPage;
    RT_LOGF("eight-view", "screen settings: player 1 backs out to Controller Registration (page %u); the team page is the "
                          "team page again%c", g_screens.backTo, 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x8084CC24, MultiTeamSelect_OnBackPress_8084cc24, "MultiTeamSelect_OnBackPress_8084cc24");

// CtrlMenuPageTitleText::SetMessage(control, message, info): the team page's title control and message, noted while
// the page is built or shown.
extern "C" void CtrlMenuPageTitleText_SetMessage_807e987c(CpuContext* ctx) {
    if (ctx->gpr[4] < kCustomMessageBase) {
        EightViewNoteTitle(ctx->gpr[3], ctx->gpr[4]); // (any page's: menu_extra_players.part.h, the per-TV titles)
    }
    if (g_teamTitleWatch && ctx->gpr[4] < kCustomMessageBase) { // (the game's, not one of ours)
        g_screens.title = ctx->gpr[3];
        g_screens.titleMessage = ctx->gpr[4];
    }
    MKW_GUEST_NEXT(807E987C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x807E987C, CtrlMenuPageTitleText_SetMessage_807e987c, "CtrlMenuPageTitleText_SetMessage_807e987c");

// The character's team voice when players 1-4 pick a team (USA 0x80863FB8(soundMgr, player, team), from
// MultiTeamSelect::OnButtonClick): Screen Settings' buttons are screens, so no "Red team!" there.
extern "C" void MenuSound_PlayTeamVoice_80868a3c(CpuContext* ctx) {
    if (g_screens.mode && IsGuestPointer(g_team.page)) {
        static bool s_logged = false;
        if (!s_logged) {
            s_logged = true;
            RT_LOGF("eight-view", "screen settings: no team voice on a screen pick%c", 10);
        }
        return;
    }
    MKW_GUEST_NEXT(80868A3C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80868A3C, MenuSound_PlayTeamVoice_80868a3c, "MenuSound_PlayTeamVoice_80868a3c");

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
