// Part of eight_view_mode.cpp: the cup twist's coins on the race HUD (doc 114 section 7; cup_twist.h).
// Included once from name_balloons.part.h's end, so it is compiled in eight_view_mode.cpp (after hud.part.h and
// hud_layout.part.h, whose helpers it uses). Not a standalone header.
//
// Nothing here runs with the twist Off (or in battle): the HUD is then the game's, as before.
//   - Own count: the game's own Coin Runners count (CtrlRaceBattlePoint, "CtrlRacePoint") and its "+1" pop
//     (CtrlRaceBattleAddPoint, "BattleAddPoint"), built on the VS HUD pages by bit 0x80 of the pages'
//     GetEnabledCtrlRaceBases, as the battle page builds them (doc 24). Both read the count from RaceinfoPlayer +0x22
//     (the battle score, unused in VS): while they update or start, every racer's +0x22 holds its coins, and the old
//     values are put back right after (the race itself never reads them in between). The bit also builds the team
//     score bar (CtrlRaceBattleTotalPoint): hidden.
//   - Placed opposite the place (user, Dec 23): flush in the cell's bottom corner on the other side, level with the
//     lap (no minimap while a twist is on), moved up past a lap or item window in that corner; the coin stack above the
//     number, the "+1" pop-up above the stack.
//   - Coins over other karts: the name balloon's text reads "name <coin>N" (the player's tag or the character's name,
//     the game font's Coin Runners coin U+F068, the count), set again when the count changes.
#include "../cup_twist.h"

#include <limits>
#include <set>
#include <tuple>

namespace {
constexpr uint32_t kRaceBasePointControls = 0x80;  // GetEnabledCtrlRaceBases: the point count and its +N pop
constexpr uint32_t kRaceinfoBattleScore = 0x22;    // RaceinfoPlayer: u16, read by the point controls

bool TwistProbe() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_PROBE");
        return v != nullptr && v[0] == '1';
    }();
    return on;
}
// Logs `what` for a control once (MKW_CUP_TWIST_PROBE=1).
bool ProbeOnce(uint32_t ctrl, uint32_t what) {
    static std::vector<std::pair<uint32_t, uint32_t>> s_seen;
    if (!TwistProbe()) return false;
    for (const auto& e : s_seen) {
        if (e.first == ctrl && e.second == what) return false;
    }
    s_seen.emplace_back(ctrl, what);
    return true;
}

bool TwistShown() {
    if (cup_twist::CurrentTwist() == cup_twist::Twist::Off) return false;
    const uint32_t scenario = RaceScenario();
    return scenario != 0 && mkw::RaceScenario(scenario).Settings().GameMode().Get() == mkw::Settings::kGameModeVs;
}

// Runs fn with every racer's battle score showing its coins.
// Test switch MKW_TEST_TWIST_COINS=0,1,3,5 (pictures): the counts show these values instead, racer r the (r mod n)th.
// Display only (the race never reads the field in VS).
const std::vector<uint32_t>& TestTwistCoins() {
    static const std::vector<uint32_t> list = [] {
        std::vector<uint32_t> v;
        const char* e = EnvSwitches::Get("MKW_TEST_TWIST_COINS");
        for (const char* q = e; q != nullptr && *q != 0;) {
            v.push_back(static_cast<uint32_t>(std::strtoul(q, nullptr, 10)));
            q = std::strchr(q, ',');
            if (q != nullptr) ++q;
        }
        return v;
    }();
    return list;
}
template <typename Fn>
void WithCoinsAsScores(Fn&& fn) {
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    if (!TwistShown() || !info.Valid() || info.PlayersArray() == 0) {
        fn();
        return;
    }
    // Raceinfo's list has one entry per racer of the race (race scenario +0x4, u8): past them it is the next heap block, and
    // with CPUs off this wrote through what lay there (2 racers: into the course's ambient sound, a crash mid-race).
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const uint32_t racers = racedata.Valid() ? std::min<uint32_t>(Memory::Read8(racedata.Race().Address() + 4), kPlayerCount) : 0u;
    std::array<uint16_t, kPlayerCount> saved{};
    for (uint32_t r = 0; r < racers; ++r) {
        const mkw::RaceinfoPlayer p = info.Player(r);
        if (!p.Valid()) continue;
        saved[r] = Memory::Read16(p.Address() + kRaceinfoBattleScore);
        const std::vector<uint32_t>& test = TestTwistCoins();
        uint32_t coins = test.empty() ? cup_twist::CoinsThisRace(r) : test[r % test.size()];
        if (!test.empty() && HudPopUpShownForTest()) { // (pictures of the pop-up: each count one up, then back, every 90 frames)
            coins += (info.FrameCounter().Get() / 90) % 2;
        }
        Memory::Write16(p.Address() + kRaceinfoBattleScore, static_cast<uint16_t>(coins));
    }
    fn();
    for (uint32_t r = 0; r < racers; ++r) {
        const mkw::RaceinfoPlayer p = info.Player(r);
        if (p.Valid()) Memory::Write16(p.Address() + kRaceinfoBattleScore, saved[r]);
    }
}

// Each balloon control: the racer it names and the count it shows (-1 none yet).
struct BalloonCoins {
    uint32_t ctrl = 0;
    uint32_t racer = 0;
    int32_t shown = -1;
};
std::vector<BalloonCoins> g_balloonCoins;

} // namespace

uint32_t EightViewTwistHudMessage(const char* text, uint32_t styleMessage); // cup_twist_texts.part.h
uint32_t EightViewTwistNameMessage(uint32_t racer, int32_t player, uint32_t character, uint32_t coins,
                                   uint32_t styleMessage); // cup_twist_texts.part.h

// CtrlRaceNameBalloon::UpdateInfo gave a balloon its racer (and the game its name): set again on the next update.
void CupTwistBalloonNamed(uint32_t balloon, uint32_t racer) {
    if (!TwistShown()) return;
    for (BalloonCoins& b : g_balloonCoins) {
        if (b.ctrl == balloon) {
            b.racer = racer;
            b.shown = -1;
            return;
        }
    }
    g_balloonCoins.push_back({balloon, racer, -1});
}

namespace {
// A pane anywhere under `pane` by name.
uint32_t FindPaneDeep(uint32_t pane, const char* name, int depth = 0) {
    if (!IsGuestPointer(pane) || depth > 6) return 0;
    if (const uint32_t direct = FindChildPane(pane, name); direct != 0) return direct;
    const uint32_t count = Pane(pane).ChildCount().Get();
    const uint32_t head = Pane(pane).ChildListHead();
    uint32_t node = Memory::Read32(head);
    for (uint32_t i = 0; i < count && i < 64 && node != head && IsGuestPointer(node); ++i) {
        if (const uint32_t found = FindPaneDeep(node - Pane::kLinkOffset, name, depth + 1); found != 0) return found;
        node = Memory::Read32(node);
    }
    return 0;
}
// The game font that has the coin character U+F068 (tt_kart_extension_font, the balloons' "chara_name").
uint32_t g_twistCoinFont = 0;
uint32_t g_twistTagProcessor = 0; // the balloons' tag processor: it reaches U+F068 in the extension font
constexpr uint32_t kTextBoxTagProcessor = 0xF8;
constexpr uint32_t kTextBoxBuffer = 0xD8;   // TextBox: wchar_t*
constexpr uint32_t kTextBoxColorTop = 0xDC; // RGBA
constexpr uint32_t kTextBoxColorBottom = 0xE0;
constexpr uint32_t kTextBoxFont = 0xE4;     // const ut::Font*
constexpr uint32_t kTextBoxFontH = 0xEC;    // font size: height
constexpr uint32_t kTextBoxLength = 0xFE;   // u16
} // namespace

