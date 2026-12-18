// Part of eight_view_menu.cpp: our own front end (phase 1 , docs/8-player/102-own-front-end-study.md). Included
// once from eight_view_menu.cpp, last. Not a standalone header.
//
// MKW_FRONT_END=1 (off by default; off, nothing here runs): the multiplayer menu section (0x54) is our page. The
// game's pages there get no input (their presses are taken here), and the race is started from here, with every
// value the race reads set by us instead of the game's pages:
//   - the menu scenario (Racedata +0xC10): 12 racers, types (players 1-4 local, 5-N the CPU entries players 5-12
//     race as, as the pick pages leave them), characters, karts, teams; course, class, mode, CPU, items;
//   - the player count (main menu's pick: EightViewFrontEndSetPlayers), players 5-N registered (g_extrasRegistered);
//   - the screens: How many screens? (g_count.choice) and Screen Settings (g_screenSettings: even split);
//   - SectionPad slots 1-4 (current and new id, the GameCube port's) and their controller holders;
// then SetNextSection + RequestSceneChange, as the game's own last page does (Menu::ChangeSectionById).
// Coming back: SectionMgr::SetNextSection from a race section to any section but a race one goes to 0x54 instead
// (the end of the series, the next race's course pick, Quit from pause), and the page is ours again.
//
// The page (front_end_page.cpp, RmlUi), doc 102's mockups:
//   1. the lobby: A on a controller joins (B leaves); any joined player moves the one cursor over the modes, the
//      rules, Screen Settings (left / right: one or two TVs) and Start;
//   2. Characters & Vehicles: everyone at once, each with a cursor on the cards, then a vehicle; when all are done,
//   3. Courses (Courses: Choose): player 1 (the first joined port) picks cup and course, the others vote with A,
//      Y picks at random; In order / Random skip it. The race count (Races) makes a series: the points are zeroed
//      at its first race and kept after; after each finished race our page comes back on Courses (or the next race
//      starts by itself), and at the series' end or after a Quit, on the lobby.
// The mouse acts for the last-clicked player box (player 1 on the other pages).
// Test switch MKW_TEST_FRONT_END=<frames>: players 1-N in, on to the picks after that many frames on the lobby
// (a mix of stages, then all done), the course page, then the course of MKW_FRONT_END_COURSE; with
// MKW_CAPTURE_DIR, pictures of each page (fe-page, fe-chars, fe-courses), the race and the way back.
// MKW_TEST_FRONT_END_BACK=end|quit: after the race ends, A presses on port 1 every 1.5 s through the game's results
// (end), or Quit as the pause page's Quit does (quit, 5 s in).
// MKW_FRONT_END_PLAYERS (2-12, default 12), MKW_FRONT_END_TVS (1-2, default 2 at 9+ players), MKW_FRONT_END_TEAMS=1.
void EightViewFrontEndSetPlayers(uint32_t players); // main_menu.part.h
void FrameCaptureNamed(const char* name);           // frame_capture.cpp
namespace front_end {
void Start(); // below (the page's Start)
// The page's mouse clicks (front_end_page.cpp): what was clicked and its index (a mode, rule focus 4-8, card,
// or the player box's port).
enum : int {
    kClickMode, kClickRuleLeft, kClickRuleRight, kClickScreens, kClickStart, kClickCard, kClickBox,
    kClickVehicleLeft, kClickVehicleRight, kClickVehicle, kClickBack, kClickCup, kClickCourse
};
void Clicked(int kind, uint32_t index);
} // namespace front_end
namespace {

constexpr uint32_t kSectionMultiMenus = 0x54;
constexpr uint32_t kFirstRaceSection = 0x18, kLastRaceSection = 0x2B; // (GP, TT, VS 0x20-0x23, team VS, battle 0x28-0x2B)
constexpr uint32_t kSectionVs4 = 0x23, kSectionTeamVs4 = 0x27, kSectionBattle4 = 0x2B;
constexpr uint32_t kFirstArena = 0x20; // battle arenas 0x20-0x29 (boot_race.cpp)
constexpr uint32_t kSectionPadSlots = 0x34; // SectionMgr +0x34: 4 slots of 16 bytes {current id, new id, status, holder}

struct FrontEnd {
    int on = -1;          // MKW_FRONT_END (-1 not read yet)
    uint32_t players = 12, tvs = 2, course = 0x08;
    bool teams = false;
    bool onPage = false;  // section 0x54 is up: our page
    bool racing = false;  // we started the race (the way back is ours)
    bool leaving = false; // started: the menu section is still up until the race's loads
    bool startWanted = false;
    uint32_t pageFrames = 0, raceFrames = 0, endFrames = 0;
    uint32_t testStart = 0; // MKW_TEST_FRONT_END: frames on the page, then Start
    int testBack = 0;       // 1 end, 2 quit
    bool quitDone = false;
    double pageShownAt = 0, startAt = 0;
    uint32_t visits = 0;
    double endAt = 0;     // the race ended (or the test's Quit)
    // The lobby (doc 102 mockup 1). Joining: A on a port not in yet; B leaves. Any joined player moves the one
    // cursor: the four modes (0-3, a 2x2 grid), the rules rows (4-8), Screen Settings (9), Start (10).
    uint32_t joined = 0; // bit per pad port (port p is player p + 1)
    uint32_t focus = 0;
    uint32_t mode = 0;   // 0 VS, 1 Team VS, 2 Balloon Battle, 3 Coin Runners
    uint32_t cls = 2;    // 0 50cc, 1 100cc, 2 150cc, 3 Mirror
    uint32_t cpu = 2;    // 0 Easy, 1 Normal, 2 Hard
    uint32_t items = 0;  // 0 Balanced, 1 Frantic, 2 Strategic, 3 None
    uint32_t races = 2;  // index into kRaceCounts (milestone 4 wires it)
    uint32_t courses = 0; // 0 Choose, 1 In order, 2 Random (milestone 4 wires it)
    std::array<uint16_t, PAD_MAX_CONTROLLERS> last{};
    uint32_t refused = 0; // frames left of the "2 players or more" flash
    // Characters & Vehicles (doc 102 mockup 2): everyone at once. Per port: the card their cursor is on (kCards),
    // their stage (0 choosing a character, 1 a vehicle, 2 done) and vehicle slot (0-5 karts, 6-11 bikes).
    uint32_t screen = 0; // 0 the lobby, 1 Characters & Vehicles
    std::array<uint32_t, PAD_MAX_CONTROLLERS> card{8, 9, 10, 12, 11, 4, 0, 5, 19, 18, 16, 22};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> stage{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> slot{};
    uint32_t allDone = 0;   // frames everyone has been done (the race starts after a moment)
    uint32_t mousePort = 0; // the mouse acts for the player box it last clicked
    // Courses (doc 102 mockup 3): player 1 (the first joined port) picks the cup and course; everyone else's A votes.
    uint32_t cup = 0, courseRow = 0;
    std::array<uint32_t, PAD_MAX_CONTROLLERS> voteRow{};
    std::array<int32_t, PAD_MAX_CONTROLLERS> vote{};
    uint32_t screenFrames = 0;
    // The series: races started in it (0 = none yet: the next start zeroes the points), why we came back.
    uint32_t seriesRaces = 0;
    int backReason = 0; // 1 the race finished (results), 2 left before the end (Quit from pause)
    bool nextNow = false; // courses in order / random: the next race starts from our page by itself
};
FrontEnd g_fe;

uint32_t EnvU(const char* name, uint32_t fallback) {
    const char* v = EnvSwitches::Get(name);
    return v != nullptr && *v != 0 ? static_cast<uint32_t>(std::strtoul(v, nullptr, 0)) : fallback;
}
bool FrontEndOn() {
    if (g_fe.on < 0) {
        const char* v = EnvSwitches::Get("MKW_FRONT_END");
        g_fe.on = v != nullptr && std::strcmp(v, "1") == 0 ? 1 : 0;
        if (g_fe.on == 1) {
            g_fe.players = std::clamp<uint32_t>(EnvU("MKW_FRONT_END_PLAYERS", 12), 2, kMaxLocals);
            g_fe.tvs = std::clamp<uint32_t>(EnvU("MKW_FRONT_END_TVS", g_fe.players > kEightLocals ? 2 : 1), 1, 2);
            g_fe.teams = EnvU("MKW_FRONT_END_TEAMS", 0) != 0;
            g_fe.course = EnvU("MKW_FRONT_END_COURSE", 0x08);
            g_fe.testStart = EnvU("MKW_TEST_FRONT_END", 0);
            const char* back = EnvSwitches::Get("MKW_TEST_FRONT_END_BACK");
            g_fe.testBack = back == nullptr ? 0 : std::strcmp(back, "quit") == 0 ? 2 : 1;
            RT_LOGF("eight-view", "front end: on (%u players, %u TV%s%s)%c", g_fe.players, g_fe.tvs, g_fe.tvs > 1 ? "s" : "",
                    g_fe.teams ? ", teams" : "", 10);
        }
    }
    return g_fe.on == 1;
}
uint32_t JoinedCount() { return static_cast<uint32_t>(std::popcount(g_fe.joined)); }
double NowSeconds() { return static_cast<double>(SDL_GetTicks()) / 1000.0; }

uint32_t CurrentSection() {
    const mkw::SectionMgr mgr = mkw::SectionMgr::Get();
    const uint32_t section = mgr.Valid() ? mgr.Section().Address() : 0u;
    return IsGuestPointer(section) ? Memory::Read32(section) : 0xFFFFFFFFu;
}
bool IsRaceSection(uint32_t id) { return id >= kFirstRaceSection && id <= kLastRaceSection; }

// Characters and karts for players 1-12 (the boot races' list: a standard kart of each one's weight class).
struct Pick {
    uint32_t character, kart;
};
constexpr std::array<Pick, kMaxLocals> kPicks{{{0x00, 0x01}, {0x07, 0x01}, {0x10, 0x01}, {0x0A, 0x01}, {0x0F, 0x01}, {0x08, 0x00},
                                              {0x06, 0x00}, {0x0E, 0x00}, {0x03, 0x02}, {0x09, 0x02}, {0x0B, 0x02}, {0x16, 0x02}}};

// The character cards in the page's order (the game's: small, medium, large, then Mii), with each one's weight
// class (0 small, 1 medium, 2 large). The Mii card (0xFF) is shown; picking Miis comes later.
struct Card {
    uint32_t character, weight;
};
constexpr std::array<Card, 25> kCards{{{0x06, 0}, {0x0C, 0}, {0x01, 0}, {0x04, 0}, {0x08, 0}, {0x0D, 0}, {0x0E, 0}, {0x05, 0},
                                       {0x00, 1}, {0x07, 1}, {0x10, 1}, {0x0F, 1}, {0x0A, 1}, {0x11, 1}, {0x12, 1}, {0x14, 1},
                                       {0x0B, 2}, {0x02, 2}, {0x09, 2}, {0x03, 2}, {0x13, 2}, {0x17, 2}, {0x16, 2}, {0x15, 2},
                                       {0xFF, 1}}};
constexpr uint32_t kCardRows = 5;
// A weight class's vehicle in slot 0-11 (6 karts, then 6 bikes): the game's ids run S, M, L by model.
// The cups' courses (the game's course ids), in the game's cup order; races in a series by the Races row.
constexpr std::array<std::array<uint32_t, 4>, 8> kCups{{{0x08, 0x01, 0x02, 0x04},
                                                       {0x00, 0x05, 0x06, 0x07},
                                                       {0x09, 0x0F, 0x0B, 0x03},
                                                       {0x0E, 0x0A, 0x0C, 0x0D},
                                                       {0x10, 0x14, 0x19, 0x1A},
                                                       {0x1B, 0x1F, 0x17, 0x12},
                                                       {0x15, 0x1E, 0x1D, 0x11},
                                                       {0x18, 0x16, 0x13, 0x1C}}};
constexpr std::array<uint32_t, 6> kRaceCounts{1, 2, 4, 8, 16, 32};
uint32_t SeriesLength() { return kRaceCounts[g_fe.races % kRaceCounts.size()]; }
uint32_t VehicleId(uint32_t weight, uint32_t slot) { return slot < 6 ? slot * 3 + weight : 0x12 + (slot - 6) * 3 + weight; }
uint32_t PortVehicle(uint32_t port) { return VehicleId(kCards[g_fe.card[port]].weight, g_fe.slot[port]); }

void ToCharacters() {
    g_fe.screen = 1;
    g_fe.stage = {};
    g_fe.allDone = 0;
    g_fe.mousePort = static_cast<uint32_t>(std::countr_zero(g_fe.joined | (1u << 31)));
    RT_LOGF("eight-view", "front end: characters and vehicles (%u players)%c", static_cast<uint32_t>(std::popcount(g_fe.joined)), 10);
}
// A step of port p on Characters & Vehicles.
void CharsStep(uint32_t port, uint16_t now) {
    uint32_t& c = g_fe.card[port];
    uint32_t& st = g_fe.stage[port];
    if (st == 0) {
        if ((now & PAD_BUTTON_UP) != 0 && c % kCardRows > 0) --c;
        if ((now & PAD_BUTTON_DOWN) != 0 && c % kCardRows + 1 < kCardRows && c + 1 < kCards.size()) ++c;
        if ((now & PAD_BUTTON_LEFT) != 0 && c >= kCardRows) c -= kCardRows;
        if ((now & PAD_BUTTON_RIGHT) != 0 && c + kCardRows < kCards.size()) c += kCardRows;
        if ((now & PAD_BUTTON_A) != 0 && kCards[c].character != 0xFF) {
            st = 1;
        } else if ((now & PAD_BUTTON_B) != 0) {
            g_fe.screen = 0; // back to the lobby
        }
    } else if (st == 1) {
        if ((now & PAD_BUTTON_LEFT) != 0) g_fe.slot[port] = (g_fe.slot[port] + 11) % 12;
        if ((now & PAD_BUTTON_RIGHT) != 0) g_fe.slot[port] = (g_fe.slot[port] + 1) % 12;
        if ((now & PAD_BUTTON_A) != 0) st = 2;
        if ((now & PAD_BUTTON_B) != 0) st = 0;
    } else if ((now & PAD_BUTTON_B) != 0) {
        st = 1;
    }
}
bool AllDone() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && g_fe.stage[p] != 2) {
            return false;
        }
    }
    return g_fe.joined != 0;
}

