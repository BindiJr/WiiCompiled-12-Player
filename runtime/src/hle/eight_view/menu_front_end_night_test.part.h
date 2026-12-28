// Part of our front end (menu_front_end_models.part.h includes it): test switch MKW_TEST_NIGHT=1 (with MKW_TEST_FRONT_END,
// MKW_TEST_FRONT_END_BACK=end, 8 players): a messy night in one run, through the pages' own presses (doc 115). Twelve races
// with quits, leavers, new people, a character changed, every mode, rules changed and put back, a last cup and a new
// night. At each return the cup, its race, everyone's points and cups and who is in are checked against the return before;
// in each race the racers, teams, mode and twist against the picks. "night: FAIL ..." for each that is wrong, "night: all
// 12 returns done, N wrong" at the end; "night: memory" at each return. Pictures fe-night-NN and fe-night-race-NN.

} // namespace
#include "hle/vr.h" // (at file scope)
#ifdef _WIN32
// (psapi.h's PROCESS_MEMORY_COUNTERS_EX and its function, without windows.h's macros in this file.)
struct NightProcessCounters {
    uint32_t size, faults;
    size_t peakWorkingSet, workingSet, quota[4], pagefile, peakPagefile, privateBytes;
};
extern "C" __declspec(dllimport) int __stdcall K32GetProcessMemoryInfo(void* process, NightProcessCounters* counters, uint32_t size);
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
#endif
namespace {
// MKW_TEST_NIGHT=2 (with a tag file of the Players checks): in the middle of cup 1 player 3 renames themself on the Players
// screen; their id, points, VR and controller must be the same after it, and the next race and its return have the new name.
bool NightRenames() { return EnvU("MKW_TEST_NIGHT", 0) == 2; }
constexpr const char* kNightNewName = "Zed";
uint64_t NightProcessKb() {
#ifdef _WIN32
    NightProcessCounters c{};
    c.size = sizeof(c);
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &c, sizeof(c)) != 0) return c.privateBytes >> 10;
#endif
    return 0;
}

struct NightReturn { // what each return must be
    uint32_t screen;
    int cup, race, won, players; // the cup's number, races done, cups won so far, who is in
    bool quit;                   // left by Quit: nothing may have changed
    const char* what;
};
constexpr NightReturn kNightReturns[] = {
    {kScreenStandings, 1, 1, 0, 8, false, "cup 1 after a race"},
    {kScreenLobby, 1, 1, 0, 8, true, "race 2 quit"},
    {kScreenCupOver, 1, 2, 1, 8, false, "cup 1 over"},
    {kScreenStandings, 2, 1, 1, 9, false, "cup 2: one left, two new"},
    {kScreenCupOver, 2, 2, 2, 9, false, "cup 2 over"},
    {kScreenCupOver, 3, 1, 3, 10, false, "cup 3, Team VS, Ann back"},
    {kScreenCupOver, 4, 1, 4, 10, false, "cup 4, Balloon Battle"},
    {kScreenStandings, 5, 1, 4, 9, false, "cup 5, VS again, player 5 left"},
    {kScreenLobby, 5, 1, 4, 9, true, "cup 5 quit"},
    {kScreenCupOver, 5, 1, 5, 9, false, "cup 5 started over as Team VS"},
    {kScreenCupOver, 6, 1, 6, 9, false, "the last cup, VS"},
    {kScreenCupOver, 1, 1, 1, 9, false, "a new night"},
};
constexpr uint32_t kNightCount = static_cast<uint32_t>(std::size(kNightReturns));

