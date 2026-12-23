// Part of our front end (eight_view_menu.cpp includes it after menu_front_end.part.h): the game's award ceremony at the
// end of a cup (docs/8-player/116). Last race -> the game's results -> the ceremony -> Cup is over.
//
// The game's own way there (RaceMenu::OnButtonClick, USA 0x80838D58): it writes the ceremony (course 55 the winners' or
// 56 the losers', game mode 11, game type 7 GP / 8 VS / 9 team VS / 10 battle / 12 the losers') into the menu scenario
// and asks for section 0x36 (VS), 0x37 (team VS) or 0x38 (battle). There Racedata::InitAwards (USA 0x8052BD1C) picks who
// drives and AwardsMgr::Init (USA 0x807D07D4) who stands where, both by the menu scenario's places (racer +0xE0) and
// points (+0xD8), which know nothing of a cup's coins, late arrivals or CPUs that aren't in our tables. So as the last
// race is left we write the cup's own order and totals there (PodiumSection), before the scene is made; a race's points are
// read before this. The menu scenario is kept whole and put back as the ceremony is left: InitAwards moves characters,
// Miis and places about in it, and the next race's starting order comes from the places (UpdateFromPrevRace, USA
// 0x8052A698), so the next cup is as it would be without a ceremony.
//
// In the ceremony, as on Cup is over: only players, in the cup's order (level: the last race's), the winning team the
// cup's. A racer who isn't a player is taken out (type none).
//
// MKW_FRONT_END_PODIUM=0: no ceremony, straight to Cup is over. Test switch MKW_TEST_PODIUM=<frames>: with
// MKW_TEST_FRONT_END, player 1's A every 90 frames once the ceremony has run that long (default 900), and pictures.

std::string ResultsExportCharacterName(uint32_t character); // results_export.cpp

