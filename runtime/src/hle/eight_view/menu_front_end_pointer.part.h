// Part of eight_view_menu.cpp, included from menu_front_end.part.h: the players' pointers on Join (doc 112). Not a
// standalone header; inside its unnamed namespace.
//
// The game's own pointer (DpdPointerControl, Pages::DpdPointer) follows a Wii Remote; ours is the same picture moved
// by the stick, on any controller, for players 1-12 (drawn by front_end_pointer.cpp). As the game's:
//   - the trail: each frame every ghost takes the place of the one before it (the last 15 frames);
//   - pointing at a button selects it (ControlsManipulatorManager::CheckActions, USA/PAL 0x805D63C0): the cursor-on
//     sound (SE_UI_BTN_IN) and a short rumble, for all 12 (the game's: players 1-4); A clicks it.
// Ours: how the stick moves it. Past a dead zone of 14 (of 70) the speed is kSlow at the edge rising with the square
// of the tilt to kFast, and a held stick takes kRampFrames to get there, so a nudge lands on a button and a full tilt
// crosses the page in about 1.3 seconds.
// The stick is only the pointer's; the D-pad is the player's own box (their name tag), and up / down on it hop player
// 1's pointer between their box, Go and Change rules (so a pad without a stick plays too).
struct Pointer {
    bool placed = false;
    float x = 0, y = 0;
    float ramp = 0;       // 0..1, how long the stick has been held
    int target = front_end::kPointNone;
    uint32_t rumble = 0;  // frames left
    std::array<std::array<float, 2>, front_end::kPointerTrail> trail{};
};
std::array<Pointer, PAD_MAX_CONTROLLERS> g_pointers;

constexpr float kPointerSlow = 1.5f, kPointerFast = 26.0f, kRampStart = 0.45f; // dp a frame
constexpr float kRampFrames = 12.0f;
constexpr float kStickDead = 14.0f, kStickFull = 70.0f;

