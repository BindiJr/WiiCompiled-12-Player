// Part of eight_view_mode.cpp: a lost controller comes back in a race (backlog 4o18).
// Included once from eight_view_mode.cpp, after race_input.part.h. Not a standalone header.
//
// The game's window (a system page of the race's section, USA 0x805EC930 on) opens for the first SectionPad slot that
// isn't fine and sets two bytes of the section: +906 (the race waits) and +904 (the page under it takes no input). It
// closes on the slot's new A and the race runs at once; with several lost the next window opens within the same
// Section::UpdateSystemPages, so the race never steps in between.
//
// Here, once the last window has gone: 3-2-1-GO as at the start, the race waiting until GO. RaceHUD::AfterControlUpdate
// (USA 0x80835A28) starts the start's numbers: number k (0-3) at race timer 60k + 51, message 1201 + k on the slot's
// count control k & 1 and its fade-in; the sound at 60k + 60, 214 for 3-2-1, 215 for GO (NumberSound). The race's timer stands still
// meanwhile, so the same calls are made from our own count, on the same controls. The race is held with the section's
// pause byte (+905, which RacePauseMgr sets for the pause menu) from the window on: the window's own closing doesn't
// clear it, so no race step runs between the window and GO. The controls of a paused race's HUD are still updated.
// - Only in the race itself (stage 2) and when the race was running: a window in the opening, over the start's own
//   countdown, after the end or over the pause menu goes back to what was there.
// - Players 1-4 too are back only by their own A. The game asks for it (slot status 3) only once their own window has been
//   up: until then a seat was fine again as soon as its controller was, so someone lost while another player's window
//   showed was never waited for (HoldLostSeats).
// - A controller lost during the count: the window is back, and the count starts over after it.
// - Races with 5-12 players, and any race started from our own pages. The game's own menus' races are the game's.
// Kill switch MKW_RACE_RECONNECT_COUNT=0: no count, and players 5-12's window closes as soon as their controller is there.

void FrameCaptureNamed(const char* name); // frame_capture.cpp
namespace front_end {
bool RaceRunning(); // menu_front_end.part.h: the race was started from our pages
}

namespace {
constexpr uint32_t kSectionNoInput = 904, kSectionPaused = 905, kSectionPadWindow = 906;
constexpr uint32_t kNumberSteps = 60; // a number's time on screen
constexpr uint32_t kSoundAfter = 9;   // its sound comes this long after it
constexpr uint32_t kHudCountControls = 88, kCountControlSize = 408;
constexpr uint32_t kFadeInSlot = 84, kIsFadingInSlot = 88; // CtrlRaceCount's vtable
constexpr uint32_t kMsgThree = 1201, kSndNumber = 214, kSndGo = 215, kSndBattle = 2;

struct RaceRecount {
    enum class State : uint8_t { Idle, Window, Count };
    State state = State::Idle;
    bool count = false;    // a count follows the window
    uint32_t section = 0;  // the race's section
    uint32_t hud = 0;      // its HUD page
    uint32_t step = 0;     // updates into the count
    uint32_t waited = 0;   // updates since the window came up (for the log)
    uint32_t goLeft = 0;   // updates GO still shows for, the race running
};
RaceRecount g_recount;

bool RaceRecountOn() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_RACE_RECONNECT_COUNT");
        return v == nullptr || std::strcmp(v, "0") != 0;
    }();
    return s_on;
}

uint32_t CallControl(CpuContext* ctx, uint32_t control, uint32_t vtableOffset) {
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    InvokeIndirectCpu(Memory::Read32(Memory::Read32(control) + vtableOffset), ctx);
    const uint32_t result = ctx->gpr[3];
    *ctx = saved;
    return result;
}

void ShowNumber(CpuContext* ctx, uint32_t number) {
    const uint32_t controls = Memory::Read32(g_recount.hud + kHudCountControls);
    if (!IsGuestPointer(controls)) {
        return;
    }
    // (The game's local players, 1-4: screens 5-12 show the numbers of the slot they borrow, hud.part.h.)
    const uint32_t slots = std::clamp<uint32_t>(Scenario().LocalCount().Get(), 1u, kNativeLocals);
    for (uint32_t slot = 0; slot < slots; ++slot) {
        const uint32_t control = controls + (slot * 2 + (number & 1u)) * kCountControlSize;
        if (CallControl(ctx, control, kIsFadingInSlot) != 0) {
            continue; // that player's FINISH! is still showing
        }
        const CpuContext saved = *ctx;
        ctx->gpr[3] = control;
        ctx->gpr[4] = kMsgThree + number;
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
        *ctx = saved;
        CallControl(ctx, control, kFadeInSlot);
    }
}

