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
void AddressReached(const std::string& names);
// The band's line (front_end_page.cpp): why nothing happens.
std::string LinkSays() {
    if (g_linkRules > 0) return "Game 1 sets the rules.";
    if (RaceLinkLeftNotice()) return "The other game has left.";
    if (RaceLinkHereNotice() && !LinkWaiting() && !g_linkSeats && g_fe.screen != kScreenLobby) return "The other game is here."; // (Join: LinkHint)
    if (g_linkSeats && g_linkCourse) return "Waiting for the other game.";
    if (!LinkWaiting() || g_linkBack) return {};
    if (RaceLinkOtherFiles()) return "The other game has other course files.";
    if (RaceLinkRefused()) return "The other game has another version or other mods.";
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
    if (static uint32_t s_session = 0; s_session != RaceLinkTheirSession()) {
        s_session = RaceLinkTheirSession();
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
        }
    }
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
    RaceLinkOffer ours, theirs;
    ours.rules = {g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.course, CupTwist(), g_fe.races,
                  static_cast<uint32_t>(g_night.cup.number), static_cast<uint32_t>(g_night.cup.race), g_fe.courses, g_fe.twist, RaceLinkApart() ? 1u : 0u};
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
uint32_t g_linkEndsSeen = 0, g_linkEndsFrom = 0; // (of which start of that game)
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