bool PointersUp() { return g_fe.onPage && g_fe.screen == kScreenLobby && !g_fe.rulesOpen; }
// The rumble on pointing at a button (the game's CheckActions asks RequestRumbleByDuration for a short one; the length
// is ours: about a tenth of a second).
constexpr uint32_t kPointerRumble = 6;
void PointerTo(uint32_t port, float x, float y) {
    Pointer& p = g_pointers[port];
    p.x = x;
    p.y = y;
    p.ramp = 0;
}
// Where a pointer rests on a target: its tip on the box's lower right corner (the tag stays readable), or the right
// part of a button.
void PointerHop(uint32_t port, int target) {
    const front_end::PointerRect r = target == front_end::kPointGo      ? front_end::kGoRect
                                     : target == front_end::kPointRules ? front_end::kRulesRect
                                                                        : front_end::JoinBox(port);
    if (target == front_end::kPointBox) PointerTo(port, r.x + 178, r.y + 170);
    else PointerTo(port, r.x + r.w - 90, r.y + r.h - 50);
}
int PointerHit(uint32_t port) {
    const Pointer& p = g_pointers[port];
    if (front_end::JoinBox(port).Has(p.x, p.y)) return front_end::kPointBox;
    if (front_end::kBackRect.Has(p.x, p.y)) return front_end::kPointBack;
    if (port == Picker()) { // (Go and Change rules are player 1's: the user, Dec 22)
        if (front_end::kGoRect.Has(p.x, p.y)) return front_end::kPointGo;
        if (front_end::kRulesRect.Has(p.x, p.y)) return front_end::kPointRules;
    }
    return front_end::kPointNone;
}
void PointerPlace(uint32_t port, int target) {
    Pointer& p = g_pointers[port];
    PointerHop(port, target);
    p.trail.fill({p.x, p.y});
    p.target = target; // (no sound for where it starts)
    p.placed = true;
}
void PointerRumbleOff(uint32_t port) {
    if (g_pointers[port].rumble > 0) {
        g_pointers[port].rumble = 0;
        Rumble(port, false);
    }
}
// Test switch MKW_TEST_FRONT_END_POINTERS=1 (with MKW_TEST_FRONT_END and MKW_CAPTURE_DIR, for a picture): just before
// fe-join is taken some pointers are out over the page, moving: player 1 onto Go, others about.
void PointersPose(uint32_t port, PADStatus& status) {
    static const bool s_on = EnvSwitches::Get("MKW_TEST_FRONT_END_POINTERS") != nullptr;
    struct Pose { uint32_t port; float x, y; int8_t stickX, stickY; };
    static constexpr Pose kPose[] = {{0, 1200, 440, 66, 5}, {4, 640, 560, 40, 40}, {6, 760, 470, -60, 10}, {9, 700, 820, 50, -20}, {11, 900, 740, 0, 0}};
    if (!s_on || g_fe.visits != 1 || g_fe.pageFrames < 16 || g_fe.pageFrames > 32) return;
    for (const Pose& k : kPose) {
        if (k.port != port) continue;
        if (g_fe.pageFrames == 16) PointerTo(port, k.x, k.y), g_pointers[port].trail.fill({k.x, k.y});
        status.err = PAD_ERR_NONE;
        status.stickX = k.stickX;
        status.stickY = k.stickY;
    }
}
// Each frame on our page, before the presses: the sticks move the pointers.
void PointersStep(const PADStatus* statuses, bool waiting) {
    const bool up = PointersUp();
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        Pointer& p = g_pointers[port];
        if (p.rumble > 0 && --p.rumble == 0) Rumble(port, false);
        if (!up || (g_fe.joined >> port & 1u) == 0) {
            // (Left, or another page: placed again next time. Behind the rules it stays where it was.)
            PointerRumbleOff(port);
            if (!g_fe.rulesOpen) p.placed = false;
            continue;
        }
        if (!p.placed) {
            // On their own box; back from a race, player 1 on Go (everyone is set: A plays on).
            PointerPlace(port, port == Picker() && g_fe.visits > 1 && g_fe.pageFrames <= 2 ? front_end::kPointGo : front_end::kPointBox);
        }
        for (uint32_t k = front_end::kPointerTrail - 1; k > 0; --k) p.trail[k] = p.trail[k - 1];
        p.trail[0] = {p.x, p.y};
        PADStatus status = statuses[port];
        PointersPose(port, status);
        if (waiting || g_fe.nextIn > 0 || status.err != PAD_ERR_NONE) {
            p.ramp = 0;
            continue;
        }
        const float sx = status.stickX, sy = status.stickY, len = std::hypot(sx, sy);
        if (len > kStickDead) {
            const float t = std::min((len - kStickDead) / (kStickFull - kStickDead), 1.0f);
            p.ramp = std::min(p.ramp + 1.0f / kRampFrames, 1.0f);
            const float speed = (kPointerSlow + (kPointerFast - kPointerSlow) * t * t) * (kRampStart + (1.0f - kRampStart) * p.ramp);
            p.x = std::clamp(p.x + sx / len * speed, 0.0f, 1919.0f);
            p.y = std::clamp(p.y - sy / len * speed, 0.0f, 1079.0f);
        } else {
            p.ramp = 0;
        }
        const int target = PointerHit(port);
        if (target != p.target) {
            p.target = target;
            if (target != front_end::kPointNone) {
                Sfx(kSndMove, port);
                p.rumble = kPointerRumble;
                Rumble(port, true);
                RT_LOGF("eight-view", "front end: player %u's pointer on %s%c", port + 1,
                        target == front_end::kPointGo ? "Go" : target == front_end::kPointRules ? "Change rules"
                        : target == front_end::kPointBack ? "Back" : "their box", 10);
            }
        }
    }
}
void OpenRules(uint32_t port) {
    g_fe.rulesOpen = true;
    g_fe.focus = kRowMode; // (mode first, then its rules)
    PointerHop(port, front_end::kPointRules); // (where it is again when they close)
    Sfx(kSndRowOk, port);
    RT_LOGF("eight-view", "front end: rules opened%c", 10);
}
// A joined player's presses on Join (LobbyPress; B is its own).
void PointerPress(uint32_t port, uint16_t now) {
    const Pointer& p = g_pointers[port];
    if ((now & (PAD_BUTTON_UP | PAD_BUTTON_DOWN)) != 0 && port == Picker()) {
        // Box, Go, Change rules, round (from open page: the first of them that way).
        const int at = p.target == front_end::kPointGo ? 1 : p.target == front_end::kPointRules ? 2 : 0;
        constexpr int kStops[3] = {front_end::kPointBox, front_end::kPointGo, front_end::kPointRules};
        PointerHop(port, kStops[(at + ((now & PAD_BUTTON_DOWN) != 0 ? 1 : 2)) % 3]);
        return; // (PointersStep's next look plays its sound)
    }
    const bool go = (now & PAD_BUTTON_START) != 0 || ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointGo);
    if (go && port == Picker()) {
        // (Go waits 40 frames after anyone joins: a join's A pressed twice doesn't start; the press is quietly
        // dropped, as the game's pages drop presses while a page slides in.)
        if (g_fe.pageFrames - g_fe.joinedAt >= kGoAfterJoin) TryStart(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointRules && port == Picker()) {
        OpenRules(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointBack) {
        (void)LobbyPress(port, PAD_BUTTON_B);
    }
}
