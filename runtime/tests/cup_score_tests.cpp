// The cup maths (cup_score.h, doc 115).
#include "cup_score.h"
#include "cup_night.h"
#include "race_link_night.h"

#include <cstdio>

using namespace cup_score;

namespace {
int failures = 0;
void Expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}
using Results = std::vector<Result>;
} // namespace

int main() {
    { // Cup is over's second half (cup_night.h): the light climbs from the bottom to the top row and never comes down, its gold
      // stays on the winners, the rows above it wait their turn, and at every frame each player's lit squares are the cups their row says.
        using namespace cup_night;
        for (const int kind : {0, 1, 2}) { // (VS, a team's cup, level teams)
            Night n;
            std::vector<uint32_t> id;
            for (uint32_t p = 0; p < 6; ++p) id.push_back(n.Enter(0, std::string(1, static_cast<char>('a' + p)), p, p));
            for (const uint32_t first : {0u, 0u, 1u, 3u}) { // (player 6 only in the first cup, 4 wins the last)
                const bool last = first == 3u, teams = last && kind != 0;
                n.Start(1, teams, false, false);
                Results results;
                for (uint32_t p = 0; p < (n.won.empty() ? 6u : 5u); ++p) {
                    Result r{id[p], p == first ? 1 : static_cast<int>(p) + 2, teams ? (kind == 2 ? (p % 2 == 0 ? 2 : 3) : p % 2 == 1 ? 9 : 1) : p == first ? 15 : 9 - static_cast<int>(p)};
                    r.team = static_cast<int>(p % 2);
                    results.push_back(r);
                }
                n.Record(results);
            }
            const Reveal r = RevealOf(n);
            const std::vector<Player> all = n.Standing();
            Expect(r.winners.size() == (kind == 0 ? 1u : kind == 1 ? 2u : 5u) && r.climb.size() == 5, "the cup's reveal: everyone in it once, not who has left");
            Expect(r.At(id[5]) == 0 && r.Last() == kFirst + 4 * kStep && r.At(all[0].id) == r.Last(), "the cup's reveal: who wasn't in it has nothing to wait for");
            Expect(kind != 0 || (all[0].id == id[0] && r.Won(id[3])), "the cup's reveal: the winner isn't always on top");
            size_t top = 0;
            while (!r.Won(all[top].id)) ++top;
            Expect(kind != 0 || top > 0, "the cup's reveal: someone is above the winner");
            Expect(r.Landed() == r.At(all[top].id), "the cup's reveal: it lands on the highest winner");
            size_t was = all.size(); // (the light's row: the highest whose place is there)
            for (int f = kIn; f <= r.Last() + 60; ++f) {
                int gold = 0;
                size_t light = all.size();
                for (size_t i = all.size(); i-- > 0;) {
                    if (r.At(all[i].id) > 0 && r.Shown(all[i].id, f)) light = i;
                }
                Expect(light <= was && was - light <= 2, "the cup's reveal: the light never comes down, nor jumps"); // (2: over who wasn't in it)
                Expect(light == all.size() || r.Gold(all[light].id, f) == (f < r.Last() + kStep || r.Won(all[light].id)), "the cup's reveal: the light is on the row it has come to");
                for (size_t i = 0; i < light; ++i) Expect(r.At(all[i].id) == 0 || (!r.Shown(all[i].id, f) && !r.Gold(all[i].id, f)), "the cup's reveal: the rows above it wait");
                was = light;
                for (const Player& p : all) {
                    int lit = 0;
                    for (size_t c = 0; c < n.won.size(); ++c) lit += n.won[c].WonBy(p.id) && (c + 1 < n.won.size() || r.Shown(p.id, f)) ? 1 : 0;
                    Expect(lit == r.Cups(p, f), "the cup's reveal: as many lit squares as cups");
                    gold += r.Gold(p.id, f) ? 1 : 0;
                }
                int stay = 0; // (the winners it has been to)
                for (const uint32_t w : r.winners) {
                    Expect(r.Gold(w, f) == (f >= r.At(w)), "the cup's reveal: a winner's gold stays");
                    stay += f >= r.At(w) ? 1 : 0;
                }
                const bool by = f >= kFirst && f < r.Last() + kStep && !r.Won(all[light].id);
                Expect(gold == stay + (by ? 1 : 0), "the cup's reveal: one other row lit at a time");
            }
            for (const Player& p : all) Expect(r.Shown(p.id, r.Last()) && r.Shown(p.id, kDone) && r.Cups(p, kDone) == p.cups, "the cup's reveal: finished");
        }
        Expect(RevealOf(Night{}).climb.empty() && RevealOf(Night{}).winners.empty(), "the cup's reveal: no cup");
    }
    {
        // Renamed in the middle of a night: the same player, with their cups and points.
        Night n;
        const uint32_t a = n.Enter(0, "Alex", 0, 8), s = n.Enter(0, "Sam", 1, 9);
        n.players[0].cups = 2, n.players[0].points = 40, n.players[1].points = 15;
        n.Rename("Alex", "Lex");
        Expect(n.Enter(a, "Lex", 0, 8) == a && n.Enter(0, "Lex", 7, 8) == a && n.Find(a)->cups == 2 && n.Find(a)->points == 40, "rename: keeps cups and points, also on another controller");
        // Sam left and was deleted; Lex takes the name, and not Sam's points.
        n.Rename("Lex", "Sam");
        Expect(n.Enter(a, "Sam", 0, 8) == a && n.Enter(0, "Sam", 3, 8) == a && n.Find(s)->points == 15 && n.players.size() == 2, "rename: to the name of someone who left");
        n.Rename("Sam", "Kit");
        Expect(n.Enter(0, "Kit", 0, 8) == a && n.Enter(0, "Sam", 1, 9) == s, "rename: away from it again, the name is the first one's");
    }
    { // Points add up; level at the end: the last race decides.
        Night n;
        const uint32_t a = n.Enter(0, "Alex", 0, 8), b = n.Enter(0, "", 1, 9);
        Expect(a != b && n.Enter(b, "", 1, 9) == b && n.Enter(0, "Alex", 5, 8) == a, "ids: a guest's and a tag's stay theirs");
        Expect(n.Start(2, false, false, false) && n.cup.number == 1, "the first cup");
        n.Record(Results{{a, 1, 15, 3}, {b, 2, 12, 5}});
        Expect(!n.Start(2, false, false, false) && n.cup.race == 1, "the cup goes on");
        Expect(n.cup.rows[0].id == a && n.cup.rows[1].Total() == 12, "no coins with the twist off");
        n.Record(Results{{a, 2, 12, 0}, {b, 1, 15, 0}});
        Expect(n.cup.Over() && n.cup.rows[0].id == b && n.won.size() == 1 && n.won[0].winners == std::vector<uint32_t>{b}, "level: ahead in the last race wins");
        Expect(n.won[0].Of(b).place == 1 && n.won[0].Of(a).place == 2 && n.won[0].Of(b).points == n.cup.rows[0].Total() && n.won[0].Of(99).place == 0, "the night knows each place in the cup");
        n.Record(Results{{a, 1, 15, 0}});
        Expect(n.cup.rows[1].Total() == 27, "nothing after the end");
        // Every cup counts once, and the night goes on until it is ended.
        Expect(n.Start(1, false, false, false) && n.cup.number == 2 && n.cup.rows.empty(), "the next cup");
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}});
        Expect(!n.over && n.Find(a)->cups == 1 && n.Find(b)->cups == 1, "a cup each: the night goes on");
        n.Start(1, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}});
        Expect(!n.over && n.EndNightNow({a, b}) && n.over && n.Standing()[0].id == a && n.Standing()[0].cups == 2 && n.NightLeaders() == 1, "ended: most cups wins");
        Expect(n.Start(1, false, false, false) && n.cup.number == 1 && !n.over && n.Find(a)->cups == 0 && n.won.empty(), "a new night");
    }
    { // CPUs in a plain VS cup: in the table; the best person gets the cup for the night.
        Night n;
        const uint32_t a = n.Enter(0, "Alex", 0, 8), b = n.Enter(0, "", 1, 9);
        const auto cpu = [](uint32_t r, int place, int points, int who, int team = 0) { return Result{CpuId(r), place, points, 3, team, who}; };
        n.Start(2, false, false, true);
        n.Record(Results{{a, 2, 12, 0}, {b, 4, 8, 1}, cpu(2, 1, 15, 22), cpu(3, 3, 10, 5)});
        const std::vector<const Row*> t = n.cup.Table();
        Expect(t.size() == 4 && t[0]->cpu == 22 && t[1]->id == a && t[2]->cpu == 5 && t[3]->id == b && t[0]->Total() == 15, "everyone by points, a CPU's coins not counted");
        Expect(!n.AsCards() && n.CanWinCount() == 4 && n.players.size() == 2, "a table, and CPUs are nobody of the night");
        n.Record(Results{{a, 2, 12, 0}, {b, 3, 10, 0}, cpu(2, 1, 15, 22)});
        Expect(n.cup.Table()[0]->cpu == 22 && n.cup.Table()[0]->Total() == 30 && !n.cup.cpus[1].here, "a CPU tops the cup, one is gone");
        Expect(n.won[0].winners == std::vector<uint32_t>{a} && n.Find(a)->cups == 1 && n.Standing().size() == 2, "the cup for the night is the best person's");
    }
    { // CPUs in a team cup: 7 people, 5 CPUs, the team's total everyone's.
        Night n;
        std::vector<uint32_t> id;
        for (uint32_t p = 0; p < 7; ++p) id.push_back(n.Enter(0, "", p, p));
        n.Start(4, true, false, false);
        constexpr int kPoints[12] = {15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1, 0};
        bool sums = true;
        for (int race = 0; race < 4; ++race) {
            Results all;
            for (uint32_t r = 0; r < 12; ++r) {
                const int place = static_cast<int>((r * 5 + static_cast<uint32_t>(race) * 7) % 12);
                all.push_back({r < 7 ? id[r] : CpuId(r), place + 1, kPoints[place], 0, static_cast<int>(r % 2), r < 7 ? -1 : static_cast<int>(r)});
            }
            n.Record(all);
            int sum[2] = {};
            for (const Row* x : n.cup.Table()) sum[x->team] += x->Total();
            sums = sums && sum[0] == n.cup.TeamTotal(0) && sum[1] == n.cup.TeamTotal(1) && sum[0] + sum[1] == 73 * (race + 1);
        }
        Expect(sums && n.cup.Table().size() == 12, "a team's total is all its racers'");
        bool people = true;
        for (const uint32_t w : n.won[0].winners) people = people && n.Find(w) != nullptr;
        Expect(people && !n.won[0].winners.empty(), "its people get the cup");
    }
    { // Everyone against a team of CPUs, who win: the cup is the people's for the night, not nobody's.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 1);
        n.Start(1, true, false, false);
        n.Record(Results{{a, 3, 10, 0, 0}, {b, 4, 8, 0, 0}, {CpuId(2), 1, 15, 0, 1, 3}, {CpuId(3), 2, 12, 0, 1, 4}});
        Expect(n.cup.leadTeam == 1 && n.won[0].team == 0 && n.won[0].winners == std::vector<uint32_t>{a, b} && n.Find(b)->cups == 1, "a CPU team ahead");
    }
    { // The night level on cups: points.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0);
        n.Start(1, false, false, true);
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 5}});
        Expect(n.cup.rows[0].id == b && n.cup.rows[0].Total() == 17 && n.MostCoins() == std::vector<size_t>{0}, "coins win a cup");
        n.Start(1, false, false, true);
        n.Record(Results{{a, 1, 15, 9}, {b, 4, 8, 0}});
        Expect(n.cup.rows[0].Total() == 20, "at most 5 coins a race");
        Expect(n.Standing()[0].cups == 1 && n.Standing()[1].cups == 1 && n.Standing()[0].id == a && n.Standing()[0].points == 35, "level: listed by the night's points");
    }
    { // Most coins: everyone level, in the cup's order.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        n.Start(4, false, false, true);
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}, {c, 3, 10, 0}});
        Expect(n.MostCoins().empty(), "nobody has a coin");
        n.Record(Results{{a, 1, 15, 2}, {b, 2, 12, 3}, {c, 3, 10, 3}});
        Expect(n.MostCoins() == std::vector<size_t>{1, 2}, "two level on coins");
        n.Record(Results{{a, 1, 15, 4}, {b, 2, 12, 3}, {c, 3, 10, 3}});
        Expect(n.MostCoins() == std::vector<size_t>{0, 1, 2}, "three level on coins");
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}, {c, 3, 10, 1}});
        Expect(n.MostCoins() == std::vector<size_t>{2}, "one ahead");
    }
    { // Late arrivals, leavers, who can still win.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0);
        n.Start(4, false, false, true);
        n.Record(Results{{a, 1, 15, 5}, {b, 2, 12, 0}});
        const uint32_t c = n.Enter(0, "", 1, 0); // (b left; c on the same port)
        Expect(c != b, "someone new on the port is someone new");
        Expect(!n.Start(4, false, false, true), "the cup goes on without them");
        n.Record(Results{{a, 1, 15, 5}, {c, 2, 12, 0}});
        Expect(n.cup.rows.size() == 3 && n.cup.rows[1].id == c && n.cup.rows[2].id == b && !n.cup.rows[2].here && n.cup.rows[2].Total() == 12,
               "level: who raced comes before who left, whose row stays");
        Expect(n.CanWin(0) && n.CanWin(1) && !n.CanWin(2) && n.CanWinCount() == 2, "who left can't win");
        n.Record(Results{{a, 1, 15, 5}, {c, 12, 0, 0}}); // 60 to 12, one race left (20 at most)
        Expect(n.CanWin(0) && !n.CanWin(1) && n.CanWinCount() == 1, "48 behind with 20 to win");
        Expect(n.Start(8, false, false, true) && n.cup.number == 1 && n.cup.rows.empty(), "other rules: a fresh cup, the same number");
    }
    { // Teams: the coins in the team's total; someone changing teams leaves their points; level: the last race.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        n.Start(2, true, false, true);
        n.Record(Results{{a, 1, 15, 0, 0}, {b, 2, 9, 4, 1}, {c, 3, 5, 0, 0}});
        Expect(n.cup.TeamTotal(0) == 20 && n.cup.TeamTotal(1) == 13 && n.cup.leadTeam == 0 && n.CanWinCount() == 0, "team totals");
        n.Record(Results{{a, 3, 5, 0, 0}, {b, 1, 15, 0, 1}, {c, 2, 9, 0, 1}});
        Expect(n.cup.TeamTotal(0) == 25 && n.cup.TeamTotal(1) == 37 && n.won[0].team == 1 && n.won[0].winners.size() == 2 && n.Find(a)->cups == 0 && n.Find(c)->cups == 1 && n.won[0].Of(a).place == 2 && n.won[0].Of(c).place == 1,
               "the winning team's members each win the cup");
        n.Start(1, true, false, true);
        n.Record(Results{{a, 2, 9, 0, 0}, {b, 1, 9, 0, 1}});
        Expect(n.cup.leadTeam == 1, "teams level: ahead in the last race is listed first");
        Expect(n.cup.teamsLevel && n.won[1].team == cup_score::kBothTeams && n.won[1].winners.size() == 2 && n.Find(a)->cups == 1 && n.Find(b)->cups == 2,
               "teams level: both win the cup");
        n.Start(1, true, true, false);
        n.Record(Results{{a, 1, 0, 0, 1}, {b, 2, 0, 0, 1}});
        Expect(!n.cup.teamsLevel && n.won[2].team == 1 && n.won[2].winners.size() == 2, "nobody on the other team: not level");
    }
    { // A 0-0 battle, then a tied cup: a win for all; the night by cups, then points.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        n.Start(1, true, true, false);
        n.Record(Results{{a, 1, 0, 0, 1}, {b, 2, 0, 0, 0}, {c, 3, 0, 0, 0}});
        Expect(n.cup.teamsLevel && n.won[0].team == cup_score::kBothTeams && n.won[0].winners.size() == 3 && n.Find(a)->cups == 1 && n.Find(b)->cups == 1 &&
                   n.Find(c)->cups == 1, "a 0-0 battle: both teams win");
        n.Start(1, true, true, false);
        n.Record(Results{{a, 1, 5, 0, 1}, {b, 2, 2, 0, 0}, {c, 3, 3, 0, 0}});
        Expect(n.EndNightNow({a, b, c}) && n.won[1].team == cup_score::kBothTeams && n.Find(a)->cups == 2 && n.Find(b)->cups == 2 && n.Find(c)->cups == 2,
               "a tied cup is a win for both teams");
        Expect(n.NightLeaders() == 3 && n.SuddenDeath().size() == 3, "level on cups: points don't decide it, all three race");
        Expect(n.Standing()[0].id == a && n.Standing()[1].id == c && n.Find(a)->points == 5, "the night: level on cups, then points");
    }
    { // A night level on cups and points is a tie: everyone, then only the two in front.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        Expect(Night().NightLeaders() == 0, "no players, no leader");
        n.Start(1, true, true, false);
        n.Record(Results{{a, 1, 0, 0, 1}, {b, 2, 0, 0, 0}, {c, 3, 0, 0, 0}});
        Expect(n.EndNightNow({a, b, c}) && n.NightLeaders() == 3, "every battle 0-0: a tie between all");
        n.Start(1, true, true, false);
        Expect(!n.over && n.cup.number == 1, "a new night");
        n.Record(Results{{a, 1, 4, 0, 1}, {b, 2, 4, 0, 1}, {c, 3, 1, 0, 0}});
        n.EndNightNow({a, b, c});
        Expect(n.NightLeaders() == 2 && n.Standing()[2].id == c, "two level in front, the third not");
    }
    { // Sudden death: the leaders on cups who are here; the race's winner has the night, cups and points as they were.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        const auto cup = [&](uint32_t winner) {
            n.Start(1, false, false, false);
            Results r{{winner, 1, 15, 0}};
            for (const uint32_t id : {a, b, c}) {
                if (id != winner) r.push_back({id, static_cast<int>(r.size()) + 1, 10, 0});
            }
            n.Record(r);
        };
        cup(a), cup(a), cup(c);
        Expect(n.SuddenDeath().empty(), "the night isn't over");
        cup(c); // a 2, c 2, b 0
        Expect(n.EndNightNow({a, b, c}) && n.NightLeaders() == 2 && n.SuddenDeath() == std::vector<uint32_t>{c, a}, "two level on cups race, the third doesn't");
        Expect(n.Standing().size() == 3 && n.Standing()[2].id == b, "until then: the two in front");
        n.RecordSudden(Results{{a, 2, 12, 0}, {c, 1, 15, 0}});
        Expect(n.NightLeaders() == 1 && n.Standing()[0].id == c && n.Standing()[1].id == a && n.SuddenDeath().empty(), "the race's winner has the night");
        Expect(n.Find(a)->points == 50 && n.Find(c)->points == 50 && n.Find(c)->cups == 2 && n.won.size() == 4 && n.cup.rows[0].id == c && n.cup.rows[0].Total() == 15,
               "the race gives no cup and no points");
        n.NewNight();
        Expect(n.sudden.rows.empty() && !n.sudden.Over() && n.NightLeaders() == 3, "a new night");
        cup(b);
        Expect(n.EndNightNow({a, b, c}) && n.NightLeaders() == 1 && n.SuddenDeath().empty(), "one ahead on cups: no race");
    }
    { // A leader who has left: the one still here wins without a race; three level with one gone: the two race.
        for (const int gone : {1, 2, 3}) { // (the last `gone` of the leaders leave)
            Night n;
            const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0), d = n.Enter(0, "", 3, 0);
            n.Start(1, true, false, false); // (a, b and c on red win a cup; the next goes to d alone)
            n.Record(Results{{a, 1, 15, 0, 0}, {b, 2, 9, 0, 0}, {c, 3, 5, 0, 0}, {d, 4, 1, 0, 1}});
            n.Start(1, false, false, false);
            Results r{{d, 1, 15, 0}};
            if (gone < 3) r.push_back({a, 2, 12, 0});
            if (gone < 2) r.push_back({b, 3, 10, 0});
            n.Record(r);
            std::vector<uint32_t> here{d};
            if (gone < 3) here.push_back(a);
            if (gone < 2) here.push_back(b);
            n.EndNightNow(here);
            if (gone == 1) {
                Expect(n.NightLeaders() == 4 && n.SuddenDeath() == std::vector<uint32_t>{d, a, b}, "one of four gone: three race");
                n.RecordSudden(Results{{d, 3, 10, 0}, {a, 2, 12, 0}, {b, 1, 15, 0}});
                Expect(n.Standing()[0].id == b && n.Standing()[2].id == d && n.Standing()[3].id == c, "who left is last of those level");
            } else {
                Expect(gone == 2 ? n.SuddenDeath() == std::vector<uint32_t>{d, a} : n.SuddenDeath().empty(), "two left race; one left doesn't");
                if (gone == 3) Expect(n.NightLeaders() == 1 && n.sudden.Over() && n.Standing()[0].id == d, "the only one here wins the night");
            }
        }
        Night n; // none of the leaders here: the tie stands
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        n.Start(2, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {c, 2, 1, 0}});
        n.Record(Results{{b, 1, 9, 0}, {c, 2, 1, 0}});
        n.Start(2, false, false, false);
        n.Record(Results{{b, 1, 15, 0}, {c, 2, 1, 0}});
        n.Record(Results{{c, 1, 1, 0}});
        n.Start(1, true, false, false);
        n.Record(Results{{a, 1, 9, 0, 0}, {b, 2, 9, 0, 0}, {c, 3, 1, 0, 1}});
        Expect(n.EndNightNow({c}) && n.Find(a)->cups == 2 && n.Find(b)->cups == 2 && n.Find(c)->cups == 0 && n.NightLeaders() == 2 && n.SuddenDeath().empty() && !n.sudden.Over(),
               "none of them here: the tie stands, no race");
    }
    { // Rules changed in the middle of a cup: it would start over; put back, it goes on with its points.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0);
        Expect(!n.UnderWay() && !n.GoesOn(4, false, false), "no cup yet: nothing to lose");
        n.Start(4, false, false, true);
        Expect(!n.UnderWay(), "no race done: nothing to lose");
        n.Record(Results{{a, 1, 15, 2}});
        Expect(n.UnderWay() && n.GoesOn(4, false, false), "the same rules");
        Expect(!n.GoesOn(8, false, false) && !n.GoesOn(4, true, false) && !n.GoesOn(4, true, true), "other races or mode: over again");
        Expect(n.GoesOn(4, false, false) && !n.Start(4, false, false, false) && n.cup.race == 1 && n.cup.rows[0].Total() == 17 && n.cup.coins,
               "put back: the cup goes on, points, coins and all");
        Expect(n.Start(8, false, false, true) && n.cup.number == 1 && n.cup.rows.empty(), "left changed: cup 1 over again");
        n.Start(1, false, false, true);
        n.Record(Results{{a, 1, 15, 0}});
        Expect(!n.UnderWay(), "a cup that is over has nothing to lose");
    }
    { // Someone leaves and another takes their number: only the one playing has it (the tables' P-tags).
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "Ann", 1, 1), c = n.Enter(0, "", 2, 2);
        n.Start(2, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}, {c, 3, 10, 0}});
        Expect(n.Playing(a) && n.Playing(b) && n.Playing(c), "everyone has their number");
        n.Enter(c, "", 1, 2); // (Ann left: player 3 is player 2 now)
        n.Record(Results{{a, 1, 15, 0}, {c, 2, 12, 0}});
        Expect(n.cup.Over() && n.Playing(c) && !n.Playing(b) && n.Find(b)->port == n.Find(c)->port, "left in the middle of a cup: no number at its end");
        n.Start(1, false, false, false);
        Expect(!n.Playing(a), "nobody has raced in this cup");
        n.Record(Results{{a, 1, 15, 0}, {c, 2, 12, 0}});
        Expect(n.EndNightNow({a, c}) && n.Playing(a) && !n.Playing(b) && n.Find(b)->points == 12 && n.Find(b)->tag == "Ann", "not in the last cup at all: no number, their name and points stay");
        const uint32_t back = n.Enter(0, "Ann", 2, 1);
        n.Start(1, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {c, 2, 12, 0}, {back, 3, 10, 0}});
        Expect(back == b && n.Playing(b), "back: a number again");
    }
    { // The night's table: everyone playing, with nothing too; who left only with something.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 1), c = n.Enter(0, "", 2, 2), d = n.Enter(0, "", 3, 3);
        n.Start(1, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}, {c, 3, 0, 0}, {d, 4, 0, 0}});
        n.Start(1, false, false, false);
        n.Record(Results{{a, 1, 15, 0}, {c, 2, 0, 0}});
        Expect(n.EndNightNow({a, c}) && n.Listed(*n.Find(c)), "still playing, no points and no cups: listed");
        Expect(n.Listed(*n.Find(b)) && !n.Listed(*n.Find(d)), "left: listed with points, not without");
        std::vector<int> rows; // (12 playing, the last with nothing, and 6 who left among them (below 0): 16 fit)
        for (int i = 0; i < 18; ++i) rows.push_back(i % 3 == 1 ? -i : i);
        Trim(rows, 16, [](int r) { return r < 0; });
        Expect(rows.size() == 16 && rows.back() == 17 && std::count_if(rows.begin(), rows.end(), [](int r) { return r >= 0; }) == 12 &&
                   std::find(rows.begin(), rows.end(), -10) != rows.end() && std::find(rows.begin(), rows.end(), -13) == rows.end(),
               "too many rows: who left goes, the lowest first");
    }
    { // Every race of the cup, by player.
        Night n;
        const auto row = [&](uint32_t id) {
            for (const Row& r : n.cup.rows) {
                if (r.id == id) return r;
            }
            return Row{};
        };
        const auto is = [&](uint32_t id, size_t race, bool in, int place, int points, int coins) {
            const Row r = row(id);
            return race < r.races.size() && r.races[race].in == in && r.races[race].place == place && r.races[race].points == points && r.races[race].coins == coins;
        };
        const uint32_t alex = n.Enter(0, "Alex", 0, 8), sam = n.Enter(0, "Sam", 1, 9);
        n.Start(6, false, false, true);
        n.Record(Results{{alex, 1, 15, 2}, {sam, 2, 12, 9}}, 8);
        Expect(is(alex, 0, true, 1, 15, 2) && is(sam, 0, true, 2, 12, 5) && n.cup.courses == std::vector<int>{8}, "history: a race");
        // Sam leaves and the name is deleted; a guest joins for race 2; Alex takes the name Sam.
        const uint32_t guest = n.Enter(0, "", 1, 3);
        n.Record(Results{{alex, 2, 12, 0}, {guest, 1, 15, 1}}, 1);
        Expect(is(sam, 1, false, 0, 0, 0) && !row(sam).here && is(sam, 0, true, 2, 12, 5), "history: who left keeps their race, and has none after");
        Expect(is(guest, 0, false, 0, 0, 0) && is(guest, 1, true, 1, 15, 1), "history: who joined later has none before, not a zero");
        n.Rename("Alex", "Sam");
        Expect(n.Enter(alex, "Sam", 0, 8) == alex && n.Find(sam)->renamedOver, "history: renamed over who left");
        n.Record(Results{{n.Enter(0, "Sam", 0, 8), 3, 10, 0}, {n.Enter(guest, "", 1, 3), 1, 15, 0}});
        Expect(is(alex, 0, true, 1, 15, 2) && is(alex, 2, true, 3, 10, 0) && is(sam, 2, false, 0, 0, 0), "history: follows the player through a rename");
        // The first Sam is back under the old name once it's free again, and the guest names themself. A last place is a
        // race too, with no points.
        n.Rename("Sam", "Lex");
        n.Record(Results{{n.Enter(0, "Sam", 4, 9), 12, 0, 0}, {n.Enter(guest, "Kim", 1, 3), 1, 15, 0}});
        Expect(is(sam, 3, true, 12, 0, 0) && is(sam, 0, true, 2, 12, 5) && is(sam, 2, false, 0, 0, 0), "history: back again, the gap stays");
        Expect(is(guest, 3, true, 1, 15, 0) && is(guest, 0, false, 0, 0, 0) && is(alex, 3, false, 0, 0, 0), "history: a guest who took a name");
        bool whole = n.cup.courses == std::vector<int>{8, 1, -1, -1};
        for (const Row& r : n.cup.rows) {
            int sum = 0;
            for (const Past& p : r.races) sum += p.points + p.coins;
            whole = whole && r.races.size() == 4 && sum == r.Total();
        }
        Expect(whole, "history: as many as the cup's races, and they add up to the total");
        // The table between races: what each row says the race added, with its coins, is what its total grew by; a team's too.
        for (const bool coins : {true, false}) {
            Night t;
            t.Start(6, true, true, coins);
            Results results;
            for (uint32_t p = 0; p < 12; ++p) results.push_back({t.Enter(0, "", p, p), static_cast<int>(p) + 1, 15 - static_cast<int>(p), static_cast<int>(p) % 8, static_cast<int>(p) % 2});
            std::vector<std::pair<uint32_t, int>> before;
            std::array<int, 2> teams{};
            bool adds = true;
            for (int race = 0; race < 6; ++race) {
                t.Record(results);
                std::array<int, 2> sum{};
                for (const Row& r : t.cup.rows) {
                    int was = 0;
                    for (const auto& [id, total] : before) was = id == r.id ? total : was;
                    adds = adds && was + r.LastTotal() == r.Total() && (coins || r.LastTotal() == r.lastPoints);
                    sum[static_cast<size_t>(r.team)] += r.LastTotal();
                }
                before.clear();
                for (const Row& r : t.cup.rows) before.push_back({r.id, r.Total()});
                for (int k = 0; k < 2; ++k) {
                    adds = adds && sum[static_cast<size_t>(k)] == t.cup.TeamLastTotal(k) && teams[static_cast<size_t>(k)] + t.cup.TeamLastTotal(k) == t.cup.TeamTotal(k);
                    teams[static_cast<size_t>(k)] = t.cup.TeamTotal(k);
                }
            }
            Expect(adds, "table: each row's race adds up to its total, the teams' to theirs");
        }
        // The cards: after every race of a cup of any length, each player's newest five races, and up to five they add up to the total
        // under them; the total is the whole cup's.
        for (const bool coins : {true, false}) {
            for (int length = 1; length <= 12; ++length) {
                Night c;
                c.Start(length, false, false, coins);
                const uint32_t a = c.Enter(0, "A", 0, 0), b = c.Enter(0, "B", 1, 1);
                uint32_t late = 0;
                bool adds = true, fits = true, limit = true, plain = true;
                for (int race = 1; race <= length; ++race) {
                    Results results{{a, race % 12 + 1, 15 - race, 9}}; // (9 coins picked up: 5 count)
                    if (race % 3 != 0) results.push_back({b, 12, 0, race % 6}); // (B misses every third)
                    if (race == 2) late = c.Enter(0, "", 2, 2);
                    if (late != 0) results.push_back({late, 2, 12, 1});
                    c.Record(results, race);
                    for (const Row& r : c.cup.rows) {
                        const std::vector<CardLine> lines = CardLines(r, race, 5);
                        int sum = 0, next = race - 1; // (the newest first)
                        for (const CardLine& l : lines) {
                            sum += l.past.Total();
                            fits = fits && l.race == next--;
                            limit = limit && (r.id != a || l.past.Total() == 15 - (l.race + 1) + (coins ? 5 : 0));
                            plain = plain && (coins || l.past.coins == 0);
                        }
                        int whole = 0;
                        for (const Past& p : r.races) whole += p.Total();
                        adds = adds && whole == r.Total() && (race > 5 || sum == whole);
                        fits = fits && static_cast<int>(lines.size()) == std::min(race, 5);
                    }
                }
                Expect(adds, "cards: up to five races add up to the total, which is always the whole cup's");
                Expect(fits, "cards: the newest five races done, the newest first");
                Expect(limit && plain, "cards: a race's points are its place's and up to 5 coins; none with the twist off");
            }
        }
        Expect(n.AsCards(), "cards: three players");
        n.Start(4, true, false, false); // (other rules: a new cup)
        n.Record(Results{{alex, 1, 15, 0}});
        Expect(row(alex).races.size() == 1 && n.cup.courses.size() == 1, "history: a new cup starts empty");
        Expect(!n.AsCards(), "cards: not for teams");
        Night many;
        Results five;
        for (uint32_t p = 0; p < 5; ++p) five.push_back({many.Enter(0, "", p, 0), static_cast<int>(p) + 1, 10, 0});
        many.Start(1, false, false, false);
        many.Record(five);
        Expect(many.cup.Over() && !many.AsCards(), "cards: not for five");
    }
    { // Ending early: a cup counts as it stands, for as many races as it had.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0), c = n.Enter(0, "", 2, 0);
        const std::vector<uint32_t> all{a, b, c};
        n.Start(4, false, false, true);
        Expect(!n.EndCupNow(all) && !n.CanEndNight() && !n.EndNightNow(all), "early: nothing to end before the first race");
        n.Record(Results{{a, 1, 15, 2}, {b, 2, 12, 0}, {c, 3, 10, 0}});
        n.Record(Results{{b, 1, 15, 0}, {a, 2, 12, 0}, {c, 3, 10, 0}});
        Expect(!n.CanEndNight(), "early: a cup under way ends first");
        Expect(n.EndCupNow({b, c}) && n.cup.Over() && n.cup.length == 2 && !n.over && n.won.back().winners == std::vector<uint32_t>{a} && n.Find(a)->cups == 1 && n.Find(b)->points == 27,
               "early: the leader wins the cup, here or not");
        Expect(!n.Playing(a) && n.Playing(b), "early: who left on Join isn't here");
        // The next cup begun, nobody raced yet: the night ends on the last one.
        n.Start(4, false, false, true);
        Expect(n.cup.number == 2 && n.CanEndNight(), "early: a cup nobody raced in is dropped");
        Night level = n;
        Expect(n.EndNightNow(all) && n.over && n.cup.number == 1 && n.won.size() == 1 && n.NightLeaders() == 1 && n.Standing()[0].id == a && n.Find(a)->cups == 1, "early: the night as it stands");
        Expect(!n.EndNightNow(all), "early: a night ends once");
        // Level on cups: sudden death, or a tie.
        level.Record(Results{{b, 1, 15, 0}, {a, 2, 12, 0}, {c, 3, 10, 0}});
        level.EndCupNow(all);
        Expect(level.EndNightNow(all) && level.SuddenDeath() == std::vector<uint32_t>{b, a}, "early: level on cups, the two race");
        Night one = level;
        level.EndAsTie();
        Expect(level.over && level.SuddenDeath().empty() && level.NightLeaders() == 2, "early: or they leave it a tie");
        level.Settle();
        Expect(level.NightLeaders() == 2, "early: the tie stands");
        level.NewNight();
        Expect(!level.tie && level.players.size() == 3 && !level.CanEndNight(), "early: a new night starts clean");
        one.RecordSudden(Results{{a, 1, 15, 0}, {b, 2, 12, 0}});
        Expect(one.NightLeaders() == 1 && one.Standing()[0].id == a, "early: sudden death settles it");
    }
    { // Level at the end of the night with one of them gone: the other has it.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0);
        n.Start(1, false, false, false), n.Record(Results{{a, 1, 15, 0}, {b, 2, 12, 0}});
        n.Start(4, false, false, false);
        n.Record(Results{{b, 1, 15, 0}, {a, 2, 12, 0}});
        Expect(n.EndCupNow({a, b}) && !n.over && n.Find(b)->cups == 1, "early: a cup ended early leaves the night open");
        Night gone = n;
        Expect(n.EndNightNow({a, b}) && n.SuddenDeath().size() == 2, "early: level, both here: they race");
        Expect(gone.EndNightNow({a}) && gone.NightLeaders() == 1 && gone.Standing()[0].id == a, "early: level, one of them gone: the other's night");
    }
    { // The last race's VR is on the row, and not kept for someone who sat a race out.
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 1, 0);
        n.Start(4, false, false, false);
        Result x{a, 1, 15, 0};
        x.vr = 5130, x.vrChange = 130, x.vrMoved = true;
        n.Record({x, Result{b, 2, 12, 0}});
        const auto row = [&](uint32_t id) { return *std::find_if(n.cup.rows.begin(), n.cup.rows.end(), [&](const Row& r) { return r.id == id; }); };
        Expect(row(a).vr == 5130 && row(a).vrChange == 130 && row(a).vrMoved && row(b).vr < 0, "vr: a name's on its row, a guest has none");
        n.Record({Result{b, 1, 15, 0}});
        Expect(row(a).vr < 0, "vr: none for a race they weren't in");
    }
    { // two linked games: game 2's night goes along with game 1's (Follow)
        Night n;
        const uint32_t a = n.Enter(0, "", 0, 0), b = n.Enter(0, "", 6, 0);
        const std::vector<uint32_t> here{a, b};
        const auto race = [&] { n.Record({Result{a, 1, 15, 0}, Result{b, 2, 12, 0}}); };
        Expect(n.Follow(1, 0, 4, false, false, true, here) && n.cup.number == 1 && n.cup.length == 4 && n.cup.race == 0 && n.cup.coins, "follow: the first race");
        race();
        Expect(n.Follow(1, 1, 4, false, false, true, here) && n.cup.race == 1 && n.cup.rows[0].points == 15, "follow: the cup goes on");
        race();
        Expect(n.Follow(2, 0, 2, true, false, false, here) && n.won.size() == 1 && n.Find(a)->cups == 1 && n.cup.number == 2 && n.cup.race == 0 && n.cup.teams, "follow: game 1 ended the cup early");
        race();
        Expect(n.Follow(2, 0, 4, false, false, false, here) && n.won.size() == 1 && n.cup.number == 2 && n.cup.race == 0 && n.cup.rows.empty(), "follow: other rules, the cup starts over");
        race();
        Expect(!n.Follow(2, 3, 4, false, false, false, here) && n.cup.race == 0 && n.cup.number == 2, "follow: not at the same race");
        Expect(n.Follow(1, 0, 4, false, false, false, here) && n.won.empty() && n.Find(a)->cups == 0 && n.cup.number == 1, "follow: a new night");
    }
    { // Two linked games, one closed and started again (race_link_night.h): the whole night comes over, and both go on the same.
        using namespace race_link_night;
        Night n;
        const uint32_t ann = n.Enter(0, "Ann", 0, 3), guest = n.Enter(0, "", 1, 4), zoe = n.Enter(0, "", 2, 5);
        for (Player& p : n.players) p.elsewhere = p.id == zoe ? "Zoe" : "";
        const auto race = [&](Night& x, uint32_t first, uint32_t second, uint32_t third) {
            x.Start(2, false, false, true);
            Result cpu{CpuId(5), 4, 8};
            cpu.cpu = 7;
            x.Record({{first, 1, 15, 2}, {second, 2, 12, 0}, {third, 3, 10, 5}, cpu}, 8);
        };
        race(n, ann, zoe, guest), race(n, ann, zoe, guest), race(n, zoe, ann, guest);
        Pack out;
        NightFields::Of(out, n);
        Night back;
        Pack in(out.bytes);
        NightFields::Of(in, back);
        Expect(in.Done() && back.cup.number == 2 && back.cup.race == 1 && back.won.size() == 1 && back.Find(ann)->cups == 1 && back.cup.rows.size() == 3 && back.cup.cpus.size() == 1 &&
                   back.cup.cpus[0].cpu == 7 && back.cup.courses == n.cup.courses, "a night as bytes: the same night");
        OtherSide(back);
        Expect(back.Enter(0, "Zoe", 0, 5) == zoe && back.Find(ann)->tag.empty() && back.Find(ann)->elsewhere == "Ann" && back.Enter(guest, "", 1, 4) == guest, "everyone is who they were, seen from the other game");
        Expect(back.Enter(0, "New", 3, 1) == 4, "someone new gets the next number");
        race(n, guest, zoe, ann), race(back, guest, zoe, ann);
        Expect(back.won.size() == 2 && back.won[1].winners == n.won[1].winners && back.Find(zoe)->points == n.Find(zoe)->points, "and the cup ends the same in both");
        for (size_t cut = 0; cut < out.bytes.size(); ++cut) { // (half a night, and a broken one: refused or harmless, never read past its end)
            Night bad;
            Pack half(std::vector<uint8_t>(out.bytes.begin(), out.bytes.begin() + static_cast<std::ptrdiff_t>(cut)));
            NightFields::Of(half, bad);
            Expect(!half.Done(), "half a night is refused");
            for (const uint8_t flip : {0x01, 0x40, 0x80, 0xFF}) {
                std::vector<uint8_t> broken = out.bytes;
                broken[cut] ^= flip;
                Night odd;
                Pack p(broken);
                NightFields::Of(p, odd);
                if (!p.Done()) continue;
                Expect(odd.cup.race <= odd.cup.length && odd.players.size() <= 64, "a broken night keeps its bounds");
            }
        }
        // Who hands over: both games say the same from the same two standings.
        const auto pair = [&](Standing a, Standing b, Step game1, Step game2, const char* what) { Expect(Next(a, b, 0) == game1 && Next(b, a, 1) == game2, what); };
        const Standing fresh{3, 1, 0, 0, 0, 0, 0, 0}, going{3, 1, 1, 1, 1, 1, 5, 0};
        pair(going, fresh, Step::kGive, Step::kTake, "game 2 was started again");
        pair(fresh, going, Step::kTake, Step::kGive, "game 1 was started again");
        pair(going, going, Step::kGive, Step::kTake, "both raced on as far: game 1's");
        Standing behind = going, took = going, early = going, before = going;
        behind.race = 0, behind.number = 9, took.number = 9, took.taken = 5, early.gate = 0, before.plan = 2;
        pair(behind, going, Step::kTake, Step::kGive, "the one that got further");
        pair(going, took, Step::kGoOn, Step::kGoOn, "taken over by game 2");
        pair(took, going, Step::kGoOn, Step::kGoOn, "taken over by game 1: it doesn't hand it back");
        Expect(Next(going, early, 0) == Step::kWait && Next(going, before, 0) == Step::kWait, "not ready yet, or about the race before");
        pair({3, 0, 1, 0, 1, 1, 5, 0}, {3, 1, 1, 0, 2, 0, 9, 0}, Step::kGoOn, Step::kGoOn, "never apart: nothing to hand over");
        pair({3, 1, 0, 1, 2, 0, 0, 0}, {3, 1, 0, 0, 0, 0, 0, 0}, Step::kGoOn, Step::kGoOn, "no race together yet: each its own night, as before");
    }
    for (uint32_t before = 0; before <= 5; ++before) {
        uint32_t seen = 0;
        for (uint32_t r = 0; r < 40; ++r) seen |= 1u << PickTwist(r, before);
        Expect(seen == (before == 0 ? 0x3Eu : 0x3Eu & ~(1u << before)), "a random twist, never the last cup's");
    }
    std::printf(failures == 0 ? "cup scores: all clear\n" : "cup scores: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
