// Part of eight_view_menu.cpp: Screen Settings as panels (docs/8-player/92-two-screen-menus.md section 2 step 4,
// revised Dec 13; section 7.13). Included once from eight_view_menu.cpp, after menu_screen_count.part.h. Not a
// standalone header: don't include it anywhere else.
//
// Screen Settings is Controller Registration's own page (RegisteredPads, 97, with ConfirmPads, 100, on it) in a
// "panels" mode: the players' boxes, the game's own (colours, controller pictures and player lights), stand in one
// panel per TV, placed as that TV's race grid places its players (3 x 2 a TV at 9-12 players, 2 x 2 at 5-8; players
// in number order, as the race, screens.part.h DualDisplayCellOf). ConfirmPads' OK goes on; its Reset is hidden.
//  - Every player drives their own box: the Control Stick (or +Control Pad) left / right moves it to the screen
//    before / after (1 -> 2 -> ... -> N -> 1). A moved box is unconfirmed (it blinks) until its player presses A; B
//    puts it back where it was. A full screen takes the box anyway: its count goes over (user, Dec 13: "Allow over
//    the limit") and OK waits until every screen fits and nobody is unconfirmed.
//  - "That's me": any input from a player bounces and blinks their box, and rumbles their controller once.
//  - Everyone starts on the last seating of the session, confirmed (the first time: players 1 to N/2 on screen 1,
//    the rest on screen 2), so with nobody moving, OK goes on at once.
// The data is a screen number per player (g_screenSettings.display, menu_screen_settings.part.h), for up to 4 TVs;
// the race takes 2 (MKW_TEST_SCREEN_TVS=3 lays the page out for 3, for pictures).
// Comes from How many screens?'s Two Screens (menu_screen_count.part.h), or straight from Controller Registration
// with MKW_DUAL_DISPLAY=1. OK goes on to VS / Battle; B goes back to How many screens? (or, with MKW_DUAL_DISPLAY=1,
// the game's B).
void PadExtraControlMotor(uint32_t extra, uint32_t command); // input/pad.cpp: players 5-12's motors
namespace {

constexpr uint32_t kRegisteredPadsPage = 97;
constexpr uint32_t kMaxTvs = 4;
constexpr uint32_t kConfirmPadsInstruction = 2506; // "Here are the controllers that will be used." (Menu.bmg 0x9CA)

// The page laid out in 1920 x 1080 pixels (the mockup, doc 92 s1-s4), turned into the menu layout's units: x 608
// wide (3.158 px a unit, widescreen stretches the 4:3 layout), y 456 tall (2.368 px). A box's place is its centre.
constexpr float kPxX = 1920.0f / 608.0f, kPxY = 1080.0f / 456.0f;
constexpr float kBoxW = 206.0f, kBoxH = 208.0f;           // the game's box (160 x 161 units) at this scale
constexpr float kBoxScale = kBoxH / (161.0f * kPxY);      // 0.546
constexpr float kColGap = 28.0f, kRowGap = 16.0f, kPadX = 28.0f, kHead = 66.0f, kPadB = 28.0f, kTop = 150.0f;
float UnitX(float px) { return (px - 960.0f) / kPxX; }
float UnitY(float px) { return (540.0f - px) / kPxY; }

constexpr uint32_t kSpots = 6, kArrowPairs = 6;
// PlayerEntryButton's size in the control's units (its "touch" pane, 255 x 76, at 0.9; the pane log, Dec 13), and
// those units in pixels (the widescreen layout: 832 x 456).
constexpr float kPlateW = 230.0f, kPlateH = 68.4f, kCtrlPxX = 1920.0f / 832.0f, kCtrlPxY = 1080.0f / 456.0f;
constexpr float kArrowScale = 0.42f;
constexpr uint32_t kFlashFrames = 40; // "that's me": two hops and blinks, 0.67 s
struct Panels {
    std::array<uint32_t, kMaxTvs> header{};    // the panels' headers: PlayerEntryButton "Reset", built on RegisteredPads
    std::array<uint32_t, kMaxTvs> headerText{}; // what each says now (on / cap, packed), to set it only on a change
    std::array<uint32_t, kMaxTvs> frame{};     // the panels' plates (PlayerEntryButton "Reset", stretched, dark)
    std::array<uint32_t, kSpots> spot{};       // the places moved boxes left (the same, box-sized, darker)
    std::array<uint32_t, kArrowPairs * 2> arrow{}; // the Vehicles page's arrows beside moving boxes (left, right)
    std::array<uint32_t, kMaxTvs> headerRed{}; // 1 + whether the header is red now
    std::array<uint32_t, 2> textColour{};      // the header text's own colours (top, bottom)
    std::vector<std::pair<uint32_t, uint32_t>> okColours; // OK's panes' colours (address, the game's)
    uint32_t confirm = 0, band = 0;            // ConfirmPads and its instruction line (control 4)
    uint32_t bandSays = 0xFFFFFFFFu;
    bool mode = false;    // Controller Registration is Screen Settings now
    bool direct = false;  // ... straight from Controller Registration (MKW_DUAL_DISPLAY=1): B is the game's
    bool seated = false;  // seat[] holds this session's seating
    uint32_t tvs = 2;
    std::array<int8_t, kMaxLocals> seat{};     // confirmed screen per player
    std::array<int8_t, kMaxLocals> now{};      // the box's screen now (seat, or where it was moved)
    std::array<uint32_t, kMaxLocals> flash{};  // frames left of the "that's me" bounce
    std::array<uint32_t, kMaxLocals> rumble{}; // frames left of the rumble
    std::array<uint32_t, kMaxLocals> held{};   // frames a direction has been held (0 none)
    std::array<uint16_t, kMaxLocals> last{};   // last read's buttons (and stick as dpad bits)
    std::array<bool, kMaxLocals> aUsed{}, bUsed{}; // this read's A / B confirmed or undid a box (not the page's)
    std::array<Place, kMaxLocals> base{};      // the boxes' own places, put back after
    bool placesSaved = false;
    uint32_t ticks = 0, okButton = 0, resetButton = 0;
    bool logged = false;
    uint32_t walk = 0; // MKW_TEST_SCREEN_WALK's frame
};
Panels g_panels;
CpuContext* g_panelsCtx = nullptr; // the context of the hook running now (for guest calls from the layout)
void SetBand();
void MovePlace(uint32_t control, float x, float y, float scale);
void SetControlText(uint32_t control, uint32_t message);

uint32_t PanelPlayers() { return std::min<uint32_t>(kNativeLocals + ExtraPlayers(), kMaxLocals); }
uint32_t PanelCap() { return g_panels.tvs <= 2 ? DisplayCells() : (PanelPlayers() + g_panels.tvs - 1) / g_panels.tvs; }
uint32_t PanelRows() { return 2u; } // (both race grids a TV have 2 rows: 3 x 2 and 2 x 2)
uint32_t PanelCols() { return (PanelCap() + PanelRows() - 1) / PanelRows(); }

uint32_t TestTvs() {
    const char* v = EnvSwitches::Get("MKW_TEST_SCREEN_TVS");
    const uint32_t n = v != nullptr ? static_cast<uint32_t>(std::strtoul(v, nullptr, 10)) : 0u;
    return n >= 2 && n <= kMaxTvs ? n : 2u;
}

uint32_t Box(uint32_t p) {
    if (!IsGuestPointer(g_connect.page)) {
        return 0;
    }
    return p < kNativeLocals ? g_connect.page + kRegisteredBoxes + p * kPadControlSize
                             : (p - kNativeLocals < g_connect.extras ? g_connect.box[p - kNativeLocals] : 0u);
}

// The first seating: players in order, split evenly (1 to N/2 on screen 1 with 2 TVs); or MKW_TEST_SCREEN_CHOICE's.
void SeatEveryone() {
    const uint32_t n = PanelPlayers();
    std::array<int8_t, kMaxLocals> test{};
    const bool tested = TestScreenChoice(test);
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        const uint32_t even = static_cast<uint32_t>((p * g_panels.tvs) / std::max<uint32_t>(n, 1));
        g_panels.seat[p] = static_cast<int8_t>(tested && test[p] >= 0 ? test[p] : static_cast<int8_t>(std::min(even, g_panels.tvs - 1)));
    }
    g_panels.seated = true;
}

