#include "late_tick_start.h"

#include <algorithm>
#include <cmath>

namespace LateTickStart {

uint64_t LeadNanos(double workP99Ms, double missPenaltyMs, uint64_t intervalNanos, const Tuning& tuning) {
    constexpr uint64_t kHeadroomNanos = 2'000'000;
    if (intervalNanos <= tuning.floorNanos + kHeadroomNanos) {
        return 0;
    }
    const double leadMs = workP99Ms + missPenaltyMs + tuning.marginMs;
    const uint64_t lead = leadMs > 0.0 ? static_cast<uint64_t>(leadMs * 1e6 + 0.5) : 0;
    return std::clamp(lead, tuning.floorNanos, intervalNanos - kHeadroomNanos);
}

double NextMissPenalty(double currentMs, bool missedRetrace, const Tuning& tuning) {
    return missedRetrace ? std::min(currentMs + tuning.missStepMs, tuning.missMaxMs)
                         : std::max(currentMs - tuning.onTimeStepMs, 0.0);
}

void WorkMeter::OnTickStart(uint64_t ns) {
    m_tickStart = ns;
    m_measured = false;
}

void WorkMeter::Discard() { m_measured = true; }

void WorkMeter::OnWaitStart(uint64_t ns) {
    if (m_measured || ns < m_tickStart) {
        return;
    }
    m_measured = true;
    m_samples[m_write] = static_cast<double>(ns - m_tickStart) / 1e6;
    m_write = (m_write + 1) % kWindow;
    m_count = std::min(m_count + 1, kWindow);
}

bool WorkMeter::P99(double& ms) const {
    if (m_count < 10) {
        return false;
    }
    double sorted[kWindow];
    std::copy(m_samples, m_samples + m_count, sorted);
    std::sort(sorted, sorted + m_count);
    ms = sorted[static_cast<int>(std::ceil((m_count - 1) * 0.99))];
    return true;
}

} // namespace LateTickStart
