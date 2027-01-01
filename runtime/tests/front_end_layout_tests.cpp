// Our front end's layouts (front_end_layout.h, doc 113) at every window width from 4:3 to past 32:9 and 1 to 12
// players: everything on screen, nothing on top of anything else, 16:9 the numbers it always had.
#include "front_end_layout.h"

#include <cstdio>
#include <vector>

using namespace front_end_layout;

namespace {
int failures = 0;
void Fail(const char* what, int width, int players, const Rect& a, const Rect& b = {}) {
    if (++failures <= 20) {
        std::printf("FAIL %s: width %d, %d players: (%d %d %d %d) (%d %d %d %d)\n", what, width, players, a.x, a.y, a.w, a.h, b.x, b.y, b.w, b.h);
    }
}
void Check(const char* page, const Shape& s, int players, const std::vector<Rect>& all, int smallest) {
    for (size_t i = 0; i < all.size(); ++i) {
        const Rect& a = all[i];
        if (a.x < s.left + 6 || a.Right() > s.right - 6 || a.y < 94 || a.Bottom() > 912) Fail(page, s.width, players, a);
        if (a.w < smallest || a.h < 30) Fail("too small", s.width, players, a);
        for (size_t j = i + 1; j < all.size(); ++j) {
            const Rect& b = all[j];
            if (a.x < b.Right() && b.x < a.Right() && a.y < b.Bottom() && b.y < a.Bottom()) Fail(page, s.width, players, a, b);
        }
    }
}
// A panel with the 12 vehicles and the bars (doc 119): everything inside it, nothing on anything else, each big enough.
void CheckGarage(const Shape& s, int players, const Chars& c) {
    const Garage g = GarageFor(c.panelW, c.panelH);
    for (const bool two : {false, true}) {
        std::vector<Rect> all{g.model, g.name, g.vehicle, g.drift};
        for (int i = 0; i < kGarageSlots; i += two ? 6 : 1) {
            all.push_back(GarageCell(g, i, two));
            if (all.back().w < 51 || all.back().h < 36) Fail("garage: a vehicle too small", s.width, players, all.back());
        }
        for (int i = 0; i < kGarageBars; ++i) {
            all.push_back(GarageBar(g, i));
            if (all.back().w < 155 || all.back().h < 28) Fail("garage: a bar too small", s.width, players, all.back());
        }
        for (size_t i = 0; i < all.size(); ++i) {
            const Rect& a = all[i];
            if (a.x < 6 || a.y < 6 || a.Right() > c.panelW - 6 || a.Bottom() > c.panelH - 6) Fail("garage: outside its panel", s.width, players, a, {0, 0, c.panelW, c.panelH});
            for (size_t j = i + 1; j < all.size(); ++j) {
                const Rect& b = all[j];
                if (a.x < b.Right() && b.x < a.Right() && a.y < b.Bottom() && b.y < a.Bottom()) Fail("garage: on top of each other", s.width, players, a, b);
            }
        }
    }
    // The line's end shows under any letter: a "g" hangs a quarter of a capital under the word's feet, with its outline.
    const StatRow row = StatRowFor(g.statSize);
    const float under = static_cast<float>(row.cap) * 1.25f - 1.0f + 3.0f * g.statSize;
    if (static_cast<float>(row.plateY + row.grooveY + row.grooveH) - under < 2.0f || row.plateY + row.grooveY < row.cap) {
        Fail("garage: a word hides its line", s.width, players, {0, row.plateY + row.grooveY, 0, row.grooveH}, {0, row.cap, 0, 0});
    }
    if (g.model.h < 110 || g.model.w < 200) Fail("garage: the model too small", s.width, players, g.model, {0, 0, c.panelW, c.panelH});
}
void Expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}
} // namespace