namespace {
constexpr uint32_t kSectionAwardVs = 0x36, kSectionAwardTeamVs = 0x37, kSectionAwardBattle = 0x38;
constexpr uint32_t kGameModeAwards = 11, kAwardGp = 7, kAwardVs = 8, kAwardTeamVs = 9, kAwardBattle = 10, kAwardLosers = 12;
constexpr uint32_t kCourseWinners = 55, kCourseLosers = 56;
constexpr int kNeitherTeam = 2; // (SectionParams' winner: a draw)
constexpr uint32_t kScenarioSize = 0xBF0;
constexpr uint32_t kAwardsScenarioOffset = 0x1800;                                 // (Racedata's third scenario: the rows')
constexpr uint32_t kRacerPrevPoints = 0xD8, kRacerPoints = 0xDA, kRacerPrevPlace = 0xE0, kRacerPlace = 0xE1;

struct Podium {
    bool on = false;      // from the last race's way out until our page
    uint32_t type = 0;    // the ceremony's game type
    int team = 0;         // the winning team (type 9, 10)
    std::array<int, mkw::kRacerCount> points{}, place{}; // by racer: the cup's total, 1 first (0: not in it)
    std::array<int, mkw::kRacerCount> row{};  // with teams: the racer's row of the results (0 first), -1 none
    uint32_t firstRow = 0, rowCalls = 0;      // (the results page's rows: PodiumResultRow)
    std::string line;     // our words for the results' line (UTF-8), empty: the game's
    bool lineSet = false; // (they are on it)
    uint32_t frames = 0;  // in the ceremony's section
    std::vector<uint32_t> menu; // the menu scenario as the last race left it
};
Podium g_podium;

bool PodiumOn() {
    static const bool s_on = EnvU("MKW_FRONT_END_PODIUM", 1) != 0;
    return s_on;
}
bool IsAwardSection(uint32_t section) { return section >= kSectionAwardVs && section <= kSectionAwardBattle; }

void SetPoints(uint32_t racer, int points) {
    Memory::Write16(racer + kRacerPrevPoints, static_cast<uint16_t>(points));
    Memory::Write16(racer + kRacerPoints, static_cast<uint16_t>(points));
}

// A player as Cup is over names them: their tag, their Mii's name, or their character.
std::string WinnerName(uint32_t port, uint32_t character) {
    if (const std::string tag = front_end::TagOf(port); !tag.empty()) return tag;
    if (!OnMiiCard(port)) return ResultsExportCharacterName(character);
    return g_mii[port].name.empty() ? std::string("Mii") : g_mii[port].name;
}

// The cup is over: its order, totals and winning team into the menu scenario. False: nobody to show.
bool PreparePodium() {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!racedata.Valid() || !params.Valid()) return false;
    const mkw::RaceScenario menu = racedata.Menu();
    const cup_score::Cup& cup = g_night.cup;
    g_podium = {};
    for (uint32_t a = 0; a < kScenarioSize; a += 4) g_podium.menu.push_back(Memory::Read32(menu.Address() + a));
    std::array<uint32_t, mkw::kRacerCount> id{}, port{};
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < g_fe.players && r < mkw::kRacerCount && ports != 0; ++r) { // (racers as RecordRace has them)
        port[r] = static_cast<uint32_t>(std::countr_zero(ports));
        id[r] = g_cup.id[port[r]];
        ports &= ports - 1;
    }
    int place = 0;
    std::string log;
    for (const cup_score::Row& row : cup.rows) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            if (id[r] == 0 || id[r] != row.id || g_podium.place[r] != 0) continue;
            g_podium.place[r] = ++place;
            g_podium.points[r] = row.Total();
            if (place == 1 && !cup.teams && !cup.battle) g_podium.line = WinnerName(port[r], menu.Player(r).CharacterId().Get()) + " wins!";
            log += " " + std::to_string(place) + ":racer " + std::to_string(r + 1) + "/" + std::to_string(row.Total());
            break;
        }
    }
    if (place == 0) return false; // (nothing written yet)
    g_podium.team = cup.teamsLevel ? kNeitherTeam : cup.leadTeam;
    // Always the winners' ceremony: a cup is between the players, and one of them (or a team of them) has won it, also
    // with CPUs ahead. The losers' one would say "You got 1st place!" over a sad scene. (Test: MKW_TEST_PODIUM_LOSE=1.)
    // Level teams both win the cup (user, Dec 23): the winners' ceremony with the best of both on the stand (PodiumStand)
    // and our words for the game's "Tie".
    if (cup.teamsLevel) g_podium.line = "Both teams win!";
    const bool won = EnvU("MKW_TEST_PODIUM_LOSE", 0) == 0;
    const uint32_t kind = cup.battle ? kAwardBattle : cup.teams ? kAwardTeamVs : kAwardVs;
    g_podium.type = won ? kind : kAwardLosers;
    // With teams a place is within the team, as the game has it: team 0's six are the results' left column, team 1's the
    // right (AwardResults::PrepareResultItems, USA 0x80622B40: row = place - 1, + 6 for team 1). A team of more than six
    // (ours can be) has its others at the foot of the other column, which has room for them.
    const bool teams = cup.teams || cup.battle;
    std::array<int, mkw::kRacerCount> placeByte = g_podium.place;
    g_podium.row.fill(-1);
    if (teams) {
        // Test: racers 1-N on team 0, the rest on team 1 (a team of more than six), whatever the cup had.
        if (const uint32_t n = EnvU("MKW_TEST_PODIUM_TEAM", 0); n != 0) {
            for (uint32_t r = 0; r < mkw::kRacerCount; ++r) menu.Player(r).Team().Set(r < n ? 0u : 1u);
        }
        std::array<int, 2> size{}, next{};
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) size[menu.Player(r).Team().Get() & 1u] += g_podium.place[r] != 0 ? 1 : 0;
        for (int p = 1; p <= place; ++p) {
            const uint32_t r = static_cast<uint32_t>(std::find(g_podium.place.begin(), g_podium.place.end(), p) - g_podium.place.begin());
            const int t = static_cast<int>(menu.Player(r).Team().Get() & 1u), at = next[t]++;
            placeByte[r] = at + 1;
            g_podium.row[r] = at < 6 ? t * 6 + at : (1 - t) * 6 + 12 - size[t] + (at - 6);
        }
    }
    int last = place;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        const mkw::ScenarioPlayer racer = menu.Player(r);
        if (g_podium.place[r] == 0) racer.PlayerType().Set(mkw::ScenarioPlayer::kTypeNone);
        const uint8_t at = static_cast<uint8_t>(g_podium.place[r] != 0 ? placeByte[r] : ++last); // (never 0: a row's index)
        Memory::Write8(racer.Address() + kRacerPrevPlace, at);
        Memory::Write8(racer.Address() + kRacerPlace, at);
        SetPoints(racer.Address(), g_podium.points[r]);
    }
    params.BattleWinner().Set(static_cast<uint32_t>(g_podium.team));
    const mkw::Settings settings = menu.Settings();
    settings.CourseId().Set(won ? kCourseWinners : kCourseLosers);
    settings.GameMode().Set(kGameModeAwards);
    settings.GameType().Set(g_podium.type);
    g_podium.on = true;
    RT_LOGF("eight-view", "podium: cup %d, type %u%s, places:%s%c", cup.number, g_podium.type,
            kind == kAwardVs ? "" : g_podium.team == kNeitherTeam ? ", level" : g_podium.team == 0 ? ", team 0 won" : ", team 1 won", log.c_str(), 10);
    return true;
}

