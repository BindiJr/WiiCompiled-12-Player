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
//   - Placed opposite the place and lap (user, Dec 23): in the cell's bottom inner corner, moved up past the minimap
//     or anything else in the way, never back beside the place; the "+1" pop-up just above the count.
//   - Coins over other karts: the name balloon's text reads "name <coin>N" (the player's tag or the character's name,
//     the game font's Coin Runners coin U+F068, the count), set again when the count changes.
#include "../cup_twist.h"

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
template <typename Fn>
void WithCoinsAsScores(Fn&& fn) {
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    if (!TwistShown() || !info.Valid() || info.PlayersArray() == 0) {
        fn();
        return;
    }
    std::array<uint16_t, kPlayerCount> saved{};
    for (uint32_t r = 0; r < kPlayerCount; ++r) {
        const mkw::RaceinfoPlayer p = info.Player(r);
        if (!p.Valid()) continue;
        saved[r] = Memory::Read16(p.Address() + kRaceinfoBattleScore);
        Memory::Write16(p.Address() + kRaceinfoBattleScore, static_cast<uint16_t>(cup_twist::CoinsThisRace(r)));
    }
    fn();
    for (uint32_t r = 0; r < kPlayerCount; ++r) {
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

uint32_t EightViewTwistCoinMessage(uint32_t styleMessage); // cup_twist_texts.part.h: the coin alone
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
// The coin stack's height over a count `countH` high (cup_twist_stack): room kept above the count for 5 coins.
// The stack's shape, in digit heights (the count's own text, measured from Coin Runners' stacks in coin-3600.png): each coin
// an ellipse kCoinW wide and kCoinE high, the next kCoinStep higher, the first kCoinGap above the digit; a darker copy
// kCoinThick lower gives each its edge.
constexpr float kCoinW = 1.15f, kCoinE = 0.36f, kCoinStep = 0.2f, kCoinGap = 0.08f, kCoinThick = 0.07f;
constexpr uint32_t kCoinStackMax = 5;
// Kill switch MKW_CUP_TWIST_STACK=0: the count alone, no stack.
bool TwistStackOn() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_STACK");
        return v == nullptr || v[0] != '0';
    }();
    return on;
}
float TwistStackHeight(uint32_t /*owner*/, float countH) {
    if (!TwistStackOn()) return 0.0f;
    return (kCoinGap + kCoinE + kCoinThick + kCoinStep * (kCoinStackMax - 1)) * countH;
}
// Which corner each cell's count takes, decided once a race (so it never moves mid-race): the bottom one opposite the
// place, or the top one on that side when the minimap covers the bottom one. -1: not decided yet (the map not measured).
struct CornerMemo {
    uint32_t serial = ~0u;
    std::array<int8_t, kMaxScreens> top{};
};
CornerMemo g_corner14, g_cornerGrid;
// The HUD is only in place from the countdown on (during the intro its controls are still being set out).
bool CornerDecidable(uint32_t stage = mkw::Raceinfo::kStageCountdown) {
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    return info.Valid() && info.RaceStage().Get() >= stage;
}
int8_t& CornerOf(CornerMemo& m, uint32_t owner) {
    if (m.serial != cup_twist::RaceSerial()) {
        m.serial = cup_twist::RaceSerial();
        m.top.fill(-1);
    }
    return m.top[owner];
}
} // namespace