#include "cup_twist_coins.part.h" // the coin stack: Coin Runners' own coins
#include "cup_twist_digits.part.h" // the count's digits and its "+1" / "-1", in the lap counter's finish
#include "small_hud.part.h" // the race HUD: the place, lap, count, item frame and one-player timer

// Each frame (CtrlRaceNameBalloon::UpdatePosition): the balloon's name text becomes "name <coin>N" (the player's tag,
// else the character's name; ShowNameTag's player rule), set again when the count changes.
void CupTwistBalloonCoins(CpuContext* ctx, uint32_t balloon) {
    if (!TwistShown()) return;
    if (g_twistCoinFont == 0) {
        const uint32_t text = FindPaneDeep(UIControl(balloon).RootPanePointer().Get(), "chara_name");
        if (text != 0 && IsGuestPointer(Memory::Read32(text + kTextBoxFont))) {
            g_twistCoinFont = Memory::Read32(text + kTextBoxFont);
            g_twistTagProcessor = Memory::Read32(text + kTextBoxTagProcessor);
        }
    }
    BalloonCoins* b = nullptr;
    for (BalloonCoins& e : g_balloonCoins) {
        if (e.ctrl == balloon) b = &e;
    }
    const uint32_t scenario = RaceScenario();
    if (b == nullptr || scenario == 0 || b->racer >= kPlayerCount) return;
    const int32_t coins = static_cast<int32_t>(cup_twist::CoinsThisRace(b->racer));
    if (coins == b->shown) return;
    int32_t player = -1;
    if (const EightViewScreenInfo* e = RaceTableForResults().OfRacer(b->racer); e != nullptr) {
        const bool person = e->kind == EightViewScreenKind::kNativePlayer || e->kind == EightViewScreenKind::kPadPlayer;
        player = person ? e->playerNumber - 1 : -1;
    } else if (const mkw::ScenarioPlayer p = mkw::RaceScenario(scenario).Player(b->racer);
               p.PlayerType().Get() == mkw::ScenarioPlayer::kTypeLocal) {
        player = p.Screen().Get();
    }
    const uint32_t character = mkw::RaceScenario(scenario).Player(b->racer).CharacterId().Get();
    const uint32_t message = EightViewTwistNameMessage(b->racer, player, character, static_cast<uint32_t>(coins), 9501);
    if (message == 0) return;
    b->shown = coins;
    const CpuContext saved = *ctx;
    const char* name = "chara_name";
    const uint32_t at = (ctx->gpr[1] - 0x200u) & ~0xFu; // (scratch below the stack)
    uint32_t i = 0;
    do Memory::Write8(at + i, static_cast<uint8_t>(name[i])); while (name[i++] != 0);
    ctx->gpr[1] = at - 0x100u;
    ctx->gpr[3] = balloon;
    ctx->gpr[4] = at;
    ctx->gpr[5] = message;
    ctx->gpr[6] = 0;
    MKW_GUEST_FUNC(8063DCBC)(ctx); // LayoutUIControl::SetTextBoxMessage
    *ctx = saved;
}

// ---- Placement at 1-4 screens (the game's own HUD, not 8-view's) ----
// The game puts the count where battle has it: on the place. Each update it goes to the other side of the player's
// screen, at the bottom, clear of the lap, the item window and the minimap (moved up past them, or inward if up runs
// out of room); the pop-up just above it. Positions are set from the game's own each time, never from ours.
namespace {
uint32_t g_frameProbe = 0;
void DumpPanes(uint32_t pane, int depth) {
    if (!IsGuestPointer(pane) || depth > 6) return;
    const Pane p(pane);
    char name[17] = {};
    for (uint32_t i = 0; i < 16; ++i) name[i] = static_cast<char>(Memory::Read8(p.NameAddress() + i));
    RT_LOGF("cup-twist", "pane %*s%s kind %d vis %d a %u at %.1f %.1f s %.2f %.2f size %.1f x %.1f%c", depth * 2, "", name,
            static_cast<int>(KindOf(pane)), p.Flags().Get() & 1, p.Alpha().Get(), p.TransX().Get(), p.TransY().Get(), p.ScaleX().Get(),
            p.ScaleY().Get(), p.Width().Get(), p.Height().Get(), 10);
    const uint32_t count = p.ChildCount().Get();
    const uint32_t head = p.ChildListHead();
    uint32_t node = Memory::Read32(head);
    for (uint32_t i = 0; i < count && i < 32 && node != head && IsGuestPointer(node); ++i) {
        DumpPanes(node - Pane::kLinkOffset, depth + 1);
        node = Memory::Read32(node);
    }
}
struct Box14 {
    float x0, x1, y0, y1;
};
bool Overlap14(const Box14& a, const Box14& b, float gap) {
    return a.x0 < b.x1 + gap && b.x0 < a.x1 + gap && a.y0 < b.y1 + gap && b.y0 < a.y1 + gap;
}
// A control's box as it is drawn now; `rest`: as if its slide-in were done (its "race_null" null pane, parked
// 360 units up before the countdown, at 0).
InkBox Measure14(uint32_t pane, const std::string& name, bool rest) {
    InkBox b = MeasureControl(pane, name, false);
    const uint32_t slide = rest ? FindChildPane(pane, "race_null") : 0;
    if (slide != 0 && !b.Empty() && KindOf(slide) == PaneKind::Null) {
        const float dx = Pane(slide).TransX().Get(), dy = Pane(slide).TransY().Get();
        b.x0 -= dx;
        b.x1 -= dx;
        b.y0 -= dy;
        b.y1 -= dy;
    }
    return b;
}
// The game sets the root pane's place again after the update, so a move goes in its "race_null" child: the root
// stays where the game has it, and the child is offset by the difference (in the root's units).
void MoveControl(uint32_t pane, float x, float y) {
    // (The pop-up has no "race_null": its one child, the text "set_p", which its animation only scales.)
    uint32_t inner = FindChildPane(pane, "race_null");
    if (inner == 0 && Pane(pane).ChildCount().Get() > 0) {
        const uint32_t node = Memory::Read32(Pane(pane).ChildListHead());
        inner = node != Pane(pane).ChildListHead() && IsGuestPointer(node) ? node - Pane::kLinkOffset : 0;
    }
    const Pane root(pane);
    if (inner == 0 || root.ScaleX().Get() == 0.0f || root.ScaleY().Get() == 0.0f) return;
    Pane(inner).TransX().Set((x - root.TransX().Get()) / root.ScaleX().Get());
    Pane(inner).TransY().Set((y - root.TransY().Get()) / root.ScaleY().Get());
}
Box14 InLayer(uint32_t pane, const InkBox& b, float x, float y) {
    const float sx = Pane(pane).ScaleX().Get(), sy = Pane(pane).ScaleY().Get();
    return {x + b.x0 * sx, x + b.x1 * sx, y + b.y0 * sy, y + b.y1 * sy};
}
} // namespace

