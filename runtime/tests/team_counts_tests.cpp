// The team counts the CPUs' team spread is picked by (team_counts.h): every red / blue split up to 12 players.
#include "team_counts.h"

#include <cstdio>

int main() {
    int failures = 0;
    const auto Expect = [&](bool ok, const char* what, uint32_t red, uint32_t blue) {
        if (ok) return;
        ++failures;
        std::printf("FAIL %u v %u: %s\n", red, blue, what);
    };
    using team_counts::ScaledToFour;
    for (uint32_t red = 0; red <= 12; ++red) {
        for (uint32_t blue = 0; red + blue <= 12; ++blue) {
            const auto got = ScaledToFour(red, blue), mirror = ScaledToFour(blue, red);
            Expect(got.red == mirror.blue && got.blue == mirror.red, "the other way round isn't its mirror", red, blue);
            if (red + blue <= 4) {
                Expect(got.red == red && got.blue == blue, "four or fewer: as the game counts", red, blue);
                continue;
            }
            Expect(got.red <= 4 && got.red + got.blue == 4, "not four in all (past the game's table)", red, blue);
            Expect((got.red == 0) == (red == 0) && (got.blue == 0) == (blue == 0), "an empty team, or one that isn't", red, blue);
            Expect(red != blue || got.red == 2, "level teams aren't the even row", red, blue);
            Expect(red <= blue || got.red >= got.blue, "the bigger team became the smaller", red, blue);
        }
    }
    const struct { uint32_t red, blue, wantRed; } kSome[] = {{5, 5, 2}, {5, 3, 3}, {3, 5, 1}, {1, 9, 1}, {9, 1, 3}, {3, 2, 2}, {6, 4, 2}, {8, 4, 3}, {8, 0, 4}, {0, 12, 0}};
    for (const auto& s : kSome) Expect(ScaledToFour(s.red, s.blue).red == s.wantRed, "not the row expected", s.red, s.blue);
    std::printf(failures == 0 ? "team counts: all clear\n" : "team counts: %d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