// Courses (mockup 3). The picker is player 1: the first joined port.
uint32_t Picker() { return static_cast<uint32_t>(std::countr_zero(g_fe.joined | (1u << 31))); }
void ToCourses() {
    g_fe.screen = 2;
    g_fe.screenFrames = 0;
    g_fe.vote.fill(-1);
    RT_LOGF("eight-view", "front end: courses (race %u of %u)%c", g_fe.seriesRaces + 1, SeriesLength(), 10);
}
// The next race's course when the Courses row isn't Choose: in the cups' order, or at random.
uint32_t AutoCourse() {
    if (g_fe.courses == 1) {
        const uint32_t i = g_fe.seriesRaces % 32;
        return kCups[i / 4][i % 4];
    }
    const uint32_t i = static_cast<uint32_t>(SDL_GetTicks() * 2654435761ull >> 7) % 32;
    return kCups[i / 4][i % 4];
}
// What follows the picks, or a finished race with more to come: Courses (Choose), or the next race at once.
void AfterPicks() {
    if (g_fe.courses == 0) {
        ToCourses();
    } else {
        g_fe.course = AutoCourse();
        g_fe.startWanted = true;
    }
}
void CoursesStep(uint32_t port, uint16_t now) {
    if (port == Picker()) {
        if ((now & PAD_BUTTON_LEFT) != 0) { g_fe.cup = (g_fe.cup + 7) % 8; g_fe.courseRow = 0; g_fe.vote.fill(-1); }
        if ((now & PAD_BUTTON_RIGHT) != 0) { g_fe.cup = (g_fe.cup + 1) % 8; g_fe.courseRow = 0; g_fe.vote.fill(-1); }
        if ((now & PAD_BUTTON_UP) != 0) g_fe.courseRow = (g_fe.courseRow + 3) % 4;
        if ((now & PAD_BUTTON_DOWN) != 0) g_fe.courseRow = (g_fe.courseRow + 1) % 4;
        if ((now & PAD_BUTTON_Y) != 0) {
            g_fe.cup = static_cast<uint32_t>(SDL_GetTicks() / 7) % 8;
            g_fe.courseRow = static_cast<uint32_t>(SDL_GetTicks() / 3) % 4;
            now |= PAD_BUTTON_A;
        }
        if ((now & PAD_BUTTON_A) != 0) {
            g_fe.course = kCups[g_fe.cup][g_fe.courseRow];
            g_fe.startWanted = true;
        }
        if ((now & PAD_BUTTON_B) != 0 && g_fe.seriesRaces == 0) {
            g_fe.screen = 1; // back to Characters & Vehicles, everyone on their vehicle again
            for (uint32_t& st : g_fe.stage) st = st == 2 ? 1 : st;
        }
        return;
    }
    uint32_t& row = g_fe.voteRow[port];
    if ((now & PAD_BUTTON_UP) != 0) row = (row + 3) % 4;
    if ((now & PAD_BUTTON_DOWN) != 0) row = (row + 1) % 4;
    if ((now & PAD_BUTTON_A) != 0) g_fe.vote[port] = g_fe.vote[port] == static_cast<int32_t>(row) ? -1 : static_cast<int32_t>(row);
}

