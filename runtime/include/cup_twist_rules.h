// Cup twist coin rules (doc 114 section 7): pure, no game memory, so they can be unit tested
// (runtime/tests/cup_twist_rules_tests.cpp). runtime/src/hle/cup_twist.cpp feeds them from the race recorder's hooks.
//
//   Bounty       an item hit on anyone: 1
//   Giant killer an item hit on someone ahead of you: 1; 2 if they are 1st
//   Revenge      hitting back someone who has hit you this race and whom you haven't paid back yet: 2
//   Slipstream   every 2 s (120 steps) of drafting: 1
//   Untouchable  start with 5, minus 1 per item hit taken (lightning and course hazards don't count)
// Common rules: one throw pays once, however many it hits (at the most any of its hits is worth); self-hits never pay;
// a teammate's hit neither pays nor costs; at most kMaxCoins a race.
#pragma once
#include <array>
#include <cstdint>

namespace cup_twist_rules {

enum class Twist : uint8_t { Off, Bounty, GiantKiller, Revenge, Slipstream, Untouchable };

constexpr uint32_t kRacers = 12;
constexpr uint32_t kMaxCoins = 5;
constexpr uint32_t kDraftStepsPerCoin = 120; // 2 s at 60 steps a second
constexpr uint8_t kNobody = 0xFF;
// Hits of one throw id within this many steps of its first hit are that throw's (item objects are pooled: a later throw
// can reuse an earlier one's object, so the same id long after is a new throw). A blast or a POW lands within it.
constexpr uint32_t kThrowSpan = 180;

// What hit a racer.
enum class Cause : uint8_t {
    Item,      // an item that touched the kart (shell, banana, fake, bomb, blue shell blast...) or a POW: has an attacker
    Lightning, // has an attacker (the user); never costs Untouchable a coin
    Kart,      // a star, mega or bullet kart's contact: an item hit; the attacker may be unknown (kNobody)
    Hazard,    // course objects and anything unnamed: no attacker, never costs Untouchable a coin
};

struct Hit {
    uint8_t victim = kNobody;
    uint8_t attacker = kNobody; // 0-based racer, or kNobody
    uint32_t throwId = 0;       // the same for every hit of one throw (0: its own throw)
    Cause cause = Cause::Hazard;
    uint8_t victimPlace = 0, attackerPlace = 0; // 1 = first; 0 unknown
    uint32_t step = 0;                          // race step of the hit
};

class Race {
public:
    // team[r]: 0 or 1 in team VS, -1 otherwise.
    void Begin(Twist twist, uint32_t racers, const std::array<int8_t, kRacers>& team) {
        *this = Race{};
        twist_ = twist;
        racers_ = racers < kRacers ? racers : kRacers;
        team_ = team;
        if (twist_ == Twist::Untouchable) {
            for (uint32_t r = 0; r < racers_; ++r) coins_[r] = kMaxCoins;
        }
    }
    Twist twist() const { return twist_; }
    uint32_t Coins(uint32_t r) const { return r < kRacers ? coins_[r] : 0; }
    // The last change to racer r's coins (+1, +2, -1) and a counter that steps on every change (for the "+1" flash).
    int32_t LastChange(uint32_t r) const { return r < kRacers ? lastChange_[r] : 0; }
    uint32_t Changes(uint32_t r) const { return r < kRacers ? changes_[r] : 0; }

    void OnHit(const Hit& h) {
        if (twist_ == Twist::Off || h.victim >= racers_) return;
        const bool known = h.attacker < racers_;
        const bool self = known && h.attacker == h.victim;
        const bool mate = known && !self && SameTeam(h.attacker, h.victim);
        if (twist_ == Twist::Untouchable) {
            if (!mate && (h.cause == Cause::Item || h.cause == Cause::Kart)) Change(h.victim, -1);
            return;
        }
        if (!known || self || mate) return;
        uint32_t worth = 0;
        if (twist_ == Twist::Bounty) {
            worth = 1;
        } else if (twist_ == Twist::GiantKiller) {
            if (h.victimPlace != 0 && h.attackerPlace != 0 && h.victimPlace < h.attackerPlace) worth = h.victimPlace == 1 ? 2 : 1;
        } else if (twist_ == Twist::Revenge) {
            if (owed_[h.attacker][h.victim]) worth = 2;
            owed_[h.attacker][h.victim] = false; // paid back (or hit back again: nothing owed either way)
        }
        if (twist_ == Twist::Revenge) owed_[h.victim][h.attacker] = true; // the victim may now hit back
        if (worth == 0) return;
        // One throw pays once: at most what its best hit is worth.
        uint32_t& paid = PaidFor(h.attacker, h.throwId, h.step);
        if (worth > paid) {
            Change(h.attacker, static_cast<int32_t>(worth - paid));
            paid = worth;
        }
    }

    // One step of drafting (the slipstream charge rising) by racer r.
    void OnDraftStep(uint32_t r) {
        if (twist_ != Twist::Slipstream || r >= racers_) return;
        if (++draft_[r] % kDraftStepsPerCoin == 0) Change(r, 1);
    }

private:
    bool SameTeam(uint32_t a, uint32_t b) const { return team_[a] >= 0 && team_[a] == team_[b]; }
    void Change(uint32_t r, int32_t by) {
        const int32_t was = static_cast<int32_t>(coins_[r]);
        int32_t now = was + by;
        if (now < 0) now = 0;
        if (now > static_cast<int32_t>(kMaxCoins)) now = kMaxCoins;
        if (now == was) return;
        coins_[r] = static_cast<uint8_t>(now);
        lastChange_[r] = now - was;
        ++changes_[r];
    }
    uint32_t& PaidFor(uint8_t attacker, uint32_t throwId, uint32_t step) {
        if (throwId != 0) {
            for (Throw& t : throws_) {
                if (t.attacker == attacker && t.id == throwId && step >= t.step && step - t.step <= kThrowSpan) return t.paid;
            }
        }
        Throw& t = throws_[next_++ % throws_.size()]; // the oldest throw is forgotten (its hits are long over)
        t = Throw{attacker, throwId, step, 0};
        return t.paid;
    }
    struct Throw {
        uint8_t attacker = kNobody;
        uint32_t id = 0;
        uint32_t step = 0;
        uint32_t paid = 0;
    };
    Twist twist_ = Twist::Off;
    uint32_t racers_ = 0;
    std::array<int8_t, kRacers> team_{};
    std::array<uint8_t, kRacers> coins_{};
    std::array<int32_t, kRacers> lastChange_{};
    std::array<uint32_t, kRacers> changes_{};
    std::array<uint32_t, kRacers> draft_{};
    std::array<std::array<bool, kRacers>, kRacers> owed_{}; // owed_[a][b]: b hit a, a hasn't hit b back yet
    std::array<Throw, 32> throws_{};
    uint32_t next_ = 0;
};

} // namespace cup_twist_rules
