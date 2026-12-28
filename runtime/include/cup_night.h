#pragma once
// "Cup N is over", its second half (docs/8-player/119 section 8; approved Dec 28): the cup's rows leave, the night's come in
// with this cup's squares empty, and row by row from the bottom its places appear, in a light that only climbs and stops at the
// cup's winner (the highest of them, if several); the rows above get theirs as it lands, plainly.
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
    std::vector<uint32_t> climb, above, winners; // the light's rows in turn, the last its landing; who is above it; who won
    bool lands = false;                          // (its last row is a winner's; else it goes by them all)
    static bool Has(const std::vector<uint32_t>& in, uint32_t id) { return std::find(in.begin(), in.end(), id) != in.end(); }
    bool Won(uint32_t id) const { return Has(winners, id); }
    int Landed() const { return kFirst + (static_cast<int>(climb.size()) - (lands ? 1 : 0)) * kStep; }
    // When a player's place appears (0: nothing to wait for, they weren't in the cup).
    int At(uint32_t id) const {
        const auto it = std::find(climb.begin(), climb.end(), id);
        return it != climb.end() ? kFirst + static_cast<int>(it - climb.begin()) * kStep : Has(above, id) ? Landed() : 0;
    }
    bool Shown(uint32_t id, int frame) const { return frame >= At(id); }
    // The gold light: on each row in its turn, on the winners' to stay, never above the highest of them.
    bool Gold(uint32_t id, int frame) const {
        const int at = At(id);
        return at > 0 && frame >= at && !Has(above, id) && (Won(id) || frame < at + kStep);
    }
    int Cups(const cup_score::Player& p, int frame) const { return p.cups - (Won(p.id) && frame < At(p.id) ? 1 : 0); }
};

// The last cup's, by the night's table with it counted.
inline Reveal RevealOf(const cup_score::Night& night) {
    Reveal r;
    if (night.won.empty()) return r;
    const cup_score::Won& cup = night.won.back();
    r.winners = cup.winners;
    for (const cup_score::Player& p : night.Standing()) { // (from the top: above the light until its first winner)
        if (!night.Listed(p) || (!cup.WonBy(p.id) && cup.Of(p.id).place <= 0)) continue;
        r.lands = r.lands || cup.WonBy(p.id);
        (r.lands ? r.climb : r.above).push_back(p.id);
    }
    if (!r.lands) std::swap(r.climb, r.above); // (no winner has a row)
    std::reverse(r.climb.begin(), r.climb.end());
    return r;
}

} // namespace cup_night