// Clicks from the page (front_end_page.cpp, the mouse), taken in the pad read.
struct Click {
    int kind;      // front_end::kClick*
    uint32_t index;
};
std::mutex g_clickMutex;
std::vector<Click> g_clicks;

// The racers' characters and vehicles (character/vehicle, hex), for the log: the menu's at Start, the race's once
// it runs (the picks players 5-12 race with, after the game's race setup).
std::string RacerList(const mkw::RaceScenario& scenario) {
    std::string out;
    char item[16];
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        const mkw::ScenarioPlayer racer = scenario.Player(r);
        std::snprintf(item, sizeof(item), " %02X/%02X%s", racer.CharacterId().Get(), racer.KartId().Get(), racer.IsCpu() ? "c" : "");
        out += item;
    }
    return out;
}

void WriteScenario() {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!racedata.Valid()) {
        return;
    }
    const mkw::RaceScenario menu = racedata.Menu();
    const uint32_t locals = std::min<uint32_t>(g_fe.players, kNativeLocals);
    // Racer r is the r-th joined port's player (their character and vehicle), the CPUs after them the boot list's.
    uint32_t ports = g_fe.joined;
    for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
        const mkw::ScenarioPlayer racer = menu.Player(r);
        const bool player = r < g_fe.players && ports != 0;
        const uint32_t port = player ? static_cast<uint32_t>(std::countr_zero(ports)) : 0u;
        if (player) {
            ports &= ports - 1;
            racer.CharacterId().Set(kCards[g_fe.card[port]].character);
            racer.KartId().Set(PortVehicle(port));
        } else {
            racer.CharacterId().Set(kPicks[r].character);
            racer.KartId().Set(kPicks[r].kart);
        }
        // Players 1-4 local; players 5-N race as CPU entries their pads take over (as the pick pages leave them).
        racer.PlayerType().Set(r < locals ? mkw::ScenarioPlayer::kTypeLocal : mkw::ScenarioPlayer::kTypeCpu);
        racer.Team().Set(g_fe.teams ? r % 2 : 0);
    }
    const mkw::Settings settings = menu.Settings();
    const bool battle = g_fe.mode >= 2;
    // Battle as BattleModeSelect leaves it: 50cc, teams on, an arena (Block Plaza until milestone 4's course page).
    settings.CourseId().Set(battle ? (g_fe.course >= kFirstArena ? g_fe.course : kFirstArena) : g_fe.course);
    settings.EngineClass().Set(battle ? mkw::Settings::kCc50 : g_fe.cls == 3 ? mkw::Settings::kCc150 : g_fe.cls);
    settings.GameMode().Set(battle ? mkw::Settings::kGameModeBattle : mkw::Settings::kGameModeVs);
    settings.GameType().Set(0);
    settings.BattleType().Set(battle ? g_fe.mode - 2 : 0);
    settings.CpuMode().Set(g_fe.cpu);
    settings.ItemMode().Set(g_fe.items);
    // The series (doc 102 1.1): the game keeps the points in the menu scenario's racers (+0xD8 the points before the
    // race, +0xDA after: GPVSLeaderboardTotal reads them); its first race starts them at 0, the next ones keep them.
    settings.RaceNumber().Set(static_cast<uint8_t>(std::min<uint32_t>(g_fe.seriesRaces, 255)));
    if (g_fe.seriesRaces == 0) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t racer = menu.Player(r).Address();
            Memory::Write16(racer + 0xD8, 0);
            Memory::Write16(racer + 0xDA, 0);
        }
    }
    settings.LapCount().Set(3);
    settings.ModeFlags().Set((g_fe.teams ? mkw::Settings::kModeFlagTeams : 0u) |
                             (!battle && g_fe.cls == 3 ? mkw::Settings::kModeFlagMirror : 0u));
}