struct NightTest {
    uint32_t visit = 0, wrong = 0, picks = 0; // (picks: a character still to change on Characters & Vehicles)
    size_t next = 0;
    std::vector<std::function<void()>> todo;
    cup_score::Night before;
    uint32_t race = 0;
    uint32_t ann = 0; // the tagged player's id
    std::array<uint32_t, 64> pad{}; // each player id's controller + 1 (MKW_TEST_PADS), 0 not seen
};
NightTest g_nightTest;
bool NightTestOn() {
    static const bool s_on = EnvU("MKW_TEST_NIGHT", 0) != 0;
    return s_on && g_fe.testStart > 0;
}
void NightTestSettle() { // (a night level on cups: settled without the race, which would be a return more)
    if (const std::vector<uint32_t> ids = NightTestOn() ? g_night.SuddenDeath() : std::vector<uint32_t>{}; !ids.empty()) g_night.RecordSudden({{ids[0], 1, 0, 0, 0}});
}
void NightCheck(bool right, const std::string& what) {
    if (right) return;
    ++g_nightTest.wrong;
    RT_LOGF("eight-view", "night: FAIL return %u: %s%c", g_nightTest.visit, what.c_str(), 10);
}
void NightPicture(const char* kind, uint32_t n) {
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") == nullptr) return;
    char name[32];
    std::snprintf(name, sizeof(name), "fe-night%s-%02u", kind, n);
    FrameCaptureNamed(name);
}
// The free bytes of an EGG heap's expanded heap (its free list), KB; -1 none.
int NightHeapFree(uint32_t egg) {
    const uint32_t heap = IsGuestPointer(egg) ? Memory::Read32(egg + 16) : 0u;
    if (!IsGuestPointer(heap) || Memory::Read32(heap) != 0x45585048u) return -1; // "EXPH"
    uint32_t sum = 0, n = 0;
    for (uint32_t b = Memory::Read32(heap + 0x3C); IsGuestPointer(b) && n < 200000; b = Memory::Read32(b + 0x0C), ++n) sum += Memory::Read32(b + 4);
    return static_cast<int>(sum >> 10);
}
void NightMemory(CpuContext* ctx) {
    if (ctx == nullptr) return;
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(80008E84)(ctx); // RKSystem::GetStaticInstance
    const uint32_t system = ctx->gpr[3];
    *ctx = saved;
    MKW_GUEST_FUNC(8051BED0)(ctx); // GameScene::GetCurrent
    const uint32_t scene = ctx->gpr[3];
    *ctx = saved;
    int mem1 = -1, mem2 = -1, own = -1;
    if (IsGuestPointer(system)) own = NightHeapFree(Memory::Read32(system + 100));
    if (IsGuestPointer(scene)) mem1 = NightHeapFree(Memory::Read32(scene + 3220)), mem2 = NightHeapFree(Memory::Read32(scene + 3224));
    RT_LOGF("eight-view", "night: memory at return %u: scene MEM1 %d KB, scene MEM2 %d KB, system heap %d KB free; process %llu KB%c", g_nightTest.visit,
            mem1, mem2, own, static_cast<unsigned long long>(NightProcessKb()), 10);
}
int NightTotal(const cup_score::Night& n, uint32_t id) {
    for (const cup_score::Row& r : n.cup.rows) {
        if (r.id == id) return r.Total();
    }
    return 0;
}
// A return against the one before it.
void NightCheckReturn(const NightReturn& want) {
    const cup_score::Night& now = g_night;
    const cup_score::Night& was = g_nightTest.before;
    const cup_score::Cup& c = now.cup;
    const auto n = [](int v) { return std::to_string(v); };
    NightCheck(g_fe.screen == want.screen, "page " + n(static_cast<int>(g_fe.screen)) + ", not " + n(static_cast<int>(want.screen)));
    NightCheck(c.number == want.cup && c.race == want.race, "cup " + n(c.number) + " race " + n(c.race) + ", not " + n(want.cup) + " " + n(want.race));
    NightCheck(static_cast<int>(now.won.size()) == want.won, n(static_cast<int>(now.won.size())) + " cups won, not " + n(want.won));
    NightCheck(static_cast<int>(JoinedCount()) == want.players && g_fe.joined == (1u << want.players) - 1u, n(static_cast<int>(JoinedCount())) + " in, not players 1-" + n(want.players));
    NightCheck(c.teams == TeamsMode() && c.battle == Battle(), "the cup's mode isn't the one picked");
    const bool goesOn = c.race > 1 || want.quit;     // (a race before this one in the same cup)
    const bool sameNight = want.won > 0 && g_nightTest.visit != kNightCount;
    int raced = 0, sum = 0;
    for (const cup_score::Row& r : c.rows) {
        const int old = goesOn ? NightTotal(was, r.id) : 0;
        if (want.quit) NightCheck(r.Total() == old, "player id " + n(static_cast<int>(r.id)) + " has " + n(r.Total()) + " after a Quit, had " + n(old));
        else NightCheck(r.Total() == old + r.lastPoints + r.lastCoins, "player id " + n(static_cast<int>(r.id)) + ": " + n(old) + " and this race's don't make " + n(r.Total()));
        raced += r.here ? 1 : 0;
        sum += r.lastPoints;
    }
    NightCheck(raced == want.players, n(raced) + " players raced, not " + n(want.players));
    if (!c.battle) NightCheck(sum > 0, "the race gave no points");
    // (The racers' points as the game gave them, by the players' ids, in their order.)
    for (uint32_t r = 0; !want.quit && r < g_fe.players; ++r) {
        for (const cup_score::Row& row : c.rows) {
            if (row.id == g_cup.id[r]) NightCheck(row.lastPoints == g_cup.points[r], "player " + n(static_cast<int>(r) + 1) + "'s points went to someone else");
        }
    }
    // The night: a cup's end adds its points and the cup to its winners; anything else changes nothing.
    for (const cup_score::Player& p : now.players) {
        const cup_score::Player* old = was.Find(p.id);
        const bool ended = c.Over();
        const bool winner = ended && std::find(now.won.back().winners.begin(), now.won.back().winners.end(), p.id) != now.won.back().winners.end();
        const int points = (old != nullptr && (sameNight || want.quit || !ended) ? old->points : 0) + (ended ? NightTotal(now, p.id) : 0);
        const int cups = (old != nullptr && (sameNight || want.quit || !ended) ? old->cups : 0) + (winner ? (c.last ? 2 : 1) : 0);
        NightCheck(p.points == points && p.cups == cups, "player id " + n(static_cast<int>(p.id)) + " has " + n(p.cups) + " cups and " + n(p.points) + " points, not " + n(cups) + " and " + n(points));
    }
    std::string who;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0) continue;
        const cup_score::Player* seated = now.Find(g_cup.id[p]);
        NightCheck(seated != nullptr && seated->port == p, "player " + n(static_cast<int>(p) + 1) + " is P" + n(seated != nullptr ? static_cast<int>(seated->port) + 1 : 0) + " on the cup pages");
        if (PAD_HLE_TestPadsActive()) { // (whoever stays keeps their controller, wherever their place goes)
            uint32_t& pad = g_nightTest.pad[g_cup.id[p] % 64];
            const uint32_t has = static_cast<uint32_t>(PAD_HLE_TestPortPad(p)) + 1;
            NightCheck(pad == 0 || pad == has, "player " + n(static_cast<int>(p) + 1) + " (id " + n(static_cast<int>(g_cup.id[p])) + ") has controller " + n(static_cast<int>(has)) + ", had " + n(static_cast<int>(pad)));
            pad = has;
        }
        who += " " + std::to_string(g_cup.id[p]) + (g_tags[p].name.empty() ? "" : "(" + g_tags[p].name + ")");
    }
    RT_LOGF("eight-view", "night: return %u of %u: %s: cup %d, race %d of %d, %zu won; players 1-%u are%s; %u wrong so far%c", g_nightTest.visit, kNightCount, want.what,
            c.number, c.race, c.length, now.won.size(), JoinedCount(), who.c_str(), g_nightTest.wrong, 10);
}
// The night's presses at a return, one every half second.
void NightPlan(uint32_t visit) {
    auto& todo = g_nightTest.todo;
    todo.clear();
    g_nightTest.next = 0;
    if (NightRenames() && visit > 2) return; // (all it is for)
    const auto add = [&](std::function<void()> f) { todo.push_back(std::move(f)); };
    const auto lobby = [](uint32_t port, uint16_t b) { (void)LobbyPress(port, b); };
    const auto rules = [&] { add([] { OpenRules(Picker()); }); };
    const auto pick = [&](uint32_t row, uint32_t value) { // (player 1 on a row, right or left up to a value)
        add([=] {
            g_fe.focus = row;
            for (uint32_t i = 0, n = 0; i < 8 && RowValue(row, n) != value; ++i) lobby(Picker(), RowValue(row, n) > value ? PAD_BUTTON_LEFT : PAD_BUTTON_RIGHT);
            uint32_t n = 0;
            NightCheck(RowValue(row, n) == value, "a rule didn't take its pick");
        });
    };
    const auto close = [&] { add([=] { lobby(Picker(), PAD_BUTTON_B); }); };
    const auto go = [&] { add([=] { PointerPlace(Picker(), front_end::kPointGo); lobby(Picker(), PAD_BUTTON_A); }); };
    const auto over = [&](int down, bool join) { // (Cup is over: down to an option, 1 the final cup; then A, or B to Join)
        for (int i = 0; i < down; ++i) add([] { CupPagePress(Picker(), PAD_BUTTON_DOWN); });
        add([=] { CupPagePress(Picker(), join ? PAD_BUTTON_B : PAD_BUTTON_A); });
        add([] {}); // (the page's OK, then the slide)
        add([] {});
        if (join) add([=] { NightCheck(g_fe.screen == kScreenLobby && !g_night.IsNextLast(), "B with option " + std::to_string(down) + " lit made the next cup the last"); });
    };
    NightCheck(g_night.cup.last == (visit == 11), "the cup counts " + std::string(g_night.cup.last ? "double" : "once")); // (visit 11: the one chosen by A)
    const auto change = [&](uint32_t want) { add([=] { NightCheck(RulesChange() == want, "the cup under way: " + std::to_string(RulesChange()) + ", not " + std::to_string(want)); }); };
    if (visit == 2 && NightRenames()) {
        add([] { OpenPlayers(Picker()); });
        add([] { PlayersPress(2, PAD_BUTTON_A); });
        add([] { PlayersPress(2, PAD_BUTTON_A); });
        add([] {
            NightCheck(PlayersRenaming() == 2, "player 3 isn't renaming");
            const std::string was = g_tags[2].name, id = front_end_profiles::IdOf(was);
            const uint32_t player = g_cup.id[2];
            const int points = NightTotal(g_night, player), vr = vr::VrOf(2, false);
            const bool remembered = front_end_profiles::LastOf(PadKey(2)) == was;
            g_tags[2].text = kNightNewName;
            RenameOk(2);
            NightCheck(g_tags[2].name == kNightNewName, "player 3 isn't the new name");
            NightCheck(!id.empty() && front_end_profiles::IdOf(kNightNewName) == id && vr::VrOf(2, false) == vr, "the id or the VR didn't stay");
            NightCheck(remembered && front_end_profiles::LastOf(PadKey(2)) == kNightNewName, "the controller's memory didn't stay");
            const cup_score::Player* p = g_night.Find(player);
            NightCheck(p != nullptr && p->tag == kNightNewName && points > 0 && NightTotal(g_night, player) == points, "the cup points didn't stay");
            RT_LOGF("eight-view", "night: %s is %s now: id %u, %d points, VR %d%c", was.c_str(), kNightNewName, player, points, vr, 10);
        });
        add([] { PlayersPress(Picker(), PAD_BUTTON_B); });
        add([] { NightCheck(!PlayersOpen(), "the Players screen is still open"); });
        go();
    } else if (visit == 2) { // class and CPU changed: the cup carries on; Races changed and put back
        rules(), pick(kRowClass, 1), pick(kRowCpu, 0), change(kRulesKeepCup), pick(kRowRaces, 2), change(kRulesCupOver), pick(kRowRaces, 1), change(kRulesKeepCup), close(), go();
    } else if (visit == 3) { // Ann (player 3) leaves, two join, player 1 changes character
        over(0, true);
        add([=] { g_nightTest.ann = g_cup.id[2]; NightCheck(g_tags[2].name == "Ann", "player 3 isn't Ann"); lobby(2, PAD_BUTTON_B); });
        add([=] { lobby(8, PAD_BUTTON_A); });
        add([=] { lobby(9, PAD_BUTTON_A); });
        add([] { g_nightTest.picks = 1; });
        go();
    } else if (visit == 5) { // Ann is back, on another controller; Team VS, one race
        add([] {
            const cup_score::Player* ann = g_night.Find(g_nightTest.ann);
            NightCheck(ann != nullptr && ann->tag == "Ann" && ann->points > 0 && NightTotal(g_night, g_nightTest.ann) == 0, "Ann's points didn't stay while away");
        });
        over(1, true);
        add([=] {
            const uint32_t was = g_fe.joined;
            lobby(10, PAD_BUTTON_A); // (a join takes the first free place, the controller with it)
            const uint32_t port = static_cast<uint32_t>(std::countr_zero(g_fe.joined & ~was)) % PAD_MAX_CONTROLLERS;
            TagSet(port, "Ann");
            g_nightTest.pad[g_nightTest.ann % 64] = 0; // (another controller)
        }); // (the teams: the page's own even split)
        rules(), pick(kRowMode, 1), pick(kRowRaces, 0), close(), go();
    } else if (visit == 6) { // a battle
        add([] {
            uint32_t at = PAD_MAX_CONTROLLERS;
            for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) at = g_tags[p].name == "Ann" && (g_fe.joined >> p & 1u) != 0 ? p : at;
            NightCheck(at < PAD_MAX_CONTROLLERS && g_cup.id[at] == g_nightTest.ann, "Ann came back as someone else");
        });
        over(2, true);
        rules(), pick(kRowMode, 2), close(), go();
    } else if (visit == 7) { // back to VS, two races; player 5 leaves and nobody comes: the others move down at Go
        over(1, true);
        add([=] { lobby(4, PAD_BUTTON_B); });
        rules(), pick(kRowMode, 0), pick(kRowRaces, 1), close(), go();
    } else if (visit == 9) { // the mode changed for real in the middle of cup 5: over again, one race
        rules(), pick(kRowMode, 1), change(kRulesCupOver), pick(kRowRaces, 0), close(), go();
    } else if (visit == 10) { // the last cup, by A; then as VS, from Join by B on Courses
        over(1, false);
        add([] { if (g_fe.screen == kScreenTwist) CupPagePress(Picker(), PAD_BUTTON_A); });
        add([] {});
        add([] {});
        add([] {
            NightCheck(g_fe.screen == kScreenCourses && g_night.cup.last, "A on the final cup didn't start it");
            HopToJoin(Picker());
        });
        add([] {});
        add([] {});
        rules(), pick(kRowMode, 0), close(), go();
    } else if (visit == 11) { // the night ends; a new one
        add([] { NightCheck(g_night.over && g_night.won.back().last, "the night isn't over"); });
        over(0, false);
        add([] {
            int left = 0;
            for (const cup_score::Player& p : g_night.players) left += p.cups + p.points;
            NightCheck(left == 0 && g_night.won.empty() && g_night.cup.number == 0 && !g_night.over && !g_night.IsNextLast(), "the new night has something of the last one");
        });
        go();
    }
}
// Each frame on our page; true: this test drives it.
bool NightTestStep(CpuContext* ctx) {
    if (!NightTestOn()) return false;
    const uint32_t f = g_fe.pageFrames;
    NightTest& t = g_nightTest;
    if (g_fe.visits == 1) {
        if (f + 2 == g_fe.testStart) { // (before the first Go; the page's own test makes everyone's picks)
            g_fe.mode = 0, g_fe.races = 1, g_fe.twist = kTwistRandom, g_fe.courses = kCoursesChoose, g_fe.rulesOpen = false;
            if (!NightRenames()) TagSet(2, "Ann");
        }
    } else if (f == 60) {
        t.visit = g_fe.visits - 1;
        NightMemory(ctx);
        if (t.visit <= kNightCount) NightCheckReturn(kNightReturns[t.visit - 1]);
        if (NightRenames() && t.visit == 3) {
            const cup_score::Player* p = g_night.Find(g_cup.id[2]);
            const cup_score::Player* was = t.before.Find(g_cup.id[2]);
            NightCheck(p != nullptr && was != nullptr && p->tag == kNightNewName && was->tag != p->tag, "the return's name for player 3");
            RT_LOGF("eight-view", "night: rename test done: %s has %d points, %d cups, VR %d; %zu players tonight; %u wrong%c", p != nullptr ? p->tag.c_str() : "?",
                    p != nullptr ? p->points : 0, p != nullptr ? p->cups : 0, vr::VrOf(2, false), g_night.players.size(), t.wrong, 10);
        }
        t.before = g_night;
        NightPlan(t.visit);
        NightPicture("", t.visit);
        if (t.visit == kNightCount) RT_LOGF("eight-view", "night: all %u returns done, %u wrong%c", kNightCount, t.wrong, 10);
    }
    if (f < 90 || f % 30 != 0 || PageChanging() || (g_fe.visits > 1 && t.visit >= kNightCount)) return true;
    if (t.next < t.todo.size()) {
        const std::function<void()> press = t.todo[t.next++];
        press();
        return true;
    }
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0) continue;
        if (g_fe.screen == kScreenChars && g_fe.visits > 1 && g_fe.stage[p] != kStageDone) {
            if (p == 0 && t.picks == 1) {
                const uint32_t was = PortCharacter(0);
                CharsStep(0, PAD_BUTTON_RIGHT);
                t.picks = 0;
                NightCheck(PortCharacter(0) != was, "player 1's character didn't change");
            }
            CharsStep(p, PAD_BUTTON_A);
        } else if (g_fe.screen == kScreenCourses) {
            CoursesStep(p, PAD_BUTTON_A);
        } else if (PanelScreen() && (g_fe.ready >> p & 1u) == 0) {
            PanelStep(p, PAD_BUTTON_A);
        }
    }
    return true;
}
// Each frame of a race: Quit where the night has one; the race against the picks.
void NightTestRace() {
    if (!NightTestOn()) return;
    const uint32_t race = g_fe.visits, f = g_fe.raceFrames; // (race N ends in return N)
    g_nightTest.visit = race;
    if (race <= kNightCount) g_fe.testBack = kNightReturns[race - 1].quit ? 2 : 1;
    if (f == 420 || (f == 295 && g_fe.testBack == 2)) NightPicture("-race", race);
    const mkw::Racedata rd = mkw::Racedata::Get();
    if (f != 150 || !rd.Valid()) return;
    const mkw::RaceScenario scenario = rd.Race();
    const auto n = [](uint32_t v) { return std::to_string(v); };
    std::string teams;
    NightCheck(g_fe.players == JoinedCount() && g_fe.joined == (1u << g_fe.players) - 1u, "the race's players aren't 1-" + n(g_fe.players));
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        const mkw::ScenarioPlayer racer = scenario.Player(r);
        const uint32_t team = racer.Team().Get();
        teams += " " + n(team);
        if (r < g_fe.players) {
            NightCheck(!racer.IsCpu() && racer.CharacterId().Get() == PortCharacter(r), "racer " + n(r + 1) + " isn't player " + n(r + 1) + "'s character");
            NightCheck(racer.KartId().Get() == PortVehicle(r), "racer " + n(r + 1) + " isn't on player " + n(r + 1) + "'s vehicle");
            NightCheck(team == (g_fe.mode != 0 ? g_fe.team[r] % 2 : mkw::ScenarioPlayer::kNoTeam), "racer " + n(r + 1) + "'s team is " + n(team));
        } else if (g_fe.mode == 0) {
            NightCheck(team == mkw::NoTeamInVs(), "CPU racer " + n(r + 1) + " has a team in VS");
        }
    }
    if (NightRenames() && race == 3) {
        std::string shown;
        if (const uint32_t m = EightViewTagMessage(2, 9501); m != 0) {
            for (const auto c : g_customTexts[(m & ~kPositiveIdFlag) - kCustomMessageBase].text) {
                if (c == 0) break;
                shown += static_cast<char>(c);
            }
        }
        NightCheck(shown == kNightNewName, "the race calls player 3 \"" + shown + "\"");
        RT_LOGF("eight-view", "night: the race calls player 3 %s%c", shown.c_str(), 10);
    }
    const bool battle = g_fe.mode >= 2;
    NightCheck((scenario.Settings().ModeFlags().Get() & mkw::Settings::kModeFlagTeams) == (g_fe.mode != 0 ? mkw::Settings::kModeFlagTeams : 0u), "the race's team mode is wrong");
    NightCheck((static_cast<uint32_t>(scenario.Settings().GameMode().Get()) == static_cast<uint32_t>(mkw::Settings::kGameModeBattle)) == battle, "the race's mode is wrong");
    const uint32_t twist = static_cast<uint32_t>(cup_twist::CurrentTwist());
    NightCheck(battle ? twist == 0 : twist == g_cup.twist && twist != 0, "the race's twist is " + n(twist) + ", the cup's " + n(g_cup.twist));
    RT_LOGF("eight-view", "night: race %u: mode %u, %u players, twist %s, teams%s; %u wrong so far%c", race, g_fe.mode, g_fe.players,
            cup_twist::TwistName(static_cast<cup_twist::Twist>(twist)), teams.c_str(), g_nightTest.wrong, 10);
}
