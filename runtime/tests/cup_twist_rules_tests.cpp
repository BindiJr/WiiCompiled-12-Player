#include "cup_twist_rules.h"

#include <cstdio>
#include <stdexcept>

namespace {

using namespace cup_twist_rules;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

std::array<int8_t, kRacers> NoTeams() {
    std::array<int8_t, kRacers> t{};
    t.fill(-1);
    return t;
}

Hit ItemHit(uint8_t attacker, uint8_t victim, uint32_t throwId, uint8_t attackerPlace = 5, uint8_t victimPlace = 3) {
    Hit h;
    h.attacker = attacker;
    h.victim = victim;
    h.throwId = throwId;
    h.cause = Cause::Item;
    h.attackerPlace = attackerPlace;
    h.victimPlace = victimPlace;
    return h;
}

void CheckOff() {
    Race r;
    r.Begin(Twist::Off, 12, NoTeams());
    r.OnHit(ItemHit(0, 1, 100));
    for (int i = 0; i < 1000; ++i) r.OnDraftStep(0);
    Require(r.Coins(0) == 0 && r.Coins(1) == 0, "off counts nothing");
}

void CheckBounty() {
    Race r;
    r.Begin(Twist::Bounty, 12, NoTeams());
    r.OnHit(ItemHit(0, 1, 100));
    Require(r.Coins(0) == 1 && r.LastChange(0) == 1, "an item hit pays 1");
    r.OnHit(ItemHit(0, 2, 100));
    Require(r.Coins(0) == 1, "one throw pays once (a second victim)");
    Hit later = ItemHit(0, 3, 100);
    later.step = kThrowSpan + 1;
    r.OnHit(later);
    Require(r.Coins(0) == 2, "the same object long after is a new throw (pooled objects)");
    r.OnHit(ItemHit(0, 0, 101));
    Require(r.Coins(0) == 2, "a self-hit never pays");
    Hit unknown = ItemHit(kNobody, 3, 0);
    r.OnHit(unknown);
    Require(r.Coins(3) == 0, "no attacker, nobody paid");
    for (uint32_t t = 200; t < 210; ++t) {
        Hit h = ItemHit(0, 1, t);
        h.step = kThrowSpan + 1;
        r.OnHit(h);
    }
    Require(r.Coins(0) == kMaxCoins, "capped at 5");
    Require(r.Changes(0) == kMaxCoins, "a change per coin, none past the cap");
    Hit hazard;
    hazard.victim = 4;
    hazard.cause = Cause::Hazard;
    r.OnHit(hazard);
    Require(r.Coins(4) == 0, "a hazard pays nobody");
}

void CheckTeams() {
    Race r;
    std::array<int8_t, kRacers> team{};
    for (uint32_t i = 0; i < kRacers; ++i) team[i] = static_cast<int8_t>(i % 2);
    r.Begin(Twist::Bounty, 12, team);
    r.OnHit(ItemHit(0, 2, 100));
    Require(r.Coins(0) == 0, "hitting a teammate pays nothing");
    r.OnHit(ItemHit(0, 1, 101));
    Require(r.Coins(0) == 1, "hitting the other team pays");
    Race u;
    u.Begin(Twist::Untouchable, 12, team);
    u.OnHit(ItemHit(0, 2, 100));
    Require(u.Coins(2) == 5, "a teammate's hit costs nothing");
}

void CheckGiantKiller() {
    Race r;
    r.Begin(Twist::GiantKiller, 12, NoTeams());
    r.OnHit(ItemHit(0, 1, 100, 3, 5));
    Require(r.Coins(0) == 0, "hitting someone behind pays nothing");
    r.OnHit(ItemHit(0, 1, 101, 5, 3));
    Require(r.Coins(0) == 1, "hitting someone ahead pays 1");
    r.OnHit(ItemHit(0, 2, 102, 5, 1));
    Require(r.Coins(0) == 3 && r.LastChange(0) == 2, "hitting 1st pays 2");
    // One throw (a POW) hits 3rd then 1st: it pays what its best hit is worth, once.
    r.OnHit(ItemHit(4, 5, 300, 6, 3));
    r.OnHit(ItemHit(4, 6, 300, 6, 1));
    r.OnHit(ItemHit(4, 7, 300, 6, 2));
    Require(r.Coins(4) == 2, "one throw pays its best hit's worth");
}

void CheckRevenge() {
    Race r;
    r.Begin(Twist::Revenge, 12, NoTeams());
    r.OnHit(ItemHit(1, 0, 100));
    Require(r.Coins(1) == 0, "the first hit pays nothing");
    r.OnHit(ItemHit(0, 1, 101));
    Require(r.Coins(0) == 2, "hitting back pays 2");
    r.OnHit(ItemHit(0, 1, 102));
    Require(r.Coins(0) == 2, "paid back already: no more");
    r.OnHit(ItemHit(1, 0, 103));
    Require(r.Coins(1) == 2, "the one hit back may hit back in turn");
    r.OnHit(ItemHit(2, 0, 104));
    r.OnHit(ItemHit(3, 0, 105));
    r.OnHit(ItemHit(0, 2, 106));
    r.OnHit(ItemHit(0, 3, 107));
    Require(r.Coins(0) == 5, "each one who hit you, paid back once each (capped)");
}

void CheckSlipstream() {
    Race r;
    r.Begin(Twist::Slipstream, 12, NoTeams());
    for (uint32_t i = 0; i < kDraftStepsPerCoin - 1; ++i) r.OnDraftStep(3);
    Require(r.Coins(3) == 0, "under 2 s: nothing");
    r.OnDraftStep(3);
    Require(r.Coins(3) == 1, "2 s of drafting: 1");
    r.OnHit(ItemHit(3, 1, 100));
    Require(r.Coins(3) == 1, "hits don't pay in Slipstream");
}

void CheckUntouchable() {
    Race r;
    r.Begin(Twist::Untouchable, 4, NoTeams());
    Require(r.Coins(0) == 5 && r.Coins(3) == 5 && r.Coins(4) == 0, "starts at 5 for the race's racers");
    r.OnHit(ItemHit(1, 0, 100));
    Require(r.Coins(0) == 4 && r.LastChange(0) == -1, "an item hit costs 1");
    Hit kart = ItemHit(kNobody, 0, 0);
    kart.cause = Cause::Kart;
    r.OnHit(kart);
    Require(r.Coins(0) == 3, "a star / mega / bullet contact costs 1, attacker known or not");
    Hit lightning = ItemHit(2, 0, 0);
    lightning.cause = Cause::Lightning;
    r.OnHit(lightning);
    Hit hazard = ItemHit(kNobody, 0, 0);
    hazard.cause = Cause::Hazard;
    r.OnHit(hazard);
    Require(r.Coins(0) == 3, "lightning and hazards cost nothing");
    Require(r.Coins(1) == 5, "the attacker gains nothing");
    for (int i = 0; i < 10; ++i) r.OnHit(ItemHit(1, 0, 200 + i));
    Require(r.Coins(0) == 0, "never below 0");
}

} // namespace

int main() {
    try {
        CheckOff();
        CheckBounty();
        CheckTeams();
        CheckGiantKiller();
        CheckRevenge();
        CheckSlipstream();
        CheckUntouchable();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "cup_twist_rules_tests FAILED: %s\n", e.what());
        return 1;
    }
    std::printf("cup_twist_rules_tests passed\n");
    return 0;
}
