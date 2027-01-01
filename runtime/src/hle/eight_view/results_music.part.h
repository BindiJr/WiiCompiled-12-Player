// Part of eight_view_mode.cpp: results rows, Star/Mega music, sound statistics.
// Included once from eight_view_mode.cpp, in order, so it is compiled in that file (one translation
// unit, as before the split on Dec 3, 2026). Not a standalone header: don't include it anywhere else.
// Shared state and helpers are in eight_view_mode.cpp above the includes.
#include "team_counts.h"

// ---- Results rows for players 5-8 --------------------------------------------------------------
// CtrlRaceResult::Fill(row, ?, racer) (USA 0x807EB9C4) colours a row by setting the row's animation
// group 4 (LayoutUIControl +0x98: groups of 0x44 bytes) to the racer's screen index: animations 0-3
// are players 1-4's colours, 4 the plain row (CPUs), 5 and 6 the team colours. The spectated
// racers' screens 4-7 asked for animations 4-7 (plain, team red, team blue, none), and 8-11 for ones
// that don't exist (a crash at the 12-screen results, Dec 9, 2026). While Fill runs for a spectated
// racer's row, a request of 4-11 for that group becomes the colour of the same slot in bank 0
// (screen % 4); rows 5-12 are retinted to their own colours afterwards (wipe.part.h, RecolourResultRow: every
// colour slot up to kColouredPlayers, players 9-12's brown, lime, white and black included).
namespace {
uint32_t g_resultRowGroup = 0; // the row's animation group 4 while CtrlRaceResult::Fill runs
// (g_inResultRow: race_table.part.h.)
constexpr uint32_t kRowAnimations = 7; // a row's colour animations: players 1-4, plain, team red, team blue

// The rows read RaceTableForResults(): the live race's screen table, or after the race scene's exit
// (the end-of-VS standings and the award scene fill their rows after Deactivate) the last race's.
// Before Dec 4, 2026 players 5-8's rows were plain CPU rows there; until Dec 5 the last race's
// g_state was swapped in around these hooks (ResultsStateScope) for the same answer.

void NoteResultRow(uint32_t row, uint32_t racer) {
    if (std::find(g_allResultRows.begin(), g_allResultRows.end(), row) == g_allResultRows.end()) {
        g_allResultRows.push_back(row); // (any mode: DrawResultRowPerDisplay)
    }
    {
        // The display of the racer's screen (dual display, doc 91: the first half of the cells is the left one).
        const EightViewScreenInfo* e = RaceTableForResults().OfRacer(racer);
        const uint32_t screens = g_state.screens;
        const int32_t display = e != nullptr && e->playerNumber != 0 && screens >= 2
                                    ? (DualDisplayCellOf(screens, e->screen) < screens / 2 ? 0 : 1)
                                    : -1;
        bool found = false;
        for (auto& [r, d] : g_resultRowDisplay) {
            if (r == row) {
                d = display;
                found = true;
            }
        }
        if (!found) {
            g_resultRowDisplay.emplace_back(row, display);
        }
    }
    // Team rows are the game's red/blue (animations 5/6): no player colour to repaint.
    const RaceTable& table = RaceTableForResults();
    if ((!SpectatorHud(table) && !front_end::OwnColours()) || TeamsOn()) { // (sudden death, linked games: wipe.part.h)
        return;
    }
    for (auto it = g_spectatorRows.begin(); it != g_spectatorRows.end(); ++it) {
        if (it->first == row) {
            g_spectatorRows.erase(it);
            break;
        }
    }
    const int32_t extra = ExtraPlayerScreen(table, racer);
    if (extra >= 0) {
        g_spectatorRows.emplace_back(row, static_cast<uint32_t>(extra));
        return;
    }
    if (!IsLocalRacer(racer)) {
        g_plainRow = row;
        return;
    }
    const uint32_t scenario = RaceScenario();
    const int8_t screen = scenario != 0 ? mkw::RaceScenario(scenario).Player(racer).Screen().Get() : -1;
    if (screen >= 0 && screen < static_cast<int32_t>(kNativeLocals)) {
        g_humanRows[static_cast<size_t>(screen)] = row;
    }
}
}
void NoteTowerRow(uint32_t row, uint32_t racer) { NoteResultRow(row, racer); }

// Test switch MKW_TEST_RESULTS_PAGES=N (M15's pictures): the results pages after a race, N of them, each captured once
// its rows have settled (3 s after the last row was filled or highlighted; MKW_CAPTURE_DIR, results-1.bmp ...), then A
// pressed for the next (port 2: solo testing's stand-in, the menu boot's). "results: pages captured" after the last.
void FrameCaptureNamed(const char* name); // frame_capture.cpp
namespace {
struct ResultsCapture {
    int taken = 0;
    bool pending = false, pressDue = false;
    std::chrono::steady_clock::time_point last{}, pressAt{};
};
ResultsCapture g_resultsCapture;
int g_scorePicture = -1; // (test pictures: layouts drawn since the last row counted to its end)
int ResultsPagesWanted() {
    static const int s_pages = [] {
        const char* v = EnvSwitches::Get("MKW_TEST_RESULTS_PAGES");
        return v != nullptr ? std::atoi(v) : 0;
    }();
    return s_pages;
}
void ResultsCaptureNoteRow() {
    ResultsCapture& rc = g_resultsCapture;
    if (ResultsPagesWanted() > rc.taken && !rc.pressDue) {
        rc.pending = true;
        rc.last = std::chrono::steady_clock::now();
    }
}
} // namespace
namespace {
bool g_scoreStrip = false; // (the strip's pictures are being taken: the test doesn't press A)
bool g_scoreCounting = false; // (a results page's rows are counting, or have: ResultsScoreBeforeDraw)
}
bool EightViewResultsStrip() { return g_scoreStrip; }
void EightViewResultsCaptureTick() {
    // With a capture folder: the page as its last row has counted (the tests leave right after), a picture a race (results-score-1.bmp ...).
    if (g_scorePicture >= 0 && ++g_scorePicture == 2) {
        g_scorePicture = -1;
        static int s_race = 0;
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(("results-score-" + std::to_string(++s_race)).c_str());
    }
    // Test switch MKW_TEST_RESULTS_STRIP=N: with a capture folder, the count of race N, a picture every tenth of a second for 3 s, then one a second
    // (results-count-00 ...). 100 + N: the totals shown 100 higher too, for the widest ones. The test's A waits 8 s.
    static const char* const s_value = EnvSwitches::Get("MKW_TEST_RESULTS_STRIP");
    static const uint32_t s_strip = s_value != nullptr ? static_cast<uint32_t>(std::atoi(s_value)) : 0u;
    static uint32_t s_races = 0;
    static int s_taken = -1;
    static std::chrono::steady_clock::time_point s_from{};
    if (s_strip != 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        if (!g_scoreCounting) s_taken = -1;
        else if (s_taken < 0) ++s_races, s_from = std::chrono::steady_clock::now();
        const int at = g_scoreCounting ? static_cast<int>(std::chrono::duration<float>(std::chrono::steady_clock::now() - s_from).count() * 10.0f) : -1;
        if (at > s_taken && (at < 30 || at / 10 != s_taken / 10) && at < 80 && s_races == s_strip % 100) {
            char name[32];
            std::snprintf(name, sizeof(name), "results-count-%02d", at);
            FrameCaptureNamed(name);
        }
        s_taken = std::max(s_taken, at);
        g_scoreStrip = at >= 0 && at < 80 && s_races == s_strip % 100;
    }
    ResultsCapture& rc = g_resultsCapture;
    const int wanted = ResultsPagesWanted();
    if (wanted <= 0 || rc.taken >= wanted) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (rc.pressDue && now >= rc.pressAt) {
        PAD_HLE_SoloPress(1, 0x0100, 6); // A
        rc.pressDue = false;
        rc.pending = true; // (the next page is captured 5 s on, rows or not)
        rc.last = now + std::chrono::seconds(2);
        RT_LOGF("eight-view", "results: A for the next page%c", 10);
    }
    if (rc.pending && now > rc.last + std::chrono::seconds(3)) {
        char name[32];
        std::snprintf(name, sizeof(name), "results-%d", rc.taken + 1);
        FrameCaptureNamed(name);
        rc.pending = false;
        ++rc.taken;
        RT_LOGF("eight-view", "results: page %d captured%c", rc.taken, 10);
        if (rc.taken >= wanted) {
            RT_LOGF("eight-view", "results: pages captured%c", 10);
        } else {
            rc.pressDue = true;
            rc.pressAt = now + std::chrono::seconds(1);
        }
    }
}

