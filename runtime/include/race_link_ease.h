// Where a linked race shows the other game's karts (docs/8-player/130-rollback.md section 11): a wrong guess put right moves a
// kart at once; on the screen it gets there over about ten steps. Drawing only: the race has the true place the whole
// time. The rules alone: tests/race_link_line_tests.cpp.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace race_link_ease {
using Place = std::array<float, 12>; // three rows of four: how it is turned, where it is

constexpr float kFade = 0.8f;        // what is left of it after a step
constexpr float kFarthest = 400.0f;  // five steps' way at full speed; farther is another place (put back on the course)
constexpr float kMostTurned = 1.05f; // 60 degrees; more is a spin or a crash, which has its own start

class Ease {
public:
    // Going back moved it from `before` to `after`: what was on the screen stays there, for now.
    void Correct(const Place& before, const Place& after) {
        const Place shown = Shown(before);
        // how it was shown, seen from how it is now
        std::array<float, 9> turn{};
        for (size_t i = 0; i < 3; ++i) {
            for (size_t j = 0; j < 3; ++j) {
                for (size_t k = 0; k < 3; ++k) turn[i * 3 + j] += shown[i * 4 + k] * after[j * 4 + k];
            }
        }
        const float angle = std::acos(std::clamp((turn[0] + turn[4] + turn[8] - 1) * 0.5f, -1.0f, 1.0f));
        for (size_t i = 0; i < 3; ++i) m_move[i] = shown[i * 4 + 3] - after[i * 4 + 3];
        const float moved = std::hypot(m_move[0], m_move[1], m_move[2]);
        if (!(moved <= kFarthest) || !(angle <= kMostTurned)) { // (not a number: neither)
            *this = {};
            return;
        }
        const float scale = angle < 0.0001f ? 0.0f : angle / (2 * std::sin(angle));
        m_turn = {(turn[7] - turn[5]) * scale, (turn[2] - turn[6]) * scale, (turn[3] - turn[1]) * scale};
    }
    void Fade() { // once a step
        for (float& v : m_move) v *= kFade;
        for (float& v : m_turn) v *= kFade;
        if (std::hypot(m_move[0], m_move[1], m_move[2]) < 0.1f && std::hypot(m_turn[0], m_turn[1], m_turn[2]) < 0.001f) *this = {};
    }
    bool On() const { return m_move != std::array<float, 3>{} || m_turn != std::array<float, 3>{}; }
    // What is to be done to everything that belongs to a kart at `now`.
    Place Shift(const Place& now) const {
        const std::array<float, 9> r = Turn();
        Place out{};
        for (size_t i = 0; i < 3; ++i) {
            out[i * 4 + 3] = now[i * 4 + 3] + m_move[i];
            for (size_t j = 0; j < 3; ++j) {
                out[i * 4 + j] = r[i * 3 + j];
                out[i * 4 + 3] -= r[i * 3 + j] * now[j * 4 + 3];
            }
        }
        return out;
    }
    Place Shown(const Place& now) const { return On() ? Apply(Shift(now), now) : now; }
    static Place Apply(const Place& shift, const Place& to) {
        Place out{};
        for (size_t i = 0; i < 3; ++i) {
            for (size_t j = 0; j < 4; ++j) {
                out[i * 4 + j] = shift[i * 4] * to[j] + shift[i * 4 + 1] * to[4 + j] + shift[i * 4 + 2] * to[8 + j] + (j == 3 ? shift[i * 4 + 3] : 0.0f);
            }
        }
        return out;
    }
    void Set(std::array<float, 3> move, std::array<float, 3> turn) { m_move = move, m_turn = turn; } // (tests)

private:
    std::array<float, 9> Turn() const {
        const float a = std::hypot(m_turn[0], m_turn[1], m_turn[2]);
        if (a < 0.0001f) return {1, 0, 0, 0, 1, 0, 0, 0, 1};
        const float x = m_turn[0] / a, y = m_turn[1] / a, z = m_turn[2] / a, s = std::sin(a), c = std::cos(a), d = 1 - c;
        return {c + x * x * d, x * y * d - z * s, x * z * d + y * s, y * x * d + z * s, c + y * y * d, y * z * d - x * s, z * x * d - y * s, z * y * d + x * s, c + z * z * d};
    }
    std::array<float, 3> m_move{}, m_turn{}; // m_turn: its axis, as long as the angle
};
} // namespace race_link_ease
