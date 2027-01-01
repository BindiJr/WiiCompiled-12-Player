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
// In the ceremony, as on Cup is over: everyone in the cup, the CPUs too (the user, Dec 27), in the cup's order (level: the
// last race's), the winning team the cup's. A racer who isn't in it is taken out (type none).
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
    podium_stand::Row stand; // who stands where, where the game's six places aren't enough
    bool standPlaced = false, pulledBack = false;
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

uint32_t FigureSize(uint32_t character) { // 0 light, 1 medium, 2 heavy (GetCharacterWeightClass, USA 0x80809F90)
    constexpr std::array<uint8_t, 24> kSize{1, 0, 2, 2, 0, 0, 0, 1, 0, 2, 1, 2, 0, 0, 0, 1, 1, 1, 1, 2, 1, 2, 2, 2};
    return character < kSize.size() ? kSize[character] : std::min((character - 24u) / 6u, 2u); // (Miis: six outfits a size)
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
    const cup_score::Cup& cup = RaceCup(); // (sudden death: that race alone)
    g_podium = {};
    for (uint32_t a = 0; a < kScenarioSize; a += 4) g_podium.menu.push_back(Memory::Read32(menu.Address() + a));
    std::array<uint32_t, mkw::kRacerCount> id{}, port{};
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < g_fe.players && r < mkw::kRacerCount && ports != 0; ++r) { // (racers as RecordRace has them)
        port[r] = static_cast<uint32_t>(std::countr_zero(ports));
        id[r] = g_cup.id[port[r]];
        ports &= ports - 1;
    }
    for (uint32_t r = g_fe.players; r < mkw::kRacerCount; ++r) id[r] = cup_score::CpuId(r); // (the CPUs, where the cup has them)
    int place = 0;
    std::string log;
    for (const cup_score::Row* const x : cup.Table()) {
        const cup_score::Row& row = *x;
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            if (id[r] == 0 || id[r] != row.id || g_podium.place[r] != 0) continue;
            g_podium.place[r] = ++place;
            g_podium.points[r] = row.Total();
            const uint32_t character = menu.Player(r).CharacterId().Get();
            if (place == 1 && !cup.teams && !cup.battle) g_podium.line = (row.cpu >= 0 ? ResultsExportCharacterName(character) : WinnerName(port[r], character)) + " wins!";
            log += " " + std::to_string(place) + (row.cpu >= 0 ? ":CPU " : ":racer ") + std::to_string(r + 1) + "/" + std::to_string(row.Total());
            break;
        }
    }
    if (place == 0) return false; // (nothing written yet)
    g_podium.team = cup.teamsLevel ? kNeitherTeam : cup.leadTeam;
    // Always the winners' ceremony, whoever stands on it (a CPU too, since Dec 27). The losers' one would say "You got 1st place!" over a sad scene. (Test: MKW_TEST_PODIUM_LOSE=1.)
    // Level teams both win the cup (user, Dec 23): the winners' ceremony with both on the stand (PodiumStand), under the
    // game's own "Tie".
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
    // Test: MKW_TEST_PODIUM_CHARS=<character>.<character>...: racer 1, 2, ... as these, in their size's standard kart.
    if (const char* chars = EnvSwitches::Get("MKW_TEST_PODIUM_CHARS"); chars != nullptr) {
        char* end = nullptr;
        for (uint32_t r = 0; r < mkw::kRacerCount && *chars != 0; ++r, chars = *end != 0 ? end + 1 : end) {
            const auto c = static_cast<uint32_t>(std::strtoul(chars, &end, 10));
            if (end == chars) break;
            menu.Player(r).CharacterId().Set(c);
            menu.Player(r).KartId().Set(FigureSize(c));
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

uint32_t PodiumSectionFor(const cup_score::Cup& cup) { return cup.battle ? kSectionAwardBattle : cup.teams ? kSectionAwardTeamVs : kSectionAwardVs; }

// A cup ended on Join (menu_front_end_early.part.h): its ceremony from our page. The menu scenario may hold racers who have
// left since the last race, so whoever is in now is written there as for a race (StartRace), each on the team they raced for;
// someone new, not in the cup, isn't in the ceremony. The scenario goes back as it was after it. False: no ceremony (off, or
// the one who won the cup has left).
bool PodiumFromPage(CpuContext* ctx) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::SectionParams params = mkw::SectionParams::Get();
    const cup_score::Cup& cup = RaceCup();
    if (!PodiumOn() || !racedata.Valid() || !params.Valid() || cup.rows.empty() || (!cup.teams && !cup.battle && !cup.Table()[0]->here)) return false;
    std::vector<uint32_t> menu;
    for (uint32_t a = 0; a < kScenarioSize; a += 4) menu.push_back(Memory::Read32(racedata.Menu().Address() + a));
    // The seats close up, as for a race: who stayed (HopNext) by who they are.
    std::vector<uint32_t> stayed;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_hop.stayed & g_fe.joined & 1u << p) != 0) stayed.push_back(g_cup.id[p]);
    }
    CloseGaps();
    SeatCupPlayers();
    g_hop.stayed = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && std::find(stayed.begin(), stayed.end(), g_cup.id[p]) != stayed.end()) g_hop.stayed |= 1u << p;
    }
    g_fe.players = std::clamp<uint32_t>(JoinedCount(), FewestHere(), kMaxLocals);
    const uint32_t mode = g_fe.mode; // (the rules may have been changed since)
    g_fe.mode = cup.battle ? std::max(mode, 2u) : cup.teams ? 1u : 0u;
    g_fe.teams = g_fe.mode != 0;
    LoadRaceMiis(ctx);
    WriteScenario();
    g_fe.mode = mode;
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < mkw::kRacerCount && ports != 0; ++r, ports &= ports - 1) {
        const uint32_t id = g_cup.id[std::countr_zero(ports)];
        const auto row = std::find_if(cup.rows.begin(), cup.rows.end(), [&](const cup_score::Row& x) { return x.id == id; });
        if (g_fe.teams && row != cup.rows.end()) racedata.Menu().Player(r).Team().Set(static_cast<uint32_t>(row->team));
    }
    for (const cup_score::Row& row : cup.cpus) { // (the CPUs as they last raced, also with CPUs since turned off)
        const uint32_t r = row.id & 0xFFu;
        if (r < g_fe.players || r >= mkw::kRacerCount) continue;
        racedata.Menu().Player(r).PlayerType().Set(mkw::ScenarioPlayer::kTypeCpu);
        if (g_fe.teams) racedata.Menu().Player(r).Team().Set(static_cast<uint32_t>(row.team));
    }
    SetMenuState();
    SetPadSlots(ctx);
    const CpuContext saved = *ctx;
    ctx->gpr[3] = params.Address();
    MKW_GUEST_FUNC(805E39D8)(ctx); // SectionParams::CopyMiisToRacedata (StartRace)
    *ctx = saved;
    const bool ready = PreparePodium();
    g_podium.menu = menu;
    if (!ready) {
        for (uint32_t i = 0; i < menu.size(); ++i) Memory::Write32(racedata.Menu().Address() + i * 4, menu[i]);
        return false;
    }
    params.MenuPlayerCount().Set(std::min<uint32_t>(g_fe.players, kNativeLocals));
    const uint32_t section = PodiumSectionFor(cup);
    RT_LOGF("eight-view", "podium: section 0x%02X from Join, the cup ended early%c", section, 10);
    g_fe.leaving = true;
    g_fe.onPage = false;
    ChangeSection(ctx, section);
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
    if (!PodiumOn() || g_fe.backReason != 1 || !IsRaceSection(from) || !RaceCup().Over() || !PreparePodium()) return 0;
    const uint32_t section = PodiumSectionFor(RaceCup());
    RT_LOGF("eight-view", "podium: section 0x%02X (the game asked for 0x%02X)%c", section, to, 10);
    return section;
}

