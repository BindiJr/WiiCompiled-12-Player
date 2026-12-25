// The vehicle page's bars (vehicle_stats.h, doc 119): the table's order and the two formulas, on made-up numbers.
#include "vehicle_stats.h"

#include <cmath>
#include <cstdio>
#include <vector>

int main() {
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        if (!ok) {
            ++failures;
            std::printf("FAIL %s\n", what);
        }
    };
    std::vector<uint8_t> bytes(vehicle_stats::kBytes, 0);
    const auto put = [&](size_t row, size_t stat, int v) {
        const size_t at = (row * 7 + stat) * 2;
        bytes[at] = static_cast<uint8_t>(static_cast<uint16_t>(v) >> 8);
        bytes[at + 1] = static_cast<uint8_t>(v);
    };
    put(26, 0, 3);       // the heavy Mii's speed
    put(26, 1, -2);      // and weight
    put(27 + 35, 0, 22); // the last vehicle's
    put(27 + 35, 1, 12);
    put(27 + 35, 6, 40); // (past the end)
    put(27, 2, -9);      // vehicle 0 (below the start)
    const vehicle_stats::Table t = vehicle_stats::Read(bytes);
    const auto near = [](float a, float b) { return std::fabs(a - b) < 0.0001f; };
    expect(t.read, "the table reads");
    const auto last = vehicle_stats::Bars(t, 26, 35);
    expect(near(last[0], 1.0f), "speed: (3 + 22 + 10) / 35");
    expect(near(last[1], 0.5f), "weight: (-2 + 12 + 5) / 30");
    expect(near(last[2], 5.0f / 30.0f), "nothing: 5 / 30");
    expect(near(last[6], 1.0f), "no longer than its frame");
    expect(near(vehicle_stats::Bars(t, 0, 0)[2], 0.0f), "no shorter than nothing");
    expect(near(vehicle_stats::Bars(t, 0, 0)[0], 10.0f / 35.0f), "speed's own start");
    expect(vehicle_stats::Bars(t, 27, 0)[1] == 0 && vehicle_stats::Bars(t, 0, 36)[1] == 0, "ids past the table: empty bars");
    bytes.pop_back();
    expect(!vehicle_stats::Read(bytes).read && vehicle_stats::Bars(vehicle_stats::Read(bytes), 0, 0)[0] == 0, "a short file: none");
    std::printf(failures == 0 ? "vehicle stats: all clear\n" : "vehicle stats: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