// SectionPad slots 1-4 as Controller Registration leaves them: the GameCube port's id, current and new, and the
// port's controller in the slot's holder (Input::Manager::ConnectController's attach, boot_race.cpp). The holders
// are reset when a section starts, so this runs every frame of our race (as boot_race.cpp's SectionPad::Update).
void SetPadSlots(CpuContext* ctx) {
    const uint32_t mgr = Memory::Read32(MKW_ADDR(kSectionMgrInstance));
    const uint32_t input = Memory::Read32(MKW_ADDR(kInputManagerInstance));
    if (!IsGuestPointer(mgr) || !IsGuestPointer(input)) {
        return;
    }
    const uint32_t locals = std::min<uint32_t>(g_fe.players, kNativeLocals);
    const CpuContext saved = *ctx;
    for (uint32_t slot = 0; slot < locals; ++slot) {
        const uint32_t id = (slot + 1) << 8 | 0x24; // a GameCube pad on port slot + 1
        const uint32_t holder = input + 4 + slot * 236, controller = input + 0x3BA0 + slot * 176;
        if (Memory::Read32(holder + 8) != controller) {
            ctx->gpr[3] = holder;
            ctx->gpr[4] = controller;
            ctx->gpr[5] = 0;
            MKW_GUEST_FUNC(80521554)(ctx); // RealControllerHolder::SetController
            Memory::Write32(holder + 12, Memory::Read32(holder + 4));
            ctx->gpr[3] = holder + 200;
            ctx->gpr[4] = Memory::Read32(holder + 4);
            MKW_GUEST_FUNC(80522364)(ctx);
        }
        if (Memory::Read32(mgr + kSectionPadSlots + 4 + slot * 16) != id) {
            ctx->gpr[3] = mgr + kSectionPadSlots;
            ctx->gpr[4] = slot;
            ctx->gpr[5] = id;
            MKW_GUEST_FUNC(8061B490)(ctx); // SectionPad::SetID
        }
        Memory::Write32(mgr + kSectionPadSlots + 4 + slot * 16 + 4, id); // (the new id too: the holder is handed out)
    }
    *ctx = saved;
}

void SetMenuState() {
    EightViewFrontEndSetPlayers(g_fe.players);
    for (uint32_t i = 0; i < kExtraLocals; ++i) {
        g_extrasRegistered[i] = kNativeLocals + i < g_fe.players;
    }
    g_count.choice = g_fe.tvs >= 2 ? static_cast<int32_t>(kTwoScreensButton) : static_cast<int32_t>(1 - kTwoScreensButton);
    g_count.mode = false;
    g_screenSettings.chosen = g_fe.tvs >= 2;
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        g_screenSettings.display[p] = p < (g_fe.players + 1) / 2 ? 0 : 1; // an even split, in order
    }
}

