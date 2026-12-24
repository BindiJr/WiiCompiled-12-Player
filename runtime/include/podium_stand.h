// Who stands where on the podium when more stand there than the game has places for (docs/8-player/116; no game code,
// tested in tests/podium_stand_tests.cpp): one row along the stand, spaced and ordered by how far each character reaches
// in its podium pose.
#pragma once

#include "podium_reach.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <vector>

namespace podium_stand {

constexpr float kStandWidth = 1250.0f; // the game's stand, across
constexpr int kGap = 6;                // between two outlines, at least
constexpr int kLeast = 80;             // from middle to middle, at least (an arm over a small one's head)
constexpr float kStep = 100.0f;        // forward, every second one of a row too long to stand level
constexpr float kShift = 40.0f;        // (enough for a hand to pass a hand)
constexpr float kSeen = 1210.0f / (1210.0f - kStep); // how much bigger that looks, from the camera's stop for a long row

struct Figure {
    uint32_t order = 0;     // on the stand, 0 the best
    uint32_t character = 0; // (a row of kReach: ReachOf)
    float x = 0.0f;         // from the middle, as the camera sees it: over the row's own depth
    bool front = false;     // a step forward
    float forward = 0.0f;   // that step, and in the very longest rows kShift for every second one at a depth
    float Scale() const { return front ? kSeen : 1.0f; }
    float Place() const { return x / Scale(); } // from the middle, on the stand
};
struct Row {
    std::vector<Figure> figures; // left to right
    float left = 0.0f, right = 0.0f; // how far the outlines go from the middle
    float pass = 1.0f;    // under 1: a stepped row too long even so, arms pass this much further over their neighbours
    float squeeze = 1.0f; // under 1: still too long, those at one depth this much nearer than clear
    bool stepped = false;
};

// (A Mii: 24 on, six outfits a size, two of them a man's and a woman's never measured, taken as the first two.)
inline const Outline& ReachOf(uint32_t character) {
    if (character < 24) return kReach[character];
    const uint32_t size = std::min((character - 24) / 6, 2u), outfit = (character - 24) % 6;
    return kReach[24 + size * 4 + (outfit < 4 ? outfit : outfit - 4)];
}
inline int Reach(uint32_t character, bool right) {
    int most = 0;
    for (const Band& b : ReachOf(character)) most = std::max<int>(most, right ? b.right : b.left);
    return most;
}
inline int Height(uint32_t character) { // in bands
    int top = 0;
    for (size_t h = 0; h < kBands; ++h) {
        if (ReachOf(character)[h].left + ReachOf(character)[h].right != 0) top = static_cast<int>(h) + 1;
    }
    return top;
}

// How far a face goes in its dance: a figure in front keeps off it. (Seen in the same pictures as kReach. The two Bowsers and
// Donkey Kong lean over to the right; a little more there, as the camera nears.)
inline Band FaceOf(uint32_t character) {
    switch (character) {
    case 3: return {40, 85};
    case 9: return {36, 50};
    case 11: return {40, 40};
    case 19: return {62, 66}; // (King Boo is all face)
    case 21: return {36, 78};
    case 22: return {40, 38};
    default: return {34, 34};
    }
}

// Level neighbours, `a` on the left: their middles this far apart and no outline touches the other, at any height.
inline int Apart(uint32_t a, uint32_t b) {
    int most = kLeast;
    for (size_t h = 0; h < kBands; ++h) {
        const Band l = ReachOf(a)[h], r = ReachOf(b)[h];
        if (l.left + l.right == 0 || r.left + r.right == 0) continue;
        most = std::max(most, l.right + r.left + kGap);
    }
    return most;
}
// Neighbours a step apart: arms may pass, but the one in front keeps off the other's face (its top three bands).
inline int ApartStepped(uint32_t a, uint32_t b, bool aInFront) {
    const uint32_t front = aInFront ? a : b, back = aInFront ? b : a;
    int most = kLeast;
    const int top = back == 23 ? 7 : Height(back); // (Rosalina's Luma flies above her)
    for (int h = std::max(0, top - 3); h < top; ++h) {
        const Band f = ReachOf(front)[static_cast<size_t>(h)];
        if (f.left + f.right != 0) most = std::max(most, static_cast<int>(std::ceil(static_cast<float>(aInFront ? f.right : f.left) * kSeen)) + (aInFront ? FaceOf(back).left : FaceOf(back).right));
    }
    return most;
}

// The order with the least sum of squared distances, which puts wide next to narrow: over all orders, `allowed` saying who
// may stand at a position. The same figures give the same order.
template <class Cost, class Allowed>
std::vector<uint32_t> BestOrder(uint32_t n, const Cost& cost, const Allowed& allowed, int64_t* total) {
    constexpr int64_t kNone = std::numeric_limits<int64_t>::max();
    const uint32_t sets = 1u << n;
    std::vector<int64_t> best(static_cast<size_t>(sets) * n, kNone);
    std::vector<uint8_t> from(static_cast<size_t>(sets) * n, 0xFF);
    for (uint32_t i = 0; i < n; ++i) {
        if (allowed(i, 0u)) best[(size_t{1} << i) * n + i] = 0;
    }
    for (uint32_t set = 1; set < sets; ++set) {
        uint32_t position = 0;
        for (uint32_t s = set; s != 0; s &= s - 1) ++position;
        for (uint32_t i = 0; i < n; ++i) {
            const int64_t so = best[static_cast<size_t>(set) * n + i];
            if (so == kNone) continue;
            for (uint32_t j = 0; j < n; ++j) {
                if ((set >> j & 1u) != 0 || !allowed(j, position)) continue;
                const int64_t d = cost(i, j, position), sum = so + d * d;
                const size_t to = static_cast<size_t>(set | 1u << j) * n + j;
                if (sum < best[to]) {
                    best[to] = sum;
                    from[to] = static_cast<uint8_t>(i);
                }
            }
        }
    }
    uint32_t set = sets - 1, end = 0;
    for (uint32_t i = 1; i < n; ++i) {
        if (best[static_cast<size_t>(set) * n + i] < best[static_cast<size_t>(set) * n + end]) end = i;
    }
    if (total != nullptr) *total = best[static_cast<size_t>(set) * n + end];
    std::vector<uint32_t> order(n);
    for (uint32_t p = n; p-- > 0;) {
        order[p] = end;
        const uint32_t before = from[static_cast<size_t>(set) * n + end];
        set &= ~(1u << end);
        end = before;
    }
    return order;
}

// Middles for a row: each at least its distance from its neighbour (times `pass`, but never under kLeast, plus `extra`),
// and in a stepped row clear of the next one at its own depth (times `squeeze`). Returns the whole row's width, outlines included.
inline float Spread(std::vector<Figure>& row, bool stepped, float pass, float squeeze, float extra) {
    float left = 0.0f, right = 0.0f;
    for (size_t i = 0; i < row.size(); ++i) {
        Figure& f = row[i];
        if (i == 0) {
            f.x = 0.0f;
        } else {
            const Figure& p = row[i - 1];
            f.x = p.x + std::max(static_cast<float>(kLeast), pass * static_cast<float>(stepped ? ApartStepped(p.character, f.character, p.front) : Apart(p.character, f.character))) + extra;
            if (stepped && i > 1) f.x = std::max(f.x, row[i - 2].x + squeeze * f.Scale() * static_cast<float>(Apart(row[i - 2].character, f.character)));
        }
        left = std::max(left, f.Scale() * static_cast<float>(Reach(f.character, false)) - f.x);
        right = std::max(right, f.x + f.Scale() * static_cast<float>(Reach(f.character, true)));
    }
    return left + right;
}

// A stepped row's leftover room, shared: the ends out to the stand's, then each to where the room to its two neighbours is
// even, as far as Spread's distances let it.
inline void Balance(std::vector<Figure>& row, float pass, float squeeze) {
    const auto n = static_cast<int>(row.size());
    const auto at = [&](int i) -> Figure& { return row[static_cast<size_t>(i)]; };
    const auto least = [&](int a, int b) { // (a on the left, one or two along)
        const Figure &l = at(a), &r = at(b);
        if (b - a == 1) return std::max(static_cast<float>(kLeast), pass * static_cast<float>(ApartStepped(l.character, r.character, l.front)));
        return squeeze * l.Scale() * static_cast<float>(Apart(l.character, r.character));
    };
    const auto edge = [&](int i, bool right) { return at(i).Scale() * static_cast<float>(Reach(at(i).character, right)); };
    for (int turn = 0; turn < 300; ++turn) {
        for (int k = 0; k < n; ++k) {
            const int i = turn % 2 == 0 ? n - 1 - k : k;
            float low = -kStandWidth * 0.5f + edge(i, false), high = kStandWidth * 0.5f - edge(i, true);
            for (int d = 1; d <= 2; ++d) {
                if (i - d >= 0) low = std::max(low, at(i - d).x + least(i - d, i));
                if (i + d < n) high = std::min(high, at(i + d).x - least(i, i + d));
            }
            if (low > high) continue; // (as tight as it gets)
            float to = i == 0 ? low : high;
            if (i > 0 && i < n - 1) {
                const float l = at(i - 1).x + static_cast<float>(Apart(at(i - 1).character, at(i).character));
                const float r = at(i + 1).x - static_cast<float>(Apart(at(i).character, at(i + 1).character));
                to = std::clamp((l + r) * 0.5f, low, high);
            }
            at(i).x = to;
        }
    }
}

// `left` and `right`: a tie's two teams, each kept to its half. Or one team, all in `left` with `right` empty: its best
// (order 0) in the middle, the others anywhere.
inline Row Place(const std::vector<Figure>& left, const std::vector<Figure>& right) {
    constexpr float kMostExtra = 45.0f; // (a short row stays together)
    std::vector<Figure> all = left;
    all.insert(all.end(), right.begin(), right.end());
    Row out;
    const auto n = static_cast<uint32_t>(all.size()), half = static_cast<uint32_t>(left.size());
    if (n == 0) return out;
    const bool one = right.empty();
    const auto allowed = [&](uint32_t i, uint32_t position) {
        if (one) return (all[i].order == 0) == (position == n / 2);
        return (i < half) == (position < half);
    };
    const auto arrange = [&](const std::vector<uint32_t>& order, bool stepped, bool evenInFront) {
        std::vector<Figure> row;
        for (uint32_t p = 0; p < n; ++p) {
            row.push_back(all[order[p]]);
            row.back().front = stepped && (p % 2 == 0) == evenInFront;
        }
        return row;
    };
    int64_t total = 0;
    out.figures = arrange(BestOrder(n, [&](uint32_t a, uint32_t b, uint32_t) { return Apart(all[a].character, all[b].character); }, allowed, &total), false, false);
    if (Spread(out.figures, false, 1.0f, 1.0f, 0.0f) > kStandWidth) {
        out.stepped = true;
        int64_t least = std::numeric_limits<int64_t>::max();
        for (const bool evenInFront : {false, true}) {
            const std::vector<uint32_t> order = BestOrder(
                n, [&](uint32_t a, uint32_t b, uint32_t position) { return ApartStepped(all[a].character, all[b].character, ((position - 1) % 2 == 0) == evenInFront); },
                allowed, &total);
            if (total < least) {
                least = total;
                out.figures = arrange(order, true, evenInFront);
            }
        }
        // Then any swap within a team that fits better. What gives, in order: hands of two at one depth, a little (they get
        // kShift), then how clear a face is of its neighbour's arms, then hands again.
        const auto fit = [&](std::vector<Figure>& row) {
            std::array<int, 3> to{100, 100, 0}; // pass, squeeze, room left
            const auto width = [&] { return Spread(row, true, static_cast<float>(to[0]) * 0.01f, static_cast<float>(to[1]) * 0.01f, 0.0f); };
            while (to[1] > 85 && width() > kStandWidth) --to[1];
            while (to[0] > 50 && width() > kStandWidth) --to[0];
            while (to[1] > 50 && width() > kStandWidth) --to[1];
            to[2] = static_cast<int>(kStandWidth - width());
            return to;
        };
        std::array<int, 3> best = fit(out.figures);
        for (bool better = best[0] < 100 || best[1] < 100; better;) {
            better = false;
            for (uint32_t a = 0; a < n; ++a) {
                for (uint32_t b = a + 1; b < n; ++b) {
                    if (one ? a == n / 2 || b == n / 2 : (a < half) != (b < half)) continue;
                    std::vector<Figure> row = out.figures;
                    std::swap(row[a], row[b]);
                    std::swap(row[a].front, row[b].front);
                    const std::array<int, 3> to = fit(row);
                    if (to <= best) continue;
                    best = to;
                    out.figures = row;
                    better = true;
                }
            }
        }
        out.pass = static_cast<float>(best[0]) * 0.01f;
        out.squeeze = static_cast<float>(best[1]) * 0.01f;
    }
    float extra = 0.0f;
    while (!out.stepped && extra < kMostExtra && Spread(out.figures, out.stepped, out.pass, out.squeeze, extra + 1.0f) <= kStandWidth) extra += 1.0f;
    const float width = Spread(out.figures, out.stepped, out.pass, out.squeeze, extra);
    float first = 0.0f;
    for (const Figure& f : out.figures) first = std::max(first, f.Scale() * static_cast<float>(Reach(f.character, false)) - f.x);
    for (Figure& f : out.figures) f.x += first - width * 0.5f;
    if (out.stepped) Balance(out.figures, out.pass, out.squeeze);
    for (uint32_t p = 0; p < n; ++p) {
        Figure& f = out.figures[p];
        f.forward = (f.front ? kStep : 0.0f) + (out.squeeze < 1.0f && p % 4 >= 2 ? kShift : 0.0f);
    }
    for (const Figure& f : out.figures) {
        out.left = std::max(out.left, f.Scale() * static_cast<float>(Reach(f.character, false)) - f.x);
        out.right = std::max(out.right, f.x + f.Scale() * static_cast<float>(Reach(f.character, true)));
    }
    return out;
}

} // namespace podium_stand