namespace {
// The coin stack's room above the count (cup_twist_coins): kept for 5 coins.
// Kill switch MKW_CUP_TWIST_STACK=0: the count alone, no stack.
bool TwistStackOn() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_STACK");
        return v == nullptr || v[0] != '0';
    }();
    return on;
}
// The room kept above the count's text for the stack (layout units): up to the 5-coin stack's top (twist_coins, root
// units above the count's root; `countTop` the text's top there, `scale` the root's scale).
float TwistStackHeight(uint32_t /*owner*/, float countTop, float scale, float /*countH*/) {
    if (!TwistStackOn()) return 0.0f;
    return std::max(0.0f, twist_coins::FullTop() - countTop) * scale;
}
} // namespace

namespace {
// That screen's lap digit: CtrlRaceLap's race_null (the current lap's picture, tt_d_number_3d_0x).
uint32_t LapDigitOf(int32_t owner) {
    for (const auto* list : {&g_hud14Controls, &g_hudControls}) {
        for (const HudControl& c : *list) {
            if (c.owner != owner || c.name.rfind("CtrlRaceLap", 0) != 0) continue;
            const uint32_t null = FindPaneDeep(UIControl(c.ctrl).RootPanePointer().Get(), "race_null");
            if (null != 0 && KindOf(null) == PaneKind::Picture) return null;
        }
    }
    return 0;
}
uint32_t PlaceRootOf(int32_t owner) {
    for (const HudControl& c : g_hud14Controls) {
        if (c.owner == owner && c.name.rfind("CtrlRaceRankNum", 0) == 0) return UIControl(c.ctrl).RootPanePointer().Get();
    }
    for (const HudControl& c : g_hudControls) {
        if (c.owner == owner && c.name.rfind("CtrlRaceRankNum", 0) == 0) return UIControl(c.ctrl).RootPanePointer().Get();
    }
    return 0;
}
} // namespace

