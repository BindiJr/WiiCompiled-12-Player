// Part of eight_view_menu.cpp: our own front end (phase 1, docs/8-player/102-own-front-end-study.md). Included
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
//   1. the lobby (the game's Rules page's rows): A on a controller joins (B leaves); any joined player moves the one
//      cursor up and down the rows (Mode, Class, CPU, Items, Courses, Races, Screens, Start), left / right picks;
//   2. Characters & Vehicles: everyone at once: a character (cursor on the cards), a vehicle, then the drift
//      (Modern / Classic, the game's drift page as a step: Modern is the Simple controls); when all are done,
//   3. Courses (Courses: Choose; doc 102 section 8.2): all 32 courses at once (8 cups as rows of 4, each playing its
//      band of the cup's movie); every player moves a cursor of their own, A votes (B takes it back), Y votes at
//      random; when everyone has voted, one vote is drawn (the game's online vote); In order / Random skip it. The race count (Races) makes a series: the points are zeroed
//      at its first race and kept after; after each finished race our page comes back on Courses (or the next race
//      starts by itself), and at the series' end or after a Quit, on the lobby.
// The mouse acts for the last-clicked player box (player 1 on the other pages).
// Test switch MKW_TEST_FRONT_END=<frames>: players 1-N in, on to the picks after that many frames on the lobby
// (a mix of stages, then all done), the course page, then the course of MKW_FRONT_END_COURSE; with
// MKW_CAPTURE_DIR, pictures of each page (fe-page, fe-chars, fe-courses), the race and the way back.
// MKW_TEST_FRONT_END_HOLD=<frames> (default 50): how long the test holds Characters & Vehicles (a mix of stages) and
// Courses (a mix of votes) before moving on, for pictures of the shown window (and the lobby that much longer past 50).
// MKW_TEST_FRONT_END_BACK=end|quit: after the race ends, A presses on port 1 every 1.5 s through the game's results
// (end), or Quit as the pause page's Quit does (quit, 5 s in).
// MKW_FRONT_END_PLAYERS (2-12, default 12), MKW_FRONT_END_TVS (1-2, default 2 at 9+ players), MKW_FRONT_END_TEAMS=1.
#include <functional>

#include "../../front_end_pointer.h"
#include "page_change.h"
#include "../../front_end_profiles.h"
#include "../cup_twist.h"
#include "cup_night.h"
#include "cup_score.h"
#include "group_lead.h"
#include "pick_countdown.h"
#include "players_page.h"
#include "../../player_stats_reader.h"

#include <chrono>
#include <map>
#include <mutex>

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_keyboard.h>

void EightViewFrontEndSetPlayers(uint32_t players); // main_menu.part.h
bool EightViewResultsStrip();                       // results_music.part.h
void FrameCaptureNamed(const char* name);           // frame_capture.cpp
namespace front_end {
void Start(); // below (the page's Start)
bool CoverOn();
// The page's mouse clicks (front_end_page.cpp): what was clicked and its index (an option: row * 8 + option; a
// row for its arrows; a card; or the player row's port).
enum : int {
    kClickOption, kClickRuleLeft, kClickRuleRight, kClickStart, kClickCard, kClickBox, kClickVehicleLeft,
    kClickVehicleRight, kClickVehicle, kClickDriftLeft, kClickDriftRight, kClickDrift, kClickBack, kClickCup, kClickCourse,
    kClickRules, kClickCupOver, kClickPlayers, kClickPlayerCard, kClickPlayerFlip, kClickPlayerButton,
    kClickVehicleSlot, // (port * 16 + slot)
    kClickEnd, kClickAsk, kClickRandomTeams, kClickAddress
};
void Clicked(int kind, uint32_t index);
uint32_t Tv(uint32_t port); // below
bool Active();               // below
// The page's character grid's columns on each TV (6: the 6-wide grid, doc 106; 12: MKW_FRONT_END_CARDS's 2 rows), for the
// cursor's up, down, left and right to follow what is drawn.
std::array<uint32_t, 2> g_cardColumns{6, 6};
void SetCardColumns(uint32_t tv, uint32_t columns) { g_cardColumns[tv % 2] = columns; }
// 2 to 4 players (doc 119): the 12 vehicles all shown, this many a row, so the vehicle step goes up and down too; 0 with
// more players, one vehicle at a time.
std::array<uint32_t, 2> g_vehicleColumns{}; // (a TV's)
void SetVehicleColumns(uint32_t tv, uint32_t columns) { g_vehicleColumns[tv % 2] = columns; }
// The 12-wide grid's order (the user's pick, Double Dash's roster): pairs in columns, the first above the second
// (Mario / Luigi, Peach / Daisy, Yoshi / Birdo, Toad / Toadette, the babies, Koopa / Dry Bones, Donkey / Diddy Kong,
// Bowser / Bowser Jr., Wario / Waluigi, Rosalina / King Boo, Funky Kong / Dry Bowser). Card indices (kCards) by
// place, row by row.
constexpr std::array<uint8_t, 26> kPairOrder{8, 10, 12, 4, 0, 2, 6, 18, 19, 16, 21, 22,
                                             9, 11, 13, 5, 1, 3, 7, 14, 15, 17, 20, 23,
                                             24, 25}; // (the Mii outfit cards, doc 106: a third row of two)
// A card's place in the grid (the 12-wide grid's pairs, 13 wide the same with a Mii outfit at each row's end (4:3,
// doc 113), or the cards' own order), and the card in a place.
uint32_t CardAt(uint32_t place, uint32_t columns) {
    if (columns == 13) place = place % 13 == 12 ? 24 + place / 13 : place / 13 * 12 + place % 13;
    return columns >= 12 && place < kPairOrder.size() ? kPairOrder[place] : place;
}
uint32_t CardPlace(uint32_t card, uint32_t columns) {
    if (columns < 12) return card;
    for (uint32_t i = 0; i < kPairOrder.size(); ++i) {
        if (CardAt(i, columns) == card) return i;
    }
    return card;
}
// The course page a cup a row (4:3, doc 113) on each TV: left and right then go along the cup, up and down to the next.
std::array<bool, 2> g_courseRows{};
void SetCourseRows(uint32_t tv, bool rows) { g_courseRows[tv % 2] = rows; }
// The votes in the players' order, not the order cast (32:9's panels, the cards), for the draw's number. (The light goes round in the players' order everywhere.)
bool g_votesByPort = false;
void SetVotesByPort(bool on) { g_votesByPort = on; }
} // namespace front_end
extern "C" void OSRestart_HLE(uint32_t resetCode); // hle/os/os_exit.cpp
extern "C" void RealControllerHolder_SetDriftType_80520f2c(CpuContext* ctx); // race_input.part.h's hook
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
    int32_t backModel = -1; // the background model asked for (ShowBackModel) on this visit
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
    // The lobby (doc 102 redo mockup 1: the game's Rules page). Joining: A on a port not in yet; B leaves. The
    // leader moves the one cursor over the rows (kRow*); left / right picks in the row.
    uint32_t joined = 0; // bit per pad port (port p is player p + 1)
    uint32_t joinOnArrival = 0; // ports joined as our page comes up (the title's A: title_hand_off.cpp)
    uint32_t focus = 0;  // the row
    uint32_t mode = 0;   // 0 VS, 1 Team VS, 2 Balloon Battle, 3 Coin Runners
    uint32_t cls = 2;    // 0 50cc, 1 100cc, 2 150cc, 3 Mirror
    uint32_t cpu = 1;    // 0 Easy, 1 Normal, 2 Hard, 3 None (no CPU racers)
    uint32_t items = 0;  // 0 Balanced, 1 Aggressive, 2 Strategic, 3 None
    uint32_t races = 2;  // index into kRaceCounts
    uint32_t courses = 0; // 0 Choose, 1 Random, 2 In order (the game's order)
    uint32_t twist = 1;   // the cup twist (doc 115): 0 Off, 1 Random, 2-6 the five by name
    uint32_t battleCpu = 1, battleItems = 0; // battle's own picks of those two rows (values as `cpu` and `items`)
    std::array<uint16_t, PAD_MAX_CONTROLLERS> last{};
    uint32_t refused = 0; // frames left of the "2 players or more" flash
    // Quick start (doc 40 row 4c, the user's mockup): the lobby opens on Join (A to be in, last time's rules shown,
    // Go or Change rules); the rules rows only after Change rules (B back). The rules stay as last set.
    bool rulesOpen = false;
    uint32_t joinedAt = 0;  // the page frame of the last join: Go waits a moment after it (one player's A, A
                            // doesn't start before the others are in)
    // A joined player's controller gone (PadWait): the page waits, as the game's own window (Common.bmg 9900), until
    // A on it (or on a spare controller, which takes the place). Per port: the pad was there since joining, and the
    // reads in a row without it; the port waited for (-1 none) and the frames it has been up.
    uint32_t seen = 0;
    std::array<uint32_t, PAD_MAX_CONTROLLERS> goneFor{};
    int32_t waitPort = -1;
    uint32_t waitFrames = 0;
    // Characters & Vehicles (doc 102 redo mockup 2): everyone at once. Per port: the card their cursor is on
    // (kCards), their stage (kStage*), vehicle slot (0-5 karts, 6-11 bikes) and drift (0 Modern, 1 Classic).
    uint32_t screen = 0; // 0 the lobby, 1 Characters & Vehicles, 2 Courses, 3 Teams, 4 Screens, 5-8 the cup's pages (kScreen*)
    std::array<uint32_t, PAD_MAX_CONTROLLERS> card{8, 9, 10, 12, 11, 4, 0, 5, 19, 18, 16, 22};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> stage{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> slot{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> drift{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    uint32_t allDone = 0;   // frames everyone has been done (the race starts after a moment)
    uint32_t testCharsAt = 0; // the test: the page frame Characters & Vehicles came up (its timed steps count from it)
    // Teams and Screens (front-end-2, the user's mockups): each player's box in a panel, Red / Blue or TV 1 / TV 2.
    // Per port: the team (0 red, 1 blue) and the TV (0, 1); A picks (ready: the bit), as the game's team page, which
    // lets a box hover anywhere and refuses the pick when the panel is full. The joined set each was made for (other
    // joins: the even split again).
    std::array<uint32_t, PAD_MAX_CONTROLLERS> team{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> tvOf{};
    uint32_t ready = 0;
    uint32_t teamsFor = 0, tvsFor = 0;
    uint32_t mousePort = 0; // the mouse acts for the player box it last clicked
    // Courses (doc 102 section 8.2): every player's cursor (cup * 4 + course) and vote (the same, -1 none), the
    // vote's place in the order (1 first, 0 none). When all are in, the roulette: the port whose vote is drawn, the
    // light's hops down the vote list (the game's online vote) and the frames to the next, then the frames left
    // until the race starts.
    std::array<uint32_t, PAD_MAX_CONTROLLERS> cursor{};
    std::array<int32_t, PAD_MAX_CONTROLLERS> vote{};
    std::array<uint32_t, PAD_MAX_CONTROLLERS> voteOrder{};
    std::array<bool, PAD_MAX_CONTROLLERS> clockVote{}; // the vote was the pick countdown's, not theirs (as good as its vote)
    uint32_t votes = 0;
    int32_t drawn = -1;
    std::array<uint32_t, PAD_MAX_CONTROLLERS> voteRows{}; // the players in the order the roulette goes round them
    bool roulette = false, decided = false;
    bool oneCourse = false; // every vote for the same course: no draw, that course at once (voters 0: no light)
    uint32_t voters = 0, hop = 0, hops = 0, hopIn = 0, decideIn = 0;
    float rPos = 0.0f, rSpeed = 0.0f; // the roulette's light: its place down the list (rows) and speed (rows a frame)
    uint32_t screenFrames = 0;
    // The series: races started in it (0 = none yet: the next start zeroes the points), why we came back.
    uint32_t seriesRaces = 0;
    bool fromPicks = false; // Courses came after the picks (player 1's B goes back to them), not after a race (anyone's: Join)
    std::array<uint32_t, PAD_MAX_CONTROLLERS> tookBack{}; // the Courses frame + 1 each took their vote back (0 not)
    int backReason = 0; // 1 the race finished (results), 2 left before the end (Quit from pause)
    // The pads as the game's menus read them (menu_extra_players.part.h ReadExtraStep): the D-pad if any of it
    // is down, else the stick (past 40, held while past 30); a held direction moves at once, then every 15.
    std::array<uint32_t, PAD_MAX_CONTROLLERS> dirs{};   // direction bits held: 1 up, 2 down, 4 right, 8 left
    std::array<uint32_t, PAD_MAX_CONTROLLERS> dirFor{}; // frames held (0 none)
    // The game's menu sounds asked for this frame (played after the input, a few frames apart: see Sfx).
    struct Sound {
        uint32_t id;   // the sound archive's id, or kVoice | kind (the character's voice)
        uint32_t port;
        int32_t step;  // a pick's place in the order of picking (the OK sound's note), -1 none
    };
    std::vector<Sound> sounds;
    std::array<uint32_t, 256> soundAt{}; // the frame each sound id last played (+1)
    uint32_t voiceAt = 0, frame = 0;
    // The page change, as the game's pages make it (doc 108 fix 1): a page change chosen with A waits for the
    // button's OK animation (Menu::LoadNextPageWithDelayById, the button's delay), and no press counts until the new
    // page is in (the game's pages take no input while they animate in or out). nextIn: frames to the change
    // (g_feNext); hold: frames presses are still dropped; shownScreen: the page the hold was last set for.
    uint32_t nextIn = 0, hold = 0;
    int32_t shownScreen = -1;
    // Each player's last arrow press on Characters & Vehicles (the vehicle's left / right, a Mii being chosen): a count
    // times 2, plus 1 for right; the page lights that arrow (front_end_page.cpp, doc 108 fix 5).
    std::array<uint32_t, PAD_MAX_CONTROLLERS> arrowPress{};
};
FrontEnd g_fe;
std::function<void()> g_feNext; // the page change waiting for the OK animation (nextIn)
// The lobby's rows, top to bottom.
enum : uint32_t { kRowMode, kRowClass, kRowCpu, kRowItems, kRowCourses, kRowRaces, kRowTwist, kRowScreens, kRowStart, kRows };
// The pages (g_fe.screen).
enum : uint32_t { kScreenLobby, kScreenChars, kScreenCourses, kScreenTeams, kScreenTvs, kScreenTwist, kScreenStandings, kScreenCupOver, kScreenSudden, kScreenAddress = 10 /* (9: the page's Rules) */, kScreenGlobe, kScreenHomes };
constexpr uint32_t kSectionMainMenu = 0x41; // (title_hand_off.cpp)
// A player's steps on Characters & Vehicles.
enum : uint32_t { kStageCharacter, kStageVehicle, kStageDrift, kStageDone };
constexpr uint32_t kCpuNone = 3;
constexpr uint32_t kCoursesChoose = 0, kCoursesRandom = 1, kCoursesInOrder = 2;

// The game's menu sounds (ids in its sound archive, revo_kart.brsar), as its own pages play them:
constexpr uint32_t kSndMove = 7;     // SE_UI_BTN_IN: a button's cursor-on (PushButton::HandleSelect; the character
                                     // grid, the drift and team buttons, menu_*_select.part.h)
constexpr uint32_t kSndOk = 8;       // SE_UI_BTN_OK: a button's click (+592), the vehicle's click, the OK
constexpr uint32_t kSndBack = 6;     // SE_UI_PAGE_PREV: B, everywhere in the menus
constexpr uint32_t kSndCant = 14;    // SE_UI_TAB_OK_NONE: the dull "nothing to confirm" (a full team)
constexpr uint32_t kSndRowIn = 9;    // SE_UI_RADIO_IN: the Rules page's rows (radio buttons)
constexpr uint32_t kSndOptIn = 10;   // SE_UI_RADIO_OPT_IN: an option in a row
constexpr uint32_t kSndRowOk = 11;   // SE_UI_RADIO_OK
constexpr uint32_t kSndUdIn = 15;    // SE_UI_UD_IN: an up-down control (Race Count)
constexpr uint32_t kSndLeft = 17, kSndRight = 18; // SE_UI_UD_LEFT / RIGHT: UpDownControl::HandleLeft/RightPress
constexpr uint32_t kSndJoin = 32;    // SE_UI_CTRL_ON: a controller joins (the connect screen); also the reconnect
                                     // window's controller coming back (RecognizePad, heard in a race's drop)
constexpr uint32_t kSndPadWinOpen = 30;  // the reconnect window opening (RecognizePad: a race's drop plays 30, then the
constexpr uint32_t kSndPadWinClose = 31; // race's pause 211; A closes it with 31, then the unpause 212)
constexpr uint32_t kSndVote = 68;    // SE_UI_CRS_VOTE: a course vote (the online vote)
constexpr uint32_t kSndHop = 69;     // SE_UI_CRS_ROULETTE: the online vote's light moving to the next vote
constexpr uint32_t kSndDecide = 70;  // SE_UI_CRS_ROULETTE_DECIDE: the light stops on the drawn vote
constexpr uint32_t kSndCount = 65, kSndCountLast = 66, kSndCountZero = 67; // the online pages' countdown: a second gone (to 3),
                                     // the last three, zero (CountDownTimerControl::OnUpdate, USA 0x805BB114)
constexpr uint32_t kVoice = 0x10000; // | kind: the character's voice (PlayPickVoice: 0 character, 1 vehicle)
// The minimum frames between two plays of one sound, and between two voices: with 12 players moving at once one
// click stands for the frame's moves, and the voices don't pile up.
constexpr uint32_t kSoundGap = 3, kVoiceGap = 8;

void Sfx(uint32_t id, uint32_t port, int32_t step = -1) { g_fe.sounds.push_back({id, port, step}); }
// The OK sound's note by the order of picking (as the game's pick pages, PickSoundNote): how many others have
// already passed `stage`.
int32_t PickStep(uint32_t port, uint32_t stage) {
    int32_t n = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        n += p != port && (g_fe.joined >> p & 1u) != 0 && g_fe.stage[p] > stage ? 1 : 0;
    }
    return std::min(n, 7);
}

uint32_t EnvU(const char* name, uint32_t fallback) {
    const char* v = EnvSwitches::Get(name);
    return v != nullptr && *v != 0 ? static_cast<uint32_t>(std::strtoul(v, nullptr, 0)) : fallback;
}
// The rules kept between launches (the user's quick start: last time's rules on Join), in the user data folder;
// tests neither read nor write it, so their rules stay the defaults.
bool RulesFileUsed() {
    return EnvSwitches::Get("MKW_TEST_FRONT_END") == nullptr && EnvSwitches::Get("MKW_TEST_FRONT_END_DEMO") == nullptr;
}
std::filesystem::path RulesFile() { return RuntimeConfigFile::ApplicationDataDirectory() / "front-end-rules.txt"; }
void LoadRules();
bool FrontEndOn() {
    if (g_fe.on < 0) {
        // On by default since Dec 19, 2026 (the user: "merge the new shit by default for event night"); MKW_FRONT_END=0
        // the game's own menus. A run walking the game's menus by script (MKW_MENU_BOOT) can't walk ours: it gets the
        // game's unless it asks for ours (MKW_FRONT_END=1).
        const char* v = EnvSwitches::Get("MKW_FRONT_END");
        const char* menuBoot = std::getenv("MKW_MENU_BOOT");
        g_fe.on = v != nullptr && *v != 0 ? (std::strcmp(v, "0") != 0 ? 1 : 0) : (menuBoot != nullptr && *menuBoot != 0 ? 0 : 1);
        if (g_fe.on == 1) {
            g_fe.players = std::clamp<uint32_t>(EnvU("MKW_FRONT_END_PLAYERS", 12), RaceLinkAgrees() ? 1 : 2, kMaxLocals);
            g_fe.tvs = std::clamp<uint32_t>(EnvU("MKW_FRONT_END_TVS", g_fe.players > kEightLocals ? 2 : 1), 1, 2);
            g_fe.teams = EnvU("MKW_FRONT_END_TEAMS", 0) != 0;
            g_fe.course = EnvU("MKW_FRONT_END_COURSE", 0x08);
            g_fe.testStart = EnvU("MKW_TEST_FRONT_END", 0);
            if (g_fe.testStart > 0) { // (a longer hold holds the lobby longer too)
                g_fe.testStart += std::max<uint32_t>(EnvU("MKW_TEST_FRONT_END_HOLD", 50), 50) - 50;
            }
            g_fe.testCharsAt = g_fe.testStart;
            const char* back = EnvSwitches::Get("MKW_TEST_FRONT_END_BACK");
            g_fe.testBack = back == nullptr ? 0 : std::strcmp(back, "quit") == 0 ? 2 : 1;
            RT_LOGF("eight-view", "front end: on (%u players, %u TV%s%s)%c", g_fe.players, g_fe.tvs, g_fe.tvs > 1 ? "s" : "",
                    g_fe.teams ? ", teams" : "", 10);
            LoadRules();
            g_fe.mode = std::min<uint32_t>(EnvU("MKW_TEST_FRONT_END_MODE", g_fe.mode), 3); // (test: 1 team VS, 2 balloon, 3 coin)
            const uint32_t bt = EnvU("MKW_TEST_FRONT_END_BATTLE_RULES", g_fe.battleCpu * 10 + g_fe.battleItems); // (test: battle's, as VS's below)
            g_fe.battleCpu = bt / 10 % 4, g_fe.battleItems = bt % 10 % 4;
            const uint32_t vs = EnvU("MKW_TEST_FRONT_END_VS_RULES", g_fe.cpu * 10 + g_fe.items); // (test: VS's CPU row, then its Items row; 1xx, 2xx: Courses at Random, In order)
            g_fe.cpu = vs / 10 % 4, g_fe.items = vs % 10 % 4;
            if (vs >= 100) g_fe.courses = vs / 100 % 3;
            g_fe.twist = std::min<uint32_t>(EnvU("MKW_TEST_FRONT_END_TWIST", g_fe.twist), 6); // (test: 0 Off, 1 Random, 2-6 the five)
        }
    }
    return g_fe.on == 1;
}
uint32_t TestHold() { return std::max<uint32_t>(EnvU("MKW_TEST_FRONT_END_HOLD", 50), 10); }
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

// The character cards in the page's order (the game's: small, medium, large), with each one's weight class (0 small,
// 1 medium, 2 large); card 24 the Mii card (below).
struct Card {
    uint32_t character, weight;
};
constexpr uint32_t kCardRows = 5;

// Miis (doc 104, option B; doc 106): cards 24 and 25, after the 24 characters, Mii outfit A and outfit B (the game's
// own outfit icons), for every player. A on one opens a chooser in the player's own panel: left / right step through
// the console's Miis then the six guests, in one loop (the outfit is the card's), A takes it (at most kMaxGameMiis in a game, eight_view_picks.h), B back to the cards. The Mii being shown is
// loaded into the player's slot of the game's Mii store (the MiiGroup at SectionParams +392, 12 slots; slot =
// the player's join rank, the racer they become), so its name, face and size are the real ones; the race start
// loads every Mii pick into its racer's slot again and copies the store into the race (CopyMiisToRacedata). A Mii
// card whose Mii didn't load races the weight class's starter (as doc 90's guard). MKW_FRONT_END_MIIS=0: no Mii card.
constexpr uint32_t kMiiCard = 24, kMiiCardB = 25; // (outfit A, outfit B)
constexpr uint32_t kMiiCardCharacter = 0xFE; // kCards' mark for the Mii card (0xFF: a card that can't be picked)
constexpr std::array<Card, 26> kCards{{{0x06, 0}, {0x0C, 0}, {0x01, 0}, {0x04, 0}, {0x08, 0}, {0x0D, 0}, {0x0E, 0}, {0x05, 0},
                                       {0x00, 1}, {0x07, 1}, {0x10, 1}, {0x0F, 1}, {0x0A, 1}, {0x11, 1}, {0x12, 1}, {0x14, 1},
                                       {0x0B, 2}, {0x02, 2}, {0x09, 2}, {0x03, 2}, {0x13, 2}, {0x17, 2}, {0x16, 2}, {0x15, 2},
                                       {kMiiCardCharacter, 1}, {kMiiCardCharacter, 1}}};
bool MiisOn() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_MIIS");
        return v == nullptr || v[0] != '0';
    }();
    return on;
}
uint32_t CardCount() { return MiisOn() ? static_cast<uint32_t>(kCards.size()) : kMiiCard; }
struct MiiPick {
    int32_t index = -1;     // the Mii shown or taken: the console's (0..n-1), then the guests (n..n+5); -1 none yet
    uint32_t outfit = 0;    // 0 outfit A, 1 outfit B (the card's: MiiOutfitOf)
    bool choosing = false;  // the chooser is open (on the Mii card, stage kStageCharacter)
    bool load = false;      // index changed: load it into the slot (next frame with a CPU context)
    int32_t slot = -1;      // the store slot it was loaded into (-1 none)
    uint32_t faceWait = 0;  // frames its face hasn't been drawn (a lost draw request: loaded again)
    std::string name;       // UTF-8
};
std::array<MiiPick, PAD_MAX_CONTROLLERS> g_mii;
uint32_t JoinRank(uint32_t port); // below
bool OnMiiCard(uint32_t port) {
    return port < PAD_MAX_CONTROLLERS && MiisOn() && (g_fe.card[port] == kMiiCard || g_fe.card[port] == kMiiCardB);
}
// The Mii's outfit: the card's (0 A, 1 B).
uint32_t MiiOutfitOf(uint32_t port) { return port < PAD_MAX_CONTROLLERS && g_fe.card[port] == kMiiCardB ? 1u : 0u; }
uint32_t MiiListSize() { return ConsoleMiis() + kGuestMiis; }
// The Mii in store slot s (0 none loaded).
uint32_t MiiInSlot(uint32_t s) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!params.Valid()) return 0;
    const uint32_t group = params.Address() + kParamsMiiGroup;
    const uint32_t slots = Memory::Read32(group + 4);
    if (!IsGuestPointer(slots) || Memory::Read32(group + 40) <= s) return 0;
    const uint32_t mii = Memory::Read32(slots + s * 4);
    return IsGuestPointer(mii) && Memory::Read8(mii + kMiiValid) != 0 ? mii : 0;
}
// Mii `index` (the console's, then the guests) into store slot s, as LoadExtraMii does for slots 5-12.
bool LoadMiiSlot(CpuContext* ctx, uint32_t s, uint32_t index) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!params.Valid() || Memory::Read32(params.Address() + kParamsMiiGroup + 40) <= s) return false;
    const uint32_t console = ConsoleMiis();
    const CpuContext saved = *ctx;
    ctx->gpr[3] = params.Address() + kParamsMiiGroup;
    ctx->gpr[4] = s;
    if (index < console) {
        ctx->gpr[5] = index;
        MKW_GUEST_FUNC(805FA678)(ctx); // MiiGroup::LoadOfficialMii (USA 0x805D9D94)
    } else {
        ctx->gpr[5] = index - console;
        MKW_GUEST_FUNC(805FA748)(ctx); // MiiGroup::LoadDefaultMii (USA 0x805D9E64)
    }
    *ctx = saved;
    return MiiInSlot(s) != 0;
}
// The Mii's name: RFLAdditionalInfo's name (UTF-16BE, 10 characters) at Mii +104 (Mii::Load, USA 0x80521BAC, fills it
// with RFLGetAdditionalInfo).
std::string MiiName(uint32_t mii) {
    std::string out;
    for (uint32_t k = 0; k < 10; ++k) {
        const uint32_t c = Memory::Read16(mii + 104 + k * 2);
        if (c == 0) break;
        if (c < 0x80) out += static_cast<char>(c);
        else if (c < 0x800) { out += static_cast<char>(0xC0 | c >> 6); out += static_cast<char>(0x80 | (c & 0x3F)); }
        else { out += static_cast<char>(0xE0 | c >> 12); out += static_cast<char>(0x80 | (c >> 6 & 0x3F)); out += static_cast<char>(0x80 | (c & 0x3F)); }
    }
    return out;
}
// The store's face picture of slot s (kind 2: 48 px, what LayoutUIControl::SetMiiPane shows): the MiiGroup's texture
// object for (kind, slot) is at Read32(group + 8 + kind * 4) + slot * 36 (MiiGroup::GetMiiTexObj, USA 0x805DA080): a
// GXTexObj (+8 width - 1, height - 1, format; +12 the physical address >> 5), then +32 its ready flag
// (HasAllMiiTexObjs). RFL draws the face and copies it there from the EFB, so the picture lives in aurora's copy of that
// destination (register_copy_texture), not in guest memory. The destination's guest address, 0 when not ready.
constexpr uint32_t kFaceKind = 2; // the 48 px face
uint32_t FaceAddrIn(uint32_t group, uint32_t s, uint32_t& w, uint32_t& h) {
    const uint32_t objs = Memory::Read32(group + 8 + kFaceKind * 4);
    if (!IsGuestPointer(objs) || Memory::Read32(group + 40) <= s) return 0;
    const uint32_t obj = objs + s * 36;
    if (Memory::Read8(obj + 32) == 0) return 0;
    const uint32_t image0 = Memory::Read32(obj + 8);
    w = (image0 & 0x3FFu) + 1;
    h = (image0 >> 10 & 0x3FFu) + 1;
    const uint32_t data = ((Memory::Read32(obj + 12) & 0xFFFFFFu) << 5) | 0x80000000u; // (MEM1 0x8..., MEM2 0x9...)
    return IsGuestPointer(data) && w <= 128 && h <= 128 ? data : 0u;
}
uint32_t MiiFaceAddr(uint32_t s, uint32_t& w, uint32_t& h) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!params.Valid() || MiiInSlot(s) == 0) return 0;
    return FaceAddrIn(params.Address() + kParamsMiiGroup, s, w, h);
}