void NumberSound(CpuContext* ctx, uint32_t number) {
    // Not through the race's own player (RaceRSARPlayer::PlaySound, USA 0x8070EB64, as the start does): its GO starts
    // the race's music state again (RaceMgr::StartRace), which stopped the paused course music and lost the final lap's.
    // Its other change is kept: the battle arenas (courses 32-41) have their own two sounds.
    // (The pause stops only the sounds that were playing: these are heard.)
    const uint32_t player = Memory::Read32(MKW_ADDR(kRaceRsarPlayerInstance));
    if (!IsGuestPointer(player)) {
        return;
    }
    const uint32_t course = Scenario().Settings().CourseId().Get();
    const CpuContext saved = *ctx;
    ctx->gpr[3] = player;
    ctx->gpr[4] = (number < 3 ? kSndNumber : kSndGo) + (course >= 32 && course <= 41 ? kSndBattle : 0u);
    ctx->gpr[5] = 0xFFFFFFFFu;
    MKW_GUEST_FUNC(8071497C)(ctx); // RSARPlayer::PlaySound
    *ctx = saved;
    RT_LOGF("pads", "race: count sound %u %s%c", (number < 3 ? kSndNumber : kSndGo), Memory::Read32(kRsarPlayer + 0xC) != 0 ? "playing" : "NOT playing", 10);
}

// Checks (MKW_CAPTURE_DIR): pictures at the moments themselves, as drawn frames have no fixed place in a race's updates.
void RecountPicture(const char* name) {
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed(name);
    }
}
void RecountWindowPictures() {
    static uint32_t s_back = 0;
    if (g_recount.waited == 60) {
        RecountPicture("race-back-lost");
    }
    const bool lost = std::any_of(g_extraPads.begin(), g_extraPads.end(), [](const ExtraPad& p) { return p.disconnected; });
    s_back = lost || g_recount.waited < 60 ? 0 : s_back + 1;
    if (s_back == 40) {
        RecountPicture("race-back-there");
    }
}

// Players 1-4's seats, lost in a race that counts: until the controller on that port is there and has pressed A since,
// the slot is given two marks at every update. No new id: a window that opens clears the statuses and then looks for a
// seat without its controller. And status 3, the game's "waits for A": the open window looks at that (with the empty id
// alone it closed and opened over and over). The press is a latch: the slot may see a controller an update after it, as
// with a spare one that has just taken the port.
struct LostSeats {
    uint32_t section = 0;
    std::array<bool, kNativeLocals> lost{}, there{}, pressed{};
};
LostSeats g_lostSeats;

void HoldLostSeats(uint32_t sectionPad) {
    const uint32_t section = mkw::SectionMgr::Get().Valid() ? mkw::SectionMgr::Get().Section().Address() : 0;
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    if (!IsGuestPointer(section) || !raceinfo.Valid() || section != g_lostSeats.section) {
        g_lostSeats = {};
        g_lostSeats.section = section;
    }
    if (!IsGuestPointer(section) || !raceinfo.Valid() || !IsGuestPointer(sectionPad)) {
        return;
    }
    const bool counts = g_recount.state != RaceRecount::State::Idle
                            ? g_recount.count
                            : (g_state.active || front_end::RaceRunning()) &&
                                  raceinfo.RaceStage().Get() == mkw::Raceinfo::kStageRace &&
                                  Memory::Read8(section + kSectionPaused) == 0;
    const uint32_t mask = Memory::Read32(sectionPad + 0x58);
    for (uint32_t i = 0; i < kNativeLocals; ++i) {
        const uint32_t slot = sectionPad + 4 + i * 16; // {current id, new id, status, holder}
        const uint32_t id = Memory::Read32(slot);
        const bool there = id != 0 && Memory::Read32(slot + 4) == id;
        if (!g_lostSeats.lost[i]) {
            if (!counts || (mask >> i & 1u) == 0 || id == 0 || there) {
                continue;
            }
            g_lostSeats.lost[i] = true;
            g_lostSeats.there[i] = g_lostSeats.pressed[i] = false;
            RT_LOGF("pads", "race: player %u's controller is lost%c", i + 1, 10);
        }
        if (there && !g_lostSeats.there[i]) {
            RT_LOGF("pads", "race: player %u's controller is there again%c", i + 1, 10);
        }
        g_lostSeats.there[i] = there;
        const int32_t controller = PAD_HLE_TestPadsActive() ? PAD_HLE_TestPortPad(i) : PADGetIndexForPort(i);
        g_lostSeats.pressed[i] = g_lostSeats.pressed[i] || (controller >= 0 && EightViewPads::PressedA(static_cast<uint32_t>(controller)));
        const bool back = there && (g_lostSeats.pressed[i] || controller < 0); // (no controller to ask, the keyboard: as the game has it)
        Memory::Write32(slot + 8, back ? 0u : 3u);
        if (!back) {
            Memory::Write32(slot + 4, 0);
        } else {
            g_lostSeats.lost[i] = false;
            RT_LOGF("pads", "race: player %u is back%c", i + 1, 10);
        }
    }
}