// SectionMgr::SetNextSection's hook: the section to go to instead of our page as the last race of a cup is left (its
// race already in the cup), our page from the ceremony; 0: not ours.
uint32_t PodiumSection(uint32_t from, uint32_t to) {
    if (g_podium.on && IsAwardSection(from)) {
        g_podium.on = false;
        if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
            for (uint32_t i = 0; i < g_podium.menu.size(); ++i) Memory::Write32(racedata.Menu().Address() + i * 4, g_podium.menu[i]);
        }
        RT_LOGF("eight-view", "podium: section 0x%02X -> 0x%02X asked; our page (0x%02X)%c", from, to, kSectionMultiMenus, 10);
        return kSectionMultiMenus;
    }
    if (!PodiumOn() || g_fe.backReason != 1 || !IsRaceSection(from) || !g_night.cup.Over() || !PreparePodium()) return 0;
    const uint32_t section = g_night.cup.battle ? kSectionAwardBattle : g_night.cup.teams ? kSectionAwardTeamVs : kSectionAwardVs;
    RT_LOGF("eight-view", "podium: section 0x%02X (the game asked for 0x%02X)%c", section, to, 10);
    return section;
}

// Each frame of the ceremony: the controllers where the game looks for them, as in our race. False: not in it.
bool PodiumStep(CpuContext* ctx, uint32_t section, PADStatus* statuses) {
    // Test: each race's starting order (a ceremony before it must not change it).
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); g_fe.testStart > 0 && g_fe.racing && IsRaceSection(section) && g_fe.raceFrames == 60 && racedata.Valid()) {
        std::string grid;
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) grid += " " + std::to_string(Memory::Read8(racedata.Race().Player(r).Address() + kRacerPlace));
        RT_LOGF("eight-view", "podium: test: cup %d, race %d: starting places by racer:%s%c", g_night.cup.number, g_night.cup.race + 1, grid.c_str(), 10);
    }
    if (!g_podium.on || !IsAwardSection(section)) return false;
    ++g_podium.frames;
    if (ctx != nullptr) SetPadSlots(ctx);
    if (g_fe.testStart == 0) return true;
    static const uint32_t s_hold = EnvU("MKW_TEST_PODIUM", 900);
    const uint32_t f = g_podium.frames;
    if (f % 60 == 0 && f <= s_hold + 1200 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        char name[32];
        std::snprintf(name, sizeof(name), "fe-podium-c%d-%04u", g_night.cup.number, f);
        FrameCaptureNamed(name);
    }
    if (f > s_hold && f % 90 == 0) {
        statuses[0].err = PAD_ERR_NONE;
        statuses[0].button |= PAD_BUTTON_A;
    }
    return true;
}
} // namespace