void PlaceTwistCoins14(uint32_t ctrl) {
    if (!TwistShown()) return;
    if ((g_hudPage != 0 && !SmallSplit()) || g_hud14Page == 0) {
        if (ProbeOnce(ctrl, 1)) RT_LOGF("cup-twist", "hud14: ctrl %08X not placed: hudPage %08X hud14Page %08X%c", ctrl, g_hudPage, g_hud14Page, 10);
        return;
    }
    const uint32_t scenario = RaceScenario();
    const uint32_t screens = SmallSplit()    ? g_state.nativeScreens // (without the course camera)
                             : scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get()
                                             : 0u;
    if (screens < 1 || screens > kNativeLocals) return;
    const HudControl* me = nullptr;
    for (const HudControl& c : g_hud14Controls) {
        if (c.ctrl == ctrl) me = &c;
    }
    if (me == nullptr || me->owner < 0 || static_cast<uint32_t>(me->owner) >= screens) {
        if (ProbeOnce(ctrl, 2)) RT_LOGF("cup-twist", "hud14: ctrl %08X not placed: %s owner %d screens %u (%zu controls)%c", ctrl,
                                        me != nullptr ? me->name.c_str() : "unknown", me != nullptr ? me->owner : -9, screens,
                                        g_hud14Controls.size(), 10);
        return;
    }
    const uint32_t owner = static_cast<uint32_t>(me->owner);
    // The HUD's canvas: 456 units high, as wide as the window's shape (the projection read during the update is another
    // pass's).
    const float halfH = 228.0f;
    // (2-4 players on two TVs: the window is one TV, laid out as the game's own screen for the players on it.)
    const bool split = SmallSplit();
    const float halfW = std::max(304.0f, halfH * SurfaceAspectNow());
    const Rect r = split ? Hud14Region(g_split.index[owner], SmallLayout(UnevenSide(owner)), halfW, halfH)
                         : Hud14Region(owner, screens, halfW, halfH);
    uint32_t countPane = 0, popPane = 0;
    InkBox countBox, popBox;
    bool placeLeft = true;
    Box14 place{}, lap{};
    uint32_t placeRoot = 0;
    bool havePlace = false, haveLap = false;
    std::vector<Box14> avoid;
    for (const HudControl& c : g_hud14Controls) {
        const uint32_t pane = UIControl(c.ctrl).RootPanePointer().Get();
        if (!IsGuestPointer(pane)) continue;
        const bool mine = c.owner == static_cast<int32_t>(owner);
        if (mine && c.name.rfind("CtrlRacePoint", 0) == 0) {
            countPane = pane;
            countBox = Measure14(pane, c.name, true);
        } else if (mine && c.name.rfind("BattleAddPoint", 0) == 0) {
            popPane = pane;
            // Its text "set_p" is at scale 0 until it pops: its box from its size, centred on the root.
            const uint32_t text = FindChildPane(pane, "set_p");
            if (text != 0) {
                const float w = Pane(text).Width().Get(), h = Pane(text).Height().Get();
                popBox.x0 = -0.5f * w;
                popBox.x1 = 0.5f * w;
                popBox.y0 = -0.5f * h;
                popBox.y1 = 0.5f * h;
                popBox.panes = 1;
            }
        } else if (mine && (c.name.rfind("CtrlRaceRankNum", 0) == 0 || c.name.rfind("CtrlRaceLap", 0) == 0 ||
                            c.name.rfind("CtrlRaceItemWindow", 0) == 0)) {
            // (The place as if its slide-in were done; the lap and item window as drawn: once the race runs, their
            // race_null isn't at rest at 0 (the lap sat ~40 units higher than that at 2 players).)
            const mkw::Raceinfo info = mkw::Raceinfo::Get();
            const bool running = info.Valid() && info.RaceStage().Get() >= mkw::Raceinfo::kStageRace;
            const InkBox o = Measure14(pane, c.name, !running || c.name.rfind("CtrlRaceRankNum", 0) == 0);
            if (o.Empty()) continue;
            Box14 b = InLayer(pane, o, Pane(pane).TransX().Get(), Pane(pane).TransY().Get());
            static uint32_t s_obsLog = 0;
            if (TwistProbe() && running && c.name.rfind("CtrlRaceLap", 0) == 0 && owner == 1 && (s_obsLog++ % 600) == 300) {
                const uint32_t rn = FindChildPane(pane, "race_null");
                RT_LOGF("cup-twist", "hud14: owner %u lap x %.0f..%.0f y %.0f..%.0f (box %.0f..%.0f, root y %.0f, race_null y %.0f), count bottom at %.0f%c", owner,
                        b.x0, b.x1, b.y0, b.y1, o.y0, o.y1, Pane(pane).TransY().Get(), rn ? Pane(rn).TransY().Get() : -999.0f, r.top - r.h, 10);
            }
            if (ProbeOnce(ctrl, 100 + static_cast<uint32_t>(avoid.size()))) {
                RT_LOGF("cup-twist", "hud14: owner %u obstacle %s x %.0f..%.0f y %.0f..%.0f (root %.0f %.0f s %.2f %.2f, box %.0f..%.0f %.0f..%.0f)%c", owner,
                        c.name.c_str(), b.x0, b.x1, b.y0, b.y1, Pane(pane).TransX().Get(), Pane(pane).TransY().Get(), Pane(pane).ScaleX().Get(),
                        Pane(pane).ScaleY().Get(), o.x0, o.x1, o.y0, o.y1, 10);
            }
            if (c.name.rfind("CtrlRaceRankNum", 0) == 0) {
                placeRoot = pane;
                placeLeft = 0.5f * (b.x0 + b.x1) < r.x + 0.5f * r.w;
                place = b;
                havePlace = true;
            }
            if (c.name.rfind("CtrlRaceLap", 0) == 0) {
                lap = b;
                haveLap = true;
            }
            avoid.push_back(b);
        }
    }
    if (countPane == 0 || countBox.Empty()) return;
    // Both are one centred text box, much wider than what they show (one digit, and "+1"): their ink is about 40% and
    // 60% of its width.
    const auto narrow = [](InkBox& b, float share) {
        const float c = 0.5f * (b.x0 + b.x1), h = 0.5f * share * b.W();
        b.x0 = c - h;
        b.x1 = c + h;
    };
    narrow(countBox, 0.4f);
    if (!popBox.Empty()) narrow(popBox, 0.6f);
    const InkBox* count = &countBox;
    const float gap = 0.02f * r.h;
    const bool right = placeLeft; // the count goes on the other side
    // Flush in the bottom corner opposite the place (no minimap while a twist is on, user Dec 23): as far in from the
    // side and the bottom as the lower of the place and lap is from its own side and the bottom.
    const float fallback = std::max(6.0f, 0.066f * r.h);
    float sideGap = fallback, endGap = fallback;
    // Kept once the race runs with the place drawn: the place hides and pops (a hit, a place change, a blooper), and
    // measured from the lap alone the count jumped ~35 units in and ~25 up (3 players, Dec 23). Per screen, per layout.
    struct Gaps {
        uint32_t screens = 0;
        float region = 0.0f, side = 0.0f, end = 0.0f;
    };
    static std::array<Gaps, kNativeLocals> s_gaps{};
    Gaps& kept = s_gaps[owner];
    const mkw::Raceinfo raceInfo = mkw::Raceinfo::Get();
    const bool raceRuns = raceInfo.Valid() && raceInfo.RaceStage().Get() >= mkw::Raceinfo::kStageRace;
    if (kept.screens == screens && kept.region == r.w * 10000.0f + r.h && raceRuns) {
        sideGap = kept.side;
        endGap = kept.end;
    } else if (havePlace || haveLap) {
        const Box14& ref = havePlace && (!haveLap || place.y0 <= lap.y0) ? place : lap;
        sideGap = std::clamp(std::min(ref.x0 - r.x, r.x + r.w - ref.x1), 2.0f, 0.25f * r.w);
        endGap = std::clamp(ref.y0 - (r.top - r.h), 2.0f, 0.25f * r.h);
        if (raceRuns && havePlace) kept = {screens, r.w * 10000.0f + r.h, sideGap, endGap};
        else if (!raceRuns) kept.screens = 0; // (a new race measures again)
    }
    const float bottom = r.top - r.h + endGap;
    const float sx = Pane(countPane).ScaleX().Get(), sy = Pane(countPane).ScaleY().Get();
    const float popH = popPane != 0 && !popBox.Empty() ? popBox.H() * Pane(popPane).ScaleY().Get() : 0.0f;
    const float stackH = TwistStackHeight(owner, count->y1, sy, (count->y1 - count->y0) * sy); // room for the coin stack above the count
    const float edge = right ? r.x + r.w - sideGap : r.x + sideGap; // the count's outer side
    // The column: the count, the coin stack above it, the pop-up above the stack. `yy`: the column's bottom.
    const auto column = [&](float yy) {
        const float x = right ? edge - count->x1 * sx : edge - count->x0 * sx;
        const float cy = yy - count->y0 * sy;
        Box14 b{x + count->x0 * sx, x + count->x1 * sx, cy + count->y0 * sy, cy + count->y1 * sy};
        Box14 all = b;
        all.y1 += stackH;
        if (popH > 0.0f) all.y1 += gap + popH;
        return std::make_tuple(x, cy, b, all);
    };
    // Against the side edge always; up past the lap or item window when one is in that corner (2 players' bottom
    // screen: the lap), the count above it whatever room is left above.
    float y = bottom;
    auto [x, cy, b, all] = column(y);
    for (int n = 0; n < 4; ++n) {
        const Box14* hit = nullptr;
        for (const Box14& a : avoid) {
            if (Overlap14(all, a, gap)) hit = &a;
        }
        if (hit == nullptr || hit->y1 + gap <= y) break;
        // (Only while the number and a full stack stay in the cell, give or take a tenth of it: 2 players' bottom screen
        // has the lap in that corner and a 5-coin stack above the number just reaches its top.)
        const bool fits = hit->y1 + gap + (b.y1 - b.y0) + stackH <= r.top + 0.1f * r.h;
        if (ProbeOnce(ctrl, 20 + static_cast<uint32_t>(n))) {
            RT_LOGF("cup-twist", "hud14: owner %u climbs past x %.0f..%.0f y %.0f..%.0f (cell top %.0f)%s%c", owner, hit->x0, hit->x1, hit->y0,
                    hit->y1, r.top, fits ? "" : ": no room, stays", 10);
        }
        if (!fits) break;
        y = hit->y1 + gap;
        std::tie(x, cy, b, all) = column(y);
    }
    if (ProbeOnce(ctrl, 4)) RT_LOGF("cup-twist", "hud14: %s root was %.0f %.0f s %.2f, box %.0f..%.0f %.0f..%.0f%c", me->name.c_str(),
                                    Pane(UIControl(ctrl).RootPanePointer().Get()).TransX().Get(), Pane(UIControl(ctrl).RootPanePointer().Get()).TransY().Get(),
                                    sx, count->x0, count->x1, count->y0, count->y1, 10);
    if (ProbeOnce(ctrl, 3)) RT_LOGF("cup-twist", "hud14: %s owner %u screens %u cell x %.0f top %.0f %.0f x %.0f: %s side, at %.0f %.0f (%zu obstacles)%c",
                                    me->name.c_str(), owner, screens, r.x, r.top, r.w, r.h, right ? "right" : "left", x, cy, avoid.size(), 10);
    if (UIControl(ctrl).RootPanePointer().Get() == countPane) {
        MoveControl(countPane, x, cy);
    } else if (popPane != 0 && !popBox.Empty()) {
        const float px = Pane(popPane).ScaleX().Get(), py = Pane(popPane).ScaleY().Get();
        if (HudPopUpShownForTest()) { // (MKW_TEST_HUD_POPUP=1: shown all the time, for pictures)
            ForcePaneShown(popPane, 0);
            if (const uint32_t text = FindChildPane(popPane, "set_p"); text != 0) {
                Pane(text).ScaleX().Set(1.0f);
                Pane(text).ScaleY().Set(1.0f);
            }
        }
        MoveControl(popPane, right ? edge - popBox.x1 * px : edge - popBox.x0 * px, b.y1 + stackH + gap - popBox.y0 * py);
    }
    if (TwistProbe() && owner == 0 && (g_frameProbe++ % 900) == 450) {
        const uint32_t rn = FindChildPane(countPane, "race_null");
        RT_LOGF("cup-twist", "hud14: %s at %.0f %.0f, box %.0f..%.0f %.0f..%.0f, race_null %.0f %.0f, cell bottom %.0f (place left %d)%c", me->name.c_str(),
                x, cy, b.x0, b.x1, b.y0, b.y1, rn ? Pane(rn).TransX().Get() : -1.0f, rn ? Pane(rn).TransY().Get() : -1.0f, bottom, placeLeft ? 1 : 0, 10);
        if (g_frameProbe < 1000) DumpPanes(countPane, 0);
        if (g_frameProbe < 1000 && popPane != 0) DumpPanes(popPane, 0);
        for (const Box14& a : avoid) RT_LOGF("cup-twist", "hud14:   obstacle x %.0f..%.0f y %.0f..%.0f%c", a.x0, a.x1, a.y0, a.y1, 10);
    }
}

