// Part of our front end (menu_front_end.part.h includes it): cups (doc 115). A cup is the Races row's races; its points
// and coins, the night's cups won (cup_score.h) and its twist (cup_twist.h). The pages, drawn by front_end_page.cpp:
//   - the twist, before a cup's first race (kTwistFrames); none with the twist off, and in battle;
//   - the standings after every race but the last (kStandingsFrames);
//   - Sudden death, when the night ends level on cups (kSuddenFrames): the leaders who are here, then one race between
//     them, its ceremony, and The night is over with its winner (Sudden, below);
//   - Cup is over after the last: player 1 picks Next cup or End the night (asked once, menu_front_end_early.part.h), or B: to
//     Join first, so people can join, leave or change characters. Every cup counts once. The night over: who won it, and A to Join.
// The first three go on by themselves; player 1's A skips them.
// Quit from pause: that race doesn't count and the cup goes on from Join, unless Mode or Races is changed there.
// Test switch MKW_TEST_CUP_COINS=1: made-up coins (the page's pictures while the race counts none).
// 2 to 6, with teams: made-up points instead, that many of the red team level at the top (a night that ends in a tie).
// Test switch MKW_TEST_NIGHT_LEVEL=<bits>: as the night ends, these players (by id: bit 0 the first who joined) are level on
// cups in front of the others.

constexpr uint32_t kTwistOff = 0, kTwistRandom = 1, kTwistRules = 7; // the row's values; 2-6: the twists 1-5 by name
constexpr uint32_t kTwistFrames = 240, kStandingsFrames = 385, kSuddenFrames = 330; // (with the 25 the page takes to slide in)
constexpr uint32_t kTwistHops = 11, kTwistFirstHop = 28;

std::mutex g_nightMutex; // (the page copies the night: front_end::NightNow)
cup_score::Night g_night;
struct CupFlow {
    std::array<uint32_t, PAD_MAX_CONTROLLERS> id{}; // the player on each port in the night's list (0 none yet)
    uint32_t twist = 0, twistRule = 0;              // this cup's (0 off, 1-5), and the row it was picked by
    int twistCup = 0;                               // the cup it was picked for
    uint32_t before = 0;                            // the last cup's
    bool shown = false;                             // its page has been
    bool resumed = false;                           // the game's own totals need writing (the cup goes on after a Quit)
    bool recorded = false;                          // this race is in the cup (its way out has begun)
    bool secondPageDone = false;                    // the game's second results page has done its part (SkipSecondResults)
    uint32_t winsBefore = 0;                        // battle: both teams' wins before this battle's
    std::array<int, mkw::kRacerCount> points{};     // this race's, by racer, once the game has given them (WatchPoints)
    // The cup's CPUs, by racer: who they were in its last race, for the next one (WriteScenario); -1 none.
    std::array<int, mkw::kRacerCount> cpuCharacter = [] { std::array<int, mkw::kRacerCount> a{}; a.fill(-1); return a; }();
    std::array<uint32_t, mkw::kRacerCount> cpuKart{};
    uint32_t pick = 0;                              // Cup is over: 0 Next cup, 1 End the night
    int night = cup_night::kOff;                    // Cup is over's second half: its frame (cup_night.h)
    int nightLands = 0, nightLast = 0;              // (the winner's row, the top row)
};
CupFlow g_cup;
// The cup's pages that show models: the night's winner, and the cards of 2 to 4 players (doc 119).
bool CupPageModels() {
    if (g_fe.screen == kScreenCupOver) return g_night.over || g_night.AsCards() || g_cup.night != cup_night::kOff; // (its winner's model)
    return g_fe.screen == kScreenStandings && g_night.AsCards();
}

void SwapCupIds(uint32_t a, uint32_t b) { std::swap(g_cup.id[a], g_cup.id[b]); }
// The night's players on their ports: their numbers, colours and faces on the cup pages. With everyone's picks in, and
// again as the race starts, once the empty places have closed up (until Dec 23, 2026 the pages kept the old numbers).
void SeatCupPlayers() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    const uint32_t from = LinkFollows() && !LinkSeated() ? LinkFirst(1) : 0; // (game 2 of two: the tables have the race's numbers)
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        g_cup.id[p] = (g_fe.joined >> p & 1u) != 0 ? g_night.Enter(g_cup.id[p], LinkedSeatElsewhere(p) ? std::string() : g_tags[p].name, (p + from) % PAD_MAX_CONTROLLERS, g_fe.card[p]) : 0u;
    }
}

