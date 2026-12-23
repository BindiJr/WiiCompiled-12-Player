// Cup twist: each race of a cup rewards one thing with coins (doc 114 section 7, doc 115). VS and team VS only.
// The menus pick the twist and call SetTwist before the race; the race side counts the coins live, shows them (own
// count on each player's screen, coins by the name over other karts) and writes them to the race file.
#pragma once
#include <cstdint>

namespace cup_twist {

enum class Twist : uint8_t {
    Off,
    Bounty,       // an item hit on anyone: 1
    GiantKiller,  // an item hit on someone ahead: 1, 2 if they are 1st
    Revenge,      // hitting back someone who hit you and whom you have not paid back yet: 2
    Slipstream,   // every 2 s of drafting: 1
    Untouchable,  // start with 5, minus 1 per item hit taken (lightning and course hazards don't count)
};

constexpr uint32_t kMaxCoins = 5; // a race

// The twist of the next race (and of the one running). Off: nothing is counted or drawn. Random is resolved by the
// menus: this never sees it. Kept until changed. MKW_CUP_TWIST=<name> (test switch) overrides it.
void SetTwist(Twist twist);
Twist CurrentTwist();
const char* TwistName(Twist twist); // "off", "bounty", "giant-killer", "revenge", "slipstream", "untouchable"

// Coins of racer (0-based, the game's racer index) in this race, 0 to kMaxCoins. Live during the race; after it
// ends the final value stays readable until the next race starts. 0 for every racer when the twist is Off or the
// race is a battle.
uint32_t CoinsThisRace(uint32_t racer);

} // namespace cup_twist