// The chooser's strip of faces (doc 105 option C): the Mii at the cursor and its neighbours, as the game's Mii page
// shows a sheet. That page loads its sheet's 10 Miis into a MiiGroup of its own (MiiSelect::OnInit USA 8082AF68: a new
// MiiGroup, Init(group, 10, kinds)); ours holds the whole list (the console's Miis, then the 6 guests: slot i = list
// index i), filled a few faces a frame around each choosing player's cursor. Our page's scene heap is locked by the
// time a chooser opens (Dec 21, Mark: "locked"), so the list goes on the system heap the first time, and stays for
// the game: each later visit finds its faces loaded.
struct MiiList {
    uint32_t group = 0, size = 0;
    bool failed = false;        // (not made on this scene: no more tries)
    std::vector<uint8_t> state; // per list index: 0 not loaded, 1 loaded, 2 failed
    std::vector<uint16_t> wait; // per list index: frames since its load without its face drawn
    uint32_t retries = 0;
};
MiiList g_list;
constexpr uint32_t kMiiGroupBytes = 152;  // (MiiSelect::OnInit's new)
// MiiRenderMgr draws a loaded Mii's face from a small queue of requests (RequestAddMii, USA 0x8076C830: a node from a
// free list, then a message); too many loads at once lose some (Dec 21, Mark: faces that never came). So one list load
// a frame, none in a frame the players' own Miis load, and a face not drawn after kFaceWait frames is loaded again.
constexpr uint32_t kListLoadsPerFrame = 1;
constexpr uint32_t kFaceWait = 45;
constexpr int kStripReach = 2;            // faces each side of the cursor's
// Mii `index` (the console's, then the guests) into slot s of `group`.
bool LoadMiiInto(CpuContext* ctx, uint32_t group, uint32_t s, uint32_t index) {
    if (Memory::Read32(group + 40) <= s) return false;
    const uint32_t console = ConsoleMiis();
    const CpuContext saved = *ctx;
    ctx->gpr[3] = group;
    ctx->gpr[4] = s;
    if (index < console) {
        ctx->gpr[5] = index;
        MKW_GUEST_FUNC(805FA678)(ctx); // MiiGroup::LoadOfficialMii (USA 0x805D9D94)
    } else {
        ctx->gpr[5] = index - console;
        MKW_GUEST_FUNC(805FA748)(ctx); // MiiGroup::LoadDefaultMii (USA 0x805D9E64)
    }
    *ctx = saved;
    const uint32_t slots = Memory::Read32(group + 4);
    const uint32_t mii = IsGuestPointer(slots) ? Memory::Read32(slots + s * 4) : 0u;
    return IsGuestPointer(mii) && Memory::Read8(mii + kMiiValid) != 0;
}
void MakeMiiList(CpuContext* ctx) {
    g_list = {};
    g_list.failed = true;
    const CpuContext saved0 = *ctx;
    MKW_GUEST_FUNC(80008E84)(ctx); // RKSystem::GetStaticInstance
    const uint32_t system = ctx->gpr[3];
    *ctx = saved0;
    const uint32_t heap = IsGuestPointer(system) ? Memory::Read32(system + 100) : 0u; // its system heap
    const uint32_t size = MiiListSize();
    if (!IsGuestPointer(heap) || (Memory::Read16(heap + 28) & 1u) != 0 || size == 0) {
        RT_LOGF("eight-view", "front end: Mii list: no list (system heap %08x locked or missing)%c", heap, 10);
        return;
    }
    const uint32_t before = CallHeapVirtual(ctx, heap, 36, 4); // getAllocatableSize(4)
    const CpuContext saved = *ctx;
    ctx->gpr[3] = kMiiGroupBytes;
    ctx->gpr[4] = 4;
    ctx->gpr[5] = heap;
    MKW_GUEST_FUNC(80229814)(ctx); // EGG::Heap::Alloc(size, align, heap)
    const uint32_t group = ctx->gpr[3];
    *ctx = saved;
    if (!IsGuestPointer(group)) {
        RT_LOGF("eight-view", "front end: Mii list: no room for the group%c", 10);
        return;
    }
    CallGuest1(ctx, MKW_GUEST_FUNC(805F9E78), group); // MiiGroup::MiiGroup (USA 0x805D9594)
    // MiiGroup::Init(group, count, kinds, heap): its textures on `heap` (the game's page gives its scene's), its Miis
    // on the current heap: the system heap too while it runs (the scene's heaps refuse allocations by now: "DAME DAME").
    const uint32_t previous = CallGuest1(ctx, MKW_GUEST_FUNC(80229D74), heap); // EGG::Heap::BecomeCurrentHeap
    const CpuContext saved1 = *ctx;
    ctx->gpr[3] = group;
    ctx->gpr[4] = size;
    ctx->gpr[5] = 1u << kFaceKind;
    ctx->gpr[6] = heap;
    MKW_GUEST_FUNC(805FA04C)(ctx);
    *ctx = saved1;
    if (IsGuestPointer(previous)) CallGuest1(ctx, MKW_GUEST_FUNC(80229D74), previous);
    const uint32_t after = CallHeapVirtual(ctx, heap, 36, 4);
    if (Memory::Read32(group + 40) != size || !IsGuestPointer(Memory::Read32(group + 8 + kFaceKind * 4))) {
        RT_LOGF("eight-view", "front end: Mii list: Init gave capacity %u, faces %08x (wanted %u): not used%c",
                Memory::Read32(group + 40), Memory::Read32(group + 8 + kFaceKind * 4), size, 10);
        return;
    }
    g_list.group = group;
    g_list.size = size;
    g_list.state.assign(size, 0);
    g_list.wait.assign(size, 0);
    g_list.failed = false;
    RT_LOGF("eight-view", "front end: Mii list: %u Miis (%u the console's), %u KB of the system heap (%u KB free)%c", size,
            ConsoleMiis(), (before - std::min(before, after)) >> 10, after >> 10, 10);
}
// Each frame on our page (after MiiStep): the faces around each choosing player's cursor, one a frame (none when
// `busy`: a player's own Mii loaded this frame); faces not drawn in time loaded again, the players' own too.
void MiiListStep(CpuContext* ctx, bool busy) {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        MiiPick& m = g_mii[p];
        uint32_t w = 0, h = 0;
        if ((g_fe.joined >> p & 1u) == 0 || !OnMiiCard(p) || m.slot < 0 || m.load ||
            MiiFaceAddr(static_cast<uint32_t>(m.slot), w, h) != 0) {
            m.faceWait = 0;
        } else if (++m.faceWait > kFaceWait) {
            m.faceWait = 0;
            m.load = true; // (MiiStep, next frame)
            RT_LOGF("eight-view", "front end: player %u: Mii face not drawn, loading it again%c", p + 1, 10);
        }
    }
    bool any = false;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) any = any || ((g_fe.joined >> p & 1u) != 0 && OnMiiCard(p) && g_mii[p].choosing);
    if (!any) return;
    if (g_list.group == 0 && !g_list.failed) MakeMiiList(ctx);
    if (g_list.group == 0) return;
    for (uint32_t i = 0; i < g_list.size; ++i) {
        uint32_t w = 0, h = 0;
        if (g_list.state[i] != 1 || FaceAddrIn(g_list.group, i, w, h) != 0) {
            g_list.wait[i] = 0;
        } else if (++g_list.wait[i] > kFaceWait) {
            g_list.state[i] = 0;
            g_list.wait[i] = 0;
            if (++g_list.retries <= 8) RT_LOGF("eight-view", "front end: Mii list: Mii %u's face not drawn, loading it again%c", i, 10);
        }
    }
    if (busy) return;
    uint32_t loads = 0;
    const int n = static_cast<int>(g_list.size);
    for (const int k : {0, 1, -1, 2, -2}) {
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && loads < kListLoadsPerFrame; ++p) {
            if ((g_fe.joined >> p & 1u) == 0 || !OnMiiCard(p) || !g_mii[p].choosing) continue;
            const uint32_t i = static_cast<uint32_t>(((std::max(g_mii[p].index, 0) + k) % n + n) % n);
            if (g_list.state[i] != 0) continue;
            const bool ok = LoadMiiInto(ctx, g_list.group, i, i);
            g_list.state[i] = ok ? 1 : 2;
            ++loads;
            if (!ok) RT_LOGF("eight-view", "front end: Mii list: Mii %u NOT loaded%c", i, 10);
        }
    }
}
// The strip's face k places from player `port`'s cursor (0 its own): the list's face once loaded (the cursor's own
// falls back on the player's slot), 0 none. Beyond the list's other Miis (a short list): none.
uint32_t StripFace(uint32_t port, int k, uint32_t& w, uint32_t& h) {
    const int n = static_cast<int>(MiiListSize());
    if (port >= PAD_MAX_CONTROLLERS || n == 0 || std::abs(k) > std::min(kStripReach, (n - 1) / 2)) return 0;
    const uint32_t i = static_cast<uint32_t>(((std::max(g_mii[port].index, 0) + k) % n + n) % n);
    if (g_list.group != 0 && i < g_list.state.size() && g_list.state[i] == 1) {
        if (const uint32_t face = FaceAddrIn(g_list.group, i, w, h); face != 0) return face;
    }
    return k == 0 && g_mii[port].slot >= 0 ? MiiFaceAddr(static_cast<uint32_t>(g_mii[port].slot), w, h) : 0u;
}
// Miis taken (past the cards) by joined players other than `port`.
uint32_t MiisTaken(uint32_t except) {
    uint32_t n = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        n += p != except && (g_fe.joined >> p & 1u) != 0 && OnMiiCard(p) && g_fe.stage[p] != 0 ? 1u : 0u;
    }
    return n;
}
// The port's character: their card's, or for the Mii card the loaded Mii's (size, sex, outfit), else Mario.
uint32_t PortCharacter(uint32_t port) {
    if (!OnMiiCard(port)) return kCards[g_fe.card[port] % kCards.size()].character;
    const uint32_t mii = g_mii[port].slot >= 0 ? MiiInSlot(static_cast<uint32_t>(g_mii[port].slot)) : 0u;
    return mii != 0 ? MiiCharacter(mii, kFirstMiiCharacter + MiiOutfitOf(port) * 2) : 0x00u;
}
uint32_t PortWeight(uint32_t port) {
    if (!OnMiiCard(port)) return kCards[g_fe.card[port] % kCards.size()].weight;
    const uint32_t mii = g_mii[port].slot >= 0 ? MiiInSlot(static_cast<uint32_t>(g_mii[port].slot)) : 0u;
    const uint32_t size = mii != 0 ? Memory::Read32(mii + kMiiSize) : 0u;
    return size == 1 ? 0u : size == 2 ? 2u : 1u;
}
// Loads each port's Mii asked for (the chooser's steps), with its name. Each frame on our page.
bool MiiStep(CpuContext* ctx) {
    bool loaded = false;
    uint32_t loads = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        MiiPick& m = g_mii[p];
        if (!m.load || (g_fe.joined >> p & 1u) == 0 || m.index < 0) continue;
        if (++loads > 2) break; // (two a frame: the face draw queue, MiiListStep; the rest next frame)
        m.load = false;
        const uint32_t s = JoinRank(p);
        const bool ok = LoadMiiSlot(ctx, s, static_cast<uint32_t>(m.index));
        loaded = true;
        m.slot = ok ? static_cast<int32_t>(s) : -1;
        const uint32_t mii = ok ? MiiInSlot(s) : 0u;
        m.name = mii != 0 ? MiiName(mii) : std::string();
        // (A guest: its stored name is "no name"; the game's page and race tag say "Player".)
        if (ok && static_cast<uint32_t>(m.index) >= ConsoleMiis()) m.name = "Player";
        RT_LOGF("eight-view", "front end: player %u: Mii %d of %u in slot %u: %s \"%s\"%c", p + 1, m.index, MiiListSize(), s,
                ok ? "loaded" : "NOT loaded", m.name.c_str(), 10);
    }
    return loaded;
}
// The race start: every Mii pick into its racer's slot again (ranks may have moved since it was shown).
void LoadRaceMiis(CpuContext* ctx) {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0 || !OnMiiCard(p) || g_mii[p].index < 0) continue;
        const uint32_t s = JoinRank(p);
        const bool ok = LoadMiiSlot(ctx, s, static_cast<uint32_t>(g_mii[p].index));
        g_mii[p].slot = ok ? static_cast<int32_t>(s) : -1;
        RT_LOGF("eight-view", "front end: race: player %u's Mii %d in slot %u%s%c", p + 1, g_mii[p].index, s, ok ? "" : " (NOT loaded)", 10);
    }
}
// The Mii chooser's step (CharsStep on the Mii card while choosing).
void MiiChooserStep(uint32_t port, uint16_t now);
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
// "mode class cpu items races courses twist battle-cpu battle-items", each a number (a row's pick); a bad or missing file
// keeps the defaults (an older file, without the last ones: theirs). A file with a battle-cpu and no battle-items is from the
// day that row was On (0) or Off (1): Normal, None.
void LoadRules() {
    if (!RulesFileUsed()) return;
    std::ifstream file(RulesFile());
    uint32_t v[6] = {};
    if (!(file >> v[0] >> v[1] >> v[2] >> v[3] >> v[4] >> v[5])) return;
    if (v[0] > 3 || v[1] > 3 || v[2] > 3 || v[3] > 3 || v[4] >= kRaceCounts.size() || v[5] > 2) return;
    g_fe.mode = v[0], g_fe.cls = v[1], g_fe.cpu = v[2], g_fe.items = v[3], g_fe.races = v[4], g_fe.courses = v[5];
    if (uint32_t twist = 0; file >> twist && twist < 7) g_fe.twist = twist;
    if (uint32_t cpu = 0, items = 0; file >> cpu && cpu < 4) {
        const bool both = static_cast<bool>(file >> items) && items < 4;
        g_fe.battleCpu = both ? cpu : cpu == 1 ? kCpuNone : 1u;
        g_fe.battleItems = both ? items : 0u;
    }
    RT_LOGF("eight-view", "front end: last time's rules (%s)%c", RulesFile().string().c_str(), 10);
}
void SaveRules() {
    if (!RulesFileUsed()) return;
    std::error_code ec;
    std::filesystem::create_directories(RulesFile().parent_path(), ec);
    std::ofstream file(RulesFile(), std::ios::trunc);
    file << g_fe.mode << ' ' << g_fe.cls << ' ' << g_fe.cpu << ' ' << g_fe.items << ' ' << g_fe.races << ' ' << g_fe.courses << ' ' << g_fe.twist << ' ' << g_fe.battleCpu << ' '
         << g_fe.battleItems << '\n';
}
uint32_t SeriesLength() { return kRaceCounts[g_fe.races % kRaceCounts.size()]; }
uint32_t VehicleId(uint32_t weight, uint32_t slot) { return slot < 6 ? slot * 3 + weight : 0x12 + (slot - 6) * 3 + weight; }
// Battle's vehicles (the user, Dec 19, and the game's battle kart page, its -allkart_BT archive): two, the standard kart
// (slot 0) and the standard bike (slot 6) of the weight class, the only ones with the teams' red and blue race models
// (Race/Kart/<s|m|l>df_<kart|bike>_<red|blue>-*.szs: another vehicle's has no file, a crash at the start). A VS pick
// shows in battle as its kind's standard one.
uint32_t SlotShown(uint32_t port) { return g_fe.mode >= 2 ? (g_fe.slot[port] < 6 ? 0u : 6u) : g_fe.slot[port]; }
uint32_t PortVehicle(uint32_t port) { return VehicleId(PortWeight(port), SlotShown(port)); }
uint32_t RaceVehicle(uint32_t port) { return PortVehicle(port); }
// The vehicle step's left / right: the 12 vehicles round, or in battle the kart and the bike.
void StepVehicle(uint32_t port, int dir) {
    uint32_t& s = g_fe.slot[port];
    if (g_fe.mode >= 2) s = SlotShown(port) == 0 ? 6u : 0u;
    else s = (s + (dir > 0 ? 1u : 11u)) % 12;
}
// The same with the 12 shown at once: along the row or down the column, round at the edges. True when it moved.
bool MoveVehicle(uint32_t port, int across, int down) {
    if (g_fe.mode >= 2) {
        if (across != 0) StepVehicle(port, across);
        return across != 0;
    }
    uint32_t& s = g_fe.slot[port];
    s = static_cast<uint32_t>(front_end_layout::GarageMove(static_cast<int>(front_end::g_vehicleColumns[front_end::Tv(port) % 2]), static_cast<int>(s % 12), across, down));
    return true;
}

bool TvsPageShown();
void ToTvs();
bool TeamsMode() { return g_fe.mode != 0; } // Team VS and the battles: the Teams page after the picks
void TagsStartPicks(); // menu_front_end_tags.part.h, as the two below
void TagsKeepPicks();
bool LinkedSeatElsewhere(uint32_t port); // menu_front_end_link.part.h
void SwapTags(uint32_t a, uint32_t b);
void SwapCupIds(uint32_t a, uint32_t b);
bool SuddenOn(); // (menu_front_end_cups.part.h) // menu_front_end_cups.part.h, as the two below
void SeatCupPlayers();
void MarkLastRace(bool loading = false);
uint32_t PodiumSection(uint32_t from, uint32_t to);                          // menu_front_end_podium.part.h
bool PodiumStep(CpuContext* ctx, uint32_t section, PADStatus* statuses); // (the award ceremony after a cup)
bool PodiumFromPage(CpuContext* ctx);                                     // (and after one ended on Join)
void WriteCupTotals(const mkw::RaceScenario& menu);
void WriteStartOrder(const mkw::RaceScenario& menu);
void CupCpu(uint32_t r, const mkw::ScenarioPlayer& racer);
uint32_t CupTwist();
bool RaceEnded();
bool HopOn(); // menu_front_end_hop.part.h, as the next six
void HopToJoin(uint32_t port);
bool HopJoinQuiet();
void HopLeft(uint32_t port, uint32_t was);
void HopJoined(uint32_t port, uint32_t was);
void HopNext(uint32_t from);
void HopGo();
void HopVotesBack();
void HopLookPress(uint32_t port, bool b);
uint32_t DoneFrames();
bool LinkFollows(); // menu_front_end_link.part.h, as the next five
bool LinkWaiting();
bool LinkSeated();
extern bool g_linkFollowed;
void NextRace();
bool LinkFollows();
void LinkTable();                // each frame on our page
void LinkDrawn(uint32_t kind);   // game 1 has the course: both games' (1 by vote, 2 without)
void LinkPagesLeave();
bool LinkCourseWait();           // game 2, Courses without a vote: false once game 1's course is here
bool LinkedSeatElsewhere(uint32_t port);
uint32_t LinkFirst(uint32_t game); // the first seat of that game's players
uint32_t FewestHere();             // the players it takes here: 2, or 1 with another game's
void ReloadExtraKarts();
uint32_t g_linkRules = 0; // frames left of "game 1 sets the rules"
void LinkTakeBack();
void HomesStep(bool waiting); // the players of both games, before the twist and Courses
std::string LinkSays();
void LinkIdsToo(std::vector<uint32_t>& ids);
#include "menu_front_end_lead.part.h"
void ToCharacters() {
    g_fe.screen = 1;
    g_fe.stage = {};
    TagsStartPicks();
    g_fe.allDone = 0;
    g_fe.mousePort = static_cast<uint32_t>(std::countr_zero(g_fe.joined | (1u << 31)));
    RT_LOGF("eight-view", "front end: characters and vehicles (%u players)%c", static_cast<uint32_t>(std::popcount(g_fe.joined)), 10);
}
void ArrowPressed(uint32_t port, bool right) {
    if (port < PAD_MAX_CONTROLLERS) g_fe.arrowPress[port] = (g_fe.arrowPress[port] / 2 + 1) * 2 + (right ? 1u : 0u);
}
// The page before, for everyone.
void CharsGroupBack(uint32_t port) {
    Sfx(kSndBack, port);
    if (TvsPageShown() && !HopOn()) ToTvs(); // back to Screens (as they were left)
    else g_fe.screen = 0;        // back to the lobby
}
// A step of port p on Characters & Vehicles: the character, the vehicle, the drift; B goes back a step.
void CharsStep(uint32_t port, uint16_t now) {
    uint32_t& c = g_fe.card[port];
    uint32_t& st = g_fe.stage[port];
    const bool left = (now & PAD_BUTTON_LEFT) != 0, right = (now & PAD_BUTTON_RIGHT) != 0;
    const bool a = (now & PAD_BUTTON_A) != 0, b = (now & PAD_BUTTON_B) != 0;
    if (st == kStageCharacter && g_mii[port].choosing) {
        MiiChooserStep(port, now);
    } else if (st == kStageCharacter) {
        // The cards: across the rows of the page's grid (5 wide, or 12), the last row maybe shorter. Off an edge
        // the cursor comes back on the other side, as the game's roster (its button navigation wraps both ways,
        // menu_character_select.part.h Neighbour).
        const uint32_t kCols = front_end::g_cardColumns[front_end::Tv(port) % 2], kN = CardCount();
        const uint32_t rows = (kN + kCols - 1) / kCols;
        const auto length = [&](uint32_t r) { return std::min(kCols, kN - r * kCols); };
        const uint32_t was = c, place = front_end::CardPlace(c, kCols);
        uint32_t r = place / kCols, k = place % kCols;
        // (The 6-wide grid, doc 106: its last row the two outfit cards, three columns wide each: going up or down
        // between it and the characters, a card's three columns are one.)
        const bool wide = kCols == 6 && kN > 24;
        const uint32_t wideRow = 4;
        if (wide && r == wideRow) k = k * 3 + 1;
        if ((now & PAD_BUTTON_UP) != 0) r = (r + rows - 1) % rows;
        else if ((now & PAD_BUTTON_DOWN) != 0) r = (r + 1) % rows;
        if (wide && r == wideRow) k = std::min(k / 3, length(r) - 1);
        k = std::min(k, length(r) - 1);
        if (left) k = (k + length(r) - 1) % length(r);
        else if (right) k = (k + 1) % length(r);
        c = front_end::CardAt(r * kCols + k, kCols);
        if (c != was) {
            Sfx(kSndMove, port);
        } else if (a && kCards[c].character == 0xFF) {
            Sfx(kSndCant, port);
        } else if (a && (c == kMiiCard || c == kMiiCardB)) {
            // The Mii chooser: last time's Mii (the first time the player's own number in the list, so they don't all
            // start on the same one), loaded to show its name and face.
            MiiPick& m = g_mii[port];
            m.choosing = true;
            m.outfit = MiiOutfitOf(port);
            if (m.index < 0 || static_cast<uint32_t>(m.index) >= MiiListSize()) m.index = static_cast<int32_t>(port % (ConsoleMiis() > 0 ? ConsoleMiis() : kGuestMiis));
            m.load = true;
            Sfx(kSndOk, port);
        } else if (a) {
            Sfx(kSndOk, port, PickStep(port, kStageCharacter));
            Sfx(kVoice | 0, port);
            st = kStageVehicle;
        } else if (b && GroupPress(port, "B on Characters")) {
            CharsGroupBack(port);
        }
    } else if (st == kStageVehicle) {
        const bool up = (now & PAD_BUTTON_UP) != 0, down = (now & PAD_BUTTON_DOWN) != 0;
        if (front_end::g_vehicleColumns[front_end::Tv(port) % 2] != 0 && (left || right || up || down)) {
            if (MoveVehicle(port, right ? 1 : left ? -1 : 0, left || right ? 0 : down ? 1 : -1)) Sfx(kSndMove, port);
        } else if (left) { StepVehicle(port, -1); Sfx(kSndLeft, port); ArrowPressed(port, false); }
        else if (right) { StepVehicle(port, 1); Sfx(kSndRight, port); ArrowPressed(port, true); }
        else if (a) { st = kStageDrift; Sfx(kSndOk, port, PickStep(port, kStageVehicle)); Sfx(kVoice | 1, port); }
        else if (b) { st = kStageCharacter; Sfx(kSndBack, port); }
    } else if (st == kStageDrift) {
        if (left || right) { g_fe.drift[port] ^= 1u; Sfx(kSndMove, port); }
        else if (a) { st = kStageDone; Sfx(kSndOk, port, PickStep(port, kStageDrift)); }
        else if (b) { st = kStageVehicle; Sfx(kSndBack, port); }
    } else if (b) {
        st = kStageDrift;
        Sfx(kSndBack, port);
        HopLookPress(port, true);
    } else if (a) {
        HopLookPress(port, false);
    }
}
void MiiChooserStep(uint32_t port, uint16_t now) {
    MiiPick& m = g_mii[port];
    const uint32_t n = std::max<uint32_t>(MiiListSize(), 1);
    if ((now & (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)) != 0) {
        const bool right = (now & PAD_BUTTON_RIGHT) != 0;
        m.index = static_cast<int32_t>((static_cast<uint32_t>(std::max(m.index, 0)) + (right ? 1u : n - 1u)) % n);
        m.load = true;
        Sfx(right ? kSndRight : kSndLeft, port);
        ArrowPressed(port, right);
    } else if ((now & PAD_BUTTON_A) != 0) {
        if (m.load || m.slot < 0) {
            Sfx(kSndCant, port); // (not loaded: a guest always loads, so only for a moment)
        } else if (MiisTaken(port) >= kMaxGameMiis) {
            Sfx(kSndCant, port);
            RT_LOGF("eight-view", "front end: player %u: no more Miis this game (%u at most)%c", port + 1, kMaxGameMiis, 10);
        } else {
            m.choosing = false;
            g_fe.stage[port] = kStageVehicle;
            Sfx(kSndOk, port, PickStep(port, kStageCharacter));
            RT_LOGF("eight-view", "front end: player %u: Mii \"%s\" (outfit %c), character %u%c", port + 1, m.name.c_str(),
                    MiiOutfitOf(port) != 0 ? 'B' : 'A', PortCharacter(port), 10);
        }
    } else if ((now & PAD_BUTTON_B) != 0) {
        m.choosing = false;
        Sfx(kSndBack, port);
    }
}
bool AllDone() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && g_fe.stage[p] != kStageDone) {
            return false;
        }
    }
    return g_fe.joined != 0;
}