// ---- Sudden death (the user, Dec 23, 2026: "the night shouldn't end til there's a sudden death race") ----------------------
// A night level on cups (cup_score.h SuddenDeath): the leaders who are here race once, VS, with no CPUs, coins or VR, on a
// random course, items on (Balanced if the night has none). Everyone else sits out: for the page, the race and its
// ceremony the racers have the first seats (their controllers, characters, tags and TVs with them: SwapSeats), the others
// aren't in the race and their controllers read nothing. As the end page comes up every seat, rule and split is put back.
// Quit from pause: the page and the race again. A tied player who had left isn't in it; with one left they have won.
struct Sudden {
    bool on = false;
    std::vector<std::pair<uint32_t, uint32_t>> trades; // the seats traded, in order
    uint32_t joined = 0, mode = 0, cpu = 0, items = 0, races = 0, courses = 0, twist = 0, teamsFor = 0, tvsFor = 0;
    std::array<uint16_t, mkw::kRacerCount> places{};   // the menu scenario's (the next race's starting order)
    cup_score::Cup cup;                                // the race as a cup of one, for its results and ceremony
};
Sudden g_sudden;
constexpr uint32_t kRacerPlaces = 0xE0; // (+0xE0 the place before the race, +0xE1 after it)
bool SuddenOn() { return g_sudden.on; }
bool CupUnderWay() { return g_night.UnderWay(); }
// The cup the race on now belongs to.
const cup_score::Cup& RaceCup() { return g_sudden.on ? g_sudden.cup : g_night.cup; }
uint32_t SuddenSeatOf(uint32_t port) { // (where the player of a number on the pages sits now)
    for (const auto& [a, b] : g_sudden.trades) port = port == a ? b : port == b ? a : port;
    return port;
}
// Who is in, by seat: sudden death's racers and everyone sitting out (their controllers are theirs all the while).
uint32_t SeatsIn() {
    if (!g_sudden.on) return g_fe.joined;
    uint32_t seats = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) seats |= (g_sudden.joined >> p & 1u) << SuddenSeatOf(p);
    return seats;
}
uint32_t SuddenPortOf(uint32_t seat) { // (and back)
    for (auto t = g_sudden.trades.rbegin(); t != g_sudden.trades.rend(); ++t) seat = seat == t->first ? t->second : seat == t->second ? t->first : seat;
    return seat;
}
void SuddenQuietPads(PADStatus* statuses) {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) continue;
        statuses[p].button = 0;
        statuses[p].stickX = statuses[p].stickY = statuses[p].substickX = statuses[p].substickY = 0;
        statuses[p].triggerL = statuses[p].triggerR = 0;
    }
}
// The sections' own reloads don't come when seats trade with the page up: the game has one driver model a character, riding the
// kart archive of the seat that loaded it last. A leader back in seat 5-12, whose karts passed for loaded, rode the seat they
// raced in's, just replaced, and the game crashed. So those seats load theirs again.
void ReloadExtraKarts() {
    for (uint32_t p = kNativeLocals; p < kMaxLocals; ++p) {
        const BankScope bank((p - kNativeLocals) / kNativeLocals);
        Bank().kartCharacter[(p - kNativeLocals) % kNativeLocals] = -1;
    }
}
void SuddenBegin() {
    const std::vector<uint32_t> ids = g_night.SuddenDeath(); // (in the last cup's order)
    std::vector<uint32_t> ports;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && std::find(ids.begin(), ids.end(), g_cup.id[p]) != ids.end()) ports.push_back(p);
    }
    if (ports.size() < 2) return;
    Sudden& s = g_sudden;
    s = {};
    s.on = true;
    s.joined = g_fe.joined, s.mode = g_fe.mode, s.cpu = g_fe.cpu, s.items = g_fe.items, s.races = g_fe.races, s.courses = g_fe.courses;
    s.twist = g_cup.twist, s.teamsFor = g_fe.teamsFor, s.tvsFor = g_fe.tvsFor;
    s.cup.number = g_night.cup.number;
    s.cup.length = 1;
    std::string log;
    for (uint32_t seat = 0; seat < ports.size(); ++seat) { // (seat <= the port, so nobody still to move is moved away)
        log += " P" + std::to_string(ports[seat] + 1);
        if (ports[seat] == seat) continue;
        SwapSeats(ports[seat], seat);
        s.trades.emplace_back(ports[seat], seat);
    }
    g_fe.joined = (1u << ports.size()) - 1u;
    g_fe.mode = 0, g_fe.cpu = kCpuNone, g_fe.races = 0, g_fe.courses = kCoursesRandom, g_fe.seriesRaces = 0;
    if (g_fe.items == 3) g_fe.items = 0;
    g_cup.twist = 0;
    // Each on the TV they picked, unless that leaves a TV with nobody: then the even split.
    uint32_t tvs = 0;
    for (uint32_t seat = 0; seat < ports.size(); ++seat) tvs |= 1u << g_fe.tvOf[seat] % 2;
    g_fe.tvsFor = s.tvsFor == s.joined && tvs == 3 ? g_fe.joined : 0u;
    // The starting order: the last cup's.
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t at = racedata.Menu().Player(r).Address() + kRacerPlaces;
            const auto place = r < ports.size() ? static_cast<uint32_t>(std::find(ids.begin(), ids.end(), g_cup.id[r]) - ids.begin()) + 1 : r + 1;
            s.places[r] = Memory::Read16(at);
            Memory::Write16(at, static_cast<uint16_t>(place << 8 | place));
        }
    }
    RT_LOGF("eight-view", "front end: sudden death:%s race, %u sit out%c", log.c_str(), static_cast<uint32_t>(std::popcount(s.joined)) - JoinedCount(), 10);
}
void SuddenEnd() {
    Sudden& s = g_sudden;
    for (auto t = s.trades.rbegin(); t != s.trades.rend(); ++t) SwapSeats(t->first, t->second);
    g_fe.joined = s.joined, g_fe.mode = s.mode, g_fe.cpu = s.cpu, g_fe.items = s.items, g_fe.races = s.races, g_fe.courses = s.courses;
    g_cup.twist = s.twist, g_fe.teamsFor = s.teamsFor, g_fe.tvsFor = s.tvsFor;
    g_fe.players = std::clamp<uint32_t>(JoinedCount(), FewestHere(), kMaxLocals);
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) Memory::Write16(racedata.Menu().Player(r).Address() + kRacerPlaces, s.places[r]);
    }
    std::string log;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        const cup_score::Player* const x = (g_fe.joined >> p & 1u) != 0 ? g_night.Find(g_cup.id[p]) : nullptr;
        if (x != nullptr && x->port != p) log += " P" + std::to_string(p + 1);
    }
    s = {};
    RT_LOGF("eight-view", "front end: sudden death is over: %u players, mode %u, %u races, %s%s%c", JoinedCount(), g_fe.mode, SeriesLength(),
            log.empty() ? "everyone in their own seat" : "NOT in their own seat:", log.c_str(), 10);
}

void CarryOnWithout(uint32_t seat); // below
void HopArrive(); // menu_front_end_hop.part.h, as the next
void HopRaceDone();
void OpenAsk(uint32_t port); // menu_front_end_early.part.h
bool PanelScreen() { return g_fe.screen == kScreenTeams || g_fe.screen == kScreenTvs; }
bool CupScreen() { return g_fe.screen >= kScreenTwist && g_fe.screen <= kScreenSudden; }

