// Our page and rules for the music log (music_log.h), read each pad read.
music_log::Menus MusicLogMenus() {
    static constexpr const char* kPages[] = {"join", "characters", "courses", "teams", "screens", "twist", "standings", "cup over", "sudden death"};
    const char* page = "the game's";
    if (g_fe.leaving) page = "leaving ours";
    else if (g_fe.onPage) page = g_fe.screen == kScreenLobby && g_fe.rulesOpen ? "rules" : g_fe.screen < std::size(kPages) ? kPages[g_fe.screen] : "?";
    return {page, g_fe.tvs, g_fe.mode};
}

// Test switch MKW_TEST_FRONT_END_DEMO=music (check FEMUSIC): the music through our pages. 4 players join; Characters &
// Vehicles opens, two players' B on one poll, and opens again; on Rules two TVs, then one; the modes to Team VS; Characters & Vehicles,
// Teams, Courses, the race; and back to our page. On our pages the menus' music (85) has to play alone the whole time: each
// step logs what plays, every change away from that is a FAIL line, and the end says how many frames were right.
bool MusicTest() {
    static const char* const s_value = EnvSwitches::Get("MKW_TEST_FRONT_END_DEMO");
    static const bool s_on = s_value != nullptr && std::strcmp(s_value, "music") == 0;
    return s_on;
}
void MusicTestPads(PADStatus* statuses) {
    static const std::string kRight = "85 playing";
    static std::string s_was = kRight;
    static uint32_t s_right = 0, s_wrong = 0;
    static uint32_t s_picksFrom = 0;
    if (g_fe.visits > 2) return;
    for (uint32_t p = 0; p < 4; ++p) statuses[p].err = PAD_ERR_NONE; // (headless has no pads there)
    const uint32_t f = g_fe.pageFrames;
    // (The first second of a visit: the section's music is starting.)
    if (f > 60) {
        const std::string now = music_log::Now();
        ++(now == kRight ? s_right : s_wrong);
        if (now != s_was) {
            RT_LOGF("eight-view", "front end: music test: %s: %s%c", now == kRight ? "right again" : "FAIL", now.c_str(), 10);
            s_was = now;
        }
    }
    const auto say = [](const char* step) {
        RT_LOGF("eight-view", "front end: music test: %s (music before it: %s)%c", step, music_log::Now().c_str(), 10);
    };
    if (g_fe.visits == 2) {
        if (f == 300) {
            RT_LOGF("eight-view", "front end: music test: back from the race, done: %u frames right, %u wrong%c", s_right, s_wrong, 10);
        }
        return;
    }
    const auto focus = [](uint32_t row) { g_fe.rulesOpen = true, g_fe.focus = row; };
    // Players 1 and 2 press B on the same poll, `leader` (0 or 1) the one who leads: the page goes back for everyone, and
    // nobody leaves by it. (Player 1's press is read first, so both orders are here.)
    const auto together = [&](uint32_t leader, const char* page) {
        if (Picker() != leader) SwapLead(0, 1);
        RT_LOGF("eight-view", "front end: B twice test: %s, player %u leads%c", page, Picker() + 1, 10);
        statuses[0].button = statuses[1].button = PAD_BUTTON_B;
    };
    const auto allIn = [](const char* page, uint32_t leader) {
        const bool right = g_fe.screen == kScreenLobby && g_fe.joined == 0xFu;
        RT_LOGF("eight-view", "front end: B twice test: %s: %s, player %u's B went back, players in 0x%X%c", right ? "right" : "FAIL", page, leader + 1, g_fe.joined, 10);
        if (Picker() != 0) SwapLead(0, Picker());
        g_fe.joined = 0xFu;
    };
    switch (f) {
    case 60: say("4 players in, the rules"), g_fe.joined = 0xFu, focus(kRowStart); break;
    case 90: say("Go"), TryStart(0); break; // (Characters & Vehicles 31 frames later)
    case 240: say("B on Characters & Vehicles"), together(0, "Characters"); break;
    case 241: allIn("Characters", 0); break;
    case 300: say("Go again"), focus(kRowStart), TryStart(0); break;
    case 480: say("B on Characters & Vehicles again"), together(1, "Characters"); break;
    case 481: allIn("Characters", 1); break;
    case 540: say("two TVs"), focus(kRowScreens), ChangeWithSound(1, 0); break;
    case 580: say("Go to Screens"), focus(kRowStart), TryStart(0); break;
    case 680: together(0, "Screens"); break;
    case 681: allIn("Screens", 0); break;
    case 740: focus(kRowStart), TryStart(0); break;
    case 840: together(1, "Screens"); break;
    case 841: allIn("Screens", 1); break;
    case 900: say("one TV"), focus(kRowScreens), ChangeWithSound(1, 0); break;
    case 1020: focus(kRowMode); break;
    case 1200: say("Go with the mode picked"), focus(kRowStart), TryStart(0); break;
    default: break;
    }
    if (f > 1020 && f < 1140 && f % 20 == 0 && g_fe.mode != 1) say("the mode on by one, to Team VS"), ChangeWithSound(1, 0);
    if (f == 1340) say("everyone done on Characters & Vehicles"), g_fe.stage.fill(kStageDone);
    if (g_fe.screen == kScreenTeams && f > 1340) {
        if (s_picksFrom == 0) s_picksFrom = f + 60, say("Teams");
        if (f >= s_picksFrom && f < s_picksFrom + 80 && (f - s_picksFrom) % 20 == 0) PanelStep((f - s_picksFrom) / 20, PAD_BUTTON_A);
    }
    if (g_fe.screen == kScreenCourses && g_fe.screenFrames == 120) say("the race"), g_fe.startWanted = true;
}
