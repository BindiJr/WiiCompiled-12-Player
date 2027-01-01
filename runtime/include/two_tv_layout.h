// A TV's grid for its players, and with two TVs which one each race screen is on (docs 91 and 131; no game code, every split is tested in
// tests/two_tv_layout_tests.cpp). eight_view/screens.part.h asks it as a race is set up and for every cell.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace two_tv {

inline constexpr uint32_t kOwn = 4;   // up to this many players the race has the game's own screens
inline constexpr uint32_t kMost = 12; // players, and the screens of the biggest grid
inline constexpr uint32_t kScreens = 14; // screens in all: 12 players and the two free cells of 7 and 5, or 10 and 2
inline constexpr uint32_t kEven = 8;  // the even grid for up to this many players, 4 a TV; past it kMost, 6 a TV
inline constexpr uint32_t kTvMost = 11; // players on one TV of two (the 12th is at the other)

// Each screen's TV, 0 or 1; -1 for one nobody chose for (a CPU's or a spare camera's).
using Choice = std::array<int32_t, kScreens>;

// The choices of a race of `players`: player p's is tvOf(p), and a seat nobody has claims no TV. (Booked on TV 2 the empty
// seats counted there: 9 to 11 players' picks were dropped, Dec 24, 2026, and 6 players, 3 and 3, got five screens on it,
// Jan 1, 2027.)
template <typename TvOf>
constexpr Choice ChoiceFor(uint32_t players, TvOf tvOf) {
    Choice c{};
    for (uint32_t p = 0; p < kScreens; ++p) c[p] = p < players ? static_cast<int32_t>(tvOf(p)) : -1;
    return c;
}

// A TV's grid for its number of screens, as with one TV: one whole, 2 one above the other, 3-4 in quarters, then 3x2, 4x2, 3x3
// (9) and 4x3.
constexpr uint32_t Columns(uint32_t n) { return n == 0 ? 0u : n <= 2 ? 1u : n <= 8 ? (n + 1) / 2 : n == 9 ? 3u : 4u; }
constexpr uint32_t Rows(uint32_t n) { return n <= 1 ? 1u : n <= 8 ? 2u : 3u; }
constexpr uint32_t Cells(uint32_t n) { return Columns(n) * Rows(n); }

// The race's screens on one TV for 5 or more players: a grid without free cells where there is one. wide: a 32:9-class window
// (kWide), where 9 and more are in two rows (doc 74).
inline constexpr float kWide = 2.9f;
constexpr uint32_t OneTvScreens(uint32_t players, bool wide) {
    return players <= 6 ? 6u : players <= 8 ? 8u : wide ? (players <= 10 ? 10u : 12u) : players == 9 ? 9u : 12u;
}
constexpr uint32_t OneTvColumns(uint32_t screens, bool wide) { return wide && screens > 8 ? screens / 2 : Columns(screens); }
constexpr uint32_t OneTvRows(uint32_t screens, bool wide) { return wide && screens > 8 ? 2u : Rows(screens); }

// The race's screens with two TVs for 5 or more players (2-4: as many as players, Small).
constexpr uint32_t ScreensFor(uint32_t players) { return players > kEven ? kMost : kEven; }

struct Split {
    bool uneven = false; // false: the even grid, half the screens on each TV (EvenCell)
    bool small = false;  // 2-4 players (Small)
    bool own = false;    // 5-12 players, each TV laid out for its own players alone (Own)
    uint32_t screens = 0;                     // all of them, the players' first
    std::array<uint32_t, 2> players{};        // small and own: the players on each TV
    std::array<uint32_t, 2> count{}, cols{};  // each TV's screens and columns
    std::array<uint8_t, kScreens> side{}, index{}; // each screen's TV and cell there (row by row)
};

// A screen's place: its TV, and its column and row in that TV's grid.
struct Cell {
    uint32_t tv = 0, col = 0, row = 0, cols = 1, rows = 1;
};

constexpr std::array<uint32_t, 2> Count(const Choice& choice, uint32_t screens) {
    std::array<uint32_t, 2> n{};
    for (uint32_t s = 0; s < screens && s < kScreens; ++s) {
        if (choice[s] == 0 || choice[s] == 1) ++n[static_cast<uint32_t>(choice[s])];
    }
    return n;
}

// The even grid: which cell (0 to N/2 - 1 on TV 1, the rest on TV 2) screen `screen` takes. The screens with a choice go to
// their TV in screen order; the others fill the cells left, in order. With no choice at all it is the screen itself.
constexpr uint32_t EvenCell(const Choice& choice, uint32_t screens, uint32_t screen) {
    const uint32_t half = screens / 2;
    if (screen >= screens || screens > kMost) return screen;
    const auto count = Count(choice, screens);
    if (count[0] + count[1] == 0 || count[0] > half || count[1] > half) return screen;
    std::array<uint32_t, kMost> cell{};
    std::array<bool, kMost> used{};
    std::array<uint32_t, 2> next{0, half};
    const auto chose = [&](uint32_t s) { return choice[s] == 0 || choice[s] == 1; };
    for (uint32_t s = 0; s < screens; ++s) {
        if (chose(s)) used[cell[s] = next[static_cast<uint32_t>(choice[s])]++] = true;
    }
    for (uint32_t s = 0, free = 0; s < screens; ++s) {
        if (chose(s)) continue;
        while (used[free]) ++free;
        used[cell[s] = free] = true;
    }
    return cell[screen];
}