// Cup is over's second half (cup_night.h; MKW_CUP_OVER_NIGHT=0: the page without it): from here each time a cup has ended.
void CupNightBegin(uint32_t screen) {
    static const bool s_on = EnvU("MKW_CUP_OVER_NIGHT", 1) != 0;
    const bool on = s_on && screen == kScreenCupOver && !g_night.over && !g_night.won.empty();
    g_cup.night = on ? 0 : cup_night::kOff;
    const cup_night::Reveal reveal = on ? cup_night::RevealOf(g_night) : cup_night::Reveal{};
    g_cup.nightLands = reveal.Landed(), g_cup.nightLast = reveal.Last();
}
void CupNightSound(uint32_t sound) { // (the course draw's; MKW_CUP_OVER_NIGHT_SOUND=0: none)
    static const bool s_on = EnvU("MKW_CUP_OVER_NIGHT_SOUND", 1) != 0;
    if (s_on) Sfx(sound, Picker() % PAD_MAX_CONTROLLERS);
}
bool CupNightRuns() { return g_fe.screen == kScreenCupOver && g_cup.night >= 0 && g_cup.night < g_cup.nightLast; }
// Everything there at once: A, Next cup, or the page's question. False: it was there already.
bool CupNightFinish() {
    if (!CupNightRuns()) return false;
    g_cup.night = cup_night::kDone;
    return true;
}
void CupNightStep() {
    if (g_cup.night < 0 || g_cup.night >= cup_night::kDone) return;
    ++g_cup.night;
    const cup_night::Reveal reveal = cup_night::RevealOf(g_night);
    g_cup.nightLands = reveal.Landed(), g_cup.nightLast = reveal.Last(); // (someone who leaves here may take their row with them)
    const int up = g_cup.night - cup_night::kFirst;
    if (g_cup.night == g_cup.nightLands) CupNightSound(kSndDecide);
    else if (up >= 0 && g_cup.night <= g_cup.nightLast && up % cup_night::kStep == 0) CupNightSound(kSndHop);
    if (g_cup.night >= g_cup.nightLast + 90) g_cup.night = cup_night::kDone; // (the light has gone by)
}

void ToCupScreen(uint32_t screen) {
    CupNightBegin(screen);
    g_fe.screen = screen;
    g_fe.screenFrames = 0;
    g_fe.allDone = 0;
    RT_LOGF("eight-view", "front end: %s (cup %d, race %d of %d done)%c",
            screen == kScreenTwist ? "the twist" : screen == kScreenStandings ? "standings" : screen == kScreenSudden ? "sudden death" : g_night.over ? "the night is over" : "cup is over",
            g_night.cup.number, g_night.cup.race, g_night.cup.length, 10);
}

// The twist page's lit card (1-5): with Random the light runs over the cards, slowing, onto the pick.
uint32_t HopFrame(uint32_t hop) { return kTwistFirstHop + hop * 4 + hop * hop / 2; } // (the last, 11: frame 132)
bool TwistRuns() { return g_cup.twistRule == kTwistRandom && g_cup.twist != 0; } // (battle has the row's pick but no twist)
uint32_t TwistLit() {
    if (!TwistRuns()) return g_cup.twist;
    uint32_t left = 0;
    for (uint32_t h = 1; h <= kTwistHops; ++h) left += g_fe.screenFrames < HopFrame(h) ? 1u : 0u;
    return 1 + (g_cup.twist - 1 + 5 * kTwistHops - left) % 5;
}

// Everyone's picks are in, or the next race or cup follows: the cup the race belongs to, its twist, then the course.
void ToJoinAgain() {
    g_feNext = nullptr;
    g_fe.nextIn = 0;
    g_fe.screen = kScreenLobby;
    g_fe.rulesOpen = false;
    g_cup.resumed = true;
    if (!HopOn()) HopArrive();
    if (Picker() < PAD_MAX_CONTROLLERS) PointerPlace(Picker(), front_end::kPointGo);
    RT_LOGF("eight-view", "front end: one player left: Join%c", 10);
}
// Teams with no CPUs to fill a side: nobody on one of them (its last player has gone).
bool TeamEmpty() {
    if (!TeamsMode() || !CpusOff() || (RaceLinkAgrees() && !LinkSeated())) return false;
    uint32_t on[2] = {};
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) on[g_fe.team[p] % 2] += g_fe.joined >> p & 1u;
    return on[0] == 0 || on[1] == 0;
}
void TwistOrCourse() {
    if (g_cup.twist != 0 && !g_cup.shown) {
        g_cup.shown = true;
        ToCupScreen(kScreenTwist);
        return;
    }
    NextCourse();
}
void NextRace() {
    // (Someone gone from the standings or Cup is over: too few to race, or a team with nobody.)
    if (JoinedCount() < FewestHere()) return ToJoinAgain();
    if (TeamEmpty()) return ToTeams();
    if (LinkFollows()) { // (the cup and its twist are game 1's: LinkReady)
        g_fe.startWanted = g_linkFollowed = true;
        return;
    }
    bool fresh = false;
    SeatCupPlayers();
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        fresh = g_night.Start(static_cast<int>(SeriesLength()), TeamsMode(), Battle(), !Battle() && g_fe.twist != kTwistOff);
    }
    if (fresh && (g_cup.twistCup != g_night.cup.number || g_cup.twistRule != g_fe.twist || g_night.cup.coins != (g_cup.twist != 0))) {
        const uint32_t random = static_cast<uint32_t>(SDL_GetTicks() * 2654435761ull >> 13);
        g_cup.twistCup = g_night.cup.number;
        g_cup.twistRule = g_fe.twist;
        g_cup.twist = !g_night.cup.coins ? 0u : g_fe.twist == kTwistRandom ? cup_score::PickTwist(random, g_cup.before) : g_fe.twist - 1;
        g_cup.shown = false;
        RT_LOGF("eight-view", "front end: cup %d: %d races, twist %s%s%c", g_night.cup.number,
                g_night.cup.length, cup_twist::TwistName(static_cast<cup_twist::Twist>(g_cup.twist)), g_fe.twist == kTwistRandom ? " (random)" : "", 10);
    }
    g_fe.seriesRaces = static_cast<uint32_t>(g_night.cup.race);
    if (RaceLinkAgrees()) { // (the other game's people first: the pages from here on are both games')
        g_fe.startWanted = g_linkFollowed = true;
        return;
    }
    TwistOrCourse();
}