// Every update of the race's section, after SectionPad::Update and before Section::UpdateSystemPages, which opens and
// closes the window and then works out from the bytes above whether the race steps.
void RaceRecountTick(CpuContext* ctx) {
    using State = RaceRecount::State;
    const uint32_t section = mkw::SectionMgr::Get().Valid() ? mkw::SectionMgr::Get().Section().Address() : 0;
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    if (!IsGuestPointer(section) || !raceinfo.Valid() || (g_recount.state != State::Idle && section != g_recount.section)) {
        g_recount = {};
        return;
    }
    if (g_recount.goLeft > 0) {
        --g_recount.goLeft;
    }
    const bool window = Memory::Read8(section + kSectionPadWindow) != 0;
    ++g_recount.waited;
    if (g_recount.state == State::Idle) {
        if (!window) {
            return;
        }
        g_recount = {};
        g_recount.state = State::Window;
        g_recount.section = section;
        g_recount.hud = EightViewPads::TopPage();
        const bool ours = g_state.active || front_end::RaceRunning();
        // (+905 is clear: nothing but the window holds the race, so the page under it is the HUD.)
        g_recount.count = ours && raceinfo.RaceStage().Get() == mkw::Raceinfo::kStageRace &&
                          Memory::Read8(section + kSectionPaused) == 0 && IsGuestPointer(g_recount.hud);
        RT_LOGF("pads", "race: the reconnect window is up; %s%c", g_recount.count ? "3-2-1 after it" : "no count after it", 10);
    }
    if (g_recount.state == State::Window) {
        if (window) {
            RecountWindowPictures();
            if (g_recount.count) {
                Memory::Write8(section + kSectionPaused, 1);
            }
            return;
        }
        if (!g_recount.count) {
            g_recount = {};
            return;
        }
        g_recount.state = State::Count;
        g_recount.step = 0;
        RT_LOGF("pads", "race: every controller is back; counting (%u updates after the window came up)%c", g_recount.waited, 10);
    }
    if (window) { // lost again
        g_recount.state = State::Window;
        g_recount.waited = 0;
        RT_LOGF("pads", "race: a controller went away during the count; it starts over after the window%c", 10);
        return;
    }
    const uint32_t number = g_recount.step / kNumberSteps, at = g_recount.step % kNumberSteps;
    ++g_recount.step;
    if (at == 0) {
        ShowNumber(ctx, number);
        RT_LOGF("pads", "race: count %u, race timer %u%c", 3 - number, Memory::Read32(raceinfo.Address() + 0x20), 10);
    } else if (at == kSoundAfter) {
        NumberSound(ctx, number);
        static constexpr const char* kPictures[] = {"race-back-3", "race-back-2", "race-back-1", "race-back-go"};
        RecountPicture(kPictures[number]);
        if (number == 3) {
            Memory::Write8(section + kSectionPaused, 0);
            Memory::Write8(section + kSectionNoInput, 0);
            RT_LOGF("pads", "race: GO, race timer %u%c", Memory::Read32(raceinfo.Address() + 0x20), 10);
            g_recount = {};
            g_recount.goLeft = kGoSteps;
            return;
        }
    }
    Memory::Write8(section + kSectionPaused, 1);
    Memory::Write8(section + kSectionNoInput, 1); // (no Start: the pause menu would let the race go)
}

// The count is on the screens (hud.part.h: screens 5-12 borrow the numbers).
bool RaceRecountShown() {
    return g_recount.state == RaceRecount::State::Count || g_recount.goLeft > 0;
}
} // namespace

// After each SectionPad::Update (boot_race.cpp).
void EightViewAfterSectionPadUpdate(CpuContext* ctx, uint32_t sectionPad) {
    LendRaceSlot(sectionPad);
    if (RaceRecountOn()) {
        HoldLostSeats(sectionPad);
        RaceRecountTick(ctx);
    }
}