// CtrlRaceBattlePoint::OnUpdate's hook (coin_matrix.part.h) runs the game's update through this.
void CupTwistPointUpdate(uint32_t ctrl, const std::function<void()>& next) {
    WithCoinsAsScores(next);
    PlaceTwistCoins14(ctrl);
}

// ---- Placement in the compact grids (the HUD solver's cells, hud_layout.part.h) ----
bool TwistCoinsControl(const std::string& name) {
    return (name.rfind("CtrlRacePoint", 0) == 0 || name.rfind("BattleAddPoint", 0) == 0) && TwistShown();
}

namespace {
std::array<std::array<float, 2>, kMaxScreens> g_twistBaseScale{}; // per slot: the count's and the pop-up's 4-player scale
}

bool PlaceTwistCoins(uint32_t pane, const HudControl& c, uint32_t owner, const Rect& cell, float baseScale) {
    const bool pop = c.name.rfind("BattleAddPoint", 0) == 0;
    g_twistBaseScale[owner][pop ? 1 : 0] = baseScale;
    // This cell's count and pop-up controls, and the place, lap and item window as the solver puts them.
    const InkBox* countBox = nullptr;
    const InkBox* popBox = nullptr;
    std::array<const InkBox*, 3> box{};
    std::array<float, 3> base{};
    for (const HudControl& o : g_hudControls) {
        if (o.owner != static_cast<int32_t>(owner)) continue;
        const MeasuredControl* m = MeasuredOf(o.ctrl);
        if (m == nullptr || m->box.Empty()) continue;
        if (TwistCoinsControl(o.name)) {
            (o.name.rfind("BattleAddPoint", 0) == 0 ? popBox : countBox) = &m->box;
            continue;
        }
        const int e = ElemOf(o.name);
        if (e >= 0 && g_baseScale[owner][static_cast<size_t>(e)] > 0.0f) {
            const InkBox& b = e == static_cast<int>(HudElem::Lap) && HudGrid(owner).compact ? m->compact : m->box;
            if (!b.Empty()) {
                box[static_cast<size_t>(e)] = &b;
                base[static_cast<size_t>(e)] = g_baseScale[owner][static_cast<size_t>(e)];
            }
        }
    }
    if (countBox == nullptr || g_twistBaseScale[owner][0] <= 0.0f) return false;
    GatherObstacles();
    bool fits = false, stacked = false;
    const auto solved = SolveCell(owner, cell, box, base, &fits, &stacked, false);
    // What the count must stay clear of: the shared obstacles but the minimap (none while a twist is on, user Dec 23),
    // and this cell's place, lap and item window.
    const uint32_t mapBoxes = g_mapObstacle.valid ? (DualDisplay() && g_state.active ? 2u : 1u) : 0u;
    std::vector<LayerBox> avoid(g_obstacles.begin() + std::min(mapBoxes, g_obstacleCount), g_obstacles.begin() + g_obstacleCount);
    for (size_t i = 0; i < 3; ++i) {
        if (box[i] != nullptr) avoid.push_back(solved[i].ink);
    }
    const float margin = std::max(g_hudTune.marginMin, g_hudTune.marginShare * cell.h);
    const float gap = g_hudTune.gapShare * cell.h;
    const bool outerLeft = HudColumns(owner) == 3 || HudColumnSide(owner) < 0;
    const float left = cell.x, right = cell.x + cell.w, top = cell.top, bottom = cell.top - cell.h;
    // Flush in the bottom corner opposite the place: as far in from the side and the bottom as the lower of the place
    // and lap (level with the lap in the small grids).
    const LayerBox* ref = nullptr;
    for (const HudElem e : {HudElem::Place, HudElem::Lap}) {
        const size_t k = static_cast<size_t>(e);
        if (box[k] != nullptr && (ref == nullptr || solved[k].ink.y0 < ref->y0)) ref = &solved[k].ink;
    }
    const float sideGap = ref != nullptr ? std::clamp(std::min(ref->x0 - left, right - ref->x1), 2.0f, 0.25f * cell.w) : margin;
    const float endGap = ref != nullptr ? std::clamp(ref->y0 - bottom, 2.0f, 0.25f * cell.h) : margin;
    const float element = ElementScale(owner) * HudSizeFactor();
    const float countScale = g_twistBaseScale[owner][0] * element;
    const float popScale = (g_twistBaseScale[owner][1] > 0.0f ? g_twistBaseScale[owner][1] : g_twistBaseScale[owner][0]) * element;
    const float innerX = outerLeft ? right - sideGap : left + sideGap;
    const float popH = popBox != nullptr ? popBox->H() * popScale : 0.0f;
    const float stackH = TwistStackHeight(owner, countBox->y1, countScale, countBox->H() * countScale);
    // The column: the count, its coin stack above it, the pop-up above the stack.
    const auto column = [&](float y) {
        SolvedElem count = Pin(*countBox, countScale, !outerLeft, innerX, true, y);
        LayerBox all = count.ink;
        all.y1 += stackH;
        if (popH > 0.0f) all.y1 += gap + popH;
        return std::make_pair(count, all);
    };
    // Against the side edge always; up past what's in that corner.
    float y = bottom + endGap;
    auto [count, all] = column(y);
    for (int n = 0; n < 4; ++n) {
        const LayerBox* hit = nullptr;
        for (const LayerBox& a : avoid) {
            if (Overlaps(all, a, gap)) hit = &a;
        }
        if (hit == nullptr || hit->y1 + gap <= y) break;
        // (Only while the count and its stack stay in the cell.)
        if (hit->y1 + gap + (count.ink.y1 - count.ink.y0) + stackH > top) break;
        y = hit->y1 + gap;
        std::tie(count, all) = column(y);
    }
    (void)top;
    const float x = innerX;
    SolvedElem out = count;
    if (pop && popBox != nullptr) {
        out = Pin(*popBox, popScale, !outerLeft, x, true, count.ink.y1 + stackH + gap);
    }
    if (pop && HudPopUpShownForTest()) ForcePaneShown(pane, 0);
    Pane(pane).TransX().Set(out.x);
    Pane(pane).TransY().Set(out.y);
    Pane(pane).ScaleX().Set(out.scale);
    Pane(pane).ScaleY().Set(out.scale);
    return true;
}