// A TV screen's racer is a CPU: its row must be a plain one, but the game colours a row by the racer's
// screen (+0x5). Runs fn with that racer's screen hidden (-1), as the screenless CPU it is.
template <typename Fn>
void WithTvRacerScreenless(uint32_t racer, Fn&& fn) {
    const uint32_t scenario = RaceScenario();
    if (scenario == 0 || !TvRacer(RaceTableForResults(), racer)) {
        fn();
        return;
    }
    const mkw::ScopedGuestWrite<int8_t> screenless(mkw::RaceScenario(scenario).Player(racer).Screen(), -1);
    fn();
}

// ---- The cup's score on the race's results page (doc 115; the user, Dec 28: people care about their score far more than VR) ----
#include "vr_count.h"
uint32_t EightViewVrMessage(uint32_t key, const char* text, uint32_t styleMessage); // cup_twist_texts.part.h
int EightViewResultsScore(uint32_t racer, int& gained, int& coins, int& total, bool& withCoins); // menu_front_end_cups.part.h
void EightViewResultsCounted(uint32_t racer, int total);                            // the row's total has counted up to this
// After a VS race of a cup the results rows show the points for the place in `get_point` and the cup's total in `total_score`,
// counting up by them; then, on all rows together, the race's coins (a text of ours between the two: the font's coin and
// "+4") come in and the total counts up by them too (the user, Dec 28: "start with the +15, then the plus for coins"). It
// ends as our standings page has it right after (that has the VR). Sudden death has
// neither: blank. Not on the TV tower (its rows go through the same Fill), not in battle; outside our menus the game's own
// numbers stay. Kill switch MKW_VR_RESULTS=0 (from when they were the VR's).
namespace {
bool ScoreResultsOn() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_VR_RESULTS");
        return v == nullptr || v[0] != '0';
    }();
    return on;
}
// The rows filled on this race's results page, with the texts they show in place of the game's points. The game counts its
// points up in those two fields (CtrlRaceResult::OnUpdate), so the texts are set again just before a row draws
// (ResultsScoreBeforeDraw, from wipe.part.h's draw hook), by the game's own SetTextBoxMessage.
struct ScoreRow {
    uint32_t row = 0, serial = 0, section = 0, position = 0; // (the section it is in: the memory is another's after it)
    uint32_t racer = 0, coinPane = 0, coinHandler = 0; // (our text for the coins; 0 none)
    bool coinsTried = false;
    std::array<std::array<char, 8>, 3> text{}; // get_point, total_score, total_point (the "pts" after it: the game's own stays)
    int32_t total = -1, gained = 0, coins = 0; // total_score counts from the total before the race to `total` (vr_count.h); -1: blank
    std::chrono::steady_clock::time_point from{}; // when it began to
    bool counts = false, counted = false;
};
std::vector<ScoreRow> g_scoreRows;
constexpr std::array<const char*, 3> kScorePanes{{"get_point", "total_score", "total_point"}};

