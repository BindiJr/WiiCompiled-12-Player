// Every way 2 to 12 players can sit at two TVs (two_tv_layout.h, doc 131): each split, and everyone's choice of TV. And 5 to 12
// on one TV, and the cells' shapes on TVs from 4:3 to 21:9.
//   mkw_two_tv_layout_tests              the rules below, for every one of them
//   mkw_two_tv_layout_tests --list       one line a split, for Launcher/two-tv-sheet.py
#include "two_tv_layout.h"

#include <bit>
#include <cstdio>
#include <cstring>
#include <set>
#include <tuple>

using namespace two_tv;

namespace {
int g_failures = 0;
std::set<std::tuple<uint32_t, uint32_t, const char*>> g_said;

constexpr float kShapes[] = {4.0f / 3.0f, 16.0f / 10.0f, 16.0f / 9.0f, 21.0f / 9.0f};
// (Doc 74: 4x2 on a 4:3 TV is the narrowest that is still fine, 2.4 the widest before the edges stretch.)
bool GoodShape(float cell) { return cell > 0.66f && cell < 2.4f; }

struct Race {
    Choice choice{};
    Split split;
    uint32_t players = 0, screens = 0; // all the screens, the players' first
    std::array<Cell, kMost> cell{};
};
// (As the game does it: ActivateSmallSplit, Activate.)
Race Lay(uint32_t players, uint32_t onTv2) {
    Race r;
    r.players = players;
    r.choice = ChoiceFor(players, [&](uint32_t p) { return onTv2 >> p & 1u; });
    const uint32_t grid = ScreensFor(players);
    r.split = players <= kOwn ? Small(r.choice, players) : ForRace(r.choice, players, grid, kTvMost);
    r.screens = r.split.uneven ? r.split.screens : grid;
    for (uint32_t s = 0; s < r.screens; ++s) r.cell[s] = CellOf(r.split, r.choice, r.screens, s);
    return r;
}

void Check(const Race& r, uint32_t onTv2) {
    const uint32_t second = static_cast<uint32_t>(std::popcount(onTv2)), first = r.players - second;
    const std::array<uint32_t, 2> sit{first, second};
    const auto Expect = [&](bool ok, const char* what) {
        if (ok) return;
        ++g_failures;
        if (g_said.emplace(first, second, what).second) std::printf("FAIL %u and %u: %s\n", first, second, what);
    };
    std::array<std::set<std::pair<uint32_t, uint32_t>>, 2> used;
    std::array<int32_t, 2> last{-1, -1};
    std::array<uint32_t, 2> cameras{};
    for (uint32_t s = 0; s < r.screens; ++s) {
        const Cell& c = r.cell[s];
        Expect(c.tv < 2 && c.col < c.cols && c.row < c.rows, "a screen outside its TV");
        if (c.tv > 1) return;
        Expect(used[c.tv].emplace(c.col, c.row).second, "two screens in one place");
        // What a TV's own players need, and no smaller: 1, 2, 4, 6, 8, 9 or 12 cells.
        Expect(c.cols == Columns(sit[c.tv]) && c.rows == Rows(sit[c.tv]), "a TV cut into other pieces than its own players need");
        if (s >= r.players) {
            ++cameras[c.tv];
            continue;
        }
        Expect(c.tv == (onTv2 >> s & 1u), "a player on the other TV");
        const int32_t at = static_cast<int32_t>(c.row * c.cols + c.col);
        Expect(at > last[c.tv], "a TV's players out of order, or after a camera");
        last[c.tv] = at;
    }
    for (uint32_t t = 0; t < 2; ++t) {
        const uint32_t empty = Cells(sit[t]) - static_cast<uint32_t>(used[t].size());
        Expect(empty == 0 || r.screens == kMost, "an empty cell with a screen to spare");
        Expect(cameras[t] <= 1, "two spare cameras on one TV");
        // (1 to 4 on a TV are the game's own screens, whatever their shape.)
        for (const float shape : kShapes) {
            Expect(sit[t] <= kOwn || GoodShape(shape * static_cast<float>(Rows(sit[t])) / static_cast<float>(Columns(sit[t]))), "cells too narrow or too wide");
        }
    }
    // The other way round it is the mirror: everybody has the same cell on the other TV, and so have the cameras.
    const Race m = Lay(r.players, ~onTv2 & ((1u << r.players) - 1u));
    Expect(m.screens == r.screens, "other screens with the TVs swapped");
    std::set<std::tuple<uint32_t, uint32_t, uint32_t>> here, there;
    for (uint32_t s = 0; s < r.screens && s < m.screens; ++s) {
        const Cell &a = r.cell[s], &b = m.cell[s];
        if (s < r.players) Expect(a.tv != b.tv && a.col == b.col && a.row == b.row, "a player elsewhere with the TVs swapped");
        else here.emplace(a.tv, a.col, a.row), there.emplace(1 - b.tv, b.col, b.row);
    }
    Expect(here == there, "a camera elsewhere with the TVs swapped");
}

// 5 to 12 players on one TV: room for everyone, a free cell only where no better grid exists, good shapes.
void CheckOneTv() {
    for (uint32_t players = 5; players <= kMost; ++players) {
        for (const float shape : {kShapes[0], kShapes[1], kShapes[2], kShapes[3], 32.0f / 9.0f}) {
            const bool wide = shape > kWide;
            const uint32_t screens = OneTvScreens(players, wide), cols = OneTvColumns(screens, wide), rows = OneTvRows(screens, wide);
            const auto Expect = [&](bool ok, const char* what) {
                if (!ok) ++g_failures, std::printf("FAIL %u on one TV of %.2f: %s\n", players, static_cast<double>(shape), what);
            };
            Expect(screens >= players && screens <= kMost, "not a screen each");
            Expect(cols * rows == screens, "screens and cells differ");
            Expect(screens - players <= (players == 10 ? 2u : 1u), "more spare cameras than needed");
            Expect(GoodShape(shape * static_cast<float>(rows) / static_cast<float>(cols)), "cells too narrow or too wide");
        }
    }
}
} // namespace

