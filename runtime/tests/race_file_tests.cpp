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
    s.Held(4, 1, b);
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

    Parsed race;
    race.race.steps = 70010, race.race.soloTesting = 1, race.race.soloPlayer = 12;
    race.race.scenario = {1, 2, 3, 0, 255};
    Expect(ReadStream(s.Data(), s.Size(), race), "the stream reads back");
    const auto check = [&](const Parsed& p, const char* what) {
        Expect(p.seeds.size() == 2 && p.seeds[0].caller == 0x8051AB91u && p.seeds[0].state == 0x0ABCDEFu && p.seeds[0].seed == 0x0ABCDEFu &&
                   p.seeds[1].ordinal == 300 && p.seeds[1].state == 0x1122334455667788ull && p.seeds[1].seed == 5, what);
        Expect(p.humans.size() == 1 && p.humans[0].first == 0 && p.humans[0].second == 0xFFF, what);
        Expect(p.inputs.size() == 2 && p.inputs[0].step == 0 && p.inputs[0].racer == 3 && p.inputs[0].input == b &&
                   p.inputs[1].step == 500 && p.inputs[1].input == a, what); // (whole again from what changed)
        Expect(p.before.size() == 1 && p.before[0].step == 500 && p.before[0].input == Input{}, what);
        Expect(p.held.size() == 1 && p.held[0].racer == 4 && p.held[0].step == 1 && p.held[0].input == b, what);
        Expect(p.second.size() == 1 && p.second[0].first == 500 && p.second[0].second == 0xFFFFFFFF00000001ull, what);
        Expect(p.fars.size() == 1 && p.fars[0].which == 11 && p.fars[0].value == 1 && p.coins.size() == 1 && p.coins[0].which == 99, what);
        Expect(p.hashes.size() == 1 && p.hashes[0].second == 0xBEEFu && p.endStep == 69999, what);
    };
    check(race, "from the stream");

    const std::string file = Build("{\"format\":1}", race, nullptr);
    Parsed p;
    Expect(Parse(file, p, nullptr).empty() && p.SameRace(race), "the file reads back");
    Expect(p.header == "{\"format\":1}" && !p.keep && p.race.steps == 70010 && p.race.soloPlayer == 12 && p.race.scenario == race.race.scenario,
           "header, steps, scenario");
    check(p, "from the file");

    // The keep mark is set in place, and a list reads no more than the header.
    std::string kept = file;
    kept[kKeepOffset] = 1;
    Parsed head;
    Expect(ReadHeader(kept.substr(0, 40), head) && head.keep && head.header == "{\"format\":1}", "the header alone");
    Expect(Parse(kept, p, nullptr).empty() && p.keep && p.SameRace(race), "kept, and still whole");

    // A controller's stick: the floats follow from the raw steps, so they take no room; one that doesn't is kept as it is.
    Parsed sticks, back;
    for (uint32_t step = 0; step < 400; ++step) {
        Input i{};
        i[12] = static_cast<uint8_t>(step % 15), i[13] = 7, i[14] = i[15] = static_cast<uint8_t>(step % 5);
        const float x = (static_cast<float>(i[12]) - 7.0f) / 7.0f;
        uint32_t bits = 0;
        std::memcpy(&bits, &x, 4);
        for (uint32_t byte = 0; byte < 4; ++byte) i[4 + byte] = static_cast<uint8_t>(bits >> (24 - 8 * byte));
        if (step == 200) i[9] = 0x55;
        sticks.inputs.push_back({step, static_cast<uint8_t>(step % kRacers), i});
    }
    const std::string columns = ToColumns(sticks);
    Expect(FromColumns(reinterpret_cast<const uint8_t*>(columns.data()), columns.size(), back) && back.SameRace(sticks), "sticks read back");
    Expect(columns.size() < 400 * 5, "nothing twice");
    Parsed zero, zeroBack; // nothing pressed and the raw stick at 0: an input state like any other
    Input first{};
    for (const uint32_t at : {4u, 8u}) first[at] = 0xBF, first[at + 1] = 0x80;
    zero.inputs.push_back({9, 0, first});
    const std::string zeroColumns = ToColumns(zero);
    Expect(FromColumns(reinterpret_cast<const uint8_t*>(zeroColumns.data()), zeroColumns.size(), zeroBack) && zeroBack.SameRace(zero), "a first state that is all zero without its copies");

    for (size_t cut = 0; cut < file.size(); ++cut) {
        Expect(!Parse(file.substr(0, cut), p, nullptr).empty(), "a cut-off file is refused");
    }
    for (size_t at = kHeaderOffset + 4 + 12; at < file.size(); ++at) {
        std::string bad = file;
        bad[at] = static_cast<char>(bad[at] ^ 0x20);
        Expect(!Parse(bad, p, nullptr).empty(), "a damaged file is refused");
    }

    Stream small;
    Expect(small.Reserve(20), "a small buffer");
    for (uint32_t i = 0; i < 10; ++i) {
        small.At(i);
        small.Hash(i);
    }
    Expect(!small.Ok() && small.Size() <= 20, "full: it stops and says so");
    small.Restart();
    small.Hash(1);
    Expect(small.Ok() && small.Size() == 3, "usable again for the next race");

    std::printf(failures == 0 ? "race_file: all passed\n" : "race_file: %d failed\n", failures);
    return failures != 0;
}