// What the picks on the Rules page do to a cup under way: nothing, start it over (Mode or Races), or a twist that waits
// for the next cup.
enum : uint32_t { kRulesKeepCup, kRulesCupOver, kRulesTwistNext };
uint32_t RulesChange() {
    if (!g_night.UnderWay()) return kRulesKeepCup;
    if (!g_night.GoesOn(static_cast<int>(SeriesLength()), TeamsMode(), Battle())) return kRulesCupOver;
    return !Battle() && g_fe.twist != g_cup.twistRule ? kRulesTwistNext : kRulesKeepCup;
}

// The race's points: the game adds them to every racer's total at the race's end (RacedataScenario::UpdatePoints: +0xD8 the
// total before, +0xDA after) and levels the two on its results pages, before the way out. Each frame of our race once it
// has ended: the last time they differed.
void WatchPoints() {
    if (!RaceEnded()) {
        g_cup.points = {};
        g_cup.secondPageDone = false;
        return;
    }
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!racedata.Valid()) return;
    for (const bool menu : {false, true}) {
        std::array<int, mkw::kRacerCount> points{};
        int sum = 0;
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t racer = (menu ? racedata.Menu() : racedata.Race()).Player(r).Address();
            points[r] = std::max(static_cast<int>(Memory::Read16(racer + 0xDA)) - static_cast<int>(Memory::Read16(racer + 0xD8)), 0);
            sum += points[r];
        }
        if (sum == 0) continue;
        if (g_cup.points != points) RT_LOGF("eight-view", "front end: the race's points are in (%s scenario, %d in all)%c", menu ? "the menus'" : "the race's", sum, 10);
        g_cup.points = points;
        return;
    }
}

// The game's second results page (the standings so far; team VS: the teams' totals; battle: the set's) is left out when our
// own table comes right after it: it has the game's totals without coins, and its rows would show the VR a second time
// (user, Dec 23, 2026). `ctx`: the first page's GetNextPage, its answer in r3. What the second page does as it opens is
// still done, by the page itself, unseen: its FillRows writes each racer's place in the standings, team VS's winner, and in
// battle counts the points (UpdatePoints: the coins' and stats' race end too). Then what it would go on to comes next.
void SkipSecondResults(CpuContext* ctx) {
    constexpr uint32_t kSectionPages = 8, kPageIdAt = 4, kGetNextPage = 16, kFillRows = 104; // (the last two: vtable)
    const uint32_t section = mkw::SectionMgr::Get().Section().Address(), id = ctx->gpr[3];
    if (!FrontEndOn() || !g_fe.racing || !RaceEnded() || !RaceCup().Running() || g_cup.recorded || section == 0) return;
    const uint32_t page = Memory::Read32(section + kSectionPages + id * 4);
    if (!IsGuestPointer(page) || Memory::Read32(page + kPageIdAt) != id) return;
    const CpuContext saved = *ctx;
    const auto call = [&](uint32_t method) {
        ctx->gpr[3] = page;
        InvokeIndirectCpu(Memory::Read32(Memory::Read32(page) + method), ctx);
        return ctx->gpr[3];
    };
    if (!g_cup.secondPageDone) call(kFillRows); // (once a race: battle's counts the points)
    g_cup.secondPageDone = true;
    const uint32_t next = call(kGetNextPage);
    *ctx = saved;
    ctx->gpr[3] = next;
    RT_LOGF("eight-view", "front end: the game's results page %u left out, %u comes next (our table follows)%c", id, next, 10);
}

// The race as it ended, by racer: what the cup records on its way out, and what the game's results page shows before that
// (ResultsScore). `log`: the places and points in words.
std::vector<cup_score::Result> RaceResults(std::string& log) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    static const uint32_t s_testCoins = EnvU("MKW_TEST_CUP_COINS", 0);
    uint32_t level = s_testCoins;
    std::vector<cup_score::Result> results;
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < g_fe.players && r < mkw::kRacerCount && ports != 0; ++r) {
        const uint32_t port = static_cast<uint32_t>(std::countr_zero(ports)); // (racer r: the r-th joined port's player)
        ports &= ports - 1;
        const mkw::ScenarioPlayer racer = racedata.Race().Player(r);
        const mkw::RaceinfoPlayer in = info.Valid() ? info.Player(r) : mkw::RaceinfoPlayer();
        cup_score::Result x;
        x.id = g_cup.id[port];
        x.place = in.Valid() ? static_cast<int>(in.Position().Get()) : 0;
        x.points = g_cup.points[r];
        x.coins = g_cup.twist == 0 ? 0 : s_testCoins != 0 ? static_cast<int>((r * 7 + static_cast<uint32_t>(g_night.cup.race) * 3) % 6) : static_cast<int>(cup_twist::CoinsThisRace(r));
        x.team = g_fe.teams ? static_cast<int>(racer.Team().Get() & 1u) : 0;
        if (s_testCoins > 1 && g_fe.teams) { // (the test's tie)
            x.coins = 0;
            x.points = x.team == 0 && level > 0 ? 10 : 1;
            if (x.points == 10) --level;
        }
        if (!Battle() && !SuddenOn()) { // (a race that didn't count for them: their VR as it is)
            x.vrMoved = vr::LastVr(r) >= 0;
            x.vr = x.vrMoved ? vr::LastVr(r) : vr::VrOf(r);
            x.vrChange = x.vrMoved ? vr::LastChange(r) : 0;
        }
        log += " P" + std::to_string(port + 1) + ":" + std::to_string(x.place) + "/" + std::to_string(x.points) + "+" + std::to_string(x.coins);
        results.push_back(x);
    }
    // The CPUs after them (doc 115 section 12): places and points as the game gave them, for the table and their team.
    for (uint32_t r = g_fe.players; r < mkw::kRacerCount && !SuddenOn() && !CpusOff(); ++r) {
        const mkw::ScenarioPlayer racer = racedata.Race().Player(r);
        const mkw::RaceinfoPlayer in = info.Valid() ? info.Player(r) : mkw::RaceinfoPlayer();
        if (!racer.IsCpu()) continue;
        cup_score::Result x;
        x.id = cup_score::CpuId(r);
        x.cpu = static_cast<int>(racer.CharacterId().Get());
        x.place = in.Valid() ? static_cast<int>(in.Position().Get()) : 0;
        x.points = s_testCoins > 1 && g_fe.teams ? 0 : g_cup.points[r];
        x.team = g_fe.teams ? static_cast<int>(racer.Team().Get() & 1u) : 0;
        log += " CPU" + std::to_string(r + 1) + ":" + std::to_string(x.place) + "/" + std::to_string(x.points);
        results.push_back(x);
    }
    return results;
}
// The racer of result `i` of RaceResults: the players first, in order, then the CPUs.
uint32_t RacerOf(const std::vector<cup_score::Result>& results, size_t i) {
    return results[i].cpu >= 0 ? results[i].id & 0xFFu : static_cast<uint32_t>(i);
}