// Pages::VSMultiHUD::GetEnabledCtrlRaceBases (USA 0x80602B4C): the point controls too when a twist is set.
extern "C" void VSMultiHUD_GetEnabledCtrlRaceBases_80633a00(CpuContext* ctx) {
    MKW_GUEST_NEXT(80633A00)(ctx);
    if (TwistShown()) ctx->gpr[3] |= kRaceBasePointControls;
}
REGISTER_NATIVE_WRAPPER_AS(0x80633A00, VSMultiHUD_GetEnabledCtrlRaceBases_80633a00, "VSMultiHUD_GetEnabledCtrlRaceBases_80633a00");

// Pages::VSHUD::GetEnabledCtrlRaceBases (USA 0x80602BDC): one player.
extern "C" void VSHUD_GetEnabledCtrlRaceBases_80633a90(CpuContext* ctx) {
    MKW_GUEST_NEXT(80633A90)(ctx);
    if (TwistShown()) ctx->gpr[3] |= kRaceBasePointControls;
}
REGISTER_NATIVE_WRAPPER_AS(0x80633A90, VSHUD_GetEnabledCtrlRaceBases_80633a90, "VSHUD_GetEnabledCtrlRaceBases_80633a90");

// CtrlRaceBattlePoint::Init (USA 0x807E37EC): the count it starts from.
extern "C" void CtrlRaceBattlePoint_Init_807ed098(CpuContext* ctx) {
    twist_coins::Forget(ctx->gpr[3]); // (a new control: its stack and digit panes are made again)
    twist_digits::Forget(ctx->gpr[3]);
    WithCoinsAsScores([&] { MKW_GUEST_NEXT(807ED098)(ctx); });
}
REGISTER_NATIVE_WRAPPER_AS(0x807ED098, CtrlRaceBattlePoint_Init_807ed098, "CtrlRaceBattlePoint_Init_807ed098");

// CtrlRaceBattleAddPoint::InitSelf (USA 0x807E3100): the count it compares with.
// The pop-up reads the count only in a battle mode (3, 9, 10; else a leftover register): a battle mode for the call.
template <typename Fn>
void AsBattleForPopUp(Fn&& fn) {
    const uint32_t scenario = RaceScenario();
    if (!TwistShown() || scenario == 0) {
        fn();
        return;
    }
    WithCoinsAsScores([&] { // (coins first: TwistShown asks for VS)
        const mkw::ScopedGuestWrite<uint32_t> mode(mkw::RaceScenario(scenario).Settings().GameMode(), mkw::Settings::kGameModeBattle);
        fn();
    });
}

extern "C" void CtrlRaceBattleAddPoint_InitSelf_807ec9ac(CpuContext* ctx) {
    AsBattleForPopUp([&] { MKW_GUEST_NEXT(807EC9AC)(ctx); });
}
REGISTER_NATIVE_WRAPPER_AS(0x807EC9AC, CtrlRaceBattleAddPoint_InitSelf_807ec9ac, "CtrlRaceBattleAddPoint_InitSelf_807ec9ac");

// CtrlRaceBattleAddPoint::OnUpdate (USA 0x807E31E0): the "+N" pop when the count changes.
extern "C" void CtrlRaceBattleAddPoint_OnUpdate_807eca8c(CpuContext* ctx) {
    const uint32_t ctrl = ctx->gpr[3];
    const uint32_t before = IsGuestPointer(ctrl) ? Memory::Read32(ctrl + 408) : 0;
    AsBattleForPopUp([&] { MKW_GUEST_NEXT(807ECA8C)(ctx); });
    const uint32_t after = IsGuestPointer(ctrl) ? Memory::Read32(ctrl + 408) : 0;
    if (TwistProbe() && before != after) RT_LOGF("cup-twist", "pop: ctrl %08X %u -> %u%c", ctrl, before, after, 10);
    PlaceTwistCoins14(ctrl);
}
REGISTER_NATIVE_WRAPPER_AS(0x807ECA8C, CtrlRaceBattleAddPoint_OnUpdate_807eca8c, "CtrlRaceBattleAddPoint_OnUpdate_807eca8c");

// CtrlRaceBattleTotalPoint::OnUpdate (USA 0x807E3AB8): the team score bar comes with bit 0x80; not in a VS twist.
extern "C" void CtrlRaceBattleTotalPoint_OnUpdate_807ed364(CpuContext* ctx) {
    const uint32_t ctrl = ctx->gpr[3];
    MKW_GUEST_NEXT(807ED364)(ctx);
    if (TwistShown() && IsGuestPointer(ctrl)) UIControl(ctrl).Hidden().Set(1);
}
REGISTER_NATIVE_WRAPPER_AS(0x807ED364, CtrlRaceBattleTotalPoint_OnUpdate_807ed364, "CtrlRaceBattleTotalPoint_OnUpdate_807ed364");