// ---- Up to twelve on the stand -------------------------------------------------------------------------------------
// The game's stand for four to six (v_stand4) is far wider than the six need, who stand in the middle. For more, one row
// along it, where the game's back four stand, spaced and ordered by how wide each character is in its pose, and too long
// a row with every second one a step forward: podium_stand.h.
constexpr std::array<float, 3> kFigureShadow{0.4f, 0.5f, 0.75f}; // (light, medium, heavy)

// The ceremony's camera (a scene animation, SCN0: the demo camera at 0x809BD380 holds it) glides in to the stand, stops
// for its shot (frames 399-450, at z 28800) and goes up; the cup's shot after it is another animation. It shows 570 to a
// side at 16:9 and 420 at 4:3, so for a longer row it stops further back, by just as much as the picture's shape needs:
// the keys of its way in (z) that are nearer, and the next one, as far back.
uint32_t PodiumMeasure() {
    static const uint32_t s_measure = EnvU("MKW_TEST_PODIUM_MEASURE", 0);
    return s_measure;
}
void PodiumPullBack(float rowZ) {
    constexpr uint32_t kDemoCamera = 0x809BD380, kScn0 = 0x53434E30, kPosZ = 0x28, kFovY = 0x54, kKeyBytes = 12;
    constexpr float kShotFirst = 390.0f, kShotLast = 450.0f, kMargin = 40.0f;
    const uint32_t demo = Memory::Read32(kDemoCamera), holder = demo != 0 ? Memory::Read32(demo + 28) : 0u, scene = holder != 0 ? Memory::Read32(holder) : 0u;
    const uint32_t cameras = mkw::RaceCameraMgr::Get().CameraArray();
    if (g_podium.pulledBack || scene == 0 || cameras == 0 || Memory::Read32(scene) != kScn0) return;
    const auto value = [](uint32_t a) { return std::bit_cast<float>(Memory::Read32(a)); };
    const auto set = [](uint32_t a, float v) { Memory::Write32(a, std::bit_cast<uint32_t>(v)); };
    const auto keysOf = [&](uint32_t field) { // (count, then from +8: frame, value, slope)
        const uint32_t at = scene + Memory::Read32(scene + 0x24) + field;
        return at + Memory::Read32(at);
    };
    const uint32_t camera = scene + Memory::Read32(scene + 0x24);
    constexpr uint16_t kZConstant = 0x8, kFovConstant = 0x80;
    const uint32_t keys = keysOf(kPosZ), count = Memory::Read16(keys), lens = Memory::Read32(Memory::Read32(cameras) + 140);
    if ((Memory::Read16(camera + 0x18) & (kZConstant | kFovConstant)) != 0 || count < 4 || count > 32 || lens == 0) return;
    g_podium.pulledBack = true;
    const float reach = std::max(g_podium.stand.left, g_podium.stand.right);
    const uint32_t zooms = keysOf(kFovY);
    const float fovy = value(zooms + 8 + (Memory::Read16(zooms) - 1u) * kKeyBytes + 4); // (it has settled by the shot)
    const float aspect = value(lens + 8) / value(lens + 12);
    float stop = rowZ + (reach + kMargin) / (std::tan(fovy * 0.5f * 3.14159265f / 180.0f) * aspect);
    if (PodiumMeasure() != 0) stop = rowZ + 2800.0f;
    float was = 1.0e9f;
    for (uint32_t k = 0; k < count; ++k) {
        const uint32_t key = keys + 8 + k * kKeyBytes;
        if (value(key) >= kShotFirst && value(key) <= kShotLast) was = std::min(was, value(key + 4));
    }
    RT_LOGF("eight-view", "podium: the camera's stop: %.0f from the row, needs %.0f (%.0f to a side, picture %.2f:1)%c", was - rowZ, stop - rowZ, reach, aspect, 10);
    if (was >= stop) return;
    for (uint32_t k = 0; k < count; ++k) {
        const uint32_t key = keys + 8 + k * kKeyBytes;
        if (value(key) <= kShotLast) {
            if (value(key + 4) >= stop) continue;
            set(key + 4, stop);
            set(key + 8, 0.0f);
        } else {
            set(key + 4, value(key + 4) + stop - was); // (the stand is still in the picture there)
            if (k + 1 < count) set(key + 8, (value(key + kKeyBytes + 4) - stop) / (value(key + kKeyBytes) - kShotLast) * 0.5f);
            break;
        }
    }
}