// Courses (mockup 3).
bool Battle();
uint32_t Picks();
void ToCourses() {
    g_fe.screen = 2;
    for (uint32_t& at : g_fe.cursor) at %= Picks();
    g_fe.screenFrames = 0;
    g_fe.vote.fill(-1);
    g_fe.voteOrder.fill(0);
    g_fe.tookBack.fill(0);
    g_fe.votes = 0;
    g_fe.drawn = -1;
    g_fe.roulette = g_fe.decided = g_fe.oneCourse = false;
    g_fe.hop = g_fe.hops = g_fe.hopIn = g_fe.decideIn = 0;
    RT_LOGF("eight-view", "front end: %s (race %u of %u)%c", Battle() ? "arenas" : "courses", g_fe.seriesRaces + 1, SeriesLength(), 10);
    HopVotesBack();
}
// Battle (Balloon Battle, Coin Runners): only the rows it uses (front_end_layout::RuleRowShown; always 50cc, as
// BattleModeSelect), its CPU and Items picks its own (VS keeps its), and the Courses row is the
// arenas: the vote on the arena page (the battle cups, Wii and Retro, 5 arenas each), Random or In Order.
bool Battle() { return g_fe.mode >= 2; }
uint32_t CoursesRule() { return g_fe.courses; }
// The course page's picks: the 32 courses (8 cups of 4), or in battle the 10 arenas (2 cups of 5, ids 0x20-0x29).
uint32_t Picks() { return Battle() ? 10u : 32u; }
uint32_t CourseAt(uint32_t i) { return Battle() ? kFirstArena + i % 10 : kCups[i % 32 / 4][i % 4]; }
static_assert(kRowClass == front_end_layout::kRuleClass && kRowTwist == front_end_layout::kRuleTwist);
bool RowShown(uint32_t row) { return front_end_layout::RuleRowShown(static_cast<int>(row), Battle()); }
uint32_t& CpuPick() { return Battle() ? g_fe.battleCpu : g_fe.cpu; } // the CPU and Items rows' picks in this mode
uint32_t& ItemPick() { return Battle() ? g_fe.battleItems : g_fe.items; }
// No CPUs: the racers after the players are none.
bool CpusOff() { return CpuPick() == kCpuNone; }
// The next race's course when the Courses row isn't Choose: in the cups' order, or at random (battle: the arenas).
uint32_t AutoCourse() {
    if (Battle()) {
        constexpr uint32_t kArenas = 10;
        const uint32_t i = CoursesRule() == kCoursesInOrder ? g_fe.seriesRaces % kArenas
                                                             : static_cast<uint32_t>(SDL_GetTicks() * 2654435761ull >> 7) % kArenas;
        return kFirstArena + i;
    }
    if (g_fe.courses == kCoursesInOrder) {
        const uint32_t i = g_fe.seriesRaces % 32;
        return kCups[i / 4][i % 4];
    }
    const uint32_t i = static_cast<uint32_t>(SDL_GetTicks() * 2654435761ull >> 7) % 32;
    return kCups[i / 4][i % 4];
}
// The course of the next race: Courses (Choose), or the race at once.
void NextCourse() {
    if (CoursesRule() == kCoursesChoose) {
        ToCourses();
    } else if (LinkSeated() && LinkFollows()) {
        g_fe.startWanted = !LinkCourseWait();
    } else {
        g_fe.course = AutoCourse();
        LinkDrawn(2);
        g_fe.startWanted = true;
    }
}
// Teams and Screens (kScreenTeams, kScreenTvs). A port's place among the joined (0 the first).
uint32_t JoinRank(uint32_t port) { return static_cast<uint32_t>(std::popcount(g_fe.joined & ((1u << port) - 1u))); }
uint32_t& PanelOf(uint32_t port) { return g_fe.screen == kScreenTvs ? g_fe.tvOf[port] : g_fe.team[port]; }
// A panel's most picks: a team's 6 (the game's kTeamMax), a TV's 8 (Screen Settings' DisplayCells: a display's
// most, 4x2; past half the race's screens the two displays get uneven grids, screens.part.h ComputeDualSplit).
uint32_t FePanelCap() { return g_fe.screen == kScreenTvs ? two_tv::kTvMost : kTeamMax; }
uint32_t PanelCount(uint32_t panel, bool picked) {
    uint32_t n = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        n += (g_fe.joined >> p & 1u) != 0 && PanelOf(p) == panel && (!picked || (g_fe.ready >> p & 1u) != 0) ? 1 : 0;
    }
    return n;
}
// The even split, in join order: teams alternate (as the race had them before this page), the TVs the first half and
// the second (as Screen Settings' start, doc 91).
void EvenTeams() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) g_fe.team[p] = JoinRank(p) % 2;
    g_fe.teamsFor = g_fe.joined;
}
void EvenTvs() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) g_fe.tvOf[p] = JoinRank(p) >= (JoinedCount() + 1) / 2 ? 1u : 0u;
    g_fe.tvsFor = g_fe.joined;
}
// Screens shows with two TVs on two displays (MKW_TEST_DISPLAYS=2 fakes one); one display: as before, no page.
bool TvsPageShown() { return g_fe.tvs >= 2 && DisplayCount() >= 2; }
void ToPanels(uint32_t screen) {
    g_fe.screen = screen;
    g_fe.ready = 0;
    g_fe.allDone = 0;
    g_fe.screenFrames = 0;
    if (screen == kScreenTeams && g_fe.teamsFor != g_fe.joined) EvenTeams();
    if (screen == kScreenTvs && g_fe.tvsFor != g_fe.joined) EvenTvs();
    RT_LOGF("eight-view", "front end: %s (%u players, %u / %u)%c", screen == kScreenTvs ? "screens" : "teams", JoinedCount(),
            PanelCount(0, false), PanelCount(1, false), 10);
}
void ToTeams() { ToPanels(kScreenTeams); }
void ToTvs() { ToPanels(kScreenTvs); }
// Y on Teams (player 1): everyone shuffled into two even teams, the picks undone.
void RandomTeams(uint32_t port) {
    std::array<uint32_t, PAD_MAX_CONTROLLERS> order{};
    uint32_t n = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) order[n++] = p;
    }
    uint64_t seed = SDL_GetTicks() * 2654435761ull + 12345u;
    for (uint32_t i = n; i > 1; --i) {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        std::swap(order[i - 1], order[static_cast<uint32_t>(seed >> 33) % i]);
    }
    const uint32_t first = static_cast<uint32_t>(seed >> 40) & 1u; // (an odd player out on either team)
    for (uint32_t i = 0; i < n; ++i) g_fe.team[order[i]] = (i + first) % 2;
    g_fe.ready = 0;
    Sfx(kSndOk, port);
    RT_LOGF("eight-view", "front end: teams: random (player %u's Y)%c", port + 1, 10);
}
// A step of port p on Teams or Screens: L / R (or left / right) moves the box to that panel while not picked (a pick
// stays put: the user, Dec 19), A picks it (refused, the dull sound, when the panel already has its most), B undoes
// the pick or goes back a page. A swap: each unpicks (B) and moves, one after the other; a panel one over shows it.
// Teams with no CPUs and everyone on one side: the game doesn't start that ("All players are on the same team",
// MultiTeamSelect::OnButtonClick USA 0x80856EFC, IsDifferentTeams), and in battle the race's AI, looking for a rival,
// would read a racer that isn't there. The last pick is refused until someone switches.
bool CpusOff();
// Screens with everyone on one TV: that is the rules' "one TV", and the other would have nobody to show (with 3 or 4 players the
// race moved some of them over).
bool OneTeam() {
    const bool tvs = g_fe.screen == kScreenTvs;
    if (!tvs && (g_fe.screen != kScreenTeams || !CpusOff() || RaceLinkAgrees())) return false; // (two linked games: LinkTeams)
    uint32_t on[2] = {};
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) ++on[(tvs ? g_fe.tvOf[p] : g_fe.team[p]) % 2];
    }
    return on[0] == 0 || on[1] == 0;
}
void PanelGroupBack(uint32_t port) { // the page before, for everyone
    Sfx(kSndBack, port);
    if (g_fe.screen == kScreenTvs) {
        g_fe.screen = kScreenLobby;
        return;
    }
    g_fe.screen = kScreenChars; // everyone on their drift again (between races: only whoever pressed it)
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if (g_fe.stage[p] == kStageDone && (!HopOn() || p == port)) g_fe.stage[p] = kStageDrift;
    }
}
void PanelStep(uint32_t port, uint16_t now) {
    const bool tvs = g_fe.screen == kScreenTvs;
    const uint32_t bit = 1u << port;
    uint32_t& panel = PanelOf(port);
    const bool picked = (g_fe.ready & bit) != 0;
    const bool toLeft = (now & (PAD_BUTTON_LEFT | PAD_TRIGGER_L)) != 0;
    const bool toRight = (now & (PAD_BUTTON_RIGHT | PAD_TRIGGER_R)) != 0;
    if (!picked && (toLeft || toRight)) {
        const uint32_t to = toLeft ? 0u : 1u;
        if (to != panel) {
            panel = to;
            Sfx(kSndMove, port);
        }
    } else if ((now & PAD_BUTTON_A) != 0 && !picked) {
        if (PanelCount(panel, true) >= FePanelCap()) {
            Sfx(kSndCant, port);
            RT_LOGF("eight-view", "front end: %s: player %u can't join %s: it has %u%c", tvs ? "screens" : "teams", port + 1,
                    tvs ? (panel == 0 ? "TV 1" : "TV 2") : (panel == 0 ? "red" : "blue"), FePanelCap(), 10);
        } else if (((g_fe.ready | bit) & g_fe.joined) == g_fe.joined && OneTeam()) {
            Sfx(kSndCant, port);
            RT_LOGF("eight-view", "front end: %s: player %u's pick refused, everyone is on one %s%c", tvs ? "screens" : "teams", port + 1, tvs ? "TV" : "team", 10);
        } else {
            Sfx(kSndOk, port, std::min(std::popcount(g_fe.ready & g_fe.joined), 7)); // (the note: picks before it)
            g_fe.ready |= bit;
        }
    } else if ((now & PAD_BUTTON_B) != 0 && picked) {
        g_fe.ready &= ~bit;
        Sfx(kSndBack, port);
    } else if ((now & PAD_BUTTON_B) != 0) {
        if (GroupPress(port, tvs ? "B on Screens" : "B on Teams")) PanelGroupBack(port);
    } else if ((now & PAD_BUTTON_Y) != 0 && !tvs && Leads(port)) {
        RandomTeams(port);
    }
}
bool PanelsDone() { return g_fe.joined != 0 && (g_fe.ready & g_fe.joined) == g_fe.joined; }
// The teams or TVs as picked, for the log (and the checks): "red 1 3 5, blue 2 4 6".
std::string PanelList(bool tvs) {
    std::string out[2];
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0) out[(tvs ? g_fe.tvOf[p] : g_fe.team[p]) % 2] += " " + std::to_string(p + 1);
    }
    return std::string(tvs ? "TV 1" : "red") + out[0] + (tvs ? ", TV 2" : ", blue") + out[1];
}
// The test (MKW_TEST_FRONT_END): Characters & Vehicles with a mix of stages (as mockup 2); its steps count from now.
void EnterTestChars() {
    ToCharacters();
    g_fe.testCharsAt = g_fe.pageFrames;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        static constexpr uint32_t kMix[4] = {kStageDone, kStageDrift, kStageCharacter, kStageVehicle};
        g_fe.stage[p] = kMix[p % 4];
        g_fe.slot[p] = p % 12;
        g_fe.drift[p] = p % 3 == 1 ? 0u : 1u; // a mix of Modern and Classic
        if (RaceLinkAgrees() && RaceLinkSide() == 1) { // (Test-Link -Agree: nothing like game 1's)
            g_fe.card[p] = (p * 3 + 10) % 24, g_fe.slot[p] = (p * 5 + 7) % 12, g_fe.drift[p] = 1 - g_fe.drift[p];
        }
    }
    // MKW_TEST_FRONT_END_CHAR_PILE=<card>[:<players>]: players 1-N (all by default) on that card (doc 109: who is on a
    // card, for a picture), still at their mix of stages: some choosing on it, some having picked it.
    if (const char* pile = EnvSwitches::Get("MKW_TEST_FRONT_END_CHAR_PILE"); pile != nullptr) {
        char* end = nullptr;
        const unsigned long card = std::strtoul(pile, &end, 10);
        const unsigned long count = end != nullptr && *end == ':' ? std::strtoul(end + 1, nullptr, 10) : PAD_MAX_CONTROLLERS;
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && p < count && card < 24; ++p) g_fe.card[p] = static_cast<uint32_t>(card);
        RT_LOGF("eight-view", "front end: test: players 1-%lu on card %lu%c", std::min<unsigned long>(count, PAD_MAX_CONTROLLERS), card, 10);
    }
    // MKW_TEST_FRONT_END_MII=1,3,6 (players): those players on a Mii card with a guest Mii each (the k-th listed the
    // k-th guest, outfit cards A, B by turn); one still at the character step has the chooser open, but player 3, who
    // the test's presses take from outfit B's card to A's, into the chooser, a Mii on and back, and A.
    if (const char* list = EnvSwitches::Get("MKW_TEST_FRONT_END_MII"); list != nullptr && MiisOn()) {
        uint32_t k = 0;
        for (const char* c = list; *c != 0;) {
            char* end = nullptr;
            const unsigned long player = std::strtoul(c, &end, 10);
            if (end == c) { ++c; continue; }
            c = end;
            if (player < 1 || player > PAD_MAX_CONTROLLERS) continue;
            const uint32_t port = static_cast<uint32_t>(player - 1);
            g_fe.card[port] = kMiiCard + k % 2;
            g_mii[port].index = static_cast<int32_t>(ConsoleMiis() + k % kGuestMiis);
            g_mii[port].outfit = k % 2;
            g_mii[port].load = true;
            g_mii[port].choosing = g_fe.stage[port] == kStageCharacter && port != 2;
            RT_LOGF("eight-view", "front end: test: player %u on the Mii card (guest %u)%c", port + 1, k % kGuestMiis, 10);
            ++k;
        }
    }
}
// The test on Teams / Screens: player 1 moves to the other panel, whose players pick (player 1's pick refused when
// that fills it); the first of them tries to move (picked: stays), unpicks and moves to player 1's old panel; player 1
// picks; a picture; the rest pick.
void PanelsTest() {
    const bool tvs = g_fe.screen == kScreenTvs;
    const uint32_t f = g_fe.screenFrames, hold = std::max<uint32_t>(TestHold(), 40);
    const uint32_t mover = Picker();
    if (mover >= PAD_MAX_CONTROLLERS) return;
    const auto Picked = [](uint32_t p) { return (g_fe.ready >> p & 1u) != 0; };
    // MKW_TEST_FRONT_END_PILE_PANEL=<n>: the first n players on the right panel (one too many there: how the page
    // shows it), for a picture; then the even split again and everyone picks. 100 + n: they stay there (an empty or an
    // uneven team).
    static const uint32_t s_pileValue = EnvU("MKW_TEST_FRONT_END_PILE_PANEL", 0), s_pile = s_pileValue % 100;
    if (s_pile > 0) {
        if (f == 1) {
            for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) PanelOf(p) = JoinRank(p) < s_pile ? 1u : 0u;
        } else if (f == hold - 5 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
            FrameCaptureNamed(tvs ? "fe-screens-pile" : "fe-teams-pile");
        } else if (f == hold) {
            if (s_pileValue >= 100) {} // (kept)
            else if (tvs) EvenTvs();
            else EvenTeams();
            for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
                if ((g_fe.joined >> p & 1u) != 0) PanelStep(p, PAD_BUTTON_A);
            }
        } else if (s_pileValue >= 100 && f == hold + 30 && !tvs && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
            FrameCaptureNamed("fe-teams-one");
        } else if (s_pileValue >= 100 && f == hold + 40) { // (everyone on one team with no CPUs: the last one switches)
            for (int32_t p = PAD_MAX_CONTROLLERS - 1; p >= 0; --p) {
                if ((g_fe.joined >> p & 1u) == 0 || (g_fe.ready >> p & 1u) != 0) continue;
                PanelStep(static_cast<uint32_t>(p), PAD_TRIGGER_L);
                PanelStep(static_cast<uint32_t>(p), PAD_BUTTON_A);
                break;
            }
        }
        return;
    }
    static uint32_t s_from = 0, s_partner = PAD_MAX_CONTROLLERS;
    // (Teams with L / R, Screens with left / right: both ways tested.)
    const uint16_t kTo[2] = {static_cast<uint16_t>(tvs ? PAD_BUTTON_LEFT : PAD_TRIGGER_L), static_cast<uint16_t>(tvs ? PAD_BUTTON_RIGHT : PAD_TRIGGER_R)};
    if (f == 4 && tvs) {
        // Screens: an uneven split. The last players on the mover's TV move over until the other has 8 (12 players: 2 move), or
        // everyone else: the mover's pick there is refused then.
        const uint32_t to = PanelOf(mover) ^ 1u;
        uint32_t there = 0;
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) there += (g_fe.joined >> p & 1u) != 0 && PanelOf(p) == to ? 1u : 0u;
        for (int32_t p = PAD_MAX_CONTROLLERS - 1; p >= 0 && there < kBankedScreens; --p) {
            const uint32_t q = static_cast<uint32_t>(p);
            if (q != mover && (g_fe.joined >> q & 1u) != 0 && PanelOf(q) != to) {
                PanelOf(q) = to;
                ++there;
            }
        }
    } else if (f == 5) {
        s_from = PanelOf(mover);
        PanelStep(mover, kTo[s_from ^ 1u]);
    } else if (f == 8) {
        s_partner = PAD_MAX_CONTROLLERS;
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if (p == mover || (g_fe.joined >> p & 1u) == 0 || PanelOf(p) != (s_from ^ 1u)) continue;
            if (s_partner == PAD_MAX_CONTROLLERS) s_partner = p;
            PanelStep(p, PAD_BUTTON_A);
        }
    } else if (f == 10) {
        PanelStep(mover, PAD_BUTTON_A); // (refused with the other panel full, or everyone there)
    } else if (f == 12 && s_partner < PAD_MAX_CONTROLLERS) {
        PanelStep(s_partner, kTo[s_from]); // (picked: stays put)
        if (Picked(s_partner)) PanelStep(s_partner, PAD_BUTTON_B);
    } else if (f == 14 && s_partner < PAD_MAX_CONTROLLERS) {
        PanelStep(s_partner, kTo[s_from]);
    } else if (f == 16 && !Picked(mover)) {
        PanelStep(mover, PAD_BUTTON_A);
    } else if (f == 18 && tvs && Picked(PAD_MAX_CONTROLLERS - 1)) {
        PanelStep(PAD_MAX_CONTROLLERS - 1, PAD_BUTTON_B); // (the picture: player 11 chosen, player 12 choosing)
    } else if (f == hold - 5 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed(tvs ? "fe-screens" : "fe-teams");
    } else if (f == hold) {
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if ((g_fe.joined >> p & 1u) != 0 && !Picked(p)) PanelStep(p, PAD_BUTTON_A);
        }
        RT_LOGF("eight-view", "front end: test: %s %s%c", tvs ? "screens" : "teams", PanelsDone() ? "all picked" : "NOT all picked", 10);
    }
}

// The votes in the draw, in the order they were cast (the draw's number counts along it): everyone's own; the
// countdown's (menu_front_end_countdown.part.h) only when it made them all.
uint32_t VoteRows(uint32_t* rows) {
    uint32_t n = 0, clocks = 0;
    std::string who;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0 || g_fe.vote[p] < 0) continue;
        rows[n++] = p;
        if (g_fe.clockVote[p]) ++clocks, who += " P" + std::to_string(p + 1);
    }
    if (clocks != 0) {
        RT_LOGF("eight-view", "front end: the clock's votes:%s: %s%c", who.c_str(), clocks < n ? "not in the draw" : "everyone's, all in the draw", 10);
        if (clocks < n) n = static_cast<uint32_t>(std::remove_if(rows, rows + n, [](uint32_t p) { return g_fe.clockVote[p]; }) - rows);
    }
    if (!front_end::g_votesByPort) std::sort(rows, rows + n, [](uint32_t a, uint32_t b) { return g_fe.voteOrder[a] < g_fe.voteOrder[b]; });
    return n;
}

// The game's online vote roulette (USA 0x80612DC8 starts it, 0x806123C8 steps it each frame; its constants at
// 0x80891E30-0x80891E48): the light starts on the list's first row at 0.3 rows a frame; each frame its place gains its
// speed and the speed loses 0.001, to no less than 0.03; each new row lights with sound 69; once the speed is under
// 0.05 and the light reaches the drawn row it stops there (sound 70) and the race follows 180 frames later. So at
// least about 44 hops over 4 s and more, whatever the number of votes.
constexpr float kRouletteSpeed = 0.3f, kRouletteSlowing = 0.001f, kRouletteMinSpeed = 0.03f, kRouletteStopSpeed = 0.05f;
constexpr uint32_t kRouletteToRace = 180;