// n[t] screens on TV t: those with a choice in screen order, the others in the cells left.
constexpr Split Fill(const Choice& choice, uint32_t screens, const std::array<uint32_t, 2>& n) {
    Split out;
    out.uneven = true;
    out.screens = screens;
    out.count = n;
    out.cols = {Columns(n[0]), Columns(n[1])};
    std::array<uint32_t, 2> next{};
    for (const bool chosen : {true, false}) {
        for (uint32_t s = 0; s < screens; ++s) {
            if ((choice[s] == 0 || choice[s] == 1) != chosen) continue;
            const uint32_t t = chosen ? static_cast<uint32_t>(choice[s]) : next[0] < n[0] ? 0u : 1u;
            out.side[s] = static_cast<uint8_t>(t);
            out.index[s] = static_cast<uint8_t>(next[t]++);
        }
    }
    return out;
}

// More screens chosen for one TV than half the grid has, and not Own's: the others (CPUs' and TV screens) fill the free cells
// of TV 1, then TV 2's, then the TV with fewer screens grows. More than kTvMost on one: the even grid.
constexpr Split Uneven(const Choice& choice, uint32_t screens) {
    const auto count = Count(choice, screens);
    const uint32_t half = screens / 2, most = std::max(count[0], count[1]);
    if (screens % 2 != 0 || screens > kMost || most <= half || most > kTvMost) return {};
    std::array<uint32_t, 2> n = count;
    for (uint32_t u = screens - count[0] - count[1]; u > 0; --u) {
        uint32_t t = n[0] < Cells(n[0]) ? 0u : n[1] < Cells(n[1]) ? 1u : n[0] <= n[1] ? 0u : 1u;
        if (n[t] >= kTvMost) t ^= 1u;
        ++n[t];
    }
    return Fill(choice, screens, n);
}

// 5-12 players who all chose, somebody on each TV: each TV is laid out for its own players alone, as one TV is. A spare camera
// takes every cell that is free anyway (one with 3, 5, 7 or 11 players on a TV, two with 10), up to kScreens in all. Both TVs with 4, or 6, cells in use: the even grid (uneven false).
constexpr Split Own(Choice choice, uint32_t players) {
    if (players <= kOwn || players > kMost) return {};
    const auto count = Count(choice, players);
    if (count[0] + count[1] != players || count[0] == 0 || count[1] == 0 || std::max(count[0], count[1]) > kTvMost) return {};
    std::array<uint32_t, 2> n = count;
    uint32_t screens = players;
    // (The TV with more players first: its camera is the director's, a TV with 3 has the game's rotation.)
    const uint32_t big = count[1] > count[0] ? 1u : 0u;
    for (const uint32_t t : {big, big ^ 1u}) {
        while (n[t] < Cells(n[t]) && screens < kScreens) {
            choice[screens++] = static_cast<int32_t>(t);
            ++n[t];
        }
    }
    if (n[0] == n[1] && (n[0] == kEven / 2 || n[0] == kMost / 2)) return {};
    Split out = Fill(choice, screens, n);
    out.players = count;
    out.own = true;
    return out;
}

// 2-4 players, somebody on each TV: only their own screens, and the course camera in the empty quarter of a TV with 3.
// uneven false: nobody on a TV, or a player without a choice.
constexpr Split Small(Choice choice, uint32_t players) {
    if (players < 2 || players > kOwn) return {};
    const auto count = Count(choice, players);
    if (count[0] + count[1] != players || count[0] == 0 || count[1] == 0) return {};
    std::array<uint32_t, 2> n = count;
    uint32_t screens = players;
    for (uint32_t t = 0; t < 2; ++t) {
        if (count[t] == 3) choice[screens++] = static_cast<int32_t>(t), ++n[t];
    }
    Split out = Fill(choice, screens, n);
    out.players = count;
    out.small = true;
    return out;
}

// A race of 5 or more on a grid of `screens`; `spectators`: how many racers past the first four can have a screen.
constexpr Split ForRace(const Choice& choice, uint32_t players, uint32_t screens, uint32_t spectators) {
    const Split own = Own(choice, players);
    return own.own && players - kOwn <= spectators ? own : Uneven(choice, screens);
}

constexpr Cell CellOf(const Split& split, const Choice& choice, uint32_t screens, uint32_t screen) {
    if (split.uneven) {
        const uint32_t t = split.side[screen], i = split.index[screen], cols = split.cols[t];
        return {t, i % cols, i / cols, cols, Rows(split.count[t])};
    }
    const uint32_t half = screens / 2, cell = EvenCell(choice, screens, screen), i = cell % half, cols = Columns(half);
    return {cell / half, i % cols, i / cols, cols, Rows(half)};
}

} // namespace two_tv
