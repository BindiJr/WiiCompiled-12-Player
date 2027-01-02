// Two linked games, each with its own players in its menus (1 to 8, at most 12 together) (doc 130 section 8, MKW_ROLLBACK_LINK agree=1). Once both have
// picked (NextRace) they trade their players and their rules (race_link_plan.h), and the pages from there to the race have
// everyone: the cup's twist, and Courses, where everyone votes and game 1 draws (LinkTable). Game 1's players race from the
// first seats and game 2's from the ones after them, in both games; game 2's people take their controllers along (LinkTrade). The rules are game 1's,
// and they stay for the cup. Either leader's B on Courses leaves the shared pages: the other game waits. Back on our page after
// the race everyone here has their own seat again and the others are gone; both games keep the night's table with everyone in
// it. Game 1's leader guides the night: the rules, and ending a cup or the night, which game 2 then does too (LinkEndStep;
// LinkFollows: this is game 2). Before that each game's pages go at their own pace; while one waits, its leader's B takes it
// back to Join.
bool g_linkSeats = false; // the seats are traded: all 12 in
std::array<uint32_t, kRaceLinkSeats> g_linkIds{}; // the other game's people in our night, between two races
std::array<uint32_t, kRaceLinkSeats> g_linkOwn{}; // and ours
std::vector<std::pair<uint32_t, uint32_t>> g_linkPeople; // who they are there, and here
uint32_t g_linkPeopleOf = 0;                             // (of which start of that game)
std::array<uint32_t, 2> g_linkCount{}; // how many each game has in this race (or the last one)
uint32_t LinkFirst(uint32_t game) { return game == 0 ? 0u : g_linkCount[0]; }
uint32_t LinkOwn() { return g_linkCount[RaceLinkSide()]; }
uint32_t LinkTheirs() { return g_linkCount[1 - RaceLinkSide()]; }
uint32_t FewestHere() { return RaceLinkAgrees() ? 1u : 2u; }
uint32_t g_linkOffered = 0; // the players the other game was told of
bool g_linkAnew = false;    // someone has left since: that is being taken back, to tell it again
bool LinkSeated() { return g_linkSeats; }
bool LinkFollows() { return RaceLinkAgrees() && RaceLinkSide() == 1; }
bool g_linkFollowed = false; // ready, and waiting for the other game (NextRace)
bool g_linkBack = false; // the leader wants back to Join: as soon as the other game knows
bool g_linkCourse = false; // game 2: nobody votes, and game 1's course isn't here yet
std::array<int32_t, PAD_MAX_CONTROLLERS> g_linkVr{}; // everyone's VR, -1 a guest's (the players page)
bool LinkWaiting() { return g_linkSeats ? g_linkCourse : g_fe.startWanted && RaceLinkAgrees(); }
void LinkPagesLeave();
void LinkTakeBack() {
    if (g_linkSeats) {
        LinkPagesLeave();
        return HopToJoin(Picker());
    }
    if (g_linkBack) return;
    g_linkBack = true;
    if (g_linkOffered != 0) RaceLinkTakeBack();
}
std::string LinkHint(); // menu_front_end_address.part.h, as the next
std::string LinkRefusal();
void AddressReached(const std::string& names);
// The band's line (front_end_page.cpp): why nothing happens.
std::string LinkSays() {
    if (g_linkRules > 0) return "Game 1 sets the rules.";
    if (RaceLinkLeftNotice()) return "The other game has left.";
    if (RaceLinkHereNotice() && !LinkWaiting() && !g_linkSeats && g_fe.screen != kScreenLobby) return "The other game is here."; // (Join: LinkHint)
    if (g_linkSeats && g_linkCourse) return "Waiting for the other game.";
    if (!LinkWaiting() || g_linkBack) return {};
    if (RaceLinkRefused()) return LinkRefusal();
    if (RaceLinkTooMany()) return "At most twelve players in both games.";
    if (JoinedCount() > kRaceLinkSeats) return "At most eight players here.";
    return RaceLinkThere() && g_fe.screen != kScreenGlobe ? "Waiting for the other game." : LinkHint(); // (the globe's window says so)
}
void LinkIdsToo(std::vector<uint32_t>& ids) {
    for (const uint32_t id : g_linkIds) {
        if (RaceLinkAgrees() && id != 0) ids.push_back(id);
    }
}
// The other game's people take their place in our night, as who they were in the races before.
void LinkPeople(const RaceLinkOffer& theirs) {
    // (Started again, that game's people have new numbers: whoever has a name is who had it before.)
    if (g_linkPeopleOf != RaceLinkTheirSession()) {
        g_linkPeopleOf = RaceLinkTheirSession();
        const auto before = std::exchange(g_linkPeople, {});
        for (const RaceLinkSeat& seat : theirs.seats) {
            for (const auto& [there, here] : before) {
                const cup_score::Player* const x = g_night.Find(here);
                if (seat.name[0] != 0 && x != nullptr && x->elsewhere == seat.name.data()) g_linkPeople.emplace_back(seat.id, here);
            }
        }
    }
    const uint32_t from = LinkFirst(1 - RaceLinkSide());
    for (uint32_t p = 0; p < LinkTheirs(); ++p) {
        const uint32_t port = p + from, there = theirs.seats[p].id;
        const auto known = std::find_if(g_linkPeople.begin(), g_linkPeople.end(), [&](const auto& x) { return x.first == there; });
        g_cup.id[port] = known != g_linkPeople.end() ? known->second : 0;
    }
    SeatCupPlayers();
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    g_linkIds = {}, g_linkOwn = {};
    for (uint32_t p = 0; p < LinkOwn(); ++p) g_linkOwn[p] = g_cup.id[p + LinkFirst(RaceLinkSide())];
    for (uint32_t p = 0; p < LinkTheirs(); ++p) {
        const uint32_t id = g_cup.id[p + from], there = theirs.seats[p].id;
        if (std::none_of(g_linkPeople.begin(), g_linkPeople.end(), [&](const auto& x) { return x.first == there; })) g_linkPeople.emplace_back(there, id);
        for (cup_score::Player& x : g_night.players) {
            if (x.id == id) x.elsewhere = theirs.seats[p].name.data();
        }
        g_linkIds[p] = id;
    }
    std::string names;
    for (uint32_t p = 0; p < LinkTheirs(); ++p) {
        std::string one;
        for (const char c : std::string(theirs.seats[p].name.data())) {
            if (front_end_profiles::Allowed(c)) one += c; // (whatever the other game sent)
        }
        if (!one.empty()) names += (names.empty() ? "" : ", ") + one;
    }
    if (!names.empty()) AddressReached(names);
}
bool LinkedSeatElsewhere(uint32_t port) { return g_linkSeats && port - LinkFirst(RaceLinkSide()) >= LinkOwn() && port < g_linkCount[0] + g_linkCount[1]; }

