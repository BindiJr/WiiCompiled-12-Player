// Part of eight_view_menu.cpp (unity part: included once there, after menu_texts.part.h).
//
// Everyone drives the shared pages (doc 40 L7; the user's decision of Dec 12, 2026, doc 92 section 6 question 5).
//
// How the game decides who drives a page: each page keeps the players whose input it takes, a bit per player
// (Page +1728, GetPlayerBitfield; +1724 the active ones, GetActivePlayerBitfield), and its buttons take that mask
// (PushButton::SetPlayerBitfield). The pick pages (CharacterSelect, MultiKartSelect, MultiDriftSelect,
// MultiTeamSelect) set it to every menu player (their +1724), so players 1-4 each drive their own cursor there.
// The shared pages set it to player 1 alone (VSModeSelect, BattleModeSelect, MultiPlayer, MainMenu::OnInit write
// 1), and CupSelect, CourseSelect and VSSettings keep their constructor's player-1 value: on those, players 2-4
// press and nothing happens, in the game's own 2-4 player modes too.
//
// The shared pages have one cursor, player 1's. So on them, in a 5-12 player game, every joined player's
// controller drives that cursor: their buttons (A, B for back, the d-pad, Start) and stick, when player 1's is
// at rest, go into port 1's status in the pad read, before the game reads it. The game then takes the press as
// player 1's, through its own path. A 1-4 player game, the pick pages, the connect pages and the race are untouched.
bool EightViewRaceActive();       // eight_view_mode.cpp (pads.part.h)
bool EightViewPicksRoundActive(); // eight_view_picks.cpp: a round of its own is up

namespace {
// Page ids of the shared pages (Page +4): VS / Battle, Solo / Team Race, the VS rules, Check Teams, Balloon /
// Coin, the battle rules, Cups, Courses, the battle cups and arenas, and Pages::StartRace (A to start).
bool IsSharedPage(uint32_t id) {
    switch (id) {
    case 75:  // StartRace
    case 110: // CupSelect
    case 111: // CourseSelect
    case 114: // VSModeSelect (Solo / Team Race, Rules)
    case 115: // VSSettings (the rules)
    case 116: // VSTeamsView (Check Teams)
    case 117: // BattleModeSelect (Balloon / Coin)
    case 119: // BattleSettings (the battle rules)
    case 120: // BattleCupSelect
    case 121: // BattleStageSelect (arenas)
    case 128: // VS / Battle
        return true;
    default:
        return false;
    }
}
constexpr int kStickRest = 24; // a stick within this of the centre counts as at rest
uint32_t g_sharedLoggedPage = 0xFFFFFFFFu;
} // namespace

// Whether the top page is a shared page of a 5-12 player game's menus (boot_menu.cpp's test switch asks too).
bool EightViewSharedPageUp() {
    if (ExtraPlayers() == 0 || EightViewRaceActive() || EightViewPicksRoundActive()) {
        return false;
    }
    const uint32_t top = EightViewPads::TopPage();
    return IsGuestPointer(top) && IsSharedPage(Memory::Read32(top + 4));
}

// The pad read (input/pad.cpp, after EightViewRouteRead): players 2-12's input into port 1's on a shared page.
void EightViewSharedPagesRead(PADStatus* statuses) {
    if (!EightViewSharedPageUp()) {
        return;
    }
    uint32_t filled = 0;
    const uint32_t joined = JoinedPorts(filled);
    PADStatus& one = statuses[0];
    const bool stickFree = std::abs(one.stickX) < kStickRest && std::abs(one.stickY) < kStickRest;
    const uint32_t players = std::min<uint32_t>(kNativeLocals + ExtraPlayers(), PAD_MAX_CONTROLLERS);
    for (uint32_t p = 1; p < players; ++p) {
        const PADStatus& s = statuses[p];
        if (s.err != PAD_ERR_NONE || !PortIsPlayer(p, joined)) {
            continue;
        }
        const uint16_t keys = s.button & (PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_START | PAD_BUTTON_UP | PAD_BUTTON_DOWN |
                                          PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
        const bool stick = std::abs(s.stickX) >= kStickRest || std::abs(s.stickY) >= kStickRest;
        if (keys == 0 && !stick) {
            continue;
        }
        one.button |= keys;
        if (stick && stickFree) {
            one.stickX = s.stickX;
            one.stickY = s.stickY;
        }
        if (one.err != PAD_ERR_NONE) {
            continue; // (player 1's controller is gone: the game shows its reconnect screen; nothing to drive)
        }
        const uint32_t page = Memory::Read32(EightViewPads::TopPage() + 4);
        if (keys != 0 && page != g_sharedLoggedPage) {
            g_sharedLoggedPage = page;
            RT_LOGF("eight-view", "menu: shared page %u: player %u's press (buttons %04X) drives it%c", page, p + 1, keys, 10);
        }
    }
}
