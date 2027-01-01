// Part of eight_view_menu.cpp, included from menu_front_end.part.h; inside its unnamed namespace.
// Two linked games, each with its own six players in its menus (doc 130 section 8, MKW_ROLLBACK_LINK agree=1). As a race is
// about to start the games trade their six players and their rules (race_link_plan.h). Game 1's players race from seats 1-6 and
// game 2's from 7-12, in both games; game 2's people take their controllers along (SwapSeats). The rules are game 1's, and
// they stay for the cup. Back on our page everyone here has their own seat again and the others are gone; both games keep the
// night's table with all twelve in it. Game 1's leader guides the night: the rules, the course, and ending a cup or the night
// are theirs (LinkFollows: this is game 2). Each game's pages go at their own pace and meet here before every race; while one
// waits, its leader's B takes it back to Join.
bool g_linkSeats = false; // the seats are traded: all 12 in
std::array<uint32_t, kRaceLinkSeats> g_linkIds{}; // the other game's people in our night, between two races
std::vector<std::pair<uint32_t, uint32_t>> g_linkPeople; // who they are there, and here
bool LinkSeated() { return g_linkSeats; }
bool LinkFollows() { return RaceLinkAgrees() && RaceLinkSide() == 1; }
bool g_linkFollowed = false; // game 2 is ready and leaves the course to game 1 (NextRace)
bool g_linkBack = false; // the leader wants back to Join: as soon as the other game knows
bool LinkWaiting() { return g_fe.startWanted && RaceLinkAgrees() && !g_linkSeats; }
void LinkTakeBack() {
    if (g_linkBack) return;
    g_linkBack = true;
    if (JoinedCount() == kRaceLinkSeats) RaceLinkTakeBack();
}
// The band's line (front_end_page.cpp): why nothing happens.
std::string LinkSays() {
    if (g_linkRules > 0) return "Game 1 sets the rules.";
    if (RaceLinkLeftNotice()) return "The other game has left.";
    if (!LinkWaiting() || g_linkBack) return {};
    if (RaceLinkRefused()) return "The other game has another version or other mods.";
    return JoinedCount() != kRaceLinkSeats ? "It takes six players here." : "Waiting for the other game.";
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
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        const uint32_t port = p + (1 - RaceLinkSide()) * kRaceLinkSeats, there = theirs.seats[p].id;
        const auto known = std::find_if(g_linkPeople.begin(), g_linkPeople.end(), [&](const auto& x) { return x.first == there; });
        g_cup.id[port] = known != g_linkPeople.end() ? known->second : 0;
    }
    SeatCupPlayers();
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        const uint32_t id = g_cup.id[p + (1 - RaceLinkSide()) * kRaceLinkSeats], there = theirs.seats[p].id;
        if (std::none_of(g_linkPeople.begin(), g_linkPeople.end(), [&](const auto& x) { return x.first == there; })) g_linkPeople.emplace_back(there, id);
        for (cup_score::Player& x : g_night.players) {
            if (x.id == id) x.elsewhere = theirs.seats[p].name.data();
        }
        g_linkIds[p] = id;
    }
}
bool LinkedSeatElsewhere(uint32_t port) { return g_linkSeats && (port / kRaceLinkSeats != RaceLinkSide()); }