// A Mii stays at home (its face and body would have to be sent too): the weight class's stand-in races, in both games.
uint32_t LinkCard(uint32_t port) {
    static constexpr uint32_t kStandIn[3] = {0, 8, 16}; // (kCards: Baby Mario, Mario, Wario)
    return OnMiiCard(port) ? kStandIn[PortWeight(port) % 3] : g_fe.card[port];
}
// The teams as picked, but for the last ones of a team with more than the game's six, and with no CPUs nobody has a team to
// themselves.
void LinkTeams() {
    const uint32_t n = JoinedCount();
    for (uint32_t p = n; p-- > 0;) {
        uint32_t blue = 0;
        for (uint32_t i = 0; i < n; ++i) blue += g_fe.team[i] % 2;
        const uint32_t on = g_fe.team[p] % 2 == 1 ? blue : n - blue;
        if (on > kTeamMax || (on == n && CpusOff())) g_fe.team[p] = 1 - g_fe.team[p] % 2;
    }
}
RaceLinkVotes g_linkVotes; // ours, as told
RaceLinkEnd g_linkEnd;
uint32_t g_linkEndsSeen = 0, g_linkEndsFrom = 0; // the ends game 1 told of that are done here (of which start of that game)

// ---- One night again (race_link_night.h) ------------------------------------------------------------------------------------
// One of the two was closed and started again, or raced on alone: before they meet, the one that got further hands its night
// over, with what the next race needs of the last one: the rules, the twist, the starting order and who the CPUs are.
struct LinkCarry {
    cup_score::Night night;
    std::array<uint32_t, 7> rules{}; // mode, class, CPUs, items, courses, races, the Rules page's twist
    uint32_t twist = 0, before = 0;
    std::array<uint32_t, kRaceLinkSeats> seats{}; // the other game's people by their seats there, as the night has them (guests have no name)
    std::array<uint32_t, mkw::kRacerCount> places{}, ranks{}, karts{};
    std::array<int, mkw::kRacerCount> cpus{};
    void Fields(race_link_night::Pack& p) {
        cup_score::NightFields::Of(p, night);
        static constexpr int64_t kLast[7] = {3, 3, 3, 3, 2, 15, 6};
        for (size_t i = 0; i < rules.size(); ++i) p.Num(rules[i], 0, kLast[i]);
        p.Num(twist, 0, 5), p.Num(before, 0, 5);
        for (uint32_t& id : seats) p.Id(id);
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) p.Num(places[r], 0, 12), p.Num(ranks[r], 0, 12), p.Num(karts[r], 0, 35), p.Num(cpus[r], -1, race_link_night::kCharacters - 1);
    }
};
std::vector<uint8_t> g_linkNight; // ours as last told, and its number
uint32_t g_linkNightNumber = 0;
uint32_t g_linkTaken = 0, g_linkTakenFrom = 0; // the other's night taken over, and of which start of that game
bool g_linkCarried = false; // since the last race: it is one night again
std::array<uint32_t, mkw::kRacerCount> g_linkPlaces{}, g_linkRanks{}; // the starting order that came with it (none: 0)
// The place of the race before once more: the AI that takes over past the line drives by it. Left from another race, or 0 in a
// game just started, the two games' karts parted there (Jan 2, 2027).
constexpr uint32_t kRacerRank = 0xE2;

