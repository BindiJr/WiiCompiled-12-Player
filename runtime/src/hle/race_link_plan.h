// What two linked games agree on before a race (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK agree=1): each
// sends its six players and its rules; the race is game 1's rules with both games' players, game 1's on seats 1-6.
#pragma once

#include <array>
#include <cstdint>

struct RaceLinkSeat {
    uint8_t card = 0, slot = 0, drift = 0, team = 0; // the menus' (FrontEnd in menu_front_end.part.h)
    std::array<char, 32> name{};                     // the name tag, UTF-8, "" none
};
struct RaceLinkRules {
    uint32_t mode = 0, cls = 0, cpu = 0, items = 0, course = 0, twist = 0, races = 0, seriesRaces = 0;
};
constexpr uint32_t kRaceLinkSeats = 6; // a game
struct RaceLinkOffer {
    RaceLinkRules rules;
    std::array<RaceLinkSeat, kRaceLinkSeats> seats;
};

bool RaceLinkAgrees(); // the switch: races start from what both games agreed on
uint32_t RaceLinkSide(); // 0 or 1: game 1 or game 2
// Called every frame from when this game's people are ready: true once the other game's offer is here. Not when it runs
// another build or other mods (said in the log): then the race never starts.
bool RaceLinkAgree(const RaceLinkOffer& ours, RaceLinkOffer& theirs);
void RaceLinkKeepOffering(); // every pad read: the other game may not have ours yet
void RaceLinkSeatsHere(uint32_t seats); // whose controllers are here, a bit a seat, until called again with all (0xFFF)
