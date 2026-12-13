// Part of eight_view_menu.cpp: "How many screens?" (docs/8-player/92-two-screen-menus.md section 2 step 3, 7.12).
// Included once from eight_view_menu.cpp, after menu_screen_settings.part.h. Not a standalone header.
//
// A 5-12 player game with a second display connected (or F10's two-screen preview on) asks, right after Controller
// Registration, whether the race goes on two TVs or one (user, Dec 13: "Build it as drawn", a1-how-many-screens).
// The page is the game's own VS / Battle page (Pages::MultiPlayer, 128, the page Controller Registration goes on to)
// in a "screens" mode: its two picture buttons read "Two Screens" and "One Screen", the title "Multiplayer (NP)",
// and the bottom band says what each does. Two Screens goes on to Screen Settings (menu_screen_settings.part.h) and
// the two-display race; One Screen brings the page back as VS / Battle and the race is today's one picture on the
// first display. B is the page's own: back to Controller Registration. The choice holds for the session and is the
// button highlighted when the page comes back. MKW_DUAL_DISPLAY=1 (test override) skips the page: two screens.
namespace {

constexpr uint32_t kMultiPlayerPage = 128;     // Pages::MultiPlayer (VS / Battle)
constexpr uint32_t kMultiPlayerInstruction = 700; // Pages::MultiPlayer: CtrlMenuInstructionText* (OnExternalButtonSelect)
constexpr uint32_t kMultiButtonId = 576;       // PushButton: id (0 VS, 1 Battle; main_menu.part.h kPushButtonId)
constexpr uint32_t kVsMessage = 3002;          // button/ctrl/MultiTop.brctr: ButtonVS's and ButtonBT's words
constexpr uint32_t kBattleMessage = 3003;
constexpr uint32_t kTwoScreensButton = 0;      // the top button (VS's place)
constexpr uint32_t kOneScreenButton = 1;       // the lower one (Battle's)

struct ScreenCount {
    bool mode = false;          // page 128 is "How many screens?" now
    int32_t choice = -1;        // this session: 0 Two Screens, 1 One Screen, -1 not asked yet
    bool wordsChanged = false;  // the page shows our words
    bool selectVs = false;      // One Screen picked: VS / Battle opens on VS
    std::array<uint32_t, 2> buttons{}; // the page's two picture buttons (ids 0, 1)
    uint32_t page = 0;
    // MKW_TEST_SCREEN_COUNT=1 / 2 (test switch): One Screen / Two Screens is picked on the page, after the cursor
    // has been on each button in turn (for captures of both highlights).
    int32_t testPick = -2;      // -2 not read yet, -1 none
    uint32_t ticks = 0;
    bool testDone = false;
};
ScreenCount g_count;

int32_t TestScreenCount() {
    if (g_count.testPick == -2) {
        const char* v = EnvSwitches::Get("MKW_TEST_SCREEN_COUNT");
        g_count.testPick = v != nullptr && (*v == '1' || *v == '2') ? (*v == '2' ? static_cast<int32_t>(kTwoScreensButton)
                                                                                 : static_cast<int32_t>(kOneScreenButton))
                                                                    : -1;
    }
    return g_count.testPick;
}

bool DualDisplaySwitch() {
    const char* dual = EnvSwitches::Get("MKW_DUAL_DISPLAY");
    return dual != nullptr && std::strcmp(dual, "1") == 0;
}

// The page is wanted: a 5-12 player game that could have Screen Settings, with a second display or the preview,
// and no MKW_DUAL_DISPLAY=1 (which goes straight to Screen Settings, as before the page).
bool ScreenCountWanted() {
    return !DualDisplaySwitch() && ScreenSettingsPossible() && (EightPlayerSettingTwoScreenPreview() || DisplayCount() >= 2);
}

// The page's two picture buttons: its controls whose root holds "pause_w_fade_n" > "touch" wider than the Back
// button's (450 against 157, common_w132_movie_button_multi), by their ids.
void FindCountButtons(uint32_t page) {
    g_count.buttons = {};
    g_count.page = page;
    const uint32_t group = page + 36; // Page: ControlGroup (divider.part.h kPageControls)
    const uint32_t controls = Memory::Read32(group), count = Memory::Read32(group + 0x10);
    for (uint32_t k = 0; IsGuestPointer(controls) && k < count && k < 64; ++k) {
        const uint32_t control = Memory::Read32(controls + k * 4);
        const uint32_t root = IsGuestPointer(control) ? Memory::Read32(control + 0xBC) : 0;
        const uint32_t fade = IsGuestPointer(root) ? ev::FindChildPane(root, "pause_w_fade_n") : 0;
        const uint32_t touch = fade != 0 ? ev::FindChildPane(fade, "touch") : 0;
        if (touch == 0 || mkw::ui::Pane(touch).Width().Get() < 300.0f) {
            continue;
        }
        const uint32_t id = Memory::Read32(control + kMultiButtonId);
        if (id < g_count.buttons.size()) {
            g_count.buttons[id] = control;
        }
    }
}

void SetControlMessage(CpuContext* ctx, uint32_t control, uint32_t message) {
    if (!IsGuestPointer(control)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    ctx->gpr[4] = message;
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
    *ctx = saved;
}

// PushButton::SelectInitial(button, player): the cursor of player 1 on the button.
void SelectButton(CpuContext* ctx, uint32_t button) {
    if (!IsGuestPointer(button)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = button;
    ctx->gpr[4] = 0;
    MKW_GUEST_FUNC(805BDAF0)(ctx); // PushButton::SelectInitial
    *ctx = saved;
}

// The bottom band for a button (CtrlMenuInstructionText::SetMessage(control, message, info)).
void SetCountHint(CpuContext* ctx, uint32_t page, uint32_t id) {
    const uint32_t control = Memory::Read32(page + kMultiPlayerInstruction);
    if (!IsGuestPointer(control)) {
        return;
    }
    const uint32_t players = PagePlayers();
    char text[96];
    if (id == kTwoScreensButton) {
        const uint32_t first = (players + 1) / 2, second = players / 2;
        if (first == second) {
            std::snprintf(text, sizeof(text), "Players split across two TVs, %u on each.", first);
        } else {
            std::snprintf(text, sizeof(text), "Players split across two TVs, %u and %u.", first, second);
        }
    } else {
        std::snprintf(text, sizeof(text), "All %u players on this TV.", players);
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    ctx->gpr[4] = EightViewCustomMessage(kInstructionStyleMessage, text);
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(807E9A38)(ctx); // CtrlMenuInstructionText::SetMessage
    *ctx = saved;
}

void SetCountWords(CpuContext* ctx, uint32_t page, bool ours) {
    const uint32_t title = PageTitleControl(page);
    const uint32_t gameTitle = TitleMessageOf(title);
    if (ours) {
        SetControlMessage(ctx, g_count.buttons[kTwoScreensButton], EightViewCustomMessage(kVsMessage, "Two Screens"));
        SetControlMessage(ctx, g_count.buttons[kOneScreenButton], EightViewCustomMessage(kVsMessage, "One Screen"));
        if (title != 0 && gameTitle != 0) {
            char text[32];
            std::snprintf(text, sizeof(text), "Multiplayer (%uP)", PagePlayers());
            SetTitleMessage(ctx, title, EightViewCustomMessage(gameTitle, text));
        }
    } else {
        SetControlMessage(ctx, g_count.buttons[kTwoScreensButton], kVsMessage);
        SetControlMessage(ctx, g_count.buttons[kOneScreenButton], kBattleMessage);
        if (title != 0 && gameTitle != 0) {
            SetTitleMessage(ctx, title, gameTitle);
        }
    }
    g_count.wordsChanged = ours;
}

} // namespace

// The race's screens this session (screens.part.h DualDisplay): 1 two displays, 0 one, -1 the page never asked (the
// F10 preview then decides, as before the page).
int32_t EightViewTwoScreensChosen() {
    if (DualDisplaySwitch()) {
        return 1;
    }
    return g_count.choice < 0 ? -1 : (g_count.choice == static_cast<int32_t>(kTwoScreensButton) ? 1 : 0);
}

// Controller Registration's OK (menu_screen_settings.part.h EightViewMenuScreenSettingsAfterOk, first): the page it
// goes on to, VS / Battle, asks how many screens. True when it will.
bool ScreenCountAfterOk(uint32_t confirm) {
    constexpr uint32_t kConfirmNext = 3264; // Pages::ConfirmPads: the page it goes on to
    if (!IsGuestPointer(confirm) || !ScreenCountWanted()) {
        return false;
    }
    const uint32_t next = Memory::Read32(confirm + kConfirmNext);
    if (next != 0xFFFFFFFFu && next != kMultiPlayerPage) {
        return false; // (98: back to the join screen for a player still missing)
    }
    g_count.mode = true;
    g_count.ticks = 0;
    RT_LOGF("eight-view", "screen count: Controller Registration goes on to How many screens? (players %u)%c", PagePlayers(), 10);
    return true;
}

// Pages::MultiPlayer::OnActivate(page) (USA 0x8082DD9C): the page's words for its mode, and the cursor on the last
// choice.
extern "C" void MultiPlayer_OnActivate_8084d3b0(CpuContext* ctx) {
    const uint32_t page = ctx->gpr[3];
    MKW_GUEST_NEXT(8084D3B0)(ctx);
    if (!g_count.mode && !g_count.wordsChanged && !g_count.selectVs) {
        return;
    }
    FindCountButtons(page);
    if (g_count.mode) {
        SetCountWords(ctx, page, true);
        const uint32_t id = g_count.choice == static_cast<int32_t>(kOneScreenButton) ? kOneScreenButton : kTwoScreensButton;
        SelectButton(ctx, g_count.buttons[id]);
        SetCountHint(ctx, page, id);
        g_count.ticks = 0;
        RT_LOGF("eight-view", "screen count: How many screens? shown, cursor on %s%c",
                id == kTwoScreensButton ? "Two Screens" : "One Screen", 10);
        return;
    }
    if (g_count.wordsChanged) {
        SetCountWords(ctx, page, false);
    }
    if (g_count.selectVs) {
        g_count.selectVs = false;
        SelectButton(ctx, g_count.buttons[0]);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8084D3B0, MultiPlayer_OnActivate_8084d3b0, "MultiPlayer_OnActivate_8084d3b0");

// Pages::MultiPlayer::OnExternalButtonSelect(page, button, player) (USA 0x8082E0E8): the bottom band.
extern "C" void MultiPlayer_OnExternalButtonSelect_8084d6fc(CpuContext* ctx) {
    const uint32_t page = ctx->gpr[3], button = ctx->gpr[4];
    MKW_GUEST_NEXT(8084D6FC)(ctx);
    if (g_count.mode && IsGuestPointer(button)) {
        const uint32_t id = Memory::Read32(button + kMultiButtonId);
        if (id == kTwoScreensButton || id == kOneScreenButton) {
            SetCountHint(ctx, page, id);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8084D6FC, MultiPlayer_OnExternalButtonSelect_8084d6fc, "MultiPlayer_OnExternalButtonSelect_8084d6fc");

namespace {
void ScreenCountPick(CpuContext* ctx, uint32_t page, uint32_t button, uint32_t id) {
    g_count.choice = static_cast<int32_t>(id);
    g_count.mode = false;
    const CpuContext saved = *ctx;
    if (id == kTwoScreensButton) {
        RT_LOGF("eight-view", "screen count: Two Screens; on to Screen Settings%c", 10);
        ScreensEnter(kMultiPlayerPage);
        ctx->gpr[3] = page;
        ctx->gpr[4] = mkw::page::kMultiTeamSelect;
        ctx->gpr[5] = button;
        MKW_GUEST_FUNC(80837720)(ctx); // Menu::LoadNextPageById (base: past the route hook, which would end screens mode)
    } else {
        RT_LOGF("eight-view", "screen count: One Screen; the page is VS / Battle again%c", 10);
        g_count.selectVs = true;
        ctx->gpr[3] = page;
        ctx->gpr[4] = kMultiPlayerPage;
        ctx->gpr[5] = button;
        MKW_GUEST_FUNC(80837720)(ctx); // Menu::LoadNextPageById: the same page, activated again
    }
    *ctx = saved; // (the button plays its own OK sound, as for the page's own picks)
}
} // namespace

// Pages::MultiPlayer::OnButtonClick(page, button, player) (USA 0x8082DEC8): in screens mode, the two buttons pick.
extern "C" void MultiPlayer_OnButtonClick_8084d4dc(CpuContext* ctx) {
    const uint32_t page = ctx->gpr[3], button = ctx->gpr[4];
    const uint32_t id = IsGuestPointer(button) ? Memory::Read32(button + kMultiButtonId) : 0xFFFFFFFFu;
    if (!g_count.mode || (id != kTwoScreensButton && id != kOneScreenButton)) {
        MKW_GUEST_NEXT(8084D4DC)(ctx);
        return;
    }
    if (TestScreenCount() >= 0 && !g_count.testDone) {
        return; // (test: the menu boot's A waits for MKW_TEST_SCREEN_COUNT's walk)
    }
    ScreenCountPick(ctx, page, button, id);
}
REGISTER_NATIVE_WRAPPER_AS(0x8084D4DC, MultiPlayer_OnButtonClick_8084d4dc, "MultiPlayer_OnButtonClick_8084d4dc");

// Pages::MultiPlayer::AfterControlUpdate(page) (USA 0x8082DEC4): MKW_TEST_SCREEN_COUNT's walk, once: the cursor on the
// other button at 1.5 s, back at 3 s, the pick at 4 s.
extern "C" void MultiPlayer_AfterControlUpdate_8084d4d8(CpuContext* ctx) {
    MKW_GUEST_NEXT(8084D4D8)(ctx);
    if (!g_count.mode || g_count.testDone || TestScreenCount() < 0) {
        return;
    }
    const uint32_t page = ctx->gpr[3];
    const uint32_t pick = static_cast<uint32_t>(TestScreenCount());
    const uint32_t other = pick ^ 1u;
    ++g_count.ticks;
    if (g_count.ticks == 90 || g_count.ticks == 180) {
        const uint32_t id = g_count.ticks == 90 ? other : pick;
        SelectButton(ctx, g_count.buttons[id]);
        SetCountHint(ctx, page, id);
        RT_LOGF("eight-view", "screen count: test: cursor on %s%c", id == kTwoScreensButton ? "Two Screens" : "One Screen", 10);
    } else if (g_count.ticks == 240 && IsGuestPointer(g_count.buttons[pick])) {
        g_count.testDone = true;
        RT_LOGF("eight-view", "screen count: test: A on %s%c", pick == kTwoScreensButton ? "Two Screens" : "One Screen", 10);
        ScreenCountPick(ctx, page, g_count.buttons[pick], pick);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8084D4D8, MultiPlayer_AfterControlUpdate_8084d4d8, "MultiPlayer_AfterControlUpdate_8084d4d8");

namespace {
// The section's pages go: the page is VS / Battle again (the choice stays for the session).
void ScreenCountForget() {
    const int32_t choice = g_count.choice;
    const int32_t testPick = g_count.testPick;
    const bool testDone = g_count.testDone;
    g_count = {};
    g_count.choice = choice;
    g_count.testPick = testPick;
    g_count.testDone = testDone;
}
} // namespace
