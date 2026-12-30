// Which side of its kart a name tag is on, and when it shows. The rule alone: no game, no drawing (unit test
// runtime/tests/name_tag_fit_tests.cpp; the game's side is name_tags.part.h).
//
// A tag is one rigid picture on its kart, as in the game: it never slides, bends or changes size. It has two shapes, the
// game's (up and to the right) and its mirror (up and to the left):
//   - it comes up on the game's side if it fits there, inside the HUD's margin and clear of the HUD, else on the other;
//   - it keeps that side as long as it fits. When it is about to stop fitting it fades out, and in again on the other side if
//     it fits there;
//   - when it fits on neither it stays away until one has fitted for a while.
// It looks a little ahead, so a tag is gone before it reaches the margin. A small screen shows one tag, the nearest that fits,
// until that one drops out; where there are more, a farther tag gives way to a nearer one.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace name_tag {
struct Box {
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0; // y up
    float W() const { return x1 - x0; }
    float H() const { return y1 - y0; }
};
inline bool Hits(const Box& a, const Box& b, float gap = 0.0f) {
    return a.x0 < b.x1 + gap && b.x0 < a.x1 + gap && a.y0 < b.y1 + gap && b.y0 < a.y1 + gap;
}
inline bool Within(const Box& a, const Box& cell, float slack = 0.05f) {
    return a.x0 >= cell.x0 - slack && a.x1 <= cell.x1 + slack && a.y0 >= cell.y0 - slack && a.y1 <= cell.y1 + slack;
}
inline Box Mirrored(const Box& b) { return {-b.x1, -b.x0, b.y0, b.y1}; }

constexpr uint32_t kMostTags = 4, kMostBoxes = 12;
struct Tag { // this frame's; the boxes in its own units from the kart, on the game's side
    int32_t racer = -1;
    float x = 0, y = 0;  // the kart, in the screen's units
    float depth = 0;     // how far away it is
    float scale = 1;
    Box body;            // the name, coins and portrait over the line's level part
    Box stem;            // the line's slanted part
};
struct Screen {
    Box cell;
    float marginX = 0, marginY = 0, marginTop = 0; // the HUD's own; less at the top, where only the item frame is
    Box Inside(float pad = 0) const { return {cell.x0 + marginX + pad, cell.x1 - marginX - pad, cell.y0 + marginY + pad, cell.y1 - marginTop - pad}; }
    std::array<Box, kMostBoxes> taken{};
    uint32_t count = 0;
    uint32_t most = kMostTags; // tags shown at once
    void Take(const Box& b) {
        if (count < taken.size() && b.x1 > b.x0 && b.y1 > b.y0) taken[count++] = b;
    }
};
struct State { // one a racer, kept from frame to frame
    int32_t racer = -1;
    float x = 0, y = 0, vx = 0, vy = 0;       // its kart, and how it moves a frame
    float alpha = 0;                          // 0 to 255
    uint32_t rank = kMostTags;                // its turn last frame: 0 the nearest
    uint32_t held = 0;                        // frames on this side
    std::array<uint32_t, 2> fits{};           // frames each side has fitted
    uint32_t wait = 0;                        // frames a side has to have fitted before it comes up
    uint32_t turns = 0;                       // changes of side so far
    bool left = false, on = false;            // its side; and whether it is there, or coming up
    bool turning = false;                     // going out to come up on the other side
};
struct Spot {
    bool left = false;
    float alpha = 255;
};

// In 60ths of a second.
constexpr uint32_t kOutFrames = 8, kInFrames = 15;    // our fades (the game's own, as a racer gets a tag or loses it, are 30)
constexpr uint32_t kAhead = 8, kComeAhead = 40;       // how far ahead it has to fit: to stay, and to come up
constexpr uint32_t kFirstAfter = 6;                     // it comes up once it has fitted this long,
constexpr uint32_t kBackAfter = 30;                    // comes back after this long,
constexpr uint32_t kSettle = 90;                       // or this long, if it had been there for less than that
constexpr float kComePad = 0.02f;                      // room to spare to come up, of the screen's width

inline Box At(const Tag& t, const Box& b, bool left, float dx = 0, float dy = 0) {
    const Box o = left ? Mirrored(b) : b;
    return {t.x + dx + t.scale * o.x0, t.x + dx + t.scale * o.x1, t.y + dy + t.scale * o.y0, t.y + dy + t.scale * o.y1};
}
inline bool InsideMargin(const Screen& s, const Tag& t, bool left, float slack = 0.05f) {
    return Within(At(t, t.body, left), s.Inside(), slack) && Within(At(t, t.stem, left), s.Inside(), slack);
}