// A Mii stays at home (its face and body would have to be sent too): the weight class's stand-in races, in both games.
uint32_t LinkCard(uint32_t port) {
    static constexpr uint32_t kStandIn[3] = {0, 8, 16}; // (kCards: Baby Mario, Mario, Wario)
    return OnMiiCard(port) ? kStandIn[PortWeight(port) % 3] : g_fe.card[port];
}
// Six a team in both games: the picks, but for the last ones of a team with more.
void LinkTeams() {
    for (uint32_t p = PAD_MAX_CONTROLLERS; p-- > 0;) {
        uint32_t blue = 0;
        for (uint32_t i = 0; i < PAD_MAX_CONTROLLERS; ++i) blue += g_fe.team[i] % 2;
        if (blue == PAD_MAX_CONTROLLERS / 2) return;
        if ((g_fe.team[p] % 2 == 1) == (blue > PAD_MAX_CONTROLLERS / 2)) g_fe.team[p] = 1 - g_fe.team[p] % 2;
    }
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
    g_cup.twist = rules.twist;
    g_cup.twistCup = g_night.cup.number, g_cup.twistRule = g_fe.twist, g_cup.shown = true;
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
// Whether the race may start: at once without a linked game, else with both games' players on their seats.
bool LinkReady() {
    if (!RaceLinkAgrees() && g_linkFollowed) { // (the other game has gone: this one picks for itself)
        g_linkFollowed = g_linkBack = g_fe.startWanted = false;
        NextRace();
        return false;
    }
    if (!RaceLinkAgrees() || g_linkSeats) {
        g_linkBack = false;
        return true;
    }
    if (RaceLinkTestBack()) LinkTakeBack();
    if (static uint32_t s_visit = 0, s_waited = 0; g_fe.testStart > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) { // (a picture of each wait)
        if (s_visit != g_fe.visits) s_visit = g_fe.visits, s_waited = 0;
        if (++s_waited == 60) FrameCaptureNamed(("fe-link-wait-" + std::to_string(s_visit)).c_str());
    }
    if (g_linkBack && (JoinedCount() != kRaceLinkSeats || RaceLinkTakenBack())) {
        g_linkFollowed = g_linkBack = g_fe.startWanted = false;
        HopToJoin(Picker());
        return false;
    }
    if (JoinedCount() != kRaceLinkSeats || SuddenOn()) {
        static bool s_said = false;
        if (!s_said) RT_LOGF("eight-view", "front end: linked games: %u players here, it takes %u%c", JoinedCount(), kRaceLinkSeats, 10);
        s_said = true;
        return false;
    }
    CloseGaps();
    SeatCupPlayers();
    RaceLinkOffer ours, theirs;
    ours.rules = {g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.course, CupTwist(), g_fe.races,
                  static_cast<uint32_t>(g_night.cup.number), static_cast<uint32_t>(g_night.cup.race), RaceLinkApart() ? 1u : 0u};
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        RaceLinkSeat& s = ours.seats[p];
        s.card = static_cast<uint8_t>(LinkCard(p)), s.slot = static_cast<uint8_t>(g_fe.slot[p]), s.drift = static_cast<uint8_t>(g_fe.drift[p]);
        s.team = static_cast<uint8_t>(g_fe.mode != 0 ? g_fe.team[p] % 2 : p % 2); // (none picked here: every other one)
        std::snprintf(s.name.data(), s.name.size(), "%s", g_tags[p].name.c_str());
        s.id = g_cup.id[p];
    }
    if (!RaceLinkAgree(ours, theirs)) return false;
    g_linkFollowed = g_linkBack = false; // (too late: the other game had started)
    const uint32_t side = RaceLinkSide();
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        if (side == 1) SwapSeats(p, p + kRaceLinkSeats);
        const uint32_t own = p + side * kRaceLinkSeats, other = p + (1 - side) * kRaceLinkSeats;
        g_fe.card[own] = ours.seats[p].card;
        g_fe.team[own] = ours.seats[p].team;
        const RaceLinkSeat& s = theirs.seats[p];
        g_fe.card[other] = s.card % kMiiCard, g_fe.slot[other] = s.slot % 12, g_fe.drift[other] = s.drift % 2, g_fe.team[other] = s.team % 2;
        g_mii[other] = {};
        g_tags[other] = {};
        g_tags[other].name = s.name.data();
    }
    const RaceLinkRules& rules = side == 0 ? ours.rules : theirs.rules;
    g_fe.mode = rules.mode % 4, g_fe.cls = rules.cls % 4;
    CpuPick() = rules.cpu % 4, ItemPick() = rules.items % 4; // (this mode's own, so after it)
    g_fe.course = rules.course, g_fe.races = rules.races;
    g_fe.joined = (1u << PAD_MAX_CONTROLLERS) - 1u;
    g_fe.tvs = 1;
    LinkTeams();
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    g_linkSeats = true;
    LinkPeople(theirs);
    LinkCup(ours.rules, theirs.rules);
    RaceLinkSeatsHere(0x3Fu << (side * kRaceLinkSeats));
    std::string names;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) names += (p != 0 ? ", " : " ") + g_tags[p].name;
    RT_LOGF("eight-view", "front end: linked games: names:%s%c", names.c_str(), 10);
    RT_LOGF("eight-view", "front end: linked games: players %u-%u are here; game 1's rules: mode %u, class %u, CPUs %u, items %u, course 0x%02X, twist %u%c",
            side * kRaceLinkSeats + 1, (side + 1) * kRaceLinkSeats, g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.course, CupTwist(), 10);
    return true;
}
// Back on our page (after the race's results were taken).
void LinkSeatsBack() {
    if (!g_linkSeats) return;
    g_linkSeats = false;
    RaceLinkBackOnPage();
    RaceLinkSeatsHere(0xFFF);
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        if (RaceLinkSide() == 1) SwapSeats(p, p + kRaceLinkSeats);
        g_tags[p + kRaceLinkSeats] = {};
        g_cup.id[p + kRaceLinkSeats] = 0;
    }
    g_fe.joined = (1u << kRaceLinkSeats) - 1u;
    g_fe.players = kRaceLinkSeats;
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    std::string names;
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) names += (p != 0 ? ", " : " ") + g_tags[p].name;
    RT_LOGF("eight-view", "front end: linked games: back, our own six:%s%c", names.c_str(), 10);
}