// ---- The coin stack over your own count (Coin Runners' look) ----
namespace {
constexpr uint32_t kPointShown = 408; // CtrlRaceBattlePoint: the value it shows (it sets its text when this changes)
} // namespace
// After a count control draws (LayoutUIControl::Draw's hook, wipe.part.h), it is drawn again once per coin with its text
// changed to the game font's coin (U+F068, the balloons' font), squashed into a tilted disc and stepped up, each with a
// darker copy just under it for its edge; then put back as it was. Nothing when the twist is Off or the count is 0.
namespace {
void ProbeColours(uint32_t ctrl) {
    if (!TwistProbe()) return;
    static std::set<std::string> s_done;
    std::string name;
    int32_t owner = -1;
    for (const HudControl& c : g_hud14Controls) if (c.ctrl == ctrl) name = c.name, owner = c.owner;
    for (const HudControl& c : g_hudControls) if (c.ctrl == ctrl) name = c.name, owner = c.owner;
    if (name.empty() || owner < 0) return;
    const bool want = name.rfind("CtrlRaceRankNum", 0) == 0 || name.rfind("CtrlRaceLap", 0) == 0 ||
                      name.rfind("CtrlRacePoint", 0) == 0 || name.rfind("BattleAddPoint", 0) == 0;
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    if (!want || !info.Valid() || info.RaceStage().Get() < mkw::Raceinfo::kStageRace) return;
    if (!s_done.insert(name + "/" + std::to_string(owner)).second) return;
    const auto walk = [&](auto&& self, uint32_t pane, int depth) -> void {
        if (!IsGuestPointer(pane) || depth > 6) return;
        const Pane p(pane);
        char n[17] = {};
        for (uint32_t i = 0; i < 16; ++i) n[i] = static_cast<char>(Memory::Read8(p.NameAddress() + i));
        const uint32_t mat = Memory::Read32(pane + 0x28);
        if (KindOf(pane) == PaneKind::Text || KindOf(pane) == PaneKind::Picture) {
            std::string tev;
            if (IsGuestPointer(mat)) {
                char t[160];
                std::snprintf(t, sizeof(t), " tev %d,%d,%d,%d / %d,%d,%d,%d / %d,%d,%d,%d k %08X %08X", (int16_t)Memory::Read16(mat + 0x10),
                              (int16_t)Memory::Read16(mat + 0x12), (int16_t)Memory::Read16(mat + 0x14), (int16_t)Memory::Read16(mat + 0x16),
                              (int16_t)Memory::Read16(mat + 0x18), (int16_t)Memory::Read16(mat + 0x1A), (int16_t)Memory::Read16(mat + 0x1C),
                              (int16_t)Memory::Read16(mat + 0x1E), (int16_t)Memory::Read16(mat + 0x20), (int16_t)Memory::Read16(mat + 0x22),
                              (int16_t)Memory::Read16(mat + 0x24), (int16_t)Memory::Read16(mat + 0x26), Memory::Read32(mat + 0x28),
                              Memory::Read32(mat + 0x2C));
                tev = t;
            }
            const bool text = KindOf(pane) == PaneKind::Text;
            const uint32_t v = text ? 0xDC : 0xD8;
            RT_LOGF("cup-twist", "colours %s/%d: %*s%s kind %d vis %d font %08X vtx %08X %08X %08X %08X mat %08X tex %u%s%c", name.c_str(), owner,
                    depth * 2, "", n, static_cast<int>(KindOf(pane)), p.Flags().Get() & 1, text ? Memory::Read32(pane + 0xE4) : 0,
                    Memory::Read32(pane + v), Memory::Read32(pane + v + 4), text ? 0u : Memory::Read32(pane + v + 8), text ? 0u : Memory::Read32(pane + v + 12),
                    mat, IsGuestPointer(mat) ? Memory::Read32(mat + 0x3C) : 0u, tev.c_str(), 10);
            RT_LOGF("cup-twist", "  alpha %u (global %u) at %.2f %.2f s %.3f %.3f size %.1f x %.1f%c", p.Alpha().Get(), Memory::Read8(pane + 0xB9),
                    p.TransX().Get(), p.TransY().Get(), p.ScaleX().Get(), p.ScaleY().Get(), p.Width().Get(), p.Height().Get(), 10);
        }
        const uint32_t count = p.ChildCount().Get();
        const uint32_t head = p.ChildListHead();
        uint32_t node = Memory::Read32(head);
        for (uint32_t i = 0; i < count && i < 32 && node != head && IsGuestPointer(node); ++i) {
            self(self, node - Pane::kLinkOffset, depth + 1);
            node = Memory::Read32(node);
        }
    };
    walk(walk, UIControl(ctrl).RootPanePointer().Get(), 0);
}
} // namespace
namespace {
std::array<int32_t, kMaxScreens> g_twistLastShown = [] {
    std::array<int32_t, kMaxScreens> a{};
    a.fill(-1);
    return a;
}();
std::array<std::array<char, 8>, kMaxScreens> g_twistPopText{}; // per screen: "+1" or "-1", from the count's last change

// The count's own font and tag processor, as the game sets them (the pop's "+1" / "-1" text is set in them: drawn
// clear, it keeps the pop's box and the game's animation; the digits are twist_digits').
uint32_t g_twistDigitFont = 0, g_twistDigitTags = 0;
// Sets `pane` of `ctrl` to `text` in the balloons' style (style message 9501, their tag processor and font), unless it
// shows it already.
void SetTwistText(CpuContext* ctx, uint32_t ctrl, uint32_t pane, const char* paneName, const char* text, uint32_t style = 9501) {
    const uint32_t buffer = Memory::Read32(pane + kTextBoxBuffer);
    const uint16_t length = Memory::Read16(pane + kTextBoxLength);
    bool same = IsGuestPointer(buffer) && length == std::strlen(text) && Memory::Read32(pane + kTextBoxFont) == g_twistDigitFont;
    for (uint32_t i = 0; same && i < length; ++i) same = Memory::Read16(buffer + 2 * i) == static_cast<uint8_t>(text[i]);
    if (same) return;
    const uint32_t message = EightViewTwistHudMessage(text, style);
    if (message == 0) return;
    const CpuContext saved = *ctx;
    const uint32_t name = (ctx->gpr[1] - 0x200u) & ~0xFu; // (scratch below the stack)
    uint32_t i = 0;
    do Memory::Write8(name + i, static_cast<uint8_t>(paneName[i])); while (paneName[i++] != 0);
    ctx->gpr[1] = name - 0x100u;
    ctx->gpr[3] = ctrl;
    ctx->gpr[4] = name;
    ctx->gpr[5] = message;
    ctx->gpr[6] = 0;
    MKW_GUEST_FUNC(8063DCBC)(ctx); // LayoutUIControl::SetTextBoxMessage
    *ctx = saved;
    Memory::Write32(pane + kTextBoxTagProcessor, g_twistDigitTags);
    Memory::Write32(pane + kTextBoxFont, g_twistDigitFont);
}
} // namespace
void NameTagBeforeDraw(CpuContext* ctx, uint32_t ctrl); // name_tags.part.h
// Before a control draws (results_music.part.h's ResultsScoreBeforeDraw, from wipe.part.h's draw hook): the cup twist's
// count and pop-up shown in the lap counter's finish (twist_digits), their own text kept but drawn clear; the coin
// stack over the count.
void CupTwistBeforeControlDraw(CpuContext* ctx, uint32_t ctrl) {
    NameTagBeforeDraw(ctx, ctrl);     // (name_tags.part.h)
    small_hud::BeforeDraw(ctx, ctrl); // (the new race HUD: the place, lap, item frame and timer)
    if (!TwistShown()) return;
    int32_t owner = -1;
    bool pop = false;
    for (const auto* list : {&g_hud14Controls, &g_hudControls}) {
        for (const HudControl& c : *list) {
            if (c.ctrl != ctrl) continue;
            if (c.name.rfind("CtrlRacePoint", 0) == 0) owner = c.owner;
            if (c.name.rfind("BattleAddPoint", 0) == 0) owner = c.owner, pop = true;
        }
    }
    if (owner < 0 || owner >= static_cast<int32_t>(kMaxScreens)) return;
    const uint32_t root = UIControl(ctrl).RootPanePointer().Get();
    const char* paneName = pop ? "set_p" : "mario_text_red";
    const uint32_t pane = FindPaneDeep(root, paneName);
    if (pane == 0) return;
    const size_t o = static_cast<size_t>(owner);
    char text[8];
    if (pop) {
        if (g_twistPopText[o][0] == 0) std::snprintf(g_twistPopText[o].data(), g_twistPopText[o].size(), "+1");
        std::snprintf(text, sizeof(text), "%s", g_twistPopText[o].data());
    } else {
        const int32_t shown = static_cast<int32_t>(Memory::Read32(ctrl + kPointShown));
        if (g_twistLastShown[o] >= 0 && shown != g_twistLastShown[o]) {
            std::snprintf(g_twistPopText[o].data(), g_twistPopText[o].size(), "%+d", shown - g_twistLastShown[o]);
        }
        g_twistLastShown[o] = shown;
        std::snprintf(text, sizeof(text), "%d", shown);
    }
    if (TwistProbe()) {
        static std::set<uint32_t> s_fonts;
        const uint32_t font = Memory::Read32(pane + kTextBoxFont);
        if (IsGuestPointer(font) && font != g_twistCoinFont && s_fonts.insert(font).second) {
            const uint32_t finf = Memory::Read32(font + 0x14);
            const uint32_t tglp = IsGuestPointer(finf) ? Memory::Read32(finf + 8) : 0;
            if (IsGuestPointer(tglp)) {
                RT_LOGF("cup-twist", "font %s %08X vt %08X res %08X finf %08X tglp %08X: cell %ux%u sheetSize %u num %u fmt %u row %u line %u %ux%u image %08X; map %08X%c",
                        paneName, font, Memory::Read32(font), Memory::Read32(font + 0x10), finf, tglp, Memory::Read8(tglp), Memory::Read8(tglp + 1),
                        Memory::Read32(tglp + 4), Memory::Read16(tglp + 8), Memory::Read16(tglp + 0xA), Memory::Read16(tglp + 0xC),
                        Memory::Read16(tglp + 0xE), Memory::Read16(tglp + 0x10), Memory::Read16(tglp + 0x12), Memory::Read32(tglp + 0x14),
                        Memory::Read32(finf + 0x10), 10);
                for (uint32_t k = 0; k < 0x20; k += 4) RT_LOGF("cup-twist", "  font+%02X %08X%c", k, Memory::Read32(font + k), 10);
            }
            const uint32_t buffer = Memory::Read32(pane + kTextBoxBuffer);
            const uint16_t length = Memory::Read16(pane + kTextBoxLength);
            std::string t;
            for (uint32_t i = 0; IsGuestPointer(buffer) && i < length && i < 16; ++i) {
                char h[8];
                std::snprintf(h, sizeof(h), "%04X ", Memory::Read16(buffer + 2 * i));
                t += h;
            }
            RT_LOGF("cup-twist", "  text %s: %s%c", paneName, t.c_str(), 10);
        }
    }
    if (const uint32_t font = Memory::Read32(pane + kTextBoxFont);
        g_twistDigitFont == 0 && !pop && IsGuestPointer(font) && font != g_twistCoinFont) {
        g_twistDigitFont = font;
        g_twistDigitTags = Memory::Read32(pane + kTextBoxTagProcessor);
    }
    // The pop-up: "+1" or "-1" in the style of the game's own pop-up message (1902, Coin Runners' "+N" in its red digits:
    // the game shows gains only).
    constexpr uint32_t kPopStyle = 1902;
    if (pop && g_twistDigitFont != 0) SetTwistText(ctx, ctrl, pane, paneName, text, kPopStyle);

    const uint32_t shown = static_cast<uint32_t>(std::max<int32_t>(0, g_twistLastShown[o]));
    // Both centred across on the coins' column (the pop's text box is far wider than its "+1": its centre isn't the
    // text's), the pop on the count's last one.
    static std::array<float, kMaxScreens> s_column = [] {
        std::array<float, kMaxScreens> a{};
        a.fill(std::numeric_limits<float>::quiet_NaN());
        return a;
    }();
    float centreX = pop ? s_column[o] : std::numeric_limits<float>::quiet_NaN();
    if (!pop) {
        twist_coins::Show(ctx, ctrl, root, PlaceRootOf(owner), shown);
        // Under the coins: the stack's centre (twist_coins::kPointX across the count's race_null), at any count.
        if (const uint32_t null = FindChildPane(root, "race_null"); null != 0) {
            const twist_digits::Mtx2 m = twist_digits::Glb(null);
            centreX = m.a * twist_coins::kPointX + m.tx;
            s_column[o] = centreX;
        }
    }
    const uint32_t tile = pop ? (g_twistPopText[o][0] == '-' ? twist_digits::kMinusOne : twist_digits::kPlusOne) : std::min(shown, 5u);
    // On the compact grids (8 screens and up: the lap shrunk to "1/3") the lap digit is too small to read the count by:
    // 1.5 times it there, about the height the count had in Coin Runners' text (conductor, Dec 24).
    constexpr float kCompactDigits = 1.5f;
    const float digitScale = HudGrid(owner).compact ? kCompactDigits : 1.0f;
    if (small_hud::ShowCount(ctx, ctrl, pane, tile, o, pop)) return;
    if (!twist_digits::Show(ctx, ctrl, pane, LapDigitOf(owner), tile, centreX, o, pop, digitScale)) {
        // (Without the digits: the text as the game draws it.)
        Memory::Write32(pane + kTextBoxColorTop, Memory::Read32(pane + kTextBoxColorTop) | 0xFFu);
        Memory::Write32(pane + kTextBoxColorBottom, Memory::Read32(pane + kTextBoxColorBottom) | 0xFFu);
    }
    if (TwistProbe()) {
        static uint32_t s_digitLog = 0;
        if (s_digitLog++ < 40) {
            RT_LOGF("cup-twist", "digits %s owner %d: tile %u pane %08X lap %08X%c", pop ? "pop" : "count", owner, tile, twist_digits::g_panes[ctrl], LapDigitOf(owner), 10);
        }
    }
}

void CupTwistAfterControlDraw(CpuContext* ctx, uint32_t ctrl, const ev::SavedRegs& /*before*/) {
    small_hud::AfterDraw(ctx, ctrl);
    if (TwistShown()) ProbeColours(ctrl);
}
