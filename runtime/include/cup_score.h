// Cups and the night (doc 115): the points and coins of each player, race by race, who can still win, who won. Plain
// numbers, no game and no drawing, so tests/cup_score_tests.cpp can check it. Kept in memory only: the night ends when
// the game closes.
//
// A cup is as many races as the Races row says. A player is a name tag, or a guest from joining to leaving (`Entrant`
// ids). CPU racers have rows of their own (`Cup::cpus`): their points count for their team and they are listed with everyone
// else (`Cup::Table`). What only people have: coins, the night's cups and points, sudden death. Who gets a cup for the night
// when a CPU is ahead is WinnersForTheNight's, the one place for it.
// Teams (team VS, battle): the team's total is the sum of its members' in each race, so changing teams between races
// moves nobody's old points; the cup goes to every member of the winning team.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace cup_score {

constexpr int kWinPoints = 15; // the game's 1st place, whatever the number of racers
constexpr int kRaceCoins = 5;  // the most coins of a race (cup_twist.h kMaxCoins)

// One player's race, as it ended.
struct Result {
    uint32_t id = 0;
    int place = 0; // 1 first
    int points = 0, coins = 0;
    int team = 0;  // 0 red, 1 blue
    int cpu = -1;  // a CPU: its character (`id` then is CpuId's)
    int vr = -1, vrChange = 0; // their VR after it (-1: a guest, a CPU, a battle) and what it moved it by
    bool vrMoved = false;      // (it counted for VR)
};
// A CPU in a cup, by its racer's place in the race (0-11): it keeps it, and its character, from race to race.
constexpr uint32_t kCpuId = 0x80000000u;
constexpr uint32_t CpuId(uint32_t racer) { return kCpuId | racer; }
// One race of the cup in a player's row. `in` false: they weren't in it (joined later, or left), which is not a zero.
struct Past {
    bool in = false;
    int place = 0, points = 0, coins = 0;
    int Total() const { return points + coins; }
};
struct Row {
    uint32_t id = 0;
    int points = 0, coins = 0;         // the cup's
    int lastPoints = 0, lastCoins = 0; // the last race's
    int place = 0;                     // in the last race (0: not in it)
    int team = 0;
    bool here = true;                  // in the last race (false: left)
    std::vector<Past> races{};         // the cup's, one each (as many as Cup::race)
    int cpu = -1;                      // a CPU's: its character, as last raced
    int vr = -1, vrChange = 0;         // the last race's (Result)
    bool vrMoved = false;
    int Total() const { return points + coins; }
    int LastTotal() const { return lastPoints + lastCoins; } // (what the last race added)
};
// What a player's card shows of the cup (doc 119): the newest races done, a line each, the newest first, `most` at most; older ones
// aren't shown (the user, Dec 25). Up to `most` races they add up to the row's Total(), which always counts the whole cup.
struct CardLine {
    int race = 0; // (from 0)
    Past past{};
};
inline std::vector<CardLine> CardLines(const Row& row, int done, int most) {
    std::vector<CardLine> lines;
    for (int r = done - 1; r >= std::max(0, done - most); --r) {
        lines.push_back({r, r < static_cast<int>(row.races.size()) ? row.races[static_cast<size_t>(r)] : Past{}});
    }
    return lines;
}
struct Player { // the night's
    uint32_t id = 0;
    std::string tag; // empty: a guest
    std::string elsewhere; // another linked game's (doc 130): the name they have there, for the tables only
    uint32_t port = 0, card = 0; // their colour and face, as last raced
    int cups = 0, points = 0;
    bool renamedOver = false;    // someone else took this (deleted) name: not who the name brings back
};
struct Finish { // a player's in one cup of the night
    uint32_t id = 0;
    int place = 0, points = 0; // (among the people, each winner 1st; a team cup's by team. 0: they left before its end)
};
struct Won {
    int number = 0;
    std::vector<uint32_t> winners; // (a team's: each of them)
    int team = -1; // 0, 1; kBothTeams: they ended level; -1: no teams
    std::vector<Finish> finishes = {}; // everyone's who was in it
    Finish Of(uint32_t id) const {
        for (const Finish& f : finishes) {
            if (f.id == id) return f;
        }
        return {};
    }
    bool WonBy(uint32_t id) const { return std::find(winners.begin(), winners.end(), id) != winners.end(); }
};
constexpr int kBothTeams = 2;