// The row's panes, as the disc's layout has them: the points' right edge at 135, the total from 146, its "pts" from 220.8.
// With coins in the cup the points go left and the total right, for "[coin]+5" between them at a three-digit total.
constexpr float kPointsX = 135.0f, kTotalX = 146.0f, kUnitX = 220.8f, kPointsLeft = 27.0f, kTotalRight = 20.0f;
constexpr uint32_t kCoinsBeat = 15, kCoinsComeIn = 14; // frames
constexpr float kCoinsRight = 173.0f, kCoinsScale = 0.95f; // (the coins' right edge)
uint32_t RowPane(uint32_t row, const char* name) { return FindPaneDeep(UIControl(row).RootPanePointer().Get(), name); }
void MakeRoomForCoins(uint32_t row) {
    const auto move = [&](const char* name, float from, float by) {
        const uint32_t pane = RowPane(row, name);
        if (pane != 0 && std::fabs(Pane(pane).TransX().Get() - from) < 1.0f) Pane(pane).TransX().Set(from + by); // (once a layout)
    };
    move("get_point", kPointsX, -kPointsLeft);
    move("total_score", kTotalX, kTotalRight);
    move("total_point", kUnitX, kTotalRight);
}
// The row's text for its coins: a copy of `get_point` beside it, drawn as it is (0: not made). The layout doesn't draw a text
// box itself: each has a Text::PaneHandler (its pane, its glyphs +4 and how many fit +8, the kind with their own style +0xC and
// +0x10, the counts +0x14 and +0x18), which the draw list's entry points at and SetTextBoxMessage finds by the pane's name in
// the layout's array (+0x6C, count +0x70). Ours has its own, put in that array's place while its text is set (ResultsScoreBeforeDraw).
constexpr const char* kCoinsPane = "cup_coins";
constexpr uint32_t kHandlers = 0x6C, kHandlerCount = 0x70, kHandlerSize = 28, kGlyphSize = 24, kCoinGlyphs = 8;
uint32_t MakeCoinsPane(CpuContext* ctx, uint32_t row, uint32_t& handler) {
    using namespace twist_coins;
    const uint32_t source = RowPane(row, "get_point");
    if (source == 0 || KindOf(source) != PaneKind::Text) return 0;
    const uint32_t srcMat = Memory::Read32(source + 0x28), parent = Memory::Read32(source + 0x0C), srcBuffer = Memory::Read32(source + kTextBoxBuffer);
    const uint32_t srcGx = IsGuestPointer(srcMat) ? Memory::Read32(srcMat + kMatGxMem) : 0u;
    const uint32_t size = BlockSize(source), gxSize = IsGuestPointer(srcGx) ? BlockSize(srcGx) : 0u, bytes = Memory::Read16(source + kTextBoxLength - 2);
    // Its entry in the layout's draw list (MakePicture, cup_twist_coins.part.h).
    const uint32_t layout = row + kCtrlMainLayout;
    uint32_t entry = Memory::Read32(layout + kHolderHead);
    for (int i = 0; i < 64 && IsGuestPointer(entry) && Memory::Read32(Memory::Read32(entry + 8)) != source; ++i) entry = Memory::Read32(entry + 4);
    const uint32_t srcHandler = IsGuestPointer(entry) ? Memory::Read32(entry + 8) : 0u, srcGlyphs = srcHandler != 0 ? Memory::Read32(srcHandler + 4) : 0u;
    if (srcHandler == 0 || Memory::Read32(srcHandler) != source || !IsGuestPointer(srcGlyphs) || !IsGuestPointer(parent) || !IsGuestPointer(srcBuffer) || size < 0x104 || size > 0x140 ||
        !IsGuestPointer(srcMat) || (srcGx != 0 && (gxSize == 0 || gxSize > 0x400)) || bytes == 0) { // (a text's material may have no GX block)
        RT_LOGF("eight-view", "results row: WRONG, no text for the coins (pane size %u, material %u, text %u, handler %08X)%c", size, gxSize, bytes, srcHandler, 10);
        return 0;
    }
    const uint32_t text = LytAlloc(ctx, size), mat = LytAlloc(ctx, kMaterialSize), gx = srcGx != 0 ? LytAlloc(ctx, gxSize) : 0u, buffer = LytAlloc(ctx, bytes), draw = LytAlloc(ctx, 12),
                   glyphs = LytAlloc(ctx, kGlyphSize * kCoinGlyphs);
    handler = LytAlloc(ctx, kHandlerSize);
    if (glyphs == 0 || handler == 0 || text == 0 || mat == 0 || (srcGx != 0 && gx == 0) || buffer == 0 || draw == 0) return 0; // (what was made is freed with the layout's heap)
    Copy(text, source, size & ~3u);
    Copy(mat, srcMat, kMaterialSize);
    if (gx != 0) Copy(gx, srcGx, gxSize & ~3u);
    for (uint32_t i = 0; i < bytes; ++i) Memory::Write8(buffer + i, 0);
    // No links, no children, no animations; its own material, text and name.
    Memory::Write32(text + 4, 0);
    Memory::Write32(text + 8, 0);
    Memory::Write32(text + 0x0C, 0);
    EmptyList(text + 0x10);
    EmptyList(text + 0x1C);
    Memory::Write32(text + 0x28, mat);
    Memory::Write32(text + 0xB4, 0);
    for (uint32_t i = 0; i < 16; ++i) Memory::Write8(text + 0xBC + i, i < std::strlen(kCoinsPane) ? kCoinsPane[i] : 0);
    Memory::Write32(text + kTextBoxBuffer, buffer);
    Memory::Write16(text + kTextBoxLength, 0);
    EmptyList(mat + 4);
    if (gx != 0) Memory::Write32(mat + kMatGxMem, gx), Memory::Write8(mat + kMatUserAllocated, 0);
    for (uint32_t i = 0; i < 20; ++i) Memory::Write8(mat + 0x44 + i, i < std::strlen(kCoinsPane) ? kCoinsPane[i] : 0);
    const CpuContext saved = *ctx;
    ctx->gpr[3] = parent;
    ctx->gpr[4] = text;
    MKW_GUEST_FUNC(80078C00)(ctx); // nw4r::lyt::Pane::AppendChild
    *ctx = saved;
    Copy(handler, srcHandler, kHandlerSize);
    for (uint32_t i = 0; i < kCoinGlyphs; ++i) Copy(glyphs + i * kGlyphSize, srcGlyphs, kGlyphSize);
    Memory::Write32(handler, text);
    Memory::Write32(handler + 4, glyphs);
    Memory::Write32(handler + 8, kCoinGlyphs);
    for (const uint32_t at : {0x0Cu, 0x10u, 0x14u, 0x18u}) Memory::Write32(handler + at, 0);
    Memory::Write32(draw, Memory::Read32(entry));
    Memory::Write32(draw + 4, 0);
    Memory::Write32(draw + 8, handler);
    Memory::Write32(Memory::Read32(layout + kHolderTail) + 4, draw);
    Memory::Write32(layout + kHolderTail, draw);
    Pane(text).TransX().Set(kCoinsRight);
    return text;
}

