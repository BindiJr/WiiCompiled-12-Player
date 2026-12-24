// The Players screen's numbers out of the race files (player_stats.h).
#include "player_stats.h"

#include <cstdio>

using namespace player_stats;
namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
    if (ok) return;
    ++g_failed;
    std::printf("FAILED line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

const std::string kAnn(16, 'a'), kBob(16, 'b'), kCat(16, 'c');
std::string Line(int racer, const std::string& id, const std::string& name, int place, int vr, const char* character, int by = 0, int hits = 0) {
    std::string o = "{\"v\":1,\"race\":\"races/x.jsonl\",\"racer\":" + std::to_string(racer) + ",\"player\":" + std::to_string(racer);
    if (!id.empty()) o += ",\"tag\":{\"id\":\"" + id + "\",\"name\":\"" + name + "\"}";
    else o += name.empty() ? ",\"cpu\":true" : ",\"tag\":{\"id\":null,\"name\":\"" + name + "\"}";
    if (vr > 0) o += ",\"vr\":" + std::to_string(vr) + ",\"vrChange\":-12";
    o += ",\"mode\":\"vs\",\"course\":\"Moo Moo Meadows\",\"finished\":true,\"character\":\"" + std::string(character) + "\",\"vehicle\":\"Mach Bike\",\"place\":" + std::to_string(place) +
         ",\"points\":15,\"bestPlace\":1,\"worstPlace\":9";
    if (by > 0) o += ",\"nemesis\":{\"racer\":" + std::to_string(by) + ",\"hits\":" + std::to_string(hits) + "}";
    return o + "}\n";
}
std::string Head(const char* mode, bool sudden = false) {
    return std::string("{\"v\":1,\"type\":\"race\",\"mode\":\"") + mode + "\",\"course\":\"Moo Moo Meadows\",\"racers\":4" + (sudden ? ",\"suddenDeath\":true" : "") + ",\"stepsPerSecond\":60}\n";
}
} // namespace

int main() {
    Table t;
    AddRace(t, "2026-12-20_20-00-00", Head("vs") + Line(1, kAnn, "Ann", 1, 5040, "Yoshi", 2, 3) + Line(2, kBob, "Bob", 2, 4990, "Toad", 4, 9) +
                                          Line(3, kCat, "Cat", 5, 4970, "Peach", 1, 1) + Line(4, "", "", 3, 0, "Wario") + "{\"t\":5,\"k\":\"hit\",\"r\":1,\"place\":1}\n");
    AddRace(t, "2026-12-21_20-00-00", Head("teamvs") + Line(1, kBob, "Bobby", 1, 5010, "Toad") + Line(2, kAnn, "Ann", 4, 5020, "Mario", 1, 2) + Line(3, kCat, "Cat", 6, 4950, "Peach", 1, 4));
    CHECK(t.size() == 3);
    CHECK(t[kAnn].races == 2 && t[kAnn].wins == 1 && t[kAnn].top3 == 1 && t[kAnn].best == 5040);
    CHECK(t[kBob].races == 2 && t[kBob].wins == 1 && t[kBob].top3 == 2 && t[kBob].name == "Bobby");
    CHECK(t[kAnn].last == "2026-12-21_20-00-00");
    CHECK(Most(t[kAnn].hitBy) == kBob && t[kAnn].hitBy[kBob] == 5);
    CHECK(t[kBob].hitBy.empty()); // (only a CPU hit them)
    CHECK(Most(t[kBob].beats) == kCat && t[kBob].beats[kCat] == 2 && t[kBob].beats[kAnn] == 1);
    CHECK(Most(t[kCat].beats).empty() && Most(t[kCat].characters) == "Peach" && t[kCat].characters["Peach"] == 2);
    // A battle and a sudden death: the last race, no win.
    AddRace(t, "2026-12-22_20-00-00", Head("balloon") + Line(1, kAnn, "Ann", 1, 5300, "Yoshi", 2, 1) + Line(2, kCat, "Cat", 2, 0, "Peach"));
    AddRace(t, "2026-12-23_20-00-00", Head("vs", true) + Line(1, kAnn, "Ann", 1, 0, "Yoshi") + Line(2, kCat, "Cat", 2, 0, "Peach"));
    CHECK(t[kAnn].races == 2 && t[kAnn].wins == 1 && t[kAnn].best == 5040 && t[kAnn].last == "2026-12-23_20-00-00" && t[kAnn].hitBy[kCat] == 1);
    // Files that aren't whole, or read out of order; a tag with no id.
    AddRace(t, "2026-12-24_20-00-00", "");
    AddRace(t, "2026-12-24_20-00-00", Head("vs") + Line(1, "", "Dee", 1, 0, "Yoshi") + Line(2, kCat, "Cat", 2, 0, "Peach").substr(0, 90));
    CHECK(t.size() == 3 && t[kCat].races == 2);
    AddRace(t, "2026-11-01_20-00-00", Head("vs") + Line(1, kBob, "Rob", 9, 0, "Toad"));
    CHECK(t[kBob].races == 3 && t[kBob].name == "Bobby" && t[kBob].last == "2026-12-21_20-00-00");

    CHECK(When("2026-12-24_20-10-00", "2026-12-25_01-30-00") == "Tonight");
    CHECK(When("2026-12-12_20-10-00", "2026-12-25_01-30-00") == "Dec 12");
    CHECK(When("2026-12-31_23-10-00", "2027-01-01_00-30-00") == "Tonight");
    CHECK(When("2025-10-31_23-10-00", "2026-01-01_00-30-00") == "Oct 2025");
    CHECK(When("", "2026-01-01_00-30-00").empty());
    std::printf(g_failed == 0 ? "player_stats: all passed\n" : "player_stats: %d FAILED\n", g_failed);
    return g_failed != 0;
}