struct Cup {
    int number = 0, length = 4, race = 0; // races done
    bool teams = false, battle = false, coins = false;
    std::vector<Row> rows; // the players', best first
    std::vector<Row> cpus; // the CPUs' in the race, the same
    std::vector<int> courses; // of the races done (-1: not known)
    std::array<int, 2> teamPoints{}, teamCoins{}, teamLastPoints{}, teamLastCoins{};
    int leadTeam = 0;       // (level: the one listed first)
    bool teamsLevel = false; // both have players here and the same total
    // Everyone, best first (level: who was ahead in the last race; someone who wasn't in it comes after).
    std::vector<const Row*> Table() const {
        std::vector<const Row*> all;
        for (const std::vector<Row>* list : {&rows, &cpus}) {
            for (const Row& r : *list) all.push_back(&r);
        }
        std::stable_sort(all.begin(), all.end(), [](const Row* a, const Row* b) { return Ahead(*a, *b); });
        return all;
    }
    static bool Ahead(const Row& a, const Row& b) {
        if (a.Total() != b.Total()) return a.Total() > b.Total();
        return (a.place == 0 ? 99 : a.place) < (b.place == 0 ? 99 : b.place);
    }
    bool Running() const { return number > 0 && race < length; }
    bool Over() const { return number > 0 && race >= length; }
    int TeamLastTotal(int t) const { return teamLastPoints[static_cast<size_t>(t)] + teamLastCoins[static_cast<size_t>(t)]; }
    int TeamTotal(int t) const { return teamPoints[static_cast<size_t>(t)] + teamCoins[static_cast<size_t>(t)]; }
};