void ShowRowScore(uint32_t row, uint32_t position, uint32_t racer) {
    ScoreRow r;
    for (const ScoreRow& was : g_scoreRows) { // (filled again: its coins' text is still there)
        if (was.row == row && was.serial == cup_twist::RaceSerial() && was.section == mkw::SectionMgr::Get().Section().Address()) r.coinPane = was.coinPane, r.coinHandler = was.coinHandler, r.coinsTried = was.coinsTried;
    }
    g_scoreRows.erase(std::remove_if(g_scoreRows.begin(), g_scoreRows.end(), [&](const ScoreRow& r) { return r.row == row; }),
                      g_scoreRows.end());
    const uint32_t scenario = RaceScenario();
    if (!ScoreResultsOn() || scenario == 0 || racer >= kPlayerCount || position == 0 || position > kPlayerCount) return;
    if (std::find(g_towerRows.begin(), g_towerRows.end(), row) != g_towerRows.end()) return;
    if (mkw::RaceScenario(scenario).Settings().GameMode().Get() != mkw::Settings::kGameModeVs) return;
    int gained = 0, coins = 0, total = 0;
    bool withCoins = false;
    const int score = EightViewResultsScore(racer, gained, coins, total, withCoins); // (0 once the race is recorded: not the standings after it)
    if (score == 0) return;
    r.row = row;
    r.position = position;
    r.racer = racer;
    r.serial = cup_twist::RaceSerial();
    r.section = mkw::SectionMgr::Get().Section().Address();
    if (score == 1) {
        r.total = total;
        r.gained = gained;
        r.coins = coins;
        std::snprintf(r.text[0].data(), r.text[0].size(), "%+d", gained - coins);
        if (withCoins) MakeRoomForCoins(row);
        std::snprintf(r.text[1].data(), r.text[1].size(), "%d", vr_count::Shown(total, gained, 0));
    }
    g_scoreRows.push_back(r);
    g_scoreCounting = false;
    static uint32_t s_logged = 0;
    if ((s_logged >> position & 1u) == 0) {
        RT_LOGF("eight-view", "results row %u: racer %u %+d and %d coins, total %d%c", position, racer, gained - coins, coins, r.total, 10);
        s_logged |= 1u << position;
    }
}
} // namespace
void CupTwistBeforeControlDraw(CpuContext* ctx, uint32_t ctrl); // cup_twist_hud.part.h
// (Also the cup twist's count and pop-up texts: this is the one call before each control draws, in wipe.part.h.)
void ResultsScoreBeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    CupTwistBeforeControlDraw(ctx, ctrl);
    if (g_scoreRows.empty()) return;
    const auto it = std::find_if(g_scoreRows.begin(), g_scoreRows.end(), [&](const ScoreRow& r) { return r.row == ctrl; });
    if (it == g_scoreRows.end()) return;
    if (it->serial != cup_twist::RaceSerial() || it->section != mkw::SectionMgr::Get().Section().Address()) {
        g_scoreRows.erase(it);
        if (g_scoreRows.empty()) g_scoreCounting = false;
        return;
    }
    float coinsIn = 0.0f; // 0 to 1: the coins coming in
    if (it->total >= 0) {
        // The game's rows count once their page is in place (OnUpdate: the page's state is 4).
        const uint32_t group = Memory::Read32(ctrl + 100), page = IsGuestPointer(group) ? Memory::Read32(group + 12) : 0;
        const auto now = std::chrono::steady_clock::now();
        if (!it->counts && IsGuestPointer(page) && Memory::Read32(page + 8) == 4) { // (all its rows from one moment)
            for (ScoreRow& r : g_scoreRows) {
                if (!r.counts) r.counts = true, r.from = now;
            }
            g_scoreCounting = true;
        }
        const auto frames = static_cast<uint32_t>(it->counts ? std::chrono::duration<float>(now - it->from).count() * 60.0f : 0.0f);
        // The place's points on every row, a short beat, then the coins on every row.
        uint32_t coinsAt = 0, end = 0;
        for (const ScoreRow& r : g_scoreRows) {
            const int32_t points = r.gained - r.coins;
            coinsAt = std::max(coinsAt, points > 0 ? vr_count::Frames(points) : 0u);
        }
        coinsAt += kCoinsBeat;
        const uint32_t since = frames > coinsAt ? frames - coinsAt : 0u;
        end = it->coins > 0 ? coinsAt + std::max(vr_count::Frames(it->coins), kCoinsComeIn) : vr_count::Frames(it->gained);
        coinsIn = std::min(1.0f, static_cast<float>(since) / static_cast<float>(kCoinsComeIn));
        const int32_t shown = since == 0 ? vr_count::Shown(it->total - it->coins, it->gained - it->coins, frames) : vr_count::Shown(it->total, it->coins, since);
        static const int s_more = [] {
            const char* v = EnvSwitches::Get("MKW_TEST_RESULTS_STRIP");
            return v != nullptr && std::atoi(v) >= 100 ? 100 : 0;
        }();
        std::snprintf(it->text[1].data(), it->text[1].size(), "%d", shown + s_more);
        if (it->counts && !it->counted && frames >= end && shown == it->total) {
            it->counted = true;
            EightViewResultsCounted(it->racer, shown);
            if (std::all_of(g_scoreRows.begin(), g_scoreRows.end(), [](const ScoreRow& r) { return r.counted || r.total < 0; })) g_scorePicture = 0;
            RT_LOGF("eight-view", "results row %u: counted from %d by %d, coins %d, to %d in %u frames%c", it->position, it->total - it->gained,
                    it->gained - it->coins, it->coins, it->total, frames, 10);
        }
    }
    const CpuContext saved = *ctx;
    if (it->coins > 0 && it->coinPane == 0 && !it->coinsTried) {
        it->coinsTried = true;
        it->coinPane = MakeCoinsPane(ctx, ctrl, it->coinHandler);
    }
    if (it->coinPane != 0) { // (in with a small swell, and there to stay)
        Pane p(it->coinPane);
        const float scale = kCoinsScale * (1.0f + 0.15f * std::sin(3.14159f * coinsIn));
        p.ScaleX().Set(1.2f * scale);
        p.ScaleY().Set(scale);
        p.Alpha().Set(static_cast<uint8_t>(255.0f * std::min(1.0f, coinsIn * 2.0f)));
        p.Flags().Set(static_cast<uint8_t>(coinsIn > 0.0f && it->coins > 0 ? p.Flags().Get() | Pane::kFlagVisible : p.Flags().Get() & ~Pane::kFlagVisible));
    }
    char coins[8];
    std::snprintf(coins, sizeof(coins), "*+%d", it->coins);
    for (size_t f = 0; f < kScorePanes.size() + (it->coinPane != 0 ? 1u : 0u); ++f) {
        // (One entry per field, shared by the rows: the text is copied into the pane when it is set.)
        // The game's own "pts" (the row's own message, 1313) says "pt" or "pts" by the number it is given: ours.
        const bool points = f == 2 && it->total >= 0;
        const uint32_t message = points ? Memory::Read32(ctrl + 400) : EightViewVrMessage(static_cast<uint32_t>(f), f == 3 ? coins : it->text[f].data(), 9501);
        if (message == 0) continue;
        const uint32_t name = (ctx->gpr[1] - 0x200u) & ~0xFu; // (scratch below the stack)
        const char* pane = f == 3 ? kCoinsPane : kScorePanes[f];
        uint32_t i = 0;
        do Memory::Write8(name + i, static_cast<uint8_t>(pane[i])); while (pane[i++] != 0);
        const uint32_t info = points ? name - 0x120u : 0; // (its message info: the number first)
        for (uint32_t k = 0; points && k < 0x100u; k += 4) Memory::Write32(info + k, k == 0 ? static_cast<uint32_t>(std::atoi(it->text[1].data())) : 0u);
        ctx->gpr[1] = name - 0x220u;
        ctx->gpr[3] = ctrl;
        ctx->gpr[4] = name;
        ctx->gpr[5] = message;
        ctx->gpr[6] = info;
        const uint32_t array = ctrl + twist_coins::kCtrlMainLayout + kHandlers, count = ctrl + twist_coins::kCtrlMainLayout + kHandlerCount;
        const uint32_t wasArray = Memory::Read32(array), wasCount = Memory::Read32(count);
        if (f == 3) Memory::Write32(array, it->coinHandler), Memory::Write32(count, 1);
        MKW_GUEST_FUNC(8063DCBC)(ctx); // LayoutUIControl::SetTextBoxMessage
        if (f == 3) Memory::Write32(array, wasArray), Memory::Write32(count, wasCount);
        *ctx = saved;
    }
}

extern "C" void CtrlRaceResult_Fill_807f5fec(CpuContext* ctx) {
    const RaceTable& table = RaceTableForResults();
    const uint32_t row = ctx->gpr[3];
    const uint32_t position = ctx->gpr[4];
    const uint32_t racer = ctx->gpr[5];
    if (TvRacer(table, racer)) {
        WithTvRacerScreenless(racer, [&] { MKW_GUEST_NEXT(807F5FEC)(ctx); });
        NoteResultRow(row, racer);
        ShowRowScore(row, position, racer);
        return;
    }
    const uint32_t groups = Memory::Read32(row + 0x98);
    // Only for the spectated racers' rows: animation 4 is also the plain (no highlight) row.
    g_resultRowGroup =
        SpectatorHud(table) && ExtraPlayerScreen(table, racer) >= 0 && IsGuestPointer(groups) ? groups + 4 * 0x44 : 0;
    const mkw::ScopedValue<bool> inRow(g_inResultRow, true);
    // Local players' rows also get the moving highlight (group 2 animation 1); the spectated racers
    // are CPU-type, so their type reads local for the call, like for the name balloons.
    const uint32_t scenario = RaceScenario();
    if (g_resultRowGroup != 0 && scenario != 0) {
        const mkw::ScopedGuestWrite<uint32_t> local(mkw::RaceScenario(scenario).Player(racer).PlayerType(),
                                                    mkw::ScenarioPlayer::kTypeLocal);
        MKW_GUEST_NEXT(807F5FEC)(ctx);
    } else {
        MKW_GUEST_NEXT(807F5FEC)(ctx);
    }
    g_resultRowGroup = 0;
    NoteResultRow(row, racer);
    ShowRowScore(row, position, racer);
    ResultsCaptureNoteRow();
}
REGISTER_NATIVE_WRAPPER_AS(0x807F5FEC, CtrlRaceResult_Fill_807f5fec, "CtrlRaceResult_Fill_807f5fec");