uint32_t OnScreen(uint32_t tv) {
    uint32_t on = 0;
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        on += g_panels.now[p] == static_cast<int8_t>(tv) ? 1u : 0u;
    }
    return on;
}
bool Unconfirmed(uint32_t p) { return g_panels.now[p] != g_panels.seat[p]; }
bool PanelsReady() {
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        if (Unconfirmed(p)) {
            return false;
        }
    }
    for (uint32_t tv = 0; tv < g_panels.tvs; ++tv) {
        if (OnScreen(tv) > PanelCap()) {
            return false;
        }
    }
    return true;
}

// A panel's places: its seated players' (a moved box's stays, empty, until it is confirmed), then the boxes moved in.
uint32_t SlotsOn(uint32_t tv) {
    uint32_t n = 0;
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        n += g_panels.seat[p] == static_cast<int8_t>(tv) || g_panels.now[p] == static_cast<int8_t>(tv) ? 1u : 0u;
    }
    return n;
}

// Panel geometry in pixels: its left edge and width (a panel over its cap grows a column).
struct PanelBox {
    float x0, w;
    uint32_t cols;
};
std::array<PanelBox, kMaxTvs> PanelGeometry() {
    std::array<PanelBox, kMaxTvs> out{};
    const uint32_t rows = PanelRows();
    float total = 0.0f;
    for (uint32_t tv = 0; tv < g_panels.tvs; ++tv) {
        const uint32_t cols = std::max(PanelCols(), (SlotsOn(tv) + rows - 1) / rows);
        out[tv].cols = cols;
        out[tv].w = static_cast<float>(cols) * kBoxW + static_cast<float>(cols - 1) * kColGap + 2.0f * kPadX;
        total += out[tv].w;
    }
    const float gap = g_panels.tvs == 2 ? 70.0f : 44.0f;
    total += gap * static_cast<float>(g_panels.tvs - 1);
    float x = (1920.0f - total) / 2.0f;
    for (uint32_t tv = 0; tv < g_panels.tvs; ++tv) {
        out[tv].x0 = x;
        x += out[tv].w + gap;
    }
    return out;
}

void Rumble(uint32_t p, bool on) {
    if (!PAD_HLE_RumbleEnabled()) {
        return;
    }
    constexpr uint32_t kRumble = 1, kStop = 0; // PAD_MOTOR_RUMBLE, PAD_MOTOR_STOP
    if (p < kNativeLocals) {
        PADControlMotor(p, on ? kRumble : kStop);
    } else {
        PadExtraControlMotor(p - kNativeLocals, on ? kRumble : kStop);
    }
}
void ThatsMe(uint32_t p) {
    if (g_panels.flash[p] == 0 && g_panels.rumble[p] == 0) {
        g_panels.rumble[p] = 9;
        Rumble(p, true);
    }
    g_panels.flash[p] = kFlashFrames;
}

void Move(uint32_t p, int dir) {
    const int tvs = static_cast<int>(g_panels.tvs);
    g_panels.now[p] = static_cast<int8_t>((g_panels.now[p] + dir + tvs) % tvs);
    ThatsMe(p);
    RT_LOGF("eight-view", "screen settings: player %u moves to screen %d (%u there, %u fit)%s%c", p + 1, g_panels.now[p] + 1,
            OnScreen(static_cast<uint32_t>(g_panels.now[p])), PanelCap(), Unconfirmed(p) ? "; not confirmed" : "", 10);
}
void Confirm(uint32_t p) {
    g_panels.seat[p] = g_panels.now[p];
    ThatsMe(p);
    RT_LOGF("eight-view", "screen settings: player %u confirms screen %d%s%c", p + 1, g_panels.now[p] + 1,
            PanelsReady() ? "; everyone fits: OK goes on" : "", 10);
}
void Undo(uint32_t p) {
    g_panels.now[p] = g_panels.seat[p];
    ThatsMe(p);
    RT_LOGF("eight-view", "screen settings: player %u back to screen %d%c", p + 1, g_panels.now[p] + 1, 10);
}