// The game's results page shows the cup's score (results_music.part.h): what the race gave each racer, coins included, and
// their total after it, as the standings page will have them: the cup as it would be, from the same RaceResults.
struct ShownScore {
    bool shown = false;
    int gained = 0, coins = 0, total = 0; // (gained: the place's points and the coins)
    int counted = -1;                     // the total the row counted up to (-1: left before it had)
};
std::array<ShownScore, mkw::kRacerCount> g_shownScore; // (this race's; compared as it is recorded)
}
void EightViewResultsCounted(uint32_t racer, int total) {
    if (racer < mkw::kRacerCount) g_shownScore[racer].counted = total;
}
int EightViewResultsScore(uint32_t racer, int& gained, int& coins, int& total, bool& withCoins) { // 0: not our cup's race; 1: the score; 2: a race without one
    if (!FrontEndOn() || !g_fe.racing || !RaceCup().Running() || !mkw::Racedata::Get().Valid() || racer >= mkw::kRacerCount) return 0;
    if (SuddenOn()) return 2;
    if (g_cup.recorded) return 0;
    WatchPoints(); // (the page may fill its rows before this frame's look)
    std::string log;
    const std::vector<cup_score::Result> results = RaceResults(log);
    cup_score::Night after = g_night;
    after.Record(results);
    for (size_t i = 0; i < results.size(); ++i) {
        if (RacerOf(results, i) != racer) continue;
        for (const std::vector<cup_score::Row>* list : {&after.cup.rows, &after.cup.cpus}) {
            for (const cup_score::Row& row : *list) {
                if (row.id != results[i].id) continue;
                gained = row.LastTotal();
                coins = row.lastCoins;
                total = row.Total();
                withCoins = g_cup.twist != 0;
                g_shownScore[racer] = {true, gained, coins, total, -1};
                return 1;
            }
        }
    }
    return 2;
}
namespace {
// The race is recorded: the page showed what the standings will, for every racer (one without a row is a failure too).
void CompareShownScore(const std::vector<cup_score::Result>& results) {
    const char* on = EnvSwitches::Get("MKW_VR_RESULTS");
    if (on != nullptr && on[0] == '0') return; // (the game's own points: results_music.part.h)
    int rows = 0, counted = 0;
    std::string wrong;
    for (size_t i = 0; i < results.size(); ++i) {
        const uint32_t racer = RacerOf(results, i);
        const int before = rows;
        for (const std::vector<cup_score::Row>* list : {&g_night.cup.rows, &g_night.cup.cpus}) {
            for (const cup_score::Row& row : *list) {
                const ShownScore& s = g_shownScore[racer];
                if (row.id != results[i].id || !s.shown) continue;
                ++rows;
                counted += s.counted >= 0 ? 1 : 0;
                if (s.gained != row.LastTotal() || s.coins != row.lastCoins || s.gained - s.coins != row.lastPoints || s.total != row.Total() ||
                    (s.counted >= 0 && s.counted != row.Total())) {
                    wrong += " racer " + std::to_string(racer + 1) + " +" + std::to_string(s.gained) + "/" + std::to_string(s.total) + " is +" +
                             std::to_string(row.LastTotal()) + "/" + std::to_string(row.Total());
                }
            }
        }
        if (rows == before) wrong += " racer " + std::to_string(racer + 1) + " not shown";
    }
    g_shownScore = {};
    RT_LOGF("eight-view", "front end: the results page and our standings %s (%d of %zu racers shown, %d counted)%s%c", wrong.empty() ? "agree" : "DISAGREE:",
            rows, results.size(), counted, wrong.c_str(), 10);
}

// The race's way out (SectionMgr::SetNextSection's hook, the results done): its points and coins into the cup.
void RecordRace() {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!racedata.Valid() || !RaceCup().Running()) return;
    g_cup.recorded = true;
    std::string log;
    const std::vector<cup_score::Result> results = RaceResults(log);
    g_cup.cpuCharacter.fill(-1);
    for (const cup_score::Result& x : results) {
        if (x.cpu < 0) continue;
        g_cup.cpuCharacter[x.id & 0xFFu] = x.cpu;
        g_cup.cpuKart[x.id & 0xFFu] = racedata.Race().Player(x.id & 0xFFu).KartId().Get();
    }
    if (SuddenOn()) {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        g_night.RecordSudden(results);
        g_sudden.cup = g_night.sudden;
        RT_LOGF("eight-view", "front end: sudden death (seat:place/points+coins):%s; the night won by %u%c", log.c_str(), g_night.sudden.rows[0].id, 10);
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        g_night.Record(results, static_cast<int>(racedata.Race().Settings().CourseId().Get()));
    }
    RT_LOGF("eight-view", "front end: cup %d, race %d of %d (player:place/points+coins):%s%c", g_night.cup.number, g_night.cup.race,
            g_night.cup.length, log.c_str(), 10);
    if (!Battle()) CompareShownScore(results);
    log.clear();
    for (const cup_score::Row& row : g_night.cup.rows) log += " " + std::to_string(row.id) + ":" + std::to_string(row.Total());
    for (const cup_score::Row& row : g_night.cup.cpus) log += " CPU" + std::to_string((row.id & 0xFFu) + 1) + ":" + std::to_string(row.Total());
    if (g_night.cup.teams) log += "; red " + std::to_string(g_night.cup.TeamTotal(0)) + ", blue " + std::to_string(g_night.cup.TeamTotal(1));
    RT_LOGF("eight-view", "front end: cup %d totals:%s%c", g_night.cup.number, log.c_str(), 10);
    if (g_fe.testStart > 0 && g_night.cup.teams) { // (what the table shows adds up)
        int sum[2] = {};
        for (const cup_score::Row* const row : g_night.cup.Table()) {
            for (const cup_score::Past& race : row->races) sum[row->team] += race.Total();
        }
        const bool right = sum[0] == g_night.cup.TeamTotal(0) && sum[1] == g_night.cup.TeamTotal(1);
        RT_LOGF("eight-view", "front end: test: the teams' totals are %s%c", right ? "their racers'" : "WRONG", 10);
    }
    if (g_night.cup.Over()) {
        g_cup.before = g_cup.twist;
        std::string winners;
        for (const uint32_t id : g_night.won.back().winners) winners += " " + std::to_string(id);
        RT_LOGF("eight-view", "front end: cup %d won by%s%s%c", g_night.cup.number, winners.c_str(),
                g_night.won.back().team == cup_score::kBothTeams ? " (a tie: both teams)" : "", 10);
    }
}

