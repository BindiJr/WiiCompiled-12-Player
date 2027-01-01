// Cup twist (cup_twist.h; doc 114 section 7): the twist of the race and each racer's coins.
//
// Read only: everything here is fed by race_stats.cpp's hooks (which only read the game) and kept in our own memory;
// it runs whether the stats recorder writes files or not (MKW_RACE_STATS=0). Game thread only, except
// CoinsThisRace / CurrentTwist, which the menus may read (atomics).
//
// Who gets a hit (doc 114 section 5): an item that touched the victim in this step or the last (its owner, obj +0xC);
// lightning (damage type 10, no touch): whoever used lightning within 3 steps of the hit, before or after, so a
// lightning hit waits up to 3 steps to be settled; POW (type 11, no touch): the last POW used in the 4 s before;
// a star, mega or bullet kart's contact (type 3): the racer nearest the victim in race completion who used one of
// those recently (kKartWindow), else nobody.
#include "cup_twist.h"

#include "env_switches.h"
#include "runtime_log.h"

#include <type_traits>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace cup_twist {
namespace {

using cup_twist_rules::Cause;
using cup_twist_rules::Hit;
using cup_twist_rules::kNobody;
using cup_twist_rules::kRacers;

// Held-item ids (race_stats.cpp kItems) and damage types (doc 114 section 5).
constexpr uint32_t kHeldLightning = 8, kHeldStar = 9, kHeldMega = 11, kHeldPow = 13, kHeldBullet = 15;
constexpr uint32_t kDamageKart = 3, kDamageLightning = 10, kDamagePow = 11;
constexpr uint32_t kLightningSlack = 3; // steps
constexpr uint32_t kPowWindow = 240;    // steps
// How long after its use a star, mega or bullet can still hit by contact (steps; generous: the states last ~7-10 s).
constexpr uint32_t kKartWindow = 660;
// The racer whose kart hit must be this close in race completion (laps) to be taken as the one who hit.
// Measured (Dec 23 probe, 12 racers with stars, megas and bullets handed out): the racer taken was 0.0001-0.003 laps
// from the victim; the next nearest in that state was 0.01 or more.
constexpr float kKartNear = 0.006f;

std::atomic<Twist> g_twist{Twist::Off};
std::array<std::atomic<uint8_t>, kRacers> g_coins{};

constexpr const char* kNames[] = {"off", "bounty", "giant-killer", "revenge", "slipstream", "untouchable"};

// MKW_CUP_TWIST=<name> (test switch): this twist in every race, whatever the menus set.
bool ForcedTwist(Twist& twist) {
    static const int s_forced = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST");
        if (v == nullptr || v[0] == 0) return -1;
        for (int i = 0; i < static_cast<int>(std::size(kNames)); ++i) {
            if (std::strcmp(v, kNames[i]) == 0) return i;
        }
        return -1;
    }();
    if (s_forced < 0) return false;
    twist = static_cast<Twist>(s_forced);
    return true;
}

bool Probe() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_PROBE");
        return v != nullptr && v[0] == '1';
    }();
    return s_on;
}

struct Use {
    uint8_t racer = kNobody;
    uint32_t step = 0;
};
struct Pending { // a lightning hit waiting for its user
    uint8_t victim = kNobody;
    uint32_t step = 0;
    uint8_t victimPlace = 0;
};

struct RaceState {
    bool counting = false;
    cup_twist_rules::Race rules;
    std::array<Use, 8> lightning{}; // recent lightning uses
    uint32_t nextLightning = 0;
    Use pow{};
    std::array<uint32_t, kRacers> kartItemStep{}; // last star / mega / bullet use + 1 (0 = none)
    std::array<Pending, kRacers> pending{};
};
RaceState g;

void Publish() {
    for (uint32_t r = 0; r < kRacers; ++r) g_coins[r].store(static_cast<uint8_t>(g.rules.Coins(r)), std::memory_order_relaxed);
}