// A vote (cursor index); once everyone joined has voted, one vote is drawn (each a ticket, as the game's online
// vote) and the roulette shows it: the light runs down the vote list twice and slows onto the drawn row.
void DrawWhenAllIn(int32_t drawn = -1);
bool CountdownUp(); // menu_front_end_countdown.part.h
void CastVote(uint32_t port, uint32_t index) {
    g_fe.vote[port] = static_cast<int32_t>(index % Picks());
    g_fe.voteOrder[port] = ++g_fe.votes;
    g_fe.clockVote[port] = CountdownUp(); // (at zero nobody's own presses count)
    Sfx(kSndVote, port);
    RT_LOGF("eight-view", "front end: vote: P%u %02X%s%c", port + 1, CourseAt(index % Picks()), g_fe.clockVote[port] ? " (the clock's)" : "", 10);
    DrawWhenAllIn();
}
// `drawn`: the draw is made already, by game 1 of two linked games (menu_front_end_link.part.h).
void DrawWhenAllIn(int32_t drawn) {
    if (g_fe.joined == 0 || g_fe.roulette || (drawn < 0 && LinkSeated() && LinkFollows())) return;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && g_fe.vote[p] < 0) {
            return;
        }
    }
    uint32_t rows[PAD_MAX_CONTROLLERS];
    const uint32_t n = VoteRows(rows);
    g_fe.oneCourse = std::all_of(rows, rows + n, [&](uint32_t p) { return g_fe.vote[p] == g_fe.vote[rows[0]]; });
    if (g_fe.oneCourse) {
        g_fe.drawn = static_cast<int32_t>(rows[0]);
        LinkDrawn(1);
        g_fe.voters = 0;
        g_fe.roulette = true; // (the votes are in: nobody takes theirs back)
        g_fe.hopIn = 20;      // (the last vote's own light first)
        return;
    }
    const uint32_t win = static_cast<uint32_t>(SDL_GetTicks() * 2654435761ull >> 9) % n;
    g_fe.drawn = drawn >= 0 && std::find(rows, rows + n, static_cast<uint32_t>(drawn)) != rows + n ? drawn : static_cast<int32_t>(rows[win]);
    LinkDrawn(1);
    g_fe.voters = n;
    std::sort(rows, rows + n); // (who is drawn is settled: the light goes down the rows as shown, by player number)
    std::copy(rows, rows + n, g_fe.voteRows.begin());
    g_fe.roulette = true;
    g_fe.hop = 0;
    g_fe.hops = static_cast<uint32_t>(std::find(rows, rows + n, static_cast<uint32_t>(g_fe.drawn)) - rows); // (the drawn row's place in the list)
    g_fe.rPos = 0.0f; // (the light starts on the first row)
    g_fe.rSpeed = kRouletteSpeed;
    g_fe.hopIn = 40; // (a moment on the full list first)
    Sfx(kSndHop, static_cast<uint32_t>(g_fe.drawn));
}

// Test switch MKW_TEST_FRONT_END_PILE=<course 0-31>, or one a player (4,4,12,...): the cursors start there (pictures of a full
// tile, votes for one course).
uint32_t TestPile(uint32_t p) {
    static const std::vector<uint32_t> s_at = [] {
        std::vector<uint32_t> at;
        const char* v = EnvSwitches::Get("MKW_TEST_FRONT_END_PILE");
        uint32_t c = 0;
        for (int used = 0; v != nullptr && std::sscanf(v, "%u%n", &c, &used) == 1; v += used + (v[used] == ',')) at.push_back(c);
        return at;
    }();
    return s_at.empty() ? 99u : s_at.size() == 1 ? s_at[0] : p < s_at.size() ? s_at[p] : 99u;
}

// Each frame on Courses: the roulette's hops (a sound each), the stop (the decide sound), then the race.
void DecideStep() {
    if (g_fe.decideIn != 0) {
        if (g_fe.decideIn == 110 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-decided"); // (test pictures)
        if (--g_fe.decideIn == 0) {
            g_fe.startWanted = true;
        }
        return;
    }
    if (!g_fe.roulette || g_fe.decided) {
        return;
    }
    if (g_fe.hopIn > 0) {
        --g_fe.hopIn;
        return;
    }
    if (g_fe.oneCourse) {
        g_fe.course = CourseAt(static_cast<uint32_t>(g_fe.vote[static_cast<uint32_t>(g_fe.drawn)]));
        g_fe.decided = true;
        g_fe.decideIn = kRouletteToRace;
        Sfx(kSndDecide, static_cast<uint32_t>(g_fe.drawn));
        RT_LOGF("eight-view", "front end: every vote is for %02X: no draw%c", g_fe.course, 10);
        return;
    }
    // (Test pictures, with MKW_CAPTURE_DIR: the roulette every 20 frames, for a strip.)
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        static uint32_t s_rouletteFrames = 0;
        if (s_rouletteFrames % 20 == 0 && s_rouletteFrames <= 600) {
            char name[32];
            std::snprintf(name, sizeof(name), "fe-roulette-%03u", s_rouletteFrames);
            FrameCaptureNamed(name);
        }
        ++s_rouletteFrames;
    }
    // (As the game's, a frame: the place gains the speed, the speed slows; a new row lights; slow and on the drawn row:
    // the stop.)
    g_fe.rPos += g_fe.rSpeed;
    g_fe.rSpeed = std::max(g_fe.rSpeed - kRouletteSlowing, kRouletteMinSpeed);
    const uint32_t at = static_cast<uint32_t>(g_fe.rPos);
    if (at == g_fe.hop) {
        return;
    }
    g_fe.hop = at;
    Sfx(kSndHop, static_cast<uint32_t>(g_fe.drawn));
    if (g_fe.rSpeed >= kRouletteStopSpeed || g_fe.hop % g_fe.voters != g_fe.hops) {
        return;
    }
    const uint32_t i = static_cast<uint32_t>(g_fe.vote[static_cast<uint32_t>(g_fe.drawn)]);
    g_fe.course = CourseAt(i);
    g_fe.decided = true;
    g_fe.decideIn = kRouletteToRace; // (the row flashes, the preview shows the course)
    Sfx(kSndDecide, static_cast<uint32_t>(g_fe.drawn));
    RT_LOGF("eight-view", "front end: the vote draws P%u's %02X (%u votes, %u hops), the light on P%u%c", g_fe.drawn + 1, g_fe.course, g_fe.voters,
            g_fe.hop, g_fe.voteRows[g_fe.hop % g_fe.voters] + 1, 10);
}

// The course page's cup columns (doc 110, the user's pick): Nitro and Retro by turns, each Nitro cup beside the Retro
// cup of its rank (Mushroom, Shell, Flower, Banana, Star, Leaf, Special, Lightning). A cup's column, a column's cup.
constexpr uint32_t kCupColumn[8] = {0, 2, 4, 6, 1, 3, 5, 7};
constexpr uint32_t kColumnCup[8] = {0, 4, 1, 5, 2, 6, 3, 7};

void CoursesGroupBack(uint32_t port) { // the page before, for everyone; after a race, Join
    if (LinkSeated()) LinkPagesLeave(), port = Picker();
    if (!g_fe.fromPicks) return HopToJoin(port);
    Sfx(kSndBack, port);
    if (TeamsMode()) {
        ToTeams(); // back to Teams (as they were, the picks to make again)
        return;
    }
    g_fe.screen = 1; // back to Characters & Vehicles, everyone on their drift again
    for (uint32_t& st : g_fe.stage) st = st == kStageDone ? kStageDrift : st;
}
void CoursesStep(uint32_t port, uint16_t now) {
    if (g_fe.roulette) {
        return; // (the vote is in)
    }
    uint32_t& at = g_fe.cursor[port];
    if (g_fe.vote[port] >= 0) { // voted: B takes it back
        if ((now & PAD_BUTTON_B) != 0) {
            g_fe.vote[port] = -1;
            g_fe.voteOrder[port] = 0;
            g_fe.tookBack[port] = g_fe.screenFrames + 1;
            Sfx(kSndBack, port);
        }
        return;
    }
    const uint32_t was = at;
    if (Battle()) { // (the arena page: a cup a column, its 5 arenas down it)
        if ((now & (PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT)) != 0) at = (at + 5) % 10;
        if ((now & PAD_BUTTON_UP) != 0) at = at / 5 * 5 + (at + 4) % 5;
        else if ((now & PAD_BUTTON_DOWN) != 0) at = at / 5 * 5 + (at + 1) % 5;
    } else { // (a cup a column, its 4 courses down it: left/right the next column's cup, the same row)
        if (front_end::g_courseRows[front_end::Tv(port) % 2]) { // (4:3: a cup a row; the directions swapped)
            uint16_t turned = 0;
            if ((now & PAD_BUTTON_LEFT) != 0) turned = PAD_BUTTON_UP;
            else if ((now & PAD_BUTTON_RIGHT) != 0) turned = PAD_BUTTON_DOWN;
            else if ((now & PAD_BUTTON_UP) != 0) turned = PAD_BUTTON_LEFT;
            else if ((now & PAD_BUTTON_DOWN) != 0) turned = PAD_BUTTON_RIGHT;
            now = static_cast<uint16_t>((now & ~(PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT | PAD_BUTTON_UP | PAD_BUTTON_DOWN)) | turned);
        }
        if ((now & PAD_BUTTON_LEFT) != 0) at = kColumnCup[(kCupColumn[at / 4 % 8] + 7) % 8] * 4 + at % 4;
        else if ((now & PAD_BUTTON_RIGHT) != 0) at = kColumnCup[(kCupColumn[at / 4 % 8] + 1) % 8] * 4 + at % 4;
        if ((now & PAD_BUTTON_UP) != 0) at = at / 4 * 4 + (at + 3) % 4;
        else if ((now & PAD_BUTTON_DOWN) != 0) at = at / 4 * 4 + (at + 1) % 4;
    }
    if (at != was) {
        Sfx(kSndMove, port);
        return;
    }
    if ((now & PAD_BUTTON_Y) != 0) {
        at = static_cast<uint32_t>((SDL_GetTicks() + port * 7919u) * 2654435761ull >> 11) % Picks();
        now |= PAD_BUTTON_A;
    }
    if ((now & PAD_BUTTON_A) != 0) {
        CastVote(port, at);
    } else if ((now & PAD_BUTTON_B) != 0) {
        // (Not with the B that took a vote back pressed twice: half a second.)
        if (!g_fe.fromPicks && g_fe.tookBack[port] != 0 && g_fe.screenFrames + 1 - g_fe.tookBack[port] < 30) return;
        if (GroupPress(port, "B on Courses")) CoursesGroupBack(port);
    }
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

// The CPUs' teams (after the players): each to the team with fewer racers so far, as the game's AssignCPUTeams evens
// the teams out around the players' picks.
uint32_t g_cpuTeams[2] = {};
uint32_t CpuTeam() {
    const uint32_t t = g_cpuTeams[1] < g_cpuTeams[0] ? 1u : 0u;
    ++g_cpuTeams[t];
    return t;
}
// Racer r's character from port's pick. A Mii only with its Mii loaded in slot r (a Mii id with no Mii crashes the
// race: doc 90), else the weight class's starter; players 1-4's also in SectionParams +300 (where the game's pages
// leave them: the picks' Mii count, MiisBefore, reads them).
uint32_t RaceCharacter(uint32_t port, uint32_t r) {
    uint32_t character = PortCharacter(port);
    if (OnMiiCard(port) && (g_mii[port].slot != static_cast<int32_t>(r) || MiiInSlot(r) == 0)) {
        static constexpr uint32_t kStandIn[3] = {6, 0, 11}; // Baby Mario, Mario, Wario
        character = kStandIn[PortWeight(port) % 3];
        RT_LOGF("eight-view", "front end: player %u's Mii isn't in slot %u; races as character %u%c", port + 1, r, character, 10);
    }
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (r < kNativeLocals && params.Valid()) params.Character(r).Set(character);
    return character;
}
void WriteScenario() {
    g_cpuTeams[0] = g_cpuTeams[1] = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && g_fe.teams; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && JoinRank(p) < g_fe.players) ++g_cpuTeams[g_fe.team[p] % 2];
    }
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
            racer.CharacterId().Set(RaceCharacter(port, r));
            racer.KartId().Set(RaceVehicle(port));
        } else {
            // (In a cup under way: who they were in its last race, unless a player has that character now.)
            CupCpu(r, racer);
        }
        // Players 1-4 local; players 5-N race as CPU entries their pads take over (as the pick pages leave them);
        // the CPUs after them none with CPU: None (as the game's rules page leaves them).
        racer.PlayerType().Set(r < locals                                  ? mkw::ScenarioPlayer::kTypeLocal
                               : r >= g_fe.players && CpusOff()          ? mkw::ScenarioPlayer::kTypeNone
                                                                           : mkw::ScenarioPlayer::kTypeCpu);
        racer.Team().Set(!g_fe.teams ? mkw::NoTeamInVs() : player ? g_fe.team[port] : CpuTeam());
    }
    const mkw::Settings settings = menu.Settings();
    const bool battle = g_fe.mode >= 2;
    // Battle as BattleModeSelect leaves it: 50cc, teams on, an arena (Block Plaza until milestone 4's course page).
    settings.CourseId().Set(battle ? (g_fe.course >= kFirstArena ? g_fe.course : kFirstArena) : g_fe.course);
    settings.EngineClass().Set(battle ? mkw::Settings::kCc50 : g_fe.cls == 3 ? mkw::Settings::kCc150 : g_fe.cls);
    settings.GameMode().Set(battle ? mkw::Settings::kGameModeBattle : mkw::Settings::kGameModeVs);
    settings.GameType().Set(0);
    settings.BattleType().Set(battle ? g_fe.mode - 2 : 0);
    // (In battle too, as the game's own battle settings page writes them, doc 115 section 11.)
    const uint32_t cpuMode = CpusOff() ? 1u : CpuPick(), itemMode = ItemPick();
    settings.CpuMode().Set(cpuMode);
    settings.ItemMode().Set(itemMode);
    RT_LOGF("eight-view", "front end: rules: mode %u, %u players, CPUs %s, CPU level %u, items %u%c", g_fe.mode, g_fe.players, CpusOff() ? "off" : "on", cpuMode,
            itemMode, 10);
    // The series (doc 102 1.1): the game keeps the points in the menu scenario's racers (+0xD8 the points before the
    // race, +0xDA after: GPVSLeaderboardTotal reads them); its first race starts them at 0, the next ones keep them.
    settings.RaceNumber().Set(static_cast<uint8_t>(std::min<uint32_t>(g_fe.seriesRaces, 255)));
    if (g_fe.seriesRaces == 0) {
        for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
            const uint32_t racer = menu.Player(r).Address();
            Memory::Write16(racer + 0xD8, 0);
            Memory::Write16(racer + 0xDA, 0);
        }
    } else {
        WriteCupTotals(menu);
    }
    WriteStartOrder(menu);
    // The teams' battle wins (the balls over the standings) are kept in SectionParams, and only the game's own main
    // menu clears them (MainMenu::OnActivate USA 0x8083179C), which we never pass: a second set began with the first
    // one's wins. As many balls as the set has battles (+100, the game's own "wins" rule).
    if (const mkw::SectionParams params = mkw::SectionParams::Get(); battle && params.Valid()) {
        if (g_fe.seriesRaces == 0) {
            params.BattleWins(0).Set(0);
            params.BattleWins(1).Set(0);
            params.BattleWinner().Set(mkw::SectionParams::kNoWinner);
        }
        params.RaceLimit().Set(SeriesLength());
    }
    MarkLastRace(true);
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
    g_screenSettings.chosen = g_fe.tvs >= 2 || LinkSeated(); // (two linked games: each is one TV of the race)
    // Racer r (the r-th joined port's player) on their port's TV: Screens' pick, else the even split, in order.
    // (The empty seats claim no TV: two_tv::ChoiceFor says why.)
    uint32_t ports = g_fe.joined;
    std::string log;
    const two_tv::Choice tvs = two_tv::ChoiceFor(g_fe.players, [&ports](uint32_t p) {
        const uint32_t port = ports != 0 ? static_cast<uint32_t>(std::countr_zero(ports)) : PAD_MAX_CONTROLLERS;
        ports &= ports - 1;
        if (LinkSeated()) return LinkedSeatElsewhere(p) == LinkFollows() ? 0 : 1;
        return port < PAD_MAX_CONTROLLERS ? static_cast<int>(front_end::Tv(port)) : -1;
    });
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        g_screenSettings.display[p] = static_cast<int8_t>(tvs[p]);
        if (p < g_fe.players) log += tvs[p] == 0 ? " 1" : " 2";
    }
    if (g_screenSettings.chosen) RT_LOGF("eight-view", "front end: screens: players 1-%u on TVs%s%c", g_fe.players, log.c_str(), 10);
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
    MKW_GUEST_NEXT(80635A3C)(ctx); // (the translation under our hook below, not the hook itself)
    ctx->gpr[3] = mgr;
    ctx->gpr[4] = 0;
    ctx->gpr[5] = 0xFF;
    MKW_GUEST_FUNC(80635AC8)(ctx);
    *ctx = saved;
}

// Everyone's drift, where the game's drift pages leave it: players 1-4 in SectionParams and their Input::Manager
// holders (through SetDriftType's hook, which keeps a Modern pick as the Simple controls for the race, as the
// game's own drift page does), players 5-N in the picks store with their character and vehicle (as the shared
// pages hand them to the race: eight_view_picks.cpp).
void SetDrifts(CpuContext* ctx) {
    const uint32_t mgr = Memory::Read32(MKW_ADDR(kSectionMgrInstance));
    const uint32_t input = Memory::Read32(MKW_ADDR(kInputManagerInstance));
    const uint32_t params = IsGuestPointer(mgr) ? Memory::Read32(mgr + 0x98) : 0u;
    uint32_t ports = g_fe.joined;
    std::string log;
    for (uint32_t r = 0; r < g_fe.players && ports != 0; ++r) {
        const uint32_t port = static_cast<uint32_t>(std::countr_zero(ports));
        ports &= ports - 1;
        const bool modern = g_fe.drift[port] == 0;
        log += modern ? " M" : " C";
        if (r < kNativeLocals) {
            if (IsGuestPointer(params)) {
                mkw::SectionParams(params).Drift(r).Set(modern ? mkw::SectionParams::kDriftFirstButton
                                                               : mkw::SectionParams::kDriftSecondButton);
            }
            if (IsGuestPointer(input)) {
                const CpuContext saved = *ctx;
                ctx->gpr[3] = input + 4 + r * 236;
                ctx->gpr[4] = modern ? 1u : 0u; // 1 automatic (the first button, Modern), 0 manual
                RealControllerHolder_SetDriftType_80520f2c(ctx);
                *ctx = saved;
            }
        } else {
            const uint32_t i = r - kNativeLocals;
            EightViewPickSet(ExtraPick::kCharacter, i, PortCharacter(port));
            EightViewPickSet(ExtraPick::kVehicle, i, RaceVehicle(port));
            EightViewPickSet(ExtraPick::kDrift, i, modern ? mkw::SectionParams::kDriftFirstButton : mkw::SectionParams::kDriftSecondButton);
        }
    }
    if (g_fe.players > kNativeLocals && !EightViewPicksSetShared()) {
        RT_LOGF("eight-view", "front end: players 5-%u's picks didn't reach the store%c", g_fe.players, 10);
    }
    RT_LOGF("eight-view", "front end: drift (M Modern, C Classic):%s%c", log.c_str(), 10);
}

void SwapPlayers(uint32_t a, uint32_t b); // menu_front_end_players.part.h
// Two players' places traded: their controllers, and everything they picked with them.
void SwapSeats(uint32_t from, uint32_t r) {
    PAD_HLE_TradePorts(from, r);
    std::swap(g_fe.card[from], g_fe.card[r]);
    std::swap(g_mii[from], g_mii[r]);
    std::swap(g_fe.slot[from], g_fe.slot[r]);
    std::swap(g_fe.drift[from], g_fe.drift[r]);
    std::swap(g_fe.stage[from], g_fe.stage[r]);
    std::swap(g_fe.last[from], g_fe.last[r]);
    std::swap(g_fe.team[from], g_fe.team[r]);
    std::swap(g_fe.tvOf[from], g_fe.tvOf[r]);
    std::swap(g_fe.goneFor[from], g_fe.goneFor[r]); // (whether their controller is there: PadWait)
    SwapLead(from, r);
    if (((g_fe.seen >> from ^ g_fe.seen >> r) & 1u) != 0) g_fe.seen ^= 1u << from | 1u << r;
    SwapTags(from, r);
    SwapCupIds(from, r);
    SwapPlayers(from, r);
}
// Players 1-N with no gaps (one left mid-lobby: the ones after move down, their controllers and picks with them).
void CloseGaps() {
    const uint32_t n = JoinedCount();
    const bool teamsKept = g_fe.teamsFor == g_fe.joined, tvsKept = g_fe.tvsFor == g_fe.joined;
    for (uint32_t r = 0; r < n; ++r) {
        if ((g_fe.joined >> r & 1u) != 0) continue;
        const uint32_t from = static_cast<uint32_t>(std::countr_zero(g_fe.joined & ~((1u << r) - 1u)));
        SwapSeats(from, r);
        g_fe.joined = (g_fe.joined & ~(1u << from)) | (1u << r);
        RT_LOGF("eight-view", "front end: player %u is now player %u (port %u)%c", from + 1, r + 1, r + 1, 10);
    }
    if (teamsKept) g_fe.teamsFor = g_fe.joined;
    if (tvsKept) g_fe.tvsFor = g_fe.joined;
}

void StartRace(CpuContext* ctx) {
    if (!SuddenOn()) { // (its players have their seats already, and keep their numbers on the pages)
        CloseGaps();
        SeatCupPlayers();
    }
    g_fe.players = std::clamp<uint32_t>(JoinedCount(), FewestHere(), kMaxLocals);
    g_fe.teams = g_fe.mode != 0;
    TagsKeepPicks();
    LoadRaceMiis(ctx);
    WriteScenario();
    SetMenuState();
    SetPadSlots(ctx);
    SetDrifts(ctx);
    // The Mii store into the race's racers (SectionParams::CopyMiisToRacedata, USA 0x805CDBFC: slot r -> menu racer r,
    // empty slots skipped), as the game's character page does on each pick; players 5-12's picks do it too.
    bool anyMii = false;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) anyMii = anyMii || ((g_fe.joined >> p & 1u) != 0 && OnMiiCard(p));
    if (const mkw::SectionParams params = mkw::SectionParams::Get(); anyMii && params.Valid()) {
        const CpuContext saved = *ctx;
        ctx->gpr[3] = params.Address();
        MKW_GUEST_FUNC(805E39D8)(ctx); // SectionParams::CopyMiisToRacedata
        *ctx = saved;
        RT_LOGF("eight-view", "front end: race: the Mii store copied into the racers%c", 10);
    }
    // The menu's local count (SectionParams +292), as the game's pages leave it: 2-4, or 4 with players 5-N (the
    // CPU-pick fixes and the battle vehicles check it), and the race section for that many locals (0x20-0x23 VS,
    // 0x24-0x27 team VS, 0x28-0x2B battle).
    const uint32_t locals = std::min<uint32_t>(g_fe.players, kNativeLocals);
    if (const mkw::SectionParams params = mkw::SectionParams::Get(); params.Valid()) params.MenuPlayerCount().Set(locals);
    const uint32_t section = (g_fe.mode >= 2 ? kSectionBattle4 : g_fe.teams ? kSectionTeamVs4 : kSectionVs4) - (kNativeLocals - locals);
    cup_twist::SetTwist(static_cast<cup_twist::Twist>(CupTwist()));
    ++g_fe.seriesRaces;
    g_fe.startAt = NowSeconds();
    if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
        RT_LOGF("eight-view", "front end: menu racers:%s%c", RacerList(racedata.Menu()).c_str(), 10);
    }
    if (g_fe.mode >= 2) { // (FEBATTLE8: every player on a standard kart or bike)
        uint32_t odd = 0;
        for (uint32_t r = 0; r < g_fe.players; ++r) {
            const uint32_t v = mkw::Racedata::Get().Valid() ? mkw::Racedata::Get().Menu().Player(r).KartId().Get() : 0;
            if (v > 2 && (v < 18 || v > 20)) {
                ++odd;
                RT_LOGF("eight-view", "front end: battle vehicles: player %u on vehicle %u, not a standard kart or bike%c", r + 1, v, 10);
            }
        }
        if (odd == 0) RT_LOGF("eight-view", "front end: battle vehicles: every player on a standard kart or bike%c", 10);
    }
    RT_LOGF("eight-view", "front end: start: %u players, %u TV%s%s, course 0x%02X, section 0x%02X, race %u of %u (%.2f s on our page)%c",
            g_fe.players, g_fe.tvs, g_fe.tvs > 1 ? "s" : "", g_fe.teams ? ", teams" : "", g_fe.course, section,
            g_fe.seriesRaces, SeriesLength(), g_fe.startAt - g_fe.pageShownAt, 10);
    g_fe.racing = true;
    g_fe.leaving = true;
    g_fe.onPage = false;
    g_fe.sounds.clear(); // (a sound still waiting would play on our page after the race)
    g_fe.raceFrames = 0;
    g_fe.endFrames = 0;
    g_fe.quitDone = false;
    ChangeSection(ctx, section);
}