// One player's input this read (buttons; the stick folded into left / right).
void PlayerInput(uint32_t p, uint16_t buttons, int8_t stickX) {
    constexpr int kOn = 40, kHold = 30;
    const uint16_t lastDir = g_panels.last[p] & (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
    if (stickX > ((lastDir & PAD_BUTTON_RIGHT) ? kHold : kOn)) {
        buttons |= PAD_BUTTON_RIGHT;
    } else if (stickX < -((lastDir & PAD_BUTTON_LEFT) ? kHold : kOn)) {
        buttons |= PAD_BUTTON_LEFT;
    }
    const uint16_t pressed = static_cast<uint16_t>(buttons & ~g_panels.last[p]);
    g_panels.last[p] = buttons;
    const uint16_t dir = buttons & (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT);
    g_panels.held[p] = dir == 0 ? 0u : g_panels.held[p] + 1u;
    const bool tick = dir != 0 && (g_panels.held[p] == 1 || (g_panels.held[p] > 20 && g_panels.held[p] % 15 == 0));
    if (tick) {
        Move(p, (dir & PAD_BUTTON_RIGHT) ? 1 : -1);
    }
    if ((pressed & PAD_BUTTON_A) != 0 && Unconfirmed(p)) {
        Confirm(p);
        g_panels.aUsed[p] = true;
    } else if ((pressed & PAD_BUTTON_B) != 0 && Unconfirmed(p)) {
        Undo(p);
        g_panels.bUsed[p] = true;
    } else if (pressed != 0 && !tick) {
        ThatsMe(p);
    }
}

// MKW_TEST_SCREEN_WALK=1 (test, pictures): player 3 says "that's me" at 1 s; player N/2 (the last of screen 1) pushes
// right at 2 s (unconfirmed) and presses A at 3.5 s (screen 2 is over: OK waits); player N/2+1 (the first of screen 2)
// pushes left at 4.5 s and presses A at 5.5 s (everyone fits); OK at 6 s.
bool TestWalk() {
    static const bool s_on = EnvSwitches::Get("MKW_TEST_SCREEN_WALK") != nullptr;
    return s_on;
}
void Walk(CpuContext* ctx) {
    if (!TestWalk() || g_panels.walk > 400) {
        return;
    }
    const uint32_t t = ++g_panels.walk;
    const uint32_t mover = std::min<uint32_t>(PanelPlayers() / 2, PanelPlayers()) - 1; // player N/2
    const auto press = [&](uint32_t p, uint16_t b) {
        PlayerInput(p, b, 0);
        PlayerInput(p, 0, 0);
    };
    if (t == 60) {
        RT_LOGF("eight-view", "screen settings: test: player 3 presses X%c", 10);
        press(2, PAD_BUTTON_X);
    } else if (t == 120) {
        press(mover, PAD_BUTTON_RIGHT);
    } else if (t == 210) {
        press(mover, PAD_BUTTON_A);
    } else if (t == 270) {
        press(mover + 1, PAD_BUTTON_LEFT);
    } else if (t == 330) {
        press(mover + 1, PAD_BUTTON_A);
    } else if (t == 361 && IsGuestPointer(g_confirmOkButton)) {
        RT_LOGF("eight-view", "screen settings: test: OK%c", 10);
        const uint32_t confirm = mkw::SectionMgr::Get().Section().Page(mkw::page::kConfirmPads);
        const CpuContext saved = *ctx;
        ctx->gpr[3] = confirm;
        ctx->gpr[4] = g_confirmOkButton;
        ctx->gpr[5] = g_confirmOkPlayer;
        ConfirmPads_OnOkButtonClick_80605260(ctx);
        *ctx = saved;
    }
}

void LogControls(const char* what, uint32_t page) {
    if (!IsGuestPointer(page)) {
        return;
    }
    const uint32_t group = page + 36;
    const uint32_t controls = Memory::Read32(group), count = Memory::Read32(group + 0x10);
    for (uint32_t k = 0; IsGuestPointer(controls) && k < count && k < 48; ++k) {
        const uint32_t c = Memory::Read32(controls + k * 4);
        if (!IsGuestPointer(c)) {
            continue;
        }
        const mkw::ui::UIControl u(c);
        const uint32_t root = u.RootPanePointer().Get();
        char name[17] = {};
        if (IsGuestPointer(root)) {
            for (uint32_t i = 0; i < 16; ++i) {
                name[i] = static_cast<char>(Memory::Read8(root + 0xBC + i));
            }
        }
        RT_LOGF("eight-view", "screen settings: %s control %u at %08x: vtable %08x, x %.1f y %.1f scale %.2f, id %u, "
                              "root '%s'%c",
                what, k, c, u.Vtable().Get(), Memory::ReadFloat32(c + kControlPos), Memory::ReadFloat32(c + kControlPos + 4),
                Memory::ReadFloat32(c + kControlPos + 0xC), Memory::Read32(c + 576), name, 10);
    }
}

// ConfirmPads' OK and Reset ("Revise"): its two PushButtons (button/ctrl/PlayerEntryButton.brctr, variants "OK"
// and "Reset"), controls 1 and 2 of the page, by the button id at +576: 2 OK (the upper, y 40), 1 Reset (y -43)
// (the controls' log, Dec 13).
void FindConfirmButtons(uint32_t confirm) {
    const uint32_t group = confirm + 36;
    const uint32_t controls = Memory::Read32(group), count = Memory::Read32(group + 0x10);
    g_panels.okButton = g_panels.resetButton = 0;
    for (uint32_t k = 1; IsGuestPointer(controls) && k < count && k < 3; ++k) {
        const uint32_t c = Memory::Read32(controls + k * 4);
        if (!IsGuestPointer(c)) {
            continue;
        }
        const uint32_t id = Memory::Read32(c + 576);
        if (id == 2 && g_panels.okButton == 0) {
            g_panels.okButton = c;
        } else if (id == 1 && g_panels.resetButton == 0) {
            g_panels.resetButton = c;
        }
    }
}

// ConfirmPads' instruction line: its control 4, when it is a CtrlMenuInstructionText (the class of RegisterPad's
// +2680 line, menu_texts.part.h kRegisterPadInstruction).
uint32_t ConfirmBand(uint32_t confirm) {
    const uint32_t reg = mkw::SectionMgr::Get().Section().Page(kRegisterPadPage);
    const uint32_t multi = mkw::SectionMgr::Get().Section().Page(kMultiPlayerPage);
    uint32_t known = IsGuestPointer(reg) ? Memory::Read32(reg + kRegisterPadInstruction) : 0u;
    if (!IsGuestPointer(known) && IsGuestPointer(multi)) {
        known = Memory::Read32(multi + kMultiPlayerInstruction); // (VS / Battle's line, the same class)
    }
    RT_LOGF("eight-view", "screen settings: the instruction line class %08x%c", IsGuestPointer(known) ? Memory::Read32(known) : 0u, 10);
    const uint32_t controls = Memory::Read32(confirm + 36), count = Memory::Read32(confirm + 36 + 0x10);
    for (uint32_t k = 0; IsGuestPointer(controls) && IsGuestPointer(known) && k < count && k < 16; ++k) {
        const uint32_t c = Memory::Read32(controls + k * 4);
        if (IsGuestPointer(c) && Memory::Read32(c) == Memory::Read32(known)) {
            return c;
        }
    }
    // (Neither page's line known: the page's control 4, the one at 0, 0 that is none of title, buttons and Back.)
    if (IsGuestPointer(controls) && count == 5) {
        return Memory::Read32(controls + 4 * 4);
    }
    RT_LOGF("eight-view", "screen settings: ConfirmPads' instruction line not found%c", 10);
    return 0;
}

// The layout's panes, all of a control's, with what kind each is (nw4r::lyt, by the GetVtxColor its vtable holds, as
// wipe.part.h: Picture's colours at +0xD8, TextBox's at +0xDC, Window's at +0xE8).
enum class PaneSort : uint8_t { Other, Picture, Text, Window };
PaneSort SortOf(uint32_t pane) {
    const uint32_t vtable = Memory::Read32(pane);
    for (uint32_t i = 0; IsGuestPointer(vtable) && i < 48; ++i) {
        const uint32_t fn = Memory::Read32(vtable + i * 4);
        if (fn == MKW_GADDR(8007B180)) return PaneSort::Picture;
        if (fn == MKW_GADDR(8007B7B0)) return PaneSort::Text;
        if (fn == MKW_GADDR(8007D110)) return PaneSort::Window;
    }
    return PaneSort::Other;
}
template <typename F> void EachPane(uint32_t pane, F&& f, uint32_t depth = 0) {
    if (!IsGuestPointer(pane) || depth > 8) {
        return;
    }
    f(pane, depth);
    const mkw::ui::Pane p(pane);
    const uint32_t head = p.ChildListHead();
    uint32_t node = Memory::Read32(head);
    for (uint32_t i = 0; i < p.ChildCount().Get() && i < 64 && node != head && IsGuestPointer(node); ++i) {
        EachPane(node - mkw::ui::Pane::kLinkOffset, f, depth + 1);
        node = Memory::Read32(node);
    }
}
uint32_t RootOf(uint32_t control) {
    return IsGuestPointer(control) ? mkw::ui::UIControl(control).RootPanePointer().Get() : 0u;
}
// A pane's colours set to rgba (text: both; picture, window: the four corners).
void Tint(uint32_t pane, uint32_t rgba) {
    switch (SortOf(pane)) {
    case PaneSort::Picture: for (uint32_t k = 0; k < 4; ++k) Memory::Write32(pane + 0xD8 + k * 4, rgba); break;
    case PaneSort::Text: for (uint32_t k = 0; k < 2; ++k) Memory::Write32(pane + 0xDC + k * 4, rgba); break;
    case PaneSort::Window: for (uint32_t k = 0; k < 4; ++k) Memory::Write32(pane + 0xE8 + k * 4, rgba); break;
    default: break;
    }
}
// The whole control dimmed or lit: its root's alpha, taken on by every pane under it (flag 2, as the team page's full
// team's button, menu_team_select.part.h; without it the button's own panes kept theirs and OK looked lit).
void SetControlAlpha(uint32_t control, uint8_t alpha) {
    const uint32_t root = RootOf(control);
    if (!IsGuestPointer(root)) {
        return;
    }
    mkw::ui::Pane(root).Alpha().Set(alpha);
    mkw::ui::Pane(root).Flags().Set(static_cast<uint8_t>(mkw::ui::Pane(root).Flags().Get() | 2u));
    EachPane(root, [](uint32_t pane, uint32_t) {
        mkw::ui::Pane(pane).Flags().Set(static_cast<uint8_t>(mkw::ui::Pane(pane).Flags().Get() | 2u));
    });
}
// A plate (a panel's, or the place a moved box left): the button's art, its text hidden, darkened, scaled to w x h px.
void PlacePlate(uint32_t control, float cx, float cy, float w, float h, uint32_t rgba, uint8_t alpha) {
    if (!IsGuestPointer(control)) {
        return;
    }
    mkw::ui::UIControl(control).Hidden().Set(0);
    const float sx = w / (kPlateW * kCtrlPxX), sy = h / (kPlateH * kCtrlPxY);
    SetPos(control, UnitX(cx), UnitY(cy), sx, sy);
    Memory::WriteFloat32(control + 0x4C, UnitX(cx) + Memory::ReadFloat32(control + 0x34));
    Memory::WriteFloat32(control + 0x50, UnitY(cy) + Memory::ReadFloat32(control + 0x38));
    Memory::WriteFloat32(control + 0x58, sx * Memory::ReadFloat32(control + 0x40));
    Memory::WriteFloat32(control + 0x5C, sy * Memory::ReadFloat32(control + 0x44));
    EachPane(RootOf(control), [rgba](uint32_t pane, uint32_t) {
        if (SortOf(pane) == PaneSort::Text) {
            mkw::ui::Pane(pane).Flags().Set(static_cast<uint8_t>(mkw::ui::Pane(pane).Flags().Get() & ~1u));
        } else {
            Tint(pane, rgba);
        }
    });
    SetControlAlpha(control, alpha);
    // Under the boxes: a higher draw order (+0x7C, hud.part.h kCtrlDrawOrder) is drawn earlier (tried Dec 13: -1 drew
    // the plates over the boxes, +1 under; moving them in the page's control list did nothing).
    const uint32_t box = Box(0);
    Memory::WriteFloat32(control + 0x7C, (IsGuestPointer(box) ? Memory::ReadFloat32(box + 0x7C) : 0.0f) + 1.0f);
}
// OK dimmed while it waits: its panes' colours at a third (their alpha left to the button's animations, which
// ConfirmPads runs after RegisteredPads' update and which set the panes' alpha, so a dimmed alpha didn't show).
void DimOk(bool dim) {
    if (!IsGuestPointer(g_panels.okButton)) {
        return;
    }
    if (g_panels.okColours.empty()) {
        EachPane(RootOf(g_panels.okButton), [](uint32_t pane, uint32_t) {
            const PaneSort sort = SortOf(pane);
            const uint32_t at = sort == PaneSort::Picture ? 0xD8 : sort == PaneSort::Text ? 0xDC : sort == PaneSort::Window ? 0xE8 : 0;
            const uint32_t n = sort == PaneSort::Text ? 2 : 4;
            for (uint32_t k = 0; at != 0 && k < n; ++k) {
                g_panels.okColours.push_back({pane + at + k * 4, Memory::Read32(pane + at + k * 4)});
            }
        });
    }
    for (const auto& [addr, colour] : g_panels.okColours) {
        uint32_t rgb = colour & 0xFFFFFF00u;
        if (dim) {
            const uint32_t r = (colour >> 24) * 30 / 100, g = (colour >> 16 & 0xFF) * 30 / 100, b = (colour >> 8 & 0xFF) * 30 / 100;
            rgb = r << 24 | g << 16 | b << 8;
        }
        Memory::Write32(addr, rgb | (Memory::Read32(addr) & 0xFFu));
    }
}
void Hide(uint32_t control) {
    if (IsGuestPointer(control)) {
        mkw::ui::UIControl(control).Hidden().Set(1);
    }
}

// Every frame while the page is up: the boxes into their panels (bouncing, blinking), OK in the middle under them.
void PlacePanels() {
    const auto geo = PanelGeometry();
    // Too wide for the screen (panels grown over their limit, 3 TVs): everything smaller, about the middle and the top.
    const float total = geo[g_panels.tvs - 1].x0 + geo[g_panels.tvs - 1].w - geo[0].x0;
    const float fit = std::min(1.0f, 1860.0f / total);
    auto fx = [fit](float x) { return 960.0f + (x - 960.0f) * fit; };
    auto fy = [fit](float y) { return kTop + (y - kTop) * fit; };
    const float blink = static_cast<float>(g_panels.ticks % 30u) / 30.0f;
    const float panelH = kHead + static_cast<float>(PanelRows()) * kBoxH + kRowGap + kPadB;
    auto cellX = [&](uint32_t tv, uint32_t i) {
        return geo[tv].x0 + kPadX + static_cast<float>(i % geo[tv].cols) * (kBoxW + kColGap) + kBoxW / 2.0f;
    };
    auto cellY = [&](uint32_t tv, uint32_t i) {
        return kTop + kHead + static_cast<float>(i / geo[tv].cols) * (kBoxH + kRowGap) + kBoxH / 2.0f;
    };
    // Each panel's places: seated players first (number order), then the boxes moved in (number order).
    std::array<uint32_t, kMaxTvs> place{};
    std::array<int32_t, kMaxLocals> boxAt{}, leftAt{};
    boxAt.fill(-1);
    leftAt.fill(-1);
    for (uint32_t pass = 0; pass < 2; ++pass) {
        for (uint32_t p = 0; p < PanelPlayers(); ++p) {
            const uint32_t seat = static_cast<uint32_t>(std::max<int8_t>(0, g_panels.seat[p])) % g_panels.tvs;
            const uint32_t now = static_cast<uint32_t>(std::max<int8_t>(0, g_panels.now[p])) % g_panels.tvs;
            if (pass == 0) {
                const int32_t at = static_cast<int32_t>(seat * 64u + place[seat]++);
                (seat == now ? boxAt : leftAt)[p] = at;
            } else if (seat != now) {
                boxAt[p] = static_cast<int32_t>(now * 64u + place[now]++);
            }
        }
    }
    uint32_t spot = 0, arrows = 0;
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        const uint32_t box = Box(p);
        if (!IsGuestPointer(box) || boxAt[p] < 0) {
            continue;
        }
        const uint32_t tv = static_cast<uint32_t>(boxAt[p]) / 64u, i = static_cast<uint32_t>(boxAt[p]) % 64u;
        const float cx = fx(cellX(tv, i));
        float cy = fy(cellY(tv, i));
        uint8_t alpha = 255;
        if (g_panels.flash[p] > 0) {
            const float t = static_cast<float>(kFlashFrames - g_panels.flash[p]) / static_cast<float>(kFlashFrames);
            cy -= 26.0f * std::fabs(std::sin(t * 3.14159f * 2.0f)) * (1.0f - 0.5f * t); // two hops, dying out
            alpha = (g_panels.flash[p] / 5u) % 2u == 0 ? 255 : 110;
        } else if (Unconfirmed(p)) {
            alpha = static_cast<uint8_t>(140.0f + 115.0f * std::fabs(std::sin(blink * 3.14159f))); // blinking
            cy -= 12.0f;
        }
        MovePlace(box, UnitX(cx), UnitY(cy), kBoxScale * fit);
        const uint32_t root = RootOf(box);
        if (IsGuestPointer(root)) {
            mkw::ui::Pane(root).Alpha().Set(alpha);
        }
        // A moving box: the Vehicles page's arrows either side, and a dark place where it was.
        if (Unconfirmed(p)) {
            if (arrows < kArrowPairs) {
                const float nudge = 4.0f * std::fabs(std::sin(blink * 3.14159f * 2.0f));
                for (uint32_t side = 0; side < 2; ++side) {
                    const uint32_t arrow = g_panels.arrow[arrows * 2 + side];
                    if (!IsGuestPointer(arrow)) {
                        continue;
                    }
                    mkw::ui::UIControl(arrow).Hidden().Set(0);
                    const float ax = cx + (side == 0 ? -1.0f : 1.0f) * (kBoxW * fit / 2.0f + 6.0f + nudge);
                    MovePlace(arrow, UnitX(ax), UnitY(cy), kArrowScale * fit);
                }
                ++arrows;
            }
            if (spot < kSpots && leftAt[p] >= 0) {
                const uint32_t ltv = static_cast<uint32_t>(leftAt[p]) / 64u, li = static_cast<uint32_t>(leftAt[p]) % 64u;
                PlacePlate(g_panels.spot[spot++], fx(cellX(ltv, li)), fy(cellY(ltv, li)), kBoxW * fit, kBoxH * fit, 0x5A5A68FFu,
                           150);
            }
        }
    }
    for (; spot < kSpots; ++spot) {
        Hide(g_panels.spot[spot]);
    }
    for (uint32_t k = arrows * 2; k < g_panels.arrow.size(); ++k) {
        Hide(g_panels.arrow[k]);
    }
    for (uint32_t tv = 0; tv < kMaxTvs; ++tv) {
        const uint32_t header = g_panels.header[tv];
        if (tv >= g_panels.tvs) {
            Hide(header);
            Hide(g_panels.frame[tv]);
            continue;
        }
        const bool over = OnScreen(tv) > PanelCap();
        // The panel's plate: the game's button art, stretched and darkened; red-ish while the screen is over.
        PlacePlate(g_panels.frame[tv], fx(geo[tv].x0 + geo[tv].w / 2.0f), fy(kTop + panelH / 2.0f), geo[tv].w * fit, panelH * fit,
                   over ? 0xA03030FFu : 0x4A4A58FFu, 170);
        if (!IsGuestPointer(header)) {
            continue;
        }
        mkw::ui::UIControl(header).Hidden().Set(0);
        constexpr float kHeaderScale = 0.55f;
        MovePlace(header, UnitX(fx(geo[tv].x0 + geo[tv].w / 2.0f)), UnitY(fy(kTop + kHead / 2.0f)), kHeaderScale * std::max(0.8f, fit));
        const uint32_t says = OnScreen(tv) << 8 | PanelCap();
        if (g_panels.headerText[tv] != says) {
            g_panels.headerText[tv] = says;
            char text[48];
            std::snprintf(text, sizeof(text), "Screen %u    %u / %u", tv + 1, OnScreen(tv), PanelCap());
            SetControlText(header, EightViewCustomMessage(2501, text)); // (2501: the button's own Revise, for its style)
        }
        // Over: the count (the whole header's text) red.
        if (g_panels.headerRed[tv] != 1u + over) {
            const bool was = g_panels.headerRed[tv] == 2u;
            g_panels.headerRed[tv] = 1u + over;
            EachPane(RootOf(header), [over, was](uint32_t pane, uint32_t) {
                if (SortOf(pane) != PaneSort::Text) {
                    return;
                }
                if (over && !was) {
                    g_panels.textColour[0] = Memory::Read32(pane + 0xDC); // (the game's, to put back)
                    g_panels.textColour[1] = Memory::Read32(pane + 0xE0);
                }
                if (over) {
                    Tint(pane, 0xFF3C3CFFu);
                } else if (was) {
                    Memory::Write32(pane + 0xDC, g_panels.textColour[0]);
                    Memory::Write32(pane + 0xE0, g_panels.textColour[1]);
                }
            });
        }
    }
    SetBand();
    const float bottom = fy(kTop + panelH);
    if (IsGuestPointer(g_panels.okButton)) {
        const float okScale = Memory::ReadFloat32(g_panels.okButton + kControlPos + 0xC);
        MovePlace(g_panels.okButton, UnitX(960.0f), UnitY(bottom + 22.0f + 56.0f), okScale);
        DimOk(!PanelsReady()); // not pressable (PanelsHoldOk)
    }
    if (IsGuestPointer(g_panels.resetButton)) {
        mkw::ui::UIControl(g_panels.resetButton).Hidden().Set(1);
    }
}