class Placer {
public:
    // One screen's tags, `frames` 60ths of a second after the last time.
    static void Place(const Screen& screen, const Tag* tags, State* states, Spot* spots, uint32_t n, uint32_t frames) {
        n = std::min(n, kMostTags);
        frames = std::min(frames, 30u);
        std::array<uint32_t, kMostTags> order{};
        std::array<float, kMostTags> key{};
        for (uint32_t i = 0; i < n; ++i) {
            State& s = states[i];
            const Tag& t = tags[i];
            const bool fresh = s.racer != t.racer;
            if (fresh) s = {}, s.racer = t.racer;
            else if (frames > 0) {
                const float k = std::min(1.0f, 0.25f * static_cast<float>(frames)), f = static_cast<float>(frames);
                s.vx += k * ((t.x - s.x) / f - s.vx), s.vy += k * ((t.y - s.y) / f - s.vy);
            }
            s.x = t.x, s.y = t.y;
            order[i] = i;
            key[i] = t.depth * (1.0f + 0.25f * static_cast<float>(std::min(s.rank, 2u))); // (two karts racing each other don't take turns)
        }
        std::sort(order.begin(), order.begin() + n, [&](uint32_t a, uint32_t b) { return key[a] != key[b] ? key[a] < key[b] : a < b; });
        Placer p(screen, tags, states);
        // Those that are there first: a screen's one tag is kept until it drops out, not given to whoever comes nearer.
        const auto there = [&](uint32_t i) { return states[i].on || states[i].turning || states[i].alpha > 0; };
        uint32_t used = 0;
        for (uint32_t i = 0; i < n; ++i) used += there(i);
        for (uint32_t turn = 0; turn < n; ++turn) {
            const uint32_t i = order[turn];
            const bool was = there(i);
            p.One(i, was || used < screen.most, frames);
            if (!was && there(i)) ++used;
            states[i].rank = turn;
            spots[i] = {states[i].left, states[i].alpha};
        }
    }

private:
    Placer(const Screen& s, const Tag* tags, State* states) : screen_(s), tags_(tags), states_(states) {}
    // Whether the tag fits on a side now, and where it will be `ahead` frames on.
    bool Fits(uint32_t i, bool left, float ahead, float pad) const {
        const Tag& t = tags_[i];
        const Box inside = screen_.Inside(pad);
        for (const float f : {0.0f, ahead}) {
            const Box body = At(t, t.body, left, f * states_[i].vx, f * states_[i].vy), stem = At(t, t.stem, left, f * states_[i].vx, f * states_[i].vy);
            if (!Within(body, inside) || !Within(stem, inside)) return false;
            for (uint32_t k = 0; k < screen_.count; ++k)
                if (Hits(body, screen_.taken[k], pad) || Hits(stem, screen_.taken[k], pad)) return false;
            for (uint32_t k = 0; k < nearer_; ++k) { // (a nearer kart's tag)
                const uint32_t o = near_[k];
                const Box other = At(tags_[o], tags_[o].body, states_[o].left, f * states_[o].vx, f * states_[o].vy);
                if (Hits(body, other, pad) || Hits(stem, other, pad)) return false;
            }
        }
        return true;
    }
    void One(uint32_t i, bool may, uint32_t frames) {
        State& s = states_[i];
        const float pad = kComePad * screen_.cell.W();
        for (uint32_t side = 0; side < 2; ++side)
            s.fits[side] = Fits(i, side == 1, static_cast<float>(kComeAhead), pad) ? s.fits[side] + std::max(1u, frames) : 0;
        if (s.on) {
            s.held += frames;
            if (!Fits(i, s.left, static_cast<float>(kAhead), 0.0f)) {
                s.on = false;
                s.turning = s.fits[s.left ? 0 : 1] > 0 && s.held >= kSettle;
                s.wait = s.held >= kSettle ? kBackAfter : kSettle;
                s.fits[s.left ? 1 : 0] = 0;
            }
        }
        if (!s.on && s.alpha <= 0) {
            const auto ready = [&](uint32_t side) { return s.fits[side] > (s.turning && side == (s.left ? 0u : 1u) ? 0u : std::max(kFirstAfter, s.wait)); };
            const bool right = ready(0), left = ready(1);
            if (may && (right || left)) {
                const bool to = !right;
                if (to != s.left && s.turning) ++s.turns;
                s.left = to, s.on = true, s.held = 0;
            }
            s.turning = false;
        }
        const float step = static_cast<float>(frames) * 255.0f;
        if (s.on) s.alpha = std::min(255.0f, s.alpha + step / static_cast<float>(kInFrames));
        else s.alpha = std::max(0.0f, s.alpha - step / static_cast<float>(kOutFrames));
        // (Never past the margin, whatever its kart did.)
        if (s.alpha > 0 && !InsideMargin(screen_, tags_[i], s.left)) s.alpha = 0;
        if (s.alpha > 0) near_[nearer_++] = i;
    }

    const Screen& screen_;
    const Tag* tags_;
    State* states_;
    std::array<uint32_t, kMostTags> near_{};
    uint32_t nearer_ = 0;
};
} // namespace name_tag
