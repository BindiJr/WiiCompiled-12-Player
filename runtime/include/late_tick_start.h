#pragma once

#include <cstdint>

// Late tick start. Mario Kart Wii reads the controller at the start of each tick, works about a
// millisecond, then sleeps until the next retrace before it draws, so the controller read sits
// unused for most of an interval. Holding each tick until shortly before that retrace moves the
// read next to the draw. The game still sees exactly the same retraces.
namespace LateTickStart {

struct Tuning {
    double marginMs = 2.0;
    uint64_t floorNanos = 3'000'000;
    double missStepMs = 2.0;
    double missMaxMs = 8.0;
    double onTimeStepMs = 0.05;
};
inline constexpr Tuning kRoomy{};
// Upstream's numbers since #516: less lag, less room for a slow tick. MKW_LATE_TICK_TIGHT=1.
inline constexpr Tuning kTight{0.5, 1'000'000, 1.0, 6.0, 0.1};

// How long before the next retrace the tick should start: the slowest recent work before the wait,
// plus the margin and any miss penalty; at least the floor, at most the interval less 2 ms.
// 0 = don't hold.
uint64_t LeadNanos(double workP99Ms, double missPenaltyMs, uint64_t intervalNanos, const Tuning& tuning = kRoomy);

// A frame that missed its retrace adds room (2 ms, up to 8); every frame on time takes a little (0.05) off.
double NextMissPenalty(double currentMs, bool missedRetrace, const Tuning& tuning = kRoomy);

// Tick start -> the drawing thread's first wait, over the last 60 ticks.
class WorkMeter {
public:
    void OnTickStart(uint64_t ns);
    void OnWaitStart(uint64_t ns);
    // Drops the tick in progress: its start no longer marks where the drawing thread's work began.
    void Discard();
    // Rounds up, so with the full window it is the slowest tick but one. False until 10 ticks.
    bool P99(double& ms) const;

private:
    static constexpr int kWindow = 60;
    double m_samples[kWindow]{};
    int m_count = 0;
    int m_write = 0;
    uint64_t m_tickStart = 0;
    bool m_measured = true;
};

} // namespace LateTickStart