void SetControlText(uint32_t control, uint32_t message) {
    CpuContext* ctx = g_panelsCtx;
    if (ctx == nullptr || !IsGuestPointer(control)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control;
    ctx->gpr[4] = message;
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
    *ctx = saved;
}
// The bottom band (ConfirmPads' instruction line): what to do now.
void SetBand() {
    uint32_t over = 0;
    for (uint32_t tv = 0; tv < g_panels.tvs && over == 0; ++tv) {
        over = OnScreen(tv) > PanelCap() ? tv + 1 : 0u;
    }
    bool moving = false;
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        moving |= Unconfirmed(p);
    }
    uint32_t room = 0; // a screen with room, to send someone to
    for (uint32_t tv = 0; tv < g_panels.tvs && room == 0; ++tv) {
        room = OnScreen(tv) < PanelCap() ? tv + 1 : 0u;
    }
    const uint32_t says = over != 0 ? 10u + over + 16u * room : moving ? 1u : 0u;
    CpuContext* ctx = g_panelsCtx;
    if (says == g_panels.bandSays || !IsGuestPointer(g_panels.band) || ctx == nullptr) {
        return;
    }
    g_panels.bandSays = says;
    char text[96];
    if (over != 0 && room != 0) {
        std::snprintf(text, sizeof(text), "Screen %u is over. Somebody there, move to Screen %u.", over, room);
    } else if (over != 0) {
        std::snprintf(text, sizeof(text), "Screen %u is over. Somebody there, move.", over);
    } else if (moving) {
        std::snprintf(text, sizeof(text), "Control Stick: change screen.  A: confirm.  B: undo.");
    } else {
        std::snprintf(text, sizeof(text), "Move your box with the Control Stick. Then press OK.");
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = g_panels.band;
    ctx->gpr[4] = EightViewCustomMessage(kInstructionStyleMessage, text);
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(807E9A38)(ctx); // CtrlMenuInstructionText::SetMessage
    *ctx = saved;
}

// A control's place, all three of its copies: its own (+0x4), its base (+0x1C) and the drawn one (+0x4C), which is
// the base plus the page's slide animation (+0x34) and is worked out only while that animation runs (the log of a
// box's fields, Dec 13: a place written after the page had slid in didn't show).
void MovePlace(uint32_t control, float x, float y, float scale) {
    SetPos(control, x, y, scale, scale);
    Memory::WriteFloat32(control + 0x4C, x + Memory::ReadFloat32(control + 0x34));
    Memory::WriteFloat32(control + 0x50, y + Memory::ReadFloat32(control + 0x38));
    Memory::WriteFloat32(control + 0x58, scale * Memory::ReadFloat32(control + 0x40));
    Memory::WriteFloat32(control + 0x5C, scale * Memory::ReadFloat32(control + 0x44));
}

void SavePlaces() {
    if (g_panels.placesSaved) {
        return;
    }
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        if (IsGuestPointer(Box(p))) {
            g_panels.base[p] = ReadPlace(Box(p));
        }
    }
    g_panels.placesSaved = true;
}
void RestorePlaces() {
    if (!g_panels.placesSaved) {
        return;
    }
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        const uint32_t box = Box(p);
        if (IsGuestPointer(box)) {
            MovePlace(box, g_panels.base[p].x, g_panels.base[p].y, g_panels.base[p].sx);
            const uint32_t root = mkw::ui::UIControl(box).RootPanePointer().Get();
            if (IsGuestPointer(root)) {
                mkw::ui::Pane(root).Alpha().Set(255);
            }
        }
        if (g_panels.rumble[p] > 0) {
            Rumble(p, false);
            g_panels.rumble[p] = 0;
        }
    }
    if (IsGuestPointer(g_panels.resetButton)) {
        mkw::ui::UIControl(g_panels.resetButton).Hidden().Set(0);
    }
    for (uint32_t header : g_panels.header) {
        Hide(header);
    }
    for (uint32_t c : g_panels.frame) {
        Hide(c);
    }
    for (uint32_t c : g_panels.spot) {
        Hide(c);
    }
    for (uint32_t c : g_panels.arrow) {
        Hide(c);
    }
    g_panels.headerText = {};
    g_panels.headerRed = {};
    if (IsGuestPointer(g_panels.band) && g_panels.bandSays != 0xFFFFFFFFu && g_panelsCtx != nullptr) {
        CpuContext* ctx = g_panelsCtx;
        const CpuContext saved = *ctx;
        ctx->gpr[3] = g_panels.band;
        ctx->gpr[4] = kConfirmPadsInstruction; // the game's own "Here are the controllers that will be used."
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(807E9A38)(ctx);
        *ctx = saved;
    }
    g_panels.bandSays = 0xFFFFFFFFu;
    DimOk(false);
    g_panels.okColours.clear();
    g_panels.placesSaved = false;
}

