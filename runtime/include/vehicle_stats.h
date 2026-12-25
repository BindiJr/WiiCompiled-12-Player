// The seven bars of the game's own vehicle page (doc 119): its table, parameter/machine_para.bin in the menu archives on
// the player's disc. 63 rows of seven big-endian 16-bit numbers: the 27 characters by their game id (24-26 the light,
// medium and heavy Mii), then the 36 vehicles by theirs. Plain numbers, so tests/vehicle_stats_tests.cpp can check them.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace vehicle_stats {

constexpr int kStats = 7;
constexpr uint32_t kCharacters = 27, kVehicles = 36;
constexpr size_t kBytes = (kCharacters + kVehicles) * kStats * 2;
constexpr std::array<const char*, kStats> kNames{"Speed", "Weight", "Acceleration", "Handling", "Drift", "Off-Road", "Mini-Turbo"};

struct Table {
    std::array<std::array<int16_t, kStats>, kCharacters + kVehicles> rows{};
    bool read = false;
};
inline Table Read(std::span<const uint8_t> bytes) {
    Table t;
    if (bytes.size() < kBytes) return t;
    size_t at = 0;
    for (auto& row : t.rows) {
        for (int16_t& v : row) {
            v = static_cast<int16_t>(bytes[at] << 8 | bytes[at + 1]);
            at += 2;
        }
    }
    t.read = true;
    return t;
}
// The bars, 0 to 1, as MultiKartSelect fills them: the character's number and the vehicle's, over 30 from -5; speed over
// 35 from -10.
inline std::array<float, kStats> Bars(const Table& t, uint32_t character, uint32_t vehicle) {
    std::array<float, kStats> bars{};
    if (!t.read || character >= kCharacters || vehicle >= kVehicles) return bars;
    for (int i = 0; i < kStats; ++i) {
        const auto s = static_cast<size_t>(i);
        const int sum = t.rows[character][s] + t.rows[kCharacters + vehicle][s];
        bars[s] = std::clamp(i == 0 ? static_cast<float>(sum + 10) / 35.0f : static_cast<float>(sum + 5) / 30.0f, 0.0f, 1.0f);
    }
    return bars;
}

} // namespace vehicle_stats
