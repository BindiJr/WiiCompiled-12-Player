// The players on each team, scaled to the game's four local players (doc 115; no game code, tested in
// tests/team_counts_tests.cpp).
#pragma once

#include <algorithm>
#include <cstdint>

namespace team_counts {

struct Counts {
    uint32_t red = 0, blue = 0;
};

// The game picks its CPUs' team spread from one table row per number of players on red, 0 to 4 at most. Four players
// or fewer stay as they are. More are scaled to 4 in the same proportion: a half goes to the bigger team (5 v 3 is
// 3 v 1, 3 v 5 is 1 v 3), and a team with anyone on it keeps at least 1.
constexpr Counts ScaledToFour(uint32_t red, uint32_t blue) {
    const uint32_t total = red + blue;
    if (total <= 4) return {red, blue};
    const uint32_t bigger = std::max(red, blue);
    uint32_t most = (8 * bigger + total) / (2 * total); // (4 * bigger / total, rounded, a half up)
    if (bigger != total) most = std::min(most, 3u);
    return red >= blue ? Counts{most, 4 - most} : Counts{4 - most, most};
}

} // namespace team_counts
