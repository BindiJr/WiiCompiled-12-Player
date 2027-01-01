// Part of our front end (menu_front_end.part.h includes it): ending early (doc 119, the user, Dec 25, 2026). Player 1's, and asked
// once, with going on selected first (front_end_page.cpp DrawAsk says what happens, from the night as it would be):
//   - Join, a cup under way: End cup. It counts as it stands (cup_score.h EndCupNow), then as after a cup's last race: the
//     ceremony, and Cup is over;
//   - Cup is over, and Join between two cups: End the night, as it stands (its cups have had their ceremonies).
// A night that would end level on cups: sudden death, or a tie.

struct Ask {
    bool open = false;
    bool night = false;  // (else the cup)
    bool sudden = false; // the leaders would race: three answers, not two
    uint32_t pick = 0;   // 0 go on, 1 end it (sudden death), 2 as a tie
    cup_score::Night then; // the night as it would be
};
Ask g_ask; // (g_nightMutex: the page copies it)
bool AskOpen() { return g_ask.open; }
// What Join's fourth button ends: 0 nothing (it isn't there), 1 the cup, 2 the night.
// (Two linked games: game 1's alone; and no sudden death, whose racers may sit at either.)
uint32_t JoinEnds() { return LinkFollows() ? 0u : g_night.UnderWay() ? 1u : g_night.CanEndNight() ? 2u : 0u; }

// MKW_TEST_NIGHT_LEVEL (menu_front_end_cups.part.h).
void TestNightLevel(cup_score::Night& n) {
    static const uint32_t s_level = EnvU("MKW_TEST_NIGHT_LEVEL", 0);
    if (s_level == 0) return;
    for (cup_score::Player& p : n.players) p.cups = (s_level >> (p.id - 1) & 1u) != 0 ? 3 : std::min(p.cups, 2);
}
std::vector<uint32_t> IdsHere() {
    SeatCupPlayers();
    std::vector<uint32_t> ids;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) ids.push_back(g_cup.id[p]);
    }
    LinkIdsToo(ids);
    return ids;
}
void OpenAsk(uint32_t port) {
    if (JoinEnds() == 0) return;
    CupNightFinish();
    const std::vector<uint32_t> here = IdsHere();
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    g_ask = {};
    g_ask.night = JoinEnds() == 2;
    g_ask.then = g_night;
    if (g_ask.night) TestNightLevel(g_ask.then), g_ask.then.EndNightNow(here);
    else g_ask.then.EndCupNow(here);
    g_ask.sudden = !RaceLinkAgrees() && !g_ask.then.SuddenDeath().empty();
    g_ask.open = true;
    g_fe.hold = 12; // (the A that opened it, pressed twice, isn't an answer)
    Sfx(kSndOk, port);
    RT_LOGF("eight-view", "front end: asks: end the %s now%s%c", g_ask.night ? "night" : "cup", g_ask.sudden ? " (level: sudden death, or a tie)" : "", 10);
}
void CloseAsk() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    g_ask.open = false;
}
struct Early {
    bool wanted = false;   // a cup has just ended on Join: its ceremony next
    bool ceremony = false; // (it runs; our page after it: EarlyOver)
};
Early g_early;
// What follows a cup or night ended early, and its ceremony. `up`: the page has been up all along.
void EarlyOver(bool up) {
    g_early = {};
    // (Whoever joined since the last race still has to pick: Next cup asks them, HopNext.)
    g_hop.on = true;
    g_hop.votes = g_hop.pass = g_hop.look = false;
    g_fe.seriesRaces = 0;
    g_fe.rulesOpen = false;
    g_cup.pick = 0;
    if (!g_night.SuddenDeath().empty()) SuddenBegin();
    if (SuddenOn()) {
        if (up) ReloadExtraKarts(); // (the seats traded with the page up)
        return ToCupScreen(kScreenSudden);
    }
    ToCupScreen(kScreenCupOver);
}
void EarlyCeremony(CpuContext* ctx) {
    g_early.wanted = false;
    g_early.ceremony = ctx != nullptr && PodiumFromPage(ctx);
    if (!g_early.ceremony) EarlyOver(true);
}
void LinkEnded(bool night);
void EndEarly(bool night, bool tie, const std::vector<uint32_t>* who = nullptr) {
    const std::vector<uint32_t> here = who != nullptr ? *who : IdsHere();
    const int race = g_night.cup.race, length = g_night.cup.length;
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        g_ask.open = false;
        if (night) TestNightLevel(g_night);
        if (!(night ? g_night.EndNightNow(here) : g_night.EndCupNow(here))) return;
        if (tie || RaceLinkAgrees()) g_night.EndAsTie();
    }
    LinkEnded(night);
    std::string winners;
    if (night) {
        const int leaders = g_night.NightLeaders();
        const std::vector<cup_score::Player> standing = g_night.Standing();
        for (int i = 0; i < leaders; ++i) winners += " " + std::to_string(standing[static_cast<size_t>(i)].id);
        RT_LOGF("eight-view", "front end: the night ends after cup %d: %s%s%s%c", g_night.cup.number, leaders > 1 ? "it is level on cups:" : "won by", winners.c_str(),
                leaders < 2 ? g_night.sudden.Over() ? " (the only leader still here)" : "" : tie ? "; a tie" : !g_night.SuddenDeath().empty() ? "; sudden death" : "; none of them is here, a tie", 10);
        return EarlyOver(true);
    }
    for (const uint32_t id : g_night.won.back().winners) winners += " " + std::to_string(id);
    RT_LOGF("eight-view", "front end: cup %d ends early, after %d of %d: won by%s%c", g_night.cup.number, race, length, winners.c_str(), 10);
    g_cup.before = g_cup.twist;
    g_early.wanted = true;
}
void AnswerAsk(uint32_t port, uint32_t answer) {
    const bool night = g_ask.night;
    if (answer == 0) {
        Sfx(kSndBack, port);
        RT_LOGF("eight-view", "front end: goes on%c", 10);
        return CloseAsk();
    }
    Sfx(kSndOk, port);
    ChangeAfterOk([night, answer] { EndEarly(night, answer == 2); });
}
void AskPress(uint32_t port, uint16_t now) {
    const uint32_t count = g_ask.sudden ? 3 : 2;
    if ((now & PAD_BUTTON_B) != 0) return AnswerAsk(port, 0);
    if ((now & (PAD_BUTTON_A | PAD_BUTTON_START)) != 0) return AnswerAsk(port, g_ask.pick);
    const uint32_t step = (now & (PAD_BUTTON_DOWN | PAD_BUTTON_RIGHT)) != 0 ? 1u : (now & (PAD_BUTTON_UP | PAD_BUTTON_LEFT)) != 0 ? count - 1 : 0u;
    if (step == 0) return;
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    g_ask.pick = (g_ask.pick + step) % count;
    Sfx(kSndMove, port);
}
void AskClick(uint32_t answer) { // (the mouse, player 1's)
    if (answer >= (g_ask.sudden ? 3u : 2u)) return;
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        g_ask.pick = answer;
    }
    AnswerAsk(Picker() % PAD_MAX_CONTROLLERS, answer);
}
