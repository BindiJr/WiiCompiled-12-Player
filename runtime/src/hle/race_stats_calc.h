// The race stats calculator: reads one race file's lines (docs/8-player/114-race-stats.md) and works out what isn't a fact of
// its own: totals per racer, time in each place, who hit whom with what, places lost to a hit, revenge, and the nemesis.
// Pure: no game memory, no files, no clock. Tests: runtime/tests/race_stats_calc_tests.cpp; the same rules in Python, checked
// against saved races: runtime/tests/race_stats_calc.py (it reads kRules' numbers from this file).
//
// Old and new files both work, told apart event by event:
// - Place change: until Dec 27, 2026 "p" and "n" are both the OLD place; the new one is the racer's next change's old place, or
//   their finish place. Since 9126aa9e "p" is the new place.
// - Hit: since 9126aa9e "x" = 0x10000 | returned << 8 | attacker (0-based, 12 nobody); returned 0: the game refused the hit.
//   Older hits: refused ones and star, mega and bullet attackers are worked out by the kOld rules below (`guessed`).
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace race_stats_calc {

constexpr int kPlaces = 12;

// Every number the rules use. Points are what A gets for something done to B. One "name = value," a line: the Python reads them.
struct Rules {
    // What hurts
    double hitPoints = 1.0;          // a shell, banana, fake box, bomb, star, mega or bullet that landed
    double bluePoints = 2.0;         // a blue shell
    double areaPoints = 0.5;         // lightning or a POW
    double costlyPoints = 1.0;       // more for a costly hit
    double closePoints = 1.0;        // finished right ahead of them, close or after a late pass
    double suddenDeathPoints = 3.0;  // won the sudden death they were in
    double cupPoints = 3.0;          // won a cup with them second (not under the cap)
    double raceCap = 6.0;            // the most one race can give
    // Costly: this many places lost soon after, or a fall
    int costlyPlaces = 3;
    int costlySteps = 300;
    int fallSteps = 180;
    // Close
    int closeMs = 1000;
    int latePassSteps = 600;
    // The nemesis
    double averageRaces = 10.0;      // races at the average added to every rate
    double minPersonal = 1.25;
    double minPoints = 8.0;          // all time
    int minRaces = 10;               // all time
    double keepLead = 1.15;          // a new nemesis must beat the old one by this
    double halfNights = 10.0;        // nights played until a race counts half
    int nightGapHours = 6;           // a longer break starts a new night
    // Hits in files without "x" (tried on 15 newer races, Dec 27: 26 of 26 star, mega and bullet attackers, 1 wrong)
    int oldContactSteps = 540;       // the one racer who used that item this recently did it
    int oldStarSteps = 480;          // the victim used a star, mega or bullet this recently: refused
    int oldSpinSteps = 70;           // hit again this soon: refused, unless a banana spin turned into something worse
};
inline constexpr Rules kRules{};

enum class Cause : uint8_t { Green, Red, Banana, Fake, Bomb, Blue, Lightning, Pow, Star, Mega, Bullet, Other, Count };
constexpr size_t kCauses = static_cast<size_t>(Cause::Count);
const char* CauseName(Cause cause); // as in the files; Other: the course, or not known

struct Hit {
    int step = 0;
    int victim = 0;             // racers are 1-based, as in the files
    int attacker = 0;           // 0: nobody, or not known
    Cause cause = Cause::Other;
    int type = 0;               // the game's damage type
    bool landed = true;         // false: the game refused it (a star, already spinning)
    bool guessed = false;       // the attacker or the refusal was worked out, not read
    int victimPlace = 0, attackerPlace = 0; // at the hit
    int placesLost = 0;         // the most, until the next hit that landed or costlySteps
    bool fell = false;
    bool revenge = false;       // the victim had hit them, and it wasn't paid back yet
    bool Self() const { return attacker == victim; }
    bool Costly() const { return landed && (fell || placesLost >= kRules.costlyPlaces); }
};

// What one did to another, in a race or over many.
struct Pair {
    std::array<int, kCauses> hits{}; // landed
    int costly = 0, placesLost = 0, revenge = 0, refused = 0;
    int close = 0, latePass = 0;     // finished right ahead: under closeMs / after a late pass
    int Hits() const;
    void Add(const Pair& other);
};

struct Racer {
    // Facts of the file
    int racer = 0, player = 0, place = 0, points = 0, total = 0, timeMs = -1, raceSteps = 0; // raceSteps: before their line
    bool cpu = false, finished = false, estimated = false;
    std::string id, name, guest, character, vehicle, team; // id: 16 letters, or empty
    // Worked out
    std::array<int, kPlaces> stepsIn{};         // steps in each place, [0]: 1st
    int bestPlace = 0, worstPlace = 0, placesGained = 0, placesLost = 0; // places held for a second
    int hitsTaken = 0, hitsRefused = 0, hitsDealt = 0, selfHits = 0;     // hitsDealt: landed, on others
    int hitsWritten = 0, dealtWritten = 0, selfWritten = 0; // every hit event, as race_stats.cpp's own totals count them
    int placesLostToHits = 0, revenges = 0;
    std::array<int, kCauses> hitBy{};
    int falls = 0, miniTurbos = 0, tricks = 0, walls = 0, itemsGot = 0, itemsUsed = 0, itemsLost = 0, blueShellsSent = 0;
    int battleHitsDealt = 0, battleHitsTaken = 0; // balloons, or coin hits
    std::map<std::string, int> used;
};

struct Race {
    std::string mode, course, set;
    int laps = 0, steps = 0;
    bool suddenDeath = false, battle = false;
    bool complete = true; // false: events were dropped (their buffer was full), so counts can be low
    std::vector<Racer> racers;
    std::vector<Hit> hits;
    std::map<std::pair<int, int>, Pair> pairs; // attacker, victim
    const Racer* Find(int racer) const;
    bool Mates(int a, int b) const;            // on one team
};

// A whole file's text; a torn or unknown line is skipped. No header or no racers: nullopt.
std::optional<Race> Calculate(std::string_view text);
double Points(const Race& race, int attacker, int victim); // what one race gives; teammates 0

struct Rival {
    std::string id;
    double personal = 0.0, rate = 0.0; // rate: faded points a race
};

// Who has whose number, over many races, given in the order they were raced. Only racers with an id count.
class Rivals {
public:
    // stamp: the file name's first 19 letters, "2026-12-27_20-15-00". False: not a stamp, or earlier than the last race.
    bool AddRace(const std::string& stamp, const Race& race);
    void AddCup(const std::string& winner, const std::string& second);
    // Ends the night: names who has whose number, for those who played. AddRace does it when a new night starts; call it to
    // show names once the night is over.
    void Settle();
    std::optional<Rival> NemesisOf(const std::string& id) const;
    std::optional<Rival> VictimOf(const std::string& id) const; // whose number they have
    bool Mutual(const std::string& a, const std::string& b) const; // each other's nemesis
    Pair Between(const std::string& attacker, const std::string& victim) const; // all time
    int SharedRaces(const std::string& a, const std::string& b) const;          // all time

private:
    struct Row {
        double points = 0.0, races = 0.0; // faded
        double allPoints = 0.0;
        int allRaces = 0;
        Pair all;
    };
    void Joins(const std::string& id);
    std::set<std::string> players_, tonight_;
    std::map<std::pair<std::string, std::string>, Row> rows_; // attacker, victim
    std::map<std::string, Rival> nemesis_, victim_;
    int64_t last_ = -1; // seconds
};

} // namespace race_stats_calc
