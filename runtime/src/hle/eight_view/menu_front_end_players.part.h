// Part of eight_view_menu.cpp, included from menu_front_end.part.h: the Players screen (doc 115 section 7), over Join as the
// rules are. Not a standalone header; inside its unnamed namespace. The rules of it are players_page.h's; here are its
// presses, sounds and changes, and the numbers beside the names (player_stats_reader.h, read on a thread of their own).
//   - Player 1 opens it with the Players button, once nobody is naming on Join. Everyone who is in has a cursor.
//   - A rename uses Join's own keyboard and pointer (menu_front_end_tags.part.h, menu_front_end_pointer.part.h), for its
//     one player.
//   - No B here is Join's: presses are dropped for kPageChangeHold frames as it closes, and a B still held is no press.
players_page::Page g_players;          // (the page draws from it: under g_playersLock)
std::mutex g_playersLock;
bool g_playersOpen = false;
uint32_t g_playersColumns = 3;         // (the page's, at this window's shape)
std::map<std::string, int> g_playerCards; // by id: the character card on it, -1 none
uint32_t g_playersA = 0;               // whose A is down

bool PlayersOpen() { return g_playersOpen; }
int PlayersRenaming() {
    const int p = g_playersOpen ? g_players.Changing() : -1;
    return p >= 0 && g_players.cursors[static_cast<size_t>(p)].zone == players_page::Zone::Keys ? p : -1;
}
void PlayersKeyPressed(uint32_t port) {
    if (PlayersRenaming() == static_cast<int>(port)) g_players.KeyPressed(port);
}
// The race files: the user's; in a test with its own tag file, the folder <that file's name>-stats beside it.
std::filesystem::path StatsRoot() {
    const std::filesystem::path tags = TagsFile();
    if (tags.empty()) return {};
    return RulesFileUsed() && EnvSwitches::Get("MKW_TEST_FRONT_END_TAGS") == nullptr ? tags.parent_path() / "Stats" : tags.parent_path() / (tags.stem().string() + "-stats");
}
std::vector<std::pair<std::string, std::string>> DeletedNames() {
    std::vector<std::pair<std::string, std::string>> out;
    for (const front_end_profiles::Deleted& d : front_end_profiles::AllDeleted()) out.push_back({d.id, d.name});
    return out;
}
void OpenPlayers(uint32_t port) {
    if (NamingPorts() != 0) { // (it covers Join for everyone)
        g_namingRefused = 120;
        Sfx(kSndCant, port);
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    TagsLoad();
    std::vector<players_page::Name> all;
    std::array<std::string, players_page::kPlayers> seats;
    std::array<uint32_t, players_page::kPlayers> tv{};
    {
        const std::lock_guard<std::mutex> lock(g_playersLock);
        g_playerCards.clear();
        for (const front_end_profiles::Tag& t : front_end_profiles::All()) {
            all.push_back({t.id, t.name, -1});
            g_playerCards[t.id] = t.picks.any ? static_cast<int>(t.picks.card) : -1;
        }
        for (uint32_t p = 0; p < players_page::kPlayers; ++p) {
            seats[p] = (g_fe.joined >> p & 1u) != 0 ? g_tags[p].name : std::string();
            tv[p] = front_end::Tv(p);
        }
        g_players.lead = static_cast<int>(Picker());
        g_players.Open(all, DeletedNames(), seats, g_fe.joined, tv, g_fe.tvs >= 2 && DisplayCount() >= 2, static_cast<int>(g_playersColumns));
        g_playersOpen = true;
    }
    g_playersA = 0;
    g_fe.hold = 12; // (the A that opened it, pressed twice, isn't a press here)
    PointerHop(port, front_end::kPointPlayers); // (where it is again when it closes)
    Sfx(kSndRowOk, port);
    player_stats::Refresh(StatsRoot());
    RT_LOGF("eight-view", "front end: players opened: %zu names, %zu deleted, %zu players, %s; %lld us%c", all.size(), g_players.deleted.size(),
            static_cast<size_t>(JoinedCount()), g_players.twoTvs ? "two TVs" : "one TV",
            static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count()), 10);
}
void ClosePlayers(uint32_t port, const char* why) {
    if (!g_playersOpen) return;
    if (const int p = PlayersRenaming(); p >= 0) LettersClose(static_cast<uint32_t>(p));
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) PointerPlace(p, p == Picker() ? front_end::kPointPlayers : front_end::kPointBox);
    }
    {
        const std::lock_guard<std::mutex> lock(g_playersLock);
        g_playersOpen = false;
    }
    g_fe.hold = kPageChangeHold;
    Sfx(kSndBack, port);
    RT_LOGF("eight-view", "front end: players closed (%s), %u in%c", why, JoinedCount(), 10);
}