void Pay(const Hit& h) {
    const uint32_t before = h.attacker < kRacers ? g.rules.Coins(h.attacker) : 0;
    const uint32_t victimBefore = g.rules.Coins(h.victim);
    g.rules.OnHit(h);
    Publish();
    if (Probe()) {
        RT_LOGF("cup-twist", "hit: victim %u (place %u) by %d (place %u) cause %u throw %08X: coins %u->%u, victim %u->%u%c",
                h.victim + 1, h.victimPlace, h.attacker < kRacers ? h.attacker + 1 : -1, h.attackerPlace,
                static_cast<unsigned>(h.cause), h.throwId, before, h.attacker < kRacers ? g.rules.Coins(h.attacker) : 0,
                victimBefore, g.rules.Coins(h.victim), 10);
    }
}

// A lightning use within the slack of step, else nobody.
const Use* LightningUseNear(uint32_t step, uint32_t victim) {
    const Use* best = nullptr;
    for (const Use& u : g.lightning) {
        if (u.racer == kNobody || u.racer == victim) continue;
        const uint32_t d = u.step > step ? u.step - step : step - u.step;
        if (d <= kLightningSlack && (best == nullptr || u.step > best->step)) best = &u;
    }
    return best;
}

} // namespace

void SetTwist(Twist twist) { g_twist.store(twist, std::memory_order_relaxed); }

Twist CurrentTwist() {
    Twist forced{};
    if (ForcedTwist(forced)) return forced;
    return g_twist.load(std::memory_order_relaxed);
}

const char* TwistName(Twist twist) {
    const auto i = static_cast<size_t>(twist);
    return i < std::size(kNames) ? kNames[i] : "off";
}

uint32_t CoinsThisRace(uint32_t racer) {
    return racer < kRacers ? g_coins[racer].load(std::memory_order_relaxed) : 0u;
}

bool Counting() { return g.counting; }
int32_t LastChange(uint32_t racer) { return g.rules.LastChange(racer); }
uint32_t Changes(uint32_t racer) { return g.rules.Changes(racer); }

namespace {
uint32_t g_raceSerial = 0;
}
uint32_t RaceSerial() { return g_raceSerial; }

void RaceBegin(uint32_t racers, bool battle, const std::array<int8_t, kRacers>& team) {
    ++g_raceSerial;
    const Twist twist = battle ? Twist::Off : CurrentTwist();
    g = RaceState{};
    g.rules.Begin(twist, racers, team);
    g.counting = twist != Twist::Off;
    Publish();
    if (g.counting) RT_LOGF("cup-twist", "race: twist %s, %u racers%c", TwistName(twist), racers, 10);
}

void RollbackState(std::vector<uint8_t>& bytes, bool load) {
    static_assert(std::is_trivially_copyable_v<RaceState>);
    if (load) {
        std::memcpy(&g, bytes.data(), sizeof(g));
        Publish();
    } else {
        bytes.resize(sizeof(g));
        std::memcpy(bytes.data(), &g, sizeof(g));
    }
}

void RaceEnd() {
    if (g.counting) {
        char line[96] = {};
        size_t n = 0;
        for (uint32_t r = 0; r < kRacers && n + 4 < sizeof(line); ++r) n += std::snprintf(line + n, sizeof(line) - n, " %u", g.rules.Coins(r));
        RT_LOGF("cup-twist", "race end: twist %s, coins%s%c", TwistName(g.rules.twist()), line, 10);
    }
    g.counting = false; // the coins stay (g_coins) until the next RaceBegin
}

void OnItemUsed(uint32_t racer, uint32_t heldItemId, uint32_t step) {
    if (!g.counting || racer >= kRacers) return;
    if (heldItemId == kHeldLightning) {
        g.lightning[g.nextLightning++ % g.lightning.size()] = Use{static_cast<uint8_t>(racer), step};
    } else if (heldItemId == kHeldPow) {
        g.pow = Use{static_cast<uint8_t>(racer), step};
    } else if (heldItemId == kHeldStar || heldItemId == kHeldMega || heldItemId == kHeldBullet) {
        g.kartItemStep[racer] = step + 1;
    }
}