void PlaceTwistCoins14(uint32_t ctrl) {
    if (!TwistShown()) return;
    if (g_hudPage != 0 || g_hud14Page == 0) {
        if (ProbeOnce(ctrl, 1)) RT_LOGF("cup-twist", "hud14: ctrl %08X not placed: hudPage %08X hud14Page %08X%c", ctrl, g_hudPage, g_hud14Page, 10);
        return;
    }
    const uint32_t scenario = RaceScenario();
    const uint32_t screens = scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get() : 0u;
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
    const float halfW = std::max(304.0f, halfH * SurfaceAspectNow());
    const Rect r = Hud14Region(owner, screens, halfW, halfH);
    uint32_t countPane = 0, popPane = 0;
    InkBox countBox, popBox;
    bool placeLeft = true;
    Box14 place{};
    bool havePlace = false;
    std::vector<Box14> avoid, maps;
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
        } else if ((mine && (c.name.rfind("CtrlRaceRankNum", 0) == 0 || c.name.rfind("CtrlRaceLap", 0) == 0 ||
                             c.name.rfind("CtrlRaceItemWindow", 0) == 0)) ||
                   (c.owner < 0 && c.name.rfind("map_", 0) == 0)) {
            const InkBox o = Measure14(pane, c.name, true);
            if (o.Empty()) continue;
            Box14 b = InLayer(pane, o, Pane(pane).TransX().Get(), Pane(pane).TransY().Get());
            if (ProbeOnce(ctrl, 100 + static_cast<uint32_t>(avoid.size()))) {
                RT_LOGF("cup-twist", "hud14: owner %u obstacle %s x %.0f..%.0f y %.0f..%.0f (root %.0f %.0f s %.2f %.2f, box %.0f..%.0f %.0f..%.0f)%c", owner,
                        c.name.c_str(), b.x0, b.x1, b.y0, b.y1, Pane(pane).TransX().Get(), Pane(pane).TransY().Get(), Pane(pane).ScaleX().Get(),
                        Pane(pane).ScaleY().Get(), o.x0, o.x1, o.y0, o.y1, 10);
            }
            if (c.owner < 0) { // the map: its course outline, about 0.85 of its picture
                const float cx = 0.5f * (b.x0 + b.x1), cy = 0.5f * (b.y0 + b.y1);
                const float hw = 0.5f * (b.x1 - b.x0) * kMapInkShare, hh = 0.5f * (b.y1 - b.y0) * kMapInkShare;
                b = {cx - hw, cx + hw, cy - hh, cy + hh};
                maps.push_back(b);
            }
            if (c.name.rfind("CtrlRaceRankNum", 0) == 0) {
                placeLeft = 0.5f * (b.x0 + b.x1) < r.x + 0.5f * r.w;
                place = b;
                havePlace = true;
            }
            if (c.owner >= 0) avoid.push_back(b); // (the map only decides the corner)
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
    // In the corner, as far in from the side and the bottom (or top) as the place is on its side.
    const float fallback = std::max(6.0f, 0.066f * r.h);
    const float sideGap = havePlace ? std::clamp(placeLeft ? place.x0 - r.x : r.x + r.w - place.x1, 2.0f, 0.25f * r.w) : fallback;
    const float endGap = havePlace ? std::clamp(place.y0 - (r.top - r.h), 2.0f, 0.25f * r.h) : fallback;
    const float bottom = r.top - r.h + endGap, top = r.top - endGap;
    const float sx = Pane(countPane).ScaleX().Get(), sy = Pane(countPane).ScaleY().Get();
    const float popH = popPane != 0 && !popBox.Empty() ? popBox.H() * Pane(popPane).ScaleY().Get() : 0.0f;
    const float stackH = TwistStackHeight(owner, (count->y1 - count->y0) * sy); // room for the coin stack above the count
    const float edge = right ? r.x + r.w - sideGap : r.x + sideGap; // the count's outer side
    // The column: the count, the coin stack above it, and the pop-up (above the stack in a bottom corner, below the
    // count in a top corner). `yy`: the column's bottom (bottom corner) or top (top corner).
    bool atTop = false;
    const auto column = [&](float yy) {
        const float x = right ? edge - count->x1 * sx : edge - count->x0 * sx;
        const float cy = atTop ? yy - stackH - count->y1 * sy : yy - count->y0 * sy;
        Box14 b{x + count->x0 * sx, x + count->x1 * sx, cy + count->y0 * sy, cy + count->y1 * sy};
        Box14 all = b;
        all.y1 += stackH;
        if (popH > 0.0f) (atTop ? all.y0 -= gap + popH : all.y1 += gap + popH);
        return std::make_tuple(x, cy, b, all);
    };
    // The corner: bottom, or top on the same side when the map covers the bottom one.
    int8_t& corner = CornerOf(g_corner14, owner);
    // (1-4 screens: the game's minimap slides in from below during the countdown, so its place is known from the start
    // of the race; until then the count is kept out of sight, so it appears once, in its corner.)
    if (corner < 0 && maps.empty() && CornerDecidable(mkw::Raceinfo::kStageRace)) corner = 0; // no map
    if (corner < 0 && !maps.empty() && CornerDecidable(mkw::Raceinfo::kStageRace)) {
        const Box14 bottomCount = std::get<2>(column(bottom)); // (the count itself: the pop-up only flashes)
        corner = 0;
        for (const Box14& m : maps) {
            if (Overlap14(bottomCount, m, gap)) corner = 1;
        }
        RT_LOGF("cup-twist", "coins: %u screens, cell %u: %s corner, %s side%c", screens, owner, corner ? "top" : "bottom",
                right ? "right" : "left", 10);
    }
    if (corner < 0) {
        const uint32_t pane = UIControl(ctrl).RootPanePointer().Get();
        if (IsGuestPointer(pane)) MoveControl(pane, Pane(pane).TransX().Get(), r.top - r.h - 4.0f * r.h); // (below the screen)
        return;
    }
    atTop = corner == 1;
    // Against the side edge always: past the lap or item window in that corner by going up from the bottom, or directly
    // below it from the top.
    float y = atTop ? top : bottom;
    auto [x, cy, b, all] = column(y);
    for (int n = 0; n < 4; ++n) {
        const Box14* hit = nullptr;
        for (const Box14& a : avoid) {
            if (Overlap14(all, a, gap)) hit = &a;
        }
        if (hit == nullptr) break;
        // (Only while the whole column stays in the cell; else it stays where it is.)
        const float next = atTop ? hit->y0 - gap : hit->y1 + gap, h = all.y1 - all.y0;
        if (atTop ? next - h < r.top - r.h : next + h > r.top) break;
        y = next;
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
        MoveControl(popPane, right ? edge - popBox.x1 * px : edge - popBox.x0 * px,
                    atTop ? b.y0 - gap - popBox.y1 * py : b.y1 + stackH + gap - popBox.y0 * py);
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
    // What the count must stay clear of: the shared obstacles (minimap, top centre) and this cell's place, lap, item.
    std::vector<LayerBox> avoid(g_obstacles.begin(), g_obstacles.begin() + g_obstacleCount);
    for (size_t i = 0; i < 3; ++i) {
        if (box[i] != nullptr) avoid.push_back(solved[i].ink);
    }
    const float margin = std::max(g_hudTune.marginMin, g_hudTune.marginShare * cell.h);
    const float gap = g_hudTune.gapShare * cell.h;
    const bool outerLeft = HudColumns(owner) == 3 || HudColumnSide(owner) < 0;
    const float left = cell.x, right = cell.x + cell.w, top = cell.top, bottom = cell.top - cell.h;
    // In the corner opposite the place, as far in from the side and the bottom (or top) as the place is on its side.
    const size_t placeIndex = static_cast<size_t>(HudElem::Place);
    const LayerBox* place = box[placeIndex] != nullptr ? &solved[placeIndex].ink : nullptr;
    const float sideGap = place != nullptr ? std::clamp(outerLeft ? place->x0 - left : right - place->x1, 2.0f, 0.25f * cell.w) : margin;
    const float endGap = place != nullptr ? std::clamp(place->y0 - bottom, 2.0f, 0.25f * cell.h) : margin;
    const float element = ElementScale(owner) * HudSizeFactor();
    const float countScale = g_twistBaseScale[owner][0] * element;
    const float popScale = (g_twistBaseScale[owner][1] > 0.0f ? g_twistBaseScale[owner][1] : g_twistBaseScale[owner][0]) * element;
    const float innerX = outerLeft ? right - sideGap : left + sideGap;
    const float popH = popBox != nullptr ? popBox->H() * popScale : 0.0f;
    const float stackH = TwistStackHeight(owner, countBox->H() * countScale);
    // The column: the count, its coin stack above it, the pop-up above the stack (bottom corner) or below the count
    // (top corner, where the map covers the bottom one).
    bool atTop = false;
    const auto column = [&](float y) {
        SolvedElem count = Pin(*countBox, countScale, !outerLeft, innerX, !atTop, atTop ? y - stackH : y);
        LayerBox all = count.ink;
        all.y1 += stackH;
        if (popH > 0.0f) (atTop ? all.y0 -= gap + popH : all.y1 += gap + popH);
        return std::make_pair(count, all);
    };
    int8_t& corner = CornerOf(g_cornerGrid, owner);
    if (corner < 0 && g_mapObstacle.valid && CornerDecidable()) {
        const LayerBox bottomCount = column(bottom + endGap).first.ink; // (the count itself: the pop-up only flashes)
        corner = 0;
        for (uint32_t k = 0; k < g_obstacleCount; ++k) {
            // (The map's boxes: the first, or the first two with two displays; the rest are the top centre's.)
            if (k < (DualDisplay() && g_state.active ? 2u : 1u) && Overlaps(bottomCount, g_obstacles[k], gap)) corner = 1;
        }
        RT_LOGF("cup-twist", "coins: grid cell %u: %s corner, %s side%c", owner, corner ? "top" : "bottom", outerLeft ? "inner right" : "inner left", 10);
    }
    atTop = corner == 1;
    // Against the side edge always: up past what's in that corner from the bottom, directly below it from the top.
    float y = atTop ? top - endGap : bottom + endGap;
    auto [count, all] = column(y);
    for (int n = 0; n < 4; ++n) {
        const LayerBox* hit = nullptr;
        for (const LayerBox& a : avoid) {
            if (Overlaps(all, a, gap)) hit = &a;
        }
        if (hit == nullptr) break;
        // (Only while the whole column stays in the cell; else it stays where it is.)
        const float next = atTop ? hit->y0 - gap : hit->y1 + gap, h = all.y1 - all.y0;
        if (atTop ? next - h < bottom : next + h > top) break;
        y = next;
        std::tie(count, all) = column(y);
    }
    const float x = innerX;
    SolvedElem out = count;
    if (pop && popBox != nullptr) {
        out = atTop ? Pin(*popBox, popScale, !outerLeft, x, false, count.ink.y0 - gap)
                    : Pin(*popBox, popScale, !outerLeft, x, true, count.ink.y1 + stackH + gap);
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
// The message the count sets its number with (CtrlRaceBattlePoint::OnUpdate, USA 0x807E3888): 1900 (red digits) when
// its racer's team (RacedataPlayer +0xCC) is 0, else 1901 (blue).
uint32_t TwistCountMessage(int32_t owner) {
    const uint32_t scenario = RaceScenario();
    if (scenario == 0 || owner < 0) return 1900;
    const mkw::RaceScenario race(scenario);
    const uint32_t screen = static_cast<uint32_t>(owner);
    const int32_t racer = screen < mkw::Settings::kHudPlayerIdsWithOverlap ? race.Settings().HudPlayerId(screen).Get()
                                                                           : static_cast<int32_t>(ScreenRacerAt(screen));
    if (racer < 0 || racer >= static_cast<int32_t>(kPlayerCount)) return 1900;
    return race.Player(static_cast<uint32_t>(racer)).Team().Get() == 0 ? 1900u : 1901u;
}
} // namespace
// After a count control draws (LayoutUIControl::Draw's hook, wipe.part.h), it is drawn again once per coin with its text
// changed to the game font's coin (U+F068, the balloons' font), squashed into a tilted disc and stepped up, each with a
// darker copy just under it for its edge; then put back as it was. Nothing when the twist is Off or the count is 0.
void CupTwistAfterControlDraw(CpuContext* ctx, uint32_t ctrl, const ev::SavedRegs& before) {
    if (!TwistShown() || g_twistCoinFont == 0 || !TwistStackOn()) return;
    bool count = false;
    int32_t owner = -1;
    for (const HudControl& c : g_hud14Controls) {
        if (c.ctrl == ctrl && c.name.rfind("CtrlRacePoint", 0) == 0) count = true, owner = c.owner;
    }
    for (const HudControl& c : g_hudControls) {
        if (c.ctrl == ctrl && c.name.rfind("CtrlRacePoint", 0) == 0) count = true, owner = c.owner;
    }
    if (!count) return;
    const uint32_t text = FindPaneDeep(UIControl(ctrl).RootPanePointer().Get(), "mario_text_red");
    if (text == 0) return;
    const uint32_t shown = Memory::Read32(ctrl + kPointShown); // what the count shows (its last value)
    const uint32_t coins = std::min<uint32_t>(shown, kCoinStackMax);
    if (coins == 0) return;
    const Pane t(text);
    const float sx = t.ScaleX().Get(), sy = t.ScaleY().Get(), tx = t.TransX().Get(), ty = t.TransY().Get();
    const float fontH = Memory::ReadFloat32(text + kTextBoxFontH);
    const uint32_t top = Memory::Read32(text + kTextBoxColorTop), bottom = Memory::Read32(text + kTextBoxColorBottom);
    const uint32_t coinMessage = EightViewTwistCoinMessage(9501);
    if (coinMessage == 0) return;
    const ev::SavedRegs after = ev::SaveRegisters(ctx);
    // LayoutUIControl::SetMessage(control, message, MessageInfo*) (USA 0x8060C994): the count's own way to set its text.
    const auto setMessage = [&](uint32_t message, int32_t value) {
        ev::RestoreRegisters(ctx, before);
        const uint32_t info = (ctx->gpr[1] - 0x400u) & ~0xFu;
        for (uint32_t k = 0; k < 0x100; k += 4) Memory::Write32(info + k, 0);
        Memory::Write32(info, static_cast<uint32_t>(value)); // intVals[0]
        ctx->gpr[1] = info - 0x100u;
        ctx->gpr[3] = ctrl;
        ctx->gpr[4] = message;
        ctx->gpr[5] = info;
        MKW_GUEST_FUNC(8063DDB4)(ctx);
    };
    const uint32_t tags = Memory::Read32(text + kTextBoxTagProcessor), font = Memory::Read32(text + kTextBoxFont);
    setMessage(coinMessage, 0);
    Memory::Write32(text + kTextBoxTagProcessor, g_twistTagProcessor);
    Memory::Write32(text + kTextBoxFont, g_twistCoinFont);
    const float d = fontH * sy; // the digit's height in the text pane's parent units
    t.ScaleX().Set(sx * kCoinW);
    t.ScaleY().Set(sy * kCoinE);
    const auto draw = [&](float y, uint32_t color) {
        t.TransY().Set(y);
        Memory::Write32(text + kTextBoxColorTop, color);
        Memory::Write32(text + kTextBoxColorBottom, color);
        ev::RestoreRegisters(ctx, before);
        MKW_GUEST_FUNC(8063DB84)(ctx); // LayoutUIControl::Draw(control, pass), the game's own (not this hook)
    };
    for (uint32_t i = 0; i < coins; ++i) {
        const float y = ty + d * (0.5f + kCoinGap + 0.5f * kCoinE + kCoinThick + kCoinStep * static_cast<float>(i));
        draw(y - d * kCoinThick, 0x8A4A08FFu); // the edge
        draw(y, 0xFFFFFFFFu);                  // the face
    }
    t.ScaleX().Set(sx);
    t.ScaleY().Set(sy);
    t.TransX().Set(tx);
    t.TransY().Set(ty);
    Memory::Write32(text + kTextBoxTagProcessor, tags);
    Memory::Write32(text + kTextBoxFont, font);
    Memory::Write32(text + kTextBoxColorTop, top);
    Memory::Write32(text + kTextBoxColorBottom, bottom);
    setMessage(TwistCountMessage(owner), static_cast<int32_t>(shown));
    ev::RestoreRegisters(ctx, after);
}