// The lobby's cursor and values (doc 102 redo mockup 1): up / down the rows, left / right picks in the row.
uint32_t& RowValue(uint32_t row, uint32_t& count) {
    static uint32_t none = 0;
    switch (row) {
    case kRowMode: count = 4; return g_fe.mode;
    case kRowClass: count = 4; return g_fe.cls;
    case kRowCpu: count = 4; return CpuPick();
    case kRowItems: count = 4; return ItemPick();
    case kRowCourses: count = 3; return g_fe.courses;
    case kRowRaces: count = static_cast<uint32_t>(kRaceCounts.size()); return g_fe.races;
    case kRowTwist: count = 7; return g_fe.twist;
    default: count = 0; return none;
    }
}
void Change(int step) {
    if (g_fe.focus == kRowScreens) {
        g_fe.tvs = g_fe.tvs == 1 ? 2 : 1;
        return;
    }
    uint32_t n = 0;
    uint32_t& v = RowValue(g_fe.focus, n);
    if (n == 0) {
        return;
    }
    if (g_fe.focus == kRowRaces) { // the race count stops at its ends (as the game's Race Count arrows)
        v = static_cast<uint32_t>(std::clamp<int>(static_cast<int>(v) + step, 0, static_cast<int>(n) - 1));
    } else {
        v = (v + n + static_cast<uint32_t>(step + static_cast<int>(n))) % n;
    }
}
// A row's option k picked (the mouse).
void PickOption(uint32_t row, uint32_t k) {
    if (!RowShown(row)) return;
    g_fe.focus = row;
    if (row == kRowScreens) {
        g_fe.tvs = k == 0 ? 1 : 2;
        return;
    }
    uint32_t n = 0;
    uint32_t& v = RowValue(row, n);
    if (k < n) {
        v = k;
    }
}
// The sound of the cursor coming onto a row: the Rules page's radio rows, its Race Count up-down, the OK button.
uint32_t RowInSound(uint32_t row) { return row == kRowRaces || row == kRowTwist ? kSndUdIn : row == kRowStart ? kSndMove : kSndRowIn; }
// A row's value changed by `step` (left / right), with its sound; a value at its end (Races) doesn't move.
void ChangeWithSound(int step, uint32_t port) {
    uint32_t n = 0;
    const uint32_t before = g_fe.focus == kRowScreens ? g_fe.tvs : RowValue(g_fe.focus, n);
    Change(step);
    const uint32_t after = g_fe.focus == kRowScreens ? g_fe.tvs : RowValue(g_fe.focus, n);
    if (before != after) {
        Sfx(g_fe.focus == kRowRaces || g_fe.focus == kRowTwist ? (step > 0 ? kSndRight : kSndLeft) : kSndOptIn, port);
    }
}
// Up / down the rows (off the top or bottom: round to the other end, as the game's menus), left / right picks.
void Move(uint16_t now, uint32_t port) {
    uint32_t& f = g_fe.focus;
    if ((now & PAD_BUTTON_UP) != 0) {
        do f = (f + kRows - 1) % kRows; while (!RowShown(f));
        Sfx(RowInSound(f), port);
    } else if ((now & PAD_BUTTON_DOWN) != 0) {
        do f = (f + 1) % kRows; while (!RowShown(f));
        Sfx(RowInSound(f), port);
    } else if ((now & PAD_BUTTON_RIGHT) != 0) {
        ChangeWithSound(1, port);
    } else if ((now & PAD_BUTTON_LEFT) != 0) {
        ChangeWithSound(-1, port);
    }
}
constexpr uint32_t kGoAfterJoin = 40;
// The page change (doc 108 fix 1). The OK animation's length (common_w004_menu_text_light_01_ok.brlan, 31 frames: the
// PushButton delay the game's pages pass to Menu::LoadNextPageWithDelayById); B goes back at once, as the game's
// pages do (no delay). Presses wait kPageChangeHold frames after the page changes: the old page out and the new one
// in (front_end_page.cpp kPageOutFrames + kPageGapFrames + kPageInFrames: 11 + 3 + 11).
constexpr uint32_t kOkDelayFrames = 31;
constexpr uint32_t kPageChangeHold = 25;
void ChangeAfterOk(std::function<void()> change) {
    g_feNext = std::move(change);
    g_fe.nextIn = kOkDelayFrames;
}
bool PageChanging() { return g_fe.nextIn > 0 || g_fe.hold > 0; }
void EnterTestChars();
bool TryStart(uint32_t port) {
    if (JoinedCount() < FewestHere()) {
        g_fe.refused = 90;
        Sfx(kSndCant, port);
        return false;
    }
    Sfx(kSndOk, port);
    ++page_change::g_started;
    SaveRules();
    // (The page changes once Go's OK animation has played, as the game's buttons: ChangeAfterOk.)
    ChangeAfterOk([] {
        g_fe.rulesOpen = false; // (back from the race: Join)
        if (HopOn()) HopGo();
        else if (TvsPageShown()) ToTvs();
        else ToCharacters();
    });
    return true;
}
bool LobbyPress(uint32_t port, uint16_t now);
#include "menu_front_end_tags.part.h"
#include "menu_front_end_pointer.part.h"
#include "menu_front_end_cups.part.h"
#include "menu_front_end_hop.part.h"
#include "menu_front_end_early.part.h"
#include "menu_front_end_players.part.h"
uint32_t CupTwist() { return g_cup.twist; }
#include "menu_front_end_link.part.h"
#include "menu_front_end_address.part.h"
// A player leaves on Join. False: not yet (HopJoinQuiet).
bool LobbyLeave(uint32_t port) {
    if ((g_fe.joined >> port & 1u) == 0 || HopJoinQuiet()) return false;
    const uint32_t was = g_fe.joined;
    if (g_tags[port].letters) LettersClose(port); // (taken out while typing a name)
    g_tags[port] = {};
    g_fe.joined &= ~(1u << port);
    HopLeft(port, was);
    LeadUpdate();
    Sfx(kSndBack, port);
    RT_LOGF("eight-view", "front end: port %u left (%u in)%c", port + 1, JoinedCount(), 10);
    return true;
}
bool LobbyPress(uint32_t port, uint16_t now) { // (port: the player it moves to on a join)
    const uint32_t bit = 1u << port;
    if ((now & PAD_BUTTON_B) != 0 && !g_fe.rulesOpen && g_fe.joined == 0 && !HopJoinQuiet()) { // (nobody is in)
        ToMainMenu(port);
        return false;
    }
    if ((g_fe.joined & bit) == 0) {
        if ((now & (PAD_BUTTON_A | PAD_BUTTON_START)) != 0) {
            // Onto the lowest free player, as the game's connect page moves a joining controller onto the next
            // player's port (menu_texts.part.h): the players stay 1-N with no gaps, so racer r is on port r (the
            // race reads players 1-4 on ports 1-4, players 5-N on the extra ports 5-N).
            const uint32_t lowest = static_cast<uint32_t>(std::countr_zero(~g_fe.joined));
            if (lowest < port) {
                PAD_HLE_TradePorts(port, lowest);
                g_fe.last[lowest] = static_cast<uint16_t>(g_fe.last[port] | now); // (its A is no new press there)
                g_fe.last[port] = 0;
                std::swap(g_fe.dirs[port], g_fe.dirs[lowest]);
                std::swap(g_fe.dirFor[port], g_fe.dirFor[lowest]);
                RT_LOGF("eight-view", "front end: the controller on port %u joins as player %u (moved to port %u)%c", port + 1,
                        lowest + 1, lowest + 1, 10);
                port = lowest;
            }
            const uint32_t joinBit = 1u << port;
            const uint32_t was = g_fe.joined;
            g_fe.joined |= joinBit;
            g_cup.id[port] = 0; // (someone new, unless their name tag is in the night's list)
            g_fe.joinedAt = g_fe.pageFrames;
            TagJoined(port);
            HopJoined(port, was);
            LeadUpdate();
            Sfx(kSndJoin, port);
            RT_LOGF("eight-view", "front end: port %u joined (%u in)%c", port + 1, JoinedCount(), 10);
        }
        return false;
    }
    if (g_fe.rulesOpen && !GroupPress(port, "press on the rules", (now & (PAD_BUTTON_A | PAD_BUTTON_B | PAD_BUTTON_START)) == 0)) return false;
    if ((now & PAD_BUTTON_B) != 0 && g_fe.rulesOpen) {
        g_fe.rulesOpen = false;
        Sfx(kSndBack, port);
        RT_LOGF("eight-view", "front end: rules closed%c", 10);
        return false;
    }
    if ((now & PAD_BUTTON_B) != 0 && TagBack(port)) return false; // (the keyboard's or the list's)
    if ((now & PAD_BUTTON_B) != 0 && HopJoinQuiet()) return false; // (the B that came here pressed once more)
    if ((now & PAD_BUTTON_B) != 0) {
        if (JoinedCount() == 1) ToMainMenu(port); // (alone: nobody to leave it to)
        else if (Leads(port)) LeaveHoldStart(); // (held for a second: menu_front_end_lead.part.h)
        else (void)LobbyLeave(port);
        return false;
    }
    if (!g_fe.rulesOpen) {
        PointerPress(port, now); // Join: the pointers (menu_front_end_pointer.part.h)
        return false;
    }
    Move(now, port);
    if ((now & PAD_BUTTON_START) != 0 || ((now & PAD_BUTTON_A) != 0 && g_fe.focus == kRowStart)) {
        TryStart(port);
    } else if ((now & PAD_BUTTON_A) != 0 && g_fe.focus + 1 < kRows) {
        do ++g_fe.focus; while (!RowShown(g_fe.focus)); // A on a row: on to the next (its pick stands), as a radio row's OK
        Sfx(kSndRowOk, port);
        ++page_change::g_pressed;
    }
    return false;
}

