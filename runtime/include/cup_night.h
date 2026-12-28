#pragma once
// "Cup N is over", its second half (docs/8-player/119 section 8; approved Dec 28): the cup's rows leave, the night's come in
// with this cup's squares empty, and row by row from the bottom its places appear, the cup's winner last, wherever their row is.
// Frames at 60 a second from the page's first. Pure, so tests/cup_score_tests.cpp can check it: the page draws it
// (front_end_page.cpp), the pads and the sounds go by the same numbers (menu_front_end_cups.part.h).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "cup_score.h"

namespace cup_night {

constexpr int kOff = -1, kDone = 1 << 20; // (as the page was before; everything shown)
constexpr int kStill = 160; // the cup's rows: 2 seconds after the page has come in
constexpr int kTurn = 20;   // a page's rows out, and in (page_change.h: 10 frames after up to 9)
constexpr int kWait = 22;   // the night's rows, still
constexpr int kStep = 5;    // a row's
constexpr int kIn = kStill + kTurn, kFirst = kIn + kTurn + kWait;

struct Reveal {
    std::vector<uint32_t> climb, winners; // who gets their place, in turn, and who won it: together, after them
    bool Won(uint32_t id) const { return std::find(winners.begin(), winners.end(), id) != winners.end(); }
    int Landed() const { return kFirst + static_cast<int>(climb.size()) * kStep; }
    // When a player's place appears (0: nothing to wait for, they weren't in the cup).
    int At(uint32_t id) const {
        if (Won(id)) return Landed();
        const auto it = std::find(climb.begin(), climb.end(), id);
        return it == climb.end() ? 0 : kFirst + static_cast<int>(it - climb.begin()) * kStep;
    }
    bool Shown(uint32_t id, int frame) const { return frame >= At(id); }
    // The gold light: on each row in its turn, on the winners' to stay.
    bool Gold(uint32_t id, int frame) const {
        const int at = At(id);
        return at > 0 && frame >= at && (Won(id) || frame < at + kStep);
    }
    int Cups(const cup_score::Player& p, int frame) const { return p.cups - (Won(p.id) && frame < Landed() ? 1 : 0); }
};

// The last cup's, by the night's table with it counted.
inline Reveal RevealOf(const cup_score::Night& night) {
    Reveal r;
    if (night.won.empty()) return r;
    const cup_score::Won& cup = night.won.back();
    r.winners = cup.winners;
    const std::vector<cup_score::Player> all = night.Standing();
    for (size_t i = all.size(); i-- > 0;) {
        if (night.Listed(all[i]) && !cup.WonBy(all[i].id) && cup.Of(all[i].id).place > 0) r.climb.push_back(all[i].id);
    }
    return r;
}

} // namespace cup_night
