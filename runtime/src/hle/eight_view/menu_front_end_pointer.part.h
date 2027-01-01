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
// The stick is only the pointer's; the D-pad hops it (so a pad without a stick plays too): along the list or the
// keyboard, and player 1's between their box, Go, Change rules and Players (nobody else has anywhere to go).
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

bool PlayersOpen(); // menu_front_end_players.part.h
void OpenPlayers(uint32_t port);
bool AskOpen(); // menu_front_end_early.part.h, as the next two
uint32_t JoinEnds();
void OpenAsk(uint32_t port);
bool PointersUp() { return g_fe.onPage && g_fe.screen == kScreenLobby && !g_fe.rulesOpen && !PlayersOpen() && !AskOpen(); }
// This player's: on Join, and on the Players screen's keyboard while they rename.
bool PointerUp(uint32_t port) { return PointersUp() || (g_fe.onPage && PlayersRenaming() == static_cast<int>(port)); }
// The rumble on pointing at a button (the game's CheckActions asks RequestRumbleByDuration for a short one; the length
// is ours: about a tenth of a second).
constexpr uint32_t kPointerRumble = 6;
void PointerTo(uint32_t port, float x, float y) {
    Pointer& p = g_pointers[port];
    p.x = x;
    p.y = y;
    p.ramp = 0;
}
// Where a pointer rests on a target: beside the controller on their box (the name stays readable, and the pin on their own box), under a key's letter, or
// on the right part of a button.
void PointerHop(uint32_t port, int target) {
    const front_end::PointerRect r = target == front_end::kPointGo      ? front_end::GoRect()
                                     : target == front_end::kPointRules ? front_end::RulesRect()
                                     : target == front_end::kPointPlayers ? front_end::PlayersRect()
                                     : target == front_end::kPointEnd ? front_end::EndRect()
                                     : target >= front_end::kPointKey && target < front_end::kPointKey + front_end::kKeys
                                         ? front_end::KeyRect(target - front_end::kPointKey)
                                                                        : front_end::JoinBox(port);
    if (target == front_end::kPointBox) PointerTo(port, r.x + 180, r.y + 38);
    else if (target >= front_end::kPointKey) PointerTo(port, r.x + r.w / 2, r.y + r.h - 20);
    else PointerTo(port, r.x + r.w - 90, r.y + r.h - 50);
}
// The player whose box this is, their open name list with it; -1 none, or the keyboard lies there.
int JoinBoxAt(float x, float y) {
    if (KeyboardUp() && front_end::KeyboardRect().Has(x, y)) return -1;
    for (const bool lists : {true, false}) { // (a list lies over the next boxes' edges)
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if ((g_fe.joined >> p & 1u) == 0 || (lists && !g_tags[p].list)) continue;
            if ((lists ? front_end::NamePanel(p) : front_end::JoinBox(p)).Has(x, y)) return static_cast<int>(p);
        }
    }
    return -1;
}
int LeadersPointerOn() {
    const uint32_t port = Picker();
    const int target = port < PAD_MAX_CONTROLLERS && g_pointers[port].placed ? g_pointers[port].target : front_end::kPointNone;
    return target >= front_end::kPointOther && target < front_end::kPointKey ? target - front_end::kPointOther : -1;
}
int PointerHit(uint32_t port) {
    const Pointer& p = g_pointers[port];
    if (g_tags[port].letters) { // (the letters: their keys only)
        for (int k = 0; k < front_end::kKeys; ++k) {
            if (front_end::KeyRect(k).Has(p.x, p.y)) return front_end::kPointKey + k;
        }
        return front_end::kPointNone;
    }
    if (g_tags[port].list) { // (the list: its rows only)
        const front_end::PointerRect r = front_end::NamePanel(port);
        const int k = std::clamp(static_cast<int>((p.y - r.y - front_end::kListEdge) / front_end::ListRowH()), 0, kListRows - 1);
        return ListRowAt(port, k) >= 0 ? front_end::kPointRow + k : front_end::kPointNone;
    }
    if (port == Picker()) { // (someone else's box: they can take them out)
        if (const int on = JoinBoxAt(p.x, p.y); on >= 0 && static_cast<uint32_t>(on) != port) return front_end::kPointOther + on;
    }
    if (front_end::JoinBox(port).Has(p.x, p.y)) return front_end::kPointBox;
    if (front_end::BackRect().Has(p.x, p.y)) return front_end::kPointBack;
    if (port == Picker() && !KeyboardUp()) { // (the keyboard covers them; Go and Change rules are player 1's: the user, Dec 22)
        if (front_end::GoRect().Has(p.x, p.y)) return front_end::kPointGo;
        if (front_end::RulesRect().Has(p.x, p.y)) return front_end::kPointRules;
        if (front_end::PlayersRect().Has(p.x, p.y)) return front_end::kPointPlayers;
        if (JoinEnds() != 0 && front_end::EndRect().Has(p.x, p.y)) return front_end::kPointEnd;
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
    static constexpr Pose kPose[] = {{0, 1200, 440, 66, 5}, {3, 600, 560, 40, 20}, {8, 640, 590, 40, 20}, {11, 690, 570, 40, 20}, {6, 1250, 760, -30, 10}, {9, 1230, 790, -30, 10}};
    if (!s_on || g_fe.visits != 1 || g_fe.pageFrames < 16 || g_fe.pageFrames > 32) return;
    for (const Pose& k : kPose) {
        if (k.port != port) continue;
        if (g_fe.pageFrames == 16) PointerTo(port, k.x, k.y), g_pointers[port].trail.fill({k.x, k.y});
        status.err = PAD_ERR_NONE;
        status.stickX = k.stickX;
        status.stickY = k.stickY;
    }
}
// The pointer in the open list: kept on it; pushed past its top or bottom, the rows scroll under it.
void ListPointer(uint32_t port, float stickY) {
    TagState& t = g_tags[port];
    Pointer& p = g_pointers[port];
    const front_end::PointerRect r = front_end::NamePanel(port);
    const float top = r.y + front_end::kListEdge, bottom = top + (kListRows - 1) * front_end::ListRowH(); // (the scrolling rows)
    const bool up = p.y < top && stickY > kStickDead, down = p.y > bottom + front_end::ListRowH() - 2 && stickY < -kStickDead;
    p.x = std::clamp(p.x, r.x + 8, r.x + r.w - 8);
    p.y = std::clamp(p.y, top, bottom + front_end::ListRowH() - 2);
    t.push = up || down ? t.push + 1 : 0;
    if (t.push > 0 && t.push % 6 == 1) {
        const int was = t.top;
        t.top = std::clamp(t.top + (down ? 1 : -1), 0, std::max(ListCount() - kListRows, 0));
        if (t.top != was) {
            if (up) t.row = t.top;
            Sfx(kSndMove, port);
        }
    }
}
// The pointer onto the list's row (opened, or the D-pad moved it).
void ListHop(uint32_t port) {
    const TagState& t = g_tags[port];
    const int k = t.row == ListCount() - 1 ? kListRows - 1 : t.row - t.top;
    const front_end::PointerRect r = front_end::NamePanel(port);
    PointerTo(port, r.x + r.w - 40, r.y + front_end::kListEdge + (static_cast<float>(k) + 0.6f) * front_end::ListRowH());
    g_pointers[port].target = front_end::kPointRow + k; // (its move has its own sound)
}
// The keyboard opened: a pointer it opened under (player 1's on Go) goes back to its own box.
void PointersOffKeyboard() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && g_pointers[p].placed && !g_tags[p].letters && front_end::KeyboardRect().Has(g_pointers[p].x, g_pointers[p].y)) PointerPlace(p, front_end::kPointBox);
    }
}
// Each frame on our page, before the presses: the sticks move the pointers.
void PointersStep(const PADStatus* statuses, bool waiting) {
    if (g_namingRefused > 0) --g_namingRefused;
    static int s_width = 0; // (the window reshaped: the page's places moved, so each pointer goes back to its own)
    const int width = front_end::g_join.right - front_end::g_join.left;
    if (width != s_width && s_width != 0) {
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if (!g_pointers[p].placed) continue;
            if (g_tags[p].list) ListHop(p);
            else PointerHop(p, g_pointers[p].target == front_end::kPointNone || g_pointers[p].target == front_end::kPointBack || (g_pointers[p].target >= front_end::kPointOther && g_pointers[p].target < front_end::kPointKey) ? front_end::kPointBox : g_pointers[p].target);
            g_pointers[p].trail.fill({g_pointers[p].x, g_pointers[p].y});
        }
    }
    s_width = width;
    for (TagState& t : g_tags) t.refused -= t.refused > 0 ? 1u : 0u;
    for (uint32_t port = 0; port < PAD_MAX_CONTROLLERS; ++port) {
        Pointer& p = g_pointers[port];
        if (p.rumble > 0 && --p.rumble == 0) Rumble(port, false);
        if (!PointerUp(port) || (g_fe.joined >> port & 1u) == 0) {
            // (Left, or another page: placed again next time. Behind the rules and the Players screen it stays where it was.)
            PointerRumbleOff(port);
            if (!g_fe.rulesOpen && !PlayersOpen() && !AskOpen()) p.placed = false;
            g_tags[port].list = false;
            if (g_tags[port].letters) LettersClose(port);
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
            const float speed = (kPointerSlow + (kPointerFast - kPointerSlow) * t * t) * (kRampStart + (1.0f - kRampStart) * p.ramp) * (g_tags[port].list ? 0.4f : g_tags[port].letters ? 0.7f : 1.0f);
            p.x = std::clamp(p.x + sx / len * speed, static_cast<float>(front_end::g_join.left), static_cast<float>(front_end::g_join.right - 1));
            p.y = std::clamp(p.y - sy / len * speed, 0.0f, 1079.0f);
        } else {
            p.ramp = 0;
        }
        if (g_tags[port].list) ListPointer(port, sy);
        if (g_tags[port].letters) { // (kept on its panel)
            const front_end::PointerRect r = front_end::KeyboardRect(), first = front_end::KeyRect(0), last = front_end::KeyRect(front_end::kKeyOk);
            p.x = std::clamp(p.x, r.x + 16, r.x + r.w - 16);
            p.y = std::clamp(p.y, first.y + 4, last.y + last.h - 4);
        }
        const int target = PointerHit(port);
        if (target != p.target) {
            p.target = target;
            if (target >= front_end::kPointRow) g_tags[port].row = ListRowAt(port, target - front_end::kPointRow);
            if (target != front_end::kPointNone) {
                Sfx(kSndMove, port);
                p.rumble = kPointerRumble;
                Rumble(port, true);
                if (target < front_end::kPointKey) RT_LOGF("eight-view", "front end: player %u's pointer on %s%c", port + 1,
                        target == front_end::kPointGo ? "Go" : target == front_end::kPointRules ? "Change rules" : target == front_end::kPointPlayers ? "Players"
                        : target == front_end::kPointEnd ? "End" : target == front_end::kPointBack ? "Back" : target >= front_end::kPointOther ? "someone's box" : "their box", 10);
            }
        }
    }
}
void OpenRules(uint32_t port) {
    if (LinkFollows()) { // (two linked games: game 1's)
        g_linkRules = 120;
        return Sfx(kSndCant, port);
    }
    g_fe.rulesOpen = true;
    g_fe.focus = kRowMode; // (mode first, then its rules)
    PointerHop(port, front_end::kPointRules); // (where it is again when they close)
    Sfx(kSndRowOk, port);
    RT_LOGF("eight-view", "front end: rules opened%c", 10);
}
// A joined player's presses on Join (LobbyPress; B is its own).
void PointerPress(uint32_t port, uint16_t now) {
    const Pointer& p = g_pointers[port];
    constexpr uint16_t kDirs = PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
    TagState& t = g_tags[port];
    if (t.letters) {
        const int key = p.target >= front_end::kPointKey && p.target < front_end::kPointKey + front_end::kKeys ? p.target - front_end::kPointKey : -1;
        if ((now & PAD_BUTTON_START) != 0) LettersOk(port);
        else if ((now & kDirs) != 0) PointerHop(port, front_end::kPointKey + KeyBeside(port, key, now));
        else if ((now & PAD_BUTTON_Y) != 0) ShiftPress(port);
        else if ((now & PAD_BUTTON_A) != 0 && key >= 0) LettersKey(key, port);
        return;
    }
    if (g_tags[port].list) {
        if ((now & kDirs) != 0) ListMove(port, now), ListHop(port);
        else if ((now & PAD_BUTTON_A) != 0 && g_fe.pageFrames - t.openedAt >= 20) TagTake(port, g_tags[port].row);
        return;
    }
    if ((now & PAD_BUTTON_Y) != 0 || ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointBox)) {
        if (g_fe.pageFrames - g_fe.joinedAt >= kGoAfterJoin || (now & PAD_BUTTON_Y) != 0) ListOpen(port), ListHop(port); // (not a join's A twice)
        return;
    }
    if (const int other = port == Picker() && (now & PAD_BUTTON_A) != 0 ? LeadersPointerOn() : -1; other >= 0) {
        // (the user, Dec 28: A on their box, as in Smash Bros.; not on someone who joined just now)
        if (g_fe.pageFrames - g_fe.joinedAt < kGoAfterJoin) return;
        RT_LOGF("eight-view", "front end: player %u takes player %u out%c", port + 1, static_cast<uint32_t>(other) + 1, 10);
        (void)LobbyLeave(static_cast<uint32_t>(other));
        return;
    }
    if ((now & kDirs) != 0) {
        if (port != Picker()) return;
        // Up / down: box, Go, Change rules, Players, End if it is there, round (from open page: the first of them that way).
        if (KeyboardUp()) { // (it covers them)
            PointerHop(port, front_end::kPointBox);
            return;
        }
        if ((now & PAD_BUTTON_LEFT) != 0) { // (the box is left of the buttons)
            PointerHop(port, front_end::kPointBox);
            return;
        }
        if ((now & PAD_BUTTON_RIGHT) != 0) {
            if (p.target < front_end::kPointGo || p.target == front_end::kPointBack || p.target >= front_end::kPointOther) PointerHop(port, front_end::kPointGo);
            return;
        }
        const int at = p.target == front_end::kPointGo ? 1 : p.target == front_end::kPointRules ? 2 : p.target == front_end::kPointPlayers ? 3 : p.target == front_end::kPointEnd ? 4 : 0;
        constexpr int kStops[5] = {front_end::kPointBox, front_end::kPointGo, front_end::kPointRules, front_end::kPointPlayers, front_end::kPointEnd};
        const int stops = JoinEnds() != 0 ? 5 : 4;
        PointerHop(port, kStops[(at + ((now & PAD_BUTTON_DOWN) != 0 ? 1 : stops - 1)) % stops]);
        return; // (PointersStep's next look plays its sound)
    }
    const bool go = (now & PAD_BUTTON_START) != 0 || ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointGo);
    if (go && port == Picker() && NamingPorts() != 0) { // (someone is still picking a name)
        g_namingRefused = 120;
        Sfx(kSndCant, port);
    } else if (go && port == Picker()) {
        // (Go waits 40 frames after anyone joins: a join's A pressed twice doesn't start; the press is quietly
        // dropped, as the game's pages drop presses while a page slides in.)
        if (g_fe.pageFrames - g_fe.joinedAt >= kGoAfterJoin) TryStart(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointRules && port == Picker()) {
        OpenRules(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointPlayers && port == Picker()) {
        OpenPlayers(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointEnd && port == Picker()) {
        OpenAsk(port);
    } else if ((now & PAD_BUTTON_A) != 0 && p.target == front_end::kPointBack) {
        (void)LobbyLeave(port);
    }
}