void TakeClicks(bool waiting) {
    std::vector<Click> clicks;
    {
        const std::lock_guard<std::mutex> lock(g_clickMutex);
        clicks.swap(g_clicks);
    }
    if (waiting) {
        return; // (a controller gone: the page waits for it, the mouse too)
    }
    for (const Click& c : clicks) {
        const uint32_t port = g_fe.mousePort;
        if (LinkWaiting()) {
            if (c.kind == front_end::kClickBack) LinkTakeBack();
            break;
        }
        if (AskOpen()) { // (the question takes them all)
            if (c.kind == front_end::kClickAsk) AskClick(c.index);
            else if (c.kind == front_end::kClickBack) AskClick(0);
            break;
        }
        switch (c.kind) {
        case front_end::kClickOption: PickOption(c.index / 8, c.index % 8); Sfx(kSndRowOk, port); break;
        case front_end::kClickRuleLeft:
        case front_end::kClickRuleRight:
            g_fe.focus = c.index;
            ChangeWithSound(c.kind == front_end::kClickRuleRight ? 1 : -1, port);
            break;
        case front_end::kClickStart: g_fe.focus = kRowStart; TryStart(port); break;
        case front_end::kClickCard:
            if (c.index >= CardCount()) {
                break;
            } else if (port < PAD_MAX_CONTROLLERS && g_fe.stage[port] == kStageCharacter && kCards[c.index].character == 0xFF) {
                Sfx(kSndCant, port);
            } else if (port < PAD_MAX_CONTROLLERS && g_fe.stage[port] == kStageCharacter && (c.index == kMiiCard || c.index == kMiiCardB)) {
                g_fe.card[port] = c.index; // the Mii chooser (as A on the card)
                if (!g_mii[port].choosing) CharsStep(port, PAD_BUTTON_A);
            } else if (port < PAD_MAX_CONTROLLERS && g_fe.stage[port] == kStageCharacter) {
                g_mii[port].choosing = false;
                g_fe.card[port] = c.index;
                Sfx(kSndOk, port, PickStep(port, kStageCharacter));
                Sfx(kVoice | 0, port);
                g_fe.stage[port] = kStageVehicle;
            }
            break;
        case front_end::kClickBox: g_fe.mousePort = c.index; break;
        case front_end::kClickVehicleLeft:
        case front_end::kClickVehicleRight:
            g_fe.mousePort = c.index;
            if (g_fe.stage[c.index] == kStageVehicle) {
                StepVehicle(c.index, c.kind == front_end::kClickVehicleRight ? 1 : -1);
                Sfx(c.kind == front_end::kClickVehicleRight ? kSndRight : kSndLeft, c.index);
                ArrowPressed(c.index, c.kind == front_end::kClickVehicleRight);
            } else if (g_fe.stage[c.index] == kStageCharacter && OnMiiCard(c.index) && g_mii[c.index].choosing) {
                // (The arrows round a Mii being chosen, doc 106: the next or the last Mii, as right / left.)
                MiiChooserStep(c.index, c.kind == front_end::kClickVehicleRight ? PAD_BUTTON_RIGHT : PAD_BUTTON_LEFT);
            }
            break;
        case front_end::kClickVehicleSlot: { // one of the 12: the cursor goes there, and on the one it is on, picks it
            const uint32_t p = c.index / 16, slot = c.index % 16;
            if (p >= PAD_MAX_CONTROLLERS || slot >= 12 || (g_fe.joined >> p & 1u) == 0) break;
            g_fe.mousePort = p;
            if (g_fe.stage[p] != kStageVehicle) break;
            if (SlotShown(p) == slot) {
                CharsStep(p, PAD_BUTTON_A);
            } else {
                g_fe.slot[p] = slot;
                Sfx(kSndMove, p);
            }
            break;
        }
        case front_end::kClickVehicle: // the vehicle picked (or picked again)
            g_fe.mousePort = c.index;
            if (g_fe.stage[c.index] != kStageCharacter) {
                Sfx(kSndOk, c.index, PickStep(c.index, kStageVehicle));
                Sfx(kVoice | 1, c.index);
                g_fe.stage[c.index] = kStageDrift;
            }
            break;
        case front_end::kClickDriftLeft:
        case front_end::kClickDriftRight:
            g_fe.mousePort = c.index;
            if (g_fe.stage[c.index] == kStageDrift) {
                g_fe.drift[c.index] ^= 1u;
                Sfx(kSndMove, c.index);
            }
            break;
        case front_end::kClickDrift: // the drift picked (or picked again)
            g_fe.mousePort = c.index;
            if (g_fe.stage[c.index] >= kStageDrift) {
                const bool pick = g_fe.stage[c.index] == kStageDrift;
                Sfx(pick ? kSndOk : kSndBack, c.index, pick ? PickStep(c.index, kStageDrift) : -1);
                g_fe.stage[c.index] = pick ? kStageDone : kStageDrift;
            }
            break;
        case front_end::kClickRules: // Join's Change rules
            if (g_fe.screen == 0 && !g_fe.rulesOpen) {
                if (Picker() < PAD_MAX_CONTROLLERS) OpenRules(Picker());
            }
            break;
        case front_end::kClickPlayers: // Join's Players
            if (g_fe.screen == 0 && !g_fe.rulesOpen && !PlayersOpen() && Picker() < PAD_MAX_CONTROLLERS) OpenPlayers(Picker());
            break;
        case front_end::kClickPlayerCard:
        case front_end::kClickPlayerFlip:
        case front_end::kClickPlayerButton: PlayersClick(c.kind, c.index); break;
        case front_end::kClickCupOver: CupClick(c.index); break;
        case front_end::kClickRandomTeams:
            if (g_fe.screen == kScreenTeams && Picker() < PAD_MAX_CONTROLLERS) RandomTeams(Picker());
            break;
        case front_end::kClickEnd: // Join's End cup, or End the night
            if (g_fe.screen == 0 && !g_fe.rulesOpen && !PlayersOpen() && Picker() < PAD_MAX_CONTROLLERS) OpenAsk(Picker());
            break;
        case front_end::kClickAddress:
            if (g_fe.screen == kScreenAddress) AddressPick(c.index, std::min<uint32_t>(Picker(), PAD_MAX_CONTROLLERS - 1));
            break;
        case front_end::kClickBack: { // the Back button: a B press, as from the player the mouse acts for
            // Where that is a page back for everyone, it is the leader's press, whoever's box the mouse was on.
            const uint32_t p = port < PAD_MAX_CONTROLLERS && (g_fe.joined >> port & 1u) != 0 ? port : Picker(), lead = Picker();
            if (g_fe.screen == kScreenAddress) {
                ToMainMenu(0);
                break;
            }
            if (g_fe.screen == kScreenHomes) {
                LinkTakeBack();
                break;
            }
            if (g_fe.screen == kScreenGlobe) break; // (LinkWaiting's, above)
            if (g_fe.screen == 0 && !g_fe.rulesOpen && !PlayersOpen() && g_fe.joined == 0) {
                ToMainMenu(0);
                break;
            }
            if (p >= PAD_MAX_CONTROLLERS || lead >= PAD_MAX_CONTROLLERS) break;
            if (PlayersOpen()) {
                const players_page::Zone zone = g_players.cursors[p].zone;
                PlayersPress(zone == players_page::Zone::Names || zone == players_page::Zone::Off ? lead : p, PAD_BUTTON_B);
            } else if (g_fe.screen == 0) {
                if (g_fe.rulesOpen) (void)LobbyPress(lead, PAD_BUTTON_B);
                else if (TagBack(p)) break;
                else if (JoinedCount() == 1) ToMainMenu(p);
                else (void)LobbyLeave(p); // (a joined player leaves; a click is no slip: at once)
            } else if (g_fe.screen == 1) {
                if (g_fe.stage[p] == kStageCharacter && !g_mii[p].choosing) CharsGroupBack(lead);
                else CharsStep(p, PAD_BUTTON_B);
            } else if (CupScreen()) {
                if (g_fe.screen == kScreenStandings) HopToJoin(lead);
                else if (!g_night.over) CupClick(2);
            } else if (PanelScreen()) {
                if ((g_fe.ready >> p & 1u) != 0) PanelStep(p, PAD_BUTTON_B);
                else PanelGroupBack(lead);
            } else if (!g_fe.roulette) {
                if (g_fe.vote[p] >= 0) CoursesStep(p, PAD_BUTTON_B); // (a vote taken back; then back to the picks, or to Join)
                else CoursesGroupBack(lead);
            }
            break;
        }
        case front_end::kClickCup:
        case front_end::kClickCourse: { // a cup: its row; a course: the vote (for the player the mouse acts for)
            const uint32_t p = port < PAD_MAX_CONTROLLERS && (g_fe.joined >> port & 1u) != 0 && !LinkedSeatElsewhere(port) ? port : Picker();
            if (p >= PAD_MAX_CONTROLLERS || g_fe.vote[p] >= 0 || g_fe.roulette) break;
            const uint32_t to = c.kind != front_end::kClickCup ? c.index % Picks()
                                : Battle()                     ? c.index % 2 * 5 + g_fe.cursor[p] % 5
                                                               : c.index % 8 * 4 + g_fe.cursor[p] % 4;
            if (to != g_fe.cursor[p]) {
                g_fe.cursor[p] = to;
                Sfx(kSndMove, p);
            }
            if (c.kind == front_end::kClickCourse) CastVote(p, to);
            break;
        }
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
        } else if (IsGuestPointer(vt)) {  // log only: any guest pointer (no region-specific range)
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
                // (Page 98, back from a race with 2 players, clears that on its "Add a Wii Remote" and its Back every
                // frame after this: their layouts' root panes hidden too, nw4r::lyt::Pane's visible flag.)
                if (const uint32_t root = Memory::Read32(control + 0xBC); IsGuestPointer(root)) {
                    Memory::Write8(root + 0xBB, static_cast<uint8_t>(Memory::Read8(root + 0xBB) & ~1u));
                }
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

// The frame's sounds through the game's own player: Page::PlaySound(page, sound, player -1) on the page at the top
// of the section's stack (the game's pages under ours are still up), as the game's pages play B's sound; the voices
// as the pick pages play them (PlayPickVoice: the character's, by its card). One sound id plays at most every
// kSoundGap frames and one voice every kVoiceGap, so 12 players moving at once don't stack. The OK sound gets its
// note by the order of picking (the game's pick pages, PickSoundNote). Logged with MKW_TEST_SOUNDLOG or the test.
// The game's waving flag behind our page (doc 102 section 8.4). Section 0x54's layers include the BackModel page
// (0x5C), whose BackGroundModelControl (+456) shows the background model, but it asks for none (-1) until the
// game's Multiplayer page picks VS or Battle (Pages::MultiPlayer::OnExternalButtonSelect: RequestModel 2 for VS, 3
// for battle). We ask as it does, whenever the model wanted changes; the control's own update brings it in.
void ShowBackModel(CpuContext* ctx) {
    static const int32_t s_test = static_cast<int32_t>(EnvU("MKW_TEST_FRONT_END_BACK_MODEL", 99));
    const int32_t want = s_test != 99 ? s_test : (g_fe.mode >= 2 ? 3 : 2);
    if (g_fe.backModel == want) {
        return;
    }
    const uint32_t back = mkw::SectionMgr::Get().Section().Page(0x5C);
    if (!IsPage(back, 0x5C)) {
        return;
    }
    g_fe.backModel = want;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = back + 456;
    ctx->gpr[4] = static_cast<uint32_t>(want);
    MKW_GUEST_FUNC(805F2E84)(ctx); // BackGroundModelControl::RequestModel
    *ctx = saved;
    RT_LOGF("eight-view", "front end: background model %d%c", want, 10);
}

void FlushSounds(CpuContext* ctx) {
    ++g_fe.frame;
    if (g_fe.sounds.empty()) {
        return;
    }
    static const bool s_log = EnvSwitches::Get("MKW_TEST_SOUNDLOG") != nullptr || g_fe.testStart > 0;
    const uint32_t section = mkw::SectionMgr::Get().Section().Address();
    const uint32_t depth = IsGuestPointer(section) ? Memory::Read32(section + 892) : 0u;
    const uint32_t page = depth > 0 && depth <= 10 ? Memory::Read32(section + 852 + (depth - 1) * 4) : 0u;
    for (const FrontEnd::Sound& snd : g_fe.sounds) {
        if ((snd.id & kVoice) != 0) {
            const uint32_t character = PortCharacter(snd.port % PAD_MAX_CONTROLLERS);
            if (character >= kFirstMiiCharacter || (g_fe.voiceAt != 0 && g_fe.frame - g_fe.voiceAt < kVoiceGap)) {
                continue;
            }
            g_fe.voiceAt = g_fe.frame;
            PlayPickVoice(ctx, character, snd.port % kNativeLocals, snd.id & 0xFFu);
            if (s_log) {
                RT_LOGF("eight-view", "front end: sound: voice %u (character 0x%02X) for player %u%c", snd.id & 0xFFu, character,
                        snd.port + 1, 10);
            }
            continue;
        }
        uint32_t& at = g_fe.soundAt[snd.id & 0xFFu];
        if (!IsGuestPointer(page) || (at != 0 && g_fe.frame - at < kSoundGap)) {
            continue;
        }
        at = g_fe.frame;
        const CpuContext saved = *ctx;
        ctx->gpr[3] = page;
        ctx->gpr[4] = snd.id;
        ctx->gpr[5] = 0xFFFFFFFFu;
        MKW_GUEST_FUNC(80602CF8)(ctx); // Page::PlaySound
        *ctx = saved;
        int16_t note = 0;
        if (snd.step >= 0 && snd.id == kSndOk) {
            const uint32_t handle = MKW_GADDR(809C282C); // the menu sound player's SoundHandle
            const uint32_t sound = Memory::Read32(handle);
            if (IsGuestPointer(sound) && Memory::Read32(sound + 0x90) == kSndOk) {
                note = MenuNote(static_cast<uint32_t>(snd.step));
                ctx->gpr[3] = handle;
                ctx->gpr[4] = static_cast<uint32_t>(static_cast<int32_t>(note)); // value
                ctx->gpr[5] = 0;                                                  // variable 0
                MKW_GUEST_FUNC(80717C48)(ctx); // Audio::Manager::WriteSeqVariable
                *ctx = saved;
            }
        }
        if (s_log) {
            RT_LOGF("eight-view", "front end: sound %u for player %u%s%c", snd.id, snd.port + 1,
                    snd.step >= 0 ? (" (pick " + std::to_string(snd.step + 1) + ", note " + std::to_string(note) + ")").c_str() : "", 10);
        }
    }
    g_fe.sounds.clear();
}

// Test switch MKW_TEST_FRONT_END_DEMO=1 (for a recording): ports 1-6 hold buttons on a script, through the same pad
// read as real pads (the hold-to-repeat included): six players join, the cursor runs down and up the rules (held),
// the class and the mode change and back, Start; on Characters & Vehicles everyone moves, picks a character, a
// vehicle and a drift, player 1 steps back with B and picks again; on Courses everyone moves and votes (one Y,
// one B and a vote again), player 1 last, and the vote is drawn. Frames from each page's start.
struct DemoHold {
    uint32_t screen, frame, port, frames;
    uint16_t buttons;
    int8_t stickX = 0, stickY = 0;
};
constexpr uint16_t kA = PAD_BUTTON_A, kB = PAD_BUTTON_B, kUp = PAD_BUTTON_UP, kDown = PAD_BUTTON_DOWN, kLeft = PAD_BUTTON_LEFT,
                   kRight = PAD_BUTTON_RIGHT, kStart = PAD_BUTTON_START, kY = PAD_BUTTON_Y;
constexpr DemoHold kDemo[] = {
    {0, 40, 0, 4, kA}, {0, 52, 1, 4, kA}, {0, 64, 2, 4, kA}, {0, 76, 3, 4, kA}, {0, 88, 4, 4, kA}, {0, 100, 5, 4, kA},
    {0, 56, 0, 48, 0, 70, -6}, {0, 106, 0, 14, 0, 0, -70}, {0, 130, 0, 4, kA}, // (the stick: to Go, down to Change rules)
    {0, 178, 0, 62, kDown}, {0, 270, 0, 35, kUp}, {0, 330, 0, 4, kUp}, {0, 360, 0, 4, kRight}, {0, 390, 0, 4, kLeft},
    {0, 420, 1, 4, kUp}, {0, 450, 1, 4, kRight}, {0, 480, 1, 4, kLeft}, {0, 500, 0, 4, kB}, {0, 560, 0, 4, kStart},
    {0, 572, 0, 4, kA}, {1, 3, 0, 4, kA}, // (A again after Start, and on the page coming in: both dropped, doc 108 fix 1)
    {1, 30, 0, 35, kRight}, {1, 32, 1, 4, kDown}, {1, 34, 2, 4, kLeft}, {1, 50, 3, 4, kDown}, {1, 52, 4, 4, kRight},
    {1, 54, 5, 4, kDown}, {1, 90, 0, 4, kA}, {1, 100, 1, 4, kA}, {1, 110, 2, 4, kA}, {1, 130, 0, 4, kRight},
    {1, 145, 0, 4, kRight}, {1, 165, 0, 4, kA}, {1, 185, 0, 4, kRight}, {1, 205, 0, 4, kA}, {1, 235, 0, 4, kB},
    {1, 260, 0, 4, kA}, {1, 280, 1, 4, kRight}, {1, 295, 1, 4, kA}, {1, 310, 1, 4, kA}, {1, 280, 2, 4, kLeft},
    {1, 300, 2, 4, kA}, {1, 318, 2, 4, kA}, {1, 330, 3, 4, kA}, {1, 345, 3, 4, kA}, {1, 360, 3, 4, kA},
    {1, 333, 4, 4, kA}, {1, 348, 4, 4, kA}, {1, 363, 4, 4, kA}, {1, 336, 5, 4, kA}, {1, 351, 5, 4, kA}, {1, 366, 5, 4, kA},
    {2, 30, 0, 4, kRight}, {2, 50, 0, 20, kDown}, {2, 40, 1, 4, kDown}, {2, 60, 1, 4, kRight}, {2, 80, 1, 4, kA},
    {2, 45, 2, 4, kUp}, {2, 70, 2, 4, kA}, {2, 55, 3, 4, kLeft}, {2, 90, 3, 4, kA}, {2, 65, 4, 4, kY},
    {2, 75, 5, 4, kDown}, {2, 95, 5, 4, kRight}, {2, 110, 5, 4, kA}, {2, 130, 1, 4, kB}, {2, 150, 1, 4, kRight},
    {2, 170, 1, 4, kA}, {2, 200, 0, 4, kA}};
// With MKW_TEST_FRONT_END_TAGS=<file> too: Join's part is the name tags' instead. 2 players, no tag in the file (FETAGMAKE):
// player 1 names themself with the D-pad, player 2 tries the same name (refused; player 1's
// Shift, off meanwhile, isn't theirs), backs out to No tag; Go waits for
// them meanwhile; player 1 cycles and opens the list. The next run on that file (FETAGFIND): player 1's controller has its tag
// and last picks back, player 2 finds it taken. 12 players: everyone naming at once, for a picture.
constexpr DemoHold kTagMake[] = {
    {0, 40, 0, 4, kA}, {0, 52, 1, 4, kA}, {0, 66, 0, 4, kA}, {0, 80, 0, 4, kA}, {0, 90, 0, 4, kRight}, {0, 98, 0, 4, kA}, {0, 103, 0, 2, kY}, {0, 106, 0, 4, kDown}, {0, 114, 0, 4, kA},
    {0, 122, 0, 4, kStart}, {0, 78, 1, 4, kA}, {0, 90, 1, 4, kLeft}, {0, 130, 1, 4, kA}, {0, 140, 1, 4, kRight}, {0, 148, 1, 4, kA}, {0, 153, 1, 2, kY}, {0, 156, 1, 4, kDown}, {0, 164, 1, 4, kA},
    {0, 172, 1, 4, kStart}, {0, 180, 0, 4, kStart}, {0, 188, 1, 4, kB}, {0, 196, 1, 4, kB}, {0, 204, 1, 4, kB}, {0, 212, 1, 4, kB}, {0, 240, 1, 4, kA},
    {0, 250, 0, 4, kRight}, {0, 262, 0, 4, kLeft}, {0, 275, 0, 4, kY}, {0, 300, 0, 4, kA}, {0, 320, 0, 4, kStart}};
constexpr DemoHold kTagFind[] = {{0, 40, 0, 4, kA}, {0, 52, 1, 4, kA}, {0, 80, 1, 4, kUp}, {0, 88, 1, 4, kA}, {0, 96, 1, 4, kUp}, {0, 104, 1, 4, kA}, {0, 150, 0, 4, kStart}};
void TagParty(PADStatus* statuses, uint32_t at) {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        statuses[p].err = PAD_ERR_NONE;
        const auto hold = [&](uint32_t from, uint16_t button) { if (at >= from && at < from + 4) statuses[p].button |= button; };
        hold(36 + p * 3, kA);
        if (p % 3 == 0) { // the letters (player 7 hits their Shift now and then)
            if (p == 6) hold(130, kY), hold(178, kY);
            hold(100, kA);
            for (uint32_t k = 0; k < p / 2 + 1; ++k) hold(116 + k * 16, kA), hold(124 + k * 16, k % 2 == 0 ? kRight : kUp);
        } else if (p % 3 == 1) { // the list
            for (uint32_t k = 0; k < p / 2 + 1; ++k) hold(100 + k * 8, kUp);
        } else { // on a tag, taken from the list
            for (uint32_t k = 0; k < p / 2 + 1; ++k) hold(100 + k * 8, kUp);
            hold(156, kA);
        }
        // Then everyone done (the letters: OK; the list: B, no tag), Go, and on through the pages.
        if (p % 3 == 0) hold(240, kStart);
        else if (p % 3 == 1) hold(240, kB);
        if (p == 0) for (uint32_t k = 0; k < 5; ++k) hold(300 + k * 40, kStart);
    }
}
#include "menu_front_end_music.part.h"
void DemoPads(PADStatus* statuses) {
    static const bool s_on = EnvSwitches::Get("MKW_TEST_FRONT_END_DEMO") != nullptr;
    static uint32_t s_screen = 0xFFFFFFFFu, s_from = 0;
    if (PlayersTest() != nullptr) return PlayersTestPads(statuses);
    if (MusicTest()) return MusicTestPads(statuses);
    if (!s_on || g_fe.visits != 1) {
        return;
    }
    if (g_fe.screen != s_screen) {
        s_screen = g_fe.screen;
        s_from = g_fe.pageFrames;
    }
    const uint32_t at = g_fe.pageFrames - s_from;
    for (uint32_t p = 0; p < 6; ++p) {
        statuses[p].err = PAD_ERR_NONE; // (headless has no pads there)
    }
    static const bool s_tags = EnvSwitches::Get("MKW_TEST_FRONT_END_TAGS") != nullptr;
    static const bool s_find = s_tags && (TagsLoad(), !front_end_profiles::All().empty());
    if (s_tags && g_fe.screen == kScreenLobby) {
        if (g_fe.players == PAD_MAX_CONTROLLERS) TagParty(statuses, at);
        const auto play = [&](const DemoHold* d, size_t n) {
            for (size_t i = 0; i < n && g_fe.players == 2; ++i) {
                if (at >= d[i].frame && at < d[i].frame + d[i].frames) statuses[d[i].port].button |= d[i].buttons;
            }
        };
        play(s_find ? kTagFind : kTagMake, s_find ? std::size(kTagFind) : std::size(kTagMake));
        if ((at == 119 || at == 185 || at == 290) && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
            FrameCaptureNamed(at == 119 ? "fe-tags-1" : at == 185 ? "fe-tags-2" : "fe-tags-3");
        }
    }
    for (const DemoHold& d : kDemo) {
        if (s_tags && d.screen == kScreenLobby) continue;
        const uint32_t from = d.frame + (d.screen != kScreenLobby && d.frame >= 30 ? page_change::kChangeFrames - 25 : 0); // (once the page is in)
        if (d.screen == g_fe.screen && at >= from && at < from + d.frames) {
            statuses[d.port].button |= d.buttons;
            if (d.stickX != 0 || d.stickY != 0) statuses[d.port].stickX = d.stickX, statuses[d.port].stickY = d.stickY;
        }
    }
}

// The pad's presses this frame, as the game's menus read a pad (ReadExtraStep): buttons when they go down; a
// direction (the D-pad if any of it is down, else the stick past 40, held while past 30) at once, then every 15
// frames while held.
// (The stick only while no pointer has it: stickDirs.)
uint16_t PadPresses(uint32_t p, const PADStatus& status, bool stickDirs = true) {
    constexpr uint16_t kDirs = PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
    const bool there = status.err == PAD_ERR_NONE;
    const uint16_t held = there ? status.button : 0;
    const uint16_t now = static_cast<uint16_t>(held & ~g_fe.last[p] & ~kDirs);
    g_fe.last[p] = held;
    uint32_t dirs = 0;
    if ((held & kDirs) != 0) {
        dirs |= (held & PAD_BUTTON_UP) ? 1u : (held & PAD_BUTTON_DOWN) ? 2u : 0u;
        dirs |= (held & PAD_BUTTON_RIGHT) ? 4u : (held & PAD_BUTTON_LEFT) ? 8u : 0u;
    } else if (there && stickDirs) {
        constexpr int32_t kOn = 40, kHold = 30;
        const auto past = [&](uint32_t bit) { return (g_fe.dirs[p] & bit) != 0 ? kHold : kOn; };
        if (status.stickY > past(1u)) dirs |= 1u;
        else if (status.stickY < -past(2u)) dirs |= 2u;
        if (status.stickX > past(4u)) dirs |= 4u;
        else if (status.stickX < -past(8u)) dirs |= 8u;
    }
    g_fe.dirFor[p] = dirs == 0 ? 0u : dirs != g_fe.dirs[p] ? 1u : g_fe.dirFor[p] + 1;
    g_fe.dirs[p] = dirs;
    const uint32_t f = g_fe.dirFor[p];
    if (f == 0 || !(f == 1 || (f > 15 && (f - 1) % 15 == 0))) {
        return now;
    }
    return static_cast<uint16_t>(now | ((dirs & 1u) ? PAD_BUTTON_UP : 0) | ((dirs & 2u) ? PAD_BUTTON_DOWN : 0) |
                                 ((dirs & 4u) ? PAD_BUTTON_RIGHT : 0) | ((dirs & 8u) ? PAD_BUTTON_LEFT : 0));
}

// A joined player's controller that drops out: the game's own reconnect window (Pages::RecognizePad, as everywhere else
// in the game: "Communication with the controller has been interrupted. Please press the A Button.", Common.bmg 9900,
// with the player's light-pattern icon), driven as the race and the game's menus drive it (eight_view/pads.part.h): a
// SectionPad slot written as that pad's after each SectionPad::Update, its new id only while the pad is there, so
// SectionPad::GetFirstDeactivatedPad finds it and the game shows its window, which waits for the pad and its A.
// - Players 1-4: their own slot (0-3), with the input manager's holder for their port, as the race has them (SetPadSlots;
//   the game's own colour set and icon for the slot). Players 5-12: slot 4, lent (EightViewPads, SlotUser::FrontEnd)
//   with the made menu controller for their pad (eight_view_picks.cpp), as the game's menus do for them (MenuLock, which
//   stands down while our page is up).
// - Gone: PAD_ERR_NO_CONTROLLER for EightViewPads::kMissingReads reads in a row (a Bluetooth blip isn't a drop), on a
//   port whose pad was there since it joined (so the tests' joined ports with no pad never wait). One at a time, the
//   lowest port first.
// - While the window is up our page steps aside (front_end_page.cpp: hidden, so the game's window shows on the game's
//   own backdrop), the game's pages aren't hidden, the waited-for pad's input goes to the game, and no press, click,
//   vote draw or timed step goes on. The slot is let go 2 s after the pad's A (the window plays its way out; MenuLock's
//   timing), or 10 s after the pad came back without one; then our page is back where it was.
// - A spare controller (on no joined player's port) that presses A becomes the player's (doc 39 rule 6, as
//   MenuLockTakeSpareController): the window then sees that pad, and its A.
// Test switch MKW_TEST_FE_PAD_DROP=<frame>[,<port 1-12, default 6>]: on the first visit that port reads as unplugged
// from that page frame for 90 frames; 30 frames after it is back it presses A (with MKW_CAPTURE_DIR a picture,
// fe-padwait, 80 frames into the wait, and fe-padwait-back once it is back, before its A).
// MKW_FRONT_END_PADWAIT=game (experimental: in section 0x54 the game never opens it, Dec 19): the game's own window (above; our page steps aside while it is up). Otherwise (drawn, the
// default): our page draws the game's window itself over the page (front_end_page.cpp DrawPadWindow, from the game's
// own layout and art: pad_recognize common_w055 / w056), and the page stays where it is underneath; A on the pad closes
// it at once (no slot is written, the game's pages see nothing).
bool GameWindowMode() {
    static const bool s_game = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_PADWAIT");
        return v != nullptr && std::strcmp(v, "game") == 0;
    }();
    return s_game;
}

struct PadWindow {
    bool slotSaved = false;     // players 1-4: their slot as it was, and whether its mask bit was set
    std::array<uint32_t, 4> saved{};
    bool savedBit = false;
    uint32_t sectionPad = 0;
    bool present = false;       // the pad is there (this read)
    uint32_t holder = 0;        // players 5-12: the made menu holder for their pad (EightViewFrontEndAfterInputUpdate)
    uint32_t backFor = 0, sinceA = 0;
    // Carry on without them: how long each player here has held Y since the window came up (a Y held before it: let go first).
    std::array<uint32_t, PAD_MAX_CONTROLLERS> held{};
    uint32_t armed = 0, hold = 0; // (hold: the longest)
    bool canCarryOn = false;      // someone is here to hold it
    uint32_t asks = 0;            // whose Y it is
};
PadWindow g_padWin;
constexpr uint32_t kCarryOnHold = 90; // (1.5 s)

// Test switch MKW_TEST_FE_PAD_DROP=carry,<page>:<frame>:<player>[,...]: on that page (kScreen*), from that frame of it on, that
// player's controller reads as unplugged for good; each entry once, in order. 60 frames into the window the first other player here holds Y
// until the game carries on without them. On Sudden death someone sitting out presses A first, 30 frames in: their
// controller is taken, nothing may come of it. Everyone else's controllers read as there. Pictures fe-carry-<page>.
struct CarryDrop { uint32_t screen = 0, frame = 0, player = 0; bool gone = false, left = false; };
std::vector<CarryDrop>& CarryDrops() {
    static std::vector<CarryDrop> s_drops = [] {
        std::vector<CarryDrop> drops;
        const char* v = EnvSwitches::Get("MKW_TEST_FE_PAD_DROP");
        if (v == nullptr || std::strncmp(v, "carry", 5) != 0) return drops;
        for (v = std::strchr(v, ','); v != nullptr; v = std::strchr(v + 1, ',')) {
            CarryDrop d;
            if (std::sscanf(v, ",%u:%u:%u", &d.screen, &d.frame, &d.player) == 3 && d.player >= 1 && d.player <= PAD_MAX_CONTROLLERS) drops.push_back(d);
        }
        return drops;
    }();
    return s_drops;
}
void CarryTestPads(PADStatus* statuses) {
    std::vector<CarryDrop>& drops = CarryDrops();
    if (drops.empty()) return;
    const uint32_t in = SeatsIn();
    const auto next = std::find_if(drops.begin(), drops.end(), [](const CarryDrop& d) { return !d.gone; });
    for (auto d = next; d != drops.end() && g_fe.waitPort < 0 && g_fe.screen == next->screen && !PageChanging(); ++d) { // (the same page and frame: together)
        if (d->screen != next->screen || d->frame != next->frame || (g_fe.screen == 0 ? g_fe.pageFrames : g_fe.screenFrames) < d->frame) break;
        d->gone = true;
        RT_LOGF("eight-view", "front end: test: player %u unplugged for good on page %u (MKW_TEST_FE_PAD_DROP)%c", d->player, g_fe.screen, 10);
    }
    uint32_t gone = 0;
    for (CarryDrop& d : drops) { // (left: at the next race their number is someone else's)
        const uint32_t seat = 1u << SuddenSeatOf(d.player - 1);
        d.left = d.left || (d.gone && (in & seat) == 0);
        gone |= d.gone && !d.left ? seat : 0u;
    }
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((in >> p & 1u) == 0) continue;
        statuses[p] = PADStatus{};
        statuses[p].err = (gone >> p & 1u) != 0 ? PAD_ERR_NO_CONTROLLER : PAD_ERR_NONE;
    }
    if (g_fe.screen == kScreenTeams && g_fe.waitPort < 0 && g_fe.screenFrames == 40 && TeamEmpty()) { // (a side left empty: one changes over)
        PanelStep(Picker(), g_fe.team[Picker()] % 2 == 0 ? PAD_BUTTON_RIGHT : PAD_BUTTON_LEFT);
    }
    const uint32_t f = g_fe.waitFrames;
    const uint32_t others = in & ~gone, out = others & ~g_fe.joined;
    if (g_fe.waitPort < 0) return;
    if (f == 30 && out != 0) {
        const uint32_t p = static_cast<uint32_t>(std::countr_zero(out));
        RT_LOGF("eight-view", "front end: test: player %u, sitting out, presses A%c", SuddenPortOf(p) + 1, 10);
        statuses[p].button = PAD_BUTTON_A;
    }
    if (f >= 60 && others != 0) statuses[LeadAmong(others)].button = PAD_BUTTON_Y;
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr && (f == 50 || f == 120)) {
        FrameCaptureNamed(("fe-carry-" + std::to_string(g_fe.screen) + (f == 50 ? "" : "-held")).c_str());
    }
}

void PadWindowLetGo(const char* why) {
    const int32_t port = g_fe.waitPort;
    if (port >= 0 && port < static_cast<int32_t>(kNativeLocals) && g_padWin.slotSaved && IsGuestPointer(g_padWin.sectionPad)) {
        const uint32_t slot = g_padWin.sectionPad + 4 + static_cast<uint32_t>(port) * 16;
        for (uint32_t k = 0; k < 4; ++k) {
            Memory::Write32(slot + k * 4, g_padWin.saved[k]);
        }
        const uint32_t mask = Memory::Read32(g_padWin.sectionPad + EightViewPads::kSectionPadMask);
        const uint32_t bit = 1u << static_cast<uint32_t>(port);
        Memory::Write32(g_padWin.sectionPad + EightViewPads::kSectionPadMask, g_padWin.savedBit ? (mask | bit) : (mask & ~bit));
    }
    EightViewPads::ReturnSlot(EightViewPads::SlotUser::FrontEnd, why);
    if (port >= 0) {
        RT_LOGF("eight-view", "front end: player %d's reconnect window let go (%s); our page is back%c", port + 1, why, 10);
    }
    g_padWin = {};
    g_fe.waitPort = -1;
    g_fe.waitFrames = 0;
}

bool PadWait(PADStatus* statuses) {
    static const std::array<uint32_t, 2> s_drop = [] {
        std::array<uint32_t, 2> d{0, 5};
        if (const char* v = EnvSwitches::Get("MKW_TEST_FE_PAD_DROP")) {
            unsigned frame = 0, port = 6;
            const int n = std::sscanf(v, "%u,%u", &frame, &port);
            d[0] = n >= 1 ? frame : 0;
            d[1] = port >= 1 && port <= PAD_MAX_CONTROLLERS ? port - 1 : 5;
        }
        return d;
    }();
    if (s_drop[0] > 0 && g_fe.visits == 1) {
        PADStatus& s = statuses[s_drop[1]];
        const uint32_t at = g_fe.pageFrames;
        if (at == s_drop[0]) {
            RT_LOGF("eight-view", "front end: test: port %u unplugged (MKW_TEST_FE_PAD_DROP)%c", s_drop[1] + 1, 10);
        }
        if (at >= s_drop[0] && at < s_drop[0] + 90) {
            s = PADStatus{};
            s.err = PAD_ERR_NO_CONTROLLER;
        } else if (at >= s_drop[0] + 120 && at < s_drop[0] + 124) {
            s.err = PAD_ERR_NONE;
            s.button |= PAD_BUTTON_A;
        }
    }
    CarryTestPads(statuses);
    const uint32_t in = SeatsIn(); // (sitting out of sudden death is still in)
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        const uint32_t bit = 1u << p;
        if ((in & bit) == 0) {
            g_fe.seen &= ~bit;
            g_fe.goneFor[p] = 0;
        } else if (statuses[p].err == PAD_ERR_NONE) {
            g_fe.seen |= bit;
            g_fe.goneFor[p] = 0;
        } else if (statuses[p].err == PAD_ERR_NO_CONTROLLER && (g_fe.seen & bit) != 0) {
            ++g_fe.goneFor[p];
        }
    }
    if (g_fe.waitPort < 0) {
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if ((g_fe.joined >> p & 1u) != 0 && g_fe.goneFor[p] >= EightViewPads::kMissingReads) {
                g_fe.waitPort = static_cast<int32_t>(p);
                g_fe.waitFrames = 0;
                g_padWin = {};
                RT_LOGF("eight-view", "front end: player %u's controller went away; the game's reconnect window waits for it%c", p + 1, 10);
                if (!GameWindowMode()) {
                    Sfx(kSndPadWinOpen, p);
                }
                break;
            }
        }
        if (g_fe.waitPort < 0) {
            return false;
        }
    }
    const uint32_t port = static_cast<uint32_t>(g_fe.waitPort);
    ++g_fe.waitFrames;
    if (g_fe.waitFrames == 4 && s_drop[0] > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed("fe-padwait-open"); // (opening, 3 frames in)
    }
    if ((g_fe.waitFrames == 80 || g_fe.waitFrames == 105) && s_drop[0] > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed(g_fe.waitFrames == 80 ? "fe-padwait" : "fe-padwait-back"); // (gone; back, before its A)
    }
    // Every pad's presses are read (so a button held through the wait isn't a press on our page after it).
    bool a = false;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        const uint16_t now = PadPresses(p, statuses[p]);
        a |= p == port && statuses[p].err == PAD_ERR_NONE && (now & PAD_BUTTON_A) != 0;
    }
    g_padWin.present = statuses[port].err == PAD_ERR_NONE;
    const bool test = !CarryDrops().empty(); // (the ports' own controllers)
    if (!g_padWin.present && (test || !PAD_HLE_TestPadsActive())) {
        // A spare controller's A: on none of the joined players' ports, it becomes this player's (as F10 would); the
        // game's window then sees it there, with the A still down.
        for (uint32_t c = 0; c < (test ? PAD_MAX_CONTROLLERS : PADCount()); ++c) {
            if (test ? (statuses[c].button & PAD_BUTTON_A) == 0 : !EightViewPads::PressedA(c)) {
                continue;
            }
            bool taken = false;
            for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
                taken |= p != port && (in >> p & 1u) != 0 && (test ? static_cast<int32_t>(p) : PortPadIndex(p)) == static_cast<int32_t>(c);
            }
            if (taken) {
                RT_LOGF("eight-view", "front end: controller %u pressed A at the window; it is someone's already%c", c + 1, 10);
                continue;
            }
            if (test) {
                // (nothing to hand over)
            } else if (port < kNativeLocals) {
                PADSetPortForIndex(c, port);
            } else {
                PAD_HLE_SetExtraPadChoice(port - kNativeLocals, static_cast<int32_t>(c));
            }
            RT_LOGF("eight-view", "front end: controller %u pressed A; it is player %u's now%c", c + 1, port + 1, 10);
            if (!GameWindowMode()) {
                Sfx(kSndJoin, port);
                Sfx(kSndPadWinClose, port);
                PAD_HLE_MaskAButton(port, 5); // (the A that took it isn't also a press on the page)
                PadWindowLetGo("a spare controller took the place");
                return true;
            }
            break;
        }
    }
    // Carry on without them: the leader holds Y, or with theirs gone whoever leads next (not A: a spare controller's A
    // takes the place).
    uint32_t here = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) here |= p != port && (in >> p & 1u) != 0 && statuses[p].err == PAD_ERR_NONE ? 1u << p : 0u;
    g_padWin.asks = LeadAmong(here);
    g_padWin.hold = 0;
    g_padWin.canCarryOn = false;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && !g_padWin.present && !GameWindowMode(); ++p) {
        if (p != g_padWin.asks) {
            g_padWin.held[p] = 0;
            continue;
        }
        g_padWin.canCarryOn = true;
        const bool y = (statuses[p].button & PAD_BUTTON_Y) != 0;
        if (!y) g_padWin.armed |= 1u << p;
        g_padWin.held[p] = y && (g_padWin.armed >> p & 1u) != 0 ? g_padWin.held[p] + 1 : 0;
        g_padWin.hold = std::max(g_padWin.hold, g_padWin.held[p]);
        if (g_padWin.held[p] >= kCarryOnHold) {
            RT_LOGF("eight-view", "front end: player %u held Y: carry on without player %u%c", SuddenPortOf(p) + 1, SuddenPortOf(port) + 1, 10);
            Sfx(kSndBack, port);
            PadWindowLetGo("carried on without them");
            CarryOnWithout(port);
            return true;
        }
    }
    if (g_padWin.present) {
        if (g_padWin.backFor == 0) {
            RT_LOGF("eight-view", "front end: player %u's controller is back%c", port + 1, 10);
            if (!GameWindowMode()) {
                Sfx(kSndJoin, port);
            }
        }
        ++g_padWin.backFor;
        if (g_padWin.backFor == 3 && s_drop[0] > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
            FrameCaptureNamed("fe-padwait-flash"); // (the entry_light flash, 2 frames in)
        }
        if (a && g_padWin.sinceA == 0) {
            g_padWin.sinceA = 1;
            RT_LOGF("eight-view", "front end: player %u pressed A; the %swindow closes (waited %u frames)%c", port + 1,
                    GameWindowMode() ? "game's " : "", g_fe.waitFrames, 10);
            if (!GameWindowMode()) {
                Sfx(kSndPadWinClose, port);
                PadWindowLetGo("A pressed");
                return true;
            }
        } else if (g_padWin.sinceA > 0) {
            ++g_padWin.sinceA;
        }
        if ((g_padWin.sinceA > 120 && g_padWin.backFor > 30) || g_padWin.backFor > 600) {
            PadWindowLetGo(g_padWin.sinceA > 0 ? "A pressed" : "back 10 s without an A");
            return true; // (this frame's presses are spent)
        }
    } else {
        g_padWin.backFor = 0;
        g_padWin.sinceA = 0;
    }
    return true;
}
} // namespace

