// The race file (race_file.h, doc 125): what the recorder writes reads back the same, and a damaged file says so.
#include "race_file.h"

#include <cstdio>

using namespace race_file;

namespace {
int failures = 0;
void Expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}
} // namespace

int main() {
    Stream s;
    Expect(!s.Ok(), "no buffer: nothing is kept");
    Expect(s.Reserve(4096) && s.Ok(), "a buffer");
    s.Seed(0x8051AB91u, 0, 0x0ABCDEFu, 0x0ABCDEFu);
    s.Seed(1, 300, 0x1122334455667788ull, 5);
    Input a{}, b{};
    b[0] = 7, b[19] = 0xFF;
    s.Humans(0xFFF);
    s.InputChange(3, a, b);
    s.InputChange(3, b, b); // nothing changed: nothing written
    const uint32_t size = s.Size();
    s.At(500);
    Expect(s.Size() == size, "a step with nothing new costs nothing");
    s.Before(3, a);
    a[5] = 1, a[0] = 7, a[19] = 0xFF;
    s.InputChange(3, b, a);
    s.Second(0xFFFFFFFF00000001ull);
    s.Far(11, 1);
    s.Coins(99, 1);
    s.Hash(0xDEADBEEFu);
    s.At(70000);
    s.End(69999);
    Expect(s.Ok(), "it all fits");

    Race race;
    race.steps = 70010, race.soloTesting = 1, race.soloPlayer = 12;
    race.scenario = {1, 2, 3, 0, 255};
    const std::string file = Build("{\"format\":1}", race, s.Data(), s.Size());
    Parsed p;
    Expect(Parse(file, p).empty(), "reads back");
    Expect(p.header == "{\"format\":1}" && p.race.steps == 70010 && p.race.soloTesting == 1 && p.race.soloPlayer == 12 &&
               p.race.scenario == race.scenario, "header, steps, solo testing, scenario");
    Expect(p.seeds.size() == 2 && p.seeds[0].caller == 0x8051AB91u && p.seeds[0].state == 0x0ABCDEFu && p.seeds[0].seed == 0x0ABCDEFu &&
               p.seeds[1].ordinal == 300 && p.seeds[1].state == 0x1122334455667788ull && p.seeds[1].seed == 5, "seeds");
    Expect(p.humans.size() == 1 && p.humans[0].first == 0 && p.humans[0].second == 0xFFF, "humans");
    Expect(p.inputs.size() == 2 && p.inputs[0].step == 0 && p.inputs[0].racer == 3 && p.inputs[0].input == b &&
               p.inputs[1].step == 500 && p.inputs[1].input == a, "inputs: whole again from what changed");
    Expect(p.before.size() == 1 && p.before[0].step == 500 && p.before[0].input == Input{}, "the input before a step, after a pause");
    Expect(p.second.size() == 1 && p.second[0].first == 500 && p.second[0].second == 0xFFFFFFFF00000001ull, "second generator");
    Expect(p.fars.size() == 1 && p.fars[0].which == 11 && p.fars[0].value == 1 && p.coins.size() == 1 && p.coins[0].which == 99, "flags");
    Expect(p.hashes.size() == 1 && p.hashes[0].second == 0xDEADBEEFu && p.endStep == 69999, "hash and end");

    for (size_t cut = 0; cut < file.size(); ++cut) {
        Expect(!Parse(file.substr(0, cut), p).empty(), "a cut-off file is refused");
    }
    for (size_t at = file.size() - s.Size(); at < file.size(); ++at) {
        std::string bad = file;
        bad[at] = static_cast<char>(bad[at] ^ 0x20);
        Expect(!Parse(bad, p).empty(), "a damaged file is refused");
    }

    Stream small;
    Expect(small.Reserve(30), "a small buffer");
    for (uint32_t i = 0; i < 10; ++i) {
        small.At(i);
        small.Hash(i);
    }
    Expect(!small.Ok() && small.Size() <= 30, "full: it stops and says so");
    small.Restart();
    small.Hash(1);
    Expect(small.Ok() && small.Size() == 5, "usable again for the next race");

    std::printf(failures == 0 ? "race_file: all passed\n" : "race_file: %d failed\n", failures);
    return failures != 0;
}