// SectionMgr::SetNextSection(mgr, section, animation) then RequestSceneChange(mgr, delay, fade colour), as
// Menu::ChangeSectionById does with its button's delay (that needs a button; we have none).
void ChangeSection(CpuContext* ctx, uint32_t section) {
    const uint32_t mgr = Memory::Read32(MKW_ADDR(kSectionMgrInstance));
    if (!IsGuestPointer(mgr)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = mgr;
    ctx->gpr[4] = section;
    ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(80635A3C)(ctx); // (the original, not our hook below)
    ctx->gpr[3] = mgr;
    ctx->gpr[4] = 0;
    ctx->gpr[5] = 0xFF;
    MKW_GUEST_FUNC(80635AC8)(ctx);
    *ctx = saved;
}

void StartRace(CpuContext* ctx) {
    g_fe.players = std::clamp<uint32_t>(JoinedCount(), 2, kMaxLocals);
    g_fe.teams = g_fe.mode != 0;
    WriteScenario();
    SetMenuState();
    SetPadSlots(ctx);
    const uint32_t section = g_fe.mode >= 2 ? kSectionBattle4 : g_fe.teams ? kSectionTeamVs4 : kSectionVs4;
    ++g_fe.seriesRaces;
    g_fe.startAt = NowSeconds();
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
        RT_LOGF("eight-view", "front end: menu racers:%s%c", RacerList(racedata.Menu()).c_str(), 10);
    }
    RT_LOGF("eight-view", "front end: start: %u players, %u TV%s%s, course 0x%02X, section 0x%02X, race %u of %u (%.2f s on our page)%c",
            g_fe.players, g_fe.tvs, g_fe.tvs > 1 ? "s" : "", g_fe.teams ? ", teams" : "", g_fe.course, section,
            g_fe.seriesRaces, SeriesLength(), g_fe.startAt - g_fe.pageShownAt, 10);
    g_fe.racing = true;
    g_fe.leaving = true;
    g_fe.onPage = false;
    g_fe.raceFrames = 0;
    g_fe.endFrames = 0;
    g_fe.quitDone = false;
    ChangeSection(ctx, section);
}

// The lobby's cursor and values (doc 102 mockup 1). A press of port p (new buttons only); true for Start.
void Change(int step) {
    auto cycle = [step](uint32_t& v, uint32_t n) { v = (v + n + static_cast<uint32_t>(step + static_cast<int>(n))) % n; };
    switch (g_fe.focus) {
    case 4: cycle(g_fe.cls, 4); break;
    case 5: cycle(g_fe.cpu, 3); break;
    case 6: cycle(g_fe.items, 4); break;
    case 7: cycle(g_fe.races, 6); break;
    case 8: cycle(g_fe.courses, 3); break;
    case 9: g_fe.tvs = g_fe.tvs == 1 ? 2 : 1; break;
    default: break;
    }
}
void Move(uint16_t now) {
    uint32_t& f = g_fe.focus;
    if ((now & PAD_BUTTON_UP) != 0) {
        f = f == 2 || f == 3 ? f - 2 : f == 4 ? 2 : f >= 5 && f <= 10 ? f - 1 : f;
    } else if ((now & PAD_BUTTON_DOWN) != 0) {
        f = f <= 1 ? f + 2 : f <= 3 ? 4 : f < 10 ? f + 1 : f;
    } else if (f <= 3 && (now & (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)) != 0) {
        f ^= 1;
    } else if ((now & PAD_BUTTON_RIGHT) != 0) {
        Change(1);
    } else if ((now & PAD_BUTTON_LEFT) != 0) {
        Change(-1);
    }
}
bool LobbyPress(uint32_t port, uint16_t now) {
    const uint32_t bit = 1u << port;
    if ((g_fe.joined & bit) == 0) {
        if ((now & (PAD_BUTTON_A | PAD_BUTTON_START)) != 0) {
            g_fe.joined |= bit;
            RT_LOGF("eight-view", "front end: port %u joined (%u in)%c", port + 1, JoinedCount(), 10);
        }
        return false;
    }
    if ((now & PAD_BUTTON_B) != 0) {
        g_fe.joined &= ~bit;
        RT_LOGF("eight-view", "front end: port %u left (%u in)%c", port + 1, JoinedCount(), 10);
        return false;
    }
    if ((now & PAD_BUTTON_X) != 0) {
        g_fe.focus = 9;
    }
    Move(now);
    const bool start = (now & PAD_BUTTON_START) != 0 || ((now & PAD_BUTTON_A) != 0 && g_fe.focus == 10);
    if ((now & PAD_BUTTON_A) != 0) {
        if (g_fe.focus <= 3) {
            g_fe.mode = g_fe.focus;
        } else if (g_fe.focus >= 4 && g_fe.focus <= 9) {
            Change(1);
        }
    }
    if (start && JoinedCount() < 2) {
        g_fe.refused = 90;
        return false;
    }
    if (start) {
        ToCharacters();
    }
    return false;
}

