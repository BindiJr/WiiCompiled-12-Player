// Part of eight_view_menu.cpp (unity part: included once there, after menu_texts.part.h).
//
// Everyone drives the shared pages (doc 40 L7, doc 96; the user's decision of Dec 12, 2026, doc 92 section 6
// question 5): in a 5-12 player game, any joined player moves the cursor on VS / Battle, the rules, Cups,
// Courses and the like, and chooses or goes back, not only player 1.
//
// How the game decides who drives a page: Pages::Menu::OnControlsInitialized hands the page's player mask (the
// page's GetPlayerBitfield, vtable +104) to its ControlsManipulatorManager (+4) and its buttons. Each player in
// the mask gets a cursor of their own, read each frame in ControlsManipulatorManager::CheckActions from SectionPad
// slot p's ControllerHolder (the holder reads that player's controller; a press is the holder's own new-vs-last
// input). The pick pages take every menu player (a cursor each); the shared pages take player 1 alone (mask 1),
// so in the game's own 2-4 player modes players 2-4 can't drive them.
//
// The shared pages keep their one cursor (player 1's). While CheckActions runs on a shared page of a 5-12 player
// game, player 1's holder is swapped for the holder of the player who is pressing: SectionPad slot 2-4's for
// players 2-4 (the game's own), and for players 5-12 a menu controller and holder each (eight_view_picks.cpp),
// updated with the game's own holder update while a shared page is up. The cursor, its sounds, Back and the
// page's handlers are the game's; nothing is merged into a pad status. Player 1 comes first; a player keeps the
// cursor while they hold an input, then it is free for the next one.
#include <cmath>

bool EightViewRaceActive();       // eight_view_mode.cpp (pads.part.h)
bool EightViewPicksRoundActive(); // eight_view_picks.cpp: a round of its own is up
bool EightViewMenuExtraController(CpuContext* ctx, uint32_t extra, uint32_t* controller, uint32_t* holder); // eight_view_picks.cpp
int32_t EightViewUpdateExtraController(CpuContext* ctx, uint32_t padIndex, uint32_t controller, uint32_t holder,
                                       uint32_t manager); // eight_view_mode.cpp (race_input.part.h)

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

constexpr int kStickRest = 24;         // a stick within this of the centre counts as at rest
constexpr uint32_t kFreshUpdates = 2;  // a holder updated this many times in a row on a shared page can drive
constexpr uint16_t kMenuButtons = PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_START | PAD_BUTTON_UP | PAD_BUTTON_DOWN |
                                  PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
struct SharedPages {
    std::array<bool, PAD_MAX_CONTROLLERS> input{};   // player p+1 holds a menu input (this pad read)
    std::array<uint32_t, kExtraLocals> fresh{};      // updates in a row of player 5+e's menu holder
    std::array<uint32_t, kExtraLocals> holder{};     // player 5+e's menu holder (0: none yet)
    uint32_t driver = 0;                             // the player (0-11) on the cursor
    uint32_t loggedPage = 0xFFFFFFFFu, loggedDriver = 0xFFFFFFFFu;
};
SharedPages g_shared;

uint32_t SectionPadAddress() {
    const uint32_t sectionMgr = Memory::Read32(MKW_GADDR(809C1E38));
    return IsGuestPointer(sectionMgr) ? sectionMgr + 0x34 : 0;
}

// SectionPad slot p's holder, as SectionPad::GetControllerHolder gives it (0 when the slot isn't in use or is
// waiting for its controller).
uint32_t SlotHolder(uint32_t sectionPad, uint32_t p) {
    const uint32_t slot = sectionPad + EightViewPads::kSectionPadSlots + p * 16;
    if (Memory::Read32(slot + 8) != 0 || Memory::Read32(slot + 0) != Memory::Read32(slot + 4)) {
        return 0;
    }
    return Memory::Read32(slot + 12);
}

// The page's ControlsManipulatorManager (Page vtable +112: GetManipulatorManager), or 0.
uint32_t PageManipulators(CpuContext* ctx, uint32_t page) {
    const uint32_t vtable = IsGuestPointer(page) ? Memory::Read32(page) : 0;
    const uint32_t fn = IsGuestPointer(vtable) ? Memory::Read32(vtable + 112) : 0;
    if (!IsGuestPointer(fn)) {
        return 0;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = page;
    ctx->gpr[12] = fn;
    ctx->ctr = fn;
    InvokeIndirectCpu(fn, ctx);
    const uint32_t cmm = ctx->gpr[3];
    *ctx = saved;
    return IsGuestPointer(cmm) ? cmm : 0;
}
} // namespace

// Whether the top page is a shared page of a 5-12 player game's menus (boot_menu.cpp's test switch asks too).
bool EightViewSharedPageUp() {
    if (ExtraPlayers() == 0 || EightViewRaceActive() || EightViewPicksRoundActive()) {
        return false;
    }
    const uint32_t top = EightViewPads::TopPage();
    return IsGuestPointer(top) && IsSharedPage(Memory::Read32(top + 4));
}

