// VR for name tags (docs 115 sections 2, 3 and 6; doc 114). The game's own online formula, worked out by us after
// each race: every counted racer is compared with each other counted racer in turn, gaining by the game's win curve
// for each one it finished ahead of and losing by its loss curve for each one behind. Everyone starts at 5000; the
// range is 1 to 9999. Kept per tag id (front_end_profiles IdOf), in <user data>/Stats/vr.txt.
//
// Who counts: players with a name tag. Guests (no tag) and CPUs are left out, and nobody's VR moves because of them.
// Team races: each player is compared only with the other team's. Battle has its own rating, apart from the race one.
// A race left from the pause menu never reaches the update.
#pragma once

#include <cstdint>

struct CpuContext;

namespace vr {
constexpr int32_t kStart = 5000;
constexpr int32_t kMin = 1;
constexpr int32_t kMax = 9999;

// Player `player`'s VR (0 is player 1): the race rating, or with `battle` the battle rating. -1 when the player has no
// tag. Read on the game thread.
int32_t VrOf(uint32_t player, bool battle = false);
// How much the last race moved player `player`'s VR (negative for a loss); 0 when it didn't count for them or there
// was none yet. Kept until the next race ends.
int32_t LastChange(uint32_t player);
// Player `player`'s VR after the last race, when that race counted for them (else -1). Kept until the next race ends.
int32_t LastVr(uint32_t player);
// Whether the last race moved anyone's VR (false: no two counted players, or VR switched off).
bool LastRaceCounted();

// RacedataScenario::UpdatePoints (results_export.cpp's hook), after the game's points: works out and keeps the race's
// VR. `ctx`: the hook's, for calling the game's curves.
void OnRaceEnd(CpuContext* ctx, uint32_t scenario);
} // namespace vr
