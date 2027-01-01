// Part of our front end (menu_front_end.part.h includes it): the countdown for people who haven't picked, on Characters &
// Vehicles, Teams, Screens and Courses (doc 102 section 8.8). Its times and rules are pick_countdown.h's; the page draws it
// (front_end_page.cpp DrawCountdown). At zero nobody's presses count, and whoever hasn't picked takes what they are on, by
// the page's own A: the card, the vehicle, the drift; the team or the TV; the course under their cursor. On nothing that
// can be taken (a Mii that isn't there, a full team): a character at random, the other team.

pick_countdown::Countdown g_countdown;
std::array<uint32_t, PAD_MAX_CONTROLLERS> g_countdownTries{}; // the A presses made for each player since zero

const pick_countdown::Times* CountdownTimes() {
    switch (g_fe.screen) {
    case kScreenChars: return &pick_countdown::kCharacters;
    case kScreenTeams: return &pick_countdown::kTeams;
    case kScreenTvs: return &pick_countdown::kScreens;
    case kScreenCourses: return &pick_countdown::kCourses;
    default: return nullptr;
    }
}
bool HasPicked(uint32_t p) {
    if (g_fe.screen == kScreenChars) return g_fe.stage[p] == kStageDone;
    return g_fe.screen == kScreenCourses ? g_fe.vote[p] >= 0 : (g_fe.ready >> p & 1u) != 0;
}
uint32_t PickedPorts() {
    uint32_t done = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) done |= HasPicked(p) ? 1u << p : 0u;
    return done & g_fe.joined;
}
// Zero: presses are dropped until everyone's pick is in.
bool CountdownUp() { return g_countdown.up && g_countdown.shown; }

// One A for a player who hasn't picked, at zero.
void TakeForThem(uint32_t p) {
    const uint32_t tries = g_countdownTries[p]++;
    if (g_fe.screen == kScreenChars) {
        MiiPick& mii = g_mii[p];
        if (g_fe.stage[p] == kStageCharacter && tries >= 12) { // (their Mii won't come, or no more Miis fit)
            mii.choosing = false;
            g_fe.card[p] = static_cast<uint32_t>((SDL_GetTicks() + p * 7919u) * 2654435761ull >> 11) % kMiiCard;
            RT_LOGF("eight-view", "front end: countdown: player %u is on nothing: card %u at random%c", p + 1, g_fe.card[p], 10);
        } else if (mii.choosing && (mii.load || mii.slot < 0)) {
            return; // (loading)
        }
        CharsStep(p, PAD_BUTTON_A);
    } else if (g_fe.screen == kScreenCourses) {
        CoursesStep(p, PAD_BUTTON_A);
    } else if (PanelScreen()) {
        if (tries % 2 != 0) PanelStep(p, PanelOf(p) == 0 ? PAD_BUTTON_RIGHT : PAD_BUTTON_LEFT); // (refused: that side is full)
        PanelStep(p, PAD_BUTTON_A);
    }
}

void CountdownStep(bool waiting) {
    using pick_countdown::Event;
    const uint32_t done = PickedPorts();
    const bool paused = waiting || PageChanging(), ran = g_countdown.runs;
    static bool s_paused = false;
    const Event event = g_countdown.Step(g_fe.screen, CountdownTimes(), g_fe.joined, done, paused);
    const uint32_t port = Picker() % PAD_MAX_CONTROLLERS;
    if (event == Event::Starts) {
        RT_LOGF("eight-view", "front end: countdown: page %u: %u s for the last %d of %u, %u frames in%c", g_fe.screen,
                g_countdown.left / pick_countdown::kFps, std::popcount(g_fe.joined & ~done), JoinedCount(), g_countdown.frames, 10);
        g_countdownTries.fill(0);
    } else if (event == Event::Tick) {
        Sfx(kSndCount, port);
    } else if (event == Event::LastTicks) {
        Sfx(kSndCountLast, port);
    } else if (event == Event::Zero) {
        Sfx(kSndCountZero, port);
        std::string who;
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if ((g_fe.joined >> p & 1u) != 0 && (done >> p & 1u) == 0) who += " " + std::to_string(p + 1);
        }
        RT_LOGF("eight-view", "front end: countdown: page %u: time is up for player%s%c", g_fe.screen, who.c_str(), 10);
    }
    if (g_countdown.runs && (waiting != s_paused) && done != g_fe.joined) {
        RT_LOGF("eight-view", "front end: countdown: %s at %u frames left%c", waiting ? "stands still (a controller is gone)" : "goes on", g_countdown.left, 10);
    }
    s_paused = waiting;
    if (ran && !g_countdown.runs) RT_LOGF("eight-view", "front end: countdown: off, page %u%c", g_fe.screen, 10);
    if (!CountdownUp() || paused || g_fe.screenFrames % 8 != 0) return;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && !HasPicked(p) && !LinkedSeatElsewhere(p)) TakeForThem(p); // (the other game: its own)
    }
}