// CtrlRaceResult::FillName(row, racer) (USA 0x807EACCC): the row's name; a player's name tag in its place.
extern "C" void CtrlRaceResult_FillName_807f52f4(CpuContext* ctx) {
    const uint32_t row = ctx->gpr[3], racer = ctx->gpr[4] & 0xFFu;
    MKW_GUEST_NEXT(807F52F4)(ctx);
    ShowNameTag(ctx, row, racer, "player_name");
}
REGISTER_NATIVE_WRAPPER_AS(0x807F52F4, CtrlRaceResult_FillName_807f52f4, "CtrlRaceResult_FillName_807f52f4");

// CtrlRaceResult (USA 0x807EB6FC; row in r3, racer in r4) sets the same highlight animation from the
// racer's screen for the VS standings after a race (total points), so its rows get the same
// treatment as CtrlRaceResult::Fill's.
extern "C" void CtrlRaceResult_SetHighlight_807f5d24(CpuContext* ctx) {
    const RaceTable& table = RaceTableForResults();
    const uint32_t row = ctx->gpr[3];
    const uint32_t racer = ctx->gpr[4] & 0xFFu;
    const uint32_t groups = Memory::Read32(row + 0x98);
    g_resultRowGroup =
        SpectatorHud(table) && ExtraPlayerScreen(table, racer) >= 0 && IsGuestPointer(groups) ? groups + 4 * 0x44 : 0;
    const mkw::ScopedValue<bool> inRow(g_inResultRow, true);
    WithTvRacerScreenless(racer, [&] { MKW_GUEST_NEXT(807F5D24)(ctx); });
    g_resultRowGroup = 0;
    NoteResultRow(row, racer);
    ResultsCaptureNoteRow();
}
REGISTER_NATIVE_WRAPPER_AS(0x807F5D24, CtrlRaceResult_SetHighlight_807f5d24, "CtrlRaceResult_SetHighlight_807f5d24");

// CtrlRaceResultTeam::InitSelf(control) (USA 0x807EC3BC): a team's 6 rows. It sorts the team's racers into entries
// (+372, 20 bytes each, the racer at +12), then names a row control (+kTeamRows, 372 bytes each) from each.
extern "C" void CtrlRaceResultTeam_InitSelf_807f69e4(CpuContext* ctx) {
    constexpr uint32_t kTeamRows = 496, kTeamRowBytes = 372;
    const uint32_t control = ctx->gpr[3];
    MKW_GUEST_NEXT(807F69E4)(ctx);
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t row = control + kTeamRows + i * kTeamRowBytes, racer = Memory::Read32(control + 372 + i * 20 + 12);
        if (racer < kPlayerCount) ShowNameTag(ctx, row, racer, "mii_name");
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x807F69E4, CtrlRaceResultTeam_InitSelf_807f69e4, "CtrlRaceResultTeam_InitSelf_807f69e4");