// Back on our page from a race.
void BackFromRace(bool finished) {
    HopRaceDone();
    if (SuddenOn()) {
        if (!finished) return ToCupScreen(kScreenSudden); // (Quit: once more)
        SuddenEnd();
    }
    if (finished && g_night.cup.number > 0) {
        g_fe.seriesRaces = g_night.cup.Over() ? 0u : static_cast<uint32_t>(g_night.cup.race);
        if (g_night.cup.Over()) RT_LOGF("eight-view", "front end: the series is over%c", 10);
        g_cup.pick = 0;
        ToCupScreen(g_night.cup.Over() ? kScreenCupOver : kScreenStandings);
        return;
    }
    g_fe.seriesRaces = g_night.cup.Running() ? static_cast<uint32_t>(g_night.cup.race) : 0u;
    g_cup.shown = false;   // (a reminder of the twist when it goes on)
    g_cup.resumed = true;
    HopArrive();
    RT_LOGF("eight-view", "front end: quit; the lobby%c", 10);
}

// The game's own totals (menu racers +0xD8 / +0xDA) when a cup goes on with other racers in the slots: the players' from
// and the CPUs' from the cup, a new CPU's from 0.
// The starting order is the places of the race before, by racer, and must be 1 to N: GMData::HandlePositionTracking
// (0x8052EB90) files each racer under theirs. With no CPUs, 2 left of 4 with places 3 and 4 had it write through a racer who
// isn't there; someone who wasn't in that race has place 0. Then those here line up by their own last places, the rest after.
void WriteStartOrder(const mkw::RaceScenario& menu) {
    const uint32_t n = CpusOff() ? std::min<uint32_t>(g_fe.players, mkw::kRacerCount) : mkw::kRacerCount;
    const auto at = [&](uint32_t r) { return menu.Player(r).Address() + kRacerPlaces; };
    uint32_t seen = 0;
    for (uint32_t r = 0; r < n; ++r) seen |= 1u << (Memory::Read16(at(r)) & 0x1Fu);
    if (seen == ((1u << n) - 1u) << 1) return;
    std::array<uint32_t, mkw::kRacerCount> was{};
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < n; ++r, ports &= ports - 1) {
        was[r] = 100 + r; // (a CPU, or not in the last race: behind those who were)
        if (r >= g_fe.players || ports == 0) continue;
        const uint32_t port = static_cast<uint32_t>(std::countr_zero(ports));
        for (const cup_score::Row& row : g_night.cup.rows) {
            if (g_cup.id[port] != 0 && row.id == g_cup.id[port] && row.place > 0) was[r] = static_cast<uint32_t>(row.place);
        }
    }
    std::string log;
    for (uint32_t r = 0; r < n; ++r) {
        uint32_t place = 1;
        for (uint32_t o = 0; o < n; ++o) place += was[o] < was[r] ? 1u : 0u;
        Memory::Write16(at(r), static_cast<uint16_t>(place << 8 | place));
        log += " " + std::to_string(place);
    }
    RT_LOGF("eight-view", "front end: not the race before's racers: they line up%s%c", log.c_str(), 10);
}
// A CPU of the race to come (WriteScenario): in a cup under way who it was in the last race, so its points in the table are one
// character's. A player has taken that character since, or a new cup: the boot list's (and the clash check after it).
void CupCpu(uint32_t r, const mkw::ScenarioPlayer& racer) {
    const auto taken = [&](uint32_t character) {
        uint32_t ports = g_fe.joined;
        for (uint32_t k = 0; k < g_fe.players && ports != 0; ++k, ports &= ports - 1) {
            if (RaceCharacter(static_cast<uint32_t>(std::countr_zero(ports)), k) == character) return true;
        }
        return false;
    };
    const int was = g_fe.seriesRaces > 0 && !SuddenOn() ? g_cup.cpuCharacter[r] : -1;
    const bool keep = was >= 0 && !taken(static_cast<uint32_t>(was));
    racer.CharacterId().Set(keep ? static_cast<uint32_t>(was) : kPicks[r].character);
    racer.KartId().Set(keep ? g_cup.cpuKart[r] : kPicks[r].kart);
}
void WriteCupTotals(const mkw::RaceScenario& menu) {
    if (!g_cup.resumed) { // (the total before the race: what it is now, so WatchPoints sees only this race's)
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t racer = menu.Player(r).Address();
            Memory::Write16(racer + 0xD8, Memory::Read16(racer + 0xDA));
        }
        return;
    }
    g_cup.resumed = false;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        uint16_t points = 0;
        for (const cup_score::Row& row : g_night.cup.rows) {
            if (r < g_fe.players && row.id == g_cup.id[r]) points = static_cast<uint16_t>(row.points);
        }
        for (const cup_score::Row& row : g_night.cup.cpus) {
            if (r >= g_fe.players && row.id == cup_score::CpuId(r)) points = static_cast<uint16_t>(row.points);
        }
        const uint32_t racer = menu.Player(r).Address();
        Memory::Write16(racer + 0xD8, points);
        Memory::Write16(racer + 0xDA, points);
    }
}