void LinkNightNow(std::vector<uint8_t>& bytes) {
    LinkCarry c;
    c.night = g_night;
    for (cup_score::Player& p : c.night.players) p.card = p.card < kMiiCard ? p.card : 8u; // (a Mii stays at home: LinkCard)
    c.rules = {g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.courses, g_fe.races, g_fe.twist};
    c.twist = g_cup.twist, c.before = g_cup.before, c.seats = g_linkIds;
    const mkw::Racedata racedata = mkw::Racedata::Get();
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        c.places[r] = racedata.Valid() ? std::min(Memory::Read16(racedata.Menu().Player(r).Address() + kRacerPlaces) & 0xFFu, 12u) : 0u;
        c.ranks[r] = racedata.Valid() ? std::min<uint32_t>(Memory::Read8(racedata.Menu().Player(r).Address() + kRacerRank), 12u) : 0u;
        c.cpus[r] = g_cup.cpuCharacter[r] < static_cast<int>(race_link_night::kCharacters) ? g_cup.cpuCharacter[r] : -1;
        c.karts[r] = c.cpus[r] < 0 ? 0u : std::min(g_cup.cpuKart[r], 35u);
    }
    race_link_night::Pack p;
    c.Fields(p);
    bytes = std::move(p.bytes);
}
// From here on everyone in the night has the same number in both games.
void LinkOneNight(const char* how) {
    g_linkPeople.clear();
    for (const cup_score::Player& p : g_night.players) g_linkPeople.emplace_back(p.id, p.id);
    g_linkPeopleOf = RaceLinkTheirSession();
    g_linkCarried = true;
    std::string totals;
    for (const cup_score::Row* const row : g_night.cup.Table()) totals += " " + std::to_string(row->id) + ":" + std::to_string(row->Total());
    for (const cup_score::Player& p : g_night.Standing()) totals += p.cups > 0 ? " cups " + std::to_string(p.id) + ":" + std::to_string(p.cups) : "";
    RaceLinkNightSay(how);
    RT_LOGF("eight-view", "front end: linked games: %s: cup %d, %d of %d races done, %zu cups won;%s%c", how, g_night.cup.number, g_night.cup.race, g_night.cup.length,
            g_night.won.size(), totals.c_str(), 10);
}
void LinkTakeNight(const std::vector<uint8_t>& bytes) {
    LinkCarry c;
    race_link_night::Pack p(bytes);
    c.Fields(p);
    if (!p.Done()) return RaceLinkNightSay("the other game's night can't be read; the cup starts over");
    race_link_night::OtherSide(c.night);
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        g_night = std::move(c.night);
    }
    g_guestsLeft.clear(); // (numbers of the night that was here)
    g_cup.id = {};
    for (uint32_t k = 0; k < kRaceLinkSeats; ++k) {
        const cup_score::Player* const x = g_night.Find(c.seats[k]);
        if (x != nullptr && x->tag.empty() && g_tags[k].name.empty()) g_cup.id[k] = x->id; // (a guest: known by their seat)
    }
    if (RaceLinkSide() == 0) { // (game 2's rules are game 1's anyway: LinkReady)
        const bool teams = TeamsMode();
        g_fe.mode = c.rules[0], g_fe.cls = c.rules[1];
        CpuPick() = c.rules[2], ItemPick() = c.rules[3]; // (this mode's own, so after it)
        g_fe.courses = c.rules[4], g_fe.races = c.rules[5], g_fe.twist = c.rules[6];
        SeatCupPlayers();
        for (const cup_score::Row& row : g_night.cup.rows) {
            for (uint32_t k = 0; k < PAD_MAX_CONTROLLERS && TeamsMode() && !teams; ++k) {
                if (g_cup.id[k] == row.id) g_fe.team[k] = static_cast<uint32_t>(row.team); // (nobody has picked one here)
            }
        }
    }
    SeatCupPlayers();
    g_cup.twist = c.twist, g_cup.before = c.before, g_cup.twistCup = g_night.cup.number, g_cup.twistRule = g_fe.twist;
    g_cup.shown = true; // (the twist's page has been, in the other game)
    g_cup.cpuCharacter = c.cpus, g_cup.cpuKart = c.karts;
    g_fe.seriesRaces = static_cast<uint32_t>(g_night.cup.race);
    g_linkPlaces = c.places, g_linkRanks = c.ranks;
    g_linkEndsSeen = RaceLinkTheirEnd().count, g_linkEndsFrom = RaceLinkTheirSession(); // (those were before)
    LinkOneNight("the cup goes on, taken over from the other game");
}
// Each frame on our page without the other's people; `waits`: ours are ready. What comes next (kTake: our people must first
// have taken their "ready" back).
race_link_night::Step LinkNightStep(bool waits) {
    using race_link_night::Step;
    race_link_night::Standing ours, theirs;
    const bool heard = RaceLinkTheirNight(ours, theirs);
    if (g_linkTakenFrom != RaceLinkTheirSession()) g_linkTaken = 0;
    if (g_linkPeopleOf != RaceLinkTheirSession()) g_linkCarried = false; // (started again once more)
    ours.gate = waits ? 1 : 0;
    ours.shared = g_linkPeople.empty() ? 0 : 1;
    ours.anew = RaceLinkApart() || (ours.shared != 0 && g_linkPeopleOf != RaceLinkTheirSession()) ? 1 : 0;
    ours.won = static_cast<uint32_t>(g_night.won.size()), ours.race = static_cast<uint32_t>(g_night.cup.race);
    if (waits && heard && ours.anew + theirs.anew != 0 && ours.shared != 0) {
        std::vector<uint8_t> now;
        LinkNightNow(now);
        if (now != g_linkNight) g_linkNight = std::move(now), ++g_linkNightNumber;
    }
    ours.number = g_linkNightNumber, ours.taken = g_linkTaken;
    Step next = heard ? race_link_night::Next(ours, theirs, RaceLinkSide()) : Step::kWait;
    const std::vector<uint8_t>* const night = next == Step::kTake ? RaceLinkNightBytes() : nullptr;
    if (waits && night != nullptr && g_linkOffered == 0) {
        g_linkTaken = ours.taken = theirs.number, g_linkTakenFrom = RaceLinkTheirSession();
        g_linkCarried = false;
        LinkTakeNight(*night);
        next = Step::kGoOn;
    } else if (waits && next == Step::kGoOn && !g_linkCarried && ours.number != 0 && theirs.taken == ours.number) {
        LinkOneNight("the cup goes on, handed over to the other game");
    }
    RaceLinkTellNight(ours, g_linkNight);
    return next;
}
// The cup and the grid of the race to come, the same in both games.
void LinkCup(const RaceLinkRules& ours, const RaceLinkRules& theirs) {
    const RaceLinkRules& rules = LinkFollows() ? theirs : ours;
    const int length = static_cast<int>(SeriesLength());
    bool same = rules.cupRace == 0 || (ours.apart + theirs.apart == 0 && ours.cup == theirs.cup && ours.cupRace == theirs.cupRace);
    {
        const std::lock_guard<std::mutex> lock(g_nightMutex);
        if (LinkFollows()) {
            std::vector<uint32_t> here;
            for (const cup_score::Player& x : g_night.players) here.push_back(x.id);
            same = g_night.Follow(static_cast<int>(rules.cup), static_cast<int>(same ? rules.cupRace : 99), length, TeamsMode(), Battle(), rules.twist != 0, here);
        } else if (!same) {
            g_night.StartOver(g_night.cup.number, length, TeamsMode(), Battle(), rules.twist != 0);
        }
    }
    if (!same || (LinkFollows() && rules.cupRace == 0 && g_cup.twistCup != g_night.cup.number)) g_cup.shown = false; // (a new cup: its twist's page)
    g_cup.twist = rules.twist;
    g_fe.twist = rules.twistRule, g_fe.courses = rules.courses;
    g_cup.twistCup = g_night.cup.number, g_cup.twistRule = g_fe.twist;
    g_fe.seriesRaces = static_cast<uint32_t>(g_night.cup.race);
    g_cup.resumed = true; // (the game's own totals are written again, from the cup)
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid() && g_fe.seriesRaces == 0) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) { // (a new cup's grid: not each game's last race before they met)
            Memory::Write16(racedata.Menu().Player(r).Address() + kRacerPlaces, static_cast<uint16_t>((r + 1) << 8 | (r + 1)));
            Memory::Write8(racedata.Menu().Player(r).Address() + kRacerRank, 0);
        }
    } else if (racedata.Valid() && same && g_linkPlaces[0] != 0) { // (the last race wasn't this game's: its places came with the night)
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            Memory::Write16(racedata.Menu().Player(r).Address() + kRacerPlaces, static_cast<uint16_t>(g_linkPlaces[r] << 8 | g_linkPlaces[r]));
            Memory::Write8(racedata.Menu().Player(r).Address() + kRacerRank, static_cast<uint8_t>(g_linkRanks[r]));
        }
    }
    g_linkPlaces = {};
    g_linkTaken = 0;
    g_linkCarried = false;
    RT_LOGF("eight-view", "front end: linked games: cup %d, race %u of %d%s%c", g_night.cup.number, g_fe.seriesRaces + 1, g_night.cup.length,
            same ? "" : ": NOT AT THE SAME RACE, the cup starts over", 10);
}
// Game 2's people take their controllers along to the seats after game 1's, or back home (the same trades the other way round:
// with fewer in game 1 the two places overlap).
void LinkTrade(bool out) {
    if (RaceLinkSide() == 0) return;
    for (uint32_t k = 0; k < LinkOwn(); ++k) {
        const uint32_t p = out ? LinkOwn() - 1 - k : k, q = p + LinkFirst(1);
        const auto other = [&](uint32_t x) { return x == p ? q : x == q ? p : x; };
        SwapSeats(p, q);
        std::swap(g_fe.cursor[p], g_fe.cursor[q]);
        std::swap(g_fe.vote[p], g_fe.vote[q]);
        std::swap(g_fe.voteOrder[p], g_fe.voteOrder[q]);
        std::swap(g_fe.clockVote[p], g_fe.clockVote[q]);
        g_fe.mousePort = other(g_fe.mousePort);
        if (g_fe.waitPort >= 0) g_fe.waitPort = static_cast<int32_t>(other(static_cast<uint32_t>(g_fe.waitPort)));
    }
}
// The game's own way online (doc 130 section 10): while the other game isn't ready, its globe; then everyone in both with their VR,
// before each race's vote.
constexpr uint32_t kGlobeAfter = 30;    // (not for a wait nobody would notice)
constexpr uint32_t kHomesFrames = 240;
void GlobeStep() {
    static uint32_t s_waited = 0, s_last = 0;
    s_waited = s_last + 1 == g_fe.pageFrames ? s_waited + 1 : 0;
    s_last = g_fe.pageFrames;
    if (g_fe.screen == kScreenGlobe || s_waited < kGlobeAfter || PageChanging()) return;
    g_fe.screen = kScreenGlobe;
    g_fe.screenFrames = g_fe.allDone = 0;
    RT_LOGF("eight-view", "front end: linked games: the globe, waiting%c", 10);
}
void ToHomes() {
    g_fe.screen = kScreenHomes;
    g_fe.screenFrames = g_fe.allDone = 0;
    std::string all;
    for (uint32_t p = 0; p < g_linkCount[0] + g_linkCount[1]; ++p) all += " " + std::to_string(g_linkVr[p]);
    RT_LOGF("eight-view", "front end: linked games: the players, VR%s%c", all.c_str(), 10);
}
void HomesStep(bool waiting) {
    if (g_fe.screen != kScreenHomes) return;
    if (waiting || PageChanging()) {
        --g_fe.screenFrames; // (the page's time stands still)
    } else if (g_fe.screenFrames >= kHomesFrames) {
        TwistOrCourse();
    }
    if (g_fe.testStart > 0 && g_fe.screenFrames == 120 && g_fe.screen == kScreenHomes && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed(("fe-link-players-" + std::to_string(g_fe.visits)).c_str());
    }
}
// Whether the race may start: at once without a linked game. With one, first both games' people take their seats, and the pages
// they share come up; the race follows those.
bool LinkReady() {
    if (!RaceLinkAgrees() && g_linkFollowed) { // (the other game has gone: this one picks for itself)
        g_linkFollowed = g_linkBack = g_linkAnew = g_fe.startWanted = false;
        g_linkOffered = 0;
        NextRace();
        return false;
    }
    if (!RaceLinkAgrees() || g_linkSeats) {
        g_linkBack = false;
        return true;
    }
    if (RaceLinkTestBack()) LinkTakeBack();
    if (static uint32_t s_wait = 0; RaceLinkTestDrop() && g_linkOffered != 0 && ++s_wait == 60) CarryOnWithout(JoinedCount() - 1);
    if (static uint32_t s_visit = 0, s_waited = 0; g_fe.testStart > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) { // (a picture of each wait)
        if (s_visit != g_fe.visits) s_visit = g_fe.visits, s_waited = 0;
        if (++s_waited == 150) FrameCaptureNamed(("fe-link-wait-" + std::to_string(s_visit)).c_str());
    }
    if (g_linkBack && (g_linkOffered == 0 || RaceLinkTakenBack())) {
        g_linkOffered = 0, g_linkAnew = false;
        g_linkFollowed = g_linkBack = g_fe.startWanted = false;
        HopToJoin(Picker());
        return false;
    }
    if (g_linkOffered != 0 && g_linkOffered != JoinedCount() && !g_linkBack) { // (someone has left while this game waited)
        if (!std::exchange(g_linkAnew, true)) RaceLinkTakeBack();
        if (RaceLinkTakenBack()) g_linkOffered = 0, g_linkAnew = false;
    }
    GlobeStep();
    if (g_linkOffered == 0 && (JoinedCount() == 0 || JoinedCount() > kRaceLinkSeats || SuddenOn())) {
        static bool s_said = false;
        if (!s_said) RT_LOGF("eight-view", "front end: linked games: %u players here, it takes at most %u%c", JoinedCount(), kRaceLinkSeats, 10);
        s_said = true;
        return false;
    }
    CloseGaps();
    SeatCupPlayers();
    const race_link_night::Step night = LinkNightStep(true);
    if (g_linkOffered == 0) {
        if (night != race_link_night::Step::kGoOn) return false;
    } else if (night == race_link_night::Step::kTake && !g_linkBack) { // (the other game's night has moved on since)
        if (!std::exchange(g_linkAnew, true)) RaceLinkTakeBack();
        if (RaceLinkTakenBack()) g_linkOffered = 0, g_linkAnew = false;
        if (g_linkOffered == 0) return false;
    }
    RaceLinkOffer ours, theirs;
    ours.rules = {g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.course, CupTwist(), g_fe.races,
                  static_cast<uint32_t>(g_night.cup.number), static_cast<uint32_t>(g_night.cup.race), g_fe.courses, g_fe.twist, RaceLinkApart() && !g_linkCarried ? 1u : 0u};
    ours.players = std::min(JoinedCount(), kRaceLinkSeats);
    if (g_linkOffered == 0) g_linkOffered = ours.players;
    for (uint32_t p = 0; p < ours.players; ++p) {
        RaceLinkSeat& s = ours.seats[p];
        s.card = static_cast<uint8_t>(LinkCard(p)), s.slot = static_cast<uint8_t>(g_fe.slot[p]), s.drift = static_cast<uint8_t>(g_fe.drift[p]);
        s.team = static_cast<uint8_t>(g_fe.mode != 0 ? g_fe.team[p] % 2 : p % 2); // (none picked here: every other one)
        std::snprintf(s.name.data(), s.name.size(), "%s", g_tags[p].name.c_str());
        s.id = g_cup.id[p];
        s.vr = vr::VrOf(p, Battle());
    }
    if (!RaceLinkAgree(ours, theirs)) return false;
    g_linkFollowed = g_linkBack = g_linkAnew = false; // (too late: the other game had started)
    g_linkOffered = 0;
    if (ours.players != JoinedCount()) { // (and someone it still counts has left: off again, and they meet anew)
        RaceLinkLeavePages();
        RaceLinkBackOnPage();
        g_linkFollowed = true;
        return false;
    }
    const uint32_t side = RaceLinkSide();
    g_linkCount[side] = ours.players, g_linkCount[1 - side] = theirs.players;
    const uint32_t from = LinkFirst(side), total = ours.players + theirs.players;
    LinkTrade(true);
    for (uint32_t p = 0; p < ours.players; ++p) {
        g_fe.card[p + from] = ours.seats[p].card;
        g_fe.team[p + from] = ours.seats[p].team;
        g_linkVr[p + from] = ours.seats[p].vr;
    }
    for (uint32_t p = 0; p < theirs.players; ++p) {
        const uint32_t other = p + LinkFirst(1 - side);
        const RaceLinkSeat& s = theirs.seats[p];
        g_fe.card[other] = s.card % kMiiCard, g_fe.slot[other] = s.slot % 12, g_fe.drift[other] = s.drift % 2, g_fe.team[other] = s.team % 2;
        g_mii[other] = {};
        g_tags[other] = {};
        g_tags[other].name = s.name.data();
        g_linkVr[other] = s.vr;
    }
    const RaceLinkRules& rules = side == 0 ? ours.rules : theirs.rules;
    g_fe.mode = rules.mode % 4, g_fe.cls = rules.cls % 4;
    CpuPick() = rules.cpu % 4, ItemPick() = rules.items % 4; // (this mode's own, so after it)
    g_fe.course = rules.course, g_fe.races = rules.races;
    g_fe.joined = (1u << total) - 1u;
    g_fe.tvs = 1;
    LinkTeams();
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    g_linkSeats = true;
    LinkPeople(theirs);
    LinkCup(ours.rules, theirs.rules);
    RaceLinkSeatsHere(0xFFFu & ~(((1u << theirs.players) - 1u) << LinkFirst(1 - side)));
    std::string names;
    for (uint32_t p = 0; p < total; ++p) names += (p != 0 ? ", " : " ") + g_tags[p].name;
    RT_LOGF("eight-view", "front end: linked games: names:%s%c", names.c_str(), 10);
    RT_LOGF("eight-view", "front end: linked games: players %u-%u are here; game 1's rules: mode %u, class %u, CPUs %u, items %u, courses %u, twist %u%c",
            from + 1, from + ours.players, g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), CoursesRule(), CupTwist(), 10);
    g_fe.startWanted = g_linkCourse = false;
    g_linkVotes = {};
    LeadUpdate();
    ReloadExtraKarts(); // (the seats traded with the page up)
    ToHomes();
    return false;
}
// Back on our page (after the race's results were taken).
void LinkSeatsBack() {
    if (!g_linkSeats) return;
    g_linkSeats = false;
    g_linkCourse = false;
    RaceLinkBackOnPage();
    RaceLinkSeatsHere(0xFFF);
    LinkTrade(false);
    const uint32_t own = LinkOwn();
    for (uint32_t p = own; p < PAD_MAX_CONTROLLERS; ++p) {
        g_tags[p] = {};
        g_cup.id[p] = 0;
    }
    g_fe.joined = (1u << own) - 1u;
    g_fe.players = own;
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    std::string names;
    for (uint32_t p = 0; p < own; ++p) names += (p != 0 ? ", " : " ") + g_tags[p].name;
    RT_LOGF("eight-view", "front end: linked games: back, our own %u:%s%c", own, names.c_str(), 10);
}
// ---- The shared pages -------------------------------------------------------------------------------------------------------
void LinkDrawn(uint32_t kind) {
    if (!g_linkSeats || LinkFollows()) return;
    g_linkVotes.draw = static_cast<uint8_t>(kind);
    g_linkVotes.drawn = static_cast<int8_t>(g_fe.drawn);
    g_linkVotes.course = static_cast<uint8_t>(g_fe.course);
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        g_linkVotes.all[p] = static_cast<int8_t>(g_fe.vote[p]);
        g_linkVotes.order[p] = static_cast<uint8_t>(std::min(g_fe.voteOrder[p], 255u));
        g_linkVotes.clocks[p] = g_fe.clockVote[p] ? 1 : 0;
    }
    RaceLinkTell(g_linkVotes, g_linkEnd); // (at once: without a vote our page is gone before LinkTable's next turn)
}
bool LinkCourseWait() {
    RaceLinkVotes theirs;
    g_linkCourse = !RaceLinkTheirVotes(theirs) || theirs.draw != 2;
    if (!g_linkCourse) g_fe.course = theirs.course;
    return g_linkCourse;
}
// Off the shared pages before the race: everyone here has their own seat again. The votes cast here come back with the page.
void LinkPagesEnd() {
    RaceLinkLeavePages();
    const bool courses = g_fe.screen == kScreenCourses;
    LinkSeatsBack();
    g_fe.startWanted = g_fe.roulette = g_fe.decided = g_fe.oneCourse = false;
    g_fe.decideIn = g_fe.hopIn = 0;
    g_fe.drawn = -1;
    for (uint32_t p = LinkOwn(); p < PAD_MAX_CONTROLLERS; ++p) g_fe.vote[p] = -1, g_fe.voteOrder[p] = 0;
    for (uint32_t p = 0; p < LinkOwn(); ++p) {
        if (g_fe.clockVote[p]) g_fe.vote[p] = -1, g_fe.voteOrder[p] = 0, g_fe.clockVote[p] = false;
    }
    g_hop.votes = courses, g_hop.battle = Battle(), g_hop.stayed = g_fe.joined;
    g_hop.vote = g_fe.vote, g_hop.order = g_fe.voteOrder, g_hop.count = g_fe.votes;
    LeadUpdate();
    ReloadExtraKarts();
}
void LinkPagesLeave() { // (this game's leader went back, or someone here has gone)
    LinkPagesEnd();
    RT_LOGF("eight-view", "front end: linked games: this game leaves the shared pages%c", 10);
}
// The other game's people on Courses, as it says; and game 1's draw in game 2.
void LinkTheirVotes(const RaceLinkVotes& theirs) {
    const uint32_t from = LinkFirst(1 - RaceLinkSide());
    if (LinkFollows() && theirs.draw == 1) {
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) { // (everyone's, ours too: one taken back just now was too late)
            if ((g_fe.joined >> p & 1u) == 0) continue;
            g_fe.vote[p] = static_cast<int32_t>(static_cast<uint32_t>(std::max<int>(theirs.all[p], 0)) % Picks());
            g_fe.voteOrder[p] = theirs.order[p];
            g_fe.clockVote[p] = theirs.clocks[p] != 0;
        }
        return DrawWhenAllIn(std::clamp<int32_t>(theirs.drawn, 0, PAD_MAX_CONTROLLERS - 1));
    }
    bool voted = false;
    for (uint32_t k = 0; k < LinkTheirs(); ++k) {
        const uint32_t p = from + k;
        g_fe.cursor[p] = theirs.cursor[k] % Picks();
        const int32_t vote = theirs.vote[k] < 0 ? -1 : static_cast<int32_t>(static_cast<uint32_t>(theirs.vote[k]) % Picks());
        if (vote == g_fe.vote[p]) continue;
        g_fe.vote[p] = vote;
        g_fe.voteOrder[p] = vote < 0 ? 0 : ++g_fe.votes;
        g_fe.clockVote[p] = theirs.clock[k] != 0;
        voted = voted || vote >= 0;
        Sfx(vote < 0 ? kSndBack : kSndVote, p);
        RT_LOGF("eight-view", "front end: linked games: the other game's P%u %s%c", p + 1, vote < 0 ? "takes the vote back" : "votes", 10);
    }
    if (voted) DrawWhenAllIn();
}
// Test-Link: this game's people vote one by one, the third (or last) takes it back once and votes again.
void LinkTestVotes() {
    if (g_fe.testStart == 0 || g_fe.screen != kScreenCourses || g_fe.roulette || PageChanging()) return;
    const uint32_t f = g_fe.screenFrames, from = LinkFirst(RaceLinkSide()), third = std::min(LinkOwn() - 1, 2u);
    if (f == 195 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(("fe-link-courses-" + std::to_string(g_fe.visits)).c_str());
    if (f == 175 && RaceLinkTestLeave()) { // (votes are in, here and there: the leader takes theirs back, then B again)
        CoursesStep(from, PAD_BUTTON_B);
        g_fe.tookBack[from] = 0;
        return CoursesStep(from, PAD_BUTTON_B);
    }
    if (static bool s_dropped = false; f == 150 && RaceLinkTestDrop() && !std::exchange(s_dropped, true)) return CarryOnWithout(from + LinkOwn() - 1);
    for (uint32_t k = 0; k < LinkOwn(); ++k) {
        const uint32_t p = from + k, at = 90 + k * 25;
        if (f == 60) g_fe.cursor[p] = TestPile(p) < Picks() ? TestPile(p) : (p * 11 + 5) % Picks();
        if ((f >= at && f % 5 == 0 && g_fe.vote[p] < 0 && (k != third || f < 160 || f > 260))) CoursesStep(p, PAD_BUTTON_A);
        else if (k == third && f == 161) CoursesStep(p, PAD_BUTTON_B);
    }
}
// ---- Game 1's leader ended the cup or the night on its pages: game 2 does the same, as soon as it is on a page --------------
void LinkEnded(bool night) {
    if (!RaceLinkAgrees() || LinkFollows()) return;
    ++g_linkEnd.count;
    g_linkEnd.night = night ? 1 : 0;
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) g_linkEnd.here[p] = (g_fe.joined >> p & 1u) != 0 ? g_cup.id[p] : 0u;
}
void LinkEndStep() {
    if (!RaceLinkAgrees() || !LinkFollows() || g_linkSeats || PageChanging()) return;
    const RaceLinkEnd end = RaceLinkTheirEnd();
    if (g_linkEndsFrom != RaceLinkTheirSession()) g_linkEndsFrom = RaceLinkTheirSession(), g_linkEndsSeen = 0;
    if (RaceLinkApart()) g_linkEndsSeen = end.count; // (raced alone since: another cup)
    if (end.count == g_linkEndsSeen) return;
    const bool cup = g_night.UnderWay(), night = !cup && end.night != 0 && g_night.CanEndNight();
    if (!cup || end.night == 0) g_linkEndsSeen = end.count; // (a cup under way ends before its night: once more after its ceremony)
    if (!cup && !night) return;
    std::vector<uint32_t> here; // (as game 1 counts: its own people still in, and ours of the last race)
    for (const auto& [there, id] : g_linkPeople) {
        if (std::find(end.here.begin(), end.here.end(), there) != end.here.end()) here.push_back(id);
    }
    std::copy_if(g_linkOwn.begin(), g_linkOwn.end(), std::back_inserter(here), [](uint32_t id) { return id != 0; });
    RT_LOGF("eight-view", "front end: linked games: game 1 ended the %s%c", cup ? "cup" : "night", 10);
    if (g_fe.startWanted || g_linkFollowed) RaceLinkWithdraw();
    g_fe.startWanted = g_linkFollowed = g_linkBack = false;
    g_fe.allDone = 0;
    EndEarly(!cup, true, &here);
}
void LinkTable() {
    if (!RaceLinkAgrees() && !g_linkSeats) return;
    LinkEndStep();
    if (RaceLinkAgrees() && !g_linkSeats && !g_fe.startWanted) LinkNightStep(false);
    if (g_fe.screen == kScreenStandings && g_fe.screenFrames == 90 && RaceLinkTestEarly()) CupPageDone();
    if (g_linkSeats && RaceLinkPagesOff()) { // (then LinkReady: meet again, or on alone)
        RT_LOGF("eight-view", "front end: linked games: the other game left the shared pages%c", 10);
        LinkPagesEnd();
        g_fe.startWanted = g_linkFollowed = true;
    }
    if (g_linkSeats) {
        if (g_linkCourse && !LinkCourseWait()) g_fe.startWanted = true;
        LinkTestVotes();
        const bool courses = g_fe.screen == kScreenCourses;
        for (uint32_t k = 0; k < LinkOwn(); ++k) {
            const uint32_t p = LinkFirst(RaceLinkSide()) + k;
            g_linkVotes.cursor[k] = static_cast<uint8_t>(g_fe.cursor[p]);
            g_linkVotes.vote[k] = static_cast<int8_t>(courses ? g_fe.vote[p] : -1);
            g_linkVotes.clock[k] = g_fe.clockVote[p] ? 1 : 0;
        }
        if (RaceLinkVotes theirs; courses && !g_fe.roulette && RaceLinkTheirVotes(theirs)) LinkTheirVotes(theirs);
    }
    RaceLinkTell(g_linkVotes, g_linkEnd);
}