// After each SectionPad::Update (eight_view_picks.cpp): the waited-for player's slot written as their pad's (new id only
// while it's there), so the game's own reconnect window asks for it.
void EightViewFrontEndAfterSectionPadUpdate(uint32_t sectionPad) {
    if (!front_end::Active() || g_fe.waitPort < 0 || !GameWindowMode() || !IsGuestPointer(sectionPad)) {
        return;
    }
    const uint32_t port = static_cast<uint32_t>(g_fe.waitPort);
    if (port < kNativeLocals) {
        const uint32_t input = Memory::Read32(MKW_ADDR(kInputManagerInstance));
        if (!IsGuestPointer(input)) {
            return;
        }
        const uint32_t slot = sectionPad + 4 + port * 16, bit = 1u << port;
        if (!g_padWin.slotSaved) {
            g_padWin.slotSaved = true;
            g_padWin.sectionPad = sectionPad;
            for (uint32_t k = 0; k < 4; ++k) {
                g_padWin.saved[k] = Memory::Read32(slot + k * 4);
            }
            g_padWin.savedBit = (Memory::Read32(sectionPad + EightViewPads::kSectionPadMask) & bit) != 0;
        }
        const uint32_t id = (port + 1) << 8 | 0x24; // a GameCube pad on the port (SectionPad::CalculateID)
        Memory::Write32(slot + 0, id);
        Memory::Write32(slot + 4, g_padWin.present ? id : 0u);
        Memory::Write32(slot + 8, 0);
        Memory::Write32(slot + 12, input + 4 + port * 236); // the input manager's holder for the port
        Memory::Write32(sectionPad + EightViewPads::kSectionPadMask, Memory::Read32(sectionPad + EightViewPads::kSectionPadMask) | bit);
        return;
    }
    const uint32_t extra = port - kNativeLocals;
    if (IsGuestPointer(g_padWin.holder) && EightViewPads::BorrowSlot(EightViewPads::SlotUser::FrontEnd, extra, sectionPad)) {
        EightViewPads::WriteSlot(sectionPad, g_padWin.holder, g_padWin.present);
    }
}

// After Input::Manager::Update (eight_view_picks.cpp): the waited-for player's holder reads their pad (the window takes
// its A). Players 1-4: the input manager's own holder, given its port's controller as for the race (SetPadSlots).
void EightViewFrontEndAfterInputUpdate(CpuContext* ctx, uint32_t manager) {
    if (!front_end::Active() || g_fe.waitPort < 0 || !GameWindowMode() || ctx == nullptr) {
        return;
    }
    const uint32_t port = static_cast<uint32_t>(g_fe.waitPort);
    if (port < kNativeLocals) {
        const uint32_t input = Memory::Read32(MKW_ADDR(kInputManagerInstance));
        if (!IsGuestPointer(input)) {
            return;
        }
        const uint32_t holder = input + 4 + port * 236, controller = input + 0x3BA0 + port * 176;
        if (Memory::Read32(holder + 8) != controller) {
            const CpuContext saved = *ctx;
            ctx->gpr[3] = holder;
            ctx->gpr[4] = controller;
            ctx->gpr[5] = 0;
            MKW_GUEST_FUNC(80521554)(ctx); // RealControllerHolder::SetController
            Memory::Write32(holder + 12, Memory::Read32(holder + 4));
            ctx->gpr[3] = holder + 200;
            ctx->gpr[4] = Memory::Read32(holder + 4);
            MKW_GUEST_FUNC(80522364)(ctx); // Input::ControllerParams::Fill
            *ctx = saved;
        }
        return;
    }
    const uint32_t extra = port - kNativeLocals;
    uint32_t controller = 0, holder = 0;
    if (EightViewMenuExtraController(ctx, extra, &controller, &holder)) {
        EightViewUpdateExtraController(ctx, extra, controller, holder, manager);
        g_padWin.holder = holder;
    }
}