// ---- A name's change ----
// What a rename touches besides its file: whoever plays as it, and tonight's points, which go by the name.
void RenamedEverywhere(const std::string& from, const std::string& to) {
    for (TagState& t : g_tags) {
        if (t.name == from) t.name = to;
    }
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    g_night.Rename(from, to);
}
void RenameOk(uint32_t port) { // (the keyboard's OK)
    TagState& t = g_tags[port];
    const players_page::Name* const n = g_players.NameAt(port);
    if (n == nullptr) return;
    const std::string from = n->name, to = front_end_profiles::Clean(t.text);
    using front_end_profiles::Change;
    const Change change = front_end_profiles::Rename(from, to);
    const std::lock_guard<std::mutex> lock(g_playersLock);
    const uint32_t tv = g_players.cursors[port].tv;
    g_players.KeyPressed(port);
    if (change == Change::Ok) {
        RT_LOGF("eight-view", "front end: players: player %u renamed %s to %s%c", port + 1, from.c_str(), to.c_str(), 10);
        RenamedEverywhere(from, to);
        LettersClose(port);
        g_players.Renamed(port, to);
        g_players.Say(tv, from == to ? "The name stays." : from + " is " + to + " now.");
        Sfx(kSndJoin, port);
        return;
    }
    Sfx(kSndCant, port);
    RT_LOGF("eight-view", "front end: players: player %u's rename of %s to \"%s\" refused (%s)%c", port + 1, from.c_str(), to.c_str(),
            change == Change::Empty ? "empty" : change == Change::Taken ? "taken" : "not saved", 10);
    if (change == Change::Empty) {
        g_players.Say(tv, "A name needs a letter or a number.");
    } else if (change == Change::Taken) {
        t.refused = 150;
        g_players.Say(tv, "Someone is called " + to + " already.");
    } else {
        LettersClose(port);
        g_players.KeysBack(port);
        g_players.Failed(port, "It couldn't be saved: the name stays.");
    }
}
void RenameBack(uint32_t port) { // (the keyboard's Back, or B with nothing left)
    LettersClose(port);
    const std::lock_guard<std::mutex> lock(g_playersLock);
    g_players.KeysBack(port);
    Sfx(kSndBack, port);
    RT_LOGF("eight-view", "front end: players: player %u's rename called off%c", port + 1, 10);
}
void PlayersDo(uint32_t port, players_page::Do what) {
    using players_page::Do;
    using front_end_profiles::Change;
    switch (what) {
    case Do::Move: Sfx(kSndMove, port); break;
    case Do::Flip: {
        Sfx(kSndRight, port);
        const players_page::Cursor& c = g_players.cursors[port];
        RT_LOGF("eight-view", "front end: players: player %u on TV %u, page %d of %d%c", port + 1, c.tv + 1, g_players.tvs[c.tv].page + 1, g_players.Pages(), 10);
        break;
    }
    case Do::Ok: Sfx(kSndOk, port); break;
    case Do::Back: Sfx(kSndBack, port); break;
    case Do::Cant:
        Sfx(kSndCant, port);
        RT_LOGF("eight-view", "front end: players: player %u refused: %s%c", port + 1, g_players.tvs[g_players.cursors[port].tv].say.c_str(), 10);
        break;
    case Do::OpenKeys: {
        const std::string name = g_players.NameAt(port)->name;
        LettersOpen(port);
        g_tags[port].text = name;
        g_capitals[port] = false; // (after the letters there: the next is a small one)
        RT_LOGF("eight-view", "front end: players: player %u is renaming %s%c", port + 1, name.c_str(), 10);
        break;
    }
    case Do::Delete: {
        const std::string name = g_players.NameAt(port)->name;
        const Change change = front_end_profiles::Delete(name);
        const std::lock_guard<std::mutex> lock(g_playersLock);
        if (change == Change::Ok) {
            g_players.Gone(port, DeletedNames());
            g_players.Say(g_players.cursors[port].tv, name + " is deleted.  Deleted is the last card.");
        } else {
            g_players.Failed(port, "It couldn't be saved: the name stays.");
        }
        Sfx(change == Change::Ok ? kSndDecide : kSndCant, port);
        RT_LOGF("eight-view", "front end: players: player %u deleted %s: %s%c", port + 1, name.c_str(), change == Change::Ok ? "done" : "NOT saved", 10);
        break;
    }
    case Do::Restore: {
        const std::pair<std::string, std::string> who = g_players.deleted[static_cast<size_t>(g_players.cursors[port].focus)];
        const Change change = front_end_profiles::Restore(who.first);
        const std::lock_guard<std::mutex> lock(g_playersLock);
        if (change == Change::Ok) {
            const int i = front_end_profiles::IndexOf(who.second);
            if (i >= 0) {
                const front_end_profiles::Picks& k = front_end_profiles::All()[static_cast<size_t>(i)].picks;
                g_playerCards[who.first] = k.any ? static_cast<int>(k.card) : -1;
            }
            g_players.Restored(port, {who.first, who.second, -1}, DeletedNames());
            g_players.Say(g_players.cursors[port].tv, who.second + " is back.");
        } else {
            g_players.Failed(port, change == Change::Taken ? "Someone is called " + who.second + " now: rename them first." : "It couldn't be saved.");
        }
        Sfx(change == Change::Ok ? kSndJoin : kSndCant, port);
        RT_LOGF("eight-view", "front end: players: player %u brought %s back: %s%c", port + 1, who.second.c_str(),
                change == Change::Ok ? "done" : change == Change::Taken ? "taken" : "NOT saved", 10);
        break;
    }
    case Do::TimedOut:
        LettersClose(port);
        Sfx(kSndBack, port);
        RT_LOGF("eight-view", "front end: players: player %u's rename left alone: called off%c", port + 1, 10);
        break;
    case Do::Close: ClosePlayers(port, "B"); break;
    default: break;
    }
}
template <class F>
void PlayersAct(uint32_t port, F&& act) {
    players_page::Do what;
    {
        const std::lock_guard<std::mutex> lock(g_playersLock);
        what = act();
    }
    PlayersDo(port, what);
}
void PlayersPress(uint32_t port, uint16_t now) {
    if (PlayersRenaming() == static_cast<int>(port)) { // (the keyboard's, as on Join)
        g_players.KeyPressed(port);
        if ((now & PAD_BUTTON_B) != 0) LettersDelete(port);
        else PointerPress(port, now);
        return;
    }
    using players_page::Dir;
    if ((now & PAD_BUTTON_B) != 0) PlayersAct(port, [&] { return g_players.B(port); });
    else if ((now & PAD_BUTTON_A) != 0) PlayersAct(port, [&] { return g_players.A(port); });
    else if ((now & PAD_BUTTON_Y) != 0) PlayersAct(port, [&] { return g_players.Y(port); });
    else if ((now & PAD_BUTTON_LEFT) != 0) PlayersAct(port, [&] { return g_players.Move(port, Dir::Left); });
    else if ((now & PAD_BUTTON_RIGHT) != 0) PlayersAct(port, [&] { return g_players.Move(port, Dir::Right); });
    else if ((now & PAD_BUTTON_UP) != 0) PlayersAct(port, [&] { return g_players.Move(port, Dir::Up); });
    else if ((now & PAD_BUTTON_DOWN) != 0) PlayersAct(port, [&] { return g_players.Move(port, Dir::Down); });
}
void PlayersClick(int kind, uint32_t index) { // (the mouse: for the player it acts for)
    const uint32_t p = g_fe.mousePort < PAD_MAX_CONTROLLERS && (g_fe.joined >> g_fe.mousePort & 1u) != 0 ? g_fe.mousePort : Picker();
    if (!g_playersOpen || p >= PAD_MAX_CONTROLLERS) return;
    const players_page::Cursor& c = g_players.cursors[p];
    if (kind == front_end::kClickPlayerCard) {
        PlayersAct(p, [&] { return g_players.Point(p, g_players.tvs[c.tv].page * g_players.PerPage() + static_cast<int>(index)); });
    } else if (kind == front_end::kClickPlayerFlip) {
        PlayersAct(p, [&] { return g_players.Flip(p, index != 0); });
    } else if (kind == front_end::kClickPlayerButton && (c.zone == players_page::Zone::Buttons || c.zone == players_page::Zone::Confirm)) {
        PlayersAct(p, [&] { (void)g_players.Move(p, index != 0 ? players_page::Dir::Right : players_page::Dir::Left); return g_players.A(p); });
    }
}
// Once a frame on our page: the clocks, a controller that went, and the page's own end.
void PlayersStep(const PADStatus* statuses, bool waiting) {
    if (!g_playersOpen) return;
    if (waiting) { // (what the gone player was changing is called off; everything else stands still)
        if (g_fe.waitPort < 0) return;
        const uint32_t p = static_cast<uint32_t>(g_fe.waitPort);
        const bool keys = PlayersRenaming() == static_cast<int>(p);
        const std::lock_guard<std::mutex> lock(g_playersLock);
        if (!g_players.Drop(p)) return;
        if (keys) LettersClose(p);
        RT_LOGF("eight-view", "front end: players: player %u's controller went: their change is called off%c", p + 1, 10);
        return;
    }
    if (g_fe.screen != kScreenLobby || g_fe.rulesOpen) return ClosePlayers(Picker(), "another page");
    // (Someone was carried on without: g_fe.joined says who is left.)
    for (uint32_t p = 0; p < players_page::kPlayers; ++p) {
        if (!g_players.In(p) || (g_fe.joined >> p & 1u) != 0) continue;
        bool empty = false;
        {
            const std::lock_guard<std::mutex> lock(g_playersLock);
            empty = g_players.Leave(p);
        }
        if (empty) return ClosePlayers(Picker(), "nobody left");
    }
    g_playersA = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) g_playersA |= statuses[p].err == PAD_ERR_NONE && (statuses[p].button & PAD_BUTTON_A) != 0 ? 1u << p : 0u;
    std::vector<std::pair<uint32_t, players_page::Do>> done;
    {
        const std::lock_guard<std::mutex> lock(g_playersLock);
        g_players.lead = static_cast<int>(Picker());
        g_players.SetColumns(static_cast<int>(g_playersColumns));
        done = g_players.Step(g_playersA);
    }
    for (const auto& [p, what] : done) PlayersDo(p, what);
}
void SwapPlayers(uint32_t a, uint32_t b) { // (two seats traded: SwapSeats)
    const std::lock_guard<std::mutex> lock(g_playersLock);
    if (g_playersOpen) g_players.Swap(a, b);
}