int main() {
    for (int width = 1440; width <= 4100; ++width) {
        const Shape s = ShapeFor(static_cast<float>(width), 1080.0f);
        for (int n = 1; n <= 12; ++n) {
            for (const bool miis : {false, true}) {
                const Chars c = CharsFor(s, n, miis);
                std::vector<Rect> all;
                for (uint32_t i = 0; i < (miis ? 26u : 24u); ++i) all.push_back(CardRect(c, i));
                for (int p = 0; p < n; ++p) all.push_back(PanelRect(c, n, p));
                Check("characters", s, n, all, 98);
                if (n <= kGaragePlayers) CheckGarage(s, n, c);
            }
            for (const bool battle : {false, true}) {
                Courses c = CoursesFor(s, n);
                std::vector<Rect> all;
                if (battle) {
                    const Arenas a = ArenasFor(s, n, c);
                    for (int i = 0; i < 10; ++i) all.push_back(ArenaTile(a, i));
                } else {
                    for (int i = 0; i < 32; ++i) all.push_back(TileRect(c, i / 4, i % 4));
                }
                if (c.previewShown) all.push_back(c.preview);
                for (int p = 0; p < n; ++p) all.push_back(c.ownPanels ? OwnRect(c, n, p) : VoteRect(c, p));
                Check(battle ? "arenas" : "courses", s, n, all, 180);
            }
        }
    }
    for (int width = 1440; width <= 4100; ++width) {
        const Shape s = ShapeFor(static_cast<float>(width), 1080.0f);
        const Rules r = RulesFor(s);
        for (const bool battle : {false, true}) {
        std::vector<Rect> all{{r.okX, OkTop(RuleRowsShown(battle)), r.okW, kOkH}};
        int slot = 0;
        for (int row = 0; row < kRuleRows; ++row) {
            if (!RuleRowShown(row, battle)) continue;
            const int y = RowTop(slot++);
            all.push_back({r.labelX, y, r.labelW, kRowH});
            if (row == 5 || row == kRuleTwist) { // (Races, Cup twist)
                all.push_back({r.racesX - r.grow, y, r.racesW + 2 * r.grow, kRowH});
                all.push_back({r.arrowL, y + 8, 90, 50});
                all.push_back({r.arrowR, y + 8, 90, 50});
            } else {
                for (int k = 0; k < 4; ++k) all.push_back({r.optX + k * r.pitch, y, r.optW, kRowH});
            }
        }
        if (slot != (battle ? 6 : 8)) Fail("rules: the rows shown", width, slot, {});
        Check(battle ? "battle rules" : "rules", s, 0, all, 80);
        }
        if (r.pitch - r.optW < r.grow) Fail("rules: the grown pick", width, 0, {});
        const CupPage cp = CupFor(s);
        std::vector<Rect> twist{{cp.x, 460, cp.w, 420}}, over{{cp.sideX, 148, cp.sideW, 492}, {cp.sideX, 656, cp.sideW, 130}, {cp.sideX, 802, cp.sideW, 90}};
        for (int k = 0; k < 5; ++k) twist.push_back({cp.x + k * cp.cardPitch, 170, cp.cardW, 250});
        const CupRows rows = CupRowsFor(kCupRowsMost);
        for (int k = 0; k < kCupRowsMost; ++k) over.push_back({cp.x, kCupTop + k * rows.pitch, cp.tableW, rows.h});
        Check("cup twist", s, 0, twist, 250);
        Check("cup over", s, 0, over, 440);
        for (int n = 1; n <= kCupRowsMost; ++n) { // the night is over: the rows with their gap, and what is across them
            const CupRows r2 = CupRowsFor(n, kNightGap);
            if (n * r2.pitch + kNightGap > kCupBottom - kCupTop || r2.h < 38) Fail("night over: the rows", width, n, {});
        }
        for (int won = 0; won <= kCupRowsMost; ++won) { // the end tables: every mix of winners, others with a cup, and the rest
            for (int cups = 0; won + cups <= kCupRowsMost; ++cups) {
                for (int rest = won + cups == 0 ? 1 : 0; won + cups + rest <= kCupRowsMost; ++rest) {
                    const int n = won + cups + rest, gap = won + cups > 0 && rest > 0 ? kNightGap : 0;
                    const EndRows e = EndRowsFor(won, cups, rest, gap);
                    const Rect what{won, cups, e.low, e.win};
                    if (won * e.win + cups * e.cup + rest * e.low + 6 * n + gap > kCupBottom - kCupTop) Fail("end table: too high", width, n, what);
                    if (e.low < kRowLeast || e.low > 56 || e.cup < e.low || e.win < e.cup) Fail("end table: the heights", width, n, what);
                    if (rest == 0 && e.cup != e.low) Fail("end table: everyone with a cup, one size", width, n, what);
                    if (n <= 12 && won > 0 && won < n && (e.low < 44 || e.win * 100 < e.low * 122 || (rest > 0 && cups > 0 && e.cup * 100 < e.low * 109))) Fail("end table: the steps", width, n, what);
                }
            }
        }
        // (1 of 12 with cups, 4 of 12, all 12, three level at the top, a team of 6, 2 players, all 12 level.)
        struct Mix { int won, cups, rest; EndRows e; };
        for (const Mix& m : {Mix{1, 0, 11, {53, 59, 66}}, Mix{1, 3, 8, {52, 58, 65}}, Mix{1, 11, 0, {54, 54, 67}}, Mix{3, 1, 8, {50, 56, 62}},
                             Mix{6, 0, 6, {48, 53, 60}}, Mix{1, 0, 1, {56, 62, 70}}, Mix{12, 0, 0, {56, 56, 56}}}) {
            const EndRows e = EndRowsFor(m.won, m.cups, m.rest, m.won + m.cups > 0 && m.rest > 0 ? kNightGap : 0);
            if (e.low != m.e.low || e.cup != m.e.cup || e.win != m.e.win) Fail("end table: a mix", width, m.won, {m.cups, e.low, e.cup, e.win});
        }
        if (cp.x - kWinnerOut < s.left || cp.x + cp.tableW + kWinnerOut + 8 > cp.sideX) Fail("end table: the winner's row is wider", width, 0, {});
        const NightColumns nc = NightColumnsFor(cp.tableW);
        if (nc.points - NightColumns::kPointsW < nc.name + 200 || nc.words < nc.name + 200 || nc.right - nc.words < 190 || nc.right > nc.cups - NightColumns::kCupsW ||
            nc.cupsUnit + NightColumns::kCupsUnitW > cp.tableW) Fail("night over: the columns", width, 0, {nc.words, 0, nc.right - nc.words, 0});
        const Join j = JoinFor(s);
        std::vector<Rect> boxes, page, keys{j.keyboard};
        for (int k = 0; k < 12; ++k) {
            const Rect b = JoinBoxRect(j, k), l = JoinListRect(j, k);
            boxes.push_back({b.x + 4, b.y + 4, b.w - 8, b.h - 8}); // (the picture's clear rim: the game's own rows overlap by it)
            page.push_back(l);
            keys.push_back(l);
            if (b.w < 200 || l.h < 5 * j.rowH + 10) Fail("join: a box or its list too small", width, k, b);
        }
        page.insert(page.end(), {j.go, j.rules, j.players, {j.sumX, j.sumY, j.sumW, 184}});
        Check("join boxes", s, 0, boxes, 190);
        Check("join", s, 0, page, 200);
        Check("join keyboard", s, 0, keys, 200);
        if (j.keyTop + 5 * j.keyH + 28 > j.keyboard.h || j.keyW < 60 || j.keyW * (static_cast<float>(kKeysWide) / 66.0f) + 24 > static_cast<float>(j.keyboard.w) + 1) Fail("join: the keys", width, 0, j.keyboard);
        { // the Players screen: cards, arrows, the panel; the keyboard over the panel leaves the first column clear
            const PlayersPage p = PlayersFor(s);
            std::vector<Rect> all{p.panel, {p.arrowL - 36, p.arrowY - 61, 72, 122}, {p.arrowR - 36, p.arrowY - 61, 72, 122}};
            for (int k = 0; k < p.columns * kPlayerRows; ++k) all.push_back(PlayerCard(p, k));
            Check("players", s, 0, all, 72);
            if (p.cardW < 296 || p.panel.w < 490 || p.columns < 2 || p.columns > 5) Fail("players: a card or the panel too small", width, p.columns, p.panel);
            const Rect kb = JoinForPlayers(s).keyboard;
            if (kb.x < PlayerCard(p, 0).Right() || kb.Right() > s.right) Fail("players: the keyboard", width, 0, kb);
        }
        for (int n = 2; n <= 12; ++n) { // sudden death: the cards clear of each other and of the plate
            const CupPage at = CupFor(s);
            const SuddenCards c = SuddenCardsFor(at, n);
            std::vector<Rect> all{{at.x, c.plate, at.w, c.plateH}};
            for (int i = 0; i < n; ++i) all.push_back(SuddenCard(at, c, n, i));
            Check("sudden death", s, n, all, 100);
        }
        for (int n = 1; n <= kVoteCards; ++n) { // 2 to 4 players (doc 119): the cards of Courses, Arenas, and the cup's
            for (const bool battle : {false, true}) {
                Courses c = CoursesFor(s, n);
                const Arenas a = battle ? ArenasFor(s, n, c) : Arenas{};
                if (!VoteCardsFor(c, n)) continue; // (32:9: its own panels)
                std::vector<Rect> all;
                for (int i = 0; i < (battle ? 10 : 32); ++i) all.push_back(battle ? ArenaTile(a, i) : TileRect(c, i / 4, i % 4));
                for (int k = 0; k < n; ++k) all.push_back(VoteCardRect(s, c, battle, n, k));
                Check(battle ? "arena cards" : "course cards", s, n, all, 100);
                const Rect card = all.back();
                const VoteCard v = VoteCardFor(card.w - 4, card.h - 4);
                const Rect pieces[] = {v.picture, v.face, v.tag, v.who, v.voted, v.name};
                for (size_t i = 0; i < 6; ++i) {
                    if (pieces[i].x < 0 || pieces[i].y < 0 || pieces[i].Right() > card.w - 4 || pieces[i].Bottom() > card.h - 4 || pieces[i].w < 30) Fail("course card: a piece outside", width, n, pieces[i]);
                    for (size_t j = 0; j < i; ++j) {
                        if (pieces[i].x < pieces[j].Right() && pieces[j].x < pieces[i].Right() && pieces[i].y < pieces[j].Bottom() - 12 && pieces[j].y < pieces[i].Bottom() - 12) Fail("course card: pieces over each other", width, n, pieces[i]);
                    }
                }
                if (v.picture.w < 200 || v.who.w < 90) Fail("course card: the picture or the name too small", width, n, v.picture);
            }
            const CupPage at = CupFor(s);
            for (int rows = 5; rows <= kCupRowsMost; ++rows) { // (the table between races: the coin's number close to it, a clear gap, the points)
                const TableColumns t = TableColumnsFor(at, EndRowsFor(0, 0, rows, 0).low);
                const Rect what{t.number, t.numberW, t.points, t.pointsW};
                if (t.number - t.coin - t.icon > 6 || t.points - t.pointsW * 75 / 100 - (t.number + t.numberW) < 20) Fail("table: the coins and the points", width, rows, what);
                if (t.total - 110 < t.points || t.coin < 272 + 280 || t.total + 90 > at.At(1770)) Fail("table: the columns", width, rows, what);
            }
            for (int rows = 5; rows <= kCupRowsMost; ++rows) { // (with VR: the coins, the points where there is room, the total, the VR, how far behind)
                const int h = EndRowsFor(0, 0, rows, 0).low;
                const TableColumns t = TableColumnsFor(at, h, true);
                const Rect what{t.coin, t.total, t.change, t.vr};
                if (t.coin < 272 + 270 || (t.gains && (t.points - t.pointsW * 75 / 100 - (t.number + t.numberW) < 20 || t.total - 104 < t.points)) || (!t.gains && t.total - 104 < t.number + t.numberW)) Fail("table with VR: the score", width, rows, what);
                if (t.change - kVrChangeW < t.total + 64 || t.vr - kVrW < t.change || t.unit + kVrUnitW > t.gap || t.gap + 190 > at.At(1770)) Fail("table with VR: the VR", width, rows, what);
            }
            {
                const EndColumns e = EndColumnsFor(at.tableW, true);
                const Rect what{e.coins, e.total, e.change, e.vr};
                if (e.coins - 104 < 272 + 200 || e.total - 116 < e.coins || e.change - kVrChangeW < e.total + 62 || (e.vr != 0 && e.vr - kVrW < e.change - 2) || e.unit + kVrUnitW > at.tableW) Fail("Cup is over with VR", width, 0, what);
                const NightColumns c = NightColumnsFor(at.tableW, true);
                const Rect night{c.change, c.vr, c.points, c.cups};
                if (c.change - kVrChangeW < 272 + 190 || (c.vr != 0 && c.vr - kVrW < c.change - 2) || c.vrUnit + kVrUnitW > c.points - 60 || (c.vr != 0 && c.right - c.words < 160) || c.right > c.cups - NightColumns::kCupsW) Fail("the night with VR", width, 0, night);
            }
            // (A number and its word in the rows of the end tables: one column, one line, at every height and whatever the letters.)
            for (const EndRows& rows : {EndRows{53, 59, 66}, EndRows{38, 41, 47}, EndRows{56, 62, 70}}) {
                for (const float right : {0.0f, 0.02f, 0.08f}) {
                    const NightColumns c = NightSquareColumnsFor(at.tableW);
                    for (const int h : {rows.low, rows.cup, rows.win}) {
                        const FontInk ink{0.02f, right, 0.32f};
                        const float big = 63.0f * static_cast<float>(h) / 56.0f, small = 38.0f * static_cast<float>(h) / 56.0f;
                        const NumberWord w = NumberWordAt(c.cups, c.cupsUnit, big, small, ink);
                        const float edge = static_cast<float>(w.edge) - right * big, from = static_cast<float>(w.from) + ink.left * small;
                        const float feet = big * ink.feet, wordFeet = small * ink.feet + static_cast<float>(w.down);
                        if (std::abs(edge - static_cast<float>(c.cups)) > 0.51f || std::abs(from - static_cast<float>(c.cupsUnit)) > 0.51f) Fail("the end tables: a number's and a word's column", width, h, {w.edge, 0, w.from, 0});
                        if (std::abs(feet - wordFeet) > 0.51f) Fail("the end tables: a number and its word on one line", width, h, {0, w.down, 0, 0});
                        if (w.from + NightColumns::kCupsUnitW > at.tableW) Fail("the end tables: the words inside the row", width, h, {w.from, 0, 0, 0});
                    }
                }
            }
            for (const bool words : {false, true}) { // (the night's squares in the table: between the names and the points or words)
                for (int cups = 1; cups <= 40; ++cups) {
                    for (const int low : {38, 46, 56}) {
                        const NightColumns c = NightSquareColumnsFor(at.tableW);
                        const NightSquares q = NightSquaresFor(at.tableW, low, cups, cups, words);
                        const Rect what{q.x, q.w, q.count, cups};
                        const int end = q.x + q.count * (q.w + q.gap) - q.gap;
                        if (q.count != std::min(cups, kTableSquares) || q.x < c.name + 60 || end > (words ? c.words : c.points - NightColumns::kPointsW)) Fail("the night's squares: their room", width, cups, what);
                        if (!q.tally && (q.w < std::min(NightSquareLeast(cups), low + 4) || q.text < 21.0f)) Fail("the night's squares: too small for a place", width, cups, what);
                        if (at.tableW == 1190 && !words && q.tally != (cups > 8)) Fail("the night's squares: 8 with places at 16:9", width, cups, what);
                        if (cups <= 5 && !words && q.tally) Fail("the night's squares: 5 with places at every shape", width, cups, what);
                        if (c.points - 60 < c.name || c.right > c.cups - NightColumns::kCupsW || q.w < 1) Fail("the night's squares: the columns", width, cups, what);
                    }
                }
            }
            for (const bool over : {false, true}) {
                for (const int k : {0, 1, 2, 3, 4, 6}) { // (4: the night's)
                    for (const int rows : {1, 2, 3, 4, 5, 6, 7, 8, 9, 12, 16, 32}) {
                        for (int digits = 1; digits <= 3; ++digits) {
                            const bool coins = (k & 1) != 0, vr = (k & 2) != 0, night = (k & 4) != 0;
                            const CupPage page = over ? CardsPage(at, n) : at;
                            const int wide = over ? page.tableW : page.w;
                            if (over && (page.x + wide + 20 > page.sideX || page.sideX + page.sideW > at.x + at.w)) Fail("cup cards: the plate beside them", width, n, {});
                            const CupCards c = CupCardsFor(wide, n, coins, vr, rows, digits, night);
                            const int in = c.w - 4, right = in - c.inset;
                            const Rect what{c.w, c.kartH, c.pitch, rows * 100 + digits * 10 + k};
                            if (n * c.w + (n - 1) * c.step > wide || c.rows != std::min(rows, c.w >= 600 ? kCupCardRaces : kCupCardRaces - 1)) Fail("cup cards: the cards", width, n, what);
                            // (The pieces, none over another: place, tag, name, vehicle, total, how far behind, VR, rows.)
                            const bool own = c.nameY >= 40;
                            const std::vector<Rect> pieces{{c.inset, 0, own ? in - 130 : c.nameX - c.inset - 8, own ? 58 : 88}, {in - 96, 20, 90, 36}, {c.nameX, c.nameY, c.nameW, c.nameH}, {c.kartX, c.kartY, c.kartW, c.kartH},
                                                           {c.side ? right - c.unitW - 8 - c.numberW : c.inset, c.totalY, c.numberW + 8 + c.unitW, c.totalH}, {c.behindX, c.behindY, c.behindW, c.behindH},
                                                           {c.side ? c.totalX : c.inset, c.vrY, c.totalW, c.vrH}, {6, c.rowY, in - 12, c.rows * c.pitch - 6}};
                            for (size_t i = 0; i < pieces.size(); ++i) {
                                if (pieces[i].h == 0) continue;
                                if (pieces[i].x < 0 || pieces[i].y < 0 || pieces[i].Right() > in || pieces[i].Bottom() > c.h - 4) Fail("cup cards: a piece outside", width, static_cast<int>(i), what);
                                for (size_t j = 0; j < i; ++j) {
                                    if (pieces[j].h != 0 && pieces[i].x < pieces[j].Right() && pieces[j].x < pieces[i].Right() && pieces[i].y < pieces[j].Bottom() && pieces[j].y < pieces[i].Bottom()) Fail("cup cards: pieces over each other", width, static_cast<int>(i * 10 + j), what);
                                }
                            }
                            if (c.kartH < 118 || c.rowH < 41 || (c.two && (c.nameLine < 33 || c.rowH - c.nameLine < 33)) || c.totalText < 54.0f || c.behindW < 150 || (c.squares != 0) != (rows > c.rows)) Fail("cup cards: too small", width, n, what);
                            if (c.courseW < (night ? 60 : c.two ? right - c.inset : 380) || c.points != right || c.place > c.points) Fail("cup cards: the columns", width, n, what);
                            if (c.squares != 0) { // (every one inside the rows' place)
                                const Squares q = SquaresFor(in - 16, c.rows * c.pitch - 6, rows);
                                const int down = (rows + q.across - 1) / q.across;
                                if (q.x < 0 || q.y < 0 || q.x + q.across * (q.w + q.gap) - q.gap > in - 16 || q.y + down * (q.h + q.gap) - q.gap > c.rows * c.pitch - 6 || q.text < (rows <= 12 ? 20.0f : 14.0f)) Fail("cup cards: the squares", width, n, {q.w, q.h, q.across, rows});
                            }
                            // (The coin and its number between the place and the points.)
                            if (coins && (c.coins < c.place || c.coins + c.coinW > c.points - c.pointsW + (c.two ? 1 : 20) || (!c.two && c.inset + c.courseW > c.place - 80))) Fail("cup cards: the coins", width, n, what);
                        }
                    }
                }
            }
        }
        Expect(SquaresFor(200, 200, 0).w == 0, "no squares");
        const Panels p = PanelsFor(s);
        Check("teams", s, 0, {{p.left, 178, p.w, 484}, {p.right, 178, p.w, 484}, {p.random, 720, 540, 100}, {p.ok, 720, 540, 100}}, 500);
        Check("team heads", s, 0, {{p.left + p.leftKey, 147, 64, 64}, {p.left + p.flag, 139, 78, 78}, {p.left + p.head, 144, p.headW, 68}, {p.left + p.rightKey, 147, 64, 64}}, 60);
        for (int n = 1; n <= 11; ++n) { // Screens: a TV's cells, each with room for its player's box
            const ScreenCells c = ScreenCellsFor(s, p, p.left, n);
            const Rect last = ScreenCell(c, c.columns * c.rows - 1);
            if (c.columns * c.rows < n || c.first.w < c.size + 4 || c.first.h < c.size + 4 || c.first.x < p.left + 8 || last.Right() > p.left + p.w - 8 || last.Bottom() > 656) Fail("screen cells", width, n, c.first, last);
        }
        for (int n = 1; n <= 12; ++n) {
            const Boxes b = BoxesFor(p, n);
            const int w = b.columns * b.size + (b.columns - 1) * b.gapX, rows = (n + b.columns - 1) / b.columns;
            if (w > p.w - 16 || b.gapX < 6 || PanelBox(p, b, p.left, n, 0).y < 214 || PanelBox(p, b, p.left, n, n - 1).Bottom() > 660) Fail("team boxes", width, n, {w, b.gapX, b.size, rows});
            const Rect first = PanelBox(p, b, p.left, n, 0), last = PanelBox(p, b, p.left, n, n - 1); // (and in the middle)
            if (std::abs(first.y + last.Bottom() - 2 * kPanelMiddle) > 2 || first.x < p.left + 8 || last.Right() > p.left + p.w - 8) Fail("team boxes' middle", width, n, first, last);
        }
    }
    // Two TVs, every split of 2 to 12: nothing over anything; as many on each: the page with everyone in its place.
    for (int width = 1440; width <= 4100; ++width) {
        const Shape s = ShapeFor(static_cast<float>(width), 1080.0f);
        if (!TvCharsFit(s)) continue;
        for (int n = 2; n <= 12; ++n) {
            for (int own = 1; own < n; ++own) {
                for (const bool right : {false, true}) {
                    const TvChars t = TvCharsFor(s, own, n - own, right, true);
                    std::vector<Rect> all;
                    for (uint32_t i = 0; i < 26; ++i) all.push_back(CardRect(t.c, i));
                    for (int p = 0; p < own; ++p) all.push_back(t.own[static_cast<size_t>(p)]);
                    for (int p = 0; p < n - own; ++p) all.push_back(t.other[static_cast<size_t>(p)]);
                    Check(right ? "characters, TV 2" : "characters, TV 1", s, n, all, 98);
                }
            }
        }
        if (s.exact) {
            for (const int each : {1, 2, 3, 4, 5, 6}) {
                const Chars c = CharsFor(s, 2 * each, true);
                const TvChars one = TvCharsFor(s, each, each, false, true), two = TvCharsFor(s, each, each, true, true);
                bool same = true;
                for (int p = 0; p < each; ++p) {
                    const Rect l = PanelRect(c, 2 * each, p), r = PanelRect(c, 2 * each, each + p), a = one.own[static_cast<size_t>(p)], b = two.own[static_cast<size_t>(p)];
                    same = same && a.x == l.x && a.y == l.y && a.w == l.w && a.h == l.h && b.x == r.x && b.y == r.y && b.w == r.w && b.h == r.h;
                }
                Expect(same, "two TVs, as many on each: the same places as everyone together");
            }
        }
    }
    // 16:9, at any size: the numbers as they were.
    for (const auto& [w, h] : {std::pair{1920, 1080}, {1280, 720}, {1366, 768}, {2560, 1440}, {3840, 2160}}) {
        const Shape s = ShapeFor(static_cast<float>(w), static_cast<float>(h));
        Expect(s.exact && s.kind == Kind::Normal && s.left == 0 && s.right == 1920, "16:9 is exact");
        const Chars c = CharsFor(s, 12, true);
        Expect(StandingPercent(0) == 81 && StandingPercent(1) == 75 && StandingPercent(2) == 69, "standing sizes: 1.3, 1.2, 1.1 of 1.6");
        Expect(TallPercent(0, kBoosterSeat) > kTallPercent && TallPercent(23, 2) > kTallPercent && TallPercent(16, 2) == kTallPercent, "the tall few");
        Expect(c.panelW == 180 && c.panelH == 371 && c.leftX == 30 && c.rightX == 1330, "16:9 panels, 12");
        Expect(CharsFor(s, 8, true).panelW == 275 && CharsFor(s, 4, true).panelH == 752 && CharsFor(s, 2, true).panelW == 560, "16:9 panels, fewer");
        const Chars three = CharsFor(s, 3, true);
        Expect(PanelRect(three, 3, 0).x == 30 && PanelRect(three, 3, 1).x == 410 && PanelRect(three, 3, 2).x == 1520 && three.panelW == 370 && three.cardX == 812, "16:9 panels, 3");
        const Rect outfit = CardRect(c, 25);
        Expect(CardRect(c, 7).x == 736 && CardRect(c, 7).y == 341 && outfit.x == 964 && outfit.y == 713 && outfit.w == 334, "16:9 cards");
        const Courses v = CoursesFor(s, 12);
        Expect(TileRect(v, 7, 3).x == 39 + 7 * 232 && TileRect(v, 7, 3).y == 195 + 3 * 96 && VoteRect(v, 11).x == 1182 && VoteRect(v, 11).y == 804, "16:9 courses");
    }
    Expect(ShapeFor(1440, 1080).kind == Kind::Narrow && ShapeFor(1920, 1200).kind == Kind::Normal && ShapeFor(2560, 1080).kind == Kind::Wide &&
               ShapeFor(3440, 1440).kind == Kind::Wide && ShapeFor(5120, 1440).kind == Kind::Ultra, "the usual shapes");
    for (const int columns : {3, 4, 6}) { // the stick over the vehicles: every one reached, and back the way it came
        for (int slot = 0; slot < kGarageSlots; ++slot) {
            Expect(GarageMove(columns, GarageMove(columns, slot, 1, 0), -1, 0) == slot && GarageMove(columns, GarageMove(columns, slot, 0, 1), 0, -1) == slot, "vehicles: there and back");
        }
        Expect(GarageMove(columns, 0, -1, 0) == columns - 1 && GarageMove(columns, 0, 0, -1) == kGarageSlots - columns, "vehicles: round the edges");
    }
    std::printf(failures == 0 ? "front end layouts: all clear\n" : "front end layouts: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
