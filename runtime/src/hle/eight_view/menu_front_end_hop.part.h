// Part of our front end (menu_front_end.part.h includes it): hop in, hop out (doc 119, the user, Dec 25, 2026). Between two
// races of a cup, the leader's B (menu_front_end_lead.part.h) on the standings, or on Courses after a race, goes to Join with everyone still in: people
// leave and join there, and Go asks only what the new group needs. The new people pick a character and vehicle, a TV and a
// team; whoever stayed is shown as done (their own B still changes a pick). Nobody new: Characters & Vehicles all the same, as
// the game's own menus always pass it, everyone done, for a few seconds: B changes a pick, and if nobody does it moves on.
// The cup, its points and the votes already cast stay; a leaver's vote goes with them.
// (Join after a Quit, or by B from Cup is over, asks everyone again, as before: people change characters there.)

constexpr uint32_t kHopJoinQuiet = 60; // frames on Join before B leaves (whoever pressed B once too often stays in)
constexpr uint32_t kHopLook = 360;     // frames Characters & Vehicles stays up with nobody new, for a B
constexpr uint32_t kGuestBack = 600;   // frames a guest who left has to press A again and keep their points
struct Hop {
    bool on = false;     // Join, and the picks after it, came from between two races
    bool pass = false;   // Go on Join: Characters & Vehicles comes next, also with nobody new
    bool look = false;   // that page is up, nobody new and nobody's B yet
    uint32_t stayed = 0; // who was in then and still is
    uint32_t at = 0;     // the page frame Join came up
    uint32_t mode = 0, tvs = 0;
    bool votes = false, battle = false; // the votes to put back on Courses, and on which of its pages they were cast
    std::array<int32_t, PAD_MAX_CONTROLLERS> vote{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> order{};
    uint32_t count = 0;
};
Hop g_hop;
struct GuestLeft {
    std::string pad;
    uint32_t id = 0, at = 0, visit = 0;
};
std::vector<GuestLeft> g_guestsLeft;

bool HopOn() { return g_hop.on; }
// How long everyone has to be done before the page goes on (g_fe.allDone).
uint32_t DoneFrames() { return g_fe.screen == kScreenChars && g_hop.on && g_hop.look ? kHopLook : 40u; }
// Someone done on Characters & Vehicles presses: B back to change it (then it is a page like any other); player 1's A goes on.
void HopLookPress(uint32_t port, bool b) {
    if (!g_hop.look || (!b && port != Picker())) return;
    g_hop.look = false;
    if (!b) g_fe.allDone = std::min(g_fe.allDone, 39u);
    RT_LOGF("eight-view", "front end: player %u's %s: %s%c", port + 1, b ? "B" : "A", b ? "another pick" : "on", 10);
}
void HopToJoin(uint32_t port) {
    g_hop.on = true;
    g_hop.stayed = g_fe.joined;
    g_hop.at = g_fe.pageFrames;
    g_hop.mode = g_fe.mode;
    g_hop.tvs = g_fe.tvs;
    g_hop.votes = g_fe.screen == kScreenCourses;
    g_hop.battle = Battle();
    g_hop.vote = g_fe.vote;
    g_hop.order = g_fe.voteOrder;
    g_hop.count = g_fe.votes;
    RT_LOGF("eight-view", "front end: player %u's B on page %u: Join between races (cup %d, %d of %d done, %u in)%c", port + 1, g_fe.screen,
            g_night.cup.number, g_night.cup.race, g_night.cup.length, JoinedCount(), 10);
    Sfx(kSndBack, port);
    g_fe.screen = kScreenLobby;
    g_fe.rulesOpen = false;
    g_fe.allDone = 0;
    g_fe.hold = kPageChangeHold; // (at once: another player's B this frame would have them leave)
    if (Picker() < PAD_MAX_CONTROLLERS) PointerPlace(Picker(), front_end::kPointGo);
}
// Join by another way (Quit, B on Cup is over, a new night): Go asks everyone again.
void HopArrive() {
    g_hop.on = g_hop.votes = false;
    g_hop.stayed = g_fe.joined;
    g_hop.mode = g_fe.mode;
    g_hop.tvs = g_fe.tvs;
}
void HopRaceDone() { g_hop.votes = false; } // (never put back: the Courses rule was changed on Join)
bool HopJoinQuiet() { return g_hop.on && g_fe.pageFrames - g_hop.at < kHopJoinQuiet; }

// Someone has gone (`was`: who was in with them): the others' teams and TVs stay as they were, unless a TV has nobody now.
void SplitsAfterLeaving(uint32_t was) {
    if (g_fe.teamsFor == was) g_fe.teamsFor = g_fe.joined;
    if (g_fe.tvsFor != was) return;
    uint32_t before = 0, now = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        before |= (was >> p & 1u) << g_fe.tvOf[p] % 2;
        now |= (g_fe.joined >> p & 1u) << g_fe.tvOf[p] % 2;
    }
    g_fe.tvsFor = now == before ? g_fe.joined : 0u;
}
void HopCarriedOn(uint32_t seat) { // (gone by Carry on without them)
    g_hop.stayed &= ~(1u << seat);
    if (RaceLinkAgrees()) g_hop.votes = false; // (two linked games: everyone after them moves up a seat, so all vote again)
}
// Join's leave and join (LobbyPress), `was` in before it.
void HopLeft(uint32_t port, uint32_t was) {
    if (g_tags[port].name.empty() && g_cup.id[port] != 0) g_guestsLeft.push_back({PadKey(port), g_cup.id[port], g_fe.pageFrames, g_fe.visits});
    g_hop.stayed &= ~(1u << port);
    if (!g_hop.on) return;
    g_cup.resumed = true; // (other racers in the slots: the game's totals are written again)
    SplitsAfterLeaving(was);
}
void HopJoined(uint32_t port, uint32_t was) {
    // A guest who left by mistake: the same controller within ten seconds is them (after that, or on another, someone new).
    const std::string pad = g_guestsLeft.empty() ? std::string() : PadKey(port);
    for (auto g = g_guestsLeft.rbegin(); g != g_guestsLeft.rend(); ++g) {
        if (g->visit != g_fe.visits || g->pad != pad || g_fe.pageFrames - g->at > kGuestBack || !g_tags[port].name.empty()) continue;
        g_cup.id[port] = g->id;
        RT_LOGF("eight-view", "front end: player %u is the guest who just left (id %u)%c", port + 1, g->id, 10);
        g_guestsLeft.erase(std::next(g).base());
        break;
    }
    if (!g_hop.on) return;
    g_cup.resumed = true;
    // The side with fewer people, theirs to change on its page; the others keep theirs.
    const auto fewer = [&](std::array<uint32_t, PAD_MAX_CONTROLLERS>& side, uint32_t& madeFor) {
        if (madeFor != was) return;
        uint32_t on[2] = {};
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) on[side[p] % 2] += was >> p & 1u;
        side[port] = on[1] < on[0] ? 1u : 0u;
        madeFor = g_fe.joined;
    };
    fewer(g_fe.team, g_fe.teamsFor);
    fewer(g_fe.tvOf, g_fe.tvsFor);
}
// Go, and each page of picks done (`from`: 0 Go, 1 Screens, 2 Characters & Vehicles, 3 Teams): the next page the new group
// needs, else the race.
void HopNext(uint32_t from) {
    g_hop.look = false;
    if (JoinedCount() < FewestHere()) return ToJoinAgain();
    const uint32_t stayed = g_hop.stayed & g_fe.joined, fresh = g_fe.joined & ~stayed;
    if (from < 1 && TvsPageShown()) {
        const bool all = g_fe.tvs != g_hop.tvs || g_fe.tvsFor != g_fe.joined;
        if (all || fresh != 0) {
            ToTvs();
            if (!all) g_fe.ready = stayed;
            return;
        }
    }
    if (from < 2 && (fresh != 0 || g_hop.pass)) {
        g_hop.pass = false;
        ToCharacters();
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if ((stayed >> p & 1u) != 0) g_fe.stage[p] = kStageDone;
        }
        g_hop.look = fresh == 0;
        if (fresh == 0) {
            RT_LOGF("eight-view", "front end: nobody new: %u keep their picks unless they press B%c", static_cast<uint32_t>(std::popcount(stayed)), 10);
            return;
        }
        g_fe.mousePort = static_cast<uint32_t>(std::countr_zero(fresh));
        RT_LOGF("eight-view", "front end: %u new to pick, %u are done%c", static_cast<uint32_t>(std::popcount(fresh)), static_cast<uint32_t>(std::popcount(stayed)), 10);
        return;
    }
    if (from < 3 && TeamsMode()) {
        const bool all = g_hop.mode == 0 || g_fe.teamsFor != g_fe.joined;
        if (all || fresh != 0) {
            ToTeams();
            if (!all) g_fe.ready = stayed;
            return;
        }
    }
    g_hop.on = false;
    RT_LOGF("eight-view", "front end: the cup goes on with %u (%u new)%c", JoinedCount(), static_cast<uint32_t>(std::popcount(fresh)), 10);
    NextRace();
}
void HopGo() { // (Go on Join)
    g_hop.pass = true;
    HopNext(0);
}
// Courses comes up: the votes of whoever stayed are back in (all of them: the light runs).
void HopVotesBack() {
    if (!g_hop.votes) return;
    g_hop.votes = false;
    if (g_hop.battle != Battle()) return;
    std::string log;
    const uint32_t from = LinkSeated() ? LinkFirst(RaceLinkSide()) : 0; // (game 2's people, on the shared page)
    for (uint32_t h = 0; h + from < PAD_MAX_CONTROLLERS; ++h) {
        const uint32_t p = h + from;
        if ((g_hop.stayed & 1u << h) == 0 || (g_fe.joined >> p & 1u) == 0 || g_hop.vote[h] < 0) continue;
        g_fe.vote[p] = g_hop.vote[h];
        g_fe.voteOrder[p] = g_hop.order[h];
        log += " P" + std::to_string(p + 1);
    }
    g_fe.votes = g_hop.count;
    if (log.empty()) return;
    RT_LOGF("eight-view", "front end: votes kept:%s%c", log.c_str(), 10);
    DrawWhenAllIn();
}

