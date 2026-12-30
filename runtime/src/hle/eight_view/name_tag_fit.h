// Where a name tag goes on its player's screen so it can be read whole. The rule alone: no game, no drawing (unit test
// runtime/tests/name_tag_fit_tests.cpp; the game's side is name_balloons.part.h).
//
// The game puts a tag's foot on its kart and the name always up and to the right of it, wherever that ends up. That spot is
// the tag's home here too, and it stays there whenever it can. Otherwise, in this order:
//   - near an edge it slides along until all of it is inside;
//   - where a HUD number, the item frame, the map or a nearer kart's tag is, it takes the nearest clear spot;
//   - if none is clear at full size it is drawn at 90%, then 80%;
//   - then it fades out.
// The foot never leaves the kart. A tag keeps the spot it has until that is no longer clear, goes home only once home has been
// clear for a while, and eases over.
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
inline float Shared(const Box& a, const Box& b) {
    return std::max(0.0f, std::min(a.x1, b.x1) - std::max(a.x0, b.x0)) * std::max(0.0f, std::min(a.y1, b.y1) - std::max(a.y0, b.y0));
}
inline bool Within(const Box& a, const Box& cell, float slack = 0.05f) {
    return a.x0 >= cell.x0 - slack && a.x1 <= cell.x1 + slack && a.y0 >= cell.y0 - slack && a.y1 <= cell.y1 + slack;
}

constexpr uint32_t kMostTags = 4, kMostBoxes = 12;
// A tag as the layout has it, in its own units from the kart: the name, coins and portrait over the line's level part, and the
// two ends of its slanted part.
struct Shape {
    Box body;
    float footX = 0, footY = 0, bendX = 0, bendY = 0;
    float lo = -1e9f, hi = 1e9f; // from here to here the level part may go: the screen's margins, from the kart
};
struct Tag { // this frame's, in the screen's units
    int32_t racer = -1;
    float x = 0, y = 0;  // the kart
    float depth = 0;     // how far away it is
    float scale = 1;
    Shape shape;
};
struct Screen {
    Box cell;
    float marginX = 0, marginY = 0; // the HUD's own, all round: a tag stays inside it
    Box Inside() const { return {cell.x0 + marginX, cell.x1 - marginX, cell.y0 + marginY, cell.y1 - marginY}; }
    std::array<Box, kMostBoxes> taken{};
    uint32_t count = 0;
    Box ahead;           // the player's own kart and the road just past it
    void Take(const Box& b) {
        if (count < taken.size() && b.x1 > b.x0 && b.y1 > b.y0) taken[count++] = b;
    }
};
struct State { // kept from frame to frame
    int32_t racer = -1;
    float dx = 0, dy = 0;        // where it goes, from home
    float restX = 0, restY = 0;  // what is left of the way there
    float kartX = 0, kartY = 0;
    float size = 1, drawn = 1;   // its size, and on the way to it
    float alpha = 0;             // 0 to 255
    uint32_t rank = 0;           // its turn last frame: 0 the nearest
    uint32_t clear = 0, roomy = 0, back = 0; // frames home has been clear, a bigger size, and any spot while hidden
    uint32_t moves = 0;          // changes of spot so far
    bool away = false, hidden = false;
    bool left = false;           // hidden because its kart left the screen, not for want of room
};
struct Spot {
    float dx = 0, dy = 0, size = 1, alpha = 255;
};

constexpr float kFade = 8.5f;              // of 255 a frame: the game's own fade (chara_name_fade_in_out)
constexpr float kOut = 3 * kFade;          // where it is, it lies over something: out of there quicker
constexpr float kEase = 0.68f;             // of the way left, a frame
constexpr uint32_t kHomeAfter = 30, kBackAfter = 20, kGrowAfter = 30, kInViewAfter = 4;
constexpr std::array<float, 3> kSizes = {1.0f, 0.9f, 0.8f};

