// What two linked games agree on before a race (docs/8-player/130-rollback.md section 8, MKW_ROLLBACK_LINK agree=1): each
// sends its players and its rules; the race is game 1's rules with both games' players, game 1's on the first seats.
#pragma once

#include "race_link_ease.h"
#include "race_link_line.h"
#include "race_link_night.h"

#include <array>
#include <cstdint>
#include <vector>

struct RaceLinkSeat {
    uint8_t card = 0, slot = 0, drift = 0, team = 0; // the menus' (FrontEnd in menu_front_end.part.h)
    std::array<char, 32> name{};                     // the name tag, UTF-8, "" none
    uint32_t id = 0;                                 // who they are in that game's night (cup_score.h): the same one race to race
    int32_t vr = -1;                                 // (the races' or the battles', by the mode); -1 a guest
};
struct RaceLinkRules {
    uint32_t mode = 0, cls = 0, cpu = 0, items = 0, course = 0, twist = 0, races = 0;
    uint32_t cup = 0, cupRace = 0; // the cup's number and how many of its races are done
    uint32_t courses = 0, twistRule = 0; // the Courses row; the twist as picked on the Rules page (Random or one)
    uint32_t apart = 0;            // one of the two raced without the other since: the cups aren't the same any more
};
constexpr uint32_t kRaceLinkSeats = 8;  // a game's most: its screens are one TV's (screens.part.h kDisplayMostScreens)
constexpr uint32_t kRaceLinkAll = 12;  // both games' together
struct RaceLinkOffer {
    uint32_t players = 0; // the first ones of `seats`
    RaceLinkRules rules;
    std::array<RaceLinkSeat, kRaceLinkSeats> seats;
};

// From there to the race the two games share the pages (the twist, Courses): each tells, all the time, where its people are, and
// game 1 alone draws, for both. Game 2's own view never decides anything, so nobody can take a vote back too late.
struct RaceLinkVotes {
    std::array<uint8_t, kRaceLinkSeats> cursor{}, clock{}; // (clock: the countdown's vote, not theirs)
    std::array<int8_t, kRaceLinkSeats> vote{-1, -1, -1, -1, -1, -1, -1, -1};
    uint8_t draw = 0;   // game 1's: 1 the votes below are drawn from, 2 no vote (Courses: In order, Random)
    int8_t drawn = -1;  // the seat whose vote it is
    uint8_t course = 0; // (draw 2)
    std::array<int8_t, kRaceLinkAll> all{};
    std::array<uint8_t, kRaceLinkAll> order{}, clocks{};
};
// Game 1's leader ended the cup or the night on its pages: `count` goes up each time. here: its people still in, by its own ids.
struct RaceLinkEnd {
    uint32_t count = 0, night = 0;
    std::array<uint32_t, kRaceLinkSeats> here{};
};

bool RaceLinkAgrees(); // the switch: races start from what both games agreed on. Not while the other game is gone (it was there before)
uint32_t RaceLinkSide(); // 0 or 1: game 1 or game 2
// Called every frame from when this game's people are ready: true once the other game's are too, with its offer. Not when it
// runs another build or other mods (RaceLinkRefused, and said in the log): then the race never starts.
// `ours` is then what the other game was told. Nor with more than twelve players together (RaceLinkTooMany), until someone leaves.
bool RaceLinkAgree(RaceLinkOffer& ours, RaceLinkOffer& theirs);
bool RaceLinkTooMany();
bool RaceLinkTogether(); // the race to come or being run is with the other game
bool RaceLinkRefused();
bool RaceLinkOtherFiles(); // that was because a course file differs
// Someone wants to go back to Join. RaceLinkAgree is still called each frame, for the other game may have started already;
// true: it hasn't and won't (or isn't there), and this game's people may do as they like.
void RaceLinkTakeBack();
bool RaceLinkTakenBack();
bool RaceLinkTestBack(); // back=1 in the switch, once: the test takes its first "ready" of the second race back
bool RaceLinkTestEarly(); // (it goes on from that race's standings at once, to have to wait)
bool RaceLinkTestLeave(); // and once: its leader's B on the shared Courses page after that
bool RaceLinkTestDrop();  // drop=1: its last player leaves while it waits, another one while everyone votes
void RaceLinkWithdraw(); // not ready after all, without waiting to hear that it is known (the night went elsewhere)
// On the shared pages.
void RaceLinkTell(const RaceLinkVotes& votes, const RaceLinkEnd& end);
bool RaceLinkTheirVotes(RaceLinkVotes& votes); // false: nothing heard yet about this race
RaceLinkEnd RaceLinkTheirEnd();
// The evening, when the two aren't the same any more (race_link_night.h): what this game says of its own (`night`: to hand over,
// empty when it isn't its turn), and the other's. `ours.plan` is filled in. False: nothing heard about the race to come.
void RaceLinkTellNight(const race_link_night::Standing& standing, const std::vector<uint8_t>& night);
bool RaceLinkTheirNight(race_link_night::Standing& ours, race_link_night::Standing& theirs);
const std::vector<uint8_t>* RaceLinkNightBytes(); // the other's whole night, null until all of it is here
void RaceLinkNightSay(const char* what);          // (for the online report)
void RaceLinkLeavePages(); // back to this game's own pages; the other one finds out
bool RaceLinkPagesOff();   // the other one did, or has gone
void RaceLinkKeepTalking(bool racing); // every pad read: words get lost
// The other game quit, crashed, left the race or hasn't said a word for a while. In a race the CPU drives its players to the
// end; in the menus this game goes on alone, and they meet again before a race if it comes back.
bool RaceLinkLeftNotice();     // for a few seconds after it went, in the menus
bool RaceLinkHereNotice();     // for a few seconds after it came, in the menus
bool RaceLinkApart();          // see RaceLinkRules::apart
uint32_t RaceLinkTheirSession(); // another number each time the other game is started
void RaceLinkLeaveRace();      // this game's people quit the race both are in
void RaceLinkBackOnPage();     // no race with the other game any more, until the next RaceLinkAgree
// Linked while the game runs (the main menu's Online, doc 130 section 10), as the switch's own=1,agree=1,delay=auto does from the
// start. Side 0 waits to be called (host null), side 1 calls `host`. False: not with this disc, this address, or the port is taken.
bool RaceLinkPossible();
bool RaceLinkOpen(uint32_t side, const char* host);
void RaceLinkClose(); // says goodbye; only in the menus
bool RaceLinkOn();    // also before the other game came, and after it went
bool RaceLinkThere(); // the other game is there
race_link_line::Line RaceLinkLine(); // what a race over it will be like
int RaceLinkLost();   // messages that don't arrive, of 100
bool RaceLinkOtherMods(); // refused: the same version with other mods
bool RaceLinkRefusedCall(); // the PC called is there, with no game waiting on it (few networks tell)
bool RaceLinkOnHomeNetworkOf(uint32_t address); // this PC reaches it without leaving home
float RaceLinkWay();  // how long a message takes to it, in ms; 0 not known yet
uint32_t RaceLinkOwnAddress(); // what the other PC calls: 0 none
uint32_t RaceLinkEased(std::array<race_link_ease::Place, 12>& shifts); // whose karts are drawn elsewhere than they are, and by how much (race_link_ease.h)
uint32_t RaceLinkEaseStep(); // another number each step
void RaceLinkSeatsHere(uint32_t seats); // whose controllers are here, a bit a seat, until called again with all (0xFFF)