// The game asks whether a race is the set's last (RaceMenu::IsFinalRace USA 0x8083A180, OnButtonClick) from SectionParams:
// VS, +96 the race's number against +100 the set's length; battle, a team's wins at +100. Only its own menus set them, so
// its last race still offered "Next Race". Each frame of our race.
// The results' menu picks its layout (Next Race and Quit, or the last race's one button) while the race's section loads,
// so also as the race is asked for (`loading`): there a cup's last battle passes for won, until the battle runs.
void MarkLastRace(bool loading) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (loading || !RaceEnded()) g_cup.recorded = false;
    const cup_score::Cup& cup = RaceCup();
    if (!params.Valid() || !cup.Running() || g_cup.recorded) return; // (recorded: the cup is a race further)
    const uint32_t wins = params.BattleWins(0).Get() + params.BattleWins(1).Get();
    if (g_fe.mode >= 2) { // (once the last battle's win is counted: no more balls to win than the most won)
        const bool last = cup.race + 1 >= cup.length;
        if (loading) {
            if (last) params.RaceLimit().Set(std::max(params.BattleWins(0).Get(), params.BattleWins(1).Get()));
        } else if (!RaceEnded()) {
            g_cup.winsBefore = wins;
            if (g_fe.raceFrames > 60) params.RaceLimit().Set(static_cast<uint32_t>(cup.length));
        } else if (last && wins > g_cup.winsBefore) {
            params.RaceLimit().Set(std::max(params.BattleWins(0).Get(), params.BattleWins(1).Get()));
        }
    } else {
        Memory::Write32(params.Address() + 96, static_cast<uint32_t>(cup.race) + 1);
        params.RaceLimit().Set(static_cast<uint32_t>(cup.length));
    }
}