inline Box BodyAt(const Tag& t, float size, float dx, float dy) {
    const float s = t.scale * size;
    const Box& b = t.shape.body;
    return {t.x + dx + s * b.x0, t.x + dx + s * b.x1, t.y + dy + s * b.y0, t.y + dy + s * b.y1};
}
// Where the slanted line meets the level one: the way the game slants it, as long as the level part reaches there. To a name
// beside its kart it goes to the nearer end, just before the first letter, so it never crosses the name.
// (x, y) from the kart, in the tag's own units; dx, dy too.
struct Joint {
    float x = 0, y = 0;
};
inline Joint JointOf(const Shape& s, float dx, float dy) {
    const float y = s.bendY + dy, slant = (s.bendX - s.footX) / (s.bendY - s.footY);
    const float start = y > s.footY ? s.bendX : std::min(s.bendX, s.body.x0 - 2.0f);
    const float x = std::clamp(s.footX + slant * std::max(0.0f, y - s.footY), start + dx, std::max(s.bendX, s.body.x1 - 4.0f) + dx);
    return {s.lo < s.hi ? std::clamp(x, s.lo, s.hi) : x, y};
}
inline bool Crosses(float ax, float ay, float bx, float by, const Box& b) {
    float from = 0.0f, to = 1.0f;
    const auto cut = [&](float a, float d, float lo, float hi) {
        if (std::fabs(d) < 1e-6f) return a > lo && a < hi;
        const float t0 = (lo - a) / d, t1 = (hi - a) / d;
        from = std::max(from, std::min(t0, t1)), to = std::min(to, std::max(t0, t1));
        return from < to;
    };
    return cut(ax, bx - ax, b.x0, b.x1) && cut(ay, by - ay, b.y0, b.y1);
}