void TakeClicks() {
    std::vector<Click> clicks;
    {
        const std::lock_guard<std::mutex> lock(g_clickMutex);
        clicks.swap(g_clicks);
    }
    for (const Click& c : clicks) {
        const uint32_t port = g_fe.mousePort;
        switch (c.kind) {
        case front_end::kClickMode: g_fe.focus = g_fe.mode = c.index; break;
        case front_end::kClickRuleLeft:
        case front_end::kClickRuleRight:
            g_fe.focus = c.index;
            Change(c.kind == front_end::kClickRuleRight ? 1 : -1);
            break;
        case front_end::kClickScreens: g_fe.focus = 9; Change(1); break;
        case front_end::kClickStart:
            if (JoinedCount() < 2) {
                g_fe.refused = 90;
            } else {
                ToCharacters();
            }
            break;
        case front_end::kClickCard:
            if (port < PAD_MAX_CONTROLLERS && g_fe.stage[port] != 2 && kCards[c.index].character != 0xFF) {
                g_fe.card[port] = c.index;
                g_fe.stage[port] = 1;
            }
            break;
        case front_end::kClickBox: g_fe.mousePort = c.index; break;
        case front_end::kClickVehicleLeft:
        case front_end::kClickVehicleRight:
            g_fe.mousePort = c.index;
            if (g_fe.stage[c.index] == 1) {
                g_fe.slot[c.index] = (g_fe.slot[c.index] + (c.kind == front_end::kClickVehicleRight ? 1 : 11)) % 12;
            }
            break;
        case front_end::kClickVehicle:
            g_fe.mousePort = c.index;
            g_fe.stage[c.index] = g_fe.stage[c.index] == 1 ? 2 : g_fe.stage[c.index] == 2 ? 1 : 0;
            break;
        case front_end::kClickBack: g_fe.screen = 0; break;
        case front_end::kClickCup: g_fe.cup = c.index % 8; g_fe.courseRow = 0; g_fe.vote.fill(-1); break;
        case front_end::kClickCourse:
            g_fe.courseRow = c.index % 4;
            g_fe.course = kCups[g_fe.cup][g_fe.courseRow];
            g_fe.startWanted = true;
            break;
        default: break;
        }
    }
}

bool RaceEnded() {
    // Raceinfo's stage (+0x28): 4 the race is over for everyone (the results).
    const uint32_t raceinfo = Memory::Read32(MKW_ADDR(kRaceinfoInstance));
    return IsGuestPointer(raceinfo) && Memory::Read32(raceinfo + 0x28) >= 4;
}
// The game's pages under ours: every control of every page on the section's stack is hidden, but the backdrop's
// (pages in kKeepPages: the menus' background and the top and bottom bands), so our page sits on the game's own
// backdrop. Each frame while our page is up (a page re-shows its controls as it animates). The first time each page
// is seen, its controls are logged (their root panes are all "RootPane", so pages are told apart by id).
constexpr std::array<uint32_t, 2> kKeepPages{92, 94};
std::string RootName(uint32_t control) {
    const uint32_t root = Memory::Read32(control + 0xBC);
    if (!IsGuestPointer(root)) {
        return {};
    }
    char name[17] = {};
    for (uint32_t i = 0; i < 16; ++i) {
        name[i] = static_cast<char>(Memory::Read8(root + 0xBC + i));
    }
    return name;
}
bool KeptPage(uint32_t id) { return std::find(kKeepPages.begin(), kKeepPages.end(), id) != kKeepPages.end(); }
// Diagnostic (doc 102 phase 1, the font question): the font objects of a page's text panes, once per page. A pane
// whose +0xE4 points at an object whose +0x10 is an RFNT / RFNU file is a TextBox drawing with that ResFont.
void LogPaneFonts(uint32_t pane, uint32_t depth, std::string& out) {
    if (!IsGuestPointer(pane) || depth > 12) {
        return;
    }
    char name[17] = {};
    for (uint32_t i = 0; i < 16; ++i) {
        name[i] = static_cast<char>(Memory::Read8(pane + 0xBC + i));
    }
    const uint32_t font = Memory::Read32(pane + 0xE4);
    if (IsGuestPointer(font)) {
        const uint32_t vt = Memory::Read32(font), file = Memory::Read32(font + 0x10);
        const uint32_t magic = IsGuestPointer(file) ? Memory::Read32(file) : 0;
        if (magic == 0x52464E54u || magic == 0x52464E55u) {
            // FINF at +0x10: the glyph block (TGLP) pointer at FINF+0x10 (relocated), cell w/h its first bytes.
            const uint32_t tglp = Memory::Read32(file + 0x10 + 0x10);
            const uint32_t cw = IsGuestPointer(tglp) ? Memory::Read8(tglp) : 0, ch = IsGuestPointer(tglp) ? Memory::Read8(tglp + 1) : 0;
            const uint32_t sheets = IsGuestPointer(tglp) ? Memory::Read16(tglp + 8) : 0;
            char line[160];
            std::snprintf(line, sizeof(line), " %s: font %08X vt %08X file %08X cells %ux%u sheets %u;", name, font, vt, file, cw, ch, sheets);
            out += line;
        } else if (IsGuestPointer(vt) && vt >= 0x80200000u && vt < 0x80500000u) {
            char line[120];
            std::snprintf(line, sizeof(line), " %s: font? %08X vt %08X (+0x10 %08X);", name, font, vt, file);
            out += line;
        }
    }
    const uint32_t count = Memory::Read32(pane + 0x10);
    uint32_t node = Memory::Read32(pane + 0x14);
    for (uint32_t i = 0; i < count && i < 64 && IsGuestPointer(node) && node != pane + 0x14; ++i) {
        LogPaneFonts(node - 4, depth + 1, out);
        node = Memory::Read32(node);
    }
}

void HideGamePages() {
    static std::vector<uint32_t> s_logged;
    const uint32_t section = mkw::SectionMgr::Get().Section().Address();
    if (!IsGuestPointer(section)) {
        return;
    }
    const uint32_t depth = Memory::Read32(section + 892);
    for (uint32_t d = 0; d < depth && d < 10; ++d) {
        const uint32_t page = Memory::Read32(section + 852 + d * 4);
        if (!IsGuestPointer(page)) {
            continue;
        }
        const uint32_t data = Memory::Read32(page + 36), count = Memory::Read32(page + 36 + 0x10);
        if (!IsGuestPointer(data) || count > 256) {
            continue;
        }
        const bool log = std::find(s_logged.begin(), s_logged.end(), page) == s_logged.end();
        const bool keepPage = KeptPage(Memory::Read32(page + 4));
        std::string names;
        for (uint32_t i = 0; i < count; ++i) {
            const uint32_t control = Memory::Read32(data + i * 4);
            if (!IsGuestPointer(control)) {
                continue;
            }
            const std::string name = RootName(control);
            const bool keep = keepPage;
            if (!keep) {
                mkw::ui::UIControl(control).Hidden().Set(1);
            }
            if (log) {
                names += (keep ? " [" : " ") + (name.empty() ? std::string("?") : name) + (keep ? "]" : "");
            }
        }
        if (log && keepPage) {
            std::string fonts;
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t control = Memory::Read32(data + i * 4);
                if (IsGuestPointer(control)) {
                    LogPaneFonts(Memory::Read32(control + 0xBC), 0, fonts);
                }
            }
            RT_LOGF("front-end", "fonts on page %u:%s%c", Memory::Read32(page + 4), fonts.c_str(), 10);
        }
        if (log) {
            s_logged.push_back(page);
            RT_LOGF("front-end", "game page %u under ours (stack %u): %u controls:%s (in [] kept)%c", Memory::Read32(page + 4), d,
                    count, names.c_str(), 10);
        }
    }
}

