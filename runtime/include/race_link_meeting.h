// How two linked games meet before a race (docs/8-player/130-rollback.md section 8): each says over and over whether its
// people are ready, and the race starts once both are. Messages can be lost, late or out of order. Someone may still take
// their "ready" back; that counts only once the other game has said it knows, for it may have started in the meantime, and
// then this game must follow. The rules alone, no game: tests/race_link_meeting_tests.cpp.
#pragma once

#include <cstdint>

struct RaceLinkWord {
    uint32_t plan = 0;    // which race it is about, from 0
    uint32_t version = 0; // counts the sender's changes of mind
    uint32_t seen = 0;    // the newest version of the receiver's that the sender knows
    uint32_t wants = 0;   // its people are ready
    uint32_t started = 0; // it has both games' people and has started
};

class RaceLinkMeeting {
public:
    void Offer() {
        if (!m_wants) m_wants = true, ++m_version;
    }
    void TakeBack() {
        if (m_wants) m_wants = false, ++m_version;
    }
    bool Wants() const { return m_wants; }
    // It is taken back for good: the other game can't start with it any more.
    bool TakenBack() const { return !m_wants && m_seen >= m_version && !m_theyStarted; }
    // Time to start: both are ready, or the other game has already started with ours.
    bool Starts() const { return m_theyStarted || (m_wants && m_theirVersion != 0 && m_theyWant); }
    bool Heard() const { return m_theirVersion != 0; } // they have offered something for this race

    // True: what came with this word (their people and rules) is the newest.
    bool Hear(const RaceLinkWord& w) {
        if (w.plan != m_plan) return false; // (the race before: they haven't heard that we started; Before() tells them)
        if (w.seen > m_seen && w.seen <= m_version) m_seen = w.seen;
        m_theyStarted = m_theyStarted || w.started != 0;
        if (w.version <= m_theirVersion) return false;
        m_theirVersion = w.version;
        m_theyWant = w.wants != 0;
        return true;
    }
    RaceLinkWord Say() const { return {m_plan, m_version, m_theirVersion, m_wants ? 1u : 0u, 0u}; }
    // Starts() was true and the race begins: from here on it is about the next one. The last word about this one, which the
    // other game needs until it is in the race too.
    RaceLinkWord Start() {
        RaceLinkWord last = Say();
        last.started = 1;
        *this = {};
        m_plan = last.plan + 1;
        return last;
    }
    uint32_t Plan() const { return m_plan; }

private:
    uint32_t m_plan = 0, m_version = 0, m_seen = 0, m_theirVersion = 0;
    bool m_wants = false, m_theyWant = false, m_theyStarted = false;
};