// A table with more rows than fit: those `left` says have left go, from the bottom; the others stay.
template <typename Row, typename Left>
void Trim(std::vector<Row>& rows, size_t most, Left left) {
    for (size_t i = rows.size(); i-- > 0 && rows.size() > most;) {
        if (left(rows[i])) rows.erase(rows.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

class Night {
public:
    Cup cup;
    std::vector<Player> players;
    std::vector<Won> won;
    bool over = false; // ended (EndNightNow)
    // Sudden death (the user, Dec 23): level on cups at the end, the leaders who are still here race each other once, and
    // the first over the line wins the night. A record of its own: neither cups nor points come from it. Its rows best
    // first; with only one leader still here, that one alone and no race.
    Cup sudden;

    bool tie = false; // ended early and level on cups, and they chose to leave it at that: no sudden death

    // Ending early (doc 119, the user, Dec 25). `here`: who is in now; someone who left on Join since the last race isn't.
    // A cup with a race done ends as it stands, for as many races as it had: its leader wins it.
    bool EndCupNow(const std::vector<uint32_t>& here) {
        if (!UnderWay()) return false;
        OnlyHere(here);
        cup.length = cup.race;
        End();
        return true;
    }
    // The night ends between two cups, by hand: as many cups as people like, each counts once. A cup nobody has raced in is dropped.
    bool CanEndNight() const { return !over && !won.empty() && !UnderWay(); }
    bool EndNightNow(const std::vector<uint32_t>& here) {
        if (!CanEndNight()) return false;
        if (cup.race == 0) cup = m_lastCup;
        OnlyHere(here);
        over = true;
        Settle();
        return true;
    }
    void EndAsTie() { tie = over && NightLeaders() > 1; }

    // A name tag got a new name: its player keeps everything. Someone who left tonight and whose name was deleted may have
    // been called that: they keep their own row, and aren't who the name means (until it is renamed again).
    void Rename(const std::string& from, const std::string& to) {
        if (from == to || from.empty() || to.empty()) return;
        for (Player& x : players) {
            if (x.tag == to) x.renamedOver = true;
            else if (x.tag == from && !x.renamedOver) x.tag = to;
            else if (x.tag == from) x.renamedOver = false;
        }
    }
    // The player on a port: their tag's, else the guest `guest` (0: a new one). Returns their id.
    uint32_t Enter(uint32_t guest, const std::string& tag, uint32_t port, uint32_t card) {
        Player* p = nullptr;
        for (Player& x : players) {
            if (!tag.empty() && x.tag == tag && !x.renamedOver) p = &x;
        }
        if (p == nullptr) {
            for (Player& x : players) {
                if (guest != 0 && x.id == guest && x.tag.empty()) p = &x; // (a guest who has named themself keeps their points)
            }
        }
        if (p == nullptr) {
            players.push_back({});
            p = &players.back();
            p->id = ++m_lastId;
        }
        if (!tag.empty()) p->tag = tag;
        p->port = port;
        p->card = card;
        return p->id;
    }
    const Player* Find(uint32_t id) const {
        for (const Player& p : players) {
            if (p.id == id) return &p;
        }
        return nullptr;
    }
    // In the last race: their number is still theirs. Someone who left may have had it taken by another.
    bool Playing(uint32_t id) const {
        for (const Row& r : cup.rows) {
            if (r.id == id) return r.here;
        }
        return false;
    }
    // In the night's table: everyone still playing, with nothing scored too; someone who left only with points or a cup.
    bool Listed(const Player& p) const { return p.points != 0 || p.cups != 0 || Playing(p.id); }
    // The standings and the ends as a card each (doc 119): up to four players, nobody who left past them, no teams (their
    // totals are the table's), no CPUs (they are in the table too).
    static constexpr size_t kCards = 4;
    bool AsCards() const {
        if (over) return static_cast<size_t>(std::count_if(players.begin(), players.end(), [&](const Player& p) { return Listed(p); })) <= kCards;
        return !cup.teams && cup.cpus.empty() && !cup.rows.empty() && cup.rows.size() <= kCards;
    }
    // A cup with a race done goes on under these rules; if not, it starts over (its points are lost: Join and the Rules
    // page say so while the picks stand).
    bool UnderWay() const { return cup.Running() && cup.race > 0; }
    bool GoesOn(int length, bool teams, bool battle) const {
        return UnderWay() && cup.length == length && cup.teams == teams && cup.battle == battle;
    }
    // The cup a race about to start belongs to: the one running, or a new one (other rules: the unfinished cup is dropped
    // and its number used again).
    bool Start(int length, bool teams, bool battle, bool coins) {
        if (GoesOn(length, teams, battle)) return false;
        if (over) NewNight();
        const int number = cup.Over() || cup.number == 0 ? cup.number + 1 : cup.number;
        cup = {};
        cup.number = number;
        cup.length = std::max(length, 1);
        cup.teams = teams;
        cup.battle = battle;
        cup.coins = coins;
        return true;
    }

    // Two linked games: the cup of the race to come as game 1 has it, `number` with `race` races done. Game 1's leader alone
    // ends cups and nights: what they did since the last race is done here too. False: this night isn't at the same race (the
    // cup then starts over, here and, told the same, in game 1).
    bool Follow(int number, int race, int length, bool teams, bool battle, bool coins, const std::vector<uint32_t>& here) {
        if (race > 0 && cup.number == number && cup.race == race && GoesOn(length, teams, battle)) return true;
        if (race == 0 && number == 1 && (over || !won.empty())) NewNight();
        else if (race == 0 && number == cup.number + 1 && UnderWay()) EndCupNow(here);
        StartOver(number, length, teams, battle, coins);
        return race == 0;
    }
    void StartOver(int number, int length, bool teams, bool battle, bool coins) {
        cup = {};
        cup.number = number;
        Start(length, teams, battle, coins);
        cup.number = number;
    }

    void Record(const std::vector<Result>& results, int course = -1) {
        if (!cup.Running()) return;
        ++cup.race;
        cup.courses.push_back(course);
        for (std::vector<Row>* list : {&cup.rows, &cup.cpus}) {
            for (Row& r : *list) {
                r.here = false;
                r.place = r.lastPoints = r.lastCoins = 0;
                r.vr = -1;
                r.races.resize(static_cast<size_t>(cup.race));
            }
        }
        cup.teamLastPoints = cup.teamLastCoins = {};
        int best[2] = {99, 99};
        for (const Result& x : results) {
            Row* row = nullptr;
            std::vector<Row>& list = x.cpu >= 0 ? cup.cpus : cup.rows;
            for (Row& r : list) {
                if (r.id == x.id) row = &r;
            }
            if (row == nullptr) {
                list.push_back({});
                row = &list.back();
                row->id = x.id;
                row->races.resize(static_cast<size_t>(cup.race)); // (the races before they joined: not in them)
            }
            row->here = true;
            row->cpu = x.cpu;
            row->place = x.place;
            row->team = x.team & 1;
            row->lastPoints = x.points;
            row->lastCoins = cup.coins && x.cpu < 0 ? std::clamp(x.coins, 0, kRaceCoins) : 0;
            row->vr = x.vr;
            row->vrChange = x.vrChange;
            row->vrMoved = x.vrMoved;
            row->points += row->lastPoints;
            row->coins += row->lastCoins;
            row->races.back() = {true, row->place, row->lastPoints, row->lastCoins};
            const size_t t = static_cast<size_t>(row->team);
            cup.teamLastPoints[t] += row->lastPoints;
            cup.teamLastCoins[t] += row->lastCoins;
            best[t] = std::min(best[t], x.place);
        }
        for (size_t t = 0; t < 2; ++t) {
            cup.teamPoints[t] += cup.teamLastPoints[t];
            cup.teamCoins[t] += cup.teamLastCoins[t];
        }
        cup.leadTeam = cup.TeamTotal(1) != cup.TeamTotal(0) ? (cup.TeamTotal(1) > cup.TeamTotal(0) ? 1 : 0) : (best[1] < best[0] ? 1 : 0);
        cup.teamsLevel = cup.teams && best[0] < 99 && best[1] < 99 && cup.TeamTotal(0) == cup.TeamTotal(1);
        for (std::vector<Row>* list : {&cup.rows, &cup.cpus}) std::stable_sort(list->begin(), list->end(), Cup::Ahead);
        if (cup.race >= cup.length) End();
    }

    int RacesLeft() const { return std::max(cup.length - cup.race, 0); }
    // A row of the table can still win: everything from here on, the leader nothing more. (Teams aren't worked out.)
    bool CanWin(size_t row) const {
        const std::vector<const Row*> all = cup.Table();
        if (row >= all.size() || cup.teams || cup.battle || !all[row]->here) return false;
        return all[0]->Total() - all[row]->Total() <= RacesLeft() * (kWinPoints + (cup.coins ? kRaceCoins : 0));
    }
    int CanWinCount() const {
        int n = 0;
        for (size_t i = 0; i < cup.rows.size() + cup.cpus.size(); ++i) n += CanWin(i) ? 1 : 0;
        return n;
    }
    // The rows with the most coins of the cup, all that are level, in the cup's order (none when nobody has any).
    std::vector<size_t> MostCoins() const {
        std::vector<size_t> most;
        for (size_t i = 0; i < cup.rows.size(); ++i) {
            const int best = most.empty() ? 1 : cup.rows[most[0]].coins;
            if (cup.rows[i].coins > best) most.clear();
            if (cup.rows[i].coins >= best) most.push_back(i);
        }
        return most;
    }
    // The night so far, best first: cups won, then the sudden death race, then points, then the last
    // cup's order. (Points order the table only: level on cups is settled by the race.)
    std::vector<Player> Standing() const {
        std::vector<Player> all = players;
        const auto at = [](const Cup& c, uint32_t id) {
            for (size_t i = 0; i < c.rows.size(); ++i) {
                if (c.rows[i].id == id) return i;
            }
            return c.rows.size();
        };
        std::stable_sort(all.begin(), all.end(), [&](const Player& a, const Player& b) {
            if (a.cups != b.cups) return a.cups > b.cups;
            if (at(sudden, a.id) != at(sudden, b.id)) return at(sudden, a.id) < at(sudden, b.id);
            if (a.points != b.points) return a.points > b.points;
            return at(cup, a.id) < at(cup, b.id);
        });
        return all;
    }
    // How many lead the night: 1 is its winner. More: level on cups, sudden death still to come, or nobody of them is here
    // to race (then the tie stands).
    int NightLeaders() const {
        const std::vector<Player> all = Standing();
        if (sudden.Over()) return 1;
        int n = 0;
        for (const Player& p : all) n += p.cups == all[0].cups ? 1 : 0;
        return n;
    }
    // The night over and level on cups, one of them still here: theirs, without a race.
    void Settle() {
        const std::vector<uint32_t> here = LeadersHere();
        if (here.size() == 1 && NightLeaders() > 1) RecordSudden({{here[0], 1, 0, 0, 0}});
    }
    // Who races in sudden death, in the last cup's order: the leaders who were in the last race. Empty: none to race.
    std::vector<uint32_t> SuddenDeath() const {
        const std::vector<uint32_t> ids = LeadersHere();
        return ids.size() < 2 ? std::vector<uint32_t>{} : ids;
    }
    std::vector<uint32_t> LeadersHere() const {
        std::vector<uint32_t> ids;
        if (!over || tie || sudden.Over()) return ids;
        int best = 0;
        for (const Player& p : players) best = std::max(best, p.cups);
        for (const Row& r : cup.rows) {
            const Player* const p = Find(r.id);
            if (r.here && p != nullptr && p->cups == best) ids.push_back(r.id);
        }
        return ids;
    }
    void RecordSudden(const std::vector<Result>& results) {
        sudden = {};
        sudden.number = cup.number;
        sudden.length = sudden.race = 1;
        for (const Result& x : results) sudden.rows.push_back({x.id, x.points, 0, x.points, 0, x.place, 0, true, {}});
        std::stable_sort(sudden.rows.begin(), sudden.rows.end(), [](const Row& a, const Row& b) { return (a.place == 0 ? 99 : a.place) < (b.place == 0 ? 99 : b.place); });
    }
    void NewNight() {
        for (Player& p : players) p.cups = p.points = 0;
        won.clear();
        cup = sudden = m_lastCup = {};
        over = tie = false;
    }

private:
    friend struct NightFields; // (race_link_night.h)
    uint32_t m_lastId = 0;
    Cup m_lastCup; // the last one that ended (the next one may have begun)

    void OnlyHere(const std::vector<uint32_t>& here) {
        for (Row& r : cup.rows) r.here = !r.races.empty() && r.races.back().in && std::find(here.begin(), here.end(), r.id) != here.end();
    }
    // THE NIGHT IS BETWEEN PEOPLE: only they collect cups. A CPU ahead in a plain VS cup: the best person gets it. A team of
    // CPUs alone ahead: the other team, where the people are. (Level teams both win it; the user, Dec 23.)
    void WinnersForTheNight(Won& w) const {
        const auto people = [&](int team) { return std::any_of(cup.rows.begin(), cup.rows.end(), [&](const Row& r) { return r.team == team; }); };
        const int team = cup.cpus.empty() || people(cup.leadTeam) ? cup.leadTeam : 1 - cup.leadTeam;
        for (const Row& r : cup.rows) {
            if (cup.teams ? r.here && (cup.teamsLevel || r.team == team) : &r == cup.rows.data()) w.winners.push_back(r.id);
        }
        w.team = !cup.teams ? -1 : cup.teamsLevel ? kBothTeams : team;
    }
    void End() {
        Won w;
        w.number = cup.number;
        WinnersForTheNight(w);
        for (size_t i = 0; i < cup.rows.size(); ++i) {
            const Row& r = cup.rows[i];
            const int place = w.WonBy(r.id) ? 1 : !cup.teams ? static_cast<int>(i) + 1 : r.team == w.team || w.team == kBothTeams ? 0 : 2;
            w.finishes.push_back({r.id, place, r.Total()});
        }
        for (Player& p : players) {
            for (const Row& r : cup.rows) {
                if (r.id == p.id) p.points += r.Total();
            }
            if (std::find(w.winners.begin(), w.winners.end(), p.id) != w.winners.end()) ++p.cups;
        }
        won.push_back(std::move(w));
        m_lastCup = cup;
    }
};

// A random twist (1-5), not `before` (0: any).
constexpr uint32_t PickTwist(uint32_t random, uint32_t before) {
    if (before < 1 || before > 5) return 1 + random % 5;
    const uint32_t k = 1 + random % 4;
    return k >= before ? k + 1 : k;
}

} // namespace cup_score