// The pad read (input/pad.cpp, after the join routing): which players hold a menu input. Reads only.
void EightViewPanelsRead(const PADStatus* statuses); // menu_screen_panels.part.h
void EightViewSharedPagesRead(const PADStatus* statuses) {
    EightViewPanelsRead(statuses); // Screen Settings: every player's own box
    g_shared.input = {};
    if (!EightViewSharedPageUp()) {
        return;
    }
    uint32_t filled = 0;
    const uint32_t joined = JoinedPorts(filled);
    const uint32_t players = std::min<uint32_t>(kNativeLocals + ExtraPlayers(), PAD_MAX_CONTROLLERS);
    for (uint32_t p = 0; p < players; ++p) {
        const PADStatus& s = statuses[p];
        if (s.err != PAD_ERR_NONE || (p > 0 && p < kNativeLocals && !PortIsPlayer(p, joined))) {
            continue;
        }
        g_shared.input[p] = (s.button & kMenuButtons) != 0 || std::abs(s.stickX) >= kStickRest ||
                            std::abs(s.stickY) >= kStickRest;
    }
}

// Input::Manager::Update (race_input.part.h, after the game's holders): players 5-12's menu holders read their
// controllers while a shared page is up, as the game's holders do every frame.
void EightViewSharedPagesAfterInputUpdate(CpuContext* ctx, uint32_t manager) {
    if (!EightViewSharedPageUp()) {
        g_shared.fresh = {};
        g_shared.driver = 0;
        return;
    }
    const bool slotLent = EightViewPads::SlotOwner() == EightViewPads::SlotUser::Menu;
    for (uint32_t e = 0; e < ExtraPlayers() && e < kExtraLocals; ++e) {
        uint32_t controller = 0, holder = 0;
        if (!EightViewMenuExtraJoined(e) || (slotLent && EightViewPads::SlotPad() == static_cast<int32_t>(e)) ||
            !EightViewMenuExtraController(ctx, e, &controller, &holder)) {
            g_shared.fresh[e] = 0; // (the reconnect screen updates a pad it waits for)
            continue;
        }
        g_shared.holder[e] = holder;
        const int32_t err = EightViewUpdateExtraController(ctx, e, controller, holder, manager);
        g_shared.fresh[e] = err == PAD_ERR_NONE ? std::min(g_shared.fresh[e] + 1, kFreshUpdates) : 0;
    }
}

namespace {
// The holder player p's input comes from on a shared page, or 0.
uint32_t DriverHolder(uint32_t sectionPad, uint32_t p) {
    if (p < kNativeLocals) {
        return SlotHolder(sectionPad, p);
    }
    const uint32_t e = p - kNativeLocals;
    return e < kExtraLocals && g_shared.fresh[e] >= kFreshUpdates ? g_shared.holder[e] : 0;
}
} // namespace

// ControlsManipulatorManager::CheckActions(manager): the cursors' input. On a shared page of a 5-12 player game
// (the page's manager, with player 1 alone in its mask), player 1's cursor reads the pressing player's holder.
// Needs the build shards generated with this hook (LocalBuild.ps1): it is reached through indirect dispatch.
extern "C" void ControlsManipulatorManager_CheckActions_805f0e94(CpuContext* ctx) {
    const uint32_t cmm = ctx->gpr[3];
    const uint32_t sectionPad = SectionPadAddress();
    uint32_t holder = 0;
    if (EightViewSharedPageUp() && IsGuestPointer(sectionPad) && Memory::Read32(cmm + 4) == 1 &&
        PageManipulators(ctx, EightViewPads::TopPage()) == cmm) {
        // Player 1 first; then whoever holds the cursor keeps it while they hold an input; then the next one.
        const uint32_t players = std::min<uint32_t>(kNativeLocals + ExtraPlayers(), PAD_MAX_CONTROLLERS);
        uint32_t driver = 0;
        if (!g_shared.input[0]) {
            if (g_shared.driver != 0 && g_shared.driver < players && g_shared.input[g_shared.driver] &&
                DriverHolder(sectionPad, g_shared.driver) != 0) {
                driver = g_shared.driver;
            } else {
                for (uint32_t p = 1; p < players && driver == 0; ++p) {
                    driver = g_shared.input[p] && DriverHolder(sectionPad, p) != 0 ? p : 0;
                }
            }
        }
        g_shared.driver = driver;
        holder = driver != 0 ? DriverHolder(sectionPad, driver) : 0;
        const uint32_t page = Memory::Read32(EightViewPads::TopPage() + 4);
        if (driver != 0 && (page != g_shared.loggedPage || driver != g_shared.loggedDriver)) {
            g_shared.loggedPage = page;
            g_shared.loggedDriver = driver;
            RT_LOGF("eight-view", "menu: shared page %u: player %u drives the cursor%c", page, driver + 1, 10);
        }
    }
    if (holder == 0) {
        MKW_GUEST_NEXT(805F0E94)(ctx);
        return;
    }
    // SectionPad slot 0's holder (+16), player 1's, is the pressing player's for the call.
    const mkw::ScopedGuestWrite<uint32_t> playerOne(mkw::GuestRef<uint32_t>(sectionPad + EightViewPads::kSectionPadSlots + 12), holder);
    MKW_GUEST_NEXT(805F0E94)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805F0E94, ControlsManipulatorManager_CheckActions_805f0e94,
                           "ControlsManipulatorManager_CheckActions_805f0e94");