// Test switch MKW_TEST_PICK_IDLE=<players> (with MKW_TEST_FRONT_END; "3,7", or 0 for nobody): from Join through the pages
// at their own pace, those players never press a thing; the others move about, then pick, one after the other. Pictures of
// the countdown on each page (fe-countdown-<page>, and -urgent with 7 s left).
bool PickIdleTest() {
    static const bool s_on = EnvSwitches::Get("MKW_TEST_PICK_IDLE") != nullptr;
    return s_on && g_fe.testStart > 0;
}
void PickIdleStep() {
    static uint32_t s_mii = 0, s_nothing = 0; // ("4m": idle on the Mii card; "4x": on a Mii that never comes)
    static const uint32_t s_idle = [] {
        uint32_t idle = 0;
        for (const char* c = EnvSwitches::Get("MKW_TEST_PICK_IDLE"); c != nullptr && *c != 0;) {
            char* end = nullptr;
            const unsigned long player = std::strtoul(c, &end, 10);
            if (end == c) { ++c; continue; }
            if (player >= 1 && player <= PAD_MAX_CONTROLLERS) {
                idle |= 1u << (player - 1);
                if (*end == 'm') s_mii |= 1u << (player - 1);
                if (*end == 'x') s_nothing |= 1u << (player - 1);
            }
            c = end;
        }
        return idle;
    }();
    if (g_fe.screen == kScreenLobby || g_fe.screen >= kScreenAddress || CupScreen() || PageChanging() || g_fe.visits != 1) return;
    static uint32_t s_screen = 0, s_frames = 0, s_shots = 0;
    s_frames = g_fe.screen == s_screen ? s_frames + 1 : 0;
    s_screen = g_fe.screen;
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr && g_countdown.shown && !g_countdown.up) {
        const uint32_t left = g_countdown.left / pick_countdown::kFps, bit = 1u << (g_fe.screen * 2 + (left == 7 ? 1u : 0u));
        if ((left == 7 || left == 19) && (s_shots & bit) == 0) {
            s_shots |= bit;
            FrameCaptureNamed(("fe-countdown-" + std::to_string(g_fe.screen) + (left == 7 ? "-urgent" : "")).c_str());
        }
    }
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && g_fe.screen == kScreenChars; ++p) {
        if ((s_mii >> p & 1u) != 0 && s_frames == 30) g_fe.card[p] = kMiiCard;
        if ((s_nothing >> p & 1u) != 0 && g_fe.stage[p] == kStageCharacter && g_countdownTries[p] < 12) {
            g_fe.card[p] = kMiiCard;
            g_mii[p].choosing = true;
            g_mii[p].load = false;
            g_mii[p].slot = -1;
        }
    }
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && g_fe.screen == kScreenCourses && s_frames == 0; ++p) {
        if (TestPile(p) < Picks()) g_fe.cursor[p] = TestPile(p); // (they stay there)
    }
    if (CountdownUp()) return;
    uint32_t place = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0 || (s_idle >> p & 1u) != 0) continue;
        const uint32_t from = 60 + 90 * place++; // (12 players: the last from about 17 s on)
        if (HasPicked(p) || s_frames % 20 != p % 20) continue;
        if (g_fe.screen == kScreenCourses && TestPile(p) < Picks() && s_frames < from) continue;
        const uint16_t press = s_frames < from ? static_cast<uint16_t>(s_frames / 20 % 2 != 0 ? PAD_BUTTON_RIGHT : PAD_BUTTON_LEFT) : PAD_BUTTON_A;
        if (g_fe.screen == kScreenChars) CharsStep(p, press);
        else if (g_fe.screen == kScreenCourses) CoursesStep(p, press);
        else if (PanelScreen()) PanelStep(p, press);
    }
}