namespace {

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

namespace {
void FrontEndModelsStep(CpuContext* ctx);              // menu_front_end_models.part.h
void FrontEndModelsBeforeSection(uint32_t section);    // menu_front_end_models.part.h
bool NightTestOn();                                    // menu_front_end_night_test.part.h, as the next
void NightTestRace();
#include "menu_front_end_countdown.part.h"
} // namespace

namespace title_hand_off {
void Step(CpuContext* ctx, uint32_t section); // title_hand_off.cpp
}

// The pad read (menu_texts.part.h EightViewRouteRead, last): our page's input, taken from the game's pages.
void EightViewFrontEndRead(PADStatus* statuses) {
    LogSectionTimes(CurrentSection());
    RaceLinkKeepTalking(CurrentSection() != kSectionMultiMenus); // (two linked games)
    music_log::Step(CurrentSection(), MusicLogMenus());
    if (!FrontEndOn()) {
        return;
    }
    const uint32_t section = CurrentSection();
    CpuContext* ctx = TryGetCpuContext();
    title_hand_off::Step(ctx, section); // the title's A: our page, not the license select (title_hand_off.cpp)
    if ((g_fe.testStart > 0 || MusicTest()) && !PAD_HLE_TestPadsUnplug()) {
        // Test: ports 1-N (up to 4) read as connected, as the menu boot's port 1 (headless has no pads there). (Not when
        // MKW_TEST_PADS unplugs one, case FERACEDROP: its virtual pads are all there but that one.)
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
            if (front_end::CoverOn()) HideGamePages(); // (they came through as our page left, doc 108)
            return;
        }
    }
    if (section == kSectionMultiMenus) {
        if (!g_fe.onPage) {
            g_fe.onPage = true;
            g_fe.backModel = -1;
            g_fe.pageFrames = 0;
            g_fe.joinedAt = 0u - 1000u; // (nobody has just joined: a join on the last visit made Go deaf around the same frame of this one)
            g_fe.pageShownAt = NowSeconds();
            g_fe.waitPort = -1;
            g_fe.goneFor.fill(0);
            g_fe.nextIn = 0;
            g_feNext = nullptr;
            ++g_fe.visits;
            if (g_fe.joinOnArrival != 0) {
                const bool in = (g_fe.joined & 1u) != 0; // (still there, from before the main menu)
                g_fe.joined |= g_fe.joinOnArrival; // (the main menu's A: that controller, on port 1, is player 1)
                g_fe.joinOnArrival = 0;
                if (!in) TagJoined(0);
            }
            RT_LOGF("eight-view", "front end: our page (visit %u)%s%c", g_fe.visits,
                    g_fe.racing ? ", back from the race" : "", 10);
            if (g_fe.racing && g_fe.endFrames > 0) {
                RT_LOGF("eight-view", "front end: back on our page %.2f s after the race ended (or Quit)%c",
                        NowSeconds() - g_fe.endAt, 10);
            }
            // Back from a race: the next one (the standings, then Courses or straight on), Cup is over at its end, or the Lobby after a Quit.
            g_fe.screen = 0;
            g_fe.fromPicks = false;
            if (g_fe.racing && g_fe.backReason != 1) RaceLinkLeaveRace(); // (however it was left)
            if (g_fe.racing) BackFromRace(g_fe.backReason == 1);
            else if (g_early.ceremony) EarlyOver(false);
            LinkSeatsBack(); // (two linked games: the other one's players)
            OpenAddress();
            g_fe.racing = false;
            g_fe.backReason = 0;
        }
        ++g_fe.pageFrames;
        if (g_fe.waitPort < 0 || !GameWindowMode()) {
            HideGamePages(); // (not while the game's reconnect window is up: PadWait)
        }
        // Test captures (MKW_TEST_FRONT_END with MKW_CAPTURE_DIR): our page, before the start and when back.
        if (g_fe.testStart > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr &&
            g_fe.pageFrames == (g_fe.visits == 1 ? std::max<uint32_t>(g_fe.testStart, 12) - 10 : 2u)) {
            FrameCaptureNamed(g_fe.visits == 1 ? "fe-page" : "fe-page-back");
        }
        if (g_fe.testStart > 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr && g_fe.visits == 1 && g_fe.pageFrames == 32) {
            FrameCaptureNamed("fe-join"); // (Join, before the test's presses open the rules)
        }
        bool press = false;
        if (g_fe.testStart > 0 && g_fe.pageFrames == 1 && !SuddenOn()) { // (sudden death: only its racers are in)
            g_fe.joined = (1u << g_fe.players) - 1u; // test: players 1-N in
            for (uint32_t p = 0; p < g_fe.players && !TagsFile().empty(); ++p) { // (FETAG12: with the file's tags; no naming)
                TagJoined(p);
                g_tags[p].list = false;
            }
        }
        DemoPads(statuses);
        LeadUpdate(false);
        const bool waiting = PadWait(statuses); // (a controller gone: the page waits, its presses already read)
        DropTestPads(statuses);
        // Test switch MKW_TEST_RESTART=1: ten seconds into Join the game starts itself again, as the HOME Menu's Reset does.
        static const bool s_restart = EnvSwitches::Get("MKW_TEST_RESTART") != nullptr;
        if (s_restart && g_fe.pageFrames == 600) OSRestart_HLE(0);
        LeaveHoldStep(statuses, waiting);
        PlayersStep(statuses, waiting);
        PointersStep(statuses, waiting);
        AddressStep();
        const bool typing = !waiting && (KeyboardTyping() || AddressTyping());
        // (A press that changes the page is the last to count in its poll: another player's B with it was for the old page, and on
        // Join it would take them out.)
        const auto view = [] { return std::pair(g_fe.screen, g_fe.rulesOpen); };
        const auto before = view();
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS && !waiting; ++p) {
            const uint16_t now = PadPresses(p, statuses[p], !PointerUp(p));
            if (now == 0 || g_fe.pageFrames <= 30 || typing) {
                continue;
            }
            if (LinkWaiting()) { // (for the other game: only the leader's B, back to Join)
                if ((now & PAD_BUTTON_B) != 0 && Leads(p)) LinkTakeBack();
                continue;
            }
            if (CountdownUp()) continue; // (time is up: the picks are being taken)
            if (view() != before) {
                RT_LOGF("eight-view", "front end: player %u's press dropped: the page has just changed%c", p + 1, 10);
                continue;
            }
            if (PageChanging()) { // (the page is changing: dropped, as the game's pages drop them)
                if ((now & PAD_BUTTON_A) != 0 && (g_fe.joined >> p & 1u) != 0) {
                    RT_LOGF("eight-view", "front end: player %u's A dropped: the page is changing (%u frames to the change, %u held)%c",
                            p + 1, g_fe.nextIn, g_fe.hold, 10);
                }
                continue;
            }
            if (AskOpen()) {
                if (p == Picker()) AskPress(p, now);
            } else if (PlayersOpen()) {
                if ((g_fe.joined >> p & 1u) != 0) PlayersPress(p, now); // (as it closes, the rest of this frame's are dropped: PageChanging)
            } else if (g_fe.screen == kScreenAddress) {
                AddressPress(p, now);
            } else if (g_fe.screen == kScreenGlobe || g_fe.screen == kScreenHomes) {
                if (g_fe.screen == kScreenHomes && (now & PAD_BUTTON_B) != 0 && Leads(p)) LinkTakeBack();
            } else if (g_fe.screen == 0) {
                press |= LobbyPress(p, now);
            } else if ((g_fe.joined >> p & 1u) != 0 || (CupScreen() && Leads(p))) { // (the leader, sitting out sudden death)
                if (g_fe.screen == 1) {
                    CharsStep(p, now);
                } else if (CupScreen()) {
                    CupPagePress(p, now);
                } else if (PanelScreen()) {
                    PanelStep(p, now);
                } else {
                    CoursesStep(p, now);
                }
            }
        }
        TakeClicks(waiting || PageChanging() || CountdownUp() || view() != before);
        // The page change chosen with A, once its OK animation has played; then presses wait while the pages trade
        // places (doc 108 fix 1).
        if (g_fe.nextIn > 0 && !waiting && --g_fe.nextIn == 0) {
            std::function<void()> change = std::move(g_feNext);
            g_feNext = nullptr;
            if (change) change();
        }
        // Test: a few presses on each page (moves, picks, a vote), for the sounds and the moves in the log.
        if (PickIdleTest() && !waiting) PickIdleStep();
        if (g_fe.testStart > 0 && g_fe.visits == 1 && (g_fe.screen == 0 ? PlayersTest() == nullptr : !PickIdleTest())) {
            struct TestPress {
                uint32_t screen, frame, port;
                uint16_t buttons;
            };
            static constexpr TestPress kPresses[] = {
                {0, 33, 0, PAD_BUTTON_DOWN}, {0, 35, 0, PAD_BUTTON_DOWN}, {0, 37, 0, PAD_BUTTON_A}, {0, 40, 0, PAD_BUTTON_DOWN}, {0, 48, 1, PAD_BUTTON_RIGHT}, {0, 52, 1, PAD_BUTTON_LEFT}, {0, 56, 0, PAD_BUTTON_UP},
                {1, 5, 2, PAD_BUTTON_RIGHT}, {1, 4, 3, PAD_BUTTON_LEFT}, {1, 12, 2, PAD_BUTTON_DOWN}, {1, 9, 3, PAD_BUTTON_A},
                {1, 20, 2, PAD_BUTTON_A}, {1, 28, 2, PAD_BUTTON_RIGHT}, {1, 36, 2, PAD_BUTTON_A}, {1, 44, 2, PAD_BUTTON_A},
                {2, 5, 1, PAD_BUTTON_UP}, {2, 10, 1, PAD_BUTTON_A}};
            // (Characters: the presses at the hold's end, so a longer hold leaves time for a shown window's pictures;
            // with a hold of 80 or more, 30 frames sooner, so the picture comes after the last press's OK bounce.)
            const int64_t late = static_cast<int64_t>(TestHold()) - 50 - std::clamp<int64_t>(static_cast<int64_t>(TestHold()) - 50, 0, 30);
            const int64_t at = g_fe.screen == 0   ? g_fe.pageFrames
                               : g_fe.screen == 1 ? static_cast<int64_t>(g_fe.pageFrames) - g_fe.testCharsAt - late
                                                  : g_fe.screenFrames;
            // (MKW_TEST_FRONT_END_MII: a picture of player 3's Mii chooser open, between its step and its A.)
            if (g_fe.screen == 1 && at == 16 && EnvSwitches::Get("MKW_TEST_FRONT_END_MII") != nullptr &&
                EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-mii");
            }
            // (And later, the strips' faces loaded: doc 105.)
            if (g_fe.screen == 1 && at == 44 && EnvSwitches::Get("MKW_TEST_FRONT_END_MII") != nullptr &&
                EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-mii-late");
            }
            // (MKW_TEST_FRONT_END_MII: player 3 from outfit B's card to A's, A into the chooser, right a Mii, left back,
            // A takes it, then right a vehicle: in place of their character presses.)
            static constexpr TestPress kMiiPresses[] = {{1, 5, 2, PAD_BUTTON_RIGHT}, {1, 12, 2, PAD_BUTTON_A}, {1, 20, 2, PAD_BUTTON_RIGHT},
                                                        {1, 28, 2, PAD_BUTTON_LEFT}, {1, 36, 2, PAD_BUTTON_A}, {1, 44, 2, PAD_BUTTON_RIGHT}};
            const bool miiTest = EnvSwitches::Get("MKW_TEST_FRONT_END_MII") != nullptr && MiisOn();
            for (const TestPress& t : kMiiPresses) {
                if (miiTest && t.screen == g_fe.screen && static_cast<int64_t>(t.frame) == at && (g_fe.joined >> t.port & 1u) != 0) {
                    CharsStep(t.port, t.buttons);
                }
            }
            for (const TestPress& t : kPresses) {
                if (LinkSeated()) break; // (LinkTestVotes)
                if (miiTest && t.screen == 1 && t.port == 2) continue;
                if (t.screen == g_fe.screen && static_cast<int64_t>(t.frame) == at && (g_fe.joined >> t.port & 1u) != 0) {
                    if (t.screen == 0) (void)LobbyPress(t.port, t.buttons);
                    else if (t.screen == 1) CharsStep(t.port, t.buttons);
                    else if (t.screen == 2) CoursesStep(t.port, t.buttons);
                }
            }
        }
        if (ctx != nullptr) {
            ShowBackModel(ctx);
            const bool busy = MiiStep(ctx);
            MiiListStep(ctx, busy);
            FrontEndModelsStep(ctx);
            FlushSounds(ctx);
        } else {
            g_fe.sounds.clear();
        }
        if (g_fe.refused > 0) {
            --g_fe.refused;
        }
        if (g_linkRules > 0) --g_linkRules;
        // The game's pages underneath get nothing (our page has the input), but for the pad the game's reconnect window
        // waits for (PadWait).
        for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
            if (waiting && static_cast<int32_t>(p) == g_fe.waitPort && GameWindowMode()) {
                continue;
            }
            statuses[p].button = 0;
            statuses[p].stickX = statuses[p].stickY = statuses[p].substickX = statuses[p].substickY = 0;
            statuses[p].triggerL = statuses[p].triggerR = 0;
        }
        // Test: on to Characters & Vehicles with a mix of stages (as mockup 2), a picture, then everyone done.
        if (g_fe.testStart > 0 && g_fe.visits == 1 && PlayersTest() == nullptr) {
            if (g_fe.pageFrames == g_fe.testStart) {
                if (PickIdleTest() && !TvsPageShown()) ToCharacters();
                else if (TvsPageShown()) ToTvs(); // (Screens first: its test below, then Characters & Vehicles)
                else EnterTestChars();
            }
            if (g_fe.screen == 1 && g_fe.pageFrames == g_fe.testCharsAt + TestHold() - 5 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-chars");
            }
            if (g_fe.screen == 1 && g_fe.pageFrames == g_fe.testCharsAt + TestHold() && !PickIdleTest()) {
                g_fe.stage.fill(kStageDone);
            }
            // Teams / Screens: player 1 moves over to the other panel (one too many there), its players pick, so
            // player 1's pick is refused; one of them unpicks and moves back, player 1 picks; a picture; the rest pick.
            if (PanelScreen() && !waiting && !PickIdleTest()) PanelsTest();
        }
        const bool done = LinkWaiting() ? false : g_fe.screen == 1 ? AllDone() : PanelScreen() && PanelsDone();
        g_fe.allDone = done && !waiting ? g_fe.allDone + 1 : 0;
        const uint32_t doneFrames = DoneFrames();
        if (g_fe.allDone == doneFrames && HopOn()) {
            if (PanelScreen()) RT_LOGF("eight-view", "front end: %s: %s%c", g_fe.screen == kScreenTvs ? "screens" : "teams", PanelList(g_fe.screen == kScreenTvs).c_str(), 10);
            HopNext(g_fe.screen == kScreenTvs ? 1 : g_fe.screen == kScreenChars ? 2 : 3);
        } else if (g_fe.allDone == doneFrames) {
            if (g_fe.screen == kScreenTvs) {
                RT_LOGF("eight-view", "front end: screens: %s%c", PanelList(true).c_str(), 10);
                if (g_fe.testStart > 0 && g_fe.visits == 1 && !PickIdleTest()) EnterTestChars();
                else ToCharacters();
            } else if (g_fe.screen == 1 && TeamsMode()) {
                ToTeams();
            } else {
                if (g_fe.screen == kScreenTeams) RT_LOGF("eight-view", "front end: teams: %s%c", PanelList(false).c_str(), 10);
                g_fe.fromPicks = true;
                NextRace();
            }
        }
        CountdownStep(waiting || LinkWaiting());
        ++g_fe.screenFrames;
        LinkTable();
        if (g_fe.screen == 2 && !waiting) {
            DecideStep();
        }
        if (CupScreen() && !waiting && !PageChanging() && !LinkWaiting()) CupPagesStep();
        else if (CupScreen() && (waiting || LinkWaiting())) --g_fe.screenFrames; // (a controller gone: the page's time stands still)
        HomesStep(waiting);
        // A new page: presses wait while the old page goes out and the new one comes in.
        // (A row at a time, page_change.h: Join and Rules change the same way, and it takes the original's time.)
        static const bool s_rows = EnvU("MKW_FRONT_END_PAGE_ROWS", 1) != 0;
        static uint32_t s_holdFrom = kPageChangeHold;
        const int32_t shown = static_cast<int32_t>(g_fe.screen) + (s_rows && g_fe.screen == kScreenLobby && g_fe.rulesOpen ? 100 : 0);
        if (shown != g_fe.shownScreen) {
            s_holdFrom = s_rows && g_fe.shownScreen >= 0 ? page_change::kChangeFrames : kPageChangeHold;
            g_fe.shownScreen = shown;
            g_fe.hold = s_holdFrom;
            ++page_change::g_asked;
        } else if (g_fe.hold > 0 && !waiting) {
            --g_fe.hold;
            // (The page is there already: fewer rows than the longest change.)
            if (s_rows && s_holdFrom == page_change::kChangeFrames && page_change::g_done.load() == page_change::g_asked.load()) g_fe.hold = 0;
            // Test pictures of the first page change mid-slide (MKW_TEST_FRONT_END with MKW_CAPTURE_DIR): the lobby
            // going out, then the next page coming in. (The slide runs on the clock, so a slow headless frame can
            // land a few frames either side.)
            static uint32_t s_slideShots = 0;
            if (g_fe.testStart > 0 && g_fe.visits == 1 && s_slideShots < 2 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr &&
                (g_fe.hold == s_holdFrom - 6 || g_fe.hold == (s_rows ? s_holdFrom - 24 : 6))) {
                FrameCaptureNamed(g_fe.hold != s_holdFrom - 6 ? "fe-slide-in" : "fe-slide-out");
                ++s_slideShots;
            }
        }
        // Test: the course page (Choose), a picture, then the test's course.
        if (g_fe.testStart > 0 && g_fe.screen == 2 && g_fe.seriesRaces == 0 && !NightTestOn() && !PickIdleTest() && !LinkSeated()) {
            if (g_fe.screenFrames == 1) {
                for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) { // cursors about, a mix of votes (players 1, 2 not:
                    g_fe.cursor[p] = (p * 11 + 5) % Picks() / (p % 4 == 1 ? 2 : 1); // player 2 votes with the test's presses)
                    if (TestPile(p) < Picks()) g_fe.cursor[p] = TestPile(p);
                    g_fe.vote[p] = p % 3 != 0 && p != 1 ? static_cast<int32_t>(g_fe.cursor[p]) : -1;
                    g_fe.voteOrder[p] = g_fe.vote[p] >= 0 ? ++g_fe.votes : 0;
                }
            }
            if (g_fe.screenFrames == std::max<uint32_t>(TestHold(), 40) - 10 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-courses");
            }
            // (And half a second sooner: the pair shows the movies moving.)
            if (g_fe.screenFrames == std::max<uint32_t>(TestHold(), 40) - 40 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
                FrameCaptureNamed("fe-courses-early");
            }
            if (g_fe.screenFrames == std::max<uint32_t>(TestHold(), 40)) {
                g_fe.startWanted = true; // (g_fe.course: MKW_FRONT_END_COURSE)
            }
        }
        (void)press;
        if (g_early.wanted) EarlyCeremony(ctx);
        MainMenuStep(ctx);
        if (g_fe.startWanted && !waiting && LinkReady()) {
            g_fe.startWanted = false;
            if (ctx != nullptr) {
                StartRace(ctx);
            }
        }
        return;
    }
    if (g_fe.onPage && g_fe.waitPort >= 0) {
        PadWindowLetGo("left the page");
    }
    g_fe.onPage = false;
    if (SuddenOn()) SuddenQuietPads(statuses);
    if (PodiumStep(ctx, section, statuses) || !g_fe.racing || !IsRaceSection(section)) {
        return;
    }
    ++g_fe.raceFrames;
    if (const mkw::Racedata rd = mkw::Racedata::Get(); g_fe.testStart != 0 && g_fe.raceFrames == 60 && rd.Valid()) {
        RT_LOGF("eight-view", "front end: test: the race has CPU level %u, items %u%c", static_cast<uint32_t>(rd.Race().Settings().CpuMode().Get()),
                static_cast<uint32_t>(rd.Race().Settings().ItemMode().Get()), 10);
    }
    if (g_fe.raceFrames == 120) {
        if (const mkw::Racedata racedata = mkw::Racedata::Get(); racedata.Valid()) {
            RT_LOGF("eight-view", "front end: race racers:%s%c", RacerList(racedata.Race()).c_str(), 10);
            // The Mii racers' voices (doc 104, eight_view_mii_voices.cpp): the voice manager's actor per racer (+16364,
            // the leaf USA 0x80864614), its Mii flag (+1787) and voice type (+288: 0-3, -1 none).
            const uint32_t voices = Memory::Read32(MKW_GADDR(809C4740));
            std::string miis;
            uint32_t silent = 0;
            for (uint32_t r = 0; r < mkw::kRacerCount && IsGuestPointer(voices); ++r) {
                const uint32_t actor = Memory::Read32(voices + 16364 + r * 4);
                if (!IsGuestPointer(actor) || Memory::Read8(actor + 1787) == 0) continue;
                const int32_t type = static_cast<int32_t>(Memory::Read32(actor + 288));
                miis += " " + std::to_string(r + 1) + ":" + std::to_string(type);
                silent += type < 0 || type > 3 ? 1u : 0u;
            }
            if (!miis.empty()) {
                RT_LOGF("eight-view", "front end: race Mii voices (racer:type):%s; %u without a voice%c", miis.c_str(), silent, 10);
            }
            // The teams the race has against the Teams page's picks (FETEAM12, FEBATTLE8): players 1-N, the r-th
            // joined port's.
            if (g_fe.teams) {
                std::string got;
                bool same = true;
                uint32_t ports = g_fe.joined;
                for (uint32_t r = 0; r < mkw::kRacerCount; ++r) {
                    const uint32_t team = racedata.Race().Player(r).Team().Get();
                    got += team == 0 ? " R" : team == 1 ? " B" : " ?";
                    if (r < g_fe.players && ports != 0) {
                        same = same && team == g_fe.team[static_cast<uint32_t>(std::countr_zero(ports))] % 2;
                        ports &= ports - 1;
                    }
                }
                RT_LOGF("eight-view", "front end: race teams:%s (%s)%c", got.c_str(), same ? "the picks" : "NOT the picks", 10);
            }
        }
    }
    if (g_fe.testStart > 0 && g_fe.raceFrames == 420 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        FrameCaptureNamed(SuddenOn() ? "fe-sudden-race" : "fe-race");
    }
    NightTestRace();
    if (ctx != nullptr) {
        SetPadSlots(ctx);
    }
    MarkLastRace();
    WatchPoints();
    if (RaceEnded()) {
        if (g_fe.endFrames++ == 0) {
            g_fe.endAt = NowSeconds();
        }
    }
    // (Pictures of the results and their buttons after a cup's last race, just before each of the test's presses.)
    if (g_fe.testBack == 1 && g_fe.endFrames > 90 && g_fe.endFrames % 90 == 84 && RaceCup().race + 1 == RaceCup().length && !g_cup.recorded &&
        EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        char name[24];
        std::snprintf(name, sizeof(name), "fe-last-%02u", g_fe.endFrames / 90);
        FrameCaptureNamed(name);
    }
    // Test: through the results with A (the game's own way out), or Quit as the pause page's Quit.
    if (g_fe.testBack == 1 && g_fe.endFrames > 0 && g_fe.endFrames % 90 == 0 && !EightViewResultsStrip()) {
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

// The first results page after a race (VS and team VS; battle): what comes after it (menu_front_end_cups.part.h).
extern "C" void GPVSLeaderboardUpdate_GetNextPage_8085c974(CpuContext* ctx) {
    MKW_GUEST_NEXT(8085C974)(ctx);
    SkipSecondResults(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x8085C974, GPVSLeaderboardUpdate_GetNextPage_8085c974, "GPVSLeaderboardUpdate_GetNextPage_8085c974");
extern "C" void BattleLeaderboardUpdate_GetNextPage_8085ede4(CpuContext* ctx) {
    MKW_GUEST_NEXT(8085EDE4)(ctx);
    SkipSecondResults(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x8085EDE4, BattleLeaderboardUpdate_GetNextPage_8085ede4, "BattleLeaderboardUpdate_GetNextPage_8085ede4");

// SectionMgr::SetNextSection(mgr, section, animation): out of a race we started, back to our page.
extern "C" void SectionMgr_SetNextSection_80635a3c(CpuContext* ctx) {
    if (FrontEndOn()) {
        const uint32_t from = CurrentSection();
        const uint32_t to = ctx->gpr[4];
        // (Race to race too, once the race is over: the game's own Next under its licence course rules would start
        // the next race itself, past our page and our series.)
        if (g_fe.racing && IsRaceSection(from) && to != kSectionMultiMenus && (!IsRaceSection(to) || RaceEnded())) {
            g_fe.backReason = RaceEnded() ? 1 : 2;
            if (g_fe.backReason == 1) RecordRace();
            else RaceLinkLeaveRace(); // (two linked games: the other one races on)
            const uint32_t podium = PodiumSection(from, to); // (a cup's last race: the ceremony first)
            RT_LOGF("eight-view", "front end: section 0x%02X -> 0x%02X asked (%s); %s (0x%02X) instead%c", from, to,
                    g_fe.backReason == 1 ? "race over" : "left mid-race", podium != 0 ? "the ceremony" : "our page",
                    podium != 0 ? podium : kSectionMultiMenus, 10);
            ctx->gpr[4] = podium != 0 ? podium : kSectionMultiMenus;
        } else if (const uint32_t back = PodiumSection(from, to); back != 0) {
            ctx->gpr[4] = back;
        } else {
            RT_LOGF("eight-view", "front end: section 0x%02X -> 0x%02X%c", from, to, 10);
        }
        FrontEndModelsBeforeSection(ctx->gpr[4]);
    }
    MKW_GUEST_NEXT(80635A3C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80635A3C, SectionMgr_SetNextSection_80635a3c, "SectionMgr_SetNextSection_80635a3c");

namespace front_end {
bool On() { return FrontEndOn(); }
void ChangeSectionTo(CpuContext* ctx, uint32_t section) { ChangeSection(ctx, section); }
void HideGamePagesNow() { HideGamePages(); }
void AskAddressOnArrival() { g_address.wanted = true; }
std::string LinkHint() { return ::LinkHint(); }
GlobeView GlobeNow() { return {RaceLinkOn(), RaceLinkSide() == 1 && !RaceLinkThere()}; }
int HomesVr(uint32_t port) { return g_linkVr[port % PAD_MAX_CONTROLLERS]; }
AddressView AddressNow() {
    AddressView v{g_address.text, g_address.says, g_address.focus, {}};
    for (const auto& k : g_address.known) v.known.push_back({race_link_address::Told(race_link_address::Parse(k.address)), k.names});
    return v;
}
void JoinOnArrival(uint32_t port) { g_fe.joinOnArrival |= 1u << port; }
bool Active() { return FrontEndOn() && g_fe.onPage; }
// Into and out of a race or the ceremony (doc 108): our page goes out and comes in as the original's do, a row at a time under
// the game's own fade. MKW_FRONT_END_COVER=0: it is gone at once, and comes back bright over the black.
bool CoverOn() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_COVER");
        return v == nullptr || v[0] != '0';
    }();
    return s_on;
}
// Our page is on its way out: the race is asked for, and the menus' section still up.
bool Leaving() { return CoverOn() && FrontEndOn() && g_fe.leaving && !g_fe.onPage && CurrentSection() == kSectionMultiMenus; }
// How far the game's fade covers the picture, 0-1: the alpha EGG::ColorFader::calc leaves for its draw (RKSystem's scene
// manager, +84; its fader, +36). Our page is drawn over it, so it takes the same.
float GameFade() {
    const uint32_t system = Memory::Read32(MKW_GADDR(80386F60));
    const uint32_t scenes = IsGuestPointer(system) ? Memory::Read32(system + 84) : 0u;
    const uint32_t fader = IsGuestPointer(scenes) ? Memory::Read32(scenes + 36) : 0u;
    return IsGuestPointer(fader) ? static_cast<float>(Memory::Read8(fader + 19)) / 255.0f : 0.0f;
}
float Cover() { return CoverOn() ? GameFade() : 0.0f; }
bool RaceRunning() { return FrontEndOn() && g_fe.racing; }
void Start() { g_fe.startWanted = true; }
uint32_t& Players() { return g_fe.players; }
uint32_t& Tvs() { return g_fe.tvs; }
bool& Teams() { return g_fe.teams; }
uint32_t& Course() { return g_fe.course; }
uint32_t Joined() { return g_fe.joined; }
uint32_t Focus() { return g_fe.focus; }
bool RulesOpen() { return g_fe.rulesOpen; }
uint32_t Mode() { return g_fe.mode; }
std::array<uint32_t, 5> Rules() { return {g_fe.cls, CpuPick(), ItemPick(), g_fe.races, CoursesRule()}; }
uint32_t TwistRule() { return g_fe.twist; }
// The cup's pages (menu_front_end_cups.part.h).
cup_score::Night NightNow() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    return g_night;
}
uint32_t ScreenFrames() { return g_fe.screenFrames; }
uint32_t CupTwist() { return g_cup.twist; }
uint32_t CupTwistLit() { return TwistLit(); }
bool CupTwistPicked() { return !TwistRuns() || g_fe.screenFrames >= HopFrame(kTwistHops); }
uint32_t CupOverPick() { return g_cup.pick; }
int CupNight() { return g_cup.night; }
bool SuddenDeath() { return SuddenOn(); }
bool OwnColours() { return SuddenOn() || LinkSeated(); }
uint32_t SuddenSeat(uint32_t port) { return SuddenSeatOf(port); }
uint32_t OwnNumber(uint32_t seat) { return LinkSeated() && !LinkedSeatElsewhere(seat) ? seat - LinkFirst(RaceLinkSide()) : SuddenPortOf(seat); }
// Two linked games (the user, Jan 1, 2027): each numbers its own people from P1, as on its Join page, and the others have no
// number, as nobody has in the game's own online. By the seat, and by the number the cup tables keep (the race's).
int SeatNumber(uint32_t seat) { return LinkedSeatElsewhere(seat) ? -1 : LinkSeated() ? static_cast<int>(OwnNumber(seat)) : static_cast<int>(seat); }
int TableNumber(const cup_score::Player& p) {
    if (!RaceLinkAgrees()) return static_cast<int>(p.port);
    const uint32_t own = p.port - LinkFirst(RaceLinkSide());
    return !p.elsewhere.empty() || own >= (LinkSeated() ? LinkOwn() : std::max(LinkOwn(), JoinedCount())) ? -1 : static_cast<int>(own);
}
// The Rules page's line on what a pick does to the cup under way (empty: nothing).
std::string CupRuleNote(uint32_t row) {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    const uint32_t change = RulesChange();
    if (change == kRulesCupOver && (row == kRowMode || row == kRowRaces || row == kRowStart)) {
        return "This starts cup " + std::to_string(g_night.cup.number) + " over.  Its points so far are lost.";
    }
    return change == kRulesTwistNext && row == kRowTwist ? "From the next cup." : "";
}
// Join's words on what Go starts, once a cup has been played or is under way.
std::string CupHint() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    const cup_score::Cup& c = g_night.cup;
    if (c.number == 0 || (c.number == 1 && c.race == 0)) return {};
    if (RulesChange() == kRulesCupOver) return "Go: cup " + std::to_string(c.number) + " starts over.";
    if (g_night.UnderWay()) {
        return "Go: cup " + std::to_string(c.number) + ", " + (c.battle ? "battle " : "race ") + std::to_string(c.race + 1) + " of " + std::to_string(c.length) + ".";
    }
    return "Go: cup " + std::to_string(c.Over() ? c.number + 1 : c.number) + ".";
}
uint32_t DriftOf(uint32_t port) { return g_fe.drift[port]; }
uint32_t RaceCount() { return SeriesLength(); }
bool Refused() { return g_fe.refused > 0; }
int32_t WaitingPort() { return g_fe.onPage ? g_fe.waitPort : -1; }
bool WaitingPadBack() { return g_padWin.present; }
bool PadWindowDrawn() { return !GameWindowMode(); }
bool CanCarryOn() { return g_fe.onPage && g_fe.waitPort >= 0 && g_padWin.canCarryOn; }
float CarryOnHeld() { return static_cast<float>(g_padWin.hold) / static_cast<float>(kCarryOnHold); }
uint32_t Screen() { return g_fe.screen; }
uint32_t CardOf(uint32_t port) { return g_fe.card[port]; }
uint32_t CardCount() { return ::CardCount(); }
bool OnMii(uint32_t port) { return OnMiiCard(port); }
bool MiiChoosing(uint32_t port) { return OnMiiCard(port) && g_mii[port].choosing; }
std::string MiiNameOf(uint32_t port) { return port < PAD_MAX_CONTROLLERS ? g_mii[port].name : std::string(); }
uint32_t MiiOutfit(uint32_t port) { return MiiOutfitOf(port); }
uint32_t MiiPlace(uint32_t port) { return port < PAD_MAX_CONTROLLERS ? static_cast<uint32_t>(std::max(g_mii[port].index, 0)) + 1 : 0u; }
uint32_t MiiCount() { return MiiListSize(); }
// The strip (doc 105): face k places from the cursor's, its tab ("Wii Console 4/12", "Guest 1/6").
uint32_t MiiStripFace(uint32_t port, int k, uint32_t* width, uint32_t* height) {
    uint32_t w = 0, h = 0;
    const uint32_t data = OnMiiCard(port) ? StripFace(port, k, w, h) : 0u;
    if (width != nullptr) *width = w;
    if (height != nullptr) *height = h;
    return data;
}
std::string MiiTabText(uint32_t port) {
    if (port >= PAD_MAX_CONTROLLERS) return {};
    const uint32_t i = static_cast<uint32_t>(std::max(g_mii[port].index, 0)), console = ConsoleMiis();
    return i < console ? "Wii Console " + std::to_string(i + 1) + "/" + std::to_string(console)
                       : "Guest " + std::to_string(i - console + 1) + "/" + std::to_string(kGuestMiis);
}
// The Mii's face picture: the guest address of its EFB copy's destination (aurora keeps the picture), 0 none yet.
uint32_t MiiFaceBuffer(uint32_t port, uint32_t* width, uint32_t* height) {
    uint32_t w = 0, h = 0;
    const uint32_t data = OnMiiCard(port) && g_mii[port].slot >= 0 ? MiiFaceAddr(static_cast<uint32_t>(g_mii[port].slot), w, h) : 0u;
    if (width != nullptr) *width = w;
    if (height != nullptr) *height = h;
    return data;
}
uint32_t StageOf(uint32_t port) { return g_fe.stage[port]; }
// The countdown for people who haven't picked: its frames left, -1 not shown.
int32_t CountdownLeft() { return g_countdown.shown ? static_cast<int32_t>(g_countdown.left) : -1; }
uint32_t ArrowPress(uint32_t port) { return port < PAD_MAX_CONTROLLERS ? g_fe.arrowPress[port] : 0u; }
uint32_t VehicleOf(uint32_t port) { return PortVehicle(port); }
uint32_t VehicleAt(uint32_t port, uint32_t slot) { return VehicleId(PortWeight(port), slot); }
uint32_t SlotOf(uint32_t port) { return SlotShown(port); }
bool TwoVehicles() { return g_fe.mode >= 2; }
uint32_t StatsCharacter(uint32_t port) { return OnMiiCard(port) ? 24u + PortWeight(port) : PortCharacter(port); }
uint32_t MousePort() { return g_fe.mousePort; }
uint32_t CursorOf(uint32_t port) { return g_fe.cursor[port] % 32; }
uint32_t VoteOrderOf(uint32_t port) { return g_fe.voteOrder[port]; }
bool VoteIn() { return g_fe.roulette; }
int32_t Drawn() { return g_fe.drawn; }
bool Decided() { return g_fe.decided; }
bool OneCourse() { return g_fe.roulette && g_fe.oneCourse; }
int32_t RoulettePlayer() { // the player whose vote is under the light (-1 none)
    return g_fe.roulette && g_fe.voters > 0 ? static_cast<int32_t>(g_fe.voteRows[g_fe.hop % g_fe.voters]) : -1;
}
uint32_t CupCourse(uint32_t cup, uint32_t row) { return kCups[cup % 8][row % 4]; }
uint32_t CupColumn(uint32_t cup) { return kCupColumn[cup % 8]; }
int32_t VoteOf(uint32_t port) { return g_fe.vote[port]; }
uint32_t PickerPort() { return Picker(); }
float LeaveHeld() { return static_cast<float>(g_leaveHeld) / kLeaveHold; }
int LeadersPointerOn() { return ::LeadersPointerOn(); }
uint32_t CarryOnPort() { return g_padWin.asks; }
bool CoursesBackToJoin() { return !g_fe.fromPicks; }
bool PicksKept() { return HopOn(); }
bool PicksWait() { return DoneFrames() > 40; }
std::string LinkSays() { return ::LinkSays(); }
bool LinkFollows() { return ::LinkFollows(); }
uint32_t FewestHere() { return ::FewestHere(); }
uint32_t JoinEnds() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    return ::JoinEnds();
}
AskView AskNow() {
    const std::lock_guard<std::mutex> lock(g_nightMutex);
    if (!g_ask.open) return {};
    return {true, g_ask.night, g_ask.sudden, g_ask.pick, g_ask.then};
}
uint32_t SeriesRace() { return g_fe.seriesRaces + 1; }
uint32_t SeriesRaces() { return SeriesLength(); }
void Clicked(int kind, uint32_t index) {
    const std::lock_guard<std::mutex> lock(g_clickMutex);
    g_clicks.push_back({kind, index});
}
// Player p's TV (0 or 1): their pick on Screens, else the even split, in order of the joined ports.
uint32_t Tv(uint32_t port) {
    if (g_fe.tvs < 2 || port >= PAD_MAX_CONTROLLERS) return 0;
    if (g_fe.tvsFor == g_fe.joined && g_fe.joined != 0) return g_fe.tvOf[port] % 2;
    return JoinRank(port) >= (JoinedCount() + 1) / 2 ? 1u : 0u;
}
uint32_t TeamOf(uint32_t port) { return port < PAD_MAX_CONTROLLERS ? g_fe.team[port] % 2 : 0u; }
uint32_t TvOf(uint32_t port) { return port < PAD_MAX_CONTROLLERS ? g_fe.tvOf[port] % 2 : 0u; }
bool Picked(uint32_t port) { return port < PAD_MAX_CONTROLLERS && (g_fe.ready >> port & 1u) != 0; }
uint32_t PanelCap() { return FePanelCap(); }
bool CpuPlaces() { return !CpusOff(); }
uint32_t CardOfCharacter(uint32_t character) {
    for (uint32_t c = 0; c < kMiiCard; ++c) {
        if (kCards[c].character == character) return c;
    }
    return 0;
}
bool OneTeamOnly() { return OneTeam(); }
// The name tags (menu_front_end_tags.part.h).
bool SeatElsewhere(uint32_t port) { return LinkedSeatElsewhere(port); }
std::string TagOf(uint32_t port) { return port < PAD_MAX_CONTROLLERS && (g_fe.joined >> port & 1u) != 0 ? g_tags[port].name : std::string(); }
std::string TagBoxText(uint32_t port) {
    if (port >= PAD_MAX_CONTROLLERS) return {};
    const TagState& t = g_tags[port];
    return t.name.empty() ? "Name tag" : t.name;
}
TagListView TagListOf(uint32_t port) {
    TagListView v;
    if (port >= PAD_MAX_CONTROLLERS || !g_tags[port].list || !PointersUp()) return v;
    v.open = true;
    for (int k = 0; k < kListRows; ++k) {
        const int row = ListRowAt(port, k);
        if (row < 0) continue;
        TagListView::Row& r = v.rows[static_cast<size_t>(k)];
        r.text = row == 0 ? "No tag" : row == ListCount() - 1 ? "+ New tag" : front_end_profiles::All()[static_cast<size_t>(row - 1)].name;
        r.on = row == g_tags[port].row;
        r.taken = RowTaken(port, row);
    }
    v.above = g_tags[port].top > 0;
    v.below = g_tags[port].top + kListRows - 1 < ListCount() - 1;
    return v;
}
KeyboardView KeyboardOf(uint32_t port) {
    if (port >= PAD_MAX_CONTROLLERS || !g_tags[port].letters || !PointerUp(port)) return {};
    const TagState& t = g_tags[port];
    return {true, t.text, t.refused > 0};
}
bool Capitals(uint32_t port) { return port < PAD_MAX_CONTROLLERS && g_capitals[port]; }
uint32_t KeyPresses(int key) { return key >= 0 && key < kKeys ? g_keyPresses[static_cast<size_t>(key)] : 0u; }
uint32_t Naming() { return PointersUp() ? NamingPorts() : 0u; }
bool NamingRefused() { return g_namingRefused > 0; }
// The Players screen (menu_front_end_players.part.h).
void SetPlayersColumns(uint32_t columns) { g_playersColumns = columns; }
bool PlayersShown() { return g_fe.onPage && PlayersOpen(); }
PlayersView PlayersNow(uint32_t tv) {
    PlayersView v;
    const std::lock_guard<std::mutex> lock(g_playersLock);
    if (!g_playersOpen || tv > 1) return v;
    const players_page::Page& g = g_players;
    using players_page::Zone;
    v.open = true;
    v.names = static_cast<uint32_t>(g.names.size());
    v.page = static_cast<uint32_t>(g.tvs[tv].page);
    v.pages = static_cast<uint32_t>(g.Pages());
    v.columns = static_cast<uint32_t>(g.columns);
    v.twoTvs = g.twoTvs;
    v.news = g.News(tv);
    const auto card = [](const std::string& id) {
        const auto it = g_playerCards.find(id);
        return it == g_playerCards.end() ? -1 : it->second;
    };
    const int first = g.tvs[tv].page * g.PerPage();
    for (int i = first; i < std::min(first + g.PerPage(), g.Items()); ++i) {
        PlayersView::Card c;
        for (uint32_t p = 0; p < players_page::kPlayers; ++p) {
            const players_page::Cursor& at = g.cursors[p];
            if (g.In(p) && at.zone != Zone::Off && at.tv == tv && at.item == i) c.on |= 1u << p;
        }
        if (g.OnDeletedCard(i)) {
            c.deleted = static_cast<uint32_t>(g.deleted.size());
        } else {
            const players_page::Name& n = g.names[static_cast<size_t>(i)];
            c.name = n.name;
            c.id = n.id;
            c.seat = n.seat;
            c.card = card(n.id);
        }
        v.cards.push_back(std::move(c));
    }
    v.by = g.tvs[tv].panel;
    if (v.by < 0) return v;
    const uint32_t by = static_cast<uint32_t>(v.by);
    const players_page::Cursor& at = g.cursors[by];
    v.zone = static_cast<int>(at.zone);
    v.focus = at.focus;
    v.held = static_cast<float>(at.held) / static_cast<float>(players_page::kDeleteHold);
    if (g.OnDeletedCard(at.item)) {
        v.onDeleted = true;
        v.mayRename = v.by == g.Host(); // (may bring one back)
        for (const auto& d : g.deleted) v.deleted.push_back(d.second);
    } else if (const players_page::Name* n = g.NameAt(by)) {
        v.name = n->name;
        v.id = n->id;
        v.seat = n->seat;
        v.card = card(n->id);
        v.mayRename = !g.OthersChange(by) && g.MayRename(by, *n);
        v.mayDelete = !g.OthersChange(by) && g.MayDelete(by, *n);
    }
    return v;
}
std::string PlayerNameOf(const std::string& id) { // (now; "" none by that id)
    const std::lock_guard<std::mutex> lock(g_playersLock);
    for (const players_page::Name& n : g_players.names) if (n.id == id) return n.name;
    for (const auto& d : g_players.deleted) if (d.first == id) return d.second;
    return {};
}
// The pointers on Join (menu_front_end_pointer.part.h).
PointerView PointerOf(uint32_t port) {
    PointerView v;
    if (port >= PAD_MAX_CONTROLLERS || !PointerUp(port) || (g_fe.joined >> port & 1u) == 0 || !g_pointers[port].placed) return v;
    const Pointer& p = g_pointers[port];
    v.shown = true;
    v.x = p.x;
    v.y = p.y;
    v.scale = g_tags[port].list || g_tags[port].letters ? 0.5f : 1.0f;
    v.trail = p.trail;
    return v;
}
int PointerTarget(uint32_t port) { return port < PAD_MAX_CONTROLLERS && g_pointers[port].placed ? g_pointers[port].target : kPointNone; }
} // namespace front_end

// A player's name tag as a race text (the balloon over their kart, their results row; for eight_view_mode.cpp): a
// message id styled like styleMessage, or 0 without one. Each player with a tag has one custom text of their own,
// its words replaced in place.
uint32_t EightViewTagMessage(uint32_t player, uint32_t styleMessage) {
    static std::array<int32_t, PAD_MAX_CONTROLLERS> s_entry = [] {
        std::array<int32_t, PAD_MAX_CONTROLLERS> none{};
        none.fill(-1);
        return none;
    }();
    const std::string tag = FrontEndOn() ? front_end::TagOf(player) : std::string();
    if (tag.empty()) return 0;
    if (s_entry[player] < 0) {
        if (g_customCount >= kCustomSlots) return 0;
        s_entry[player] = static_cast<int32_t>(g_customCount++);
    }
    CustomText& entry = g_customTexts[static_cast<size_t>(s_entry[player])];
    entry = {styleMessage, {}};
    for (size_t i = 0; i < tag.size() && i + 1 < entry.text.size(); ++i) entry.text[i] = static_cast<uint8_t>(tag[i]);
    return kCustomMessageBase + static_cast<uint32_t>(s_entry[player]) + kPositiveIdFlag;
}
