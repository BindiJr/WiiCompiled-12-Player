// Where the faces of the race order strip go (docs/8-player/132). The rule alone: no game, no drawing (unit test
// runtime/tests/order_strip_fit_tests.cpp; the game's side is order_strip.part.h).
//
// The leader is at the right end, the others as far behind as they are on the track, drawn so the last is at the left end.
// Close together they stay a little apart, so every face can still be told; so does a pack on the starting grid, at the
// right. One racer far behind doesn't push the rest together: past kMost laps the distance isn't drawn any longer.
#pragma once
#include <algorithm>
#include <cstdint>

namespace strip_fit {
constexpr uint32_t kMostFaces = 12;
constexpr float kLeast = 0.06f, kMost = 0.6f; // laps from end to end
struct Face {
    float done = 0; // laps done, and the share of this one
    float half = 0; // half its width, as a share of the strip's length
    float at = 0;   // out: its middle, 0 the left end, 1 the right
};
// `faces` by place, the first one first.
inline void Place(Face* faces, uint32_t n) {
    if (n == 0) return;
    constexpr float kMeet = 0.72f; // (of both halves: how close two of them may be)
    const auto apart = [&](uint32_t i) { return kMeet * (faces[i].half + faces[i - 1].half); };
    float last = faces[0].done;
    for (uint32_t i = 1; i < n; ++i) last = std::min(last, faces[i].done);
    const float laps = std::clamp(faces[0].done - last, kLeast, kMost);
    faces[0].at = 1.0f;
    for (uint32_t i = 1; i < n; ++i) faces[i].at = std::min(1.0f - (faces[0].done - faces[i].done) / laps, faces[i - 1].at - apart(i));
    // (Pushed over the left end: back from there, as far as it takes.)
    faces[n - 1].at = std::max(faces[n - 1].at, 0.0f);
    for (uint32_t i = n - 1; i > 0; --i) faces[i - 1].at = std::max(faces[i - 1].at, faces[i].at + apart(i));
}
} // namespace strip_fit
