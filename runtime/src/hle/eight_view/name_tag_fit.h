// Which name tag a small screen shows, and on which side of its kart. The rule alone: no game, no drawing (unit test
// runtime/tests/name_tag_fit_tests.cpp; the game's side is name_tags.part.h).
//
// A tag is one rigid picture on its kart, as in the game, and it shows whenever the game shows it, also half off the screen:
//   - a screen has one: the nearest kart's, kept until the game takes it away;
//   - it is up and to the right, as in the game. Only when it comes up with most of its name past the right edge, and its
//     mirror (up and to the left) shows more of the name, it is that. It keeps its side until it is gone.
#pragma once
#include <algorithm>
#include <cstdint>

namespace name_tag {
struct Box {
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0; // y up
    float W() const { return x1 - x0; }
    float H() const { return y1 - y0; }
};
constexpr uint32_t kMostTags = 4;
struct Tag { // this frame's; the boxes in its own units from the kart, on the game's side
    int32_t racer = -1;
    float x = 0, y = 0; // the kart, in the screen's units
    float depth = 0;    // how far away it is
    float scale = 1;
    Box body;           // the name, coins and portrait over the line's level part
    Box name;           // the name's letters, in it
};
// How far a tag's content moves to be on the other side: the whole box is mirrored, what is in it isn't turned round.
inline float MirrorShift(const Box& body) { return -body.x1 - body.x0; }
// The share of a tag's name that is on the screen.
inline float NameShown(const Box& cell, const Tag& t, bool left) {
    const float dx = left ? MirrorShift(t.body) : 0.0f;
    const Box b{t.x + t.scale * (t.name.x0 + dx), t.x + t.scale * (t.name.x1 + dx), t.y + t.scale * t.name.y0, t.y + t.scale * t.name.y1};
    if (b.W() <= 0 || b.H() <= 0) return 0;
    const float w = std::min(b.x1, cell.x1) - std::max(b.x0, cell.x0), h = std::min(b.y1, cell.y1) - std::max(b.y0, cell.y0);
    return std::max(0.0f, w) * std::max(0.0f, h) / (b.W() * b.H());
}
inline bool ComesUpLeft(const Box& cell, const Tag& t) {
    const float past = t.x + t.scale * t.name.x1 - cell.x1;
    return past > 0.5f * t.scale * t.name.W() && NameShown(cell, t, true) > NameShown(cell, t, false);
}

constexpr float kFade = 8.5f; // of 255 a frame, as the game's
struct Screen { // one screen's tag, kept from frame to frame
    int32_t racer = -1;
    bool left = false;
    float alpha = 0; // 0 to 255: the game may have had this racer's tag up already, behind the one before it
    // The tag to show of those the game has up, -1 for none, `frames` 60ths of a second after the last time.
    int32_t Pick(const Box& cell, const Tag* tags, uint32_t n, uint32_t frames) {
        int32_t it = -1;
        for (uint32_t i = 0; i < n; ++i)
            if (tags[i].racer == racer) it = static_cast<int32_t>(i);
        if (it < 0) {
            for (uint32_t i = 0; i < n; ++i)
                if (it < 0 || tags[i].depth < tags[it].depth) it = static_cast<int32_t>(i);
            *this = {};
            if (it < 0) return -1;
            racer = tags[it].racer, left = ComesUpLeft(cell, tags[it]);
        }
        alpha = std::min(255.0f, alpha + kFade * static_cast<float>(frames));
        return it;
    }
};
} // namespace name_tag