// Test switch MKW_TEST_LEAVE=hop,<visit>:<steps>,... (with the sets test): what happens on that visit of our page, a step every
// half second: S the leader's B on the standings (s the last player's, which must do nothing); C and c the same on Courses; E player 1 on
// Join's End button, N on Cup is over's End the night, 0-2 the answer (0 B; 1, 2 down that often, then A); V players 2 and 3 vote; D player 2 takes theirs back
// and presses B again at once (it must not count); -N player N leaves, + someone joins, Kn the leader takes player n out (DropTestPads), R player 2 leaves and comes back; P a
// picture. Then Go and the votes, by the sets test.
void AskPress(uint32_t port, uint16_t now); // menu_front_end_early.part.h
struct HopScript {
    uint32_t visit = 0;
    std::string steps;
    size_t at = 0;
};
// K: the leader's pointer on that player's box (a picture), then A: they go.
uint32_t g_dropTest = 0, g_dropWho = 31; // (frames left; the player)
constexpr uint32_t kDropTest = 150;
void DropTestPads(PADStatus* statuses) {
    if (g_dropTest == 0) return;
    const uint32_t f = kDropTest - g_dropTest--, lead = Picker();
    if (lead >= PAD_MAX_CONTROLLERS) return;
    const bool in = (g_fe.joined >> g_dropWho & 1u) != 0;
    if (f == 0) {
        const front_end::PointerRect r = front_end::JoinBox(g_dropWho);
        PointerTo(lead, r.x + r.w - 60, r.y + r.h / 2);
    }
    statuses[lead].err = PAD_ERR_NONE;
    if (f >= 100 && f < 106) statuses[lead].button |= PAD_BUTTON_A;
    if (f == 90 && !in) RT_LOGF("eight-view", "front end: test: player %u: WRONG, out before the press%c", g_dropWho + 1, 10);
    if (f == 90 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-take-out");
    if (f == 125) PointerPlace(lead, front_end::kPointGo); // (where the sets test presses A next)
    if (f == 130) RT_LOGF("eight-view", "front end: test: A on player %u's box: %s%c", g_dropWho + 1, in ? "WRONG, still in" : (g_fe.joined >> lead & 1u) == 0 ? "WRONG, the leader left" : "they are out", 10);
}
bool HopTest() {
    if (g_dropTest != 0) return true;
    static std::vector<HopScript> s_scripts = [] {
        std::vector<HopScript> out;
        const char* v = EnvSwitches::Get("MKW_TEST_LEAVE");
        if (v == nullptr || std::string(v).rfind("hop,", 0) != 0) return out;
        std::istringstream in(std::string(v).substr(4));
        for (std::string part; std::getline(in, part, ',');) {
            const size_t colon = part.find(':');
            if (colon != std::string::npos) out.push_back({static_cast<uint32_t>(std::strtoul(part.c_str(), nullptr, 10)), part.substr(colon + 1), 0});
        }
        return out;
    }();
    const auto script = std::find_if(s_scripts.begin(), s_scripts.end(), [](const HopScript& s) { return s.visit == g_fe.visits && s.at < s.steps.size(); });
    if (script == s_scripts.end()) return false;
    const char step = script->steps[script->at];
    const uint32_t last = 31u - static_cast<uint32_t>(std::countl_zero(g_fe.joined | 1u));
    if ((step == 'S' || step == 's') && g_fe.screen != kScreenStandings) return true;
    if (step == 'N' && g_fe.screen != kScreenCupOver) return true;
    if ((step == 'C' || step == 'c' || step == 'V' || step == 'D') && g_fe.screen != kScreenCourses) return true;
    ++script->at;
    switch (step) {
    case 'S': CupPagePress(Picker(), PAD_BUTTON_B); break;
    case 'C': CoursesStep(Picker(), PAD_BUTTON_B); break;
    case 's': case 'c':
        if (step == 's') CupPagePress(last, PAD_BUTTON_B);
        else CoursesStep(last, PAD_BUTTON_B);
        RT_LOGF("eight-view", "front end: test: player %u's B: %s%c", last + 1, g_fe.screen == kScreenLobby ? "WRONG, on Join" : "the group stays", 10);
        break;
    case 'E': PointerPlace(Picker(), front_end::kPointEnd), (void)LobbyPress(Picker(), PAD_BUTTON_A); break;
    case 'N': CupNightFinish(), CupPagePress(Picker(), PAD_BUTTON_UP), CupPagePress(Picker(), PAD_BUTTON_A); break;
    case '0': AskPress(Picker(), PAD_BUTTON_B); break;
    case '1': case '2':
        for (char k = '0'; k < step; ++k) AskPress(Picker(), PAD_BUTTON_DOWN);
        AskPress(Picker(), PAD_BUTTON_A);
        break;
    case 'V': CoursesStep(1, PAD_BUTTON_A), CoursesStep(2, PAD_BUTTON_A); break; // (not the leader: their B would take the vote back)
    case 'D':
        CoursesStep(1, PAD_BUTTON_B), CoursesStep(1, PAD_BUTTON_B);
        RT_LOGF("eight-view", "front end: test: B twice at once: %s%c", g_fe.screen == kScreenCourses && g_fe.vote[1] < 0 ? "the vote is back, still on Courses" : "WRONG", 10);
        break;
    case '-': {
        const uint32_t player = static_cast<uint32_t>(std::strtoul(script->steps.c_str() + script->at, nullptr, 10));
        while (script->at < script->steps.size() && std::isdigit(static_cast<unsigned char>(script->steps[script->at])) != 0) ++script->at;
        if (HopJoinQuiet()) script->at = script->steps.rfind('-', script->at - 1); // (B doesn't leave yet: again)
        else if (player >= 1 && player <= PAD_MAX_CONTROLLERS) (void)LobbyLeave(player - 1);
        break;
    }
    case 'K':
        if (HopJoinQuiet()) { --script->at; break; }
        g_dropWho = static_cast<uint32_t>(std::strtoul(script->steps.c_str() + script->at, nullptr, 10)) - 1;
        while (script->at < script->steps.size() && std::isdigit(static_cast<unsigned char>(script->steps[script->at])) != 0) ++script->at;
        if (g_dropWho < PAD_MAX_CONTROLLERS) g_dropTest = kDropTest;
        break;
    case '+': (void)LobbyPress(static_cast<uint32_t>(std::countr_one(g_fe.joined)), PAD_BUTTON_A); break;
    case 'R': {
        const uint32_t id = g_cup.id[1];
        if (HopJoinQuiet()) { --script->at; break; }
        (void)LobbyLeave(1), (void)LobbyPress(1, PAD_BUTTON_A);
        RT_LOGF("eight-view", "front end: test: player 2 left and came back: %s%c", g_cup.id[1] == id && id != 0 ? "the same guest" : "WRONG, someone new", 10);
        break;
    }
    case 'P':
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(("fe-hop-" + std::to_string(g_fe.visits) + "-" + std::to_string(script->at)).c_str());
        break;
    default: break;
    }
    return true;
}
