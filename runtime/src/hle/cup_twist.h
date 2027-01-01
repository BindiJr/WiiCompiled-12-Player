// Cup twist: each race of a cup rewards one thing with coins (doc 114 section 7, doc 115). VS and team VS only.
// The menus pick the twist and call SetTwist before the race; the race side counts the coins live, shows them (own
// count on each player's screen, coins by the name over other karts) and writes them to the race file.
#pragma once
#include "cup_twist_rules.h" // runtime/include: the rules themselves, pure

#include <array>
#include <cstdint>
#include <vector>

namespace cup_twist {

// Off, Bounty (an item hit on anyone: 1), GiantKiller (an item hit on someone ahead: 1, 2 if they are 1st), Revenge
// (hitting back someone who hit you and whom you have not paid back yet: 2), Slipstream (every 2 s of drafting: 1),
// Untouchable (start with 5, minus 1 per item hit taken; lightning and course hazards don't count).
using Twist = cup_twist_rules::Twist;

constexpr uint32_t kMaxCoins = cup_twist_rules::kMaxCoins; // a race

// The twist of the next race (and of the one running). Off: nothing is counted or drawn. Random is resolved by the
// menus: this never sees it. Kept until changed. MKW_CUP_TWIST=<name> (test switch) overrides it.
void SetTwist(Twist twist);
Twist CurrentTwist();
const char* TwistName(Twist twist); // "off", "bounty", "giant-killer", "revenge", "slipstream", "untouchable"

// Coins of racer (0-based, the game's racer index) in this race, 0 to kMaxCoins. Live during the race; after it
// ends the final value stays readable until the next race starts. 0 for every racer when the twist is Off or the
// race is a battle.
uint32_t CoinsThisRace(uint32_t racer);

// ---- The race side (race_stats.cpp's hooks and the HUD; the menus don't need these) ----
bool Counting();                         // a twist is being counted in the race running now
// The last change of racer's coins (+1, +2, -1) and a counter that steps on each change (for the "+1" flash).
int32_t LastChange(uint32_t racer);
uint32_t Changes(uint32_t racer);
// team[r]: 0 or 1 in team VS, else -1. battle: no twist this race.
void RaceBegin(uint32_t racers, bool battle, const std::array<int8_t, cup_twist_rules::kRacers>& team);
void RollbackState(std::vector<uint8_t>& bytes, bool load); // the race's counting, taken or put back (race_rollback.part.h)
void RaceEnd(); // the coins stay readable until the next RaceBegin
uint32_t RaceSerial(); // counts RaceBegin calls: tells one race from the next
void OnItemUsed(uint32_t racer, uint32_t heldItemId, uint32_t step);
// A hit (one per damage run). touchedObj: the item object that touched the victim this step or the last (0 none), owner
// its thrower. places: every racer's place now (1 = first).
void OnDamage(uint32_t victim, uint32_t damageType, uint32_t touchedObj, uint32_t owner, uint32_t step,
              const std::array<uint8_t, cup_twist_rules::kRacers>& places,
              const std::array<float, cup_twist_rules::kRacers>& completion);
void OnStep(uint32_t step, const std::array<uint8_t, cup_twist_rules::kRacers>& places); // after the step's item uses
void OnDraftStep(uint32_t racer);

} // namespace cup_twist
