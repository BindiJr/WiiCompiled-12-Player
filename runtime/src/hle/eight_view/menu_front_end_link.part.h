// Part of eight_view_menu.cpp, included from menu_front_end.part.h; inside its unnamed namespace.
// Two linked games, each with its own six players in its menus (doc 130 section 8, MKW_ROLLBACK_LINK agree=1). As a race is
// about to start the games trade their six players and their rules (race_link_plan.h). Game 1's players race from seats 1-6 and
// game 2's from 7-12, in both games; game 2's people take their controllers along (SwapSeats). The rules are game 1's, and
// they stay for the cup. Back on our page everyone here has their own seat again and the others are gone.
bool g_linkSeats = false; // the seats are traded: all 12 in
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
// Whether the race may start: at once without a linked game, else with both games' players on their seats.
bool LinkReady() {
    if (!RaceLinkAgrees() || g_linkSeats) return true;
    if (JoinedCount() != kRaceLinkSeats || SuddenOn()) {
        static bool s_said = false;
        if (!s_said) RT_LOGF("eight-view", "front end: linked games: %u players here, it takes %u%c", JoinedCount(), kRaceLinkSeats, 10);
        s_said = true;
        return false;
    }
    CloseGaps();
    RaceLinkOffer ours, theirs;
    ours.rules = {g_fe.mode, g_fe.cls, CpuPick(), ItemPick(), g_fe.course, CupTwist(), g_fe.races, g_fe.seriesRaces};
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        RaceLinkSeat& s = ours.seats[p];
        s.card = static_cast<uint8_t>(LinkCard(p)), s.slot = static_cast<uint8_t>(g_fe.slot[p]), s.drift = static_cast<uint8_t>(g_fe.drift[p]);
        s.team = static_cast<uint8_t>(g_fe.mode != 0 ? g_fe.team[p] % 2 : p % 2); // (none picked here: every other one)
        std::snprintf(s.name.data(), s.name.size(), "%s", g_tags[p].name.c_str());
    }
    if (!RaceLinkAgree(ours, theirs)) return false;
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
    g_fe.course = rules.course, g_fe.races = rules.races, g_fe.seriesRaces = rules.seriesRaces;
    g_cup.twist = rules.twist;
    g_fe.joined = (1u << PAD_MAX_CONTROLLERS) - 1u;
    g_fe.tvs = 1;
    LinkTeams();
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    g_linkSeats = true;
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
    RaceLinkSeatsHere(0xFFF);
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) {
        if (RaceLinkSide() == 1) SwapSeats(p, p + kRaceLinkSeats);
        g_tags[p + kRaceLinkSeats] = {};
        g_cup.id[p + kRaceLinkSeats] = 0;
    }
    g_fe.joined = (1u << kRaceLinkSeats) - 1u;
    g_fe.teamsFor = g_fe.tvsFor = g_fe.joined;
    std::string names;
    for (uint32_t p = 0; p < kRaceLinkSeats; ++p) names += (p != 0 ? ", " : " ") + g_tags[p].name;
    RT_LOGF("eight-view", "front end: linked games: back, our own six:%s%c", names.c_str(), 10);
}