void OnDamage(uint32_t victim, uint32_t damageType, uint32_t touchedObj, uint32_t owner, uint32_t step,
              const std::array<uint8_t, kRacers>& places, const std::array<float, kRacers>& completion) {
    if (!g.counting || victim >= kRacers) return;
    Hit h;
    h.victim = static_cast<uint8_t>(victim);
    h.victimPlace = places[victim];
    h.step = step;
    if (touchedObj != 0) {
        h.cause = Cause::Item;
        h.attacker = owner < kRacers ? static_cast<uint8_t>(owner) : kNobody;
        h.throwId = touchedObj; // the object: one throw
    } else if (damageType == kDamageLightning) {
        h.cause = Cause::Lightning;
        if (const Use* u = LightningUseNear(step, victim); u != nullptr) {
            h.attacker = u->racer;
            h.throwId = 0x10000000u | (u->step & 0x0FFFFFFFu);
        } else {
            g.pending[victim] = Pending{h.victim, step, h.victimPlace}; // its user may show up in the next steps
            if (g.rules.twist() == Twist::Untouchable) Pay(h); // (costs nothing either way: lightning)
            return;
        }
    } else if (damageType == kDamagePow) {
        h.cause = Cause::Item;
        if (g.pow.racer != kNobody && g.pow.racer != victim && g.pow.step <= step && step - g.pow.step <= kPowWindow) {
            h.attacker = g.pow.racer;
            h.throwId = 0x20000000u | (g.pow.step & 0x0FFFFFFFu);
        }
    } else if (damageType == kDamageKart) {
        h.cause = Cause::Kart;
        // The racer in a star, mega or bullet nearest the victim in race completion.
        float best = kKartNear;
        for (uint32_t r = 0; r < kRacers; ++r) {
            if (r == victim || g.kartItemStep[r] == 0 || step + 1 - g.kartItemStep[r] > kKartWindow) continue;
            const float d = std::fabs(completion[r] - completion[victim]);
            if (Probe()) RT_LOGF("cup-twist", "kart hit: victim %u, candidate %u used %u steps ago, completion apart %.4f%c",
                                 victim + 1, r + 1, step + 1 - g.kartItemStep[r], d, 10);
            if (d <= best) {
                best = d;
                h.attacker = static_cast<uint8_t>(r);
            }
        }
        if (h.attacker != kNobody) h.throwId = 0x30000000u | (g.kartItemStep[h.attacker] & 0x0FFFFFFFu);
    } else {
        h.cause = Cause::Hazard;
        if (Probe()) RT_LOGF("cup-twist", "hazard hit: victim %u type %u%c", victim + 1, damageType, 10);
    }
    if (h.attacker < kRacers) h.attackerPlace = places[h.attacker];
    Pay(h);
}

void OnStep(uint32_t step, const std::array<uint8_t, kRacers>& places) {
    if (!g.counting) return;
    for (Pending& p : g.pending) {
        if (p.victim == kNobody) continue;
        if (const Use* u = LightningUseNear(p.step, p.victim); u != nullptr) {
            Hit h;
            h.victim = p.victim;
            h.victimPlace = p.victimPlace;
            h.cause = Cause::Lightning;
            h.step = p.step;
            h.attacker = u->racer;
            h.attackerPlace = places[u->racer];
            h.throwId = 0x10000000u | (u->step & 0x0FFFFFFFu);
            if (g.rules.twist() != Twist::Untouchable) Pay(h); // (already passed through for Untouchable: no cost)
            p = Pending{};
        } else if (step > p.step + kLightningSlack) {
            p = Pending{}; // nobody used lightning: nobody gets it
        }
    }
}

void OnDraftStep(uint32_t racer) {
    if (!g.counting) return;
    const uint32_t before = g.rules.Coins(racer);
    g.rules.OnDraftStep(racer);
    if (g.rules.Coins(racer) != before) Publish();
}

} // namespace cup_twist
