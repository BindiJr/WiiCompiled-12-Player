// The line between two linked games (docs/8-player/130-rollback.md section 8): whose addresses count, and how much input delay
// and guessing a connection needs. The rules alone: tests/race_link_line_tests.cpp.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace race_link_line {
// A PC of the same home network, this PC, or one of the same private network over the internet (100.64.0.0/10 is what Tailscale
// gives its PCs; others use the home ranges). First byte highest. Nobody else is ever spoken to or listened to.
constexpr bool PrivateAddress(uint32_t a) {
    return a >> 24 == 127 || a >> 24 == 10 || a >> 20 == (172u << 4 | 1u) || a >> 16 == (192u << 8 | 168u) || a >> 16 == (169u << 8 | 254u) ||
           a >> 22 == (100u << 2 | 1u);
}
// Every message of ours begins with "MKR": who says anything else isn't the other game.
constexpr bool OurMessage(const uint8_t* bytes, size_t size) { return size >= 4 && bytes[0] == 'M' && bytes[1] == 'K' && bytes[2] == 'R'; }
// A private network over the internet carries 1280 bytes at once, of which 28 are the address.
constexpr size_t kMostBytes = 1252;

constexpr float kStepMs = 1000.0f / 60.0f;

// How long a message takes, from the last ones that came back (there and back, in ms).
class Ping {
public:
    void Add(float ms) {
        if (ms < 0.0f || ms > 5000.0f) return;
        m_ms[m_count++ % m_ms.size()] = ms;
    }
    bool Known() const { return m_count >= 8; }
    void Forget() { m_count = 0; }
    // One way: what all but the slowest few take.
    float OneWay(float part = 0.75f) const {
        const size_t n = std::min(m_count, m_ms.size());
        if (n == 0) return 0.0f;
        std::array<float, 64> sorted = m_ms;
        std::sort(sorted.begin(), sorted.begin() + n);
        return sorted[std::min(n - 1, static_cast<size_t>(static_cast<float>(n) * part))] * 0.5f;
    }

private:
    std::array<float, 64> m_ms{};
    size_t m_count = 0;
};

// How many messages don't arrive, by their numbers: the last 64.
class Lost {
public:
    void Add(uint32_t number) { // from 1
        if (number == 0) return;
        const uint32_t on = number - m_newest;
        if (m_newest == 0 || (on >= 64 && on < 0x80000000u)) {
            m_came = 1, m_count = m_newest == 0 ? 1 : 64, m_newest = number;
        } else if (on < 64) {
            m_came = on == 0 ? m_came : m_came << on | 1u;
            m_count = std::min<uint32_t>(m_count + on, 64);
            m_newest = number;
        } else if (0u - on < 64) { // (late)
            m_came |= uint64_t{1} << (0u - on);
        }
    }
    bool Known() const { return m_count >= 32; }
    void Forget() { m_newest = m_count = 0, m_came = 0; }
    int Percent() const {
        const uint64_t all = m_count >= 64 ? ~uint64_t{0} : (uint64_t{1} << m_count) - 1;
        return m_count == 0 ? 0 : static_cast<int>((m_count - static_cast<uint32_t>(std::popcount(m_came & all))) * 100 / m_count);
    }

private:
    uint64_t m_came = 0;
    uint32_t m_newest = 0, m_count = 0;
};

// What a race over this connection will be like. Good: it comes within the input delay. Ok: some steps are guessed. Slow: the
// other karts jump, or the race has to wait.
enum class Line { Unknown, Good, Ok, Slow, Uneven, Losing };
inline Line LineOf(const Ping& ping, const Lost& lost) {
    if (!ping.Known()) return Line::Unknown;
    const auto rate = [](float ms) { return ms <= 3 * kStepMs ? Line::Good : ms <= 6 * kStepMs ? Line::Ok : Line::Slow; };
    const Line most = rate(ping.OneWay()), slowest = rate(ping.OneWay(0.95f));
    if (lost.Known() && lost.Percent() >= 5) return Line::Losing;
    return slowest == Line::Slow && most != Line::Slow ? Line::Uneven : slowest;
}

struct Steps {
    uint32_t delay, guess;
};
// Delay is felt with every press, so at most 3 steps (50 ms); guessing covers the rest of the way, with 2 steps to spare.
inline Steps StepsFor(const Ping& ping) {
    if (!ping.Known()) return {3, 7};
    const auto steps = [](float ms) { return static_cast<uint32_t>(std::ceil(ms / kStepMs)); };
    const uint32_t delay = std::clamp(steps(ping.OneWay()), 1u, 3u), slow = steps(ping.OneWay(0.95f)) + 2;
    return {delay, std::clamp(slow > delay ? slow - delay : 0u, 7u, 12u)};
}
} // namespace race_link_line