// The places of a row of seven or more, and its camera, are written through the ceremony's own objects, whose addresses
// are only known on the USA disc (guest_versions.inc has no range for them): on the others the first six get the game's
// places, and the rest are in the rows only.
bool PodiumLongRowHere() { return GuestRegion::Current() == GuestRegion::Id::NtscU; }

// The manager has put its first six in their places by now, once, and the figures stay where they are put: ours, as it
// does it (0x807D3768: the figure and its shadow, two models each, ScnObj::SetMtx of the local matrix).
void PodiumPlaceStand() {
    constexpr uint32_t kAwardsMgr = 0x809BF758, kOrigin = 0x809BF768, kStandAt = 0x809BF780, kModels = 132, kShadows = 468, kVariant = 1140,
                       kOnStand = 1184, kStandCount = 1340, kSlots = 42;
    if (g_podium.stand.figures.empty() || !PodiumLongRowHere()) return;
    const uint32_t mgr = Memory::Read32(kAwardsMgr);
    if (mgr == 0 || Memory::Read32(mgr + kStandCount) != g_podium.stand.figures.size()) return;
    const auto value = [](uint32_t a) { return std::bit_cast<float>(Memory::Read32(a)); };
    const auto put = [](uint32_t director, float scale, const std::array<float, 3>& at) {
        for (uint32_t m = 0; m < 2 && director != 0; ++m) {
            const uint32_t holder = Memory::Read32(director + 20 + m * 4), object = holder != 0 ? Memory::Read32(holder) : 0u;
            if (object == 0) continue;
            Memory::Write32(object + 204, Memory::Read32(object + 204) & 0x7FFFFFFFu); // (not the identity)
            for (uint32_t row = 0; row < 3; ++row) {
                for (uint32_t col = 0; col < 4; ++col) {
                    Memory::Write32(object + 12 + row * 16 + col * 4, std::bit_cast<uint32_t>(col == 3 ? at[row] : col == row ? scale : 0.0f));
                }
            }
        }
    };
    std::string log;
    for (const podium_stand::Figure& f : g_podium.stand.figures) {
        const uint32_t slot = Memory::Read32(mgr + kOnStand + f.order * 4);
        if (slot >= kSlots) return;
        // Test: MKW_TEST_PODIUM_MEASURE=1: the first six well apart, seen from afar, the rest gone; 2: all gone.
        const bool gone = PodiumMeasure() == 2 || (PodiumMeasure() == 1 && f.order >= 6);
        const float x = gone ? 90000.0f : PodiumMeasure() != 0 ? (static_cast<float>(f.order) - 2.5f) * 280.0f : f.Place();
        const std::array<float, 3> at{value(kOrigin) + value(kStandAt) + x, value(kOrigin + 4) + value(kStandAt + 4) + 100.0f,
                                      value(kOrigin + 8) + value(kStandAt + 8) - 145.0f + f.forward};
        const uint32_t models = mgr + slot * 8 + Memory::Read8(mgr + kVariant + slot) * 4;
        put(Memory::Read32(models + kModels), 1.0f, at);
        put(Memory::Read32(models + kShadows), kFigureShadow[FigureSize(f.character)], at);
        log += " " + std::to_string(f.character) + (f.front ? "f" : ":") + std::to_string(static_cast<int>(f.x));
    }
    PodiumPullBack(value(kOrigin + 8) + value(kStandAt + 8) - 145.0f);
    if (!g_podium.standPlaced) RT_LOGF("eight-view", "podium: the stand (character:from the middle, f: a step forward):%s; %.0f across, pass %.2f, squeeze %.2f%c", log.c_str(), g_podium.stand.left + g_podium.stand.right, g_podium.stand.pass, g_podium.stand.squeeze, 10);
    g_podium.standPlaced = true;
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
    PodiumPlaceStand();
    if (g_fe.testStart == 0) return true;
    static const uint32_t s_hold = EnvU("MKW_TEST_PODIUM", 900);
    const uint32_t f = g_podium.frames;
    if (PodiumMeasure() != 0) { // (the shot held, and a picture every 6 frames)
        const uint32_t demo = Memory::Read32(0x809BD380);
        if (demo != 0 && f > 435) Memory::Write32(demo + 32, std::bit_cast<uint32_t>(435.0f));
        if (f >= 450 && f < 930 && f % 6 == 0) FrameCaptureNamed(("measure-" + std::to_string(f)).c_str());
        if (f == 940) RT_LOGF("eight-view", "podium: test: measured%c", 10);
        return true;
    }
    if ((f % 60 == 0 || (f > 380 && f <= 480 && f % 12 == 0)) && f <= s_hold + 1200 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        char name[32];
        std::snprintf(name, sizeof(name), "fe-podium-%s%d-%04u", SuddenOn() ? "sd" : "c", g_night.cup.number, f);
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
// A racer who isn't in the cup isn't one either: racers 5-8 of a small cup with CPUs count as players in a race, and here
// got rows (in a team ceremony rows past the twelfth: a crash).
bool PodiumLoser(uint32_t racer) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!g_podium.on || !racedata.Valid() || racer >= mkw::kRacerCount) return false;
    if (g_podium.place[racer] == 0) return true;
    return (g_podium.type == kAwardTeamVs || g_podium.type == kAwardBattle) &&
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
            const bool loser = g_podium.place[r] != 0 && PodiumLoser(r);
            SetPoints(racer.Address(), loser ? 1 : 0);
            if (loser) racer.PlayerType().Set(mkw::ScenarioPlayer::kTypeCpu);
        }
        if (g_podium.type == kAwardVs) menu.Settings().GameType().Set(kAwardGp);
        return;
    }
    std::string log;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        SetPoints(rows.Player(r).Address(), g_podium.points[r]);
        if (g_podium.place[r] != 0) rows.Player(r).PlayerType().Set(r < g_fe.players ? mkw::ScenarioPlayer::kTypeLocal : mkw::ScenarioPlayer::kTypeCpu); // (a CPU's row plain)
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
// page set its line just before the rows (PrepareCongratulations, USA 0x806229A0: a control at page +1160).
void PodiumWinnerLine(CpuContext* ctx, uint32_t item, uint32_t racer) {
    constexpr uint32_t kLineControl = 1160, kFirstRow = 1532, kRowBytes = 372, kFirstPlaceLine = 1219;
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
    entry = {kFirstPlaceLine, {}};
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
    const uint32_t page = item - kFirstRow - static_cast<uint32_t>(g_podium.place[racer] - 1) * kRowBytes;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = page + kLineControl;
    ctx->gpr[4] = kCustomMessageBase + static_cast<uint32_t>(s_entry) + kPositiveIdFlag;
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
    *ctx = saved;
    RT_LOGF("eight-view", "podium: the line: %s%c", line.c_str(), 10);
}