// Test switch MKW_TEST_SECTION_TIMES=1 (front end on or off): the wall time at each section change and race stage,
// for timing the game's menus against ours (doc 102 phase 0).
void LogSectionTimes(uint32_t section) {
    static const bool on = EnvSwitches::Get("MKW_TEST_SECTION_TIMES") != nullptr;
    if (!on) {
        return;
    }
    static uint32_t lastSection = 0xFFFFFFFFu, lastStage = 0xFFFFFFFFu;
    static const double t0 = NowSeconds();
    const uint32_t raceinfo = Memory::Read32(MKW_ADDR(kRaceinfoInstance));
    const uint32_t stage = IsRaceSection(section) && IsGuestPointer(raceinfo) ? Memory::Read32(raceinfo + 0x28) : 0xFFFFFFFFu;
    if (section != lastSection || stage != lastStage) {
        RT_LOGF("eight-view", "section times: %.2f s: section 0x%02X, race stage %d%c", NowSeconds() - t0, section,
                stage == 0xFFFFFFFFu ? -1 : static_cast<int>(stage), 10);
        lastSection = section;
        lastStage = stage;
    }
}
} // namespace

// The pad read (menu_texts.part.h EightViewRouteRead, last): our page's input, taken from the game's pages.
void EightViewFrontEndRead(PADStatus* statuses) {
    LogSectionTimes(CurrentSection());
    if (!FrontEndOn()) {
        return;
    }
    const uint32_t section = CurrentSection();
    CpuContext* ctx = TryGetCpuContext();
    if (g_fe.testStart > 0) {
        // Test: ports 1-N (up to 4) read as connected, as the menu boot's port 1 (headless has no pads there).
        for (uint32_t p = 0; p < std::min<uint32_t>(g_fe.players, kNativeLocals); ++p) {
            statuses[p].err = PAD_ERR_NONE;
        }
    }
    if (g_fe.leaving) {
        if (section != kSectionMultiMenus) {
            g_fe.leaving = false;
        } else {
            for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
                statuses[p].button = 0;
            }
            return;
        }
    }
    if (section == kSectionMultiMenus) {
        if (!g_fe.onPage) {
            g_fe.onPage = true;
            g_fe.pageFrames = 0;
            g_fe.pageShownAt = NowSeconds();
            ++g_fe.visits;
            RT_LOGF("eight-view", "front end: our page (visit %u)%s%c", g_fe.visits,
                    g_fe.racing ? ", back from the race" : "", 10);
            if (g_fe.racing && g_fe.endFrames > 0) {
                RT_LOGF("eight-view", "front end: back on our page %.2f s after the race ended (or Quit)%c",
                        NowSeconds() - g_fe.endAt, 10);
            }
            // Back from a race: the next one (Courses, or straight on), or the Lobby at the series' end or after a Quit.
            g_fe.screen = 0;
            if (g_fe.racing && g_fe.backReason == 1 && g_fe.seriesRaces < SeriesLength()) {
                if (g_fe.courses == 0) {
                    ToCourses();
                } else {
                    g_fe.nextNow = true;
                }
            } else if (g_fe.racing) {
                RT_LOGF("eight-view", "front end: %s; the lobby%c", g_fe.backReason == 1 ? "the series is over" : "quit", 10);
                g_fe.seriesRaces = 0;
            }
            g_fe.racing = false;
            g_fe.backReason = 0;
        }
        ++g_fe.pageFrames;
        HideGamePages();
        // Test captures (MKW_TEST_FRONT_END with MKW_CAPTURE_DIR): our page, before the start and when back.
        if (g_fe.testStart > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr &&
            g_fe.pageFrames == (g_fe.visits == 1 ? std::max<uint32_t>(g_fe.testStart, 12) - 10 : 2u)) {
            FrameCaptureNamed(g_fe.visits == 1 ? "fe-page" : "fe-page-back");
        }
        bool press = false;
        if (g_fe.testStart > 0 && g_fe.pageFrames == 1) {
            g_fe.joined = (1u << g_fe.players) - 1u; // test: players 1-N in
        }
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            const uint16_t held = statuses[p].err == PAD_ERR_NONE ? statuses[p].button : 0;
            const uint16_t now = static_cast<uint16_t>(held & ~g_fe.last[p]);
            g_fe.last[p] = held;
            if (now == 0 || g_fe.pageFrames <= 30) {
                continue;
            }
            if (g_fe.screen == 0) {
                press |= LobbyPress(p, now);
            } else if ((g_fe.joined >> p & 1u) != 0) {
                if (g_fe.screen == 1) {
                    CharsStep(p, now);
                } else {
                    CoursesStep(p, now);
                }
            }
        }
        TakeClicks();
        if (g_fe.refused > 0) {
            --g_fe.refused;
        }
        // The game's pages underneath get nothing (our page has the input).
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            statuses[p].button = 0;
            statuses[p].stickX = statuses[p].stickY = statuses[p].substickX = statuses[p].substickY = 0;
            statuses[p].triggerL = statuses[p].triggerR = 0;
        }
        // Test: on to Characters & Vehicles with a mix of stages (as mockup 2), a picture, then everyone done.
        if (g_fe.testStart > 0 && g_fe.visits == 1) {
            if (g_fe.pageFrames == g_fe.testStart) {
                ToCharacters();
                for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
                    g_fe.stage[p] = p % 3 == 0 ? 2 : p % 3 == 1 ? 1 : 0;
                    g_fe.slot[p] = p % 12;
                }
            }
            if (g_fe.pageFrames == g_fe.testStart + 45 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-chars");
            }
            if (g_fe.pageFrames == g_fe.testStart + 50) {
                g_fe.stage.fill(2);
            }
        }
        g_fe.allDone = g_fe.screen == 1 && AllDone() ? g_fe.allDone + 1 : 0;
        if (g_fe.allDone == 40) {
            AfterPicks();
        }
        ++g_fe.screenFrames;
        // Test: the course page (Choose), a picture, then the test's course.
        if (g_fe.testStart > 0 && g_fe.screen == 2 && g_fe.seriesRaces == 0) {
            if (g_fe.screenFrames == 30 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-courses");
            }
            if (g_fe.screenFrames == 40) {
                g_fe.startWanted = true; // (g_fe.course: MKW_FRONT_END_COURSE)
            }
        }
        if (g_fe.nextNow && g_fe.pageFrames == 20) {
            g_fe.nextNow = false;
            AfterPicks();
        }
        (void)press;
        if (g_fe.startWanted) {
            g_fe.startWanted = false;
            if (ctx != nullptr) {
                StartRace(ctx);
            }
        }
        return;
    }
    g_fe.onPage = false;
    if (!g_fe.racing || !IsRaceSection(section)) {
        return;
    }
    ++g_fe.raceFrames;
    if (g_fe.raceFrames == 120) {
        if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
            RT_LOGF("eight-view", "front end: race racers:%s%c", RacerList(racedata.Race()).c_str(), 10);
        }
    }
    if (g_fe.testStart > 0 && g_fe.raceFrames == 420 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed("fe-race");
    }
    if (ctx != nullptr) {
        SetPadSlots(ctx);
    }
    if (RaceEnded()) {
        if (g_fe.endFrames++ == 0) {
            g_fe.endAt = NowSeconds();
        }
    }
    // Test: through the results with A (the game's own way out), or Quit as the pause page's Quit.
    if (g_fe.testBack == 1 && g_fe.endFrames > 0 && g_fe.endFrames % 90 == 0) {
        statuses[0].err = PAD_ERR_NONE;
        statuses[0].button |= PAD_BUTTON_A;
    }
    if (g_fe.testBack == 2 && !g_fe.quitDone && g_fe.raceFrames == 300 && ctx != nullptr) {
        g_fe.quitDone = true;
        RT_LOGF("eight-view", "front end: test: Quit (as the pause page's Quit: the menus' section)%c", 10);
        g_fe.endFrames = 1;
        g_fe.endAt = NowSeconds();
        ChangeSection(ctx, kSectionMultiMenus);
    }
}