// Racedata::InitAwards' hook (screens.part.h), before and after the game's own. It takes the first three by place for the
// GP's ceremony only (a VS ceremony has racer 0 alone, whoever won): so the VS one is picked as the GP's. With teams it
// takes the team with more points among the first SIX racers (the ceremony's player count), or the other one if no local
// player among those six is on it: winners who are all players 7-12 would lose. So while it looks the losers have the
// points and aren't local (PodiumLoser): whoever the first six are, that leaves the winners. After: the real points and
// players, which the rows show (the third scenario).
bool PodiumLoser(uint32_t racer) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!g_podium.on || !racedata.Valid() || racer >= mkw::kRacerCount) return false;
    return (g_podium.type == kAwardTeamVs || g_podium.type == kAwardBattle) && g_podium.place[racer] != 0 &&
           static_cast<int>(racedata.Menu().Player(racer).Team().Get()) != g_podium.team;
}
void PodiumInitAwards(bool before) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!g_podium.on || !racedata.Valid()) return;
    const mkw::RaceScenario menu = racedata.Menu(), rows(racedata.Address() + kAwardsScenarioOffset);
    const bool teams = g_podium.type == kAwardTeamVs || g_podium.type == kAwardBattle;
    if (before) {
        for (uint32_t r = 0; r < mkw::kRacerCount && teams; ++r) {
            const mkw::ScenarioPlayer racer = menu.Player(r);
            SetPoints(racer.Address(), PodiumLoser(r) ? 1 : 0);
            if (PodiumLoser(r)) racer.PlayerType().Set(mkw::ScenarioPlayer::kTypeCpu);
        }
        if (g_podium.type == kAwardVs) menu.Settings().GameType().Set(kAwardGp);
        return;
    }
    std::string log;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        SetPoints(rows.Player(r).Address(), g_podium.points[r]);
        if (g_podium.place[r] != 0) rows.Player(r).PlayerType().Set(mkw::ScenarioPlayer::kTypeLocal);
        const mkw::ScenarioPlayer racer = racedata.Race().Player(r);
        if (racer.PlayerType().Get() != mkw::ScenarioPlayer::kTypeNone) {
            log += " " + std::to_string(racer.CharacterId().Get()) + "/" + std::to_string(racer.KartId().Get());
        }
    }
    for (const mkw::RaceScenario& s : {menu, racedata.Race(), rows}) s.Settings().GameType().Set(g_podium.type);
    uint32_t locals = 0;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) locals += rows.Player(r).IsLocal() ? 1u : 0u;
    RT_LOGF("eight-view", "podium: driving (character/vehicle):%s; %u local players in the rows%c", log.c_str(), locals, 10);
}

// AwardDemoResultItem::SetValues' hook (results_music.part.h): the row to fill for this racer. With teams the page first
// hides all twelve rows in order, then fills one per racer by place and team, which for a seventh in a team is another's
// row or past the last: ours instead.
uint32_t PodiumResultRow(uint32_t item, uint32_t racer) {
    constexpr uint32_t kRowBytes = 372;
    if (!g_podium.on || racer >= mkw::kRacerCount) return item;
    if (g_podium.rowCalls++ == 0) g_podium.firstRow = item;
    return g_podium.rowCalls <= mkw::kRacerCount || g_podium.row[racer] < 0 ? item : g_podium.firstRow + static_cast<uint32_t>(g_podium.row[racer]) * kRowBytes;
}