class Placer {
public:
    // One screen's tags, `frames` 60ths of a second after the last time.
    static void Place(const Screen& screen, const Tag* tags, State* states, Spot* spots, uint32_t n, uint32_t frames) {
        n = std::min(n, kMostTags);
        std::array<uint32_t, kMostTags> order{};
        std::array<float, kMostTags> key{};
        for (uint32_t i = 0; i < n; ++i) {
            if (states[i].racer != tags[i].racer) {
                const uint32_t moves = states[i].moves;
                states[i] = {}, states[i].racer = tags[i].racer, states[i].rank = kMostTags, states[i].moves = moves;
            }
            order[i] = i;
            key[i] = tags[i].depth * (1.0f + 0.25f * static_cast<float>(std::min(states[i].rank, 2u))); // (two karts racing each other don't swap spots)
        }
        std::sort(order.begin(), order.begin() + n, [&](uint32_t a, uint32_t b) { return key[a] != key[b] ? key[a] < key[b] : a < b; });
        Placer p(screen);
        for (uint32_t turn = 0; turn < n; ++turn) {
            const uint32_t i = order[turn];
            const bool fresh = states[i].rank >= kMostTags;
            states[i].rank = turn;
            spots[i] = p.One(tags[i], states[i], fresh, std::clamp(frames, 0u, 30u));
        }
    }

private:
    explicit Placer(const Screen& s) : screen_(s), inside_(s.Inside()), gap_(0.012f * std::min(s.cell.W(), s.cell.H())) {}
    struct Offset {
        float dx = 0, dy = 0;
    };
    Offset Inside(const Tag& t, float size, Offset o) const {
        const Box b = BodyAt(t, size, o.dx, o.dy);
        if (b.x1 > inside_.x1) o.dx -= b.x1 - inside_.x1;
        else if (b.x0 < inside_.x0) o.dx += inside_.x0 - b.x0;
        if (b.y1 > inside_.y1) o.dy -= b.y1 - inside_.y1;
        else if (b.y0 < inside_.y0) o.dy += inside_.y0 - b.y0;
        return o;
    }
    static Box KartOf(const Tag& t, float s) { return {t.x - 6.0f * s, t.x + 6.0f * s, t.y - 12.0f * s, t.y}; } // the one it names
    bool Clear(const Tag& t, float size, Offset o, float gap) const {
        const Box b = BodyAt(t, size, o.dx, o.dy);
        if (!Within(b, inside_)) return false;
        const float s = t.scale * size;
        if (Hits(b, KartOf(t, s)) || b.y1 < t.y - 12.0f * s) return false; // (nor under it, over the road)
        if (std::fabs(o.dx) > b.W() + 60.0f * s || std::fabs(o.dy) > 2.6f * b.H()) return false; // (too long a line)
        for (uint32_t i = 0; i < screen_.count; ++i)
            if (Hits(b, screen_.taken[i], gap)) return false;
        for (uint32_t i = 0; i < placed_; ++i)
            if (Hits(b, tags_[i], gap)) return false;
        return true;
    }
    // The nearest clear spot to `from`, all else equal nearer home and off the road ahead.
    bool Find(const Tag& t, float size, Offset from, Offset home, Offset& found) const {
        const Box b = BodyAt(t, size, from.dx, from.dy), h = BodyAt(t, size, home.dx, home.dy);
        std::array<float, 2 * (kMostBoxes + kMostTags + 1) + 4> xs{}, ys{};
        uint32_t nx = 0, ny = 0;
        const auto beside = [&](const Box& o, float gap) {
            xs[nx++] = o.x1 + gap - b.x0, xs[nx++] = o.x0 - gap - b.x1;
            ys[ny++] = o.y1 + gap - b.y0, ys[ny++] = o.y0 - gap - b.y1;
        };
        const float gap = 1.5f * gap_;
        xs[nx++] = 0.0f, ys[ny++] = 0.0f;
        xs[nx++] = h.x0 - b.x0, ys[ny++] = h.y0 - b.y0;
        beside(KartOf(t, t.scale * size), gap);
        for (uint32_t i = 0; i < screen_.count; ++i) beside(screen_.taken[i], gap);
        for (uint32_t i = 0; i < placed_; ++i) beside(tags_[i], gap);
        const float s = t.scale * size, homeAhead = Shared(h, screen_.ahead);
        float best = 1e9f;
        for (uint32_t i = 0; i < nx; ++i)
            for (uint32_t j = 0; j < ny; ++j) {
                const Offset o{from.dx + xs[i], from.dy + ys[j]};
                float cost = std::fabs(xs[i]) + 1.2f * std::fabs(ys[j]) + 0.35f * (std::fabs(o.dx - home.dx) + 1.2f * std::fabs(o.dy - home.dy));
                if (cost >= best || !Clear(t, size, o, gap_)) continue;
                const Box at = BodyAt(t, size, o.dx, o.dy);
                cost += 0.8f * at.W() * std::max(0.0f, Shared(at, screen_.ahead) - homeAhead) / (at.W() * at.H());
                const Joint joint = JointOf(t.shape, o.dx / s, o.dy / s);
                for (uint32_t k = 0; k < placed_; ++k)
                    if (Crosses(t.x + s * t.shape.footX, t.y + s * t.shape.footY, t.x + s * joint.x, t.y + s * joint.y, tags_[k])) cost += at.W();
                if (cost < best) best = cost, found = o;
            }
        return best < 1e9f;
    }
    Spot One(const Tag& t, State& s, bool fresh, uint32_t frames) {
        const float edge = s.hidden ? 0.02f * screen_.cell.W() : 0.0f;
        const Box& c = screen_.cell;
        const bool seen = t.x >= c.x0 + edge && t.x <= c.x1 - edge && t.y >= c.y0 + edge && t.y <= c.y1 - edge; // (its kart)
        const Offset was{s.dx, s.dy};
        const Offset still = fresh ? was : Offset{s.dx + s.kartX - t.x, s.dy + s.kartY - t.y}; // the same place on the screen
        const float wasSize = s.size;
        bool ok = false;
        Offset at = was;
        if (seen) {
            const Offset home = Inside(t, s.size, {});
            if (!s.away) {
                at = home;
                ok = Clear(t, s.size, home, 0.0f);
                s.clear = 0;
            } else {
                s.clear = Clear(t, s.size, home, 2.0f * gap_) ? s.clear + frames : 0;
                at = Inside(t, s.size, was);
                ok = Clear(t, s.size, at, 0.0f);
                if (s.clear >= kHomeAfter || (ok && s.clear > 0 && std::fabs(at.dx - home.dx) + std::fabs(at.dy - home.dy) < 2.0f * gap_))
                    at = home, ok = true, s.away = false, s.clear = 0;
            }
            for (size_t i = 0; !ok && i < kSizes.size(); ++i) {
                if (kSizes[i] > s.size + 0.01f) continue; // (bigger again only once there has been room for a while)
                const Offset from = Inside(t, kSizes[i], fresh ? at : still), to = Inside(t, kSizes[i], {});
                Offset found;
                ok = Find(t, kSizes[i], from, to, found) || Find(t, kSizes[i], to, to, found);
                if (ok) at = found, s.size = kSizes[i], s.away = true, s.roomy = 0;
            }
        }
        if (ok && s.size < 1.0f) {
            const float more = s.size < 0.85f ? kSizes[1] : kSizes[0];
            const Offset o = Inside(t, more, at);
            s.roomy = Clear(t, more, o, gap_) ? s.roomy + frames : 0;
            if (s.roomy >= kGrowAfter) s.size = more, at = o, s.roomy = 0;
        }
        s.back = s.hidden && ok ? s.back + frames : 0;
        if (!ok) {
            // No spot: it fades where it was on the screen, which was clear; only its line follows the kart.
            if (fresh) s.alpha = 0;
            s.left = !seen || (s.left && s.hidden);
            s.hidden = true, s.away = false, s.size = 1.0f, s.clear = 0;
            s.alpha = std::max(0.0f, s.alpha - kOut * static_cast<float>(frames));
            const Offset kept = Inside(t, s.drawn, {still.dx + s.restX, still.dy + s.restY});
            s.dx = kept.dx, s.dy = kept.dy, s.restX = s.restY = 0, s.kartX = t.x, s.kartY = t.y;
            return {s.dx, s.dy, s.drawn, s.alpha};
        }
        if (fresh) s.alpha = 255, s.restX = s.restY = 0, s.drawn = s.size; // (the game fades it in)
        else if (s.hidden && s.alpha <= 0) s.restX = s.restY = 0, s.drawn = s.size; // (not seen: it is just there)
        else if (const float jx = was.dx - at.dx, jy = was.dy - at.dy;
                 (std::fabs(jx) + std::fabs(jy) > 1.5f * gap_ && std::fabs(still.dx - at.dx) + std::fabs(still.dy - at.dy) > 1.5f * gap_) || wasSize != s.size) {
            s.restX += jx, s.restY += jy;
            if (std::fabs(jx) + std::fabs(jy) > 6.0f * gap_) ++s.moves;
        }
        s.dx = at.dx, s.dy = at.dy, s.kartX = t.x, s.kartY = t.y;
        if (s.hidden && s.alpha <= 0 && s.back < (s.left ? kInViewAfter : kBackAfter)) {
            Keep(t, s);
            return {s.dx, s.dy, s.drawn, 0};
        }
        s.hidden = false;
        if (!fresh) s.alpha = std::min(255.0f, s.alpha + kFade * static_cast<float>(frames));
        for (uint32_t i = 0; i < frames; ++i) {
            const float left = std::hypot(s.restX, s.restY), most = 0.1f * screen_.cell.W(); // (and no faster than this)
            const float to = left > 0 ? std::max(left * kEase, left - most) / left : 0.0f;
            s.restX *= to, s.restY *= to;
            s.drawn += std::clamp(s.size - s.drawn, -0.02f, 0.02f);
        }
        if (std::fabs(s.restX) + std::fabs(s.restY) < 0.1f) s.restX = s.restY = 0;
        const Offset shown = Inside(t, s.drawn, {s.dx + s.restX, s.dy + s.restY});
        s.restX = shown.dx - s.dx, s.restY = shown.dy - s.dy;
        Keep(t, s);
        return {shown.dx, shown.dy, s.drawn, s.alpha};
    }
    void Keep(const Tag& t, const State& s) { tags_[placed_++] = BodyAt(t, s.size, s.dx, s.dy); }

    const Screen& screen_;
    Box inside_;
    float gap_ = 0;
    std::array<Box, kMostTags> tags_{};
    uint32_t placed_ = 0;
};
} // namespace name_tag