void SetPanelWords(CpuContext* ctx, uint32_t confirm, bool ours) {
    uint32_t title = PageTitleControl(g_panels.confirm);
    if (title == 0) {
        title = PageTitleControl(g_connect.page);
    }
    const uint32_t game = TitleMessageOf(title);
    if (title != 0 && game != 0) {
        SetTitleMessage(ctx, title, ours ? EightViewCustomMessage(game, "Screen Settings") : game);
    }
    (void)confirm;
}
} // namespace

// Into panels mode (How many screens?'s Two Screens, or ConfirmPads with MKW_DUAL_DISPLAY=1).
void PanelsEnter(bool direct) {
    g_panels.mode = true;
    g_panels.direct = direct;
    g_panels.tvs = TestTvs();
    if (!g_panels.seated) {
        SeatEveryone();
    }
    g_panels.now = g_panels.seat;
    g_panels.flash = {};
    g_panels.ticks = 0;
    g_panels.walk = 0;
    g_panels.last.fill(0xFFFF); // (nothing counts as pressed until released)
}
bool PanelsMode() { return g_panels.mode; }

// The pad read (menu_shared_pages.part.h EightViewSharedPagesRead, first): every player's input while the page is up.
void EightViewPanelsRead(const PADStatus* statuses) {
    g_panels.aUsed = {};
    g_panels.bUsed = {};
    if (!g_panels.mode || !g_panels.placesSaved) {
        return;
    }
    for (uint32_t p = 0; p < PanelPlayers() && p < PAD_MAX_CONTROLLERS; ++p) {
        const PADStatus& s = statuses[p];
        if (s.err != PAD_ERR_NONE) {
            continue;
        }
        PlayerInput(p, s.button, s.stickX);
    }
}

