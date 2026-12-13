// Part of eight_view_menu.cpp: what the four select pages (character, vehicle, drift, team) share for
// players 5-8. Included once from eight_view_menu.cpp, in order, so it is compiled in that file (one
// translation unit). Not a standalone header: don't include it anywhere else.
//
// - ReadExtraStep / ExtraMoved / ExtraButtons: one way to read pad 5-8 on every page, with the same rules
//   as the game's cursors for players 1-4: the D-pad if any of it is down, else the stick (pressed past
//   40, held while past 30); a held direction moves on its first update, then every 15; the update a
//   cursor moves, A and B wait, and an A or B held through a move counts only once released; an A or B
//   still down from the page before doesn't count. A pad that isn't there gives no input, and the player's pick stays: the game's own reconnect screen waits for the pad
//   (eight_view_picks.cpp, "A pad 5-8 that goes away in the 8-player menus"), as for players 1-4.
// - ExtraSound: a page sound for player 5+i, as UIControl::PlaySound plays it for player 1+i. The "OK"
//   sound's note goes by the order of picking on the page (PickSoundNote, menu_team_select.part.h).
// - HeldNext: a page's "next page" call held back until players 5-8 have picked; let go only while
//   players 1-4 are still all picked too (one of them can take a pick back while the page waits; the
//   game then asks again once they pick).
// The picks themselves are kept in eight_view_picks.cpp (eight_view_picks.h).
namespace {

struct ExtraSlot {
    bool picked = false;
    bool aHeld = true, bHeld = true;       // last update's A and B (true at first: no press until released)
    bool aLocked = false, bLocked = false; // held through a move: not counted until released
    uint32_t dirBits = 0;                  // direction held: 1 up, 2 down, 4 right, 8 left
    int32_t held = -1;                     // updates a direction has been held (-1 none)
};

struct ExtraStep {
    bool there = false;
    bool a = false, b = false; // down now
    uint32_t dirBits = 0;
    bool tick = false; // a held direction asks for a move this update
};

// Pad 5+i's status this update (mapped, from the frame's read), and whether the pad is there. (A
// controller is never both on ports 1-4 and players 5-8's, eight_view_pads.h.)
bool ExtraPadStatus(uint32_t i, PADStatus& status) {
    status = PADStatus{};
    return PAD_HLE_ExtraStatus(i, &status) && status.err == PAD_ERR_NONE;
}

// Pad 5+i this update. leftRightOnly: a list that only moves left / right (the vehicle select's).
ExtraStep ReadExtraStep(uint32_t i, ExtraSlot& slot, bool leftRightOnly = false) {
    ExtraStep step;
    PADStatus status{};
    step.there = ExtraPadStatus(i, status);
    const uint16_t buttons = step.there ? status.button : 0;
    step.a = (buttons & PAD_BUTTON_A) != 0;
    step.b = (buttons & PAD_BUTTON_B) != 0;
    const uint16_t pad = leftRightOnly ? (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)
                                       : (PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
    if (buttons & pad) {
        if (!leftRightOnly) {
            step.dirBits |= (buttons & PAD_BUTTON_UP) ? 1u : (buttons & PAD_BUTTON_DOWN) ? 2u : 0u;
        }
        step.dirBits |= (buttons & PAD_BUTTON_RIGHT) ? 4u : (buttons & PAD_BUTTON_LEFT) ? 8u : 0u;
    } else if (step.there) {
        constexpr int32_t kOn = 40, kHold = 30; // pressed past 40, held while past 30
        const auto past = [&](uint32_t bit) { return (slot.dirBits & bit) != 0 ? kHold : kOn; };
        if (!leftRightOnly) {
            if (status.stickY > past(1u)) step.dirBits |= 1u;
            else if (status.stickY < -past(2u)) step.dirBits |= 2u;
        }
        if (status.stickX > past(4u)) step.dirBits |= 4u;
        else if (status.stickX < -past(8u)) step.dirBits |= 8u;
    }
    if (step.dirBits == 0) {
        slot.held = -1;
    } else {
        slot.held = slot.held < 0 ? 0 : slot.held + 1;
        step.tick = slot.held == 0 || (slot.held >= 15 && slot.held % 15 == 0);
    }
    slot.dirBits = step.dirBits;
    return step;
}

// The page moved player 5+i's cursor this update: A and B held through it wait for their release.
void ExtraMoved(ExtraSlot& slot, const ExtraStep& step) {
    slot.aLocked = slot.aLocked || step.a;
    slot.bLocked = slot.bLocked || step.b;
}

struct ExtraPress {
    bool a = false, b = false;
};
// A and B pressed this update (none the update the cursor moved, or while `blocked`).
ExtraPress ExtraButtons(ExtraSlot& slot, const ExtraStep& step, bool moved, bool blocked = false) {
    ExtraPress press;
    if (!step.a) slot.aLocked = false;
    if (!step.b) slot.bLocked = false;
    if (!moved && !blocked) {
        press.a = step.a && !slot.aHeld && !slot.aLocked;
        press.b = step.b && !slot.bHeld && !slot.bLocked;
    }
    slot.aHeld = step.a;
    slot.bHeld = step.b;
    return press;
}

// A slot as a page shows: nothing picked, A and B counted once released.
void ResetExtraSlot(ExtraSlot& slot) {
    slot = ExtraSlot{};
}

constexpr uint32_t kSoundOk = 8; // SE_UI_BTN_OK: a pick's sound (sequence transposed by its variable 0)
void PickSoundNote(CpuContext* ctx, int32_t gamePlayer, int32_t extra); // menu_team_select.part.h
bool g_extraSoundPlaying = false; // (ExtraSound's own call: not a player 1-4's sound)

// UIControl::PlaySound(control, sound, player) (USA 0x8060C32C): player 5+i's with player 1+i's table.
void ExtraSound(CpuContext* ctx, uint32_t control, uint32_t sound, uint32_t i) {
    if (sound == 0 || sound > 0x1000 || !IsGuestPointer(control)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    ctx->gpr[4] = sound;
    ctx->gpr[5] = i % kNativeLocals;
    g_extraSoundPlaying = true;
    MKW_GUEST_FUNC(8063D74C)(ctx);
    g_extraSoundPlaying = false;
    *ctx = saved;
    if (sound == kSoundOk) {
        PickSoundNote(ctx, -1, static_cast<int32_t>(i));
    }
}

// ---- A page's way on, held while players 5-8 pick ------------------------------------------------
enum class HeldKind : uint32_t {
    kWithDelay, // Menu::LoadNextPageWithDelayById(page, id, delay)
    kById,      // Menu::LoadNextPageById(page, id, button)
    kSection,   // Menu::ChangeSectionById(page, section, button)
};
struct HeldNext {
    bool holding = false;
    uint32_t page = 0;
    HeldKind kind = HeldKind::kWithDelay;
    uint32_t id = 0, button = 0;
    double delay = 0.0;
};

// Whether players 1-4 have all picked on the page: each menu player's holder in the page's
// ControlsManipulatorManager (Page vtable +112: GetManipulatorManager; holders of 92 bytes from +84)
// has its byte +80 cleared once the player has picked (every select page's OnBackPress reads it:
// cleared takes the pick back, set goes back a page for player 1).
// Bit p set: menu player 1+p has picked on the page (0xFFFFFFFF when the page can't say).
uint32_t GamePickedMask(CpuContext* ctx, uint32_t page) {
    const uint32_t vtable = IsGuestPointer(page) ? Memory::Read32(page) : 0;
    const uint32_t fn = IsGuestPointer(vtable) ? Memory::Read32(vtable + 112) : 0;
    if (!IsGuestPointer(fn)) {
        return 0xFFFFFFFFu;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = page;
    ctx->gpr[12] = fn;
    ctx->ctr = fn;
    InvokeIndirectCpu(fn, ctx);
    const uint32_t cmm = ctx->gpr[3];
    *ctx = saved;
    if (!IsGuestPointer(cmm)) {
        return 0xFFFFFFFFu;
    }
    uint32_t mask = 0;
    for (uint32_t p = 0; p < kNativeLocals; ++p) {
        mask |= (Memory::Read8(cmm + 84 + p * 92 + 80) == 0 ? 1u : 0u) << p;
    }
    return mask;
}

bool GamePlayersPicked(CpuContext* ctx, uint32_t page) {
    const uint32_t mask = GamePickedMask(ctx, page);
    const mkw::SectionParams params = mkw::SectionParams::Get();
    const uint32_t players = params.Valid() ? std::min<uint32_t>(params.MenuPlayerCount().Get(), kNativeLocals) : kNativeLocals;
    const uint32_t all = (1u << players) - 1u;
    return (mask & all) == all;
}

// (Test, MKW_TEST_PADS: logs when players 1-4 become all picked on a page, or stop being so.)
void TestLogGamePicks(CpuContext* ctx, uint32_t page, const char* what) {
    static uint32_t s_page = 0;
    static bool s_picked = false;
    if (!PAD_HLE_TestPadsActive()) {
        return;
    }
    const bool picked = GamePlayersPicked(ctx, page);
    {
        // Each player 1-4's "picked" (holder byte +80 clear) as it changes.
        static uint32_t s_bytes = 0xFFFFFFFFu;
        const uint32_t bytes = GamePickedMask(ctx, page) & 0xFu;
        if (bytes != s_bytes) {
            RT_LOGF("eight-view", "test: %s page: players 1-4 picked %c%c%c%c%c", what, (bytes & 1) ? '1' : '-',
                    (bytes & 2) ? '2' : '-', (bytes & 4) ? '3' : '-', (bytes & 8) ? '4' : '-', 10);
            s_bytes = bytes;
        }
    }
    if (page != s_page || picked != s_picked) {
        if (page == s_page || picked) {
            RT_LOGF("eight-view", "test: players 1-4 %s their %s%c", picked ? "have all picked" : "no longer all picked", what, 10);
        }
        s_page = page;
        s_picked = picked;
    }
}

// The page's call (its arguments in ctx), held.
void HoldNext(HeldNext& held, CpuContext* ctx, HeldKind kind) {
    held.holding = true;
    held.page = ctx->gpr[3];
    held.kind = kind;
    held.id = ctx->gpr[4];
    held.button = ctx->gpr[5];
    held.delay = ctx->fpr[1].d;
}

// Each update of a page with a held call: dropped if a player 1-4 took their pick back (the game calls
// again once they pick); made once players 5-8 have all picked (`extrasDone`). Returns whether it was
// made; `before` runs first (the page's picks recorded).
template <typename Before>
bool UpdateHeldNext(HeldNext& held, CpuContext* ctx, bool extrasDone, const char* what, Before before) {
    if (!held.holding) {
        return false;
    }
    if (!GamePlayersPicked(ctx, held.page)) {
        held.holding = false;
        RT_LOGF("eight-view", "menu: a player 1-4 took back their %s; the page waits for them again%c", what, 10);
        return false;
    }
    if (!extrasDone) {
        return false;
    }
    held.holding = false;
    before();
    const CpuContext saved = *ctx;
    ctx->gpr[3] = held.page;
    ctx->gpr[4] = held.id;
    ctx->gpr[5] = held.button;
    ctx->fpr[1].d = held.delay;
    if (held.kind != HeldKind::kWithDelay && EightViewPicksRoundFromHeld(ctx)) {
        MKW_GUEST_NEXT(80837720)(ctx); // Menu::LoadNextPageById: a 9-12 game's players 9-N pick next
        *ctx = saved;
        RT_LOGF("eight-view", "menu: players 5-%u have picked their %s; players %u-%u next%c", kNativeLocals + ExtraPlayers(), what,
                kEightLocals + 1, EightViewMenuTwelvePlayers(), 10);
        return true;
    }
    switch (held.kind) {
    case HeldKind::kWithDelay:
        MKW_GUEST_NEXT(8083761C)(ctx); // Menu::LoadNextPageWithDelayById, as the page asked
        break;
    case HeldKind::kById:
        MKW_GUEST_NEXT(80837720)(ctx); // Menu::LoadNextPageById
        break;
    case HeldKind::kSection:
        MKW_GUEST_NEXT(80837E40)(ctx); // Menu::ChangeSectionById
        break;
    }
    *ctx = saved;
    RT_LOGF("eight-view", "menu: players 5-%u have picked their %s; on%c", kNativeLocals + ExtraPlayers(), what, 10);
    return true;
}

// Solo testing (input/pad.cpp): once player 1 has picked on a select page, the other players pick, one
// at a time, through their stand-in pads: A where their cursor is (on the character page a move down
// first, so stacked cursors part and no two pick one character). `extraPicked(i)`: player 5+i has.
template <typename ExtraPicked>
void SoloPicks(CpuContext* ctx, uint32_t page, bool moveFirst, ExtraPicked extraPicked) {
    static uint32_t s_page = 0, s_wait = 0;
    static std::array<uint32_t, kMaxLocals> s_presses{};
    if (!PAD_HLE_SoloTesting() || !IsGuestPointer(page)) {
        return;
    }
    if (page != s_page) {
        s_page = page;
        s_wait = 30;
        s_presses = {};
    }
    if (s_wait > 0) {
        --s_wait;
        return;
    }
    const uint32_t mask = GamePickedMask(ctx, page);
    if (mask == 0xFFFFFFFFu || (mask & 1u) == 0) {
        return; // player 1 first
    }
    const mkw::SectionParams params = mkw::SectionParams::Get();
    const uint32_t gamePlayers = params.Valid() ? std::min<uint32_t>(params.MenuPlayerCount().Get(), kNativeLocals) : 1u;
    int32_t slot = -1;
    for (uint32_t p = 1; p < gamePlayers && slot < 0; ++p) {
        if ((mask & (1u << p)) == 0) {
            slot = static_cast<int32_t>(p);
        }
    }
    for (uint32_t i = 0; i < ExtraPlayers() && slot < 0; ++i) {
        if (!extraPicked(i)) {
            slot = static_cast<int32_t>(kNativeLocals + i);
        }
    }
    if (slot < 0) {
        return;
    }
    uint32_t& presses = s_presses[static_cast<uint32_t>(slot)];
    const bool move = moveFirst && presses % 2 == 0;
    PAD_HLE_SoloPress(static_cast<uint32_t>(slot), move ? PAD_BUTTON_DOWN : PAD_BUTTON_A, 6);
    ++presses;
    s_wait = 20;
}

// Solo testing in a round of its own (a 9-12 player game's players 9-N): bank 1's players pick through their stand-in
// pads (player 5+first+i), first to last; none of them is the real controller's.
void SoloRoundPicks(CpuContext* ctx, uint32_t page, bool moveFirst, uint32_t first, uint32_t count) {
    static uint32_t s_page = 0, s_wait = 0;
    static std::array<uint32_t, kNativeLocals> s_presses{};
    if (!PAD_HLE_SoloTesting() || !IsGuestPointer(page)) {
        return;
    }
    if (page != s_page) {
        s_page = page;
        s_wait = 30;
        s_presses = {};
    }
    if (s_wait > 0) {
        --s_wait;
        return;
    }
    const uint32_t mask = GamePickedMask(ctx, page);
    if (mask == 0xFFFFFFFFu) {
        return;
    }
    for (uint32_t p = 0; p < count && p < kNativeLocals; ++p) {
        if ((mask & (1u << p)) == 0) {
            uint32_t& presses = s_presses[p];
            const bool move = moveFirst && presses % 2 == 0;
            PAD_HLE_SoloPress(kNativeLocals + first + p, move ? PAD_BUTTON_DOWN : PAD_BUTTON_A, 6);
            ++presses;
            s_wait = 20;
            return;
        }
    }
}

// Solo testing in the game's own 2-4 player modes (no players 5-8): players 2-4 pick the same way,
// from each select page's update. In a round, its players.
void SoloPicksNoExtras(CpuContext* ctx, uint32_t page, bool moveFirst) {
    uint32_t first = 0, count = 0;
    if (EightViewPicksRoundSlots(&first, &count)) {
        SoloRoundPicks(ctx, page, moveFirst, first, count);
    } else if (ExtraPlayers() == 0) {
        SoloPicks(ctx, page, moveFirst, [](uint32_t) { return true; });
    }
}

// Whether `page` is a page of this id (Page +4).
bool IsPage(uint32_t page, uint32_t id) {
    return IsGuestPointer(page) && Memory::Read32(page + 4) == id;
}
} // namespace

// ---- Two screens: per-TV pick pages (docs/8-player/92-two-screen-menus.md section 7.10, stage 2) -----------------
// With two screens (MKW_DUAL_DISPLAY=1, or F10's one-display preview) and Screen Settings chosen, the character,
// team, vehicle and drift pages keep aurora's double-wide canvas on: the left half is Screen 1's TV, the right half
// Screen 2's. Each player's card goes on their own TV, laid out as that TV's own page: the card grid for the TV's
// players (5-6: three rows a side; 2-4: two), in a 16:9 frame centred on the half, squeezed 0.89x about the band's
// top so the other TV's strip fits under it (user, Dec 13). Shared pages (Check Teams, Courses) keep one picture,
// shown on both TVs. MKW_TWO_SCREEN_PICKS=0 (test switch) keeps the pick pages mirrored as before.
int32_t EightViewMenuScreenChoice(uint32_t player); // menu_screen_settings.part.h
extern "C" bool EightPlayerSettingTwoScreenPreview(); // settings_page_players.cpp
extern "C" void AuroraSetCanvasHalves(bool on);       // aurora GXAurora.h (draw_half.hpp)
extern "C" void GXSetDrawHalf(int32_t half);          // aurora GXAurora.h
extern "C" void GXSetDrawRemap(float scale, float ox, float oy); // aurora GXAurora.h
bool InFiveToEightMenus();                            // menu_character_select.part.h
namespace { void ScreensNoteRaceFlags(); } // menu_screen_settings.part.h
namespace { void RosterPassBegin(CpuContext* ctx, uint32_t tv); void RosterPassEnd(CpuContext* ctx); } // menu_character_select.part.h
namespace {

bool TwoScreenPicks() {
    static const bool s_off = [] {
        const char* v = EnvSwitches::Get("MKW_TWO_SCREEN_PICKS");
        return v != nullptr && std::strcmp(v, "0") == 0;
    }();
    if (s_off || !EightViewCardsOn() || ExtraPlayers() == 0 || !InFiveToEightMenus()) {
        return false;
    }
    const char* dual = EnvSwitches::Get("MKW_DUAL_DISPLAY");
    if ((dual == nullptr || std::strcmp(dual, "1") != 0) && !EightPlayerSettingTwoScreenPreview()) {
        return false;
    }
    return EightViewMenuScreenChoice(0) >= 0;
}

// Player p's TV (0 left, 1 right), their place among that TV's players (by player number) and how many it has.
struct TvSlot {
    uint32_t tv = 0, index = 0, count = 0;
};
bool TvSlotOf(uint32_t players, uint32_t p, TvSlot& out) {
    if (p >= players || players > kMaxLocals) {
        return false;
    }
    const int32_t mine = EightViewMenuScreenChoice(p);
    if (mine != 0 && mine != 1) {
        return false;
    }
    out = TvSlot{static_cast<uint32_t>(mine), 0, 0};
    for (uint32_t q = 0; q < players; ++q) {
        if (EightViewMenuScreenChoice(q) == mine) {
            out.index += q < p ? 1 : 0;
            ++out.count;
        }
    }
    return true;
}

// Player p's card on a pick page (EightViewCardForPage): on their own TV's page with two screens, else the shared page.
bool PickCardFor(uint32_t players, uint32_t p, EightViewCardPage page, EightViewCard& out) {
    TvSlot slot;
    if (!TwoScreenPicks() || !TvSlotOf(players, p, slot)) {
        return EightViewCardForPage(players, p, MenuLayerHalfWidth(), page, out);
    }
    // Each TV's page exactly as the game's page for that many players (user, Dec 13: "perfectly match the 6 player
    // regular counterpart"); no squeeze until the strip needs the room.
    return EightViewCardForPage(slot.count, slot.index, MenuLayerHalfWidth(), page, out);
}

// The double-wide canvas on the per-TV pages only: each pick page's update marks the frame (TwoScreenPickFrame), and
// the menu's model update (once a frame, menu_models.part.h) turns the canvas on or off when that changes. Only ever
// turned off here once turned on here (the race turns it on for itself at its start, screens.part.h). The canvas is in
// halves (aurora draw_half.hpp): the game keeps its 16:9 surface, and ScnMgr::DrawMain (below) draws the frame twice,
// Screen 1's page into the left half and Screen 2's into the right.
uint32_t g_tvPickFrames = 0; // updates left in which a per-TV page was seen
uint32_t g_tvPage = 0, g_tvPageKind = 0; // the per-TV page last seen (0 Characters, 1 Vehicles, 2 Drift, 3 Team Settings)
bool g_tvCanvasOn = false;
uint32_t g_tvFrame = 0;      // counts TwoScreenCanvasUpdate calls (one a frame)
int32_t g_drawTv = -1;       // the TV being drawn (0, 1), or -1
void TwoScreenPickFrame(uint32_t page, uint32_t kind) {
    if (TwoScreenPicks()) {
        g_tvPickFrames = 2;
        g_tvPage = page;
        g_tvPageKind = kind;
    }
}
void TwoScreenCanvasUpdate() {
    ++g_tvFrame;
    ScreensNoteRaceFlags();
    const bool want = g_tvPickFrames > 0;
    if (g_tvPickFrames > 0) {
        --g_tvPickFrames;
    }
    if (want != g_tvCanvasOn) {
        g_tvCanvasOn = want;
        AuroraSetCanvasHalves(want);
        RT_LOGF("eight-view", "two screens: pick pages per TV %s%c", want ? "on (double-wide canvas, two pages)" : "off", 10);
    }
}

// Each player's own controls on a per-TV page (their name tag or box, their figure), noted by the page's layout every
// update (TvOwn): drawn only in their TV's pass. A note more than a frame old is dropped (the page went away).
// role: 0 the player's box or name tag, 1 their figure (character or kart).
struct TvOwned {
    uint32_t control = 0;
    uint8_t tv = 0, role = 0, index = 0, count = 0; // their TV, role, and their place among that TV's players
    uint32_t frame = 0;
    float x = 0, y = 0, w = 0, h = 0; // where its page puts it (menu layer units, y up): the box the strip shrinks
    bool strip = false;              // drawn in this pass's strip, remapped (StripPassBegin)
    float scale = 1, ox = 0, oy = 0; // the remap (GXSetDrawRemap)
};
std::array<TvOwned, 64> g_tvOwned{};
// x, y, w, h: the box (middle, size) the page placed the control's drawing in, on its own TV's page.
void TvOwn(uint32_t control, uint32_t players, uint32_t p, uint8_t role, float x, float y, float w, float h) {
    TvSlot slot;
    if (!g_tvCanvasOn || !IsGuestPointer(control) || !TvSlotOf(players, p, slot)) {
        return;
    }
    TvOwned note{control, static_cast<uint8_t>(slot.tv), role, static_cast<uint8_t>(slot.index),
                 static_cast<uint8_t>(slot.count), g_tvFrame};
    note.x = x;
    note.y = y;
    note.w = w;
    note.h = h;
    TvOwned* free = nullptr;
    for (TvOwned& o : g_tvOwned) {
        if (o.control == control) {
            o = note;
            return;
        }
        if (free == nullptr && (o.control == 0 || g_tvFrame - o.frame > 1)) {
            free = &o;
        }
    }
    if (free != nullptr) {
        *free = note;
    }
}
// The role of the other TV's controls drawn in the strip on each page: name tags on Characters, karts (no words) on
// Vehicles and Drift, the team box (their Red / Blue pick) on Team Settings (doc 92 7.10, decision 3).
// Work in progress (doc 92 7.10): the remapped places are not right yet, so the strip is off unless
// MKW_TWO_SCREEN_STRIP=1; off, the other TV's players are simply not drawn (role 0xFF matches no control).
bool StripOn() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_TWO_SCREEN_STRIP");
        return v != nullptr && v[0] == '1';
    }();
    return s_on;
}
uint8_t StripRole() {
    if (!StripOn()) {
        return 0xFF;
    }
    // Team Settings has none (user, Dec 13: the Red Team / Blue Team boxes shrunk "look like shit", leave them out).
    return g_tvPageKind == 1 || g_tvPageKind == 2 ? 1 : g_tvPageKind == 0 ? 0 : 0xFF;
}
bool TvControlShown(uint32_t control) {
    if (g_drawTv < 0) {
        return true;
    }
    for (const TvOwned& o : g_tvOwned) {
        if (o.control == control && g_tvFrame - o.frame <= 1) {
            return o.tv == static_cast<uint32_t>(g_drawTv) || o.role == StripRole();
        }
    }
    return true;
}

// The strip: in TV tv's pass, the other TV's players' strip controls drawn shrunk into slots along the bottom
// (in the corner right of the Back bar's rise, below the cards: no squeeze needed). The control draws as usual, at its card
// on its own TV's page; aurora remaps that draw (GXSetDrawRemap: viewport and scissor, so 3D karts too) from the
// card's middle into its slot, from just before the control's draw to just after (EightViewMenuBefore/AfterControlDraw).
void StripPassBegin(uint32_t tv) {
    const uint8_t role = StripRole();
    // As fractions of the screen, which are fractions of the remap's frame (the 2D layer's viewport). Karts: tucked
    // into the dark corner right of where the white Back bar rises (user, Dec 13: "nestled to the right of the back
    // white bar rise"), x 620-1890 with the middle at y 925 of 1920 x 1080 (user: "slightly further down", clear of the
    // bottom card's kart; the bar starts ~990 there), slots 200 px wide and 13 apart. Names: one
    // centred row above the Back bar (user, Dec 13: "fine to have the names center above like before"), slots 290 px
    // wide (mockup c1), the middle at y 857.
    const bool karts = role == 1;
    const float kLeft = karts ? 620.0f / 1920.0f : 0.0f, kRight = karts ? 1890.0f / 1920.0f : 1.0f;
    const float kSlotF = (karts ? 200.0f : 290.0f) / 1920.0f, kMiddleY = (karts ? 925.0f : 857.0f) / 1080.0f;
    constexpr float kGapF = 13.0f / 1920.0f, kHalfH = 228.0f;
    const float halfW = MenuLayerHalfWidth();
    for (TvOwned& o : g_tvOwned) {
        o.strip = false;
        if (o.control == 0 || g_tvFrame - o.frame > 1 || o.tv == tv || o.role != role || o.count == 0 || o.w <= 0.0f ||
            o.h <= 0.0f) {
            continue;
        }
        // Its middle on the slot's middle. The size (mockup c1, 1080p): names about 23 px (the cards' 28 px x 0.8), the
        // karts about as big as on the cards (60 px tall; drift's are drawn 77/83 as big). (Team Settings: no strip.)
        constexpr float kScale[3] = {0.8f, 0.85f, 0.92f};
        const float s = kScale[std::min<uint32_t>(g_tvPageKind, 2)];
        const float total = o.count * kSlotF + (o.count - 1) * kGapF; // (fewer than 6: centred in the corner)
        const float fx = (kLeft + kRight) / 2.0f - total / 2.0f + kSlotF / 2.0f + o.index * (kSlotF + kGapF);
        const auto nx = [&](float x) { return (x + halfW) / (2.0f * halfW); };
        const auto ny = [&](float y) { return (kHalfH - y) / (2.0f * kHalfH); };
        o.strip = true;
        o.scale = s;
        o.ox = fx - nx(o.x) * s;
        o.oy = kMiddleY - ny(o.y) * s;
    }
}

// Two passes of DrawMain: the first must not end the frame's drawing (DoneDraw) nor switch the scene roots
// (SwitchScnRoot): the second does.
bool g_tvFirstPass = false;

// The screen's number after each per-TV page's title ("Characters - Screen 1"), so nobody wonders which TV they are
// reading (doc 92 7.10). Page titles are CtrlMenuPageTitleText controls; their messages are noted as the game sets
// them (EightViewNoteTitle); in each pass the page's title gets its TV's text, and after both passes the game's again.
// The texts are the USA build's own titles.
uint32_t g_titleVtable = 0;
std::array<std::array<uint32_t, 2>, 16> g_titleMessages{}; // {control, the game's message}
uint32_t g_titleNext = 0;
uint32_t TitleMessageOf(uint32_t control) {
    for (const auto& t : g_titleMessages) {
        if (t[0] == control) {
            return t[1];
        }
    }
    return 0;
}
uint32_t PageTitleControl(uint32_t page) {
    if (!IsGuestPointer(page) || g_titleVtable == 0) {
        return 0;
    }
    const uint32_t group = page + 36; // Page: ControlGroup (divider.part.h kPageControls)
    const uint32_t controls = Memory::Read32(group), count = Memory::Read32(group + 0x10);
    for (uint32_t k = 0; IsGuestPointer(controls) && k < count && k < 64; ++k) {
        const uint32_t control = Memory::Read32(controls + k * 4);
        if (IsGuestPointer(control) && Memory::Read32(control) == g_titleVtable) {
            return control;
        }
    }
    return 0;
}
void SetTitleMessage(CpuContext* ctx, uint32_t control, uint32_t message) {
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    ctx->gpr[4] = message;
    ctx->gpr[5] = 0;
    MKW_GUEST_NEXT(807E987C)(ctx); // CtrlMenuPageTitleText::SetMessage (the game's, past our hook)
    *ctx = saved;
}
void TvTitle(CpuContext* ctx, uint32_t control, uint32_t tv) {
    static const char* const kTitles[4] = {"Characters", "Vehicles", "Drift", "Team Settings"};
    const uint32_t game = TitleMessageOf(control);
    if (control == 0 || game == 0 || g_tvPageKind >= 4) {
        return;
    }
    char text[48];
    std::snprintf(text, sizeof(text), "%s - Screen %u", kTitles[g_tvPageKind], tv + 1);
    SetTitleMessage(ctx, control, EightViewCustomMessage(game, text));
}
} // namespace

// CtrlMenuPageTitleText::SetMessage (menu_screen_settings.part.h's hook): a page title and the game's message.
void EightViewNoteTitle(uint32_t control, uint32_t message) {
    if (!IsGuestPointer(control)) {
        return;
    }
    g_titleVtable = Memory::Read32(control);
    for (auto& t : g_titleMessages) {
        if (t[0] == control) {
            t[1] = message;
            return;
        }
    }
    g_titleMessages[g_titleNext] = {control, message};
    g_titleNext = (g_titleNext + 1) % g_titleMessages.size();
}

// LayoutUIControl::Draw(control, pass) (wipe.part.h's hook, before the game's): false keeps the control from drawing.
uint32_t g_stripDrawing = 0; // the strip control being drawn, remapped
bool EightViewMenuBeforeControlDraw(uint32_t control) {
    if (!TvControlShown(control)) {
        return false;
    }
    if (g_drawTv >= 0) {
        for (const TvOwned& o : g_tvOwned) {
            if (o.control == control && o.strip) {
                g_stripDrawing = control;
                GxWorker::Run([s = o.scale, x = o.ox, y = o.oy] { GXSetDrawRemap(s, x, y); });
                break;
            }
        }
    }
    return true;
}
void EightViewMenuAfterControlDraw(uint32_t control) {
    if (g_stripDrawing != 0 && g_stripDrawing == control) {
        g_stripDrawing = 0;
        GxWorker::Run([] { GXSetDrawRemap(0.0f, 0.0f, 0.0f); });
    }
}

// ScnMgr::DrawMain(mgr) (USA 0x805609E0): the frame's draw walk (doc 01). On the per-TV pages: twice, into each half.
extern "C" void ScnMgr_DrawMain_80564d60(CpuContext* ctx) {
    if (!g_tvCanvasOn) {
        MKW_GUEST_NEXT(80564D60)(ctx);
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    double firstMs = 0.0;
    const CpuContext saved = *ctx;
    const uint32_t title = PageTitleControl(g_tvPage);
    for (int32_t tv = 0; tv < 2; ++tv) {
        *ctx = saved;
        g_drawTv = tv;
        g_tvFirstPass = tv == 0;
        GxWorker::Run([tv] { GXSetDrawHalf(tv); });
        RosterPassBegin(ctx, static_cast<uint32_t>(tv)); // (only TV tv's players on the roster, then back)
        TvTitle(ctx, title, static_cast<uint32_t>(tv));
        StripPassBegin(static_cast<uint32_t>(tv));
        MKW_GUEST_NEXT(80564D60)(ctx);
        *ctx = saved;
        RosterPassEnd(ctx);
        if (tv == 0) {
            firstMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        }
    }
    GxWorker::Run([] { GXSetDrawHalf(-1); });
    if (const uint32_t game = TitleMessageOf(title); title != 0 && game != 0) {
        SetTitleMessage(ctx, title, game);
    }
    g_drawTv = -1;
    g_tvFirstPass = false;
    // The draw walk's cost on these pages (doc 92 7.10): both passes, and the first alone, averaged over 300 frames.
    static double s_both = 0.0, s_first = 0.0;
    static uint32_t s_frames = 0;
    s_both += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    s_first += firstMs;
    if (++s_frames == 300) {
        RT_LOGF("eight-view", "two screens: DrawMain twice %.3f ms a frame (first pass %.3f ms), game thread, 300 frames%c",
                s_both / s_frames, s_first / s_frames, 10);
        s_both = s_first = 0.0;
        s_frames = 0;
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80564D60, ScnMgr_DrawMain_80564d60, "ScnMgr_DrawMain_80564d60");

// ScnMgr::DoneDraw(mgr) and ScnMgr::SwitchScnRoot(mgr) (PAL addresses, doc 01), DrawMain's last calls: only
// once a frame, at the end of the second pass.
extern "C" void ScnMgr_DoneDraw_80562520(CpuContext* ctx) {
    if (g_tvFirstPass) {
        return;
    }
    MKW_GUEST_NEXT(80562520)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80562520, ScnMgr_DoneDraw_80562520, "ScnMgr_DoneDraw_80562520");
extern "C" void ScnMgr_SwitchScnRoot_805635e4(CpuContext* ctx) {
    if (g_tvFirstPass) {
        return;
    }
    MKW_GUEST_NEXT(805635E4)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x805635E4, ScnMgr_SwitchScnRoot_805635e4, "ScnMgr_SwitchScnRoot_805635e4");