int main(int argc, char** argv) {
    const bool list = argc > 1 && std::strcmp(argv[1], "--list") == 0;
    uint32_t splits = 0, seatings = 0;
    for (uint32_t players = 2; players <= kMost; ++players) {
        std::set<uint32_t> seen;
        for (uint32_t onTv2 = 1; onTv2 + 1 < 1u << players; ++onTv2) {
            const uint32_t second = static_cast<uint32_t>(std::popcount(onTv2));
            if (second > kTvMost || players - second > kTvMost) continue; // (one each at least)
            const Race r = Lay(players, onTv2);
            ++seatings;
            const bool in_order = onTv2 == ((1u << second) - 1u) << (players - second); // (the sheet: TV 1's first)
            splits += seen.insert(second).second ? 1u : 0u;
            if (!list) Check(r, onTv2);
            if (!list || !in_order) continue;
            std::printf("%u %u", players - second, second);
            for (uint32_t s = 0; s < r.screens; ++s) {
                const Cell& c = r.cell[s];
                std::printf(" %u:%u,%u,%u,%u,%u", s < players ? s + 1 : 0u, c.tv, c.col, c.row, c.cols, c.rows);
            }
            std::printf("\n");
        }
    }
    if (list) return 0;
    CheckOneTv();
    if (splits != 66) ++g_failures, std::printf("FAIL: %u splits, not the 66 there are\n", splits);
    std::printf(g_failures == 0 ? "two TVs: all clear (%u splits, %u seatings)\n" : "two TVs: failures (%u splits, %u seatings)\n", splits, seatings);
    return g_failures == 0 ? 0 : 1;
}