// ---- The test's script ----
// MKW_TEST_FRONT_END_DEMO=players (one screen, or MKW_TEST_DISPLAYS=2 with MKW_DUAL_DISPLAY=1), =players-drop, =players-idle, =players-left,
// with MKW_TEST_FRONT_END (everyone in) and MKW_TEST_FRONT_END_TAGS=<file>: the presses below on the players' controllers,
// one step after another, each until it is there. Pictures fe-players-* with MKW_CAPTURE_DIR.
struct PlayersTestStep {
    enum Op : uint8_t { Wait, Press, Go, Hold, Shot, Drop, Left, AllUp, AllB, End } op;
    uint32_t port = 0;
    uint16_t button = 0;     // Press, Hold
    uint32_t frames = 0;     // Wait, Hold, Shot (the button down so long first)
    const char* name = nullptr; // Go: the name to reach ("" the Deleted card); Shot
};
const char* PlayersTest() {
    static const char* const s_test = [] {
        const char* v = EnvSwitches::Get("MKW_TEST_FRONT_END_DEMO");
        return v != nullptr && std::strncmp(v, "players", 7) == 0 ? v : nullptr;
    }();
    return s_test;
}
void PlayersTestPads(PADStatus* statuses) {
    using S = PlayersTestStep;
    constexpr uint16_t kUp = PAD_BUTTON_UP, kLeft = PAD_BUTTON_LEFT, kRight = PAD_BUTTON_RIGHT, kDown = PAD_BUTTON_DOWN, kA = PAD_BUTTON_A, kB = PAD_BUTTON_B,
                       kY = PAD_BUTTON_Y, kStart = PAD_BUTTON_START;
    static const std::vector<S> s_all = {
        // Player 1: up from their box is the Players button.
        {S::Wait, 0, 0, 40}, {S::Press, 0, kUp}, {S::Press, 0, kA}, {S::Wait, 0, 0, 30},
        // Everyone about, all at once enough: a spread for the picture.
        {S::Go, 0, 0, 0, "Bailey"}, {S::Go, 3, 0, 0, "Alex"}, {S::Go, 4, 0, 0, "Alex"}, {S::Go, 9, 0, 0, "Casey"}, {S::Go, 11, 0, 0, "Cam"}, {S::Go, 8, 0, 0, "Casey"},
        {S::Wait, 0, 0, 140}, {S::Shot, 0, 0, 0, "fe-players-spread"}, {S::Wait, 0, 0, 5},
        // Refused: another's name; a name nobody uses, by player 5.
        {S::Press, 4, kA}, {S::Wait, 0, 0, 10}, {S::Go, 4, 0, 0, "Ash"}, {S::Press, 4, kA}, {S::Wait, 0, 0, 10},
        // Player 4's own name: a new one. Meanwhile player 1 can neither change one nor close the page, and others look round.
        {S::Go, 3, 0, 0, "Riley"}, {S::Press, 3, kA}, {S::Press, 3, kRight}, {S::Press, 3, kA}, {S::Press, 3, kLeft}, {S::Press, 3, kA}, {S::Wait, 0, 0, 20}, {S::Press, 3, kB},
        {S::Press, 0, kB}, {S::Press, 1, kDown}, {S::Wait, 0, 0, 215}, {S::Shot, 0, 0, 0, "fe-players-rename"}, {S::Wait, 0, 0, 5},
        {S::Press, 0, kA}, {S::Press, 3, kA}, {S::Press, 3, kStart}, {S::Wait, 0, 0, 30},
        // Again, to nothing (refused), to a name that is there (refused), and called off.
        {S::Press, 3, kA}, {S::Press, 3, kA}, {S::Press, 3, kB}, {S::Press, 3, kB}, {S::Press, 3, kB}, {S::Press, 3, kB}, {S::Press, 3, kB}, {S::Press, 3, kStart},
        {S::Press, 3, kA}, {S::Press, 3, kStart}, {S::Wait, 0, 0, 20}, {S::Shot, 0, 0, 0, "fe-players-taken"}, {S::Wait, 0, 0, 5}, {S::Press, 3, kB}, {S::Press, 3, kB}, {S::Press, 3, kB},
        // Player 1 deletes a name nobody uses, and brings it back.
        {S::Go, 0, 0, 0, "Bailey"}, {S::Press, 0, kA}, {S::Press, 0, kRight}, {S::Press, 0, kA}, {S::Press, 0, kRight}, {S::Hold, 0, kA, 40}, {S::Wait, 0, 0, 10},
        {S::Shot, 0, kA, 80, "fe-players-delete"}, {S::Wait, 0, 0, 5}, {S::Hold, 0, kA, 130}, {S::Wait, 0, 0, 20},
        {S::Go, 0, 0, 0, ""}, {S::Wait, 0, 0, 25}, {S::Press, 0, kA}, {S::Wait, 0, 0, 20}, {S::Shot, 0, 0, 0, "fe-players-deleted"}, {S::Wait, 0, 0, 5}, {S::Press, 0, kA}, {S::Wait, 0, 0, 20},
        // Player 9 back to the first page; everyone on one card.
        {S::Go, 8, 0, 0, "Alex"}, {S::Go, 0, 0, 0, "Alex"}, {S::Wait, 0, 0, 25}, {S::AllUp}, {S::Wait, 0, 0, 30}, {S::Press, 8, kA}, {S::Wait, 0, 0, 20}, {S::Shot, 0, 0, 0, "fe-players-pile"}, {S::Wait, 0, 0, 5},
        // The next page (with two TVs: TV 2's; and player 1 over there and back).
        {S::Go, 8, 0, 0, "Rowan"}, {S::Wait, 0, 0, 140}, {S::Press, 0, kY}, {S::Wait, 0, 0, 10}, {S::Shot, 0, 0, 0, "fe-players-page"}, {S::Wait, 0, 0, 5}, {S::Press, 0, kY},
        // Player 2's cursor off, and a second B; then everyone's B on one frame, player 1's with them: Join, all still in.
        {S::Press, 1, kB}, {S::Press, 1, kB}, {S::Press, 1, kA}, {S::Wait, 0, 0, 10}, {S::AllB, 0, 0, 40}, {S::Wait, 0, 0, 30}, {S::Shot, 0, 0, 0, "fe-players-join"}, {S::Wait, 0, 0, 5}, {S::End}};
    static const std::vector<S> s_drop = {{S::Wait, 0, 0, 40}, {S::Press, 0, kUp}, {S::Press, 0, kA}, {S::Wait, 0, 0, 30}, {S::Go, 3, 0, 0, "Riley"}, {S::Press, 3, kA}, {S::Press, 3, kA},
        {S::Press, 3, kB}, {S::Wait, 0, 0, 10}, {S::Drop, 3, 0, 90}, {S::Wait, 0, 0, 30}, {S::Press, 3, kA}, {S::Wait, 0, 0, 30},
        {S::Go, 1, 0, 0, "Jamie"}, {S::Press, 1, kA}, {S::Press, 1, kA}, {S::Wait, 0, 0, 10}, {S::Press, 1, kStart}, {S::Wait, 0, 0, 10}, {S::Press, 0, kB}, {S::Wait, 0, 0, 30}, {S::End}};
    static const std::vector<S> s_idle = {{S::Wait, 0, 0, 40}, {S::Press, 0, kUp}, {S::Press, 0, kA}, {S::Wait, 0, 0, 30}, {S::Go, 3, 0, 0, "Riley"}, {S::Press, 3, kA}, {S::Press, 3, kA},
        {S::Press, 3, kB}, {S::Wait, 0, 0, 1830}, {S::Go, 1, 0, 0, "Jamie"}, {S::Press, 1, kA}, {S::Wait, 0, 0, 620}, {S::Press, 0, kB}, {S::Wait, 0, 0, 30}, {S::End}};
    // Players 4 and 1 go for good (whoever leads of the others holds Y: player 1, then 2), one renaming, the other deleting; then player 2 is the first here:
    // renames a name nobody uses, closes the page, and presses Go.
    static const std::vector<S> s_left = {{S::Wait, 0, 0, 40}, {S::Press, 0, kUp}, {S::Press, 0, kA}, {S::Wait, 0, 0, 30}, {S::Go, 3, 0, 0, "Riley"}, {S::Press, 3, kA}, {S::Press, 3, kA},
        {S::Press, 3, kB}, {S::Wait, 0, 0, 10}, {S::Left, 3}, {S::Wait, 0, 0, 20}, {S::Shot, 0, 0, 0, "fe-players-left4"},
        {S::Go, 0, 0, 0, "Bailey"}, {S::Press, 0, kA}, {S::Press, 0, kRight}, {S::Press, 0, kA}, {S::Press, 0, kRight}, {S::Hold, 0, kA, 40}, {S::Left, 0}, {S::Wait, 0, 0, 150},
        {S::Shot, 0, 0, 0, "fe-players-left1"}, {S::Go, 1, 0, 0, "Bailey"}, {S::Press, 1, kA}, {S::Press, 1, kA}, {S::Press, 1, kB}, {S::Press, 1, kStart}, {S::Wait, 0, 0, 20},
        {S::Press, 1, kB}, {S::Wait, 0, 0, 30}, {S::Shot, 0, 0, 0, "fe-players-left-join"}, {S::Wait, 0, 0, 5}, {S::End}, {S::Press, 1, kUp}, {S::Press, 1, kUp}, {S::Press, 1, kA}, {S::Wait, 0, 0, 600}};
    const char* const test = PlayersTest();
    static uint32_t s_gone = 0;
    if (test == nullptr || g_fe.visits != 1) return;
    for (uint32_t p = 0; p < g_fe.players; ++p) statuses[p].err = (s_gone >> p & 1u) != 0 ? PAD_ERR_NO_CONTROLLER : PAD_ERR_NONE;
    if (g_fe.screen != kScreenLobby) return;
    const std::vector<S>& steps = std::strcmp(test, "players-drop") == 0 ? s_drop : std::strcmp(test, "players-idle") == 0 ? s_idle : std::strcmp(test, "players-left") == 0 ? s_left : s_all;
    static size_t s_step = 0;
    static uint32_t s_in = 0, s_tries = 0;
    if (s_step >= steps.size()) return;
    const S& s = steps[s_step];
    const uint32_t in = s_in++;
    bool done = false;
    switch (s.op) {
    case S::Wait: done = in >= s.frames; break;
    case S::Press: // (down 3 frames, up 5)
        if (in < 3) statuses[s.port].button |= s.button;
        done = in >= 8;
        break;
    case S::Hold:
        if (in < s.frames) statuses[s.port].button |= s.button;
        done = in >= s.frames + 4;
        break;
    case S::Go: {
        const auto name = [&](const players_page::Name& n) { return n.name == s.name; };
        const auto at = std::find_if(g_players.names.begin(), g_players.names.end(), name);
        const int to = *s.name == 0 ? static_cast<int>(g_players.names.size()) : at == g_players.names.end() ? -1 : static_cast<int>(at - g_players.names.begin());
        const players_page::Cursor& c = g_players.cursors[s.port];
        if (c.item == to && g_players.now - g_players.tvs[c.tv].flipAt < players_page::kFlipHold) break; // (no A so soon after a flip)
        if (c.item == to || to < 0 || s_tries > 60) {
            if (c.item != to) RT_LOGF("eight-view", "front end: players test: player %u NEVER reached \"%s\"%c", s.port + 1, s.name, 10);
            done = true;
            break;
        }
        const int per = g_players.PerPage(), page = c.item / per, cols = g_players.columns, slot = c.item % per, goal = to % per;
        const uint16_t dir = to / per > page ? kRight : to / per < page ? kLeft : goal / cols > slot / cols ? kDown : goal / cols < slot / cols ? kUp : goal > slot ? kRight : kLeft;
        if (in % 24 < 3) statuses[s.port].button |= dir; // (a flip waits a third of a second)
        if (in % 24 == 23) ++s_tries;
        break;
    }
    case S::Shot:
        statuses[s.port].button |= s.button; // (with it down)
        if (in == s.frames && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(s.name);
        done = in >= s.frames + 3;
        break;
    case S::Drop:
        statuses[s.port] = PADStatus{};
        statuses[s.port].err = PAD_ERR_NO_CONTROLLER;
        done = in >= s.frames;
        break;
    case S::Left: { // (for good: the one the window asks holds Y)
        s_gone |= 1u << s.port;
        statuses[s.port] = PADStatus{};
        statuses[s.port].err = PAD_ERR_NO_CONTROLLER;
        const uint32_t asks = LeadAmong(g_fe.joined & ~s_gone);
        if (g_fe.waitPort >= 0 && g_fe.waitFrames >= 30 && asks < PAD_MAX_CONTROLLERS) statuses[asks].button |= kY;
        done = (g_fe.joined >> s.port & 1u) == 0 || in > 600;
        break;
    }
    case S::AllUp: // (every cursor to the first card)
        for (uint32_t p = 0; p < g_fe.players; ++p) {
            const int slot = g_players.cursors[p].item % g_players.PerPage();
            if (in % 8 < 3 && slot > 0) statuses[p].button |= slot >= g_players.columns ? kUp : kLeft;
        }
        done = in >= 100;
        break;
    case S::AllB:
        for (uint32_t p = 0; p < g_fe.players && in < s.frames; ++p) statuses[p].button |= kB;
        done = in >= s.frames + 4;
        break;
    case S::End:
        RT_LOGF("eight-view", "front end: players test: done, %u in, the page is %s%c", JoinedCount(), g_playersOpen ? "STILL OPEN" : "closed", 10);
        done = true;
        break;
    }
    if (!done) return;
    ++s_step;
    s_in = s_tries = 0;
}
