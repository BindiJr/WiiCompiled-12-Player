#pragma once
// How our pages change (front_end_page.cpp), in the original's own numbers (docs/8-player/108, measured frame by frame
// from its Characters to Vehicles change, 60 frames a second):
//  - each item moves one page width sideways in 10 frames, at an even speed, after its row's delay;
//  - forward, the top row goes first both ways: out to the left, then in from the right. Back is the mirror: the bottom
//    row first, out to the right, in from the left;
//  - the new page starts when the old one's last row has gone;
//  - the title fades in place, the old one out, then the new one in, 10 frames each.
// Pure, so tests/page_change_tests.cpp can check it.
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace page_change {

constexpr float kMoveFrames = 10.0f; // one item, and the title's fade
constexpr float kLeadFrames = 1.0f;  // the new page laid out, still off the side
constexpr std::array<float, 6> kRowDelays = {0, 1, 2, 4, 6, 9}; // the original's Characters page, its rows from the top
constexpr float kLastDelay = kRowDelays.back();
// The longest change: presses are dropped for so long.
constexpr unsigned kChangeFrames = static_cast<unsigned>(2 * (kMoveFrames + kLastDelay) + kLeadFrames);

// Row `row` of `rows` (from the top): its delay. Up to six rows the original's; more share its nine frames.
inline float RowDelay(int row, int rows, bool back) {
    if (rows <= 1) return 0.0f;
    row = std::clamp(back ? rows - 1 - row : row, 0, rows - 1);
    const int last = static_cast<int>(kRowDelays.size()) - 1;
    if (rows <= last + 1) return kRowDelays[static_cast<size_t>(row)];
    const float at = static_cast<float>(row) * static_cast<float>(last) / static_cast<float>(rows - 1);
    const int i = std::min(static_cast<int>(at), last - 1);
    const float a = kRowDelays[static_cast<size_t>(i)], b = kRowDelays[static_cast<size_t>(i) + 1];
    return a + (b - a) * (at - static_cast<float>(i));
}

// How far an item is from its place `frames` into its page's way out (or in), in page widths: minus is left.
inline float Offset(float frames, float delay, bool in, bool back) {
    const float t = std::clamp((frames - delay) / kMoveFrames, 0.0f, 1.0f);
    const float away = in ? 1.0f - t : -t;
    return back ? -away : away;
}

inline float TitleOpacity(float frames, bool in) {
    const float t = std::clamp(frames / kMoveFrames, 0.0f, 1.0f);
    return in ? t : 1.0f - t;
}

struct Box {
    float x = 0, y = 0, w = 0, h = 0;
};
// Which row each item is in, from the top (`rows`: how many). An item on a bigger one (a tab on a card, a frame round it)
// goes with it, and so does one level with a low item (a rule's line, its name and its choices). Low items one right under
// the other (a text's lines, a cup's name under its picture, a list) go as one, as the original's course list does.
inline std::vector<int> RowsOf(const std::vector<Box>& items, int& rows) {
    constexpr float kEdge = 14.0f, kLow = 170.0f, kSameRow = 24.0f, kLineMin = 30.0f, kLine = 60.0f, kTouch = 7.0f;
    std::vector<size_t> order(items.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return items[a].w * items[a].h > items[b].w * items[b].h; });
    std::vector<size_t> placed, roots, root(items.size());
    for (const size_t i : order) {
        const Box& b = items[i];
        const float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
        size_t best = i;
        float bestAway = 1e9f;
        for (const size_t r : placed) {
            const Box& o = items[r];
            const float dx = std::max({o.x - cx, cx - (o.x + o.w), 0.0f}), dy = std::max({o.y - cy, cy - (o.y + o.h), 0.0f});
            if (dy > kEdge || (dx > kEdge && (o.h > kLow || dy > 0.0f || root[r] != r))) continue;
            const float away = dy * 10000.0f + dx;
            if (away < bestAway) bestAway = away, best = root[r];
        }
        root[i] = best;
        placed.push_back(i);
        if (best == i) roots.push_back(i);
    }
    std::stable_sort(roots.begin(), roots.end(), [&](size_t a, size_t b) { return items[a].y < items[b].y; });
    std::vector<int> row(items.size(), -1);
    rows = 0;
    float top = -1e9f;
    for (size_t k = 0; k < roots.size(); ++k) {
        const Box& b = items[roots[k]];
        int under = -1;
        for (size_t j = 0; j < items.size() && under < 0; ++j) {
            if (row[root[j]] < 0) continue;
            const Box& o = items[j];
            const float gap = b.y - (o.y + o.h);
            if (std::min(b.h, o.h) >= kLineMin && std::min(b.h, o.h) <= kLine && std::max(gap, -gap) <= kTouch && b.x < o.x + o.w && o.x < b.x + b.w) under = row[root[j]];
        }
        if (under < 0 && b.y - top > kSameRow) {
            ++rows;
            top = b.y;
        }
        row[roots[k]] = under >= 0 ? under : rows - 1;
    }
    for (size_t i = 0; i < items.size(); ++i) row[i] = row[root[i]];
    return row;
}

// The changes asked for (the pad read: a page chosen) and the last one the page has finished: pads count again then, or
// after kChangeFrames where nothing is drawn.
inline std::atomic<uint32_t> g_asked{0}, g_done{0};
inline std::atomic<uint32_t> g_pressed{0}, g_started{0}; // OK on a rule; on Go (or Start, wherever the focus is): for its light

} // namespace page_change