// The same hook, the row filled: a VS cup's line names the winner ("Mason wins!", as the game's own "The blue team
// wins!"), in place of "You got 1st place!", which is for one player at a TV (user, Dec 23, 2026: "Winner's name"). The
// page set its line just before the rows (PrepareCongratulations, USA 0x806229A0: a control at page +1160). A level team
// cup's says "Both teams win!" for the game's "Tie".
void PodiumWinnerLine(CpuContext* ctx, uint32_t item, uint32_t racer) {
    constexpr uint32_t kLineControl = 1160, kFirstRow = 1532, kRowBytes = 372, kFirstPlaceLine = 1219, kTieLine = 1218;
    constexpr uint32_t kTiePane = 0x80892A80 + 601; // (the pane's name, as PrepareCongratulations gives it)
    static int32_t s_entry = -1; // our custom text, its words replaced each time
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!g_podium.on || g_podium.lineSet || g_podium.line.empty() || !racedata.Valid() || racer >= mkw::kRacerCount ||
        g_podium.place[racer] == 0) {
        return;
    }
    g_podium.lineSet = true;
    if (s_entry < 0) {
        if (g_customCount >= kCustomSlots) return; // (no text left: the game's line stays)
        s_entry = static_cast<int32_t>(g_customCount++);
    }
    CustomText& entry = g_customTexts[static_cast<size_t>(s_entry)];
    const bool level = g_podium.team == kNeitherTeam;
    entry = {level ? kTieLine : kFirstPlaceLine, {}};
    size_t n = 0;
    const std::string& line = g_podium.line;
    for (size_t i = 0; i < line.size() && n + 1 < entry.text.size();) { // (UTF-8 to UTF-16: a Mii's name can be any)
        const uint32_t c = static_cast<uint8_t>(line[i]);
        const size_t more = c < 0x80 ? 0 : c < 0xE0 ? 1 : 2;
        uint32_t code = more == 0 ? c : more == 1 ? c & 0x1Fu : c & 0x0Fu;
        for (size_t k = 1; k <= more && i + k < line.size(); ++k) code = code << 6 | (static_cast<uint8_t>(line[i + k]) & 0x3Fu);
        i += more + 1;
        if (code >= 0x20) entry.text[n++] = static_cast<uint16_t>(code);
    }
    const uint32_t page = level ? g_podium.firstRow - kFirstRow : item - kFirstRow - static_cast<uint32_t>(g_podium.place[racer] - 1) * kRowBytes;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = page + kLineControl;
    const uint32_t message = kCustomMessageBase + static_cast<uint32_t>(s_entry) + kPositiveIdFlag;
    if (level) { // (the team line has two text panes, "Tie" in the first)
        ctx->gpr[4] = kTiePane;
        ctx->gpr[5] = message;
        ctx->gpr[6] = 0;
        MKW_GUEST_FUNC(8063DCBC)(ctx); // LayoutUIControl::SetTextBoxMessage
    } else {
        ctx->gpr[4] = message;
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
    }
    *ctx = saved;
    RT_LOGF("eight-view", "podium: the line: %s%c", line.c_str(), 10);
}

// The same hook, a row filled: after the last one, who stands on a team ceremony's stand. The game puts the winning
// team's racers there (AwardsMgr::Init, USA 0x807D07D4, run after the pages are made: RaceScene::OnEnterEnd), but has
// places for six (0x807D341C), and for nobody when no team won. So the third scenario's teams, which nothing reads after
// it, become "on the stand" (the winner's number) and "around it": the winners' best six, or, level, the best of both
// teams in turn.
void PodiumStand() {
    constexpr uint32_t kStandPlaces = 6;
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!g_podium.on || !racedata.Valid() || !params.Valid() || (g_podium.type != kAwardTeamVs && g_podium.type != kAwardBattle)) return;
    const auto racers = static_cast<uint32_t>(std::count_if(g_podium.place.begin(), g_podium.place.end(), [](int p) { return p != 0; }));
    if (g_podium.rowCalls != mkw::kRacerCount + racers) return; // (twelve hidden, then one a racer)
    const mkw::RaceScenario rows(racedata.Address() + kAwardsScenarioOffset);
    const bool level = g_podium.team == kNeitherTeam;
    const uint32_t stand = level ? 0u : static_cast<uint32_t>(g_podium.team);
    std::vector<std::pair<uint32_t, uint32_t>> best; // (place in the team, racer)
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        const mkw::ScenarioPlayer racer = rows.Player(r);
        if (g_podium.place[r] != 0 && (level || racer.Team().Get() == stand)) best.push_back({Memory::Read8(racer.Address() + kRacerPrevPlace), r});
        racer.Team().Set(1u - stand);
    }
    std::sort(best.begin(), best.end());
    if (best.size() > kStandPlaces) best.resize(kStandPlaces);
    std::string log;
    for (const auto& [place, r] : best) {
        rows.Player(r).Team().Set(stand);
        log += " " + std::to_string(r + 1);
    }
    params.BattleWinner().Set(stand);
    RT_LOGF("eight-view", "podium: on the stand: racers%s%c", log.c_str(), 10);
}
