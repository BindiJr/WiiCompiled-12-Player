#pragma once
// A player's VR counting to its new value on the race's results page, as the game counts it online (CtrlRaceResult's
// points, USA 0x807EB174 and OnUpdate 0x807EB428): in tenths, at least 2 a frame, a big change in 100 frames whatever it
// is; what the row has gained stays as it is beside it.
#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace vr_count {
// `now`: the VR after the race, `change`: what the race moved it by; `frames` since the row began to count.
constexpr int32_t Shown(int32_t now, int32_t change, uint32_t frames) {
    const int32_t size = change < 0 ? -change : change;
    const float step = std::max(2.0f, static_cast<float>(size) / 10.0f); // (tenths a frame)
    const auto done = static_cast<int32_t>(std::min(static_cast<float>(size), step * static_cast<float>(std::min(frames, 1000u)) / 10.0f));
    return now - change + (change < 0 ? -done : done);
}
// The frames Shown takes to be there.
constexpr uint32_t Frames(int32_t change) {
    uint32_t f = 0;
    while (change != 0 && f < 1000u && Shown(0, change, f) != 0) ++f;
    return f;
}
} // namespace vr_count