// ConfirmPads::OnActivate (after the game's): into panels mode with MKW_DUAL_DISPLAY=1; the page laid out.
void PanelsOnConfirmActivate(CpuContext* ctx, uint32_t confirm) {
    const char* dual = EnvSwitches::Get("MKW_DUAL_DISPLAY");
    if (!g_panels.mode && dual != nullptr && std::strcmp(dual, "1") == 0 && ScreenSettingsPossible() &&
        (EightPlayerSettingTwoScreenPreview() || DisplayCount() >= 2)) {
        PanelsEnter(true);
    }
    if (!g_panels.mode) {
        return;
    }
    if (!g_panels.logged) {
        g_panels.logged = true;
        LogControls("RegisteredPads", g_connect.page);
        LogControls("ConfirmPads", confirm);
    }
    FindConfirmButtons(confirm);
    g_panels.confirm = confirm;
    g_panels.band = ConfirmBand(confirm);
    g_panelsCtx = ctx;
    SavePlaces();
    PlacePanels();
    SetPanelWords(ctx, confirm, true);
    char seats[kMaxLocals * 2 + 1] = {};
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        seats[p * 2] = static_cast<char>('1' + g_panels.seat[p]);
        seats[p * 2 + 1] = ' ';
    }
    RT_LOGF("eight-view", "screen settings: shown for players 1-%u on %u screens, %u a screen; they start on %s(confirmed)%c",
            PanelPlayers(), g_panels.tvs, PanelCap(), seats, 10);
}