void LeaveCupOver(bool toJoin) {
    const bool over = g_night.over;
    ChangeAfterOk([over, toJoin] {
        if (over) {
            const std::lock_guard<std::mutex> lock(g_nightMutex);
            g_night.NewNight();
            g_cup.twistCup = 0; // (cup 1 again: its own twist, also after a night of one cup)
        }
        if (toJoin || over) {
            HopArrive();
            g_fe.screen = kScreenLobby;
            g_fe.rulesOpen = false;
            if (Picker() < PAD_MAX_CONTROLLERS) PointerPlace(Picker(), front_end::kPointGo);
        } else if (HopOn()) { // (a cup ended on Join: the new people haven't picked)
            HopNext(0);
        } else {
            NextRace();
        }
    });
}
void CupPageDone() { // the twist, the standings or Sudden death, timed out or skipped
    if (g_fe.screen == kScreenTwist || g_fe.screen == kScreenSudden) NextCourse();
    else NextRace();
}
void CupPagePress(uint32_t port, uint16_t now) {
    if (!Leads(port)) return; // (the others have nothing of their own here: quiet)
    if (g_fe.screen == kScreenStandings && (now & PAD_BUTTON_B) != 0) return HopToJoin(port);
    const bool a = (now & (PAD_BUTTON_A | PAD_BUTTON_START)) != 0;
    if (g_fe.screen != kScreenCupOver) {
        if (a) {
            Sfx(kSndOk, port);
            CupPageDone();
        }
    } else if ((now & (PAD_BUTTON_UP | PAD_BUTTON_DOWN)) != 0 && !g_night.over && !LinkFollows()) {
        g_cup.pick ^= 1u;
        Sfx(kSndMove, port);
    } else if (a && CupNightFinish()) { // (that press does nothing else)
        CupNightSound(kSndDecide);
    } else if (a && g_cup.pick == 1 && !g_night.over) {
        OpenAsk(port);
    } else if (a || ((now & PAD_BUTTON_B) != 0 && !g_night.over)) {
        Sfx(kSndOk, port);
        LeaveCupOver(!a);
    }
}
void CupClick(uint32_t button) { // (the mouse: 0 Next cup or the night's OK, 1 End the night; Back: 2, to Join first)
    if (g_fe.screen != kScreenCupOver) return;
    if (button == 1) {
        if (g_night.over || LinkFollows()) return;
        g_cup.pick = 1;
        return OpenAsk(Picker() % PAD_MAX_CONTROLLERS);
    }
    if (button == 0) g_cup.pick = 0;
    if (button == 0 && CupNightFinish()) return CupNightSound(kSndDecide);
    Sfx(kSndOk, Picker() % PAD_MAX_CONTROLLERS);
    LeaveCupOver(button == 2);
}
// Each frame on our page (g_fe.screenFrames already counted).
void CupPagesStep() {
    if (g_fe.screen == kScreenTwist) {
        for (uint32_t h = 1; h <= kTwistHops && TwistRuns(); ++h) {
            if (g_fe.screenFrames == HopFrame(h)) Sfx(h == kTwistHops ? kSndDecide : kSndHop, Picker() % PAD_MAX_CONTROLLERS);
        }
        if (g_fe.testStart > 0 && g_fe.screenFrames == 200 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-twist");
        if (g_fe.screenFrames >= kTwistFrames + (TwistRuns() ? 45u : 0u)) CupPageDone();
    } else if (g_fe.screen == kScreenSudden) {
        if (g_fe.testStart > 0 && g_fe.screenFrames == 120 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-sudden");
        if (g_fe.screenFrames >= kSuddenFrames) CupPageDone();
    } else if (g_fe.screen == kScreenCupOver) {
        CupNightStep();
    } else if (g_fe.screen == kScreenStandings && g_fe.screenFrames >= kStandingsFrames) {
        CupPageDone();
    }
}

// ---- Carry on without them (the user, Dec 24, 2026: one controller gone held everyone's page for good) ----------------------
// The reconnect window's way out (PadWait): the missing player leaves as on Join. Their points and cups stay in the night's
// list and their name tag gets them back there; everyone else keeps their seat, number and colour until the next race.
void SuddenLeave(uint32_t seat) { // (they have left before it: with one leader still here, the night is theirs)
    Sudden& s = g_sudden;
    const uint32_t was = s.joined, n = JoinedCount();
    s.joined &= ~(1u << SuddenPortOf(seat));
    if (s.teamsFor == was) s.teamsFor = s.joined;
    if (s.tvsFor == was) s.tvsFor = s.joined;
    if (n < 3) {
        const uint32_t id = g_cup.id[seat == 0 ? 1 : 0];
        {
            const std::lock_guard<std::mutex> lock(g_nightMutex);
            g_night.RecordSudden({{id, 1, 0, 0, 0}});
        }
        RT_LOGF("eight-view", "front end: the night won by %u (the only leader still here)%c", id, 10);
        SuddenEnd();
        ReloadExtraKarts(); // (everyone is back in their seat with the page still up)
        g_fe.seriesRaces = 0;
        g_cup.pick = 0;
        ToCupScreen(kScreenCupOver);
        return;
    }
    // The racers' seats close up, their places on the grid with them.
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const auto at = [&](uint32_t r) { return racedata.Menu().Player(r).Address() + kRacerPlaces; };
    std::vector<uint32_t> places;
    for (uint32_t r = 0; r < n && racedata.Valid(); ++r) places.push_back(Memory::Read16(at(r)) & 0xFFu);
    for (uint32_t r = seat; r + 1 < n; ++r) {
        SwapSeats(r + 1, r);
        s.trades.emplace_back(r + 1, r);
        if (!places.empty()) std::swap(places[r], places[r + 1]);
    }
    g_fe.joined = (1u << (n - 1)) - 1u;
    for (uint32_t r = 0; r < places.size(); ++r) {
        const uint32_t place = r + 1 == n ? n : places[r] - (places[r] > places[n - 1] ? 1u : 0u);
        Memory::Write16(at(r), static_cast<uint16_t>(place << 8 | place));
    }
    if (g_fe.tvsFor != 0) {
        uint32_t tvs = 0;
        for (uint32_t r = 0; r + 1 < n; ++r) tvs |= 1u << g_fe.tvOf[r] % 2;
        g_fe.tvsFor = tvs == 3 ? g_fe.joined : 0u;
    }
    RT_LOGF("eight-view", "front end: sudden death goes on with %u%c", JoinedCount(), 10);
}
void SplitsAfterLeaving(uint32_t was); // menu_front_end_hop.part.h, as the next
void HopCarriedOn(uint32_t seat);
void CarryOnWithout(uint32_t seat) {
    const bool meetAgain = LinkSeated(); // (two linked games: the others are told, and they meet again without them)
    if (meetAgain) seat -= LinkFirst(RaceLinkSide()), LinkPagesLeave();
    const uint32_t bit = 1u << seat, was = g_fe.joined;
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        for (cup_score::Row& r : g_night.cup.rows) r.here = r.here && (g_cup.id[seat] == 0 || r.id != g_cup.id[seat]); // (the tables: "left")
    }
    g_tags[seat].list = g_tags[seat].letters = false;
    g_mii[seat].choosing = false;
    if (SuddenOn()) return SuddenLeave(seat);
    g_fe.joined &= ~bit;
    LeadUpdate();
    g_fe.ready &= ~bit;
    g_fe.allDone = 0;
    g_cup.resumed = true; // (the racers after them move up a slot: the game's totals are written again)
    if (g_fe.mousePort == seat) g_fe.mousePort = Picker();
    // The others' teams and TVs as they were, unless a TV has nobody now: then the even split.
    const bool tvs = g_fe.tvsFor == was;
    SplitsAfterLeaving(was);
    if (tvs && g_fe.tvsFor == 0 && g_fe.screen == kScreenTvs) EvenTvs(), g_fe.ready = 0;
    HopCarriedOn(seat);
    RT_LOGF("eight-view", "front end: player %u has left (%u in)%c", seat + 1, JoinedCount(), 10);
    if (meetAgain && JoinedCount() != 0) {
        g_fe.startWanted = g_linkFollowed = true;
    } else if (JoinedCount() < FewestHere()) {
        if (g_fe.screen == kScreenLobby) g_feNext = nullptr, g_fe.nextIn = 0; // (Go was on its way)
        else if (g_fe.screen != kScreenCupOver && g_fe.screen != kScreenStandings) ToJoinAgain(); // (those two: NextRace)
    } else if (TeamEmpty() && (g_fe.screen == kScreenCourses || g_fe.screen == kScreenTwist || g_fe.screen == kScreenHomes)) {
        g_fe.startWanted = false;
        ToTeams();
    } else if (TeamEmpty() && g_fe.screen == kScreenTeams) {
        g_fe.ready = 0; // (someone must change over)
    } else if (g_fe.screen == kScreenCourses && !g_fe.decided) {
        // Their vote goes with them; everyone else's in, one of those is drawn (again, if the light was running).
        g_fe.vote[seat] = -1;
        g_fe.voteOrder[seat] = 0;
        g_fe.roulette = false;
        g_fe.drawn = -1;
        DrawWhenAllIn();
    }
}