// AnimationGroup::SetAnimation(group, index, frame) (USA 0x8060B4FC).
extern "C" void AnimationGroup_SetAnimation_8063c91c(CpuContext* ctx) {
    // With teams, Fill asks for 5/6 (team red/blue) for every racer: that is the row's colour, keep it.
    if (g_resultRowGroup != 0 && ctx->gpr[3] == g_resultRowGroup && ctx->gpr[4] >= kNativeLocals &&
        ctx->gpr[4] < kMaxScreens && !TeamsOn()) {
        ctx->gpr[4] = BankSlot(ctx->gpr[4]);
    } else if (g_inResultRow && ctx->gpr[4] >= kRowAnimations && ctx->gpr[4] < kMaxScreens) {
        ctx->gpr[4] = BankSlot(ctx->gpr[4]); // no such animation: never read past the row's
    }
    MKW_GUEST_NEXT(8063C91C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x8063C91C, AnimationGroup_SetAnimation_8063c91c, "AnimationGroup_SetAnimation_8063c91c");


// End-of-cup results (the award scene's rows): AwardDemoResultItem::SetValues(item, slot, teams?, ..)
// (USA 0x8062194C, PAL 0x805BBBD0) colours a row by its award slot (the awards scenario, Racedata
// +0x1800): animation group 3 gets player colour 0-3 for slots 0-3 and nothing for slots 4+, so with
// players 5-8 in the award (Racedata_InitAwards) rows 5-8 stayed player 1's orange (playtest, Dec 5
// 2026). Rows 5-8 are recoloured at draw like the race results rows (wipe.part.h, NoteAwardRow).
void NoteAwardRow(uint32_t item, uint32_t slot); // wipe.part.h
void PodiumWinnerLine(CpuContext* ctx, uint32_t item, uint32_t racer);
void PodiumStand();
uint32_t PodiumResultRow(uint32_t item, uint32_t racer); // menu_front_end_podium.part.h (our cup's teams, any size)
extern "C" void AwardDemoResultItem_SetValues_805bbbd0(CpuContext* ctx) {
    const uint32_t slot = ctx->gpr[4];
    const uint32_t item = ctx->gpr[3] = PodiumResultRow(ctx->gpr[3], slot);
    const bool teams = ctx->gpr[5] != 0;
    MKW_GUEST_NEXT(805BBBD0)(ctx);
    PodiumWinnerLine(ctx, item, slot);
    PodiumStand();
    ShowPlayerTag(ctx, item, static_cast<int32_t>(slot), "mii_name"); // (an award slot is a racer: the players come first)
    if (slot < kMaxLocals && !teams) {
        NoteAwardRow(item, slot);
        static bool s_logged = false;
        if (slot >= kNativeLocals && !s_logged) {
            s_logged = true;
            RT_LOGF("eight-view", "awards: rows 5-8 of the end-of-cup results get players 5-8's colours%c", 10);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x805BBBD0, AwardDemoResultItem_SetValues_805bbbd0, "AwardDemoResultItem_SetValues_805bbbd0");

// ---- Win/lose jingle after a team race ----------------------------------------------------------------
// The race audio's result jingle (USA 0x8070A71C, Audio::RaceMgr::Calc / SetRaceState): in a team race it
// counts how many screens' racers (hudPlayerIds[0 .. RaceMgr +76)) won or lost (USA 0x80783F98 per racer)
// and picks the win, lose or mixed jingle. +76 is the race audio's screen count, kept at 4, so players 5-8
// didn't count: with players 1-4 all on the losing side the jingle was "lose" even if 5-8 won. For the
// call the count covers every screen with a HUD (race table; TV screens are last and have none). The
// function only reads +76 as its loop bound and calls nothing else that reads it.
extern "C" void Audio_RaceMgr_ResultJingle_807121c0(CpuContext* ctx) {
    const uint32_t raceMgr = ctx->gpr[3];
    const uint32_t hudScreens = RaceTableLive().active ? RaceTableLive().hudSlots : 0u;
    if (!g_state.active || hudScreens <= kNativeLocals || !TeamsOn() || !IsGuestPointer(raceMgr) ||
        Memory::Read8(raceMgr + 76) != 4) {
        MKW_GUEST_NEXT(807121C0)(ctx);
        return;
    }
    const mkw::ScopedGuestWrite<uint8_t> count(mkw::GuestRef<uint8_t>(raceMgr + 76), static_cast<uint8_t>(hudScreens));
    MKW_GUEST_NEXT(807121C0)(ctx);
    static bool s_logged = false;
    if (!s_logged) {
        s_logged = true;
        RT_LOGF("eight-view", "result jingle: chosen from %u screens' teams (jingle %u)%c", hudScreens, ctx->gpr[3], 10);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x807121C0, Audio_RaceMgr_ResultJingle_807121c0, "Audio_RaceMgr_ResultJingle_807121c0");

// ---- AI: players 5-8 count as players of their team -----------------------------------------------------
// AiHolder_getRealPlayerCountPerTeam(holder, int* red, int* blue) (USA 0x8072C284) counts the real
// players per team from the AI's player table (holder +84, 12 entries; racer = entry->+0->+0->+16,
// team = Racedata +244 + racer * 240). Its caller (USA 0x80731E20) tunes the CPUs of each team by it.
// Players 5-8 are filed as CPUs in the AI's tables (reconnect.part.h, AI_RaceTables_Add), so they
// weren't counted. Racers local from the build (race table) that aren't in the table are added.
// The caller picks a row of six by (local players, players on red), and its rows end at 4 on red (USA 0x8089E1B0 + 24 *
// red for 4 local players): with 5 or more there the CPUs got garbage numbers and read far past their speed table
// (0x80734050; Dec 23, 2026, 5 v 5 with 2 CPUs). More than 4 players are scaled to 4 (team_counts.h).
extern "C" void AiHolder_GetRealPlayerCountPerTeam_807398ac(CpuContext* ctx) {
    const uint32_t holder = ctx->gpr[3];
    const uint32_t red = ctx->gpr[4];
    const uint32_t blue = ctx->gpr[5];
    MKW_GUEST_NEXT(807398AC)(ctx);
    const mkw::RaceScenario scenario = Scenario();
    if (!g_state.active || !RaceTableLive().active || !scenario.Valid() || !IsGuestPointer(holder) ||
        !IsGuestPointer(red) || !IsGuestPointer(blue)) {
        return;
    }
    std::array<bool, kPlayerCount> listed{};
    for (uint32_t i = 0; i < 12; ++i) {
        const uint32_t entry = Memory::Read32(holder + 84 + i * 4);
        const uint32_t a = IsGuestPointer(entry) ? Memory::Read32(entry) : 0;
        const uint32_t b = IsGuestPointer(a) ? Memory::Read32(a) : 0;
        const uint32_t racer = IsGuestPointer(b) ? Memory::Read8(b + 16) : 0xFFu;
        if (racer < kPlayerCount) {
            listed[racer] = true;
        }
    }
    uint32_t added = 0;
    for (uint32_t r = 0; r < kPlayerCount; ++r) {
        if (listed[r] || !RaceTableLive().RacerHas(r, kEvLocalAtBuild)) {
            continue;
        }
        const uint32_t team = scenario.Player(r).Team().Get();
        const uint32_t out = team == 0 ? red : team == 1 ? blue : 0;
        if (out != 0) {
            Memory::Write32(out, Memory::Read32(out) + 1);
            ++added;
        }
    }
    const uint32_t reds = Memory::Read32(red), blues = Memory::Read32(blue);
    const team_counts::Counts row = team_counts::ScaledToFour(reds, blues);
    Memory::Write32(red, row.red);
    Memory::Write32(blue, row.blue);
    static bool s_logged = false;
    if (added != 0 && !s_logged) {
        s_logged = true;
        RT_LOGF("eight-view", "AI team balance: %u players 5-12 counted as players (red %u, blue %u; the game's row: %u v %u)%c",
                added, reds, blues, row.red, row.blue, 10);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x807398AC, AiHolder_GetRealPlayerCountPerTeam_807398ac,
                           "AiHolder_GetRealPlayerCountPerTeam_807398ac");

// ---- Star and Mega music for screens 5-8 ------------------------------------------------------------
// Audio::RaceMgr::IsAPlayerInMega / IsAPlayerInStar / IsAPlayerSquishedOrSmall (USA 0x80709CFC,
// 0x80709C88, 0x80709BC4) decide the item music (Audio::ItemAlterationMgr): each loops over the
// local players' kart actors (RaceMgr +0x18, count at +0x28) and reads the kart status (+0xC bit
// 0x8000 Mega, +0x8 bit 0x80000000 Star, +0xC bit 0x80 squished or small). A spectated racer's Mega
// or Star changed nothing, so the screens 5-8 racers are checked too (kart status = KartObject
// -> +0 -> +4).
namespace {
bool SpectatedKartStatus(uint32_t offset, uint32_t mask) {
    const RaceTable& table = RaceTableLive();
    if (!table.active || table.screens <= table.nativeScreens) {
        return false;
    }
    const uint32_t mgr = Memory::Read32(kKartObjectManager);
    const uint32_t list = IsGuestPointer(mgr) ? Memory::Read32(mgr + 0x20) : 0;
    if (!IsGuestPointer(list)) {
        return false;
    }
    for (uint32_t sc = EightViewLinkedHalf() >= 0 ? 0u : table.nativeScreens; sc < table.screens; ++sc) {
        const EightViewScreenInfo& e = table.screen[sc];
        if (e.racer < 0 || (e.flags & kEvPlayerAudio) == 0 || !EightViewHere(sc)) {
            continue; // a TV screen's CPU, like the 3-player race's 4th screen: not a player
        }
        const uint32_t kart = Memory::Read32(list + static_cast<uint32_t>(e.racer) * 4);
        const uint32_t pointers = IsGuestPointer(kart) ? Memory::Read32(kart) : 0;
        const uint32_t status = IsGuestPointer(pointers) ? Memory::Read32(pointers + 4) : 0;
        if (IsGuestPointer(status) && (Memory::Read32(status + offset) & mask) != 0) {
            return true;
        }
    }
    return false;
}
// The game's answer (r3) is for the first four screens' players; with a linked game, only this game's players count.
void PlayerStatusHere(CpuContext* ctx, uint32_t offset, uint32_t mask) {
    const bool linked = RaceTableLive().active && EightViewLinkedHalf() >= 0;
    if (linked || ctx->gpr[3] == 0) {
        ctx->gpr[3] = SpectatedKartStatus(offset, mask) ? 1u : 0u;
    }
}
} // namespace

extern "C" void AudioRaceMgr_IsAPlayerInMega_807117a0(CpuContext* ctx) {
    MKW_GUEST_NEXT(807117A0)(ctx);
    PlayerStatusHere(ctx, 0xC, 0x8000u);
}
REGISTER_NATIVE_WRAPPER_AS(0x807117A0, AudioRaceMgr_IsAPlayerInMega_807117a0, "AudioRaceMgr_IsAPlayerInMega_807117a0");

extern "C" void AudioRaceMgr_IsAPlayerInStar_8071172c(CpuContext* ctx) {
    MKW_GUEST_NEXT(8071172C)(ctx);
    PlayerStatusHere(ctx, 0x8, 0x80000000u);
}
REGISTER_NATIVE_WRAPPER_AS(0x8071172C, AudioRaceMgr_IsAPlayerInStar_8071172c, "AudioRaceMgr_IsAPlayerInStar_8071172c");

extern "C" void AudioRaceMgr_IsAPlayerSquishedOrSmall_80711668(CpuContext* ctx) {
    MKW_GUEST_NEXT(80711668)(ctx);
    PlayerStatusHere(ctx, 0xC, 0x80u);
}
REGISTER_NATIVE_WRAPPER_AS(0x80711668, AudioRaceMgr_IsAPlayerSquishedOrSmall_80711668,
                           "AudioRaceMgr_IsAPlayerSquishedOrSmall_80711668");


// Audio::KartActor::SetNonLocalVolumeAndPriority (USA 0x80705468) turns down the volume and priority
// of every kart sound (engine, bumps, drifts, ...) for a kart that isn't a local player's (actor
// +0xE0 = 0, set when the actor is linked, before the spectated racers get their screens). On a
// spectator screen that kart is the one being followed, so for a spectated racer's actor it runs as
// a local player's for the call. (The actor isn't made local outright: its screen index, +0xB3, is
// passed on to sound tables sized for 4 players.)
namespace {
// Spectated on a player's screen (a TV screen's CPU stays a quiet non-local kart, as in the game).
bool IsPlayerSpectated(uint32_t racer) { 
    const int32_t screen = ExtraPlayerScreen(RaceTableLive(), racer);
    return screen >= 0 && EightViewHere(static_cast<uint32_t>(screen));
}
} // namespace
extern "C" void AudioKartActor_SetNonLocalVolumeAndPriority_8070be0c(CpuContext* ctx) {
    const uint32_t actor = ctx->gpr[3];
    bool spectated = false;
    if (g_state.active && g_state.spectatedCount > 0 && Memory::Read8(actor + 0xE0) == 0) {
        const uint32_t link = Memory::Read32(actor + 0xDC);
        const uint32_t a = IsGuestPointer(link) ? Memory::Read32(link) : 0;
        const uint32_t b = IsGuestPointer(a) ? Memory::Read32(a) : 0;
        spectated = IsGuestPointer(b) && IsPlayerSpectated(Memory::Read8(b + 0x10));
    }
    if (!spectated) {
        MKW_GUEST_NEXT(8070BE0C)(ctx);
        return;
    }
    Memory::Write8(actor + 0xE0, 1);
    MKW_GUEST_NEXT(8070BE0C)(ctx);
    Memory::Write8(actor + 0xE0, 0);
}
REGISTER_NATIVE_WRAPPER_AS(0x8070BE0C, AudioKartActor_SetNonLocalVolumeAndPriority_8070be0c,
                           "AudioKartActor_SetNonLocalVolumeAndPriority_8070be0c");


// ---- Sound start statistics (diagnostic) ---------------------------------------------------------
// MKW_AUDIO_STATS=1: every nw4r::snd::SoundArchivePlayer::SetupSoundImpl (USA 0x800A1780; player,
// handle, sound id, start info) is counted by its result (0 = started; otherwise the reason it
// didn't, e.g. low priority when the voice or player limits are full), and every ~10 s the log gets
// the counts and the sound ids that most often failed. For comparing 8-view with a 4-player race.
namespace {
struct SoundStats {
    uint32_t started = 0;
    std::map<uint32_t, uint32_t> failedByResult;
    std::map<uint32_t, uint32_t> failedById;
    std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
};
SoundStats g_soundStats;

// MKW_AUDIO_STATS=race-end also logs every sound start from the first finish of a race until the
// screens after it are gone: sound id, result, and the three guest functions that asked for it, to see
// which post-race sounds screens 5-8 get compared with screens 1-4 (and with a 4-player race).
bool AudioTraceRaceEnd() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_AUDIO_STATS");
        return v != nullptr && std::strcmp(v, "race-end") == 0;
    }();
    return s_on;
}

extern "C" {
extern const uint32_t kGuestMapSymbolCount;
extern const uint32_t kGuestMapSymbolAddresses[];
extern const char* const kGuestMapSymbolNames[];
}

std::string GuestCodeName(uint32_t address) {
    const uint32_t* end = kGuestMapSymbolAddresses + kGuestMapSymbolCount;
    const uint32_t* it = std::upper_bound(kGuestMapSymbolAddresses, end, address);
    char buffer[160];
    if (it == kGuestMapSymbolAddresses || address - *(it - 1) >= 0x10000u) {
        std::snprintf(buffer, sizeof(buffer), "%08X", address);
    } else {
        const size_t index = static_cast<size_t>(it - 1 - kGuestMapSymbolAddresses);
        std::snprintf(buffer, sizeof(buffer), "%s+0x%X", kGuestMapSymbolNames[index], address - *(it - 1));
    }
    return buffer;
}

// In a race once any racer has finished (8-view or not, for comparing), and on the screens after an
// 8-view race (its race table, g_lastRaceTable).
bool InRaceEndWindow() {
    if (!g_raceTable.active && g_lastRaceTable.active) {
        return true;
    }
    const uint32_t raceinfo = Memory::Read32(MKW_GADDR(809BD730));
    const uint32_t players = IsGuestPointer(raceinfo) ? Memory::Read32(raceinfo + 0xC) : 0;
    if (!IsGuestPointer(players)) {
        return false;
    }
    // (Raceinfo's list has one entry per racer of the race: scenario +0x4.)
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const uint32_t racers = racedata.Valid() ? std::min<uint32_t>(Memory::Read8(racedata.Race().Address() + 4), 12u) : 0u;
    for (uint32_t r = 0; r < racers; ++r) {
        const uint32_t info = Memory::Read32(players + r * 4);
        if (IsGuestPointer(info) && (Memory::Read32(info + 0x38) & 0x2u) != 0) {
            return true;
        }
    }
    return false;
}

// Each distinct start (id, result, callers) is logged the first time; repeats (held sounds that fail
// every frame) are counted and listed when the window ends.
// nw4r::snd::SoundArchivePlayer +52: its SoundPlayers, 92 bytes each; a SoundPlayer starts with its
// sound list (ut::LinkList, count at +0), +36 is how many may play at once and +40 the cap on that.
void LogSoundPlayers(uint32_t archivePlayer) {
    const uint32_t players = IsGuestPointer(archivePlayer) ? Memory::Read32(archivePlayer + 52) : 0;
    if (!IsGuestPointer(players)) {
        return;
    }
    std::string text;
    for (uint32_t i = 0; i < 24; ++i) {
        const uint32_t player = players + i * 92;
        const uint32_t playing = Memory::Read32(player), allowed = Memory::Read32(player + 36), cap = Memory::Read32(player + 40);
        if (allowed > 256 || playing > 256) {
            break; // past the array
        }
        text += " p" + std::to_string(i) + "=" + std::to_string(playing) + "/" + std::to_string(allowed) + "/" + (cap == 0x7FFFFFFFu ? std::string("-") : std::to_string(cap)) +
                (playing >= allowed && allowed > 0 ? "!" : "");
    }
    RT_LOGF("audio-trace", "sound players (playing/allowed/cap, ! = full):%s%c", text.c_str(), 10);
}

void TraceRaceEndSound(uint32_t archivePlayer, uint32_t entryLr, uint32_t entrySp, uint32_t soundId, uint32_t result) {
    static std::map<std::string, uint32_t> s_seen;
    static bool s_inWindow = false;
    static auto s_lastCounts = std::chrono::steady_clock::now();
    const auto logCounts = [] {
        for (const auto& [line, count] : s_seen) {
            if (count > 1) {
                RT_LOGF("audio-trace", "x%u %s%c", count, line.c_str(), 10);
            }
        }
    };
    const bool inWindow = InRaceEndWindow();
    if (inWindow != s_inWindow) {
        s_inWindow = inWindow;
        if (!inWindow) {
            logCounts();
        }
        s_lastCounts = std::chrono::steady_clock::now();
        s_seen.clear();
        RT_LOGF("audio-trace", "race-end sound trace %s%c", inWindow ? "starts" : "ends (repeat counts above)", 10);
    }
    if (!inWindow) {
        return;
    }
    // Counts so far every 10 s too (a test may end the process before the window closes).
    if (std::chrono::steady_clock::now() - s_lastCounts > std::chrono::seconds(10)) {
        s_lastCounts = std::chrono::steady_clock::now();
        RT_LOGF("audio-trace", "counts so far:%c", 10);
        logCounts();
        LogSoundPlayers(archivePlayer);
    }
    // Callers: the return address, then the saved LRs up the guest stack's back chain.
    uint32_t callers[3] = {entryLr, 0, 0};
    uint32_t frame = IsGuestPointer(entrySp) ? Memory::Read32(entrySp) : 0;
    for (int i = 1; i < 3 && IsGuestPointer(frame); ++i) {
        callers[i] = Memory::Read32(frame + 4);
        frame = Memory::Read32(frame);
    }
    const std::string line = "sound " + std::to_string(soundId) + (result == 0 ? " started" : " failed r" + std::to_string(result)) +
                             " <- " + GuestCodeName(callers[0]) + " <- " + GuestCodeName(callers[1]) + " <- " +
                             GuestCodeName(callers[2]);
    if (++s_seen[line] == 1 && s_seen.size() <= 400) {
        RT_LOGF("audio-trace", "%s%c", line.c_str(), 10);
    }
}

// The kart sounds' SoundPlayer (index 3 of the archive player's, +52) lets 5 play at once: one kart
// per player of a 4-player race and one more, the same rule as the kart row of the sound budget
// (audio_3d.part.h). On 8 screens that budget keeps 9 karts audible, so they fought over the 5 places:
// after a finish the held kart sounds (ids 303, 304) failed to start ~35,000 times and restarted
// ~7,000 times in a 3-minute headless race, against ~45 restarts in a 4-player one, and other sounds
// lost places too (audio-trace, Dec 5, 2026). While an 8-screen race runs the player gets the same
// +4, and its own count comes back when the race is over.
constexpr uint32_t kKartSoundPlayer = 3;
constexpr uint32_t kKartSoundsFor4 = 5; // the game's count, checked before changing it
constexpr uint32_t kKartSoundsExtra = 4;
uint32_t g_kartSoundsPlayer = 0; // the SoundPlayer whose count is raised, 0 when it isn't

void UpdateKartSoundPlayer(uint32_t archivePlayer) {
    const bool want = g_state.active && g_state.screens > kNativeLocals;
    if (want == (g_kartSoundsPlayer != 0)) {
        return;
    }
    if (!want) {
        Memory::Write32(g_kartSoundsPlayer + 36, kKartSoundsFor4);
        g_kartSoundsPlayer = 0;
        return;
    }
    const uint32_t players = IsGuestPointer(archivePlayer) ? Memory::Read32(archivePlayer + 52) : 0;
    if (!IsGuestPointer(players)) {
        return;
    }
    const uint32_t player = players + kKartSoundPlayer * 92;
    static bool s_logged = false;
    if (Memory::Read32(player + 36) != kKartSoundsFor4) {
        if (!s_logged) {
            s_logged = true;
            RT_LOGF("eight-view", "audio: kart sound player count is %u, not %u; left as it is%c", Memory::Read32(player + 36), kKartSoundsFor4, 10);
        }
        return;
    }
    Memory::Write32(player + 36, kKartSoundsFor4 + kKartSoundsExtra); // its cap (+40) is unlimited
    g_kartSoundsPlayer = player;
    if (!s_logged) {
        s_logged = true;
        RT_LOGF("eight-view", "audio: kart sound player plays %u at once on 8 screens (game: %u)%c", kKartSoundsFor4 + kKartSoundsExtra, kKartSoundsFor4, 10);
    }
}
}
extern "C" void SoundArchivePlayer_SetupSoundImpl_800a1820(CpuContext* ctx) {
    static const bool s_on = EnvSwitches::Get("MKW_AUDIO_STATS") != nullptr;
    const uint32_t soundId = ctx->gpr[5];
    const uint32_t archivePlayer = ctx->gpr[3];
    UpdateKartSoundPlayer(archivePlayer);
    music_log::SetArchivePlayer(archivePlayer);
    const uint32_t entryLr = static_cast<uint32_t>(ctx->lr);
    const uint32_t entrySp = ctx->gpr[1];
    if (rollback_sound::Answer(ctx)) {
        return;
    }
    const uint32_t handle = ctx->gpr[4], actor = ctx->gpr[7];
    MKW_GUEST_NEXT(800A1820)(ctx);
    rollback_sound::Started(handle, soundId, actor, ctx->gpr[3]);
    // MKW_TEST_SOUNDLOG: every sound started (the menus' sounds, voices and music; for comparing our front end's
    // sounds with the game's pages), the first 3000.
    static const bool s_soundLog = EnvSwitches::Get("MKW_TEST_SOUNDLOG") != nullptr;
    static uint32_t s_soundLogged = 0;
    if (s_soundLog && s_soundLogged < 3000) {
        ++s_soundLogged;
        RT_LOGF("eight-view", "test: sound start %u (%s)%c", soundId, ctx->gpr[3] == 0 ? "started" : "not started", 10);
    }
    if (AudioTraceRaceEnd()) {
        TraceRaceEndSound(archivePlayer, entryLr, entrySp, soundId, ctx->gpr[3]);
        return;
    }
    if (!s_on) {
        return;
    }
    const uint32_t result = ctx->gpr[3];
    if (result == 0) {
        ++g_soundStats.started;
    } else {
        ++g_soundStats.failedByResult[result];
        ++g_soundStats.failedById[soundId];
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - g_soundStats.last >= std::chrono::seconds(10)) {
        uint32_t failed = 0;
        std::string reasons;
        for (const auto& [r, n] : g_soundStats.failedByResult) {
            failed += n;
            reasons += " r" + std::to_string(r) + "=" + std::to_string(n);
        }
        std::vector<std::pair<uint32_t, uint32_t>> ids(g_soundStats.failedById.begin(), g_soundStats.failedById.end());
        std::sort(ids.begin(), ids.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        std::string top;
        for (size_t i = 0; i < ids.size() && i < kMaxLocals; ++i) {
            top += " " + std::to_string(ids[i].first) + "x" + std::to_string(ids[i].second);
        }
        RT_LOGF("audio-stats", "%s: %u started, %u failed (%s ) top failed ids:%s%c", g_state.active ? "8-view" : "normal",
                g_soundStats.started, failed, reasons.c_str(), top.c_str(), 10);
        g_soundStats = {};
        g_soundStats.last = now;
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x800A1820, SoundArchivePlayer_SetupSoundImpl_800a1820, "SoundArchivePlayer_SetupSoundImpl_800a1820");