// RegisteredPads' update (menu_texts.part.h): the panels each frame.
void PanelsUpdate(CpuContext* ctx) {
    if (!g_panels.mode || !g_panels.placesSaved) {
        return;
    }
    ++g_panels.ticks;
    g_panelsCtx = ctx;
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        if (g_panels.flash[p] > 0) {
            --g_panels.flash[p];
        }
        if (g_panels.rumble[p] > 0 && --g_panels.rumble[p] == 0) {
            Rumble(p, false);
        }
    }
    Walk(ctx);
    PlacePanels();
}

// Out of panels mode: the boxes and buttons back as Controller Registration has them.
void PanelsLeave(CpuContext* ctx) {
    if (!g_panels.mode) {
        return;
    }
    g_panelsCtx = ctx;
    RestorePlaces();
    SetPanelWords(ctx, 0, false);
    g_panels.mode = false;
}

// ConfirmPads' OK (menu_texts.part.h, before the game's): held while a box is unconfirmed or a screen over; the
// player whose A confirmed their box this read doesn't press OK with it. Returns true when the press is taken.
bool PanelsHoldOk(uint32_t player) {
    if (!g_panels.mode) {
        return false;
    }
    if (player < kMaxLocals && g_panels.aUsed[player]) {
        return true;
    }
    if (TestWalk() && g_panels.walk < 360) {
        return true; // (test: the menu boot's A waits for the walk)
    }
    if (!PanelsReady()) {
        RT_LOGF("eight-view", "screen settings: OK waits (a box unconfirmed or a screen over)%c", 10);
        return true;
    }
    return false;
}

// ConfirmPads' OK went on (menu_texts.part.h, after the game's): the seating is the race's; VS / Battle next.
bool PanelsAfterOk(CpuContext* ctx) {
    if (!g_panels.mode) {
        return false;
    }
    std::array<int8_t, kMaxLocals> display{};
    display.fill(-1);
    char text[kMaxLocals * 2 + 1] = {};
    for (uint32_t p = 0; p < PanelPlayers(); ++p) {
        display[p] = static_cast<int8_t>(std::min<int>(g_panels.seat[p], 1)); // (the race takes 2 TVs)
        text[p * 2] = static_cast<char>('1' + g_panels.seat[p]);
        text[p * 2 + 1] = ' ';
    }
    g_screenSettings.display = display;
    g_screenSettings.chosen = true;
    RT_LOGF("eight-view", "screen settings: players 1-%u on screens %s%c", PanelPlayers(), text, 10);
    PanelsLeave(ctx);
    ScreenCountChosenTwo(); // menu_screen_count.part.h: VS / Battle comes up as itself, the race on two displays
    return true;
}

// ConfirmPads' B (OnBackPress, the Back button): back to How many screens? (the game's with MKW_DUAL_DISPLAY=1). A B
// that undid a box this read is taken. Returns true when handled here.
bool PanelsBack(CpuContext* ctx, uint32_t confirm, uint32_t player) {
    if (!g_panels.mode) {
        return false;
    }
    if (player < kMaxLocals && g_panels.bUsed[player]) {
        return true;
    }
    if (g_panels.direct) {
        PanelsLeave(ctx);
        return false;
    }
    PanelsLeave(ctx);
    ScreenCountAgain(); // menu_screen_count.part.h
    const CpuContext saved = *ctx;
    ctx->gpr[3] = confirm;
    ctx->gpr[4] = kMultiPlayerPage;
    ctx->fpr[1].d = 0.0;
    MKW_GUEST_FUNC(80837830)(ctx); // Menu::LoadPrevPageWithDelayById(page, id, delay)
    ctx->gpr[3] = confirm;
    ctx->gpr[4] = 6; // the back sound, as B everywhere in the menus
    ctx->gpr[5] = 0xFFFFFFFFu;
    MKW_GUEST_FUNC(80602CF8)(ctx); // Page::PlaySound
    *ctx = saved;
    RT_LOGF("eight-view", "screen settings: B; back to How many screens?%c", 10);
    return true;
}

// RegisteredPads::OnInit (menu_texts.part.h, after players 5-N's boxes): one header a panel, the page's own Revise
// button (button/ctrl/PlayerEntryButton.brctr, variant "Reset"), with no player of the page's cursors (never picked),
// hidden until the page is Screen Settings.
//
// PushButton::Load and ::Init take the page's manager (+56) as a ControlsManipulatorManager; Load adds the button to its
// list. This page has a plain ManipulatorManager (it has no buttons of its own), so they got NULL: the list was guest
// address 0x10, which kept pointing at the last menu's freed buttons (a PushButton never leaves its list), and the
// next menu load walked them and wrote through the last one (doc 40, 4l). So the panels have a manager of their own,
// never activated and never asked for input, which the page shows only during those two calls.
namespace {
constexpr uint32_t kPageManager = 56, kButtonManager = 432; // (the button's: set by Load, with the list)
constexpr uint32_t kControlsManagerSize = 548; // ControlsManipulatorManager, as the game's own pages embed it
uint32_t g_panelsManager = 0;
} // namespace

