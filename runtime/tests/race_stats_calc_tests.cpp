// The race stats calculator (src/hle/race_stats_calc.h) on made-up races. With files as arguments it prints what it works out
// from them instead, for race_stats_calc.py to compare.
#include "race_stats_calc.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

using namespace race_stats_calc;
namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
    if (ok) return;
    ++g_failed;
    std::printf("FAILED line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

std::string Id(int n) { return std::string(16, static_cast<char>('a' + n)); }
std::string Head(const char* mode = "vs", const char* more = "") {
    return std::string("{\"v\":1,\"type\":\"race\",\"mode\":\"") + mode + "\",\"course\":\"Moo Moo Meadows\",\"set\":\"s\",\"laps\":3,\"racers\":3,\"steps\":7000,\"events\":9,\"eventsDropped\":0" + more + ",\"stepsPerSecond\":60}\n";
}
std::string Line(int racer, const std::string& id, int place, double sec, const char* more = "") {
    char tail[200];
    std::snprintf(tail, sizeof(tail), ",\"finished\":true%s,\"place\":%d,\"points\":5,\"timeMs\":%d,\"raceSec\":%.2f,\"placesGained\":9,\"nemesis\":{\"racer\":7,\"hits\":4}}\n",
                  more, place, static_cast<int>(std::lround(sec * 1000)), sec);
    return "{\"v\":1,\"race\":\"x\",\"racer\":" + std::to_string(racer) + ",\"player\":" + std::to_string(racer) +
           (id.empty() ? std::string(",\"cpu\":true") : ",\"tag\":{\"id\":\"" + id + "\",\"name\":\"A \\\"q\\\"\"}") + tail;
}
std::string Moved(int t, int r, int now, int old, bool newer) { // a place change, as old or newer files have it
    return "{\"t\":" + std::to_string(t) + ",\"k\":\"place\",\"r\":" + std::to_string(r) + ",\"p\":" + std::to_string(newer ? now : old) + ",\"n\":" + std::to_string(old) + "}\n";
}
std::string Struck(int t, int r, int o, const char* item, int type, int x = -1) {
    std::string s = "{\"t\":" + std::to_string(t) + ",\"k\":\"hit\",\"r\":" + std::to_string(r);
    if (o != 0) s += ",\"o\":" + std::to_string(o) + ",\"op\":0";
    if (item[0] != 0) s += std::string(",\"item\":\"") + item + "\"";
    s += ",\"p\":1,\"n\":" + std::to_string(type);
    if (x >= 0) s += ",\"x\":" + std::to_string(0x10000 | x);
    return s + "}\n";
}
std::string Did(int t, const char* k, int r, const char* item = "", int n = 0) {
    return "{\"t\":" + std::to_string(t) + ",\"k\":\"" + k + "\",\"r\":" + std::to_string(r) + (item[0] != 0 ? std::string(",\"item\":\"") + item + "\"" : std::string()) +
           ",\"p\":1,\"n\":" + std::to_string(n) + "}\n";
}
constexpr int kTook = 1 << 8, kNobody = 12;
const std::string kThree = Line(1, Id(0), 1, 100.0) + Line(2, Id(1), 2, 100.5) + Line(3, Id(2), 3, 110.0);

void Places(bool newer) {
    // 1 and 2 swap at 601 and back at 1201; 3 is 2nd for half a second only.
    const auto r = Calculate(Head() + kThree + Moved(601, 1, 2, 1, newer) + Moved(601, 2, 1, 2, newer) + Moved(1201, 1, 1, 2, newer) + Moved(1201, 2, 2, 1, newer) +
                             Moved(3000, 3, 2, 3, newer) + Moved(3000, 2, 3, 2, newer) + Moved(3030, 3, 3, 2, newer) + Moved(3030, 2, 2, 3, newer));
    CHECK(r && r->racers.size() == 3 && r->complete && !r->battle);
    if (!r) return;
    const Racer &a = r->racers[0], &b = r->racers[1], &c = r->racers[2];
    CHECK(a.name == "A \"q\"" && a.id == Id(0) && a.place == 1);
    CHECK(a.stepsIn[0] == 5400 && a.stepsIn[1] == 600 && a.raceSteps == 6000);
    CHECK(b.stepsIn[0] == 600 && b.stepsIn[2] == 30);
    CHECK(a.bestPlace == 1 && a.worstPlace == 2 && a.placesGained == 1 && a.placesLost == 1);
    CHECK(b.bestPlace == 1 && b.worstPlace == 2 && c.bestPlace == 3 && c.worstPlace == 3 && c.placesGained == 0 && c.stepsIn[1] == 30);
}
void Hits() {
    // New files: read, not guessed.
    auto r = Calculate(Head() + kThree + Struck(100, 1, 2, "red", 2, kTook | kNobody) + Struck(120, 1, 3, "green", 2, kNobody) + Struck(500, 2, 0, "", 6, kTook | 0) +
                       Struck(900, 3, 3, "banana", 0, kTook | kNobody) + Struck(1000, 3, 0, "", 3, kTook | kNobody) + Struck(1500, 3, 1, "blue", 7, kTook | kNobody));
    CHECK(r && r->hits.size() == 6);
    if (!r) return;
    const Racer &a = r->racers[0], &b = r->racers[1], &c = r->racers[2];
    CHECK(a.hitsTaken == 1 && a.hitsRefused == 1 && a.hitsWritten == 2 && a.hitBy[static_cast<size_t>(Cause::Red)] == 1);
    CHECK(b.hitBy[static_cast<size_t>(Cause::Bullet)] == 1 && r->hits[2].attacker == 1 && !r->hits[2].guessed);
    CHECK(c.hitsTaken == 3 && c.selfHits == 1 && c.hitsDealt == 0 && c.dealtWritten == 1 && c.hitBy[static_cast<size_t>(Cause::Other)] == 1);
    CHECK(a.hitsDealt == 2 && a.dealtWritten == 1 && b.hitsDealt == 1);
    CHECK((r->pairs[{3, 1}].refused == 1 && r->pairs[{3, 1}].Hits() == 0));
    CHECK(r->hits[2].revenge && a.revenges == 1 && b.revenges == 0); // (2 hit 1, then 1 hit 2)
    // Old ones: a star's contact is the one racer who used one; a car's looks the same with nobody around in a star.
    r = Calculate(Head() + kThree + Did(100, "used", 1, "star", 1) + Struck(300, 2, 0, "", 3) + Struck(320, 1, 3, "red", 2) + Struck(700, 2, 0, "", 3) +
                  Struck(1000, 3, 2, "banana", 0) + Struck(1020, 3, 1, "blue", 7) + Struck(1040, 3, 1, "green", 2) + Struck(2000, 3, 1, "green", 2));
    CHECK(r && r->hits[0].attacker == 1 && r->hits[0].cause == Cause::Star && r->hits[0].guessed && r->hits[0].landed);
    if (!r) return;
    CHECK(!r->hits[1].landed);                          // 1 was in a star
    CHECK(r->hits[2].attacker == 0 && r->hits[2].landed); // too long after
    CHECK(r->hits[3].landed && r->hits[4].landed && !r->hits[5].landed && r->hits[6].landed); // a spin gives way to a blast, a blast to nothing
    r = Calculate(Head() + kThree + Did(100, "used", 1, "star", 1) + Did(110, "used", 3, "star", 1) + Struck(300, 2, 0, "", 3));
    CHECK(r && r->hits[0].attacker == 0); // two could have
}
void Costs() {
    // 1 is hit twice and drops a place after each; the fall goes to the second hit.
    const auto r = Calculate(Head() + kThree + Struck(1000, 1, 2, "red", 2, kTook | kNobody) + Moved(1050, 1, 2, 1, true) + Moved(1050, 2, 1, 2, true) +
                             Struck(1100, 1, 3, "green", 2, kTook | kNobody) + Moved(1150, 1, 3, 2, true) + Moved(1150, 3, 2, 3, true) + Did(1200, "fall", 1) + Moved(5000, 1, 1, 3, true) +
                             Moved(5000, 2, 2, 1, true) + Moved(5000, 3, 3, 2, true));
    CHECK(r && r->hits[0].placesLost == 1 && !r->hits[0].fell && !r->hits[0].Costly());
    if (!r) return;
    CHECK(r->hits[1].placesLost == 1 && r->hits[1].fell && r->hits[1].Costly() && r->hits[1].victimPlace == 2 && r->hits[1].attackerPlace == 3);
    CHECK(r->racers[0].placesLostToHits == 2 && r->racers[0].falls == 1);
    // 1 finished half a second ahead of 2, not after a late pass; 3 was 9.5 s back.
    CHECK((r->pairs.at({1, 2}).close == 1 && r->pairs.at({1, 2}).latePass == 0 && r->pairs.count({2, 3}) == 0));
    CHECK(Points(*r, 3, 1) == 2.0 && Points(*r, 2, 1) == 1.0 && Points(*r, 1, 2) == 1.0 && Points(*r, 1, 3) == 0.0);
    // A late pass, a cap, sudden death, teammates.
    std::string many = Head("vs", ",\"suddenDeath\":true") + Line(1, Id(0), 1, 100.0) + Line(2, Id(1), 2, 105.0) + Moved(5900, 1, 1, 2, true) + Moved(5900, 2, 2, 1, true);
    auto s = Calculate(many);
    CHECK(s && s->pairs.at({1, 2}).latePass == 1 && s->pairs.at({1, 2}).close == 0 && Points(*s, 1, 2) == 4.0 && Points(*s, 2, 1) == 0.0);
    for (int i = 0; i < 5; ++i) many += Struck(1000 + i * 400, 2, 1, "blue", 7, kTook | kNobody);
    CHECK(Points(*Calculate(many), 1, 2) == kRules.raceCap);
    s = Calculate(Head("teamvs") + Line(1, Id(0), 1, 100.0, ",\"team\":\"red\"") + Line(2, Id(1), 2, 100.5, ",\"team\":\"red\"") + Struck(100, 2, 1, "pow", 11, kTook | kNobody));
    CHECK(s && s->Mates(1, 2) && Points(*s, 1, 2) == 0.0);
}
void Odd() {
    CHECK(!Calculate("") && !Calculate(kThree) && !Calculate(Head()));
    const auto r = Calculate(Head() + kThree + "{\"t\":5,\"k\":\"hit\",\"r\":1,\"o\":2,\"n\"\nrubbish\n{\"t\":6,\"k\":\"new-thing\",\"r\":1}\n{\"t\":7,\"k\":\"fall\",\"r\":11,\"n\":0}\n" + Did(8, "mt", 1));
    CHECK(r && r->hits.empty() && r->racers[0].miniTurbos == 1);
    const auto b = Calculate(Head("balloon") + Line(1, Id(0), 1, 100.0) + Line(2, "", 2, 100.1) + "{\"t\":5,\"k\":\"battle-item\",\"r\":1,\"o\":2,\"op\":2,\"p\":1,\"n\":0}\n");
    CHECK(b && b->battle && b->pairs.empty() && b->racers[0].battleHitsTaken == 1 && b->racers[1].battleHitsDealt == 1 && b->racers[1].cpu);
}
// Race `n` of a night: victim 1 of 4 is hit by the `by` racers, a second apart.
Race Night(std::initializer_list<int> by, bool withCpu = false) {
    std::string t = Head() + Line(1, Id(0), 1, 100.0) + Line(2, Id(1), 2, 110.0) + Line(3, Id(2), 3, 120.0) + Line(4, withCpu ? "" : Id(3), 4, 130.0);
    int at = 100;
    for (const int o : by) t += Struck(at += 400, 1, o, "green", 2, kTook | kNobody);
    return *Calculate(t);
}
std::string Stamp(int night, int race) {
    char s[32];
    std::snprintf(s, sizeof(s), "2026-12-%02d_20-%02d-00", night, race);
    return s;
}
void Nemesis() {
    Rivals v;
    for (int i = 0; i < 9; ++i) CHECK(v.AddRace(Stamp(1, i), Night({2, 2, 3})));
    v.Settle();
    CHECK(!v.NemesisOf(Id(0))); // nine races
    CHECK(v.AddRace(Stamp(1, 9), Night({2, 2, 3})));
    CHECK(!v.NemesisOf(Id(0))); // not during the night
    v.Settle();
    CHECK(v.NemesisOf(Id(0)) && v.NemesisOf(Id(0))->id == Id(1) && !v.NemesisOf(Id(1)));
    CHECK(v.VictimOf(Id(1)) && v.VictimOf(Id(1))->id == Id(0) && !v.Mutual(Id(0), Id(1)));
    CHECK(v.Between(Id(1), Id(0)).hits[static_cast<size_t>(Cause::Green)] == 20 && v.SharedRaces(Id(1), Id(0)) == 10 && v.Between(Id(0), Id(1)).Hits() == 0);
    CHECK(!v.AddRace(Stamp(1, 3), Night({})) && !v.AddRace("yesterday", Night({}))); // out of order
    // 3 takes over in the end, and not by a hair.
    Rivals w = v;
    for (int i = 0; i < 10; ++i) w.AddRace(Stamp(2, i), Night({2, 3, 3}));
    w.Settle();
    CHECK(w.NemesisOf(Id(0))->id == Id(1));
    for (int n = 3; n < 9; ++n) for (int i = 0; i < 10; ++i) w.AddRace(Stamp(n, i), Night({3, 3, 3}));
    CHECK(w.NemesisOf(Id(0))->id == Id(2));
    // Guests and CPUs never.
    Rivals c;
    for (int i = 0; i < 12; ++i) c.AddRace(Stamp(1, i), Night({4, 4, 4}, true));
    c.Settle();
    CHECK(!c.NemesisOf(Id(0)) && c.SharedRaces(Id(0), Id(1)) == 12 && c.SharedRaces(Id(0), "") == 0);
}

void Print(const Race& race) {
    for (const Racer& r : race.racers) {
        std::printf("racer %d", r.racer);
        for (const int n : {r.hitsWritten, r.dealtWritten, r.selfWritten, r.falls, r.miniTurbos, r.tricks, r.walls, r.stepsIn[0], r.bestPlace, r.worstPlace, r.placesGained,
                            r.placesLost, r.itemsGot, r.itemsUsed, r.itemsLost, r.blueShellsSent, r.hitsTaken, r.hitsRefused, r.hitsDealt, r.selfHits, r.placesLostToHits, r.revenges})
            std::printf(" %d", n);
        for (const int n : r.stepsIn) std::printf(" %d", n);
        std::printf("\n");
    }
    for (const auto& [who, p] : race.pairs) {
        std::printf("pair %d %d %d %d %d %d %d %d %.1f", who.first, who.second, p.costly, p.placesLost, p.revenge, p.refused, p.close, p.latePass, Points(race, who.first, who.second));
        for (const int n : p.hits) std::printf(" %d", n);
        std::printf("\n");
    }
}
} // namespace

int main(int argc, char** argv) {
    Rivals rivals;
    std::set<std::string> ids;
    for (int i = 1; i < argc; ++i) { // (in the order they were raced)
        const std::string path = argv[i], name = path.substr(path.find_last_of("/\\") + 1);
        std::ifstream in(path, std::ios::binary);
        const auto race = Calculate(std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()));
        std::printf("file %s\n", name.c_str());
        if (!race) continue;
        Print(*race);
        if (!rivals.AddRace(name.substr(0, 19), *race)) std::printf("not added\n");
        for (const Racer& r : race->racers) if (!r.id.empty()) ids.insert(r.id);
    }
    if (argc > 1) {
        rivals.Settle();
        for (const std::string& id : ids) {
            const auto n = rivals.NemesisOf(id), v = rivals.VictimOf(id);
            std::printf("nemesis %s %s %.6f %s\n", id.c_str(), n ? n->id.c_str() : "-", n ? n->personal : 0.0, v ? v->id.c_str() : "-");
        }
        return 0;
    }
    Places(false);
    Places(true);
    Hits();
    Costs();
    Odd();
    Nemesis();
    if (g_failed == 0) std::printf("race stats calculator: all passed\n");
    return g_failed == 0 ? 0 : 1;
}
