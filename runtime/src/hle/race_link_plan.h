// What two linked games agree on before a race (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK agree=1): each
// sends its six players and its rules; the race is game 1's rules with both games' players, game 1's on seats 1-6.
#pragma once

#include <array>
#include <cstdint>

struct RaceLinkSeat {
    uint8_t card = 0, slot = 0, drift = 0, team = 0; // the menus' (FrontEnd in menu_front_end.part.h)
    std::array<char, 32> name{};                     // the name tag, UTF-8, "" none
    uint32_t id = 0;                                 // who they are in that game's night (cup_score.h): the same one race to race
};
struct RaceLinkRules {
    uint32_t mode = 0, cls = 0, cpu = 0, items = 0, course = 0, twist = 0, races = 0;
    uint32_t cup = 0, cupRace = 0; // the cup's number and how many of its races are done
    uint32_t apart = 0;            // one of the two raced without the other since: the cups aren't the same any more
};
constexpr uint32_t kRaceLinkSeats = 6; // a game
struct RaceLinkOffer {
    RaceLinkRules rules;
    std::array<RaceLinkSeat, kRaceLinkSeats> seats;
};

bool RaceLinkAgrees(); // the switch: races start from what both games agreed on. Not while the other game is gone (it was there before)
uint32_t RaceLinkSide(); // 0 or 1: game 1 or game 2
// Called every frame from when this game's people are ready: true once the other game's are too, with its offer. Not when it
// runs another build or other mods (RaceLinkRefused, and said in the log): then the race never starts.
bool RaceLinkAgree(const RaceLinkOffer& ours, RaceLinkOffer& theirs);
bool RaceLinkRefused();
// Someone wants to go back to Join. RaceLinkAgree is still called each frame, for the other game may have started already;
// true: it hasn't and won't (or isn't there), and this game's people may do as they like.
void RaceLinkTakeBack();
bool RaceLinkTakenBack();
bool RaceLinkTestBack(); // back=1 in the switch, once: the test takes its first "ready" of the second race back
void RaceLinkKeepTalking(bool racing); // every pad read: words get lost
// The other game quit, crashed, left the race or hasn't said a word for a while. In a race the CPU drives its players to the
// end; in the menus this game goes on alone, and they meet again before a race if it comes back.
bool RaceLinkLeftNotice();     // for a few seconds after it went, in the menus
bool RaceLinkApart();          // see RaceLinkRules::apart
uint32_t RaceLinkTheirSession(); // another number each time the other game is started
void RaceLinkLeaveRace();      // this game's people quit the race both are in
void RaceLinkBackOnPage();     // no race with the other game any more, until the next RaceLinkAgree
void RaceLinkSeatsHere(uint32_t seats); // whose controllers are here, a bit a seat, until called again with all (0xFFF)