// PushButton::Init(button) (USA 0x805B5F3C): run as the page is built and again each time it comes up.
extern "C" void PushButton_Init_805bdbe0(CpuContext* ctx) {
    const uint32_t button = ctx->gpr[3];
    if (g_panelsManager == 0 || Memory::Read32(button + kButtonManager) != g_panelsManager) {
        MKW_GUEST_NEXT(805BDBE0)(ctx);
        return;
    }
    const uint32_t page = Memory::Read32(Memory::Read32(button + 100) + 12); // (its control group's, as Init reads it)
    const uint32_t own = Memory::Read32(page + kPageManager);
    Memory::Write32(page + kPageManager, g_panelsManager);
    MKW_GUEST_NEXT(805BDBE0)(ctx);
    Memory::Write32(page + kPageManager, own);
}
REGISTER_NATIVE_WRAPPER_AS(0x805BDBE0, PushButton_Init_805bdbe0, "PushButton_Init_805bdbe0");

void PanelsBuildHeaders(CpuContext* ctx, uint32_t page, uint32_t firstIndex) {
    g_panels.header = {};
    g_panels.frame = {};
    g_panels.spot = {};
    g_panels.arrow = {};
    g_panelsManager = 0;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = 160;
    MKW_GUEST_FUNC(80229DCC)(ctx); // operator new (while the page is built): the names
    const uint32_t s = ctx->gpr[3];
    *ctx = saved;
    if (!IsGuestPointer(s)) {
        return;
    }
    g_panelsManager = NewObject(ctx, kControlsManagerSize, MKW_GADDR(805F09A8)); // ControlsManipulatorManager::__ct
    *ctx = saved;
    if (g_panelsManager == 0) {
        return;
    }
    PutString(s, "button");
    PutString(s + 16, "PlayerEntryButton");
    PutString(s + 40, "Reset");
    PutString(s + 64, "control");
    PutString(s + 72, "MachineArrowLeft");
    PutString(s + 92, "ButtonArrowLeft4");
    PutString(s + 112, "MachineArrowRight");
    PutString(s + 132, "ButtonArrowRight4");
    uint32_t index = firstIndex;
    // One PushButton of the page's (no player of its cursors: never picked), hidden until the page is Screen Settings.
    auto add = [&](uint32_t dir, uint32_t file, uint32_t variant, uint32_t id) -> uint32_t {
        const uint32_t button = NewObject(ctx, 620, MKW_GADDR(805BD3A8)); // PushButton::__ct
        if (button == 0) {
            return 0;
        }
        ctx->gpr[3] = page;
        ctx->gpr[4] = index++;
        ctx->gpr[5] = button;
        ctx->gpr[6] = 0;
        MKW_GUEST_FUNC(8060246C)(ctx); // Page::AddControl
        ctx->gpr[3] = button;
        ctx->gpr[4] = dir;
        ctx->gpr[5] = file;
        ctx->gpr[6] = variant;
        ctx->gpr[7] = 0; // no player of the page's cursor manager
        ctx->gpr[8] = 0;
        ctx->gpr[9] = 0;
        const uint32_t own = Memory::Read32(page + kPageManager);
        Memory::Write32(page + kPageManager, g_panelsManager);
        MKW_GUEST_FUNC(805BD518)(ctx); // PushButton::Load
        Memory::Write32(page + kPageManager, own);
        Memory::Write32(button + 576, id); // (an id of its own)
        mkw::ui::UIControl(button).Hidden().Set(1);
        *ctx = saved;
        return button;
    };
    for (uint32_t tv = 0; tv < kMaxTvs; ++tv) {
        g_panels.frame[tv] = add(s, s + 16, s + 40, 110 + tv);
    }
    for (uint32_t k = 0; k < kSpots; ++k) {
        g_panels.spot[k] = add(s, s + 16, s + 40, 120 + k);
    }
    for (uint32_t tv = 0; tv < kMaxTvs; ++tv) {
        g_panels.header[tv] = add(s, s + 16, s + 40, 100 + tv);
    }
    for (uint32_t k = 0; k < kArrowPairs; ++k) {
        g_panels.arrow[k * 2] = add(s + 64, s + 72, s + 92, 130 + k * 2);
        g_panels.arrow[k * 2 + 1] = add(s + 64, s + 112, s + 132, 131 + k * 2);
    }
    *ctx = saved;
    RT_LOGF("eight-view", "screen settings: %u panel controls built on Controller Registration%c", index - firstIndex, 10);
}

namespace {
// The section's pages go: out of the mode (the seating stays for the session).
void PanelsForget() {
    g_panels.mode = false;
    g_panels.placesSaved = false;
    g_panels.logged = false;
}
} // namespace

// ConfirmPads::OnActivate(page) (USA 0x805E08A0).
extern "C" void ConfirmPads_OnActivate_80605198(CpuContext* ctx) {
    const uint32_t confirm = ctx->gpr[3];
    MKW_GUEST_NEXT(80605198)(ctx);
    PanelsOnConfirmActivate(ctx, confirm);
}
REGISTER_NATIVE_WRAPPER_AS(0x80605198, ConfirmPads_OnActivate_80605198, "ConfirmPads_OnActivate_80605198");

// ConfirmPads::OnBackPress(page, player) (USA 0x805E0BCC) and the Back button's handler (page, button, player, USA
// 0x805E0A48): in panels mode, B undoes a box or goes back to How many screens?.
extern "C" void ConfirmPads_OnBackPress_806054c4(CpuContext* ctx) {
    if (PanelsBack(ctx, ctx->gpr[3], ctx->gpr[4])) {
        return;
    }
    MKW_GUEST_NEXT(806054C4)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x806054C4, ConfirmPads_OnBackPress_806054c4, "ConfirmPads_OnBackPress_806054c4");
extern "C" void ConfirmPads_OnBackButtonClick_80605340(CpuContext* ctx) {
    if (PanelsBack(ctx, ctx->gpr[3], ctx->gpr[5])) {
        return;
    }
    MKW_GUEST_NEXT(80605340)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80605340, ConfirmPads_OnBackButtonClick_80605340, "ConfirmPads_OnBackButtonClick_80605340");

// ConfirmPads' Reset (0x80605204 in the map, which names it OK: see menu_texts.part.h): hidden in panels mode, and a
// cursor that still reaches it does nothing (Reset clears every controller).
extern "C" void ConfirmPads_OnResetButtonClick_80605204(CpuContext* ctx) {
    if (g_panels.mode) {
        return;
    }
    MKW_GUEST_NEXT(80605204)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80605204, ConfirmPads_OnResetButtonClick_80605204, "ConfirmPads_OnResetButtonClick_80605204");