// The same hook, a row filled: after the last one, who stands on a team ceremony's stand. The game puts the winning
// team's racers there (AwardsMgr::Init, USA 0x807D07D4, run after the pages are made: RaceScene::OnEnterEnd), in order of
// place, but has places for six (0x807D341C), and for nobody when no team won. So where that isn't enough (a level cup:
// both teams; a winning team of seven or more) the third scenario's teams, which nothing reads after it, become "on the
// stand" (the winner's number) or not, its places the order, and PodiumPlaceStand gives them their places.
void PodiumStand() {
    constexpr uint32_t kStandPlaces = 6, kSmallStand = 3; // (up to three have a stand of their own, 0x807D3078, 0x807D3250)
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!g_podium.on || !racedata.Valid() || !params.Valid() || (g_podium.type != kAwardTeamVs && g_podium.type != kAwardBattle)) return;
    const auto racers = static_cast<uint32_t>(std::count_if(g_podium.place.begin(), g_podium.place.end(), [](int p) { return p != 0; }));
    if (g_podium.rowCalls != mkw::kRacerCount + racers) return; // (twelve hidden, then one a racer)
    const mkw::RaceScenario rows(racedata.Address() + kAwardsScenarioOffset);
    const bool level = g_podium.team == kNeitherTeam;
    std::vector<uint32_t> stand; // racers, the best first
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        if (g_podium.place[r] != 0 && (level || rows.Player(r).Team().Get() == static_cast<uint32_t>(g_podium.team))) stand.push_back(r);
    }
    if (!level && stand.size() <= kStandPlaces) return; // (the game's own, all of it)
    std::stable_sort(stand.begin(), stand.end(), [&](uint32_t a, uint32_t b) {
        return Memory::Read8(rows.Player(a).Address() + kRacerPrevPlace) < Memory::Read8(rows.Player(b).Address() + kRacerPrevPlace);
    });
    if (stand.size() > kStandPlaces && !PodiumLongRowHere()) stand.resize(kStandPlaces);
    if (level && stand.size() > kSmallStand && stand.size() <= kStandPlaces) {
        // The game's own places, red's players in the leftmost: from the left they are its 6th, 2nd, 4th, 3rd, 1st, 5th.
        std::vector<uint32_t> placed(stand.size()), sorted = stand;
        std::stable_partition(sorted.begin(), sorted.end(), [&](uint32_t r) { return (rows.Player(r).Team().Get() & 1u) == 0; });
        uint32_t next = 0;
        for (const uint32_t place : {5u, 1u, 3u, 2u, 0u, 4u}) {
            if (place < placed.size()) placed[place] = sorted[next++];
        }
        stand = placed;
    }
    std::array<std::vector<podium_stand::Figure>, 2> sides; // left, right
    std::string log;
    for (uint32_t i = 0; i < stand.size(); ++i) {
        const mkw::ScenarioPlayer racer = rows.Player(stand[i]);
        // Level: the red team left, the blue one right, as in the rows. One team: the best in the middle.
        const uint32_t side = level ? racer.Team().Get() & 1u : 0u;
        sides[side].push_back({i, racer.CharacterId().Get()});
        Memory::Write8(racer.Address() + kRacerPrevPlace, static_cast<uint8_t>(i + 1));
        log += " " + std::to_string(stand[i] + 1) + (!level ? "" : side == 0 ? "L" : "R");
    }
    const uint32_t team = level ? 0u : static_cast<uint32_t>(g_podium.team);
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        rows.Player(r).Team().Set(std::find(stand.begin(), stand.end(), r) != stand.end() ? team : 1u - team);
    }
    params.BattleWinner().Set(team);
    if (stand.size() > kStandPlaces) g_podium.stand = podium_stand::Place(sides[0], sides[1]);
    RT_LOGF("eight-view", "podium: on the stand: racers%s%c", log.c_str(), 10);
}