// SectionMgr::SetNextSection(mgr, section, animation): out of a race we started, back to our page.
extern "C" void SectionMgr_SetNextSection_80635a3c(CpuContext* ctx) {
    if (FrontEndOn()) {
        const uint32_t from = CurrentSection();
        const uint32_t to = ctx->gpr[4];
        if (g_fe.racing && IsRaceSection(from) && !IsRaceSection(to) && to != kSectionMultiMenus) {
            g_fe.backReason = RaceEnded() ? 1 : 2;
            RT_LOGF("eight-view", "front end: section 0x%02X -> 0x%02X asked (%s); our page (0x%02X) instead%c", from, to,
                    g_fe.backReason == 1 ? "race over" : "left mid-race", kSectionMultiMenus, 10);
            ctx->gpr[4] = kSectionMultiMenus;
        } else {
            RT_LOGF("eight-view", "front end: section 0x%02X -> 0x%02X%c", from, to, 10);
        }
    }
    MKW_GUEST_NEXT(80635A3C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80635A3C, SectionMgr_SetNextSection_80635a3c, "SectionMgr_SetNextSection_80635a3c");

namespace front_end {
bool Active() { return FrontEndOn() && g_fe.onPage; }
void Start() { g_fe.startWanted = true; }
uint32_t& Players() { return g_fe.players; }
uint32_t& Tvs() { return g_fe.tvs; }
bool& Teams() { return g_fe.teams; }
uint32_t& Course() { return g_fe.course; }
uint32_t Joined() { return g_fe.joined; }
uint32_t Focus() { return g_fe.focus; }
uint32_t Mode() { return g_fe.mode; }
std::array<uint32_t, 5> Rules() { return {g_fe.cls, g_fe.cpu, g_fe.items, g_fe.races, g_fe.courses}; }
bool Refused() { return g_fe.refused > 0; }
uint32_t Screen() { return g_fe.screen; }
uint32_t CardOf(uint32_t port) { return g_fe.card[port]; }
uint32_t StageOf(uint32_t port) { return g_fe.stage[port]; }
uint32_t VehicleOf(uint32_t port) { return PortVehicle(port); }
uint32_t MousePort() { return g_fe.mousePort; }
uint32_t Cup() { return g_fe.cup; }
uint32_t CourseRow() { return g_fe.courseRow; }
uint32_t CupCourse(uint32_t cup, uint32_t row) { return kCups[cup % 8][row % 4]; }
int32_t VoteOf(uint32_t port) { return g_fe.vote[port]; }
uint32_t PickerPort() { return Picker(); }
uint32_t SeriesRace() { return g_fe.seriesRaces + 1; }
uint32_t SeriesRaces() { return SeriesLength(); }
void Clicked(int kind, uint32_t index) {
    const std::lock_guard<std::mutex> lock(g_clickMutex);
    g_clicks.push_back({kind, index});
}
// Player p's TV (0 or 1): Screen Settings' even split, in order of the joined ports.
uint32_t Tv(uint32_t port) {
    const uint32_t rank = static_cast<uint32_t>(std::popcount(g_fe.joined & ((1u << port) - 1u)));
    return g_fe.tvs >= 2 && rank >= (JoinedCount() + 1) / 2 ? 1u : 0u;
}
} // namespace front_end
