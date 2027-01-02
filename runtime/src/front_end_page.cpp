// Our own front end (docs/8-player/102-own-front-end-study.md): the page. The state and the hand-off are in
// hle/eight_view/menu_front_end.part.h; this only draws while that says our page is up (MKW_FRONT_END=1 and the
// multiplayer menu section showing). Drawn with RmlUi (aurora's) when the build has it, else a rough ImGui window.
// With the front end off nothing here loads: no font, no document, and aurora skips RmlUi's pass while no document
// is open, so the frame costs what it did without RmlUi.
#include <imgui.h>

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#include <RmlUi/Core.h>
#endif

#include <aurora/aurora.h>
#include <aurora/pad_cache.h>
#include <dolphin/pad.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include "hle/input/pad_hle.h"
#include "cup_night.h"
#include "cup_score.h"
#include "env_switches.h"
#include "front_end_layout.h"
#include "front_end_pointer.h"
#include "page_change.h"
#include "settings_scale.h"
#include "runtime_log.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

void FrameCaptureNamed(const char* name); // frame_capture.cpp

namespace front_end {
bool Active();
bool Leaving();
float GameFade();
float Cover();
void Start();
uint32_t& Players();
uint32_t& Tvs();
bool& Teams();
uint32_t& Course();
uint32_t Joined();
uint32_t Focus();
bool RulesOpen();
uint32_t Mode();
std::array<uint32_t, 5> Rules();
bool Refused();
uint32_t Tv(uint32_t port);
uint32_t Screen();
uint32_t CardOf(uint32_t port);
uint32_t StageOf(uint32_t port);
int32_t CountdownLeft(); // the countdown for people who haven't picked: frames left, -1 not shown
uint32_t ArrowPress(uint32_t port); // the last arrow press: a count times 2, plus 1 for right
// Miis (doc 104): card 24 (CardCount() 25 with Miis on), the chooser in the player's box, the Mii's face.
uint32_t CardCount();
bool OnMii(uint32_t port);
bool MiiChoosing(uint32_t port);
std::string MiiNameOf(uint32_t port);
uint32_t MiiOutfit(uint32_t port);
uint32_t MiiPlace(uint32_t port);
uint32_t MiiCount();
uint32_t MiiFaceBuffer(uint32_t port, uint32_t* width, uint32_t* height);
uint32_t MiiStripFace(uint32_t port, int k, uint32_t* width, uint32_t* height); // doc 105: face k from the cursor's
std::string MiiTabText(uint32_t port);
uint32_t VehicleOf(uint32_t port);
uint32_t MousePort();
uint32_t CupCourse(uint32_t cup, uint32_t row);
uint32_t CupColumn(uint32_t cup); // the course page's column (doc 110: Nitro and Retro by turns)
uint32_t CursorOf(uint32_t port);
int32_t VoteOf(uint32_t port);
uint32_t VoteOrderOf(uint32_t port);
bool VoteIn();
int32_t Drawn();
int32_t RoulettePlayer();
bool OneCourse(); // (every vote for the same course: no light, it is chosen at once)
void SetVotesByPort(bool on);
void SetCourseRows(uint32_t tv, bool rows);
bool Decided();
bool ModelsOn();
uint32_t ModelBuffer(uint32_t port, uint32_t* width, uint32_t* height);
bool ModelShown(uint32_t port);
bool PoseFits(uint32_t port, bool riding);
bool Standing(uint32_t port); // choosing a character, and a moment after picking one: no kart yet
uint32_t PickerPort(); // who leads the group (menu_front_end_lead.part.h)
float LeaveHeld();     // their B on Join, held to leave: 0 to 1
int LeadersPointerOn(); // the player whose box their pointer is on, not their own; -1 nobody
uint32_t CarryOnPort();
std::string LinkHint();  // two linked games: Join's hint after "A: join.", or empty
std::string LinkSays();  // two linked games: what the band says instead, or empty
bool SeatElsewhere(uint32_t port); // (this player is at the other one)
bool LinkFollows();      // and this is game 2: game 1's leader guides the night
uint32_t FewestHere();   // the players it takes to go on: 2, or 1 with another game's
int SeatNumber(uint32_t seat);                 // the number (from 0) this game shows for a seat's player; -1 none: at the other game
int TableNumber(const cup_score::Player& p); // and for one in the cup tables
uint32_t JoinEnds(); // Join's fourth button: 0 none, 1 End cup, 2 End the night
AskView AskNow();
bool PicksKept();         // (from Join between races: whoever stayed is done, their B changes it)
bool PicksWait();         // (nobody new: the page goes on by itself, or on PickerPort's A)
bool CoursesBackToJoin(); // (after a race: B, with no vote in, goes to Join)
uint32_t SeriesRace();
uint32_t SeriesRaces();
uint32_t DriftOf(uint32_t port);
void SetCardColumns(uint32_t tv, uint32_t columns);
void SetVehicleColumns(uint32_t tv, uint32_t columns); // (the vehicles all shown at once: how many a row; 0 one at a time)
uint32_t SlotOf(uint32_t port);           // which of the 12, as shown: 0-5 the karts, 6-11 the bikes
bool TwoVehicles();                       // battle: the standard kart and bike only
uint32_t StatsCharacter(uint32_t port);   // the character's row in the game's table (vehicle_stats.h)
uint32_t VehicleAt(uint32_t port, uint32_t slot);
uint32_t CardPlace(uint32_t card, uint32_t columns);
uint32_t RaceCount();
int32_t WaitingPort();
bool WaitingPadBack();
bool PadWindowDrawn();
bool CanCarryOn();
float CarryOnHeld();
uint32_t TeamOf(uint32_t port);
uint32_t TvOf(uint32_t port);
bool Picked(uint32_t port);
uint32_t PanelCap();
uint32_t CardOfCharacter(uint32_t character); // (a CPU's)
bool CpuPlaces();         // CPUs take the free places
bool OneTeamOnly();      // Teams with no CPUs, or Screens, and everyone on one side: the last pick waits
// Cups (doc 115, menu_front_end_cups.part.h).
uint32_t TwistRule();    // the Cup twist row: 0 Off, 1 Random, 2-6 the five
cup_score::Night NightNow();
uint32_t ScreenFrames(); // since the page came up
uint32_t CupTwist();     // this cup's: 0 off, 1-5
uint32_t CupTwistLit();  // the twist page's lit card (Random runs over them)
bool CupTwistPicked();
uint32_t CupOverPick();
int CupNight(); // Cup is over: its second half, the frame it is at (cup_night.h)
bool SuddenDeath();                 // from its page to the end of its race's ceremony
uint32_t SuddenSeat(uint32_t port); // the port a player of a number sits on now (their own, but for sudden death)
uint32_t OwnNumber(uint32_t seat);  // and back: the number of the player on a port
std::string CupHint();
std::string CupRuleNote(uint32_t row); // (a pick that starts the cup under way over, or waits for the next)
enum : int {
    kClickOption, kClickRuleLeft, kClickRuleRight, kClickStart, kClickCard, kClickBox, kClickVehicleLeft,
    kClickVehicleRight, kClickVehicle, kClickDriftLeft, kClickDriftRight, kClickDrift, kClickBack, kClickCup, kClickCourse,
    kClickRules, kClickCupOver, kClickPlayers, kClickPlayerCard, kClickPlayerFlip, kClickPlayerButton,
    kClickVehicleSlot, // (port * 16 + slot)
    kClickEnd, kClickAsk, kClickRandomTeams, kClickAddress
};
void Clicked(int kind, uint32_t index);
} // namespace front_end
void* GuestToHostPtr(uint32_t addr, size_t len); // hle/gx: an EFB copy's destination as aurora keys it

#include "front_end_globe.h"
#include "front_end_movie.h"
#include "player_stats_reader.h"
#include "players_page.h"
#include "vehicle_stats.h"
#include "vr_count.h"
#include "vr_file.h"
namespace front_end_art {
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path);
void Prepare(const char* archive);
void Register(); // front_end_art.cpp
}
namespace front_end_font {
float Feet();
float ClearRoom(char c, bool after);
bool Registered(); // front_end_font.cpp: the game's font is RmlUi's (keeps that file linked)
bool RasterText(std::string_view text, float inkH, int w, int h, std::vector<float>& cover, std::vector<float>& fill);
}

namespace settings_overlay::front_end_page {
namespace {

#ifdef AURORA_ENABLE_RMLUI
// The pages, doc 102's redo mockups (frontend-study/redo/mock2.py; approved Dec 2026). Sizes are the mockups' pixels
// at 1920x1080, in dp: while the page is up aurora's UI scale is the smaller of width / 1920 and height / 1080
// (settings_scale.h, shared with F10), so the page is the mockup at any window size (centred, 16:9; a 4:3 window
// fits it by width). The game's own art from the disc (game://, front_end_art.cpp) and its
// own font and text styles (front_end_font.cpp). Type: four sizes by role, as the font's cell height (cap * 51 / 27):
// TITLE 64.2dp (the page title), LARGE 83.1dp (Start, course names), BODY 56.7dp (everything else), SMALL 45.3dp
// (the player tags). Every cell is sized from the longest text it holds (mock2.py checks it), so text never squeezes.
// Plates: the game's see-through glass with its horizontal lines; a player's in their colour (the fill a dark tint,
// the frame the colour); a rules option dark with an olive frame, the picked one the game's red checker.
#define STRIPES "repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, #00000000 2dp, #00000000 4dp)"
constexpr const char* kStyle = R"RCSS(
body { width: 100%; height: 100%; font-family: "KartWhite"; font-size: 56.7dp; color: #ffffffff; background-color: #00000000; }
@spritesheet buttons {
  src: gamefont://e/2;
  button-b: 176px 0px 43px 51px;
}
#page { position: absolute; left: 50%; top: 50%; width: 1920dp; height: 1080dp; margin-left: -960dp; margin-top: -540dp; }
pointers { position: absolute; display: block; left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; pointer-events: none; }
div, img { position: absolute; box-sizing: border-box; white-space: nowrap; }
.hide { display: none; }
.t-lit { font-family: "KartLit"; }
.t-dim { font-family: "KartDim"; }
.t-white { font-family: "KartWhite"; }
.t-focus { font-family: "KartFocus"; }
.t-grey { font-family: "KartGrey"; }
.t-ok { font-family: "KartOk"; }
.t-revise { font-family: "KartRevise"; }
.t-red { font-family: "KartRed"; }
.t-blue { font-family: "KartBlue"; }
.large { font-size: 83.1dp; }
#title { left: 94dp; top: 41.6dp; font-family: "KartTitle"; font-size: 64.2dp; line-height: 64.2dp; }
#back-shadow { left: 138dp; top: 946dp; width: 306dp; height: 72dp; border-radius: 14dp; background-color: #8e8e8e; }
#back { left: 136dp; top: 940dp; width: 306dp; height: 72dp; border-radius: 14dp; border: 3dp #bebebe;
        decorator: vertical-gradient(#e8e8e8 #dcdcdc); }
#back .inner { left: 21dp; top: 7dp; width: 252dp; height: 50dp; border-radius: 6dp; background-color: #f3f3f3; }
/* (the game's own button at the game's own size: cap 40, the B glyph at the text's scale) */
#back .arrow-glyph { left: 35dp; top: -2.8dp; font-family: "KartTitle"; font-size: 75.6dp; line-height: 75.6dp; }
#back .b { left: 80dp; top: -4dp; width: 64dp; height: 75dp; decorator: image(button-b); }
#back .word { left: 137dp; top: -2.8dp; font-family: "KartTitle"; font-size: 75.6dp; line-height: 75.6dp; }
/* (4 dp of padding each side, its right edge 4 dp further out, so the text stays where it was: the band's width is
   its text's as the layout measures it, up to 2 px under what the text measures, e.g. "L / R: change screen.  A: OK.
   B: undo." in a 1920x1080 window: 774 px of text in 772.) */
/* The countdown for people who haven't picked (DrawCountdown): the game's own (its online pages' wifi_timer layout), at its
   size: each digit 64 units at half scale, 75.8 dp, its black shadow 3 units left and 3.5 down. */
#clock { left: 783dp; top: 839dp; width: 354dp; height: 76dp; }
.dg { width: 75.8dp; height: 75.8dp; top: 0dp; }
.dg.sh { image-color: #000000; }
/* The strip under the band's words, the game's (bg/blyt/obi_bottom_message, text_base and text_fuchi): at alpha 150 from
   #a0a0ff down to white, its left part fading in, a bright line along the top. (It ends where the blue line starts.) */
#bandbg { left: 612dp; top: 926dp; width: 1308dp; height: 57dp; }
#bandbg div { top: 0dp; height: 57dp; }
#bandbg .r { left: 216dp; right: 0dp; decorator: vertical-gradient(#a0a0ff96 #ffffff96); }
#bandbg .e { left: 216dp; right: 0dp; height: 4dp; decorator: vertical-gradient(#ffffff80 #ffffff00); }
#band { font-family: "KartBand"; right: 96dp; text-align: right; padding: 0dp 4dp 0dp 14dp; /* (room to the left: a small window measures a long line a little wider than its box) */ top: 929.65dp; line-height: 56.7dp; white-space: pre; }
.glass { border: 2dp #808088; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012cd #0c0c0ecd); }
.opt { border: 2dp #6b6900; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012cd #0c0c0ecd); text-align: center; }
/* The picked option (the game's Rules page, measured at 1080 lines): red running to orange down the button under a
   black checker of 8 dp cells (the game's tt_pattern_chek texture's dark half, at half its texels as the game draws
   it), in a dark olive frame, the text white. */
.opt.picked { border: 3dp #686200;
              decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat),
                         vertical-gradient(#9d0800 #9d4e00); }
/* The game's OK and Revise (its connect screen, measured): OK a dark gold plate with lighter bands every 19 dp, a dim
   gold top edge, a bright yellow bottom one, the sides glowing yellow down the middle; Revise black with faint grey
   bands, a thin olive top edge, the sides olive. Their side glows are the .sd children. */
.okb { border-top: 6dp #7a6400; border-bottom: 6dp #c4c200;
       decorator: repeating-linear-gradient(180deg, #3a2f00 0dp, #3a2f00 12dp, #524718 13dp, #524718 18dp, #3a2f00 19dp); }
.rvb { border-top: 3dp #7a7a00; border-bottom: 3dp #2b2506;
       decorator: repeating-linear-gradient(180deg, #000000e6 0dp, #000000e6 4dp, #0f0f0fe6 4dp, #0f0f0fe6 6dp); }
.sd { top: -6dp; bottom: -6dp; width: 6dp; display: none; }
.sd.l { left: -6dp; }
.sd.r { right: -6dp; }
.okb .sd { display: block; decorator: linear-gradient(180deg, #090800 0%, #c8c800 30%, #c8c800 48%, #a58500 52%, #a58500 70%, #111100 100%); }
.rvb .sd { display: block; top: -3dp; bottom: -3dp; decorator: linear-gradient(180deg, #0b0b00 0%, #645100 25%, #7a7a00 50%, #7a7a00 66%, #0d0b00 100%); }
/* The row's underline running on past its label, fading out to the right (the game's Rules page). */
.uline { left: 530dp; width: 1300dp; height: 3dp; decorator: horizontal-gradient(#5b5b04 #5b5b0400); }
.frame { border: 3dp #ffec3c; }
/* A player's tag: "P1" inside its plate with room above and below (its 30 dp inside; the font's capitals take about
   0.7 of its size). */
.tag { width: 78dp; height: 34dp; border-radius: 6dp; border: 2dp #141414; text-align: center; font-size: 36dp; line-height: 30dp; }
.arrow { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl); }
.arrow.right { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
#lobby, #chars, #courses, #panels, #twist, #ctable, #address, #globe, #homes { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; display: none; }
#page.on-lobby #lobby, #page.on-chars #chars, #page.on-courses #courses, #page.on-teams #panels, #page.on-tvs #panels, #page.on-twist #twist, #page.on-ctable #ctable, #page.on-address #address, #page.on-globe #globe, #page.on-homes #homes { display: block; }
/* (The page going out, doc 108 fix 2: shown while it slides away.) */
#page.out-lobby #lobby, #page.out-chars #chars, #page.out-courses #courses, #page.out-panels #panels, #page.out-twist #twist, #page.out-ctable #ctable, #page.out-address #address, #page.out-globe #globe, #page.out-homes #homes { display: block; }
/* Online's wait and its players (DrawGlobe, DrawHomes): the game's globe in its space, its white message window, and its
   members' plates. */
#space { top: 0dp; height: 1080dp; }
#spbg { top: 80dp; height: 912dp; left: 0dp; }
#spearth { top: 143dp; width: 792dp; height: 792dp; }
#gwin { left: 519dp; top: 391dp; width: 882dp; height: 272dp; border-radius: 26dp; border: 9dp #465aaa; background-color: #fcfcff; }
#gwin .gl { left: 0dp; top: 52dp; width: 864dp; text-align: center; font-family: "KartTitle"; font-size: 75.6dp; line-height: 80dp; }
#gwin .gd { top: 176dp; width: 24dp; height: 24dp; border-radius: 12dp; background-color: #cdd4eb; }
#gwin .gd.on { background-color: #5a82e6; }
.hplate { background-color: #000000; }
.hplate .hg { left: 4dp; top: 4dp; right: 4dp; bottom: 4dp; display: none; decorator: vertical-gradient(#ffea67 #c08a1c); }
.hplate.own .hg { display: block; }
.hplate .hi { left: 10dp; top: 10dp; right: 10dp; bottom: 10dp; decorator: vertical-gradient(#000000 #3f3f3f); }
.hplate .hw { left: 10dp; top: 10dp; right: 10dp; height: 42dp; background-color: #ffffff12; }
.hplate .hsh { image-color: #000000; }
.t-vr { font-family: "KartVr"; text-align: right; }
.t-vru { font-family: "KartVrUnit"; }
/* Teams and Screens (front-end-2, the user's mockups): two panels, Red / Blue or Screen 1 / 2, each player's box in
   theirs (its plate in the player's colour, lit once picked; the character or the controller; the tag; A until picked). */
.pnl { top: 178dp; width: 850dp; height: 484dp; background-color: #0000006e; border: 2dp #6e6e6e; }
/* (the head: the game's see-through striped plate, framed in the team's colour, as its team cards) */
.phead { top: 144dp; width: 460dp; height: 68dp; border: 3dp #808088; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012b4 #0c0c0eb4); }
.phead .pht { left: 30dp; top: 0dp; width: 300dp; height: 66dp; line-height: 64dp; font-size: 56.7dp; }
.phead .pcn { left: 326dp; top: 0dp; width: 110dp; height: 66dp; line-height: 64dp; font-size: 40dp; text-align: right; }
img.pflag { top: 139dp; width: 78dp; height: 78dp; }
.pcell { border: 2dp #6b6900; background-color: #0c0c0e90; }
.pbox { width: 196dp; height: 196dp; }
.pcpu div { left: 0dp; top: 0dp; width: 100%; height: 100%; text-align: center; font-size: 50dp; line-height: 192dp; }
.pcpu img { left: 2dp; top: 2dp; width: 104dp; height: 104dp; }
.pbox img.pf { left: 43dp; top: 27dp; width: 110dp; height: 110dp; }
.pbox img.pa { left: 150dp; top: 8dp; width: 38dp; height: 38dp; }
.pbox .tag { left: 59dp; top: 153dp; }
.pbname { display: none; }
.pbox.named .pbname { display: block; left: 6dp; top: 154dp; width: 180dp; height: 34dp; text-align: center; font-size: 36dp; line-height: 34dp; background-color: #101014c8; }
.pbox.s1.named .pbname { top: 119dp; width: 144dp; }
.pbox.s2.named .pbname { top: 88dp; width: 108dp; height: 28dp; line-height: 28dp; }
.pbox.named .tag, .pbox.s1.named .tag, .pbox.s2.named .tag { left: 5dp; top: 5dp; width: 56dp; height: 28dp; font-size: 30dp; line-height: 24dp; }
.pbox.s2.named .tag { width: 44dp; height: 24dp; font-size: 25dp; line-height: 20dp; }
.pbox.s1 { width: 160dp; height: 160dp; }
.pbox.s1 img.pf { left: 37dp; top: 20dp; width: 86dp; height: 86dp; }
.pbox.s1 img.pa { left: 116dp; top: 6dp; width: 36dp; height: 36dp; }
.pbox.s1 .tag { left: 41dp; top: 118dp; }
.pbox.s2 { width: 124dp; height: 124dp; }
.pbox.s2 img.pf { left: 31dp; top: 10dp; width: 62dp; height: 62dp; }
.pbox.s2 img.pa { left: 88dp; top: 4dp; width: 32dp; height: 32dp; }
.pbox.s2 .tag { left: 23dp; top: 84dp; }
.pbox.picked img.pa { display: none; }
/* Teams: the team's flag (the game's, as its Team Settings has it on each card) behind the head, which steps aside for it;
   with a name the P tag goes under the flag. */
.pbox img.ptf { display: none; }
.pbox.team img.ptf { display: block; left: 2dp; top: 2dp; width: 104dp; height: 104dp; }
.pbox.team.s1 img.ptf { width: 84dp; height: 84dp; }
.pbox.team.s2 img.ptf { left: 1dp; top: 1dp; width: 66dp; height: 66dp; }
.pbox.team img.pf { left: 72dp; top: 38dp; }
.pbox.team.s1 img.pf { left: 60dp; top: 28dp; }
.pbox.team.s2 img.pf { left: 48dp; top: 18dp; }
.pbox.team.named .tag { top: 120dp; }
.pbox.team.s1.named .tag { top: 86dp; }
.pbox.team.s2.named .tag { left: 3dp; top: 61dp; }
/* Screens: the controller as big in its box as the Join boxes draw it (405 of 426, a little high). */
.pbox.pad img.pf { left: 8dp; top: -6dp; width: 180dp; height: 180dp; }
.pbox.pad.s1 img.pf { left: 7dp; top: -5dp; width: 146dp; height: 146dp; }
.pbox.pad.s2 img.pf { left: 5dp; top: -4dp; width: 114dp; height: 114dp; }
#prand { left: 330dp; top: 720dp; width: 540dp; height: 100dp; line-height: 94dp; text-align: center; font-size: 64.2dp; }
#pok { top: 720dp; width: 540dp; height: 100dp; line-height: 94dp; text-align: center; font-size: 83.1dp; }
#pok.okb { line-height: 88dp; }
#pok.off { opacity: 0.45; }
/* The game's Classic Controller L and R (its race HUD's button pictures; the user's pick, Dec 19): L to the left panel, R to the right. */
img.plr { top: 147dp; width: 64dp; height: 64dp; }
.tile { top: 146dp; width: 140dp; height: 150dp; }
.tile img.pad { left: 18dp; top: 32dp; width: 104dp; height: 104dp; }
.tile img.a { left: 44dp; top: 58dp; width: 52dp; height: 52dp; }
.tile .tag { left: 31dp; top: 7dp; }
.tile.out img.pad { opacity: 0.22; }
.tile.out .tag { opacity: 0.45; }
.tile.in img.a { display: none; }
/* The rules: the game's Rules page (its rows, sizes and places at 1920 x 1080, the label plates, the options, Race
   Count's framed arrows, the OK bar; the focused row's pick grown as the game grows it), no players' strip. */
.label { left: 95dp; width: 435dp; height: 66dp; background-color: #000000c8; border-bottom: 3dp #5b5b04; }
.label div { left: 28dp; top: 0dp; line-height: 64dp; font-size: 75.6dp; }
.row-opt { width: 344dp; height: 62dp; line-height: 58dp; }
.row-opt.picked { line-height: 56dp; }
#lstack .row-opt { width: 275dp; height: 66dp; line-height: 58dp; font-size: 50dp; } /* (the game's: "Aggressive" 184 dp wide) */
#lstack #races, #lstack #twistv { font-size: 64.2dp; }
/* The Rules page's boxes as the game's (measured): 4 dp dark olive frames, the unpicked ones letting more of the flag
   through. */
#lstack .opt { border: 4dp #574d00; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#10101299 #0c0c0e99); }
#lstack .opt.picked { border: 4dp #574d00;
                      decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat),
                                 vertical-gradient(#9d0800 #9d4e00); }
#lstack .row-opt.picked { line-height: 58dp; }
#lstack .row-opt.grown, #lstack #races.grown, #lstack #twistv.grown { line-height: 72dp; border: 5dp #c8c800; } /* (the focused pick: the game's bright yellow frame) */
/* Its light (front_end_page_change.part.h PlaceFocusRing): one end of the frame dark, the other bright, and the other way round. */
#ring, #ring div { pointer-events: none; }
.rg { left: 0dp; top: 0dp; width: 100%; height: 100%; }
.rg div { left: 0dp; width: 100%; height: 5dp; decorator: linear-gradient(90deg, #a58500 0%, #a58500 45%, #c8c800 100%); }
.rg .b { bottom: 0dp; }
.rg .l, .rg .r { width: 5dp; height: 100%; top: 0dp; decorator: none; background-color: #a58500; }
.rg .r { left: auto; right: 0dp; background-color: #c8c800; }
#ring2 div { decorator: linear-gradient(90deg, #c8c800 0%, #a58500 55%, #a58500 100%); }
#ring2 .l { decorator: none; background-color: #c8c800; }
#ring2 .r { decorator: none; background-color: #a58500; }
.abox { width: 90dp; height: 50dp; border: 3dp #c8c8dc; background-color: #0c0c10e0; }
.abox .arrow { left: 26dp; top: -1dp; width: 32dp; height: 46dp; image-color: #dcdcff; }
#start { line-height: 98dp; text-align: center; font-size: 97.8dp; }
#start.okb { line-height: 92dp; }
#start.off { opacity: 0.45; }
#page.rules .tile, #page.rules .jb, #page.rules .nplate, #page.rules .npanel, #page.rules #kb { display: none; }
#page.typing #jstack { display: none; }
/* Join (quick start): the game's 12-box connect screen (Controller Registration with 12 players, M14): a box per player
   in 4 x 3, each the reconnect window's box (w055: the frame, the stripes, the controller's glow, the controller) at
   0.516, unlit until the player joins; on the right last time's rules, Go (the game's OK) and Change rules (Revise). */
.jb { width: 426.3dp; height: 426.3dp; transform-origin: 0dp 0dp; transform: scale(0.516); }
.jb img { left: 0dp; top: 0dp; width: 426.3dp; height: 426.3dp; }
.jb .jb-in { left: 28.4dp; top: 28.4dp; width: 369.5dp; height: 369.5dp; }
.jb .jb-con, .jb .jb-light { left: 10.7dp; top: -24dp; width: 405dp; height: 405dp; }
.jb .jb-con { opacity: 0.627; }
.jb .jb-light { opacity: 0.5; }
.jb .jb-flash { left: -8.8dp; top: -43.5dp; width: 443.7dp; height: 443.7dp; opacity: 0; }
.jb .jb-wflash { opacity: 0; }
.jb .jb-lead { left: 164dp; top: 18dp; width: 112dp; height: 112dp; } /* who leads the group: the Special Cup's crown */
.jb .tag { left: 42dp; top: 42dp; width: 116dp; height: 56dp; border-radius: 10dp; border: 4dp #141414; font-size: 56.7dp; line-height: 48dp; }
/* The name plate on a joined player's box, and the name panel over it, the tag list (doc 112). */
.nplate { width: 180dp; height: 50dp; border: 3dp #808088; background-color: #101014; text-align: center; font-size: 40dp; line-height: 44dp; }
.npanel { width: 246dp; height: 210dp; border: 3dp #808088; background-color: #0c0c10f4; }
.npanel .nrow { left: 2dp; width: 236dp; height: 40dp; padding-left: 12dp; font-size: 40dp; line-height: 40dp; }
.npanel .nrow.on { background-color: #9d2a00; }
.npanel .nrow.new { border-top: 1dp #6b6900; }
.npanel .nrow.taken { opacity: 0.4; }
.npanel .more { left: 212dp; width: 20dp; text-align: center; font-size: 30dp; line-height: 30dp; color: #ffe060; }
.nplate .typed { left: 9dp; text-align: left; white-space: pre; }
.nplate .caret { top: 6dp; width: 4dp; height: 32dp; background-color: #ffd400; }
/* The name keyboard (front_end_pointer.h KeyRect): the keys are the game's own friend code page's (common_w044_id_key): a
   checker edge round a black base, the letters dim; under a pointer 0.9 to full size, the edge in the player's colour and
   the letter lit; pressed, a lime letter stretched wide that settles as it fades. */
#kb { z-index: 0; /* (its own stack: a grown key stays under the pointers) */ left: 1122dp; top: 168dp; width: 776dp; height: 632dp; border: 3dp #6b6900; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012e6 #0c0c0ee6); }
#kb .kbhead { left: 0dp; top: 14dp; width: 770dp; text-align: center; font-size: 56.7dp; line-height: 64dp; }
#kb .kbhint { left: 0dp; top: 566dp; width: 770dp; text-align: center; font-size: 36dp; line-height: 44dp; white-space: pre; }
.kbkey { background-color: #8a8678; decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat); transform: scale(0.93); }
.kbkey .kbin { left: 5dp; top: 5dp; decorator: vertical-gradient(#24231f #060606); }
.kbkey.held .kbin { decorator: vertical-gradient(#5a5200 #262300); } /* (Shift while capitals are on) */
.kbkey.on .kbin { decorator: vertical-gradient(#7a4a00 #2a1600); }
.kbkey .kbt, .kbkey .kbf { left: 0dp; top: 0dp; text-align: center; font-size: 50dp; font-family: "Kart"; color: #cec4b0; } /* ("Kart": the plain style, which takes a colour) */
.kbkey.on .kbt { font-family: "KartLit"; color: #ffffff; }
.kbkey.wide .kbt, .kbkey.wide .kbf { font-size: 40dp; color: #f0e1aa; }
.kbkey .kbf, .kbkey.wide .kbf { color: #b4ff28; opacity: 0; }
#page.join #lstack { display: none; }
#page.rules #jstack, #page.rules #pointers { display: none; }
#page.changing #pointers { display: none; }
/* The Players screen (doc 115 section 7.3), over Join as the rules are. */
#page.players .jb, #page.players .nplate, #page.players .npanel, #page.players #jstack, #page.players #lstack { display: none; }
#page.players #kb { background-color: #0a0a0cf0; } /* (over the last cards at 4:3 and 16:10) */
#plscr { display: none; left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
#page.players #plscr { display: block; }
.pcard { border: 2dp #808088; }
#lobby .pcard.lit { border-width: 2dp; }
.pcard.many { decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#48484ee1 #36363ae1); }
.pcard img { left: 10dp; top: 11dp; width: 84dp; height: 84dp; }
.parrow { width: 72dp; height: 122dp; }
.parrow .arrow { left: 7dp; top: -4dp; width: 54dp; height: 126dp; image-color: #e2e4a0; }
#pp { border: 5dp #808088; }
#pp img { width: 84dp; height: 84dp; }
.t-soft { font-family: "Kart"; color: #a8a8b0; } /* (the plain style, which takes a colour) */
.pcard.pl .t-soft, .pcard.many .t-soft { color: #d4d4da; }
.ca { text-align: center; }
.ra { text-align: right; }
.prow { background-color: #9d2a00; }
#ybh { left: 0dp; bottom: 0dp; height: 14dp; background-color: #ffd400; }
#kbname { left: 175dp; top: 488dp; width: 420dp; height: 64dp; border: 3dp #808088; background-color: #0a0a0c; }
#kbname .tag { left: 8dp; top: 12dp; }
#kbtyped { left: 100dp; top: 3dp; width: 300dp; height: 52dp; line-height: 52dp; font-size: 56.7dp; white-space: pre; }
#kbcaret { top: 9dp; width: 4dp; height: 40dp; background-color: #ffd400; }
#go { left: 1212dp; top: 372dp; width: 570dp; height: 152dp; line-height: 146dp; text-align: center; font-size: 97.8dp; }
#go.okb { line-height: 140dp; }
#go.off { opacity: 0.45; }
#rulesbtn { left: 1242dp; top: 562dp; width: 512dp; height: 134dp; line-height: 128dp; text-align: center; font-size: 75.6dp; }
#rulesbtn.okb { line-height: 122dp; }
#endbtn { left: 1242dp; top: 780dp; width: 512dp; height: 90dp; text-align: center; font-size: 64.2dp; }
#playersbtn { left: 1242dp; top: 736dp; width: 512dp; height: 134dp; line-height: 128dp; text-align: center; font-size: 75.6dp; }
#rsum1 { left: 1160dp; top: 168dp; width: 680dp; height: 84dp; line-height: 84dp; font-size: 75.6dp; }
#rsum2, #rsum3 { left: 1160dp; width: 680dp; height: 50dp; line-height: 50dp; font-size: 40dp; }
#rsum2 { top: 252dp; }
#rsum3 { top: 302dp; }
.card { width: 128dp; height: 140dp; }
.card img { left: 16dp; top: 22dp; width: 96dp; height: 96dp; }
.player { width: 560dp; height: 116dp; }
.player .tag { left: 4dp; top: 13dp; }
.player img.face { left: 70dp; top: 34dp; width: 64dp; height: 64dp; }
/* MKW_FRONT_END_MODELS: the player's driver, the game's own model (its 256x256 texture), where the face is. */
img.model { width: 116dp; height: 116dp; }
/* Two TVs, each its own page (aurora's second context on the second display's window): the other TV's players as
   chips in the title bar (their colour's plate, lit once done; the tag and the character's face). */
.player .vname { font-size: 36dp; line-height: 40dp; }
/* A player's own pages (PlaceRow): no plate, the tag over the model at the outer top corner; the name strip, the vehicle's
   plate, the arrow panels and the drift buttons the game's. */
.player.own .tag { display: none; }
/* (The player's tag in the spot's outer top corner: the game's, as on the cards, over the model: the user, Dec 20.) */
.tag.ptag { width: 78dp; height: 34dp; }
.pname { height: 34dp; font-size: 40dp; line-height: 34dp; }
.nstrip, .vplate, .dbtn { text-align: center; }
.player .apan .arrow { left: 10%; top: 25%; width: 80%; height: 50%; }
/* (The game's arrow points left: flipped on the panel at the spot's right, so both point out.) */
.player .apan.flip .arrow { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
.chip { width: 176dp; height: 64dp; }
/* MKW_FRONT_END_CARDS: the grid's small cards; a tall card's arrows and drift plate narrower; OK! on a done card. */
.card.mini { width: 104dp; height: 112dp; }
.card.mini img { left: 12dp; top: 16dp; width: 80dp; height: 80dp; }
.player.card .tag { left: 3dp; top: 3dp; }
.player.card .arrow { width: 34dp; height: 28dp; }
.player.card .dbox { width: 150dp; }
.player.card .dbox .frame { width: 156dp; }
/* Doc 106 (layout C): the 6 x 4 grid's cards, and the two Mii outfit cards under it, three cells wide each (the game's
   outfit icon, its name). */
.card.six { width: 106dp; height: 116dp; }
.card.six img { left: 13dp; top: 18dp; width: 80dp; height: 80dp; }
.card .olab { display: none; }
.card.six.wide { width: 334dp; }
.card.six.wide img { left: 16dp; top: 10dp; width: 96dp; height: 96dp; }
.card.six.wide .olab { display: block; left: 126dp; top: 0dp; width: 196dp; height: 112dp; line-height: 112dp; font-size: 50dp; }
/* A panel's vehicle name: a step under the character's (smaller, the game's lit gold). */
.vline { text-align: center; }
.okstamp { font-family: "KartFocus"; font-size: 75.6dp; line-height: 80dp; text-align: center; color: #ffe14a; }
/* Two TVs: the other TV's players, there but not this TV's to follow: the alpha the game draws an empty controller place at
   (con_00: c1 alpha 160, as .jb-con). Every piece of a card, and their rows and cards on Courses. */
.far { opacity: 0.627; }
.chip .tag { left: 6dp; top: 14dp; }
.chip img { left: 100dp; top: 4dp; width: 56dp; height: 56dp; }
.player .name { left: 150dp; top: 1.65dp; line-height: 56.7dp; }
.player img.ride { left: 188dp; top: 63dp; width: 88dp; height: 46dp; }
.player .vehicle { left: 147dp; width: 170dp; top: 57.65dp; line-height: 56.7dp; text-align: center; }
.player .arrow { width: 49dp; height: 40dp; top: 66dp; }
.player .varr { left: 142dp; }
.player .varr.right { left: 274dp; }
.player .darr { left: 300dp; }
.player .darr.right { left: 518dp; }
/* MKW_FRONT_END_MODEL_LAYOUT=tall, 8 players or fewer: taller rows, a full-size model, the drift under the vehicle. */
.player.tall { height: 180dp; }
.player.tall img.face { top: 60dp; }
.player.tall .name { left: 190dp; top: 12dp; }
.player.tall img.ride { left: 228dp; top: 73dp; }
.player.tall .vehicle { left: 187dp; top: 67.65dp; }
.player.tall .varr { left: 182dp; top: 76dp; }
.player.tall .varr.right { left: 314dp; top: 76dp; }
.player.tall .dbox { left: 230dp; top: 126dp; }
.player.tall .darr { left: 190dp; top: 128dp; }
.player.tall .darr.right { left: 408dp; top: 128dp; }
/* The drift plate: its word inside it, centred top to bottom (a size it fits: the game's own Drift plates hold their
   word with room above and below). */
.dbox { left: 340dp; top: 64dp; width: 186dp; height: 44dp; text-align: center; }
.dbox div { left: 0dp; right: 0dp; top: 0dp; height: 44dp; font-size: 40dp; line-height: 44dp; }
.dbox.empty { border: 1dp #5a5a5a96; }
.dbox .frame { left: -5dp; top: -5dp; width: 192dp; height: 50dp; display: none; }
.dbox.picking .frame { display: block; }
/* Courses (doc 110, option B, the user's pick): 8 cups as columns, each the game's course page: the cup's icon over
   its banner (the game's blue-to-teal checker strip, fading at both ends; the cup's name in the buttons' lit style),
   then its 4 course buttons, each its band of the cup's movie dressed as the game's (screen-REFCOURSES-1): dark gold
   rails top and bottom, bright when a player is on it; an olive wash when nobody is; the name big, cream on brown
   (KartLit) lit, white not. The preview and the vote list (two columns of six) under them. */
.cup { width: 46dp; height: 46dp; top: 99dp; }
.cban { top: 145dp; width: 220dp; height: 36dp; text-align: center; font-size: 30dp; line-height: 36dp;
        decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat),
                   linear-gradient(90deg, #1446c800, #1662e8f0 22%, #14a6c8f0 78%, #14a6c800); }
.ctile { width: 220dp; height: 86dp; }
.ctile.glass { border: 2dp #4a4418; }
.ctile img.mv { left: 0dp; top: 0dp; width: 216dp; height: 82dp; }
.ctile.pl img.mv { left: -1dp; top: -1dp; width: 216dp; height: 82dp; }
.ctile .dim { left: 0dp; top: 0dp; width: 216dp; height: 82dp; background-color: #3a3214a8; }
.ctile.live .dim { display: none; }
.ctile .rail { left: 0dp; width: 216dp; height: 5dp; background-color: #6e641e; }
.ctile .rail.b { top: 77dp; }
.ctile.live .rail { background-color: #b7a800; }
.ctile .cname { left: 2dp; width: 212dp; top: 18dp; height: 46dp; text-align: center; font-size: 40dp; line-height: 46dp; }
.ctile.gold { border: 4dp #ecc046; }
#page.arenas .ctile .rail { display: none; }
/* Someone on it: the who:: frame is its edge, drawn over the tile's own 2 dp border and its rails' place (the tile's
   border clear, the rails hidden: one line, not two; the user, Dec 22). */
.ctile.who { border-color: #00000000; }
.ctile.who .rail { display: none; }
.tag.locked { border: 3dp #ffffff; }
.tag.more { background-color: #3c3c44; }
.tag.mini { width: 50dp; height: 26dp; border-radius: 5dp; font-size: 25dp; line-height: 23dp; }
/* Who is on a card (doc 109 A): the card's frame split among them in their colours, and a numbered tab each on its top
   edge (half above it); past 4 the first 3 and "+N". */
.tag.tab { width: 28dp; height: 26dp; border-radius: 5dp; font-size: 25dp; line-height: 22dp; }
.tag.tab.locked { border: 2dp #ffffff; }
.tag.tab.more { width: 38dp; }
.cside { width: 4dp; height: 4dp; }
/* Picked (the user, Dec 25): a card or tile fills with the colour of whoever has picked it, white-edged inside the frame, as the
   picked boxes of Teams and Screens; choosing on it is the frame alone. .wash: the OK's light on a course, over the whole tile. */
.fill { display: none; border: 2dp #ffffff; }
.wash { left: 0dp; top: 0dp; width: 100%; height: 100%; background-color: #ffffff; pointer-events: none; }
.cnt { left: 0dp; top: 0dp; width: 100%; height: 100%; font-family: "KartLight"; }
.lclip { left: 0dp; top: 0dp; width: 100%; height: 100%; overflow: hidden; clip: always; pointer-events: none; }
#chars .card.who { border-color: #00000000; } /* (its edge clear while the who frame is on it: one line, not two) */
/* A course's votes: the white edge of the voters' tabs (their rows are lit too), the picture and the name clear. */
#courses .tag.tab.locked { width: 30dp; height: 28dp; margin: -1dp 0dp 0dp -1dp; border: 3dp #ffffff; }
/* Arenas (battle's course page): the battle cups (Wii, Retro) as two columns, each its icon and its 5 arenas down it,
   each tile its arena's strip of the cup's movie (thp/battle: a 336 x 250 picture an arena), as the game's course
   buttons show a band; the names the course tiles' size. */
#agrid, #cgrid { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
#agrid { display: none; }
#page.arenas #agrid { display: block; }
#page.arenas #cgrid { display: none; }
.acup { width: 84dp; height: 84dp; top: 140dp; }
.atile { width: 584dp; height: 124dp; }
.atile img.mv, .atile .dim { width: 580dp; height: 120dp; }
.atile .dim { background-color: #0a0a0e80; }
.atile.glass { border: 2dp #808088; }
.atile.pl img.mv { width: 580dp; height: 120dp; }
.atile .cname { width: 580dp; top: 76dp; }
#prev { left: 38dp; top: 604dp; width: 400dp; height: 150dp; border: 3dp #b7a800; }
#prev.gold { border: 4dp #ecc046; }
#prev img { left: 0dp; top: 0dp; width: 394dp; height: 144dp; }
#pvname { left: 38dp; width: 400dp; top: 760dp; text-align: center; line-height: 56.7dp; }
#page.arenas #prev { left: 1380dp; top: 136dp; width: 480dp; height: 173dp; border: 3dp #808088; }
#page.arenas #prev.gold { border: 4dp #ecc046; }
#page.arenas #prev img { width: 474dp; height: 167dp; }
#page.arenas #pvname { left: 1380dp; width: 480dp; top: 314dp; }
/* (A step under the title, clear of the blue line, which is higher here than under the title.) */
#pfacts { left: 860dp; width: 1000dp; top: 31dp; text-align: right; white-space: pre; font-family: "KartTitle"; font-size: 50dp; line-height: 50dp; }
/* A vote: the game's own plate (common_w058_vote), everything in it placed each frame by the plate's height. */
.vplate { background-color: #000000; }
.vplate .hg { display: none; }
.vplate.gold .hg { display: block; }
.vplate .hi { decorator: vertical-gradient(#000000 #3f3f3f); }
.vplate .hw { background-color: #ffffff12; }
.vplate .hsh { image-color: #000000; }
.vplate.wait { background-color: #000000a0; } /* (not voted yet: a step behind the ones that have) */
.vplate.wait .hi { decorator: vertical-gradient(#00000060 #18181860); }
.vplate.wait .hw { display: none; }
.t-vote { font-family: "KartVote"; }
.vplate .vl { text-align: left; }
/* A player's own panel on Courses (32:9, doc 113): their tag and face, OK! once voted, the picture and the name of the
   course they are on. */
.own { border: 2dp #000000; decorator: vertical-gradient(#101010f0 #161616f0); }
.own.voted { decorator: vertical-gradient(#000000 #3f3f3f); }
.own .tag { left: 8dp; top: 8dp; }
.own img.of { left: 94dp; top: 4dp; width: 44dp; height: 44dp; }
.own .ok { top: 2dp; width: 110dp; height: 46dp; line-height: 46dp; font-size: 45.3dp; text-align: right; color: #ffe14a; font-family: "KartFocus"; }
.own .on { text-align: center; }
.own .owho { height: 36dp; line-height: 36dp; text-align: center; background-color: #101014c8; } /* (their name tag, over the picture's top) */
.own.gold { border: 6dp #ffdd00; }
/* 2 to 4 players (doc 119): the same panel as a card under the courses, the preview framed in the player's colour. */
.own.vcard .tag { font-size: 36dp; line-height: 30dp; }
.own.vcard .ok { color: #ffe14a; }
.own.vcard .owho { background-color: transparent; text-align: left; }
/* The standings and the cup's end as a card each. */
.ccard .cr { text-align: right; }
.ccard .cl { text-align: left; }
.ccard .cm { text-align: center; }
.ccard .cell { background-color: #00000078; }
.ccard .cell.none { background-color: #00000030; }
/* A square a race, or a cup of the night: the game's dark striped glass; a win its picked option's checker
   over the player's own colour (below, a rule each), in the lit yellow frame. */
.csq { border: 2dp #6b6900; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012cd #0c0c0ecd); text-align: center; }
.csq.win { border: 3dp #ffec3c; }
.ccard.left { opacity: 0.55; }
.stack { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
/* The mouse: these pages' layers, frames, tags and models let a click through to the button under them. */
#chars, #courses { pointer-events: none; }
.card, .player, .ctile, .cup, .acup, .gcell { pointer-events: auto; }
/* 2 to 4 players (doc 119): the 12 vehicles in each panel, the one picked its player's lit plate, the rest dark, dimmer off
   the vehicle step; the seven bars as the game's own vehicle page has them, the word over its bar. */
#gars { pointer-events: none; }
.gcell { border: 2dp #46464a; background-color: #0a0a0c; }
.gcell.on { border: 2dp #6c6c72; }
.gcell img { opacity: 0.45; }
.gcell.on img, .gcell.pl img { opacity: 1; }
.garage.far .gcell img { opacity: 0.282; } /* (their own opacity, not the garage's: the two times each other) */
.garage.far .gcell.on img, .garage.far .gcell.pl img { opacity: 0.627; }
/* A stat: the parts of the game's control common_w099_machine_ability (front_end_layout.h StatRow has their places). The
   plate and its shadow: the game's one corner texture, mirrored, stretched wider than tall as the layout does (DrawGarage
   scales it). The line: tt_ability_graph, its two darkest ends left out, times the player's colour (.gline.pN). */
@spritesheet ability {
  src: game://Scene/UI/MenuMulti.szs/control/timg/tt_window_vol1.tpl;
  resolution: 1x;
  ab-c: 0px 0px 7px 7px;
  ab-t: 6px 0px 1px 7px;
  ab-l: 0px 6px 7px 1px;
  ab-m: 5px 5px 1px 1px;
}
@spritesheet abilityline {
  src: game://Scene/UI/MenuMulti.szs/control/timg/tt_ability_graph_00.tpl#shade;
  resolution: 1x;
  ab-line: 0px 12px 24px 46px;
}
.gframe, .gshadow { left: 0dp; height: 25dp; transform-origin: 0dp 0dp;
          decorator: tiled-box(ab-c, ab-t, ab-c flip-horizontal, ab-l, ab-m, ab-l flip-horizontal,
                               ab-c flip-vertical, ab-t flip-vertical, ab-c rotate-180); }
.gframe { image-color: #515151; }
.gshadow { image-color: #000000; }
.ggroove { decorator: horizontal-gradient(#323232 #080808); }
.gword { left: 2dp; top: 0dp; transform: skewX(-11.3deg); }
/* The slanted look (MKW_FRONT_END_LOOK=slant, doc 102 section 8.4): as the game's pages, whole stacks of buttons turn
   a few degrees and step over each other on the flag; the buttons themselves stay square. */
#page.slant #lstack { transform: rotate(-1.5deg); transform-origin: 1000dp 560dp; }
#page.slant #lcol { transform: rotate(1.2deg); transform-origin: 310dp 520dp; }
#page.slant #rcol { transform: rotate(-1.2deg); transform-origin: 1610dp 520dp; }
#page.slant #cstack { transform: rotate(-2deg); transform-origin: 700dp 500dp; }
#page.slant #pstack { transform: rotate(2.5deg); transform-origin: 1620dp 500dp; }
/* The cup's pages (doc 115; the user's picks from mock_twist.py): the twist's five cards over its plate; the standings, a
   row a player in their colour; Cup is over, the same rows beside tonight's plate and its two buttons. */
.tcard { top: 170dp; height: 250dp; }
.tcard img { left: 50%; margin-left: -65dp; top: 30dp; width: 130dp; height: 130dp; opacity: 0.4; }
.tcard .tn { left: 0dp; right: 0dp; top: 176dp; text-align: center; font-family: "KartDim"; font-size: 56.7dp; line-height: 64dp; }
.tcard.picked img { opacity: 1; }
.tcard.picked .tn { font-family: "KartLit"; }
#tplate { top: 460dp; height: 420dp; }
#tplate div { left: 0dp; right: 0dp; text-align: center; }
#tname { top: 28dp; font-size: 120dp; line-height: 120dp; }
#trule { top: 158dp; font-size: 75.6dp; line-height: 80dp; }
#tcoin { top: 282dp; width: 84dp; height: 84dp; }
#slevel { font-size: 83.1dp; line-height: 100dp; }
#page.sudden #twist .tcard, #page.sudden #tplate { display: none; }
.sdc { text-align: center; overflow: hidden; clip: always; }
.sdn { background-color: #101014a0; }
.sdb { position: absolute; overflow: hidden; clip: always; }
#tplate #tpays { top: 288dp; right: auto; text-align: left; font-size: 64.2dp; line-height: 72dp; white-space: pre; }
.crow .cr { top: 0dp; text-align: right; }
.crow .cl { top: 0dp; text-align: left; }
.crow.left { opacity: 0.55; }
.crow .sub { opacity: 0.88; }
.crow .none { opacity: 0.65; }
.crow.tred { border: 3dp #d23c32; }
.crow.tblue { border: 3dp #3c8cf0; }
#cuLine { height: 5dp; background-color: #ffe03c; }
.cside2 div { white-space: pre; }
.cside2 .hr { left: 30dp; right: 30dp; height: 2dp; background-color: #968c46; }
.cside2 .ck { text-align: left; left: 30dp; font-size: 50dp; line-height: 56dp; }
.cside2 .cv { text-align: left; font-size: 50dp; line-height: 56dp; }
.cside2 .cm { left: 0dp; right: 0dp; text-align: center; }
#askbg { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; background-color: #000000a8; }
#askp div { white-space: pre; }
#askp .cm { left: 0dp; right: 0dp; text-align: center; }
.cbtn { height: 110dp; line-height: 104dp; }
.cbtn.picked { line-height: 102dp; }
/* A player's controller gone (DrawPadWindow): the game's own reconnect window, drawn as the game draws it (its layouts
   pad_recognize common_w056 (the bubble) and common_w055 (the controller's box), its art; placed as on a 1080p screen):
   the screen washed white under a grey checker, the white bubble with its dark rim and blue inner glow, the game's
   words in grey, and the box with the controller (shown once it is back) over the player's light pattern. */
#padwait { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
#pw-box { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; transform-origin: 960dp 521dp; } /* (the Window's centre) */
#pw-wash { left: -2000dp; top: -2000dp; width: 5920dp; height: 5080dp; background-color: #f2f2f4a6; }
.pw-ck { width: 90dp; height: 90dp; background-color: #7c7c8436; }
/* The layouts' units at 1080 lines: 1 unit = 1080/456 dp. The bubble (w056 Window, 580 x 330 at y 8): its one frame
   texture (tt_fukidashi_window_kado_common, the black rim and the blue glow fading to white, one texel a unit) in the
   four corners, mirrored as the game mirrors it, its last row and column stretched along the edges, white inside. */
@spritesheet pwkado {
  src: game://Scene/UI/MenuMulti.szs/pad_recognize/timg/tt_fukidashi_window_kado_common.tpl;
  resolution: 0.42222x;
  pw-kc: 0px 0px 37px 37px;
  pw-kt: 30px 0px 1px 37px;  /* (columns and rows past 24 are all alike; 30, not the last, which the filter blends */
  pw-kl: 0px 30px 37px 1px;  /*  with the clear texels beyond it) */
  pw-km: 30px 30px 1px 1px;
}
#pw-bubble { left: 273.2dp; top: 130.3dp; width: 1373.7dp; height: 781.6dp;
             decorator: tiled-box(pw-kc, pw-kt, pw-kc flip-horizontal, pw-kl, pw-km, pw-kl flip-horizontal,
                                  pw-kc flip-vertical, pw-kt flip-vertical, pw-kc rotate-180); }
.pw-cki { background-color: #f7f9fb; } /* w056 check: tt_pattern_chek_alpha_nasi, 18 x 10 tiles over 527 x 287 */
.pw-line { left: 340.3dp; width: 1239.4dp; height: 81.3dp; line-height: 81.3dp; text-align: center;
           font-family: "KartTitle"; font-size: 97.8dp; } /* (w056 text: 41.3 units, lines 7 closer) */
/* The box (w055, at w056 icon_set_null, y -42): waku 180 units, the stripes 156 (borderline), the controller 171
   (con_null y 45 at 0.95, its pictures at y -32), the light bar (text_set_p, y -47). */
#pw-icon { left: 746.8dp; top: 426.3dp; width: 426.3dp; height: 426.3dp; }
#pw-icon img { left: 0dp; top: 0dp; width: 426.3dp; height: 426.3dp; }
#pw-in { left: 28.4dp; top: 28.4dp; width: 369.5dp; height: 369.5dp; }
#pw-icon #pw-con, #pw-icon #pw-light { left: 10.7dp; top: -24dp; width: 405dp; height: 405dp; }
#pw-icon #pw-con { opacity: 0.627; } /* (con_00: c1 alpha 160) */
#pw-icon #pw-light { opacity: 0.5; }  /* (con_light: c1 alpha 128) */
#pw-icon #pw-flash { left: -8.8dp; top: -43.5dp; width: 443.7dp; height: 443.7dp; opacity: 0; } /* con_light_01, 1.0957 */
#pw-icon #pw-wflash { opacity: 0; } /* waku_light */
/* The player's tag where the game draws its light bar (the user's call, Dec 19: at 12 players light patterns confuse;
   "P6" as everywhere on our pages), the tag's look at 2.4x. Unlit while the controller is gone, as the controller. */
#pw-icon #pw-tag { left: 119.7dp; top: 283.6dp; width: 187dp; height: 82dp; border-radius: 14dp; border: 5dp #141414;
                   font-size: 83.1dp; line-height: 72dp; }
/* Under it, ours: carry on without them, filling as Y is held (one of our buttons: the stripes, the gold frame). */
#pw-go { left: 460dp; top: 934dp; width: 1000dp; height: 88dp; border: 3dp #b7a800;
         decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012f2 #0c0c0ef2); }
#pw-held { left: 0dp; top: 0dp; height: 82dp; width: 0dp; background-color: #c86a00; }
#pw-say { left: 0dp; top: 0dp; width: 994dp; height: 82dp; line-height: 82dp; text-align: center; font-size: 50dp; color: #ffffff; }
)RCSS";
#undef STRIPES

// The players' colours: 1-4 the game's (its HUD and controller page: yellow, blue, red, green), 5-12 the fork's
// (divider.part.h kExtraHudColours; 12 black draws with its light colour on the dark page). 13: the unlit courses.
constexpr uint8_t kColours[13][3] = {{240, 200, 0},   {20, 130, 240}, {225, 30, 30},   {40, 190, 70},  {150, 70, 255},
                                     {255, 130, 0},   {0, 190, 160},  {255, 80, 170},  {150, 90, 40},  {170, 240, 30},
                                     {235, 235, 240}, {110, 110, 125}, {150, 130, 40}};
constexpr const char* kRowNames[8] = {"Mode", "Class", "CPU", "Items", "Courses", "Races", "Cup twist", "Screens"};
const char* const kRowOptions[8][4] = {{"VS", "Team VS", "Balloon Battle", "Coin Runners"},
                                       {"50cc", "100cc", "150cc", "Mirror"},
                                       {"Easy", "Normal", "Hard", "None"},
                                       {"Balanced", "Aggressive", "Strategic", "None"},
                                       {"Choose", "Random", "In Order"},
                                       {},
                                       {},
                                       {"One TV", "Two TVs"}};
// Battle's CPU row: only whether there are any.
// (the arenas have one driving speed for every CPU level, doc 115 section 11)
constexpr const char* kBattleCpuHelp = "They drive as fast at every level.";
constexpr uint32_t kRowCpu = 2;
constexpr uint32_t kRowCount = 8, kRowRaces = 5, kRowTwist = 6, kRowScreens = 7, kRowStart = 8;
using front_end_layout::kRowY, front_end_layout::kRowPitch, front_end_layout::kRowH, front_end_layout::kRowGrownH, front_end_layout::kOkH;
constexpr int kOptX = 538, kOptPitch = 332, kOkY = front_end_layout::OkTop(8);
// The cup twists (doc 115): cup_twist.h's order after Off, the game's item for each, what it pays for.
struct TwistArt {
    const char* name;
    const char* item;
    const char* rule;
};
constexpr TwistArt kTwists[5] = {{"Bounty", "tt_item_kame_red", "Hit anyone with an item: 1 coin."},
                                 {"Giant killer", "tt_item_kame_wing", "Hit someone ahead of you: 1 coin.  1st: 2."},
                                 {"Revenge", "tt_item_bomb_hei", "Hit back someone who hit you: 2 coins."},
                                 {"Slipstream", "tt_item_kinoko_3", "Ride in a slipstream: 1 coin every 2 seconds."},
                                 {"Untouchable", "tt_item_star", "Start with 5 coins.  Each item hit you take: 1 less."}};
const char* TwistRowName(uint32_t rule) { return rule == 0 ? "Off" : rule == 1 ? "Random" : kTwists[(rule - 2) % 5].name; }
// What the band says for the focused row's pick: only what the pick's own word doesn't (the user, Dec 24: no line for what
// is evident; words are for a hidden button, a refusal, or a difference nobody can see).
const char* const kRowHelp[8][4] = {{nullptr, nullptr, "Pop the other team's balloons.", "Grab the most coins for your team."},
                                    {nullptr, nullptr, nullptr, "Mirror: 150cc on mirrored courses."},
                                    {},
                                    {"Every item, as usual.", "More powerful items.", "Items that reward a plan.", "No items."},
                                    {"Everyone votes for each course.", nullptr, "The cups' courses, in order."},
                                    {},
                                    {},
                                    {}};

// The cards (menu_front_end.part.h kCards, the same order): the game's 64x64 icon and the name.
struct CardArt {
    const char* code;
    const char* name;
};
// The cards: the 24 characters, then the Mii card (doc 104; hidden with MKW_FRONT_END_MIIS=0: front_end::CardCount()).
constexpr int kCardCount = 26;
constexpr CardArt kCardArt[26] = {
    {"baby_mario", "Baby Mario"}, {"baby_luigi", "Baby Luigi"}, {"baby_peach", "Baby Peach"}, {"baby_daisy", "Baby Daisy"},
    {"kinopio", "Toad"},          {"kinopico", "Toadette"},     {"noko", "Koopa Troopa"},     {"karon", "Dry Bones"},
    {"mario", "Mario"},           {"luigi", "Luigi"},           {"peach", "Peach"},           {"daisy", "Daisy"},
    {"yoshi", "Yoshi"},           {"catherine", "Birdo"},       {"didy", "Diddy Kong"},       {"koopa_jr", "Bowser Jr."},
    {"wario", "Wario"},           {"waluigi", "Waluigi"},       {"donky", "Donkey Kong"},     {"koopa", "Bowser"},
    {"teresa", "King Boo"},       {"roseta", "Rosalina"},       {"funky", "Funky Kong"},      {"hone_koopa", "Dry Bowser"},
    {"mii_suit_a", "Mii"},        {"mii_suit_b", "Mii"}};
// The cups (menu_front_end.part.h kCups' order): the game's cup icon and the name; the courses' names by id.
struct CupArt {
    const char* code;
    const char* name;
};
constexpr CupArt kCupArt[8] = {{"kinoko", "Mushroom"}, {"flower", "Flower"}, {"star", "Star"},     {"oukan", "Special"},
                               {"koura", "Shell"},     {"banana", "Banana"}, {"konoha", "Leaf"}, {"thunder", "Lightning"}};
const char* CourseName(uint32_t id) {
    static constexpr const char* kNames[32] = {
        "Mario Circuit",    "Moo Moo Meadows",    "Mushroom Gorge",      "Grumble Volcano",     "Toad's Factory",
        "Coconut Mall",     "DK Summit",          "Wario's Gold Mine",   "Luigi Circuit",       "Daisy Circuit",
        "Moonview Highway", "Maple Treeway",      "Bowser's Castle",     "Rainbow Road",        "Dry Dry Ruins",
        "Koopa Cape",       "GCN Peach Beach",    "GCN Mario Circuit",   "GCN Waluigi Stadium", "GCN DK Mountain",
        "DS Yoshi Falls",   "DS Desert Hills",    "DS Peach Gardens",    "DS Delfino Square",   "SNES Mario Circuit 3",
        "SNES Ghost Valley 2", "N64 Mario Raceway", "N64 Sherbet Land",  "N64 Bowser's Castle", "N64 DK's Jungle Parkway",
        "GBA Bowser Castle 3", "GBA Shy Guy Beach"};
    return id < 32 ? kNames[id] : "";
}

// A vehicle id's picture (the game's model names, StaticR.rel's table: ids 0x00-0x11 karts, 0x12-0x23 bikes).
std::string VehicleArt(uint32_t id) {
    static constexpr const char* kModels[18] = {"sdf", "mdf", "ldf", "sa", "ma", "la", "sb", "mb", "lb",
                                                "sc",  "mc",  "lc",  "sd", "md", "ld", "se", "me", "le"};
    return std::string("game://Scene/UI/MenuSingle.szs/control/timg/st_") + kModels[id % 18] + (id < 18 ? "_kart.tpl" : "_bike.tpl");
}
// A vehicle id's name (the same ids).
const char* VehicleName(uint32_t id) {
    static constexpr const char* kNames[36] = {
        "Standard Kart S", "Standard Kart M", "Standard Kart L", "Booster Seat",    "Classic Dragster", "Offroader",
        "Mini Beast",      "Wild Wing",       "Flame Flyer",     "Cheep Charger",   "Super Blooper",    "Piranha Prowler",
        "Tiny Titan",      "Daytripper",      "Jetsetter",       "Blue Falcon",     "Sprinter",         "Honeycoupe",
        "Standard Bike S", "Standard Bike M", "Standard Bike L", "Bullet Bike",     "Mach Bike",        "Flame Runner",
        "Bit Bike",        "Sugarscoot",      "Wario Bike",      "Quacker",         "Zip Zip",          "Shooting Star",
        "Magikruiser",     "Sneakster",       "Spear",           "Jet Bubble",      "Dolphin Dasher",   "Phantom"};
    return id < 36 ? kNames[id] : "";
}

std::string Hex(const uint8_t* c, double k, const char* alpha) {
    char out[16];
    auto v = [k](uint8_t x) { return std::min(255, static_cast<int>(x * k + 0.5)); };
    std::snprintf(out, sizeof(out), "#%02x%02x%02x%s", v(c[0]), v(c[1]), v(c[2]), alpha);
    return out;
}

namespace who {
std::string Markup(const char* frame, int items, const char* more); // (below: who is on a card or tile)
}
// A player's number and colour on a page: none and the quiet twelfth colour (theirs is then nobody's) for the other linked game's.
std::string NumberText(int number) { return number < 0 ? std::string() : "P" + std::to_string(number + 1); }
std::string ColourClass(int number) { return "p" + std::to_string(number < 0 ? 12 : number + 1); }
const uint8_t* ColourOf(uint32_t seat) { const int n = front_end::SeatNumber(seat); return kColours[n < 0 ? 11 : n]; }
std::string Tag(const char* id, int player, int left, int top) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "<div class=\"tag p%d\" id=\"%s\" style=\"left: %ddp; top: %ddp;\">P%d</div>", player, id, left, top,
                  player);
    return buf;
}

// MKW_FRONT_END_LOOK=slant: the slanted look.
bool Slant() {
    static const bool s_slant = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_LOOK");
        return v != nullptr && std::strcmp(v, "slant") == 0;
    }();
    return s_slant;
}

// The courses (doc 110, option B): a cup a column, the game's course page eight times over: the cup's icon over its
// checker banner, then its 4 course buttons (226 x 90, one every 96) down it; the columns Nitro and Retro by turns.
constexpr const char* kMovies[10] = {"kinoko", "flower", "star",    "special",    "koura",
                                     "banana", "konoha", "thunder", "battle_wii", "battle_retro"};
// The arenas (ids 0x20-0x29, the game's order: the Wii cup's 5, the Retro cup's 5), and their grid: a cup a column.
const char* ArenaName(uint32_t i) {
    static constexpr const char* kNames[10] = {"Block Plaza",          "Delfino Pier",        "Funky Stadium",
                                               "Chain Chomp Wheel",    "Thwomp Desert",       "SNES Battle Course 4",
                                               "GBA Battle Course 3",  "N64 Skyscraper",      "GCN Cookie Land",
                                               "DS Twilight House"};
    return kNames[i % 10];
}
int ArenaX(uint32_t i) { return 152 + static_cast<int>(i / 5) * 600; }
int ArenaY(uint32_t i) { return 236 + static_cast<int>(i % 5) * 132; }
// Arena i's picture in its cup's movie: the cell (its column, then its row), and the strip a tile shows.
std::string ArenaRect(uint32_t i, uint32_t height) {
    const uint32_t r = i % 5, x = r / 3 * front_end_movie::kArenaW, y = r % 3 * front_end_movie::kArenaH;
    return std::to_string(x) + " " + std::to_string(y + (front_end_movie::kArenaH - height) / 2) + " " +
           std::to_string(front_end_movie::kArenaW) + " " + std::to_string(height);
}
constexpr int kTileW = 220, kTileH = 86, kColumnW = kTileW, kColumnStep = 232, kColumnsX = (1920 - (8 * kColumnStep - (kColumnStep - kColumnW))) / 2;
// The cups' own colours (the user's idea, Dec 28), in kCupArt's order: Mushroom red, Flower orange, Star teal, Special purple,
// Shell green, Banana yellow, Leaf brown, Lightning blue.
constexpr uint8_t kCupColours[8][3] = {{214, 44, 40}, {244, 128, 20}, {24, 168, 186}, {142, 80, 216}, {44, 158, 62}, {206, 184, 16}, {140, 100, 68}, {44, 104, 226}};
// MKW_CUP_COLORS: 0 the blue banners and the olive courses as before, 1 the banners alone (and the neutral dim), 2 (the
// default) the resting courses' edges too.
int CupColors() {
    static const int s_level = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_COLORS");
        return v == nullptr ? 2 : std::clamp(std::atoi(v), 0, 2);
    }();
    return s_level;
}
std::string TeamFlag(uint32_t team) { return std::string("game://Scene/UI/MenuMulti.szs/button/timg/fm_team_color_flag_") + (team == 0 ? "red" : "blue") + "_00.tpl"; }
int CupX(int c) { return kColumnsX + static_cast<int>(front_end::CupColumn(static_cast<uint32_t>(c))) * kColumnStep; }
int TileX(int c) { return CupX(c); }
int TileY(int r) { return 191 + r * 100; }

// The game's reconnect window (DrawPadWindow; menu_front_end.part.h PadWait): the wash's checker cells, the bubble with
// the game's words (Common.bmg 9900, its three lines), the controller's box (common_w055: the frame tinted in the
// player's colour, the GameCube controller, the light bar's four lights).
// A name key's words (front_end_pointer.h's keys).
std::string KeyText(int key, bool capital) {
    if (key < front_end::kKeyLetters) {
        const char c = front_end::kKeyChars[key];
        return std::string(1, !capital && c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c);
    }
    return key == front_end::kKeyDelete ? "Del" : key == front_end::kKeyShift ? "Shift" : key == front_end::kKeyBack ? "Back" : key == front_end::kKeySpace ? "Space" : "OK";
}
// PlaceCountLight's: a copy of a number and its word in white, in a box that keeps it inside the row.
std::string CountLight(const std::string& id) {
    return "<div class=\"lclip hide\" id=\"" + id + "\"><div class=\"cnt\" id=\"" + id + "s\"><div id=\"" + id + "n\"></div><div id=\"" + id + "w\"></div></div></div>";
}
std::string CountdownRml() {
    // (wifi_timer.brlyt, 2.368 dp a unit: tens, ones, the dots, tenths, hundredths, thousandths; each with its shadow, the shadows all under the digits.)
    static constexpr float kLeft[6] = {0.0f, 56.8f, 101.8f, 165.8f, 220.2f, 277.0f};
    std::string shadows, digits;
    char buf[160];
    for (int k = 0; k < 6; ++k) {
        const bool dots = k == 2;
        std::snprintf(buf, sizeof(buf), "<div class=\"dg sh\" id=\"cks%d\" style=\"left: %.1fdp; top: 8.3dp;\"></div>", k, kLeft[k] - (dots ? 4.7f : 7.1f));
        shadows += buf;
        std::snprintf(buf, sizeof(buf), "<div class=\"dg\" id=\"ckd%d\" style=\"left: %.1fdp; top: %.1fdp;\"></div>", k,
                      kLeft[k] + (dots ? 4.7f : 0.0f), dots ? -2.4f : 0.0f);
        digits += buf;
    }
    return "<div id=\"clock\" class=\"hide\">" + shadows + digits + "</div>";
}
std::string PadWindowRml() {
    constexpr const char* kArt = "game://Scene/UI/MenuMulti.szs/pad_recognize/timg/";
    std::string r = "<div id=\"padwait\" class=\"hide\"><div id=\"pw-wash\">";
    char buf[200];
    for (int y = 0; y < 12; ++y) {
        for (int x = y % 2 - 12; x < 34; x += 2) { // (past both sides of 16:9: a 32:9 window)
            std::snprintf(buf, sizeof(buf), "<div class=\"pw-ck\" style=\"left: %ddp; top: %ddp;\"></div>", 2000 + x * 90 - 30, 2000 + y * 90);
            r += buf;
        }
    }
    r += "</div><div id=\"pw-box\"><div id=\"pw-bubble\"></div>";
    // w056 check (527 x 287 units at (1, 8)): 36 x 20 cells, every other one the faint grey.
    constexpr double kU = 1080.0 / 456.0, kLeft = 960.0 + (1.0 - 263.5) * kU, kTop = 540.0 - (8.0 + 143.5) * kU;
    constexpr double kCw = 527.0 / 36.0 * kU, kCh = 287.0 / 20.0 * kU;
    for (int y = 0; y < 20; ++y) {
        for (int x = (y + 1) % 2; x < 36; x += 2) {
            std::snprintf(buf, sizeof(buf), "<div class=\"pw-cki\" style=\"left: %.1fdp; top: %.1fdp; width: %.1fdp; height: %.1fdp;\"></div>",
                          kLeft + x * kCw, kTop + y * kCh, kCw, kCh);
            r += buf;
        }
    }
    r += "<div class=\"pw-line\" style=\"top: 200.2dp;\">Communication with the</div>"
         "<div class=\"pw-line\" style=\"top: 281.5dp;\">controller has been interrupted.</div>"
         "<div class=\"pw-line\" style=\"top: 362.8dp;\">Please press the A Button.</div>"
         "<div id=\"pw-icon\"><div id=\"pw-in\"></div><img id=\"pw-waku\" src=\"" + std::string(kArt) + "tt_gccon_waku.tpl\"/>"
         "<img id=\"pw-wflash\" src=\"" + std::string(kArt) + "tt_gccon_waku.tpl#white\"/>"
         "<img id=\"pw-light\" src=\"" + std::string(kArt) + "tt_gccon_light.tpl\"/>"
         "<img id=\"pw-con\" src=\"" + std::string(kArt) + "tt_gccon_body.tpl\"/>"
         "<img id=\"pw-flash\" src=\"" + std::string(kArt) + "tt_gccon_body.tpl#white\"/>"
         "<div id=\"pw-tag\" class=\"tag\">P1</div></div>";
    // (Ours: the way on without them, under the game's window.)
    r += "<div id=\"pw-go\" class=\"hide\"><div id=\"pw-held\"></div><div id=\"pw-say\"></div></div>";
    return r + "</div></div>";
}

namespace players {
std::string Markup(); // (below: the Players screen)
}
using front_end_layout::kTableSquares;
std::string AddressRml(); // below
std::string GlobeRml();
std::string HomesRml();
std::string PageRml() {
    front_end::g_join = {}; // (the page is written as at 16:9; PlaceJoin moves it)
    std::string css = kStyle;
    char buf[1400];
    // Per player: the plate (unlit: a dark tint, the frame the colour dimmed; lit: lighter, the frame the colour),
    // the tag and the arrows (the game's arrow in a light tint of the colour).
    for (int p = 0; p < 13; ++p) {
        const uint8_t* c = kColours[p];
        const uint8_t light[3] = {static_cast<uint8_t>(115 + c[0] * 0.55), static_cast<uint8_t>(115 + c[1] * 0.55),
                                  static_cast<uint8_t>(115 + c[2] * 0.55)};
        std::snprintf(buf, sizeof(buf),
                      ".pl.p%d { border: 2dp %s; decorator: " "repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, "
                      "#00000000 2dp, #00000000 4dp)" ", vertical-gradient(%s %s); }\n"
                      ".pl.lit.p%d { border: 3dp %s; decorator: " "repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, "
                      "#00000000 2dp, #00000000 4dp)" ", vertical-gradient(%s %s); }\n"
                      ".tag.p%d { background-color: %s; }\n.arrow.p%d { image-color: %s; }\n"
                      ".nstrip.p%d { decorator: " "repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, #00000000 2dp, #00000000 4dp)"
                      ", linear-gradient(90deg, %s 0%%, %s 22%%, %s 78%%, %s 100%%); }\n",
                      p + 1, Hex(c, 0.55, "").c_str(), Hex(c, 0.34 * 1.15, "c8").c_str(), Hex(c, 0.34 * 0.85, "c8").c_str(), p + 1,
                      Hex(c, 1, "").c_str(), Hex(c, 0.5 * 1.15, "e1").c_str(), Hex(c, 0.5 * 0.85, "e1").c_str(), p + 1,
                      Hex(c, 1, "").c_str(), p + 1, Hex(light, 1, "").c_str(), p + 1,
                      Hex(c, 0.45, "00").c_str(), Hex(c, 0.45, "d2").c_str(), Hex(c, 0.45, "d2").c_str(), Hex(c, 0.45, "00").c_str());
        css += buf;
        // (.pk, a player's card on Characters, Teams and Screens: it lights up once they lock in, the user, Dec 28; the frame a
        // light tint then, so white and grey show it too. Until then a quieter fill and frame, what is on it as bright.)
        const uint8_t edge[3] = {static_cast<uint8_t>(102 + c[0] * 0.6), static_cast<uint8_t>(102 + c[1] * 0.6), static_cast<uint8_t>(102 + c[2] * 0.6)};
        std::snprintf(buf, sizeof(buf),
                      ".pk.pl.p%d { border: 2dp %s; decorator: repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, #00000000 2dp, #00000000 4dp), vertical-gradient(%s %s); }\n"
                      ".pk.pl.lit.p%d { border: 3dp %s; decorator: repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, #00000000 2dp, #00000000 4dp), vertical-gradient(%s %s); }\n",
                      p + 1, Hex(c, 0.5, "").c_str(), Hex(c, 0.27, "c8").c_str(), Hex(c, 0.2, "c8").c_str(),
                      p + 1, Hex(edge, 1, "").c_str(), Hex(c, 0.68, "f0").c_str(), Hex(c, 0.5, "f0").c_str());
        css += buf;
        { // A won square: their colour, a light one darkened until the lit letters read on it.
            const double light2 = 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2], k = std::min(0.85, 105.0 / std::max(light2, 1.0));
            css += ".csq.win.p" + std::to_string(p + 1) + " { decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat), vertical-gradient(" +
                   Hex(c, k * 1.1, "").c_str() + " " + Hex(c, k * 0.8, "").c_str() + "); }\n";
        }
        std::snprintf(buf, sizeof(buf), ".own.vcard.p%d .ov { border: 3dp %s; }\n", p + 1, Hex(c, 1, "").c_str());
        css += buf;
        const auto full = [&](size_t k) { return std::min(255, static_cast<int>(static_cast<double>(c[k]) * 1.04 + 6.5)); };
        const auto pale = [&](size_t k) { return static_cast<int>(std::lround(full(k) + (255.0 - full(k)) * 0.7)); };
        std::snprintf(buf, sizeof(buf), ".gline.p%d { decorator: image(ab-line fill), linear-gradient(90deg, #%02x%02x%02x 0%%, #%02x%02x%02x 15%%, #%02x%02x%02x 75%%, #%02x%02x%02x 100%%); }\n",
                      p + 1, pale(0), pale(1), pale(2), pale(0), pale(1), pale(2), full(0), full(1), full(2), full(0), full(1), full(2));
        css += buf;
    }
    // Courses, each cup its own colour (MKW_CUP_COLORS): the game's checkered banner over it in place of the blue, and, dimmer
    // than any player's colour, the edge and rails of its courses while nobody is on them, over a neutral dim.
    for (int c = 0; c < 8 && CupColors() > 0; ++c) {
        const uint8_t* k = kCupColours[c];
        std::snprintf(buf, sizeof(buf),
                      ".cban.cup%d { decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl#ink repeat), "
                      "linear-gradient(90deg, %s, %s 22%%, %s 78%%, %s); }\n",
                      c, Hex(k, 0.9, "00").c_str(), Hex(k, 0.9, "f0").c_str(), Hex(k, 1.0, "f0").c_str(), Hex(k, 1.0, "00").c_str());
        css += buf;
        if (CupColors() < 2) continue;
        std::snprintf(buf, sizeof(buf), ".ctile.glass.cup%d { border-color: %s; }\n.ctile.cup%d .rail { background-color: %s; }\n", c, Hex(k, 0.5, "").c_str(), c, Hex(k, 0.42, "").c_str());
        css += buf;
    }
    if (CupColors() > 0) css += "#cgrid .ctile .dim { background-color: #323232a8; }\n#cgrid .ctile.live .dim { display: none; }\n";
    for (int d = 0; d < 11; ++d) { // (the countdown's digits, and its dots)
        char name[8];
        std::snprintf(name, sizeof(name), d < 10 ? "%02d" : "coron", d);
        css += ".dg.d" + std::to_string(d) + " { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_d_number_3d_" + name + ".tpl); }\n";
    }
    // The lobby (mockup 1): the 12 controllers, then the rules rows (the game's Rules page), Races, Screens, Start.
    std::string lobby;
    for (int p = 0; p < 12; ++p) {
        // (the game's 12-box connect screen at 1080 lines: columns 253 dp apart from 118, rows 216 apart from 168)
        constexpr const char* kPr = "game://Scene/UI/MenuMulti.szs/pad_recognize/timg/";
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"jb\" id=\"jb%d\" style=\"left: %ddp; top: %ddp;\"><div class=\"jb-in\" id=\"jbin%d\"></div>"
                      "<img class=\"jb-waku\" id=\"jbw%d\" src=\"%stt_gccon_waku.tpl\"/><img class=\"jb-wflash\" id=\"jbwf%d\" src=\"%stt_gccon_waku.tpl#white\"/>"
                      "<img class=\"jb-light\" id=\"jbl%d\" src=\"%stt_gccon_light.tpl\"/><img class=\"jb-con\" id=\"art%d\" src=\"%stt_gccon_body.tpl\"/>"
                      "<img class=\"jb-flash\" id=\"jbf%d\" src=\"%stt_gccon_body.tpl#white\"/>"
                      "<img class=\"jb-lead hide\" id=\"jbld%d\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_oukan_00.tpl\"/>"
                      "<div class=\"tag\" id=\"jbt%d\">P%d</div></div>\n"
                      "<div class=\"nplate hide\" id=\"np%d\" style=\"left: %ddp; top: %ddp;\"><div id=\"npt%d\" style=\"width: 174dp;\"></div>"
                      "<div class=\"caret hide\" id=\"npc%d\"></div></div>\n",
                      p, static_cast<int>(front_end::JoinBox(p).x), static_cast<int>(front_end::JoinBox(p).y), p, p, kPr, p, kPr, p, kPr, p, kPr, p, kPr, p, p, p + 1, p, static_cast<int>(front_end::JoinBox(p).x) + 20, static_cast<int>(front_end::JoinBox(p).y) + 146, p, p);
        lobby += buf;
    }
    lobby += "<div class=\"stack\" id=\"lstack\">";
    for (uint32_t r = 0; r < kRowCount; ++r) {
        const int y = kRowY + static_cast<int>(r) * kRowPitch;
        std::snprintf(buf, sizeof(buf), "<div class=\"uline\" id=\"ul%u\"></div><div class=\"label\" id=\"lp%u\" style=\"top: %ddp;\"><div id=\"lab%u\">%s</div></div>\n", r, r,
                      y + 2, r, kRowNames[r]);
        lobby += buf;
        for (uint32_t k = 0; k < 4 && kRowOptions[r][k] != nullptr; ++k) {
            std::snprintf(buf, sizeof(buf), "<div class=\"row-opt opt\" id=\"o%u\" style=\"left: %ddp; top: %ddp;\">%s</div>\n", r * 8 + k,
                          kOptX + static_cast<int>(k) * kOptPitch, y, kRowOptions[r][k]);
            lobby += buf;
        }
    }
    {
        // Race Count: the value between two framed arrows (the game's: the arrows' boxes at 647 and 1600, the value
        // 965-1380); OK across the page under the rows.
        const int y = kRowY + static_cast<int>(kRowRaces) * kRowPitch;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"row-opt opt picked t-white\" id=\"races\" style=\"left: 965dp; top: %ddp; width: 415dp;\"></div>\n"
                      "<div class=\"abox\" id=\"rl%u\" style=\"left: 647dp; top: %ddp;\"><div class=\"arrow\"></div></div>\n"
                      "<div class=\"abox\" id=\"rr%u\" style=\"left: 1600dp; top: %ddp;\"><div class=\"arrow right\"></div></div>\n",
                      y, kRowRaces, y + 10, kRowRaces, y + 10);
        lobby += buf;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"rvb t-revise\" id=\"start\" style=\"left: 442dp; top: %ddp; width: 1036dp; height: %ddp;\">OK<div class=\"sd l\"></div><div class=\"sd r\"></div></div>\n"
                      "<div class=\"hide\" id=\"ring\"><div class=\"rg\"><div class=\"t\"></div><div class=\"b\"></div><div class=\"l\"></div><div class=\"r\"></div></div>"
                      "<div class=\"rg\" id=\"ring2\"><div class=\"t\"></div><div class=\"b\"></div><div class=\"l\"></div><div class=\"r\"></div></div></div>\n"
                      "<div class=\"frame hide\" id=\"fr\"></div>\n",
                      kOkY, kOkH);
        lobby += buf;
        // The cup twist, as Race Count.
        const int ty = kRowY + static_cast<int>(kRowTwist) * kRowPitch;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"row-opt opt picked t-white\" id=\"twistv\" style=\"left: 965dp; top: %ddp; width: 415dp;\"></div>\n"
                      "<div class=\"abox\" id=\"rl%u\" style=\"left: 647dp; top: %ddp;\"><div class=\"arrow\"></div></div>\n"
                      "<div class=\"abox\" id=\"rr%u\" style=\"left: 1600dp; top: %ddp;\"><div class=\"arrow right\"></div></div>\n",
                      ty, kRowTwist, ty + 8, kRowTwist, ty + 8);
        lobby += buf;
    }
    lobby += "</div>";
    lobby += "<div class=\"stack\" id=\"jstack\">"
             "<div class=\"t-lit\" id=\"rsum1\"></div><div class=\"t-white\" id=\"rsum2\"></div><div class=\"t-white\" id=\"rsum3\"></div>"
             "<div class=\"rvb t-revise\" id=\"rulesbtn\">Change rules<div class=\"sd l\"></div><div class=\"sd r\"></div></div>"
             "<div class=\"rvb t-revise\" id=\"playersbtn\">Players<div class=\"sd l\"></div><div class=\"sd r\"></div></div>"
             "<div class=\"rvb t-revise hide\" id=\"endbtn\"><span id=\"endw\"></span><div class=\"sd l\"></div><div class=\"sd r\"></div></div>"
             "<div class=\"okb t-ok\" id=\"go\">Go<div class=\"sd l\"></div><div class=\"sd r\"></div></div><div class=\"frame\" id=\"jfr\"></div></div>";
    lobby += players::Markup();
    for (int p = 0; p < 12; ++p) {
        const front_end::PointerRect r = front_end::NamePanel(p);
        std::snprintf(buf, sizeof(buf), "<div class=\"npanel hide\" id=\"nl%d\" style=\"left: %.0fdp; top: %.0fdp;\"></div>", p, r.x, r.y);
        lobby += buf;
    }
    lobby += "<div class=\"hide\" id=\"kb\"><div class=\"kbhead t-lit\" id=\"kbhead\">Type your name</div>";
    for (int k = 0; k < front_end::kKeys; ++k) {
        // (Drawn 2 dp inside its place; the panel's 3 dp frame is outside its children's origin.)
        const front_end::PointerRect r = front_end::KeyRect(k);
        const float w = k == front_end::kKeyShift || k == front_end::kKeyDelete ? 88.0f : r.w - 4, h = r.h - 4; // (whole checks across the wide ones)
        const std::string text = KeyText(k, true);
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"kbkey%s\" id=\"kb%d\" style=\"left: %.1fdp; top: %.1fdp; width: %.1fdp; height: %.1fdp;\">"
                      "<div class=\"kbin\" style=\"width: %.1fdp; height: %.1fdp;\"></div>"
                      "<div class=\"kbt\" id=\"kbt%d\" style=\"width: %.1fdp; line-height: %.1fdp;\">%s</div>"
                      "<div class=\"kbf\" id=\"kbf%d\" style=\"width: %.1fdp; line-height: %.1fdp;\">%s</div></div>\n",
                      k < front_end::kKeyLetters ? "" : " wide", k, r.x - front_end::KeyboardRect().x - 1, r.y - front_end::KeyboardRect().y - 1, w, h, w - 10, h - 10,
                      k, w, h - 4, text.c_str(), k, w, h - 4, text.c_str());
        lobby += buf;
    }
    lobby += "<div class=\"hide\" id=\"kbname\"><div class=\"tag\" id=\"kbtag\"></div><div id=\"kbtyped\"></div><div id=\"kbcaret\"></div></div>";
    lobby += "<div class=\"kbhint t-white\" id=\"kbhint\">A: press   B: delete   Y: Shift   Start: OK</div></div>";
    // Characters & Vehicles (mockup 2): the cards in the middle (5 x 5, pictures only), the players in rows down both
    // sides (odd left, even right): tag, character and name; the vehicle, then the drift, each a step with arrows.
    std::string chars;
    for (int i = 0; i < kCardCount; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"card glass\" id=\"card%d\" style=\"left: %ddp; top: %ddp;\"><div class=\"fill\" id=\"cfl%d\"></div>"
                      "<img id=\"cimg%d\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_%s_64x64.tpl\"/>%s</div>\n",
                      i, 620 + (i % 5) * 138, 146 + (i / 5) * 152, i, i, kCardArt[i].code,
                      i == 24 ? "<div class=\"olab t-white\" id=\"olab24\">Outfit A</div>"
                      : i == 25 ? "<div class=\"olab t-white\" id=\"olab25\">Outfit B</div>" : "");
        chars += buf;
    }
    chars += who::Markup("cf", kCardCount, "ctm");
    std::string cols[2], models[2];
    for (int p = 0; p < 12; ++p) {
        const std::string id = "ct" + std::to_string(p);
        chars += Tag(id.c_str(), p + 1, 0, 0);
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"player pl p%d hide\" id=\"row%d\" style=\"left: %ddp; top: %ddp;\">%s"
                      "<img class=\"face\" id=\"face%d\" src=\"\"/><div class=\"name t-dim\" id=\"who%d\"></div>"
                      "<img class=\"ride\" id=\"ride%d\" src=\"\"/><div class=\"vehicle t-dim\" id=\"veh%d\">Vehicle</div>"
                      "<div class=\"vname t-white hide\" id=\"vn%d\"></div>"
                      "<div class=\"arrow varr p%d\" id=\"vl%d\"></div>"
                      "<div class=\"arrow varr right p%d\" id=\"vr%d\"></div>"
                      "<div class=\"dbox empty\" id=\"db%d\"><div class=\"t-dim\" id=\"dt%d\">Drift</div><div class=\"frame\"></div></div>"
                      "<div class=\"arrow darr p%d\" id=\"dl%d\"></div>"
                      "<div class=\"arrow darr right p%d\" id=\"dr%d\"></div>"
                      "<div class=\"apan pl lit p%d hide\" id=\"al%d\"><div class=\"arrow p%d\"></div></div>"
                      "<div class=\"apan pl lit p%d hide\" id=\"ar%d\"><div class=\"arrow p%d\"></div></div>"
                      "<div class=\"dbtn pl p%d hide\" id=\"dc%d\"></div><div class=\"dbtn pl p%d hide\" id=\"dm%d\"></div></div>\n",
                      p + 1, p, p % 2 == 0 ? 30 : 1890 - 560, 146 + (p / 2) * 125, Tag("", p + 1, 4, 13).c_str(), p, p, p, p, p, p + 1, p,
                      p + 1, p, p, p, p + 1, p, p + 1, p, p + 1, p, p + 1, p + 1, p, p + 1, p + 1, p, p + 1, p);
        std::string row = buf;
        // (The vehicle's name's second line, doc 106.)
        const std::string strip = "<div class=\"vline t-lit hide\" id=\"vb" + std::to_string(p) + "\"></div>";
        row.insert(row.rfind("</div>"), strip);
        cols[p % 2] += row;
        // (After the model: MKW_FRONT_END_CARDS's OK!, drawn over the driver's feet.)
        std::snprintf(buf, sizeof(buf),
                      "<img class=\"model hide\" id=\"mdl%d\" style=\"left: %ddp; top: %ddp;\" src=\"\"/>"
                      "<div class=\"okstamp hide\" id=\"ok%d\">OK!</div><div class=\"tag ptag p%d hide\" id=\"pnum%d\">P%d</div><div class=\"pname t-white hide\" id=\"pwho%d\"></div>\n",
                      p, (p % 2 == 0 ? 30 : 1890 - 560) + 44, 146 + (p / 2) * 125 + 6, p, p + 1, p, p + 1, p);
        models[p % 2] += buf;
    }
    chars += "<div class=\"stack\" id=\"lcol\">" + cols[0] + models[0] + "</div><div class=\"stack\" id=\"rcol\">" + cols[1] + models[1] +
             "</div><div class=\"stack\" id=\"gars\"></div>"; // (filled when 2 to 4 play: DrawGarage)
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf), "<div class=\"chip pl p%d hide\" id=\"oc%d\">%s<img id=\"ocf%d\" src=\"\"/></div>\n", p + 1, p,
                      Tag("", p + 1, 0, 0).c_str(), p);
        chars += buf;
    }
    // Courses (doc 110): the 8 cups as columns (the cup's icon and banner, its 4 courses as buttons down it, each its
    // band of the cup's movie, the name on it), a cursor tag for each player; the preview and the vote list under them.
    std::string courses = "<div class=\"stack\" id=\"cstack\"><div id=\"agrid\">";
    for (uint32_t c = 0; c < 2; ++c) {
        std::snprintf(buf, sizeof(buf), "<img class=\"acup\" id=\"acup%u\" style=\"left: %ddp;\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/%s.tpl\"/>\n",
                      c, ArenaX(c * 5) + 250, c == 0 ? "tt_wii_icon_128" : "tt_classic_icon_sphere_128");
        courses += buf;
    }
    for (uint32_t i = 0; i < 10; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"ctile atile glass\" id=\"arena%u\" style=\"left: %ddp; top: %ddp;\">"
                      "<img class=\"mv\" src=\"movie://%s\" rect=\"%s\"/><div class=\"dim\"></div>"
                      "<div class=\"cname t-white\" id=\"an%u\">%s</div></div>\n",
                      i, ArenaX(i), ArenaY(i), kMovies[8 + i / 5], ArenaRect(i, 70).c_str(), i, ArenaName(i));
        courses += buf;
    }
    courses += "</div><div id=\"cgrid\">";
    for (int c = 0; c < 8; ++c) {
        std::snprintf(buf, sizeof(buf), "<div class=\"cban t-lit cup%d\" id=\"cban%d\" style=\"left: %ddp;\">%s Cup</div>\n", c, c, CupX(c), kCupArt[c].name);
        courses += buf;
        std::snprintf(buf, sizeof(buf),
                      "<img class=\"cup\" id=\"cup%d\" style=\"left: %ddp; top: %ddp;\" "
                      "src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_%s_00.tpl\"/>\n",
                      c, CupX(c) + (kColumnW - 46) / 2, 99, kCupArt[c].code);
        courses += buf;
        for (int r = 0; r < 4; ++r) {
            const int i = c * 4 + r;
            std::snprintf(buf, sizeof(buf),
                          "<div class=\"ctile glass\" id=\"course%d\" style=\"left: %ddp; top: %ddp;\">"
                          "<img class=\"mv\" src=\"movie://%s\" rect=\"0 %u 400 %u\"/><div class=\"dim\"></div>"
                          "<div class=\"rail\"></div><div class=\"rail b\"></div>"
                          "<div class=\"cname t-white\" id=\"cn%d\">%s</div></div>\n",
                          i, TileX(c), TileY(r), kMovies[c], r * front_end_movie::kBandHeight, front_end_movie::kBandHeight, i,
                          CourseName(front_end::CupCourse(static_cast<uint32_t>(c), static_cast<uint32_t>(r))));
            courses += buf;
        }
    }
    courses += "</div>";
    // Who is on a tile: the character cards' look (doc 109 A, the shared who:: helper): a frame split in everyone's
    // colours, a numbered tab each on its top edge (white-edged once voted), "+N" past 4.
    courses += who::Markup("tf", 32, "tm");
    for (int p = 0; p < 12; ++p) {
        const std::string id = "cur" + std::to_string(p);
        courses += Tag(id.c_str(), p + 1, 0, 0);
    }
    // (32:9: each player's own panel in place of the vote list.)
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"own hide\" id=\"own%d\"><img class=\"ov\" id=\"ownv%d\" src=\"\"/><div class=\"tag p%d\" id=\"ownt%d\">P%d</div><img class=\"of\" id=\"ownf%d\" src=\"\"/>"
                      "<div class=\"ok hide\" id=\"ownk%d\">OK!</div><div class=\"on t-white\" id=\"ownn%d\"></div><div class=\"owho t-lit hide\" id=\"ownw%d\"></div></div>\n",
                      p, p, p + 1, p, p + 1, p, p, p, p);
        courses += buf;
    }
    courses += "</div><div class=\"stack\" id=\"pstack\"><div id=\"prev\"><img id=\"pvimg\" src=\"movie://kinoko\" rect=\"0 0 400 144\"/></div>"
               "<div class=\"t-lit\" id=\"pvname\"></div><div id=\"pfacts\"></div>";
    for (int k = 0; k < 12; ++k) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"vplate hide\" id=\"vote%d\"><div class=\"hg\" id=\"vote-g%d\"></div><div class=\"hi\" id=\"vote-i%d\"></div><div class=\"hw\" id=\"vote-w%d\"></div>"
                      "<img class=\"hsh\" id=\"vote-sh%d\" src=\"\"/><img id=\"vote-face%d\" src=\"\"/><div id=\"vote-tag%d\" class=\"tag\"></div><div id=\"vote-who%d\"></div><div id=\"vote-name%d\"></div></div>\n",
                      k, k, k, k, k, k, k, k, k);
        courses += buf;
    }
    courses += "</div>";
    // Teams / Screens: the two panels and a box per player (placed each frame), Random Teams and OK.
    std::string panels;
    for (int k = 0; k < 2; ++k) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"pnl\" id=\"pn%d\" style=\"left: %ddp;\"></div>"
                      "<div class=\"phead\" id=\"ph%d\" style=\"left: %ddp;\"><div class=\"pht t-white\" id=\"pht%d\"></div>"
                      "<div class=\"pcn t-white\" id=\"pcn%d\"></div></div>"
                      "<img class=\"pflag\" id=\"pfl%d\" style=\"left: %ddp;\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/fm_team_color_flag_%s_00.tpl\"/>\n",
                      k, k == 0 ? 70 : 1000, k, (k == 0 ? 70 : 1000) + 195, k, k, k, (k == 0 ? 70 : 1000) + 96, k == 0 ? "red" : "blue");
        panels += buf;
    }
    for (int e = 0; e < 12; ++e) panels += "<div class=\"pcpu glass t-dim hide\" id=\"pe" + std::to_string(e) + "\"><img src=\"" + TeamFlag(e < 6 ? 0u : 1u) + "\"/><div>CPU</div></div>"; // (2 to 4 players)
    for (int c = 0; c < 24; ++c) panels += "<div class=\"pcell hide\" id=\"pc" + std::to_string(c) + "\"></div>"; // (Screens: a TV's cells)
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"pbox pl p%d hide\" id=\"pb%d\"><img class=\"ptf\" id=\"pbt%d\" src=\"\"/><img class=\"pf\" id=\"pbf%d\" src=\"\"/>"
                      "<img class=\"pa\" src=\"game://Scene/UI/Race.szs/game_image/timg/tt_remokon_new_a.tpl\"/>"
                      "<div class=\"tag p%d\">P%d</div><div class=\"pbname t-white\" id=\"pbn%d\"></div></div>\n", // (no place of its own: .pbox .tag's, by the box's size)
                      p + 1, p, p, p, p + 1, p + 1, p);
        panels += buf;
    }
    panels += "<img class=\"plr\" id=\"pL\" src=\"game://Scene/UI/Race.szs/game_image/timg/fm_cla_con_new_l.tpl\"/>"
              "<img class=\"plr\" id=\"pR\" src=\"game://Scene/UI/Race.szs/game_image/timg/fm_cla_con_new_r.tpl\"/>";
    panels += "<div class=\"rvb t-revise\" id=\"prand\"><span id=\"prandt\">Random Teams</span><div class=\"sd l\"></div><div class=\"sd r\"></div></div>"
              "<div class=\"okb t-ok off\" id=\"pok\">OK<div class=\"sd l\"></div><div class=\"sd r\"></div></div>";
    // The cup's pages (doc 115).
    std::string twist;
    for (int k = 0; k < 5; ++k) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"tcard opt\" id=\"tcard%d\"><img src=\"game://Scene/UI/Race.szs/game_image/timg/%s.tpl\"/><div class=\"tn\">%s</div></div>\n", k,
                      kTwists[k].item, kTwists[k].name);
        twist += buf;
    }
    constexpr const char* kCoin = "game://Scene/UI/MenuMulti.szs/button/timg/st_battle_icon_coin.tpl";
    twist += "<div class=\"opt\" id=\"tplate\"><div class=\"t-lit\" id=\"tname\"></div><div class=\"t-white\" id=\"trule\"></div>"
             "<img id=\"tcoin\" src=\"" + std::string(kCoin) + "\"/><div class=\"t-white\" id=\"tpays\">1 coin = 1 point in the cup.  Up to 5 a race.</div></div>";
    for (int k = 0; k < 12; ++k) { // (sudden death: a card a player)
        std::snprintf(buf, sizeof(buf), "<div class=\"sdc hide\" id=\"sdC%d\"><div class=\"sdb\" id=\"sdB%d\"><img id=\"sdF%d\" src=\"\"/></div><div class=\"tag\" id=\"sdT%d\"></div><div id=\"sdN%d\"></div></div>\n", k, k, k, k, k);
        twist += buf;
    }
    twist += "<div class=\"opt t-lit hide\" id=\"slevel\"></div>";
    std::string table;
    for (int k = 0; k < front_end_layout::kCupRowsMost; ++k) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"crow hide\" id=\"cuR%d\"><div class=\"cr\" id=\"cuP%d\"></div><img id=\"cuF%d\" src=\"\"/><div class=\"tag\" id=\"cuT%d\"></div>"
                      "<div class=\"cl\" id=\"cuN%d\"></div><div class=\"cr\" id=\"cuA%d\"></div><img id=\"cuI%d\" src=\"%s\"/><div class=\"cr\" id=\"cuC%d\"></div>"
                      "<div class=\"cr\" id=\"cuO%d\"></div><div class=\"cl\" id=\"cuU%d\">pts</div><div class=\"cr\" id=\"cuG%d\"></div>"
                      "<div class=\"cr\" id=\"cuX%d\"></div><div class=\"cr\" id=\"cuY%d\"></div><div class=\"cl\" id=\"cuZ%d\">VR</div>",
                      k, k, k, k, k, k, k, kCoin, k, k, k, k, k, k, k);
        table += buf;
        for (int r = 0; r < kTableSquares; ++r) table += "<div class=\"csq hide\" id=\"cuz" + std::to_string(k * kTableSquares + r) + "\"></div>";
        table += CountLight("cuL_" + std::to_string(k));
        table += "</div>\n";
    }
    for (int k = 0; k < 4; ++k) { // (2 to 4 players: a card each in place of the rows)
        const std::string n = std::to_string(k);
        table += "<div class=\"ccard hide\" id=\"cdR" + n + "\"><img id=\"cdF" + n + "\" src=\"\"/><div id=\"cdP" + n + "\"></div><div class=\"tag\" id=\"cdT" + n + "\"></div><div id=\"cdN" + n + "\"></div>";
        for (int r = 0; r < front_end_layout::kCupCardRaces; ++r) {
            const std::string m = std::to_string(k * front_end_layout::kCupCardRaces + r);
            table += "<div class=\"cell\" id=\"cdr" + m + "\"></div><div id=\"cdc" + m + "\"></div><div id=\"cdq" + m + "\"></div><div id=\"cdg" + m + "\"></div><img id=\"cdi" + m + "\" src=\"" + kCoin +
                     "\"/><div id=\"cdo" + m + "\"></div>";
        }
        for (int r = 0; r < front_end_layout::kCardSquares; ++r) table += "<div class=\"csq hide\" id=\"cdz" + std::to_string(k * front_end_layout::kCardSquares + r) + "\"></div>";
        table += "<div id=\"cdO" + n + "\"></div><div id=\"cdU" + n + "\"></div><div id=\"cdG" + n + "\"></div><div id=\"cdV" + n + "\"></div><div id=\"cdW" + n + "\"></div>" + CountLight("cdL" + n) + "</div>\n";
    }
    table += "<div class=\"hide\" id=\"cuLine\"></div><div class=\"opt cside2\" id=\"cuS\"><div class=\"cm t-lit\" id=\"cuH\" style=\"top: 14dp; font-size: 64.2dp; line-height: 60dp;\"></div>"
             "<div class=\"hr\" id=\"cuL0\"></div><div class=\"hr\" id=\"cuL1\"></div>"
             "<div class=\"cm t-lit hide\" id=\"cuWN\" style=\"top: 248dp; font-size: 83.1dp; line-height: 80dp;\"></div>"
             "<div class=\"cm t-white hide\" id=\"cuWC\" style=\"top: 328dp; font-size: 50dp; line-height: 56dp;\"></div>"
             "<div class=\"cm t-dim hide\" id=\"cuWD\" style=\"top: 384dp; font-size: 40dp; line-height: 44dp;\"></div>";
    for (int k = 0; k < 12; ++k) table += "<img class=\"hide\" id=\"cuW" + std::to_string(k) + "\" src=\"\"/>"; // (the night's winner, or everyone level)
    for (int k = 0; k < 7; ++k) { // (tonight's lines: the last three cups, the most cups won, the most coins)
        std::snprintf(buf, sizeof(buf), "<div class=\"ck t-dim\" id=\"cuK%d\"></div><img id=\"cuE%d\" src=\"\"/><div class=\"cv t-white\" id=\"cuV%d\"></div>", k, k, k);
        table += buf;
    }
    table += "</div><div class=\"cbtn opt\" id=\"cubtn0\"></div><div class=\"cbtn opt\" id=\"cubtn1\">End the night</div>";
    std::string bandFade; // (#bandbg's left part: RmlUi has no gradient both ways at once)
    for (int i = 0; i < 18; ++i) { // (12 dp each: whole pixels at 720, 1080, 1440 and 2160 lines, so no seams)
        const int alpha = 150 * (2 * i + 1) / 36;
        std::snprintf(buf, sizeof(buf), "<div style=\"left: %ddp; width: 12dp; decorator: vertical-gradient(#a0a0ff%02x #ffffff%02x);\"></div>", i * 12, alpha, alpha);
        bandFade += buf;
    }
    return "<rml><head><style>" + css +
           "</style></head><body><div id=\"page\" class=\"on-lobby" + std::string(Slant() ? " slant" : "") + "\"><div id=\"space\" class=\"hide\"><img id=\"spbg\" src=\"\"/><img id=\"spearth\" src=\"globe://earth\"/></div><div id=\"title\"></div>"
           "<div id=\"lobby\">" + lobby + "</div><div id=\"chars\">" + chars + "</div><div id=\"courses\">" + courses +
           "</div><div id=\"panels\">" + panels + "</div><div id=\"twist\">" + twist + "</div><div id=\"ctable\">" + table + "</div><div id=\"address\">" + AddressRml() + "</div><div id=\"globe\">" + GlobeRml() + "</div><div id=\"homes\">" + HomesRml() + "</div><div id=\"bandbg\" class=\"hide\">" + bandFade + "<div class=\"r\"></div><div class=\"e\"></div></div><div id=\"band\"></div>"
           // The game's Back button (its menus' bottom left): the arrow, the red B (the button pictures' font) and Back,
           // in the title's grey, on the white plate. A click is a B press (menu_front_end.part.h).
           "<div id=\"back-shadow\"></div><div id=\"back\"><div class=\"inner\"></div><div class=\"arrow-glyph\">&#x2190;</div>"
           "<div class=\"b\"></div><div class=\"word\">Back</div></div><pointers id=\"pointers\"></pointers>"
           "<div class=\"hide\" id=\"askbg\"></div><div class=\"opt hide\" id=\"askp\"><div class=\"cm t-lit\" id=\"ask0\" style=\"top: 24dp; font-size: 75.6dp; line-height: 76dp;\"></div>"
           "<div class=\"cm t-white\" id=\"ask1\" style=\"top: 108dp; font-size: 56.7dp; line-height: 64dp;\"></div><div class=\"cbtn opt\" id=\"askb0\"></div>"
           "<div class=\"cbtn opt\" id=\"askb1\"></div><div class=\"cbtn opt\" id=\"askb2\"></div></div>" + CountdownRml() + PadWindowRml() + "</div></body></rml>";
}

Rml::ElementDocument* g_doc = nullptr;

// Every id on the page once (RmlUi's GetElementById finds the first of two: a clash moves the wrong element, as the
// vote rows' vr<n> once moved the vehicle arrows). Logged once; the FE checks expect "no duplicates".
void CheckIds(const std::string& rml) {
    std::unordered_set<std::string> seen;
    size_t count = 0, duplicates = 0;
    for (size_t i = rml.find(" id=\""); i != std::string::npos; i = rml.find(" id=\"", i + 5)) {
        const size_t end = rml.find('"', i + 5);
        if (end == std::string::npos || end == i + 5) continue; // (a tag's empty id: no element to find)
        ++count;
        if (!seen.insert(rml.substr(i + 5, end - i - 5)).second) {
            ++duplicates;
            RT_LOGF("front-end", "front end: page: duplicate id %s%c", rml.substr(i + 5, end - i - 5).c_str(), 10);
        }
    }
    RT_LOGF("front-end", "front end: page: %zu ids, %s%c", count, duplicates == 0 ? "no duplicates" : "DUPLICATES", 10);
}
// Two TVs with the second display's window up: TV 2's page, in aurora's second context (no input). The page's
// drawing runs once a document, g_doc set to it, g_tv its TV.
Rml::ElementDocument* g_doc2 = nullptr;
// The page's elements by id, found once a document (RmlUi's GetElementById walks the whole tree each time, some 700
// elements, and the characters page asks a few hundred times a frame). Its elements stay while it is open (the
// lights' copies come and go, without ids); emptied when a document is loaded or closed.
std::unordered_map<const Rml::ElementDocument*, std::unordered_map<std::string, Rml::Element*>> g_ids;
Rml::Element* Find(const std::string& id) {
    if (g_doc == nullptr) return nullptr;
    auto& ids = g_ids[g_doc];
    if (const auto it = ids.find(id); it != ids.end()) return it->second;
    Rml::Element* const e = g_doc->GetElementById(id);
    ids.emplace(id, e);
    return e;
}
uint32_t g_tv = 0;
bool g_perTv = false;
// The window's shape on the TV being drawn (doc 113, front_end_layout.h): the pages place themselves by it.
front_end_layout::Shape g_shape;

// The mouse's clicks: the clicked element (or the nearest one above it with an id we know) to front_end::Clicked.
bool IdNumber(const Rml::String& id, const char* prefix, uint32_t& out) {
    const size_t n = std::strlen(prefix);
    if (id.size() <= n || id.compare(0, n, prefix) != 0 || id[n] < '0' || id[n] > '9') {
        return false;
    }
    char* end = nullptr;
    out = static_cast<uint32_t>(std::strtoul(id.c_str() + n, &end, 10));
    return end != nullptr && *end == 0;
}
int g_clockX = 783; // the countdown's left on Characters & Vehicles: under the cards, which three players move right
bool g_clockLow = false; // Characters with the other TV's few under the cards: the countdown goes under the band
bool g_voteCards = false; // Courses with a card a player (2 to 4): the countdown goes under the band
std::array<uint32_t, front_end_layout::kGaragePlayers> g_garagePort{}; // whose panel each garage is in
class ClickListener final : public Rml::EventListener {
public:
    void ProcessEvent(Rml::Event& event) override {
        for (Rml::Element* e = event.GetTargetElement(); e != nullptr; e = e->GetParentNode()) {
            const Rml::String& id = e->GetId();
            uint32_t n = 0;
            if (id == "start" || id == "go") return front_end::Clicked(front_end::kClickStart, 0);
            if (id == "rulesbtn") return front_end::Clicked(front_end::kClickRules, 0);
            if (id == "playersbtn") return front_end::Clicked(front_end::kClickPlayers, 0);
            if (id == "endbtn") return front_end::Clicked(front_end::kClickEnd, 0);
            if (IdNumber(id, "askb", n)) return front_end::Clicked(front_end::kClickAsk, n);
            if (IdNumber(id, "yc", n)) return front_end::Clicked(front_end::kClickPlayerCard, n);
            if (IdNumber(id, "pal", n)) return front_end::Clicked(front_end::kClickPlayerFlip, n);
            if (IdNumber(id, "yb", n)) return front_end::Clicked(front_end::kClickPlayerButton, n);
            if (id == "prand" || id == "prandt") return front_end::Clicked(front_end::kClickRandomTeams, 0);
            if (id == "back") return front_end::Clicked(front_end::kClickBack, 0);
            if (IdNumber(id, "nk", n)) return front_end::Clicked(front_end::kClickAddress, n);
            if (IdNumber(id, "cubtn", n)) return front_end::Clicked(front_end::kClickCupOver, n);
            if (IdNumber(id, "o", n)) return front_end::Clicked(front_end::kClickOption, n);
            if (IdNumber(id, "rl", n)) return front_end::Clicked(front_end::kClickRuleLeft, n);
            if (IdNumber(id, "rr", n)) return front_end::Clicked(front_end::kClickRuleRight, n);
            if (IdNumber(id, "vl", n) || IdNumber(id, "al", n)) return front_end::Clicked(front_end::kClickVehicleLeft, n);
            if (IdNumber(id, "vr", n) || IdNumber(id, "ar", n)) return front_end::Clicked(front_end::kClickVehicleRight, n);
            // (A drift button: the focused one picks, the other one becomes the focused one.)
            if (IdNumber(id, "dc", n) || IdNumber(id, "dm", n)) {
                const bool modern = front_end::DriftOf(n) == 0;
                return front_end::Clicked(modern == (id[1] == 'm') ? front_end::kClickDrift : front_end::kClickDriftLeft, n);
            }
            if (IdNumber(id, "ride", n) || IdNumber(id, "face", n)) return front_end::Clicked(front_end::kClickVehicle, n);
            if (IdNumber(id, "dl", n)) return front_end::Clicked(front_end::kClickDriftLeft, n);
            if (IdNumber(id, "dr", n)) return front_end::Clicked(front_end::kClickDriftRight, n);
            if (IdNumber(id, "db", n)) return front_end::Clicked(front_end::kClickDrift, n);
            if (IdNumber(id, "row", n)) return front_end::Clicked(front_end::kClickBox, n);
            if (IdNumber(id, "card", n)) return front_end::Clicked(front_end::kClickCard, n);
            if (IdNumber(id, "gv", n)) return front_end::Clicked(front_end::kClickVehicleSlot, g_garagePort[n / 12 % 4] * 16 + n % 12);
            if (IdNumber(id, "cup", n)) return front_end::Clicked(front_end::kClickCup, n);
            if (IdNumber(id, "course", n)) return front_end::Clicked(front_end::kClickCourse, n);
            if (IdNumber(id, "acup", n)) return front_end::Clicked(front_end::kClickCup, n);
            if (IdNumber(id, "arena", n)) return front_end::Clicked(front_end::kClickCourse, n);
        }
    }
};
ClickListener g_clicks;

// The mouse to RmlUi (aurora feeds it nothing): its place in the context's pixels, and the left button.
void FeedMouse(Rml::Context* context) {
    SDL_Window* window = aurora_get_window();
    int ww = 0, wh = 0;
    if (window == nullptr || !SDL_GetWindowSize(window, &ww, &wh) || ww <= 0 || wh <= 0) {
        return;
    }
    float mx = 0, my = 0;
    const SDL_MouseButtonFlags buttons = SDL_GetMouseState(&mx, &my);
    const Rml::Vector2i dims = context->GetDimensions();
    const int x = static_cast<int>(mx * static_cast<float>(dims.x) / static_cast<float>(ww));
    const int y = static_cast<int>(my * static_cast<float>(dims.y) / static_cast<float>(wh));
    static int s_x = -1, s_y = -1;
    static bool s_down = false;
    if (x != s_x || y != s_y) {
        s_x = x;
        s_y = y;
        context->ProcessMouseMove(x, y, 0);
    }
    const bool down = (buttons & SDL_BUTTON_LMASK) != 0;
    if (down != s_down) {
        s_down = down;
        if (down) {
            context->ProcessMouseButtonDown(0, 0);
        } else {
            context->ProcessMouseButtonUp(0, 0);
        }
    }
}

// Changes only when the value differs (RmlUi lays out again on any change).
bool TextFrozen(const std::string& id); // below: the title and band keep the old page's words while it goes out
std::string g_linkSays; // two linked games: the band's line, whatever the page has for it
void SetText(const std::string& id, const std::string& page) {
    const std::string& text = id == "band" && !g_linkSays.empty() ? g_linkSays : page;
    if (TextFrozen(id)) return;
    if (Rml::Element* e = Find(id); e != nullptr && e->GetInnerRML() != text) {
        e->SetInnerRML(text);
    }
}
void SetClass(const std::string& id, const char* cls, bool on) {
    if (Rml::Element* e = Find(id); e != nullptr && e->IsClassSet(cls) != on) {
        e->SetClass(cls, on);
    }
}
void SetClasses(const std::string& id, const std::string& classes) {
    if (Rml::Element* e = Find(id); e != nullptr && e->GetClassNames() != classes) {
        e->SetClassNames(classes);
    }
}
void SetSrc(const std::string& id, const std::string& src) {
    if (Rml::Element* e = Find(id); e != nullptr && e->GetAttribute<Rml::String>("src", "") != src) {
        e->SetAttribute("src", src);
    }
}
void SetBox(const std::string& id, int left, int top, int width = -1, int height = -1) {
    Rml::Element* e = Find(id);
    if (e == nullptr) {
        return;
    }
    char want[64];
    std::snprintf(want, sizeof(want), "%d %d %d %d", left, top, width, height);
    if (e->GetAttribute<Rml::String>("data-box", "") == want) {
        return;
    }
    e->SetAttribute("data-box", Rml::String(want));
    e->SetProperty("left", std::to_string(left) + "dp");
    e->SetProperty("top", std::to_string(top) + "dp");
    if (width >= 0) {
        e->SetProperty("width", std::to_string(width) + "dp");
        e->SetProperty("height", std::to_string(height) + "dp");
    }
}
int BoxWidth(const std::string& id) { // (as SetBox last set it)
    int box[4] = {0, 0, 0, 0};
    if (Rml::Element* e = Find(id)) std::sscanf(e->GetAttribute<Rml::String>("data-box", "").c_str(), "%d %d %d %d", &box[0], &box[1], &box[2], &box[3]);
    return box[2];
}
std::string N(uint32_t i) { return std::to_string(i); }
// A player's picture: their card's icon, or on the Mii card the Mii's own face once drawn (the EFB copy RFL made of it,
// as the models' pictures: register_copy_texture).
// The page logs each player's picture when it changes (doc 104 section 10: a built model never shown must fail a
// check): 1 the model, 2 the face (or card icon), 3 the face on the vehicle's picture.
void LogPicture(uint32_t p, int what) {
    static std::array<int, 12> s_last{};
    if (p >= s_last.size() || s_last[p] == what) return;
    s_last[p] = what;
    static constexpr const char* kWhat[4] = {"", "its model", "its face", "its face on the vehicle picture"};
    RT_LOGF("front-end", "front end: player %u shows %s%s%c", p + 1, kWhat[what], front_end::OnMii(p) ? " (Mii)" : "", 10);
}

// A Mii face's picture source (its EFB copy's destination, registered once).
std::string MiiFaceSource(uint32_t face, uint32_t w, uint32_t h) {
    char source[40];
    std::snprintf(source, sizeof(source), "efb://miiface-%08x", face);
    static std::unordered_set<uint32_t> s_registered;
    if (s_registered.insert(face).second) aurora::rmlui::register_copy_texture(source, GuestToHostPtr(face, 0), w, h);
    return source;
}
std::string FaceSrc(uint32_t p) {
    uint32_t w = 0, h = 0;
    if (const uint32_t face = front_end::OnMii(p) ? front_end::MiiFaceBuffer(p, &w, &h) : 0u; face != 0) {
        return MiiFaceSource(face, w, h);
    }
    return std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[front_end::CardOf(p) % kCardCount].code + "_64x64.tpl";
}
// The player's 3D model as the game draws it (its texture's EFB copy), registered once; "" while there is none.
std::string ModelSrc(uint32_t p) {
    uint32_t width = 0, height = 0;
    const uint32_t model = p < 12 && front_end::ModelShown(p) ? front_end::ModelBuffer(p, &width, &height) : 0u;
    if (model == 0) return "";
    char source[40];
    std::snprintf(source, sizeof(source), "efb://model%u-%08x", p, model);
    static std::array<uint32_t, 12> s_registered{};
    if (s_registered[p] != model) {
        s_registered[p] = model;
        aurora::rmlui::register_copy_texture(source, GuestToHostPtr(model, 0), width, height);
    }
    return source;
}
// The model for a page that only shows it (Sudden death, the night's winner): "" till it is posed, on their kart or standing.
std::string PosedModel(uint32_t p) {
    return front_end::PoseFits(p, !front_end::Standing(p)) ? ModelSrc(p) : std::string();
}
// A player's name line: the character's, or the Mii's.
std::string WhoText(uint32_t p) {
    if (!front_end::OnMii(p)) return kCardArt[front_end::CardOf(p) % kCardCount].name;
    std::string name;
    for (const char c : front_end::MiiNameOf(p)) { // (a Mii's name as RML text: its own < > & escaped)
        name += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : std::string(1, c);
    }
    return name.empty() ? std::string("Mii") : name; // (choosing: the arrows round the figure say so: doc 106)
}


// The pad picture on Join and Screens: the GameCube pad for everyone, whatever they hold (the user, Dec 27): it is what the
// game takes them all for. (A Wii Remote joins on the game's own connect page, with its own pictures, not here.)
// What a pad's own button for the GameCube's `button` is called: its printed letter or shape, from the player's mapping. A
// keyboard, or a button without a name: the GameCube's.
std::string ButtonName(uint32_t port, PADButton button, const char* gameCube) {
    const s32 index = PADGetIndexForPort(port);
    SDL_Gamepad* pad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
    u32 count = 0;
    const PADButtonMapping* mappings = pad != nullptr && !PAD_HLE_IsGameCubePad(pad) ? PADGetButtonMappings(port, &count) : nullptr;
    for (u32 i = 0; mappings != nullptr && i < count; ++i) {
        if (mappings[i].padButton != button || mappings[i].nativeButton >= SDL_GAMEPAD_BUTTON_COUNT) continue;
        switch (aurora_GetGamepadButtonLabel(pad, static_cast<SDL_GamepadButton>(mappings[i].nativeButton))) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "Cross";
        case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "Circle";
        case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "Square";
        case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "Triangle";
        default: return gameCube;
        }
    }
    return gameCube;
}
// The same for several players: every name there is, "Y / Triangle".
std::string ButtonNames(uint32_t ports, PADButton button, const char* gameCube) {
    std::vector<std::string> names;
    for (uint32_t p = 0; p < 12; ++p) {
        if ((ports >> p & 1u) == 0) continue;
        std::string name = ButtonName(p, button, gameCube);
        if (std::find(names.begin(), names.end(), name) == names.end()) names.push_back(std::move(name));
    }
    std::string all;
    for (const std::string& name : names) all += (all.empty() ? "" : " / ") + name;
    return all.empty() ? gameCube : all;
}
constexpr const char* kPadArt = "game://Scene/UI/MenuMulti.szs/pad_recognize/timg/tt_gccon_body.tpl";

// Every shown button, card and tile takes the mouse at its middle: nothing lies over it, wherever this window's shape
// has it. Logged once a page.
void CheckTextFits(const char* page); // below
void CheckClicks(const char* page) {
    const bool asking = front_end::AskNow().open; // (a question lies over the page: its own buttons then)
    int buttons = 0, covered = 0;
    std::vector<Rml::Element*> stack{g_doc};
    while (!stack.empty()) {
        Rml::Element* e = stack.back();
        stack.pop_back();
        for (int i = 0; i < e->GetNumChildren(); ++i) stack.push_back(e->GetChild(i));
        const Rml::String& id = e->GetId();
        uint32_t n = 0;
        bool button = id == "start" || id == "go" || id == "rulesbtn" || id == "playersbtn" || id == "endbtn" || id == "back";
        for (const char* prefix : {"o", "rl", "rr", "vl", "vr", "al", "ar", "dc", "dm", "gv", "row", "card", "course", "arena", "cubtn", "yc", "pal", "yb", "nk"}) {
            button = button || IdNumber(id, prefix, n);
        }
        if (asking) button = IdNumber(id, "askb", n);
        if (!button || !e->IsVisible(true)) continue;
        const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
        if (size.x < 1.0f || size.y < 1.0f) continue;
        ++buttons;
        Rml::Element* hit = e->GetContext()->GetElementAtPoint(e->GetAbsoluteOffset(Rml::BoxArea::Border) + size * 0.5f);
        const Rml::String hitId = hit != nullptr ? hit->GetId() : Rml::String("nothing");
        while (hit != nullptr && hit != e) hit = hit->GetParentNode();
        if (hit == nullptr) {
            ++covered;
            RT_LOGF("front-end", "front end: page: %s: a click on %s lands on \"%s\"%c", page, id.c_str(), hitId.c_str(), 10);
        }
    }
    RT_LOGF("front-end", "front end: page: %s: %d buttons, %s%c", page, buttons, covered == 0 ? "every click lands" : "CLICKS MISS", 10);
}

// MKW_TEST_FRONT_END_RESIZE=1440x1080,3840x1080,...: the window takes each size in turn, 60 frames each, on every page
// after Join; the text and click checks run 40 frames into each.
void TestResize(uint32_t screen, const char* page) {
    static const std::vector<std::pair<int, int>> s_sizes = [] {
        std::vector<std::pair<int, int>> sizes;
        const char* at = EnvSwitches::Get("MKW_TEST_FRONT_END_RESIZE");
        for (int w = 0, h = 0, used = 0; at != nullptr && std::sscanf(at, "%dx%d%n", &w, &h, &used) == 2; at += used + (at[used] == ',')) sizes.emplace_back(w, h);
        return sizes;
    }();
    if (s_sizes.empty()) return;
    static uint32_t s_frame = 0, s_screen = ~0u;
    if (screen != s_screen) s_frame = 0;
    s_screen = screen;
    const uint32_t step = s_frame / 60, in = s_frame % 60;
    ++s_frame;
    if (screen == 0 || step >= s_sizes.size()) return;
    if (in == 0) {
        RT_LOGF("front-end", "front end: page: %s: window to %d x %d%c", page, s_sizes[step].first, s_sizes[step].second, 10);
        SDL_SetWindowSize(aurora_get_window(), s_sizes[step].first, s_sizes[step].second);
    } else if (in == 40) {
        CheckTextFits(page);
        CheckClicks(page);
    }
}

// Every shown text inside its box (the rule: a text fits its plate by its own size, never by nudging): the band its
// letters take (the line's middle, +-0.36 of the font's size; the width it measures) must lie inside the padding box
// of the element that holds it and of that element's parent. Logged once a page (and TV), after its layout settles;
// the FE checks expect "text inside its boxes".
void CheckTextFits(const char* page) {
    int texts = 0, past = 0;
    const auto inside = [](Rml::Element* box, float top, float bottom, float left, float right) {
        const Rml::Vector2f at = box->GetAbsoluteOffset(Rml::BoxArea::Padding);
        const Rml::Vector2f size = box->GetBox().GetSize(Rml::BoxArea::Padding);
        constexpr float kSlack = 1.0f;
        return top >= at.y - kSlack && bottom <= at.y + size.y + kSlack && left >= at.x - kSlack && right <= at.x + size.x + kSlack;
    };
    std::vector<Rml::Element*> stack{g_doc};
    while (!stack.empty()) {
        Rml::Element* e = stack.back();
        stack.pop_back();
        for (int i = 0; i < e->GetNumChildren(); ++i) stack.push_back(e->GetChild(i));
        auto* text = dynamic_cast<Rml::ElementText*>(e);
        Rml::Element* owner = text != nullptr ? e->GetParentNode() : nullptr;
        if (owner == nullptr || text->GetText().find_first_not_of(" \n") == Rml::String::npos || !owner->IsVisible(true)) continue;
        const Rml::ComputedValues& v = owner->GetComputedValues();
        const float font = v.font_size(), line = v.line_height().value;
        const Rml::Vector2f at = owner->GetAbsoluteOffset(Rml::BoxArea::Content);
        const Rml::Vector2f size = owner->GetBox().GetSize(Rml::BoxArea::Content);
        const float width = static_cast<float>(Rml::ElementUtilities::GetStringWidth(owner, text->GetText()));
        const float middle = at.y + line / 2.0f, top = middle - 0.36f * font, bottom = middle + 0.36f * font;
        const float left = v.text_align() == Rml::Style::TextAlign::Center ? at.x + (size.x - width) / 2.0f
                           : v.text_align() == Rml::Style::TextAlign::Right ? at.x + size.x - width
                                                                            : at.x;
        ++texts;
        Rml::Element* parent = owner->GetParentNode();
        // (Text straight on the page: inside the window, whose sides a wide or narrow window has elsewhere than the
        // page's 1920 dp box.)
        for (const char* whole : {"page", "lobby", "chars", "courses", "panels", "twist", "ctable", "cstack", "pstack", "cgrid", "agrid", "lcol", "rcol", "lstack", "jstack", "plscr"}) {
            if (parent != nullptr && parent->GetId() == whole) parent = g_doc;
        }
        if (!inside(owner, top, bottom, left, left + width) || (parent != nullptr && !inside(parent, top, bottom, left, left + width))) {
            ++past;
            const Rml::String& id = owner->GetId().empty() && parent != nullptr ? parent->GetId() : owner->GetId();
            // (The numbers: the text's left and width, the box's left and width, in the window's pixels.)
            const Rml::Vector2f boxAt = owner->GetAbsoluteOffset(Rml::BoxArea::Padding);
            const Rml::Vector2f boxSize = owner->GetBox().GetSize(Rml::BoxArea::Padding);
            RT_LOGF("front-end", "front end: page: %s: text past its box: %s \"%s\" (text x %.1f w %.1f, box x %.1f w %.1f, dp %.3f)%c",
                    page, id.c_str(), text->GetText().c_str(), left, width, boxAt.x, boxSize.x, owner->GetContext()->GetDensityIndependentPixelRatio(), 10);
        }
    }
    RT_LOGF("front-end", "front end: page: %s (TV %u): %d texts, %s%c", page, g_tv + 1, texts, past == 0 ? "text inside its boxes" : "TEXT PAST ITS BOXES", 10);
}

void FitText(const std::string& id, int room, float base); // below
float Dp() { return aurora::rmlui::get_ui_scale() > 0.0f ? aurora::rmlui::get_ui_scale() : 1.0f; }
// A player's controller gone (menu_front_end.part.h PadWait): the game's window over the page (both TVs), driven as the
// game drives its RecognizePad (pad_recognize/ctrl/RecognizePad.brctr, the w055 animations):
// - Player/color_change: the frame (waku c1), the stripes (borderline c1) and the controller's glow (con_light c1) in
//   the player's set: players 1-4 the game's own (yellow, blue, red, green), 5-12 their colour the same way;
// - Loop/borderline_loop: the stripes scroll one tile every 24 frames;
// - Validity: the controller dark grey while the pad is gone (disconnect: con_00 c1 50), white once back (connect);
// - entry_light when it comes back: white copies of the controller and the frame fading out over 8 frames.
// The light bar under it: the player's light pattern (aurora's kPattern, as their icon in a race: reconnect.part.h).
// Opening and closing as the game's window does (measured frame by frame in a race's drop): it grows from its centre
// over 6 frames and shrinks over 10, the wash fading with it.
float NowFrames();
// The game's frame clock (60 a second, by real time): the boxes' stripes, flashes and the window's opening count these,
// not drawn frames, so they run at the game's speed at any refresh rate (at 240 Hz they ran 4 times fast: the user,
// Dec 22).
uint32_t GameTick() { return static_cast<uint32_t>(NowFrames()); }

void DrawPadWindow(bool step) { // (step: once a frame, the first TV's draw)
    static uint32_t s_frame = 0, s_backAt = 0, s_shown = 0, s_closing = 0, s_tick = GameTick();
    static int32_t s_port = -1;
    static bool s_back = false;
    uint32_t adv = 0; // the game frames since the last step (none on a redraw within one; at most 3 after a stall)
    if (step) {
        const uint32_t tick = GameTick();
        adv = std::min<uint32_t>(tick - s_tick, 3);
        s_tick = tick;
    }
    int32_t port = front_end::WaitingPort();
    if (!step) {
        port = s_port; // (the other TV: as the first drew it)
    } else if (port >= 0) {
        if (s_port < 0 || s_closing > 0) {
            s_shown = 0;
            s_closing = 0;
        }
        s_port = port;
        s_shown += adv;
    } else if (s_port >= 0 && s_closing < 10) {
        port = s_port; // (closing: the window as it was, shrinking)
        s_closing = std::min<uint32_t>(s_closing + std::max<uint32_t>(adv, s_closing == 0 ? 1u : 0u), 10);
    } else {
        s_port = -1;
        s_closing = 0;
        s_back = false;
    }
    SetClass("padwait", "hide", port < 0);
    if (port < 0) {
        return;
    }
    s_frame += adv;
    {
        constexpr float kOpen[6] = {0.05f, 0.25f, 0.47f, 0.70f, 0.90f, 1.0f};
        float k = s_closing > 0 ? 1.0f - std::pow(static_cast<float>(s_closing) / 10.0f, 1.9f) : kOpen[std::clamp<uint32_t>(s_shown, 1, 6) - 1];
        k = std::max(k, 0.0f);
        char t[48];
        std::snprintf(t, sizeof(t), "scale(%.3f)", k);
        if (Rml::Element* e = Find("pw-box")) {
            e->SetProperty("transform", t);
        }
        std::snprintf(t, sizeof(t), "%.3f", k);
        if (Rml::Element* e = Find("pw-wash")) {
            e->SetProperty("opacity", t);
        }
    }
    auto prop = [](const char* id, const char* name, const std::string& value) {
        if (Rml::Element* e = Find(id)) {
            const std::string key = std::string("data-") + name;
            if (e->GetAttribute<Rml::String>(key, "") != value) {
                e->SetAttribute(key, value);
                e->SetProperty(name, value);
            }
        }
    };
    auto hex = [](int r, int g, int b) {
        char t[8];
        std::snprintf(t, sizeof(t), "#%02x%02x%02x", r, g, b);
        return std::string(t);
    };
    // The sets (common_w055_message_connect_{yellow,blue,red,green}.brlan): waku, borderline, con_light.
    constexpr int kSets[4][3][3] = {{{255, 206, 50}, {100, 100, 71}, {255, 255, 50}},
                                    {{50, 100, 255}, {0, 71, 100}, {50, 50, 193}},
                                    {{230, 0, 0}, {100, 0, 0}, {230, 50, 50}},
                                    {{0, 255, 100}, {0, 100, 71}, {50, 255, 100}}};
    // (Their number, not the seat they race sudden death from; closing: as it was, whoever has the seat now.)
    static uint32_t s_own = 0;
    if (s_closing == 0) s_own = front_end::OwnNumber(static_cast<uint32_t>(port % 12)) % 12;
    const int p = static_cast<int>(s_own);
    int set[3][3];
    if (p < 4) {
        std::memcpy(set, kSets[p], sizeof(set));
    } else {
        const uint8_t* c = kColours[p];
        for (int k = 0; k < 3; ++k) {
            set[0][k] = c[k];
            set[1][k] = c[k] * 100 / 255;
            set[2][k] = std::min(255, 50 + c[k] * 205 / 255);
        }
    }
    prop("pw-waku", "image-color", hex(set[0][0], set[0][1], set[0][2]));
    prop("pw-light", "image-color", hex(set[2][0], set[2][1], set[2][2]));
    // The stripes: borderline's texture (tt_pattern_chek_bokashi, 20 tiles down its 156 units) is lit for 12 of its 32
    // rows, falls off over 5, dark for the rest: lerp(black, c1, texel).
    {
        const double tile = 156.0 / 20.0 * 1080.0 / 456.0;
        const double shift = tile * static_cast<double>(s_frame % 24) / 25.0; // (borderline_loop: 24 frames, the texture 0 to 1 by frame 25)
        static const float kFall[] = {1.0f, 238 / 255.0f, 213 / 255.0f, 180 / 255.0f, 131 / 255.0f, 57 / 255.0f, 0.0f};
        std::string g = "repeating-linear-gradient(180deg";
        char t[64];
        const std::string lit = hex(set[1][0], set[1][1], set[1][2]);
        auto stop = [&](const std::string& c, double row) {
            std::snprintf(t, sizeof(t), ", %s %.2fdp", c.c_str(), -shift + tile * row / 32.0);
            g += t;
        };
        stop(lit, 0.0);
        stop(lit, 11.5);
        for (int k = 1; k < 7; ++k) {
            stop(hex(static_cast<int>(set[1][0] * kFall[k]), static_cast<int>(set[1][1] * kFall[k]), static_cast<int>(set[1][2] * kFall[k])), 11.5 + k);
        }
        stop("#000000", 32.0);
        stop(lit, 32.0);
        g += ")";
        prop("pw-in", "decorator", g);
    }
    const bool back = s_closing > 0 || !step ? s_back : front_end::WaitingPadBack();
    if (back && !s_back) {
        s_backAt = s_frame;
    }
    s_back = back;
    if (s_closing == 0) { // (closing: as it was)
        const bool can = front_end::CanCarryOn();
        SetClass("pw-go", "hide", !can);
        if (can) SetText("pw-say", "P" + std::to_string(front_end::OwnNumber(front_end::CarryOnPort()) + 1) + ", hold " + ButtonName(front_end::CarryOnPort(), PAD_BUTTON_Y, "Y") + ": carry on without P" + std::to_string(p + 1));
        prop("pw-held", "width", std::to_string(static_cast<int>(994.0f * std::min(front_end::CarryOnHeld(), 1.0f))) + "dp");
    }
    prop("pw-con", "image-color", back ? std::string("#ffffff") : std::string("#323232"));
    const uint32_t since = s_frame - s_backAt;
    const double flash = back && since < 8 ? 1.0 - since / 8.0 : 0.0;
    char o[16];
    std::snprintf(o, sizeof(o), "%.3f", flash * 248.0 / 255.0);
    prop("pw-flash", "opacity", o);
    std::snprintf(o, sizeof(o), "%.3f", flash * 200.0 / 255.0 * 194.0 / 255.0);
    prop("pw-wflash", "opacity", o);
    // The tag: "P<n>" in the player's colour once the controller is back; while it is gone unlit as the controller is
    // (its colour and its text at the controller's 50 / 255, over the stripes at its 160 / 255 alpha).
    {
        if (Rml::Element* e = Find("pw-tag"); e != nullptr) {
            const std::string text = "P" + std::to_string(p + 1);
            if (e->GetInnerRML() != text) e->SetInnerRML(text);
        }
        const uint8_t* c = kColours[p];
        const double k = back ? 1.0 : 50.0 / 255.0;
        prop("pw-tag", "background-color", hex(static_cast<int>(c[0] * k), static_cast<int>(c[1] * k), static_cast<int>(c[2] * k)));
        prop("pw-tag", "color", back ? std::string("#ffffff") : std::string("#323232"));
        prop("pw-tag", "opacity", back ? std::string("1") : std::string("0.627"));
    }
}

// A player's colour set in the game's w055 box (common_w055_message_connect_{yellow,blue,red,green}.brlan: waku,
// borderline, con_light): players 1-4 the game's own, 5-12 their colour the same way.
void PlayerSet(int p, int set[3][3]) {
    constexpr int kSets[4][3][3] = {{{255, 206, 50}, {100, 100, 71}, {255, 255, 50}},
                                    {{50, 100, 255}, {0, 71, 100}, {50, 50, 193}},
                                    {{230, 0, 0}, {100, 0, 0}, {230, 50, 50}},
                                    {{0, 255, 100}, {0, 100, 71}, {50, 255, 100}}};
    if (p < 4) {
        std::memcpy(set, kSets[p], sizeof(kSets[p]));
        return;
    }
    const uint8_t* c = kColours[p % 12];
    for (int k = 0; k < 3; ++k) {
        set[0][k] = c[k];
        set[1][k] = c[k] * 100 / 255;
        set[2][k] = std::min(255, 50 + c[k] * 205 / 255);
    }
}
std::string HexRgb(int r, int g, int b) {
    char t[8];
    std::snprintf(t, sizeof(t), "#%02x%02x%02x", std::clamp(r, 0, 255), std::clamp(g, 0, 255), std::clamp(b, 0, 255));
    return t;
}
void SetProp(const std::string& id, const char* name, const std::string& value) {
    if (Rml::Element* e = Find(id)) {
        const std::string key = std::string("data-") + name;
        if (e->GetAttribute<Rml::String>(key, "") != value) {
            e->SetAttribute(key, value);
            e->SetProperty(name, value);
        }
    }
}
// The stripes (w055 borderline: tt_pattern_chek_bokashi, lit 12 of its 32 rows, falling off over 5, dark the rest),
// scrolled `shift` of a tile; for a box of `scale` (1 the reconnect window's).
// Who is on a card or tile (doc 109 option A; Characters & Vehicles' cards, and the course page's tiles to come): the
// item's frame, 4 dp round it (3 dp off it), split from the top left clockwise into equal runs in the colours of the
// players on it (kColours: the game's four, then ours), and a numbered tab each (.tag.tab, 28 x 26) centred on its top
// edge, half above it, white-edged for a player who has picked it; past `cap` tabs the first 3 and a grey "+N".
// CSS: .cside (a frame side), .tag.tab, .tag.tab.locked, .tag.tab.more.
struct Box4 {
    int x, y, w, h;
};
namespace who {
constexpr int kTab = 28, kMore = 38; // (4 tabs fit the cards' 114 dp pitch, wider than a card's 106)
// The markup: 4 sides for each of `items` (ids <frame><i>_<side>) and two "+N" tabs (<more>0, <more>1).
std::string Markup(const char* frame, int items, const char* more) {
    std::string m;
    char buf[96];
    for (int i = 0; i < items; ++i) {
        for (int side = 0; side < 4; ++side) {
            std::snprintf(buf, sizeof(buf), "<div class=\"cside hide\" id=\"%s%d_%d\"></div>", frame, i, side);
            m += buf;
        }
    }
    for (int k = 0; k < 2; ++k) {
        std::snprintf(buf, sizeof(buf), "<div class=\"tag tab more hide\" id=\"%s%d\"></div>", more, k);
        m += buf;
    }
    return m;
}
// One item: `on` its players (bit p), those of them in `locked` white-edged; `shown` false hides its frame (its players'
// tags are the caller's to hide). The players' tags are the .tag elements <tag><p>. `mores`: the "+N" tabs used so far
// this frame (EndMores hides the rest). The tabs go by player number, those in `first` before the others and `last` after.
void Draw(const char* frame, uint32_t item, const Box4& cell, uint32_t on, uint32_t locked, bool shown, const char* tag,
          const char* more, int cap, int& mores, uint32_t first = 0, uint32_t last = 0, int tabUp = 14) {
    const std::string base = frame + N(item) + "_";
    for (int side = 0; side < 4; ++side) SetClass(base + std::to_string(side), "hide", !shown);
    if (!shown) return;
    std::array<uint32_t, 12> who{};
    int n = 0;
    for (uint32_t p = 0; p < 12; ++p) if ((on >> p & 1u) != 0) who[n++] = p;
    // The frame in whole pixels, so its sides meet and are as thick as each other at any window size; a colour's end near a
    // corner goes to the corner.
    const float dp = Dp();
    const auto px = [&](int v) { return static_cast<int>(std::lround(static_cast<float>(v) * dp)); };
    const int ox = px(cell.x - 3), oy = px(cell.y - 3), ow = px(cell.x + cell.w + 3) - ox, oh = px(cell.y + cell.h + 3) - oy;
    const int thick = std::max(px(4), 1), per = 2 * (ow + oh), near = px(10);
    const int corners[5] = {0, ow, ow + oh, 2 * ow + oh, per};
    std::array<int, 13> ends{};
    for (int k = 0; k <= n; ++k) {
        ends[k] = per * k / n;
        for (const int corner : corners) {
            if (std::abs(ends[k] - corner) <= near && per / n > 2 * near) ends[k] = corner;
        }
    }
    struct Side { int x, y, w, h, angle, start, len; };
    const Side sides[4] = {{ox, oy, ow, thick, 90, 0, ow},
                           {ox + ow - thick, oy + thick, thick, oh - 2 * thick, 180, ow + thick, oh - 2 * thick},
                           {ox, oy + oh - thick, ow, thick, 270, ow + oh, ow},
                           {ox, oy + thick, thick, oh - 2 * thick, 0, 2 * ow + oh + thick, oh - 2 * thick}};
    for (int side = 0; side < 4; ++side) {
        const Side& sd = sides[side];
        const std::string id = base + std::to_string(side);
        SetProp(id, "left", std::to_string(sd.x) + "px");
        SetProp(id, "top", std::to_string(sd.y) + "px");
        SetProp(id, "width", std::to_string(sd.w) + "px");
        SetProp(id, "height", std::to_string(sd.h) + "px");
        std::string g = "linear-gradient(" + std::to_string(sd.angle) + "deg";
        char t[64];
        for (int k = 0; k < n; ++k) {
            const int a = std::max(ends[k] - sd.start, 0), b = std::min(ends[k + 1] - sd.start, sd.len);
            if (b <= a) continue;
            const uint8_t* c = ColourOf(who[k]);
            std::snprintf(t, sizeof(t), ", #%02x%02x%02x %dpx, #%02x%02x%02x %dpx", c[0], c[1], c[2], a, c[0], c[1], c[2], b);
            g += t;
        }
        SetProp(id, "decorator", g + ")");
    }
    std::stable_sort(who.begin(), who.begin() + n, [&](uint32_t a, uint32_t b) {
        const auto group = [&](uint32_t p) { return (first >> p & 1u) != 0 ? 0 : (last >> p & 1u) != 0 ? 2 : 1; };
        return group(a) < group(b);
    });
    const int tabs = n <= cap ? n : 3, width = tabs * kTab + (n > cap ? kMore : 0);
    const int x0 = cell.x + (cell.w - width) / 2, y = cell.y - tabUp;
    for (int k = 0; k < n; ++k) {
        const uint32_t p = who[k];
        const std::string id = tag + N(p);
        const int number = front_end::SeatNumber(p);
        SetClasses(id, "tag tab " + ColourClass(number) + ((locked >> p & 1u) != 0 ? " locked" : "") + (k < tabs ? "" : " hide"));
        if (k >= tabs) continue;
        SetText(id, number < 0 ? std::string() : std::to_string(number + 1));
        if (number < 0) SetProp(id, "decorator", "image(" + FaceSrc(p) + " contain)"); // (no number: their face)
        else if (Rml::Element* e = Find(id); e != nullptr && e->GetLocalProperty("decorator") != nullptr) e->RemoveProperty("decorator");
        SetBox(id, x0 + k * kTab, y);
    }
    if (n > cap && mores < 2) {
        const std::string id = more + std::to_string(mores++);
        SetClass(id, "hide", false);
        SetText(id, "+" + std::to_string(n - 3));
        SetBox(id, x0 + 3 * kTab, y);
    }
}
// The fill of a picked item (.fill, w x h of the item inside its border): the colours of `picked` side by side in equal parts,
// darker towards the bottom under the game's stripes; none: hidden. `alpha`: how much of the picture under it is left.
void Fill(const std::string& id, int w, int h, uint32_t picked, const char* alpha) {
    SetProp(id, "display", picked != 0 ? "block" : "none");
    if (picked == 0) return;
    SetBox(id, 4, 4, w - 8, h - 8);
    std::string g = "repeating-linear-gradient(180deg, #00000048 0dp, #00000048 2dp, #00000000 2dp, #00000000 4dp), vertical-gradient(#00000000 #00000048), linear-gradient(90deg";
    const int n = std::popcount(picked);
    char at[48];
    for (int k = 0; picked != 0; ++k, picked &= picked - 1) {
        const std::string c = Hex(kColours[std::countr_zero(picked)], 0.95, alpha);
        std::snprintf(at, sizeof(at), " %.2f%%", 100.0 * k / n);
        g += ", " + c + at;
        std::snprintf(at, sizeof(at), " %.2f%%", 100.0 * (k + 1) / n);
        g += ", " + c + at;
    }
    SetProp(id, "decorator", g + ")");
}
void EndMores(const char* more, int mores) {
    for (int k = mores; k < 2; ++k) SetClass(more + std::to_string(k), "hide", true);
}
} // namespace who

std::string StripesFor(const int lit[3], double shift) {
    const double tile = 156.0 / 20.0 * 1080.0 / 456.0;
    static const float kFall[] = {1.0f, 238 / 255.0f, 213 / 255.0f, 180 / 255.0f, 131 / 255.0f, 57 / 255.0f, 0.0f};
    std::string g = "repeating-linear-gradient(180deg";
    char t[64];
    auto stop = [&](const std::string& c, double row) {
        std::snprintf(t, sizeof(t), ", %s %.2fdp", c.c_str(), -shift * tile + tile * row / 32.0);
        g += t;
    };
    const std::string l = HexRgb(lit[0], lit[1], lit[2]);
    stop(l, 0.0);
    stop(l, 11.5);
    for (int k = 1; k < 7; ++k) stop(HexRgb(static_cast<int>(lit[0] * kFall[k]), static_cast<int>(lit[1] * kFall[k]), static_cast<int>(lit[2] * kFall[k])), 11.5 + k);
    stop("#000000", 32.0);
    stop(l, 32.0);
    return g + ")";
}
// Join's 12 boxes: a joined player's lit in their set (the frame, the scrolling stripes, the glow, the controller white,
// the tag lit; joining flashes white copies of the controller and the frame for 8 frames, the game's entry_light); a
// free one unlit (grey, the controller dark, no tag yet, no A: the user, Dec 22), as the reconnect window's gone box.
void FitText(const std::string& id, int room, float base); // below
void DrawJoinBoxes(uint32_t joined) {
    static uint32_t s_was = 0;
    static std::array<uint32_t, 12> s_joinedAt{};
    const uint32_t s_frame = GameTick(); // (the game's frames, not drawn ones: called once a TV a drawn frame)
    const double shift = static_cast<double>(s_frame % 24) / 25.0; // (borderline_loop: 24 frames, the texture 0 to 1 by frame 25)
    for (int p = 0; p < 12; ++p) {
        const std::string n = N(static_cast<uint32_t>(p));
        const bool in = (joined >> p & 1u) != 0;
        if (in && (s_was >> p & 1u) == 0) s_joinedAt[p] = s_frame;
        SetClass("jb" + n, "in", in);
        int set[3][3];
        PlayerSet(p, set);
        if (!in) {
            const int grey[3][3] = {{128, 128, 136}, {40, 40, 44}, {60, 60, 64}};
            std::memcpy(set, grey, sizeof(grey));
        }
        SetProp("jbw" + n, "image-color", HexRgb(set[0][0], set[0][1], set[0][2]));
        SetProp("jbl" + n, "image-color", HexRgb(set[2][0], set[2][1], set[2][2]));
        SetProp("jbin" + n, "decorator", StripesFor(set[1], in ? shift : 0.0));
        SetProp("art" + n, "image-color", in ? std::string("#ffffff") : std::string("#323232"));
        const uint32_t since = s_frame - s_joinedAt[p];
        const double flash = in && since < 8 ? 1.0 - since / 8.0 : 0.0;
        char o[16];
        std::snprintf(o, sizeof(o), "%.3f", flash * 248.0 / 255.0);
        SetProp("jbf" + n, "opacity", o);
        std::snprintf(o, sizeof(o), "%.3f", flash * 200.0 / 255.0 * 194.0 / 255.0);
        SetProp("jbwf" + n, "opacity", o);
        const uint8_t* c = kColours[p];
        const double k = in ? 1.0 : 50.0 / 255.0;
        SetProp("jbt" + n, "background-color", HexRgb(static_cast<int>(c[0] * k), static_cast<int>(c[1] * k), static_cast<int>(c[2] * k)));
        SetProp("jbt" + n, "color", in ? std::string("#ffffff") : std::string("#323232"));
        const bool leads = in && static_cast<uint32_t>(p) == front_end::PickerPort();
        SetClass("jbld" + n, "hide", !leads);
        if (leads) { // (fading as they hold B to leave)
            std::snprintf(o, sizeof(o), "%.3f", 1.0 - std::min(front_end::LeaveHeld(), 1.0f));
            SetProp("jbld" + n, "opacity", o);
        }
        SetClass("jbt" + n, "hide", !in); // (the tag once the player has pressed A: the user, Dec 19)
    }
    s_was = joined;
}

void PlaceFrame(int reach); // below: the title, the band and Back at this window's shape
void FitBand(int reach, int exactRoom = 10000);
// The name keyboard: which keys have a pointer on them (grown and lit over 3 frames, as the game's) and the flashes.
void DrawKeyboard(uint32_t joined) {
    static std::array<float, front_end::kKeys> s_grown{};
    static std::array<uint32_t, front_end::kKeys> s_presses{};
    static std::array<float, front_end::kKeys> s_pressedAt{};
    static float s_last = 0;
    const float now = NowFrames(), step = std::clamp((now - s_last) / 3.0f, 0.0f, 1.0f);
    s_last = now;
    std::array<int, front_end::kKeys> who;
    who.fill(-1);
    bool open = false;
    uint32_t typing = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        if ((joined >> p & 1u) == 0 || !front_end::KeyboardOf(p).open) continue;
        open = true;
        typing |= 1u << p;
        const int k = front_end::PointerTarget(p) - front_end::kPointKey;
        if (k >= 0 && k < front_end::kKeys) who[static_cast<size_t>(k)] = static_cast<int>(p);
    }
    SetClass("kb", "hide", !open);
    SetClass("page", "typing", open);
    if (open) {
        SetText("kbhint", "A: press   B: delete   " + ButtonNames(typing, PAD_BUTTON_Y, "Y") + ": Shift   Start: OK");
        FitText("kbhint", 770, 36.0f);
    }
    // Capitals or small: a key under someone's pointer as they would type it, the rest as everyone typing would, or capitals
    // where they differ.
    uint32_t small = 0;
    for (uint32_t p = 0; p < 12; ++p) small |= (typing >> p & 1u) != 0 && !front_end::Capitals(p) ? 1u << p : 0u;
    for (int k = 0; k < front_end::kKeys; ++k) {
        const size_t i = static_cast<size_t>(k);
        const uint32_t presses = front_end::KeyPresses(k);
        if (presses != s_presses[i]) s_presses[i] = presses, s_pressedAt[i] = now;
        if (!open) {
            s_grown[i] = 0;
            continue;
        }
        const std::string n = N(static_cast<uint32_t>(k));
        const int p = who[i];
        s_grown[i] = std::clamp(s_grown[i] + (p >= 0 ? step : -step), 0.0f, 1.0f);
        char t[48];
        std::snprintf(t, sizeof(t), "scale(%.3f)", 0.93f + (k < front_end::kKeyLetters ? 0.13f : 0.06f) * s_grown[i]); // (the wide ones stay off their neighbours)
        SetProp("kb" + n, "transform", t);
        SetClass("kb" + n, "on", p >= 0);
        SetProp("kb" + n, "background-color", p < 0 ? std::string("#8a8678") : HexRgb(kColours[p][0], kColours[p][1], kColours[p][2]));
        SetProp("kb" + n, "z-index", p >= 0 ? "1" : "0");
        const bool capitals = p >= 0 ? (small >> p & 1u) == 0 : small == 0 || small != typing;
        SetText("kbt" + n, KeyText(k, capitals));
        SetText("kbf" + n, KeyText(k, capitals));
        if (k == front_end::kKeyShift) SetClass("kb" + n, "held", capitals);
        const float left = presses == 0 ? 0.0f : 1.0f - std::clamp((now - s_pressedAt[i]) / 30.0f, 0.0f, 1.0f);
        std::snprintf(t, sizeof(t), "%.3f", left);
        SetProp("kbf" + n, "opacity", t);
        std::snprintf(t, sizeof(t), "%.3f", std::clamp((1.0f - left) * 3.0f - 0.5f, 0.0f, 1.0f)); // (back while the flash still fades)
        SetProp("kbt" + n, "opacity", t);
        std::snprintf(t, sizeof(t), "scale(%.3f, %.3f)", 1.0f + (k < front_end::kKeyLetters ? 0.8f : 0.0f) * left * left, 1.0f - 0.4f * left * left);
        SetProp("kbf" + n, "transform", t);
    }
}
// The name plates and panels (menu_front_end_tags.part.h): a joined player's tag on their box, lit while their
// pointer is on it, the name as they type it; the list over the box while they pick.
void DrawNames(uint32_t joined) {
    char buf[400];
    for (uint32_t p = 0; p < 12; ++p) {
        const std::string n = N(p);
        const bool in = (joined >> p & 1u) != 0;
        const front_end::TagListView list = front_end::TagListOf(p);
        const front_end::KeyboardView keys = front_end::KeyboardOf(p);
        const std::string colour = HexRgb(kColours[p][0], kColours[p][1], kColours[p][2]);
        const bool onBox = in && front_end::PointerTarget(p) == front_end::kPointBox;
        // (Nobody's name and nobody pointing at it: no plate.)
        SetClass("np" + n, "hide", !in || list.open || (!keys.open && !onBox && front_end::TagOf(p).empty()));
        SetClass("nl" + n, "hide", !in || !list.open);
        if (!keys.open) SetClass("npc" + n, "hide", true);
        if (!in) continue;
        if (keys.open) {
            SetText("npt" + n, keys.text);
            SetClasses("npt" + n, keys.refused ? "typed t-red" : "typed t-white");
            FitText("npt" + n, 155, 40.0f);
            SetProp("np" + n, "border-color", colour);
            // The caret after the name (measured when the name or its size changes).
            Rml::Element* const e = Find("npt" + n);
            Rml::Element* const c = Find("npc" + n);
            if (e == nullptr || c == nullptr) continue;
            const float scale = aurora::rmlui::get_ui_scale() > 0.0f ? aurora::rmlui::get_ui_scale() : 1.0f;
            std::snprintf(buf, sizeof(buf), "%s|%.2f", keys.text.c_str(), e->GetComputedValues().font_size());
            if (c->GetAttribute<Rml::String>("data-at", "") != buf) {
                c->SetAttribute("data-at", Rml::String(buf));
                std::snprintf(buf, sizeof(buf), "%.1fdp", 11.0f + (keys.text.empty() ? 0.0f : static_cast<float>(Rml::ElementUtilities::GetStringWidth(e, keys.text)) / scale));
                c->SetProperty("left", buf);
            }
            SetClass("npc" + n, "hide", std::fmod(NowFrames(), 60.0f) >= 35.0f);
            continue;
        }
        if (!list.open) {
            SetText("npt" + n, front_end::TagBoxText(p));
            FitText("npt" + n, 160, 40.0f);
            const bool on = onBox;
            SetClasses("npt" + n, on ? "t-lit" : front_end::TagOf(p).empty() ? "t-grey" : "t-white");
            SetProp("np" + n, "border-color", colour);
            continue;
        }
        SetProp("nl" + n, "border-color", colour);
        std::string rml;
        for (int k = 0; k < front_end::kListRows; ++k) {
            const front_end::TagListView::Row& r = list.rows[static_cast<size_t>(k)];
            if (r.text.empty()) continue;
            std::snprintf(buf, sizeof(buf), "<div class=\"nrow %s%s%s%s\" style=\"top: %.0fdp;\">%s</div>", r.on ? "on t-lit" : "t-white",
                          r.taken ? " taken" : "", k == front_end::kListRows - 1 ? " new" : "", "", front_end::kListEdge - 3 + static_cast<float>(k) * front_end::ListRowH(),
                          r.text.c_str());
            rml += buf;
        }
        if (list.above) rml += "<div class=\"more\" style=\"top: 2dp;\">&#x2191;</div>";
        if (list.below) rml += "<div class=\"more\" style=\"top: " + std::to_string(4 * static_cast<int>(front_end::ListRowH()) - 32) + "dp;\">&#x2193;</div>";
        SetText("nl" + n, rml);
        // (A narrower list than 16:9's: its rows and arrows by its width.)
        if (front_end::g_join.listW == 246) continue;
        Rml::Element* const panel = Find("nl" + n);
        for (int k = 0; panel != nullptr && k < panel->GetNumChildren(); ++k) {
            Rml::Element* const e = panel->GetChild(k);
            if (e->IsClassSet("more")) {
                e->SetProperty("left", std::to_string(front_end::g_join.listW - 34) + "dp");
                continue;
            }
            e->SetProperty("width", std::to_string(front_end::g_join.listW - 10) + "dp");
            e->SetProperty("height", std::to_string(front_end::g_join.rowH) + "dp");
            e->SetProperty("line-height", std::to_string(front_end::g_join.rowH) + "dp");
            e->SetProperty("font-size", std::to_string(41 * front_end::g_join.listW / 246) + "dp");
        }
    }
}
// Join's pieces at this window's shape (front_end_layout.h Join): moved once a page and shape. The page is written at
// 16:9's places, so there nothing moves.
void PlaceJoin() {
    // (The Players screen's rename has the keyboard over its panel, clear of the cards.)
    const bool renaming = front_end::PlayersShown();
    front_end::g_join = renaming ? front_end_layout::JoinForPlayers(g_shape) : front_end_layout::JoinFor(g_shape);
    const bool ending = !renaming && front_end::JoinEnds() != 0;
    if (ending) front_end::g_join = front_end_layout::JoinWithEnd(front_end::g_join);
    const front_end_layout::Join& j = front_end::g_join;
    struct Placed {
        Rml::ElementDocument* doc = nullptr;
        int width = 1920;
        bool renaming = false, ending = false;
    };
    static std::array<Placed, 2> s_placed{};
    Placed& placed = s_placed[g_tv % 2];
    if (placed.doc != g_doc) placed = {g_doc, 1920};
    if (placed.width == g_shape.width && placed.renaming == renaming && placed.ending == ending) return;
    placed.width = g_shape.width;
    placed.renaming = renaming;
    placed.ending = ending;
    const auto dp = [](float v) {
        char t[24];
        std::snprintf(t, sizeof(t), "%.1fdp", v);
        return std::string(t);
    };
    for (int p = 0; p < 12; ++p) {
        const std::string n = N(static_cast<uint32_t>(p));
        const front_end_layout::Rect b = front_end_layout::JoinBoxRect(j, p), l = front_end_layout::JoinListRect(j, p);
        SetBox("jb" + n, b.x, b.y);
        char t[32];
        std::snprintf(t, sizeof(t), "scale(%.4f)", 0.516f * static_cast<float>(j.box) / 220.0f);
        SetProp("jb" + n, "transform", t);
        SetBox("np" + n, b.x + j.plateX, b.y + j.plateY);
        SetBox("nl" + n, l.x, l.y, l.w, l.h);
    }
    const auto button = [&](const char* id, const front_end_layout::Rect& r) { SetBox(id, r.x, r.y, r.w, r.h); };
    button("go", j.go);
    button("rulesbtn", j.rules);
    button("playersbtn", j.players);
    if (ending) button("endbtn", j.end);
    // (Four in the height of three: their words as much smaller.)
    const auto words = [&](const char* id, int h, int most) { SetProp(id, "font-size", std::to_string(ending ? std::min(most, h * 3 / 4) : most) + "dp"); };
    words("go", j.go.h, 108);
    words("rulesbtn", j.rules.h, 75);
    words("playersbtn", j.players.h, 75);
    words("endbtn", j.end.h, 75);
    SetBox("rsum1", j.sumX, j.sumY, j.sumW, 84);
    SetBox("rsum2", j.sumX, j.sumY + 84, j.sumW, 50);
    SetBox("rsum3", j.sumX, j.sumY + 134, j.sumW, 50);
    // The keyboard: its heading, keys and hint, the letters by a key's height.
    button("kb", j.keyboard);
    const float size = static_cast<float>(j.keyH) / 76.0f;
    const bool low = j.keyH < 76;
    for (int k = 0; k < front_end::kKeys; ++k) {
        const std::string n = N(static_cast<uint32_t>(k));
        const front_end::PointerRect r = front_end::KeyRect(k);
        const bool checks = !low && (k == front_end::kKeyShift || k == front_end::kKeyDelete); // (as PageRml's)
        const float w = checks ? std::min(88.0f, r.w - 4) : r.w - 4, h = r.h - 4;
        SetProp("kb" + n, "left", dp(r.x - static_cast<float>(j.keyboard.x) - 1));
        SetProp("kb" + n, "top", dp(r.y - static_cast<float>(j.keyboard.y) - 1));
        SetProp("kb" + n, "width", dp(w));
        SetProp("kb" + n, "height", dp(h));
        if (Rml::Element* const key = Find("kb" + n); key != nullptr && key->GetNumChildren() > 0) {
            key->GetChild(0)->SetProperty("width", dp(w - 10));
            key->GetChild(0)->SetProperty("height", dp(h - 10));
        }
        for (const char* text : {"kbt", "kbf"}) {
            SetProp(text + n, "width", dp(w));
            SetProp(text + n, "line-height", dp(h - 4));
            SetProp(text + n, "font-size", dp(std::max((k < front_end::kKeyLetters ? 50.0f : 42.0f) * size, low ? 33.0f : 0.0f)));
        }
    }
    if (Rml::Element* const kb = Find("kb"); kb != nullptr && kb->GetNumChildren() > 1) {
        Rml::Element* const head = kb->GetChild(0);
        Rml::Element* const hint = kb->GetChild(kb->GetNumChildren() - 1);
        for (Rml::Element* const e : {head, hint}) e->SetProperty("width", std::to_string(j.keyboard.w - 6) + "dp");
        head->SetProperty("top", low ? "0dp" : "14dp");
        head->SetProperty("font-size", low ? "40dp" : "58dp");
        head->SetProperty("line-height", low ? "42dp" : "64dp");
        hint->SetProperty("top", low ? std::to_string(j.keyTop + 5 * j.keyH - 4) + "dp" : "566dp");
        hint->SetProperty("font-size", low ? "31dp" : "34dp");
        hint->SetProperty("line-height", low ? "36dp" : "44dp");
    }
}
int TextWidth(const std::string& id); // below
// The Players screen (doc 115 section 7.3; menu_front_end_players.part.h): the names as cards, a cursor each as Courses
// draws them, and the one chosen beside them with their numbers (player_stats_reader.h: read on another thread, so a
// number not there yet is blank).
namespace players {
constexpr int kCards = 5 * front_end_layout::kPlayerRows;
using players_page::Zone;
std::string Markup() {
    std::string m = "<div id=\"plscr\">";
    char buf[400];
    for (int i = 0; i < kCards; ++i) {
        std::snprintf(buf, sizeof(buf), "<div class=\"pcard glass hide\" id=\"yc%d\"><img id=\"yci%d\" src=\"\"/><div id=\"ycn%d\"></div><div id=\"ycv%d\"></div><div class=\"tag\" id=\"yct%d\"></div></div>\n", i, i, i, i, i);
        m += buf;
    }
    m += "<div class=\"parrow opt\" id=\"pal0\"><div class=\"arrow\"></div></div><div class=\"parrow opt\" id=\"pal1\"><div class=\"arrow right\"></div></div>"
         "<div id=\"ppg\"></div><div id=\"pnone\"></div><div class=\"glass\" id=\"pp\"><div class=\"tag\" id=\"ppt\"></div><div id=\"ppl\"></div><img id=\"ppi\" src=\"\"/>"
         "<div id=\"ppn\"></div><div class=\"tag\" id=\"pps\"></div><div id=\"ppv\"></div><div id=\"ppu\"></div><div id=\"ppb\"></div>";
    for (int k = 0; k < 3; ++k) m += "<div id=\"ppa" + std::to_string(k) + "\"></div><div id=\"ppc" + std::to_string(k) + "\"></div>";
    for (int k = 0; k < 4; ++k) m += "<div id=\"ppr" + std::to_string(k) + "\"></div><div id=\"ppw" + std::to_string(k) + "\"></div>";
    for (int k = 0; k < players_page::kListRows; ++k) m += "<div id=\"ppd" + std::to_string(k) + "\"></div>";
    m += "<div id=\"ppq\"></div><div class=\"opt\" id=\"yb0\"></div><div class=\"opt\" id=\"yb1\"></div><div class=\"hide\" id=\"ybh\"></div></div>";
    m += who::Markup("pf", kCards, "pfm");
    for (int p = 0; p < 12; ++p) m += "<div class=\"tag tab hide\" id=\"pk" + std::to_string(p) + "\"></div>";
    return m + "</div>";
}
// A line of words, its middle at `mid`; "" hides it.
void Words(const std::string& id, int x, int mid, int w, float size, const std::string& classes, const std::string& text) {
    SetClasses(id, text.empty() ? "hide" : classes);
    if (text.empty()) return;
    const int h = static_cast<int>(size * 0.9f);
    SetBox(id, x, mid - h / 2, w, h);
    SetProp(id, "line-height", std::to_string(h) + "dp");
    SetText(id, text);
    FitText(id, w, size);
}
void SeatTag(const std::string& id, int player, int cx, int cy) { // (player -1: hidden)
    SetClasses(id, player < 0 ? std::string("hide") : "tag p" + std::to_string(player + 1));
    if (player < 0) return;
    SetText(id, "P" + std::to_string(player + 1));
    SetBox(id, cx - 39, cy - 17);
}
void Icon(const std::string& id, int card) {
    const bool shown = card >= 0 && card < kCardCount;
    SetClass(id, "hide", !shown);
    if (shown) SetSrc(id, std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[card].code + "_64x64.tpl");
}
std::string VrText(const std::string& id) { return player_stats::Version() == 0 ? std::string() : std::to_string(player_stats::VrOf(id).value_or(vr_file::kStart)); }
// The rival they have most of, by the name they go by now; "-" none.
std::string Rival(const std::map<std::string, int>& counts) {
    std::map<std::string, int> known;
    for (const auto& [id, n] : counts) if (!front_end::PlayerNameOf(id).empty()) known[id] = n;
    const std::string most = player_stats::Most(known);
    return most.empty() ? "-" : front_end::PlayerNameOf(most);
}
struct Numbers {
    std::string id, now;
    uint32_t version = ~0u;
    std::string vr, best, stats[3], rows[4];
};
const Numbers& NumbersOf(const std::string& id) { // (worked out again when there is something new to read)
    static std::array<Numbers, 2> s_numbers;
    Numbers& n = s_numbers[g_tv % 2];
    const uint32_t version = player_stats::Version();
    if (n.id == id && n.version == version) return n;
    n = {};
    n.id = id;
    n.version = version;
    n.vr = VrText(id);
    const std::optional<player_stats::Stats> s = player_stats::Of(id);
    if (!s && !player_stats::Ready()) return n;
    const player_stats::Stats none, &at = s ? *s : none;
    if (!n.vr.empty()) n.best = "best " + std::to_string(std::max(at.best, std::atoi(n.vr.c_str())));
    n.stats[0] = std::to_string(at.races);
    n.stats[1] = std::to_string(at.wins);
    n.stats[2] = std::to_string(at.top3);
    const std::string when = player_stats::When(at.last, player_stats::Now()), most = player_stats::Most(at.characters);
    n.rows[0] = when.empty() ? "Not yet" : when;
    n.rows[1] = most.empty() ? "-" : most;
    n.rows[2] = Rival(at.beats);
    n.rows[3] = Rival(at.hitBy);
    return n;
}
void DrawPanel(const front_end::PlayersView& v, const front_end_layout::PlayersPage& at) {
    const Zone zone = static_cast<Zone>(v.zone);
    SetClass("pp", "hide", v.by < 0 || (v.names == 0 && !v.onDeleted) || zone == Zone::Keys);
    if (v.by < 0 || zone == Zone::Keys) return;
    // (Inside its 5 dp frame.)
    const front_end_layout::Rect& r = at.panel;
    const int w = r.w - 10;
    const float k = std::min(1.0f, static_cast<float>(r.w) / 620.0f + 0.08f);
    SetBox("pp", r.x, r.y, r.w, r.h);
    SetProp("pp", "border-color", HexRgb(kColours[v.by][0], kColours[v.by][1], kColours[v.by][2]));
    SeatTag("ppt", v.by, 57, 29);
    Words("ppl", 101, 30, w - 120, 47, "t-soft", "is looking at");
    const bool list = v.onDeleted, ask = zone == Zone::Confirm;
    SetClass("ppi", "hide", true);
    if (!list) {
        Icon("ppi", v.card);
        SetBox("ppi", 19, 63);
    }
    SeatTag("pps", list ? -1 : v.seat, w - 51, 105);
    const int nameX = list || v.card < 0 ? 23 : 115;
    Words("ppn", nameX, 105, w - nameX - (list || v.seat < 0 ? 20 : 100), 102, "t-lit", list ? "Deleted names" : v.name);
    static const Numbers s_none;
    const Numbers& n = list ? s_none : NumbersOf(v.id);
    Words("ppv", 23, 193, 240, 94.5f, "t-white", n.vr);
    Words("ppu", 35 + TextWidth("ppv"), 203, 90, 53, "t-white", n.vr.empty() ? "" : "VR");
    Words("ppb", w - 243, 201, 220, 45, "t-soft ra", n.best);
    static const char* const kStats[3] = {"Races", "Wins", "Top 3s"};
    for (int i = 0; i < 3; ++i) {
        const int cell = w / 3, x = w * i / 3;
        Words("ppa" + N(i), x + 5, 277, cell - 10, 83, "t-lit ca", n.stats[i]);
        Words("ppc" + N(i), x + 5, 327, cell - 10, 43.5f, "t-soft ca", list ? "" : kStats[i]);
    }
    static const char* const kRows[4] = {"Last race", "Most picked", "Beats most often", "Hit most by"};
    for (int i = 0; i < 4; ++i) {
        Words("ppr" + N(i), 23, 389 + 48 * i, w * 55 / 100 - 23, 47 * k, "t-soft", list || ask ? "" : kRows[i]);
        Words("ppw" + N(i), w * 55 / 100, 389 + 48 * i, w * 45 / 100 - 23, 51 * k, "t-white ra", ask ? "" : n.rows[i]);
    }
    if (ask) { // (in the rows' place)
        Words("ppr0", 23, 405, w - 46, 75, "t-lit ca", "Delete " + v.name + "?");
        Words("ppr1", 23, 470, w - 46, 45, "t-white ca", "Every race stays saved.");
        Words("ppr2", 23, 518, w - 46, 45, "t-white ca", "Deleted brings the name back.");
    }
    const int m = w / 2;
    const bool on = zone == Zone::Buttons || ask;
    for (int i = 0; i < 2; ++i) {
        const std::string id = "yb" + N(i);
        const bool focus = on && v.focus == i, may = ask || (i == 0 ? v.mayRename : v.mayDelete);
        SetClasses(id, list ? std::string("hide") : std::string("opt") + (focus ? " picked t-white" : may ? " t-dim" : " t-grey"));
        SetBox(id, i == 0 ? 19 : m + 7, 593, m - 26, 128);
        SetProp(id, "line-height", focus ? "122dp" : "124dp");
        SetText(id, !ask ? (i == 0 ? "Rename" : "Delete") : i == 0 ? "Keep" : "Hold A");
        FitText(id, m - 46, 64.2f);
    }
    SetClass("ybh", "hide", !ask || v.held <= 0);
    SetBox("ybh", m + 10, 704, std::max(1, static_cast<int>(static_cast<float>(m - 32) * std::min(v.held, 1.0f))), 14);
    // The deleted names, as many as fit, on the page of the one picked.
    const bool picking = zone == Zone::Deleted;
    const int per = players_page::kListRows, count = static_cast<int>(v.deleted.size()), first = picking ? v.focus / per * per : 0;
    for (int i = 0; i < per; ++i) {
        const int at2 = first + i;
        const bool here = picking && at2 == v.focus;
        Words("ppd" + N(i), 19, 193 + 58 * i, w - 38, 56.7f, here ? "prow t-lit ca" : "t-white ca", list && at2 < count ? v.deleted[static_cast<size_t>(at2)] : "");
    }
    std::string foot;
    if (list) foot = !v.mayRename ? "Player " + std::to_string(front_end::PickerPort() + 1) + " can bring one back." : !picking ? "A: choose one to bring back." : count > per ? std::to_string(first / per + 1) + " / " + std::to_string((count + per - 1) / per) + "   A: bring it back." : "A: bring it back.   B: done.";
    Words("ppq", 19, 690, w - 38, 47, "t-soft ca", foot);
}
int g_zone[2] = {-1, -1}; // (what Check checks)
void Draw(uint32_t joined) {
    const front_end::PlayersView v = front_end::PlayersNow(g_tv);
    const front_end_layout::PlayersPage at = front_end_layout::PlayersFor(g_shape);
    front_end::SetPlayersColumns(static_cast<uint32_t>(at.columns));
    g_zone[g_tv % 2] = v.open ? v.onDeleted && v.zone == static_cast<int>(Zone::Names) ? 6 : v.zone : -1;
    PlaceJoin();
    PlaceFrame(at.reach);
    if (!v.open || static_cast<int>(v.columns) != at.columns) return; // (the window just took another shape: the next frame's)
    SetText("title", "Players (" + std::to_string(v.names) + ")");
    uint32_t shown = 0;
    int mores = 0;
    for (int i = 0; i < kCards; ++i) {
        const std::string n = N(static_cast<uint32_t>(i)), id = "yc" + n;
        const bool here = i < static_cast<int>(v.cards.size());
        const front_end::PlayersView::Card c = here ? v.cards[static_cast<size_t>(i)] : front_end::PlayersView::Card{};
        const front_end_layout::Rect r = front_end_layout::PlayerCard(at, here ? i : 0);
        who::Draw("pf", static_cast<uint32_t>(i), {r.x + 2, r.y + 2, r.w - 4, r.h - 4}, c.on, 0, here && c.on != 0, "pk", "pfm", 12, mores);
        shown |= c.on;
        const int many = std::popcount(c.on);
        SetClasses(id, !here ? std::string("pcard glass hide") : many == 1 ? "pcard pl lit p" + std::to_string(std::countr_zero(c.on) + 1) : many > 1 ? "pcard glass many" : c.deleted > 0 ? "pcard opt" : "pcard glass");
        if (!here) continue;
        SetBox(id, r.x, r.y, r.w, r.h);
        SeatTag("yct" + n, c.seat, r.w - 50, r.h - 30);
        const char* const lit = many > 0 ? "t-lit" : c.deleted > 0 ? "t-dim" : "t-white";
        if (c.deleted > 0) {
            Icon("yci" + n, -1);
            Words("ycn" + n, 8, r.h / 2 - 2, r.w - 20, 56.7f, std::string(lit) + " ca", "Deleted (" + std::to_string(c.deleted) + ")");
            Words("ycv" + n, 0, 0, 10, 10, "", "");
            continue;
        }
        Icon("yci" + n, c.card);
        const int x = c.card < 0 ? 18 : 104;
        const std::string vr = VrText(c.id);
        Words("ycn" + n, x, r.h / 2 - 15, r.w - x - 8, 52, lit, c.name);
        Words("ycv" + n, x, r.h / 2 + 24, std::min(r.w - 104 - 92, 134), 39.7f, "t-soft", vr.empty() ? "" : vr + " VR");
    }
    who::EndMores("pfm", mores);
    for (uint32_t p = 0; p < 12; ++p) if ((shown >> p & 1u) == 0) SetClass("pk" + N(p), "hide", true);
    SetClass("pal0", "hide", v.page == 0);
    SetClass("pal1", "hide", v.page + 1 >= v.pages);
    SetBox("pal0", at.arrowL - 36, at.arrowY - 61);
    SetBox("pal1", at.arrowR - 36, at.arrowY - 61);
    Words("ppg", (at.x + at.CardsRight()) / 2 - 100, 876, 200, 53, "t-white ca", v.pages > 1 ? std::to_string(v.page + 1) + " / " + std::to_string(v.pages) : "");
    Words("pnone", at.x, 400, at.CardsRight() - at.x, 75, "t-white ca", v.cards.empty() ? "No names yet.  Make one on Join." : "");
    DrawPanel(v, at);
    // A rename: Join's keyboard and that player's pointer, on their TV only.
    const bool keys = v.by >= 0 && v.zone == static_cast<int>(Zone::Keys);
    DrawKeyboard(joined);
    if (!keys) SetClass("kb", "hide", true);
    SetClass("pointers", "hide", !keys);
    if (keys) {
        const front_end::KeyboardView kb = front_end::KeyboardOf(static_cast<uint32_t>(v.by));
        SetText("kbhead", "Rename " + v.name);
        SetProp("kbname", "border-color", HexRgb(kColours[v.by][0], kColours[v.by][1], kColours[v.by][2]));
        SetClasses("kbtag", "tag p" + std::to_string(v.by + 1));
        SetText("kbtag", "P" + std::to_string(v.by + 1));
        SetText("kbtyped", kb.text);
        SetClasses("kbtyped", kb.refused ? "t-red" : "t-white");
        FitText("kbtyped", 296, 58);
        SetBox("kbcaret", 103 + (kb.text.empty() ? 0 : TextWidth("kbtyped")), 9);
        SetClass("kbcaret", "hide", std::fmod(NowFrames(), 60.0f) >= 35.0f);
    }
    std::string band = v.news;
    if (band.empty()) band = v.twoTvs ? "B: cursor off.  " + ButtonNames(front_end::Joined(), PAD_BUTTON_Y, "Y") + ": other TV." : "B: cursor off.";
    SetText("band", band);
    FitBand(at.reach);
}
// The text and click checks, once a TV for each of its states (cards, buttons, delete, keyboard, deleted names).
void Check() {
    static int s_zone[2] = {-1, -1};
    static uint32_t s_frames[2] = {}, s_checked[2] = {};
    const uint32_t tv = g_tv % 2;
    const int zone = front_end::PlayersShown() ? g_zone[tv] : -1;
    s_frames[tv] = zone == s_zone[tv] ? s_frames[tv] + 1 : 0;
    s_zone[tv] = zone;
    if (zone < 0 || s_frames[tv] != 6 || (s_checked[tv] >> zone & 1u) != 0) return;
    s_checked[tv] |= 1u << zone;
    static const char* const kStates[7] = {"players (off)", "players", "players (buttons)", "players (delete)", "players (keyboard)", "players (deleted)", "players (deleted card)"};
    CheckTextFits(kStates[zone]);
    if (tv == 0 && zone == static_cast<int>(Zone::Names)) CheckClicks("players");
}
} // namespace players

void DrawLobby(uint32_t joined, uint32_t count) {
    char text[96];
    std::snprintf(text, sizeof(text), "%s (%uP)", front_end::LinkHint().empty() ? "Multiplayer" : "Online", count);
    const bool players = front_end::PlayersShown();
    SetClass("page", "players", players);
    SetClass("kbname", "hide", !players);
    if (!players) SetText("kbhead", "Type your name");
    if (players) return players::Draw(joined);
    SetClass("pointers", "hide", false);
    SetText("title", front_end::RulesOpen() ? std::string("Rules") : std::string(text));
    DrawJoinBoxes(joined);
    DrawNames(joined);
    DrawKeyboard(joined);
    const std::array<uint32_t, 5> rules = front_end::Rules(); // class, CPU, items, races, courses
    const uint32_t picked[8] = {front_end::Mode(), rules[0], rules[1], rules[2], rules[4], 0, 0, front_end::Tvs() >= 2 ? 1u : 0u};
    const uint32_t focus = front_end::Focus();
    const bool battle = front_end::Mode() >= 2;
    // The rows shown, packed from the top (battle: no Class or Cup twist; its Courses row the arenas).
    const front_end_layout::Rules at = front_end_layout::RulesFor(g_shape);
    PlaceJoin();
    PlaceFrame(front_end::RulesOpen() ? at.reach : front_end::g_join.reach);
    uint32_t slot = 0;
    for (uint32_t r = 0; r < kRowCount; ++r) {
        const bool shown = front_end_layout::RuleRowShown(static_cast<int>(r), battle);
        const int y = kRowY + static_cast<int>(slot) * kRowPitch;
        SetClass("lp" + N(r), "hide", !shown);
        SetBox("lp" + N(r), at.labelX, y, at.labelW, kRowH);
        SetClasses("lab" + N(r), r == focus ? "t-focus" : "t-dim");
        SetClass("ul" + N(r), "hide", !shown);
        SetBox("ul" + N(r), at.labelX + at.labelW, y + 63, at.lineW, 3);
        SetText("lab" + N(r), r == kRowRaces && battle ? "Battles" : r == 4 && battle ? "Arenas" : kRowNames[r]);
        uint32_t column = 0;
        for (uint32_t k = 0; k < 4 && kRowOptions[r][k] != nullptr; ++k) {
            const std::string id = "o" + N(r * 8 + k);
            const bool grown = shown && r == focus && k == picked[r];
            SetClasses(id, std::string(k == picked[r] ? "row-opt opt picked t-white" : "row-opt opt t-grey") + (grown ? " grown" : "") +
                               (shown ? "" : " hide"));
            if (!shown) continue;
            const int x = at.optX + static_cast<int>(column++) * at.pitch;
            // (the focused pick grown about its centre as the game's)
            if (grown) SetBox(id, x - at.grow, y - 8, at.optW + 2 * at.grow, kRowGrownH);
            else SetBox(id, x, y, at.optW, kRowH);
            FitText(id, grown ? at.optW + 2 * at.grow - 20 : at.optW - 16, grown ? 64.2f : 50.0f);
        }
        if (r == kRowRaces || r == kRowTwist) {
            const std::string id = r == kRowRaces ? "races" : "twistv";
            SetClass(id, "hide", !shown);
            SetClass("rl" + N(r), "hide", !shown);
            SetClass("rr" + N(r), "hide", !shown);
            SetClass(id, "grown", focus == r);
            if (focus == r) SetBox(id, at.racesX - at.grow, y - 8, at.racesW + 2 * at.grow, kRowGrownH);
            else SetBox(id, at.racesX, y, at.racesW, kRowH);
            SetBox("rl" + N(r), at.arrowL, y + 8);
            SetBox("rr" + N(r), at.arrowR, y + 8);
        }
        slot += shown ? 1 : 0;
    }
    const uint32_t races = front_end::RaceCount();
    std::snprintf(text, sizeof(text), "%s: %u", battle ? "Battles" : "Races", races);
    SetText("races", text);
    SetText("twistv", TwistRowName(front_end::TwistRule()));
    SetClasses("start", std::string(focus == kRowStart ? "okb t-ok" : "rvb t-revise") + (count < front_end::FewestHere() ? " off" : ""));
    SetBox("start", at.okX, front_end_layout::OkTop(static_cast<int>(slot)), at.okW, kOkH);
    // Join: last time's rules in two lines, Go and Change rules, the frame on the one picked.
    const bool open = front_end::RulesOpen();
    SetClass("page", "rules", open);
    SetClass("page", "join", !open);
    if (!open) {
        if (battle) std::snprintf(text, sizeof(text), "%s", kRowOptions[0][front_end::Mode() % 4]);
        else std::snprintf(text, sizeof(text), "%s,  %s", kRowOptions[0][front_end::Mode() % 4], kRowOptions[1][rules[0] % 4]);
        SetText("rsum1", text);
        std::string more = rules[1] == 3 ? std::string("No CPUs") : std::string(kRowOptions[2][rules[1] % 4]) + " CPUs";
        more += rules[2] == 3 ? ",  no items" : std::string(",  ") + kRowOptions[3][rules[2] % 4] + " items";
        if (const uint32_t t = front_end::TwistRule(); !battle && t != 0) more += t == 1 ? std::string(",  random twist") : std::string(",  ") + TwistRowName(t);
        SetText("rsum2", more);
        more = std::to_string(races) + (battle ? (races == 1 ? " battle" : " battles") : (races == 1 ? " race" : " races"));
        if (battle) more += rules[4] == 0 ? ",  arenas voted" : rules[4] == 2 ? ",  arenas in order" : ",  random arenas";
        else more += rules[4] == 0 ? ",  courses voted" : rules[4] == 1 ? ",  random courses" : ",  courses in order";
        more += front_end::Tvs() >= 2 ? ",  two TVs" : ",  one TV";
        SetText("rsum3", more);
        FitText("rsum1", front_end::g_join.sumW, 75.6f);
        FitText("rsum2", front_end::g_join.sumW, 40.0f);
        FitText("rsum3", front_end::g_join.sumW, 40.0f);
        // (as the game's OK and Revise: the focused one the lit plate, the other dark with its text dim)
        // Lit while player 1's pointer is on it (Go and Change rules are player 1's).
        const int target = front_end::PointerTarget(front_end::PickerPort());
        const bool goFocus = target == front_end::kPointGo;
        SetClasses("go", std::string(goFocus ? "okb t-ok" : "rvb t-revise") + (count < front_end::FewestHere() ? " off" : ""));
        SetClasses("rulesbtn", target == front_end::kPointRules ? "okb t-ok" : "rvb t-revise");
        SetClasses("playersbtn", target == front_end::kPointPlayers ? "okb t-ok" : "rvb t-revise");
        // (Their words in the middle at any height: the lit plate's edges are 6 dp, the dark one's 3.)
        const uint32_t ends = front_end::JoinEnds();
        SetClasses("endbtn", std::string(target == front_end::kPointEnd ? "okb t-ok" : "rvb t-revise") + (ends == 0 ? " hide" : ""));
        SetText("endw", ends == 2 ? "End the night" : "End cup");
        const auto middle = [](const char* id, int h, bool lit) { SetProp(id, "line-height", std::to_string(h - (lit ? 12 : 6)) + "dp"); };
        middle("go", front_end::g_join.go.h, goFocus);
        middle("rulesbtn", front_end::g_join.rules.h, target == front_end::kPointRules);
        middle("playersbtn", front_end::g_join.players.h, target == front_end::kPointPlayers);
        if (ends != 0) middle("endbtn", front_end::g_join.end.h, target == front_end::kPointEnd);
        SetClass("jfr", "hide", true);
        const std::string link = front_end::LinkHint(), hint = link.empty() ? front_end::CupHint() : link;
        std::string band = hint.empty() ? "A: join." : "A: join.  " + hint;
        if (front_end::Refused()) {
            band = "2 players or more to start.";
        } else if (const uint32_t naming = front_end::Naming(); naming != 0) {
            band = link;
            for (uint32_t p = 0; p < 12; ++p) {
                if (front_end::KeyboardOf(p).refused) band = "P" + N(p + 1) + ": that name is taken.";
            }
            if (front_end::NamingRefused()) {
                band = "Waiting for a name:";
                int shown = 0;
                for (uint32_t p = 0; p < 12; ++p) {
                    if ((naming >> p & 1u) != 0 && ++shown <= 5) band += (shown > 1 ? ", P" : " P") + N(p + 1);
                }
                if (shown > 5) band += " and more";
            }
        }
        if (const int on = front_end::LeadersPointerOn(); on >= 0 && !front_end::Refused() && !front_end::NamingRefused()) {
            band = ButtonName(front_end::PickerPort() % 12, PAD_BUTTON_A, "A") + ": P" + N(static_cast<uint32_t>(on) + 1) + " leaves.";
        }
        SetText("band", band);
        FitBand(front_end::g_join.reach);
        return;
    }
    // The band: what the focused pick's word doesn't say (kRowHelp), or why it can't start.
    std::string help;
    if (focus == kRowTwist) help = front_end::TwistRule() == 0 ? "No coins: only the race points count." : front_end::TwistRule() == 1 ? "Each cup pays coins for one thing, picked at random." : kTwists[(front_end::TwistRule() - 2) % 5].rule;
    else if (focus < kRowCount && kRowHelp[focus][picked[focus] % 4] != nullptr) help = kRowHelp[focus][picked[focus] % 4];
    if (battle && focus == kRowCpu) help = picked[kRowCpu] % 4 == 3 ? "" : kBattleCpuHelp;
    if (battle && focus == 4) help = picked[4] == 0 ? "Everyone votes for each arena." : picked[4] == 2 ? "The arenas, in order." : "";
    if (const std::string note = front_end::CupRuleNote(focus); !note.empty()) help = focus == kRowTwist ? note + "  " + help : note;
    SetText("band", front_end::Refused() ? "2 players or more to start." : help);
    FitBand(at.reach);
}

// A font size that fits: the text's width at its base size (dp) within `room` dp, else smaller (measured each frame;
// settles in a frame or two).
void FitText(const std::string& id, int room, float base) {
    Rml::Element* e = Find(id);
    if (e == nullptr || !e->IsVisible()) return;
    const float scale = aurora::rmlui::get_ui_scale() > 0.0f ? aurora::rmlui::get_ui_scale() : 1.0f;
    // (Measured once a text, room and size: settled, the same ask is skipped; the measure is the costly part.)
    char ask[64];
    std::snprintf(ask, sizeof(ask), "|%d|%.2f|%.4f", room, base, scale);
    const Rml::String key = e->GetInnerRML() + ask;
    if (e->GetAttribute<Rml::String>("data-fit", "") == key) return;
    const float now = e->GetComputedValues().font_size();
    const int width = Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML());
    if (width <= 0 || now <= 0.0f) return;
    const float widthDp = static_cast<float>(width) / scale, nowDp = now / scale;
    // (5% spare: the font's outline and the measure's rounding; a text just past its box is drawn from its left edge,
    // no longer centred.)
    const float want = std::min(base, nowDp * static_cast<float>(room) * 0.95f / widthDp);
    if (std::fabs(want - nowDp) > 0.5f) {
        e->SetProperty("font-size", std::to_string(want) + "dp");
    } else {
        e->SetAttribute("data-fit", key);
    }
}

// A text FitText has yet to see: hidden, it isn't measured, and its first drawn frame would have the page's 56.7 dp.
void FirstSize(const std::string& id, float base) {
    if (Rml::Element* e = Find(id); e != nullptr && e->GetLocalProperty("font-size") == nullptr) e->SetProperty("font-size", std::to_string(base) + "dp");
}

// How wide a text is as it stands (dp).
int TextWidth(const std::string& id) {
    Rml::Element* e = Find(id);
    return e == nullptr || !e->IsVisible() ? 0 : static_cast<int>(static_cast<float>(Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML())) / Dp());
}

// A player's panel (doc 106, layout C: the user's pick, Dec 21, 2026): W x H, two players a stack, the player's
// colour plate. Top to bottom: the tag; the model (between the game's arrow panels while choosing a Mii; the vehicle
// step's are beside the vehicle's name, or under it in a narrow panel); the name on the game's colour strip; the vehicle's name a step under it (smaller, the game's lit
// gold, up to two lines: the user, Dec 21, the two names on one level didn't read); the step's control (Classic /
// Modern, stacked in a narrow panel; OK! once done). Name, vehicle and control at the same height in every panel.
// The flat face over the flat vehicle stand in the model's place while it isn't there (loading; models off).
struct RowA {
    int model, modelLeft, modelTop; // the model's size and its box's place in the panel
    int nameRoom, vehicleRoom, driftRoom;
    int okX, okY, okW, okH;         // done: the OK!'s box in the panel
    float text, vehicleText, driftText; // the name's size, the vehicle's, the drift buttons'
    int vehicleX, vehicleY, vehicleW, lineH; // the vehicle's slot (two lines, or one)
    bool oneLine, narrow;           // the vehicle on one line; its name split in two early
};
// The panels' styles (front_end_layout.h Panel): Classic, 16:9's; Tall, bigger, its arrows by the vehicle's name, so
// the kart has the panel's width; Short (4:3, two rows): the vehicle on one line, the drift side by side; Lying
// (32:9, 9 or more): the model at the left, the words at its right.
RowA PlaceStack(const std::string& n, int left, int top, int W, int H, uint32_t stage, bool standing, bool arrows, front_end_layout::Panel style, uint32_t character, uint32_t vehicle) {
    using front_end_layout::Panel;
    SetBox("row" + n, left, top, W, H);
    RowA r{};
    const bool classic = style == Panel::Classic, tall = style == Panel::Tall, brief = style == Panel::Short, lying = style == Panel::Lying;
    const bool narrow = lying || (W < 250 && !brief), big = tall && W >= 340;
    const int pad = brief ? 6 : lying ? 10 : 8, gap = brief ? 4 : 6, nameH = brief ? 38 : big ? 58 : 46, lineH = big ? 40 : lying ? 36 : 32, driftH = brief ? 36 : big ? 48 : 40;
    const int lines = brief ? 1 : 2;
    const int endH = narrow ? 2 * driftH + gap : driftH;
    // The words' column: the panel's width, or at a lying panel's right.
    const int modelW = lying ? W * 52 / 100 : W;
    const int tx = lying ? modelW : pad, tw = lying ? W - modelW - pad : W - 2 * pad;
    const int nameY = H - pad - (nameH + lines * lineH + endH + 2 * gap), vehY = nameY + nameH + gap, endY = vehY + lines * lineH + gap;
    r.text = brief ? 40.0f : big ? 64.0f : narrow && !lying ? 44.0f : 52.0f;
    r.vehicleText = brief ? 30.0f : big ? 42.0f : lying ? 36.0f : narrow ? 30.0f : 34.0f;
    r.vehicleY = vehY;
    r.lineH = lineH;
    r.oneLine = brief;
    r.narrow = narrow;
    SetBox("pnum" + n, left + 6, top + 6, 78, 34);
    SetProp("pnum" + n, "line-height", "30dp");
    SetProp("pnum" + n, "font-size", "36dp");
    SetBox("pwho" + n, left + 90, top + 6, std::max(W - 98, 20), 34); // (their name tag beside it)
    SetBox("who" + n, tx, nameY, tw, nameH);
    SetProp("who" + n, "line-height", std::to_string(nameH) + "dp");
    r.nameRoom = tw - 16;
    // (The arrows by the vehicle's name: its room is what they leave, on every step, so it keeps its size.)
    const int aw = brief ? 24 : 30, beside = lying || (!narrow && !brief) ? aw + 4 : 0;
    r.vehicleX = tx + beside;
    r.vehicleW = tw - 2 * beside;
    r.vehicleRoom = tw - 8 - 2 * beside;
    for (const char* id : {"vn", "vb"}) SetProp(id + n, "line-height", std::to_string(lineH) + "dp");
    if (narrow) {
        SetBox("dc" + n, tx, endY, tw, driftH);
        SetBox("dm" + n, tx, endY + driftH + gap, tw, driftH);
        r.driftRoom = tw - 16;
    } else {
        const int bw = (tw - gap) / 2;
        SetBox("dc" + n, tx, endY, bw, driftH);
        SetBox("dm" + n, tx + bw + gap, endY, bw, driftH);
        r.driftRoom = bw - 16;
    }
    r.driftText = static_cast<float>(driftH) * 0.98f; // (their capitals half the button's height: inside its frame)
    SetProp("dc" + n, "line-height", std::to_string(driftH - 4) + "dp");
    SetProp("dm" + n, "line-height", std::to_string(driftH - 4) + "dp");
    r.okX = tx;
    r.okH = std::max(endH, brief ? 46 : big ? 60 : 56);
    r.okY = std::min(endY, H - r.okH);
    r.okW = tw;
    // The model: the game's texture is a square with wide empty sides; a kart takes about 56% of its width and 51-91%
    // of its height, a standing driver about 30% and 40-91%. Its feet over the name strip.
    const int areaTop = brief || lying ? 42 : 44, feet = lying ? H - 14 : nameY - 6, areaH = feet - areaTop;
    const int mw = lying ? modelW - 2 * pad : W - 2 * pad, mx = lying ? modelW / 2 : W / 2;
    // (The arrows round the figure: always in a short panel; in the others only while choosing a Mii.)
    const bool round = brief || stage == 0;
    const int ah = std::min(84, areaH * 6 / 10), room = arrows && round ? mw - 2 * aw - 8 : mw;
    if (round) {
        SetBox("al" + n, pad, areaTop + (areaH - ah) / 2, aw, ah);
        SetBox("ar" + n, pad + mw - aw, areaTop + (areaH - ah) / 2, aw, ah);
    } else if (narrow && !lying) { // (under the vehicle's name, where the drift comes next: no room beside it)
        const int plate = std::min((tw - gap) / 2, 46);
        SetBox("al" + n, tx, endY, plate, driftH + 16);
        SetBox("ar" + n, tx + tw - plate, endY, plate, driftH + 16);
    } else {
        SetBox("al" + n, tx, vehY, aw, 2 * lineH);
        SetBox("ar" + n, tx + tw - aw, vehY, aw, 2 * lineH);
    }
    // (At most 520: the model's texture is drawn no larger than about twice its size in the tallest panels. A kart's
    // wheels and wings pass its 56% on some: 72% kept inside the panel.)
    // (One size on every step (the user, Dec 22 and 23): the kart's, the panel's width or the height the tallest take, so
    // no head is on the name tag; a standing character as big as they will be on it. A few taller still are drawn smaller
    // to fit: front_end_layout.h TallPercent.)
    const int most = classic ? 520 : 660, wide = lying ? 62 : 72;
    const int kart = std::min({most, mw * 100 / wide, areaH * 100 / front_end_layout::kTallPercent});
    // (Standing: their size on any vehicle but the Booster Seat, so it is one size whichever they had.)
    int s = std::min(kart, areaH * 100 / front_end_layout::TallPercent(character, standing ? vehicle % 3 : vehicle));
    if (standing) s = s * front_end_layout::StandingPercent(vehicle % 3) / 100;
    // (The figure centred in its area: in a tall panel the room above it shared, its feet no lower than the name. A
    // standing character's feet, 82% down their picture, where a kart's wheels are, 91% down its own.)
    const int floor = std::min(feet, areaTop + (areaH + kart * 48 / 100) / 2);
    r.model = s;
    r.modelLeft = mx - s / 2;
    r.modelTop = floor - s * (standing ? 82 : 91) / 100;
    // The flat pictures: the face, from the vehicle step over the flat vehicle.
    const int rideW = std::min(140, room), rideH = rideW * 46 / 88;
    const int face = std::min({84, room, standing ? areaH : areaH - rideH + 10});
    SetBox("ride" + n, mx - rideW / 2, floor - rideH, rideW, rideH);
    SetBox("face" + n, mx - face / 2, standing ? areaTop + (areaH - face) / 2 : floor - (rideH + face - 10), face, face);
    return r;
}

// A small panel (the other TV's players when they are many, or under the cards): the driver and the name, no more.
RowA PlaceSmall(const std::string& n, int left, int top, int W, int H, bool standing, uint32_t character, uint32_t vehicle) {
    RowA r{};
    SetBox("row" + n, left, top, W, H);
    SetBox("pnum" + n, left + 4, top + 4, 60, 28);
    SetProp("pnum" + n, "line-height", "26dp");
    SetProp("pnum" + n, "font-size", "30dp");
    const int nameH = 32, nameY = H - 4 - nameH, areaTop = 8, areaH = nameY - 2 - areaTop;
    SetBox("who" + n, 4, nameY, W - 8, nameH);
    SetProp("who" + n, "line-height", std::to_string(nameH) + "dp");
    r.text = 34.0f;
    r.nameRoom = W - 20;
    const int kart = std::min((W - 8) * 100 / 72, areaH * 100 / front_end_layout::kTallPercent);
    int s = std::min(kart, areaH * 100 / front_end_layout::TallPercent(character, standing ? vehicle % 3 : vehicle));
    if (standing) s = s * front_end_layout::StandingPercent(vehicle % 3) / 100;
    r.model = s;
    r.modelLeft = W / 2 - s / 2;
    r.modelTop = nameY - 2 - s * (standing ? 82 : 91) / 100;
    r.okX = 4;
    r.okW = W - 8;
    r.okH = nameH;
    r.okY = nameY - nameH;
    const int face = std::min(64, areaH), rideW = std::min(90, W - 8), rideH = rideW * 46 / 88;
    SetBox("ride" + n, W / 2 - rideW / 2, nameY - 2 - rideH, rideW, rideH);
    SetBox("face" + n, W / 2 - face / 2, nameY - 2 - face, face, face);
    return r;
}

// 2 to 4 players (doc 119, the user's pick A): the panel's other pieces round the 12 vehicles and the bars, which are drawn
// over it (DrawGarage).
RowA PlaceGarage(const std::string& n, int left, int top, int W, int H, bool standing, uint32_t character, uint32_t vehicle) {
    const front_end_layout::Garage g = front_end_layout::GarageFor(W, H);
    SetBox("row" + n, left, top, W, H);
    SetBox("pnum" + n, left + 6, top + 6, 78, 34);
    SetProp("pnum" + n, "line-height", "30dp");
    SetProp("pnum" + n, "font-size", "36dp");
    SetBox("pwho" + n, left + 90, top + 6, std::max(W - 98, 20), 34);
    const auto high = [&](const char* id, int h) { SetProp(id + n, "line-height", std::to_string(h) + "dp"); };
    RowA r{};
    SetBox("who" + n, g.name.x, g.name.y, g.name.w, g.name.h);
    high("who", g.name.h);
    r.text = g.nameText;
    r.nameRoom = g.name.w - 16;
    r.vehicleText = g.vehicleText;
    r.vehicleX = g.vehicle.x;
    r.vehicleY = g.vehicle.y;
    r.vehicleW = g.vehicle.w;
    r.lineH = g.vehicle.h;
    r.vehicleRoom = g.vehicle.w - 8;
    r.oneLine = true;
    high("vn", g.vehicle.h);
    const int bw = (g.drift.w - g.gap) / 2;
    SetBox("dc" + n, g.drift.x, g.drift.y, bw, g.drift.h);
    SetBox("dm" + n, g.drift.x + bw + g.gap, g.drift.y, g.drift.w - bw - g.gap, g.drift.h);
    high("dc", g.drift.h - 4);
    high("dm", g.drift.h - 4);
    r.driftRoom = bw - 16;
    r.driftText = static_cast<float>(g.drift.h) * 0.98f;
    r.okX = g.drift.x;
    r.okH = g.drift.h + 14; // (over the buttons' place, a little into the space round it)
    r.okY = g.drift.y - 7;
    r.okW = g.drift.w;
    // The model, as PlaceStack: a kart's height 57% of its picture, its width 72%; its feet over the name.
    const int floor = g.model.Bottom(), mx = g.model.x + g.model.w / 2;
    const int kart = std::min({660, g.model.w * 100 / 72, g.model.h * 100 / front_end_layout::kTallPercent});
    int s = std::min(kart, g.model.h * 100 / front_end_layout::TallPercent(character, standing ? vehicle % 3 : vehicle));
    if (standing) s = s * front_end_layout::StandingPercent(vehicle % 3) / 100;
    r.model = s;
    r.modelLeft = mx - s / 2;
    r.modelTop = floor - s * (standing ? 82 : 91) / 100;
    const int aw = 30, ah = std::min(84, g.model.h * 6 / 10); // (the arrows: a Mii being chosen)
    SetBox("al" + n, g.model.x, g.model.y + (g.model.h - ah) / 2, aw, ah);
    SetBox("ar" + n, g.model.Right() - aw, g.model.y + (g.model.h - ah) / 2, aw, ah);
    const int rideW = std::min(140, g.model.w), rideH = rideW * 46 / 88;
    const int face = std::min({84, g.model.w, standing ? g.model.h : g.model.h - rideH + 10});
    SetBox("ride" + n, mx - rideW / 2, floor - rideH, rideW, rideH);
    SetBox("face" + n, mx - face / 2, standing ? floor - face : floor - (rideH + face - 10), face, face);
    return r;
}
// The game's table for the bars, read off the player's disc once.
const vehicle_stats::Table& StatsTable() {
    static const vehicle_stats::Table s_table = [] {
        const vehicle_stats::Table t = vehicle_stats::Read(front_end_art::ReadFile("/Scene/UI/MenuMulti.szs", "parameter/machine_para.bin"));
        RT_LOGF("front-end", "front end: the vehicles' numbers %s%c", t.read ? "read" : "not found: no bars", 10);
        return t;
    }();
    return s_table;
}
// The 12 vehicles and the bars of the `k`th panel shown (player `p`'s), over it. A page's pieces are made the first time 2
// to 4 play, so with more nothing is there to walk.
void DrawGarage(int k, uint32_t p, const front_end_layout::Rect& panel, bool far) {
    if (Rml::Element* all = Find("gars"); all != nullptr && !all->HasChildNodes()) {
        std::string r;
        for (int i = 0; i < front_end_layout::kGaragePlayers; ++i) {
            r += "<div class=\"garage hide\" id=\"gar" + N(i) + "\">";
            for (int v = 0; v < front_end_layout::kGarageSlots; ++v) r += "<div class=\"gcell\" id=\"gv" + N(i * 12 + v) + "\"><img id=\"gi" + N(i * 12 + v) + "\" src=\"\"/></div>";
            for (int b = 0; b < front_end_layout::kGarageBars; ++b) {
                const std::string id = N(i * 12 + b);
                r += "<div class=\"gbar\" id=\"gb" + id + "\"><div class=\"gshadow\" id=\"gs" + id + "\"></div><div class=\"gframe\" id=\"gp" + id + "\"></div><div class=\"ggroove\" id=\"gg" + id + "\"></div>" +
                     "<div class=\"gline\" id=\"gf" + id + "\"></div><div class=\"gword t-white\" id=\"gw" + id + "\">" + vehicle_stats::kNames[static_cast<size_t>(b)] + "</div></div>";
            }
            r += "</div>";
        }
        all->SetInnerRML(r);
    }
    const front_end_layout::Garage g = front_end_layout::GarageFor(panel.w, panel.h);
    const std::string n = N(static_cast<uint32_t>(k)), colour = " p" + N(p + 1);
    if (g_tv == 0) g_garagePort[static_cast<size_t>(k)] = p;
    SetClasses("gar" + n, far ? "garage far" : "garage");
    SetBox("gar" + n, panel.x, panel.y, panel.w, panel.h);
    const uint32_t stage = front_end::StageOf(p), slot = front_end::SlotOf(p);
    const bool two = front_end::TwoVehicles();
    for (int v = 0; v < front_end_layout::kGarageSlots; ++v) {
        const std::string id = N(static_cast<uint32_t>(k * 12 + v));
        const bool here = !two || v % 6 == 0, picked = here && stage >= 1 && static_cast<uint32_t>(v) == slot;
        SetClasses("gv" + id, !here ? "gcell hide" : picked ? "gcell pl lit" + colour : stage == 1 ? "gcell on" : "gcell");
        if (!here) continue;
        const front_end_layout::Rect c = front_end_layout::GarageCell(g, v, two);
        SetBox("gv" + id, c.x, c.y, c.w, c.h);
        SetSrc("gi" + id, VehicleArt(front_end::VehicleAt(p, static_cast<uint32_t>(v))));
        // (The pictures are 88 x 46: as large as the cell takes, inside its frame, 3 dp on the picked one, 2 on the rest.)
        const int border = picked ? 3 : 2, w = std::min({c.w - 10, (c.h - 6) * 88 / 46, 176}), h = w * 46 / 88;
        SetBox("gi" + id, (c.w - w) / 2 - border, (c.h - h) / 2 - border, w, h);
    }
    const vehicle_stats::Table& table = StatsTable();
    const auto bars = vehicle_stats::Bars(table, front_end::StatsCharacter(p), front_end::VehicleOf(p));
    const front_end_layout::StatRow row = front_end_layout::StatRowFor(g.statSize);
    for (int b = 0; b < front_end_layout::kGarageBars; ++b) {
        const std::string id = N(static_cast<uint32_t>(k * 12 + b));
        SetClass("gb" + id, "hide", !table.read);
        const front_end_layout::Rect c = front_end_layout::GarageBar(g, b);
        // (The word's line is taller than its capitals: the row's box starts a little higher.)
        const int lift = static_cast<int>(std::ceil(6.0f * g.statSize)) + 1, plate = lift + row.plateY;
        SetBox("gb" + id, c.x, c.y - lift, c.w + 8, c.h + lift);
        char text[64];
        const auto dp = [&](float v) { return std::snprintf(text, sizeof(text), "%.2fdp", v), std::string(text); };
        // (The corners, 7 texels: up to 14 wide and 28% of the plate tall.)
        const float across = std::min(14.0f, static_cast<float>(row.plateH) * 0.6f) / 7.0f, down = static_cast<float>(row.plateH) / 25.0f;
        for (const char* piece : {"gs", "gp"}) {
            SetProp(piece + id, "top", std::to_string(piece[1] == 's' ? plate + row.shadow : plate) + "dp");
            SetProp(piece + id, "width", dp(static_cast<float>(c.w) / across));
            std::snprintf(text, sizeof(text), "scale(%.4f, %.4f)", across, down);
            SetProp(piece + id, "transform", text);
        }
        const int groove = c.w - 2 * row.inset;
        SetBox("gg" + id, row.inset, plate + row.grooveY, groove, row.grooveH);
        SetClasses("gf" + id, "gline" + colour);
        SetProp("gf" + id, "left", std::to_string(row.inset) + "dp");
        SetProp("gf" + id, "top", std::to_string(plate + row.grooveY) + "dp");
        SetProp("gf" + id, "height", std::to_string(row.grooveH) + "dp");
        SetProp("gf" + id, "width", dp(static_cast<float>(groove) * std::clamp(bars[static_cast<size_t>(b)], 0.0f, 1.0f)));
        // (Its letters a pixel up, clear of the line: the line's end shows under every letter, a "g" too.)
        SetBox("gw" + id, 2, 0, c.w + 4, row.cap + 2 * lift - 2);
        SetProp("gw" + id, "line-height", std::to_string(row.cap + 2 * lift - 2) + "dp");
        FitText("gw" + id, c.w, 50.0f * g.statSize);
    }
}

// The title, the band and the Back button at this window's shape (doc 113): out where the page's own pieces reach.
// (While a page goes out its words stay where they were.)
void PlaceFrame(int reach) {
    const front_end_layout::Frame f = front_end_layout::FrameFor(g_shape, reach);
    SetBox("back", f.back, 940);
    SetBox("back-shadow", f.back + 2, 946);
    if (TextFrozen("title")) return;
    SetProp("title", "left", std::to_string(f.title) + "dp");
    SetProp("band", "right", std::to_string(1920 - f.bandRight) + "dp");
    // (4:3: the game's top band rises 520 dp in; the title ends before it.)
    FitText("title", g_shape.kind == front_end_layout::Kind::Narrow ? 500 : 10000, 64.2f);
}
// The band's words: at 16:9 always their own size; elsewhere what fits beside the Back button and the game's curve
// (its lower band drops about a third of the way across).
void FitBand(int reach, int exactRoom) {
    const front_end_layout::Frame f = front_end_layout::FrameFor(g_shape, reach);
    FitText("band", g_shape.exact ? exactRoom : f.bandRight - std::max(f.back + 330, g_shape.left + g_shape.width * 325 / 1000), 56.7f);
}

// A vehicle's name as two lines (a narrow panel's: at the space nearest the middle), or one.
std::pair<std::string, std::string> TwoLines(const std::string& name, bool narrow) {
    if (name.size() <= (narrow ? 10u : 14u)) return {name, ""};
    size_t best = std::string::npos;
    for (size_t i = name.find(' '); i != std::string::npos; i = name.find(' ', i + 1)) {
        if (best == std::string::npos || std::abs(static_cast<int>(i) * 2 - static_cast<int>(name.size())) <
                                             std::abs(static_cast<int>(best) * 2 - static_cast<int>(name.size()))) best = i;
    }
    if (best == std::string::npos) return {name, ""};
    return {name.substr(0, best), name.substr(best + 1)};
}

// MKW_FRONT_END_CARDS's grid: 2 rows of 12 small cards (the cursor follows: front_end::SetCardColumns).
constexpr int kGridCols = 12, kMiniPitchX = 112, kMiniPitchY = 120;
// Doc 106 (layout C): the 6 x 4 grid between the panels, the Mii outfit cards a fifth row, three cells wide each; at
// 4:3 two rows of 12 (Double Dash's pairs) with an outfit at each one's end (front_end_layout.h).
Box4 CardCell(uint32_t i, bool cards, int gridLeft, const front_end_layout::Chars& layout) {
    if (!cards) {
        const front_end_layout::Rect r = front_end_layout::CardRect(layout, layout.columns >= 12 ? front_end::CardPlace(i, 12) : i);
        return {r.x, r.y, r.w, r.h};
    }
    const uint32_t place = front_end::CardPlace(i, kGridCols); // (Double Dash's pairs in columns)
    return {gridLeft + static_cast<int>(place % kGridCols) * kMiniPitchX, 146 + static_cast<int>(place / kGridCols) * kMiniPitchY, 104, 112};
}

// A tall card (MKW_FRONT_END_CARDS): everything on its centre line, top to bottom: the name, the driver (as large as
// the card allows: the game's texture has wide empty sides, so its box may pass the card's edges), the vehicle's
// picture between its arrows, its name, the drift plate between its arrows. A shelf card (the other TV's): the name,
// the driver, the vehicle's name. Returns the driver's box (page coordinates).
Box4 PlaceCard(const std::string& n, const Box4& b, bool shelf, int border) {
    SetBox("row" + n, b.x, b.y, b.w, b.h);
    // (The pieces are placed inside the card's border: its box is the border's outside, its pieces start inside it,
    // so centred on the inside's width, w, they are centred on the card as drawn.)
    const int w = b.w - 2 * border, h = b.h - 2 * border;
    const auto centre = [&](const char* piece, int top, int height) {
        SetBox(piece + n, 8, top, w - 16, height);
        if (Rml::Element* e = Find(piece + n)) e->SetProperty("text-align", "center");
    };
    if (shelf) {
        centre("who", 40, 50);
        centre("vn", h - 48, 40);
        const int top = 92, bottom = h - 52, s = std::max(48, std::min(bottom - top, w * 8 / 5));
        return {b.x + border + w / 2 - s / 2, b.y + border + bottom - s, s, s};
    }
    constexpr int kPlateW = 150, kPlateH = 44, kArrowW = 34, kArrowH = 28, kRideW = 132, kRideH = 69;
    const int plateTop = h - 14 - kPlateH;
    SetBox("db" + n, w / 2 - kPlateW / 2, plateTop);
    SetBox("dl" + n, w / 2 - kPlateW / 2 - 4 - kArrowW, plateTop + (kPlateH - kArrowH) / 2);
    SetBox("dr" + n, w / 2 + kPlateW / 2 + 4, plateTop + (kPlateH - kArrowH) / 2);
    const int nameTop = plateTop - 8 - 40;
    centre("vn", nameTop, 40);
    const int rideTop = nameTop - 4 - kRideH;
    SetBox("ride" + n, w / 2 - kRideW / 2, rideTop, kRideW, kRideH);
    centre("veh", rideTop + (kRideH - 57) / 2, 57);
    if (Rml::Element* e = Find("veh" + n)) e->SetProperty("font-size", "45.3dp");
    SetBox("vl" + n, w / 2 - kRideW / 2 - 6 - kArrowW, rideTop + (kRideH - kArrowH) / 2);
    SetBox("vr" + n, w / 2 + kRideW / 2 + 6, rideTop + (kRideH - kArrowH) / 2);
    centre("who", 44, 60);
    const int top = 106, bottom = rideTop - 6, s = std::max(64, std::min({bottom - top, w * 2, 600}));
    return {b.x + border + w / 2 - s / 2, b.y + border + bottom - s, s, s};
}

void DrawChars(uint32_t joined) {
    SetText("title", "Characters &amp; Vehicles");
    // Two TVs, each its own page (g_perTv): this TV's players in the rows, in port order from the top left; the
    // other TV's as chips in the title bar.
    uint32_t own = joined;
    if (g_perTv) {
        own = 0;
        for (uint32_t p = 0; p < 12; ++p) {
            if ((joined >> p & 1u) != 0 && front_end::Tv(p) == g_tv) own |= 1u << p;
        }
    }
    // Two TVs: this TV's players down the left, the other TV's down the right (dimmed) (the user's pick, Dec 19);
    // MKW_FRONT_END_TV_LAYOUT=chips: this TV's on both sides, the other TV's as chips in the title bar.
    static const bool sidesOn = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_TV_LAYOUT");
        return v == nullptr || std::strcmp(v, "chips") != 0;
    }();
    const bool sides = g_perTv && sidesOn;
    const uint32_t others = joined & ~own, shown = sides ? joined : own;
    // The panels (doc 106, layout C): half the players each side of the grid (the left the first half, rounded up),
    // read as English: at 12 the left side's top row P1 P2 P3, under it P4 P5 P6; the right side's P7 P8 P9 over P10
    // P11 P12 (the user, Dec 21). More than 8: 180 x 371, 3 a row; 5-8: 275 x 371, 2 a row; 4 or fewer one row of
    // full-height panels, 275 wide (560, a side's width, at 2 or 1). A row short of full centred in its side.
    // Two TVs: every player in the same place on both, the other TV's dimmed.
    const int count = std::popcount(shown);
    // (Two TVs: each side sized by its TV's own players, front_end_layout.h TvChars; MKW_FRONT_END_TV_LAYOUT=all: by everyone.)
    static const bool byTv = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_TV_LAYOUT");
        return v == nullptr || std::strcmp(v, "all") != 0;
    }();
    const bool miis = front_end::CardCount() > 24, split = sides && byTv && front_end_layout::TvCharsFit(g_shape) && own != 0 && others != 0;
    const front_end_layout::TvChars tvs = split ? front_end_layout::TvCharsFor(g_shape, std::popcount(own), std::popcount(others), g_tv == 1, miis) : front_end_layout::TvChars{};
    const front_end_layout::Chars layout = split ? tvs.c : front_end_layout::CharsFor(g_shape, count, miis);
    const int panelW = layout.panelW, panelH = layout.panelH, reach = front_end_layout::Reach(g_shape, count);
    PlaceFrame(reach);
    // MKW_FRONT_END_CARDS=1 (the user's tall-cards idea, Dec 19): on a TV with 6 or fewer of its players, tall cards
    // along the bottom and the grid above in 2 rows of 12, gone once nobody on the TV is choosing a character (the
    // cards then take the height); a done player's card narrower, with OK!; on two TVs the other TV's players on a
    // dimmed shelf at the right.
    static const bool cardsOn = EnvSwitches::Get("MKW_FRONT_END_CARDS") != nullptr;
    const bool cards = cardsOn && std::popcount(own) >= 1 && std::popcount(own) <= 6;
    front_end::SetCardColumns(g_tv, cards ? kGridCols : layout.columns);
    const bool garage = !cards && (split ? tvs.ownGarage : count <= front_end_layout::kGaragePlayers), garages = garage || (split && !cards && tvs.otherGarage);
    const uint32_t slotColumns = garage ? static_cast<uint32_t>(front_end_layout::GarageFor(panelW, panelH).columns) : 0u;
    front_end::SetVehicleColumns(g_tv, slotColumns);
    if (!g_perTv) front_end::SetVehicleColumns(1, slotColumns); // (one page for both)
    g_clockX = garage && g_shape.exact ? layout.cardX + 161 : 783;
    g_clockLow = split && std::popcount(own) > front_end_layout::kSideMost;
    SetClass("gars", "hide", !garages);
    for (int k = split ? (garage ? std::popcount(own) : 0) + (tvs.otherGarage ? std::popcount(others) : 0) : count; garages && k < front_end_layout::kGaragePlayers; ++k) {
        if (Rml::Element* all = Find("gars"); all != nullptr && all->HasChildNodes()) SetClass("gar" + N(static_cast<uint32_t>(k)), "hide", true);
    }
    const bool shelf = cards && g_perTv && others != 0;
    bool anyChoosing = false;
    for (uint32_t p = 0; p < 12; ++p) anyChoosing |= (own >> p & 1u) != 0 && front_end::StageOf(p) == 0;
    const int areaRight = shelf ? 1530 : 1890, gridLeft = 30 + (areaRight - 30 - (kGridCols * kMiniPitchX - 8)) / 2;
    std::array<Box4, 12> place{};
    if (cards) {
        const int gridRows = (static_cast<int>(front_end::CardCount()) + kGridCols - 1) / kGridCols;
        const int top = anyChoosing ? 146 + gridRows * kMiniPitchY + 14 : 146, bottom = 906, gap = 16;
        float sum = 0;
        int count = 0;
        for (uint32_t p = 0; p < 12; ++p) {
            if ((own >> p & 1u) == 0) continue;
            sum += front_end::StageOf(p) >= 3 ? 0.62f : 1.0f;
            ++count;
        }
        const float unit = std::min(340.0f, static_cast<float>(areaRight - 30 - gap * (count - 1)) / sum);
        float used = 0;
        for (uint32_t p = 0; p < 12; ++p) {
            if ((own >> p & 1u) != 0) used += unit * (front_end::StageOf(p) >= 3 ? 0.62f : 1.0f);
        }
        float x = 30 + (static_cast<float>(areaRight - 30 - gap * (count - 1)) - used) / 2;
        for (uint32_t p = 0; p < 12; ++p) {
            if ((own >> p & 1u) == 0) continue;
            const int w = static_cast<int>(unit * (front_end::StageOf(p) >= 3 ? 0.62f : 1.0f));
            place[p] = {static_cast<int>(x), top, w, bottom - top};
            x += static_cast<float>(w + gap);
        }
        if (shelf) {
            const int m = std::popcount(others), columns = m > 1 ? 2 : 1, rows = (m + columns - 1) / columns;
            const int cw = (340 - 16 * (columns - 1)) / columns, ch = (760 - 12 * (rows - 1)) / rows;
            int j = 0;
            for (uint32_t p = 0; p < 12; ++p) {
                if ((others >> p & 1u) == 0) continue;
                place[p] = {1550 + (j % columns) * (cw + 16), 146 + (j / columns) * (ch + 12), cw, ch};
                ++j;
            }
        }
    }
    // (Only while someone on this TV is on the drift step: the two differ in nothing the page shows.)
    bool drifting = false, kept = false;
    for (uint32_t p = 0; p < 12; ++p) {
        drifting |= (own >> p & 1u) != 0 && front_end::StageOf(p) == 2;
        kept |= (own >> p & 1u) != 0 && front_end::StageOf(p) >= 3 && front_end::PicksKept();
    }
    SetText("band", drifting ? std::string("Modern: flick the stick to trick.  Classic: trick with the D-pad.")
                    : front_end::PicksWait() ? "P" + N(front_end::PickerPort() + 1) + "'s A: go on.  B: change your pick."
                    : kept ? std::string("B: change your pick.") : std::string());
    FitBand(reach, 1180);
    int chip = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        const bool other = g_perTv && !sides && !cards && (others >> p & 1u) != 0;
        SetClasses("oc" + N(p), std::string("chip pl p") + N(p + 1) + (front_end::StageOf(p) >= 3 ? " lit" : "") + (other ? "" : " hide"));
        if (other) {
            SetBox("oc" + N(p), 700 + chip++ * 196, 36);
            SetSrc("ocf" + N(p), FaceSrc(p));
        }
    }
    // Cards (doc 109 A, the shared who:: look): everyone on a card, choosing on it or having picked it (white-edged);
    // past 4 tabs the first 3 and "+N" (a wide Mii outfit card: all 12). Filled with the colours of those who have picked it.
    std::array<uint32_t, kCardCount> onCard{};
    uint32_t picked = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        if ((own >> p & 1u) != 0) onCard[front_end::CardOf(p) % kCardCount] |= 1u << p;
        if (front_end::StageOf(p) >= 1) picked |= 1u << p;
    }
    int more = 0;
    for (uint32_t i = 0; i < static_cast<uint32_t>(kCardCount); ++i) {
        const uint32_t on = onCard[i];
        const bool shown = on != 0 && !((cards && !anyChoosing) || i >= front_end::CardCount());
        // (The cell inset by 5, as the course tiles: the frame inside the card's own edge, which goes clear while anyone
        // is on it (.card.who), not a second line outside it: the user, Dec 22.)
        const Box4 c = CardCell(i, cards, gridLeft, layout);
        who::Draw("cf", i, {c.x + 5, c.y + 5, c.w - 10, c.h - 10}, on, picked, shown, "ct", "ctm", !cards && i >= 24 && !layout.miiTiles ? 12 : 4, more);
    }
    who::EndMores("ctm", more);
    for (uint32_t p = 0; p < 12; ++p) {
        const bool in = (own >> p & 1u) != 0;
        const uint32_t stage = front_end::StageOf(p);
        if (!in || (cards && !anyChoosing)) SetClass("ct" + N(p), "hide", true);
        // The player's panel (doc 106): its place among the shown, in reading order (above).
        const std::string n = N(p);
        const bool far = (sides || shelf) && (others >> p & 1u) != 0;
        const int index = std::popcount(shown & ((1u << p) - 1u));
        const int inTv = std::popcount((far ? others : own) & ((1u << p) - 1u));
        const front_end_layout::Rect panel = !split ? front_end_layout::PanelRect(layout, count, index) : (far ? tvs.other : tvs.own)[static_cast<size_t>(inTv)];
        const bool garage = !cards && (split ? (far ? tvs.otherGarage : tvs.ownGarage) : count <= front_end_layout::kGaragePlayers);
        const bool tiny = split && panel.h < front_end_layout::kSmallPanelH; // (the other TV's, many of them or under the cards)
        const int rowX = cards ? place[p].x : panel.x, rowY = cards ? place[p].y : panel.y;
        Box4 modelBox{};
        if (cards && (in || far)) modelBox = PlaceCard(n, place[p], far, stage >= 3 ? 3 : 2); // (.pl's border: 3 dp lit)
        RowA rowA{};
        // (The arrow panels round the figure on the vehicle step and while choosing a Mii.)
        const bool miiChoosing = stage == 0 && front_end::MiiChoosing(p), arrows = (stage == 1 && !garage) || miiChoosing;
        if (garage && (shown >> p & 1u) != 0) rowA = PlaceGarage(n, rowX, rowY, panel.w, panel.h, front_end::Standing(p), front_end::CardOf(p), front_end::VehicleOf(p));
        else if (tiny && (shown >> p & 1u) != 0) rowA = PlaceSmall(n, rowX, rowY, panel.w, panel.h, front_end::Standing(p), front_end::CardOf(p), front_end::VehicleOf(p));
        else if (!(cards && (in || far))) rowA = PlaceStack(n, rowX, rowY, panel.w, panel.h, stage, front_end::Standing(p), arrows, layout.style, front_end::CardOf(p), front_end::VehicleOf(p));
        const bool rowIn = cards ? in || far : (shown >> p & 1u) != 0;
        SetClasses("row" + n, std::string(cards ? "player pk pl p" : "player own pk pl p") + N(p + 1) + (stage >= 3 ? " lit" : "") + // (locked in: lit)
                                  (cards ? " card" : "") + (far ? " far" : "") + (rowIn ? "" : " hide"));
        for (const char* piece : {"mdl", "ok", "pnum", "pwho"}) SetClass(piece + n, "far", far);
        SetClass("pnum" + n, "hide", !rowIn || cards);
        const std::string tag = front_end::TagOf(p);
        SetClass("pwho" + n, "hide", !rowIn || cards || tiny || tag.empty());
        if (rowIn && !cards && !tiny && !tag.empty()) {
            SetText("pwho" + n, tag);
            FitText("pwho" + n, BoxWidth("pwho" + n), 40.0f);
        }
        if (!rowIn) {
            SetClass("mdl" + n, "hide", true);
            continue;
        }
        SetSrc("face" + n, FaceSrc(p));
        // The driver's model in place of the face, once the game draws it (its texture's EFB copy, aurora's
        // register_copy_texture; the source names the address: a new scene's models have new textures).
        // (A Mii too, once its own model is built (doc 104 section 10); its face until then.)
        const std::string modelSource = ModelSrc(p);
        const bool model = !modelSource.empty();
        if (model) SetSrc("mdl" + n, modelSource);
        // Its place: a row's spot (PlaceRow), a card's (PlaceCard).
        if (cards) {
            SetBox("mdl" + n, modelBox.x, modelBox.y, modelBox.w, modelBox.h);
            const int border = stage >= 3 ? 3 : 2;
            SetBox("face" + n, modelBox.x - rowX - border + modelBox.w / 2 - 32, modelBox.y - rowY - border + modelBox.h - 72);
        } else {
            SetBox("mdl" + n, rowX + rowA.modelLeft, rowY + rowA.modelTop, rowA.model, rowA.model);
        }
        SetText("vn" + n, VehicleName(front_end::VehicleOf(p)));
        SetText("who" + n, WhoText(p));
        SetText("dt" + n, stage < 2 ? "Drift" : front_end::DriftOf(p) == 0 ? "Modern" : "Classic");
        SetClasses("dt" + n, stage < 2 ? "t-dim" : "t-lit");
        SetSrc("ride" + n, VehicleArt(front_end::VehicleOf(p)));
        if (!cards) {
            // A player's own page (PlaceRow): the model once there, on their kart from the vehicle step; else the flat
            // pictures. The pieces of the other steps hidden; the plate-row pieces never shown.
            const bool shown = model && front_end::PoseFits(p, !front_end::Standing(p));
            LogPicture(p, shown ? 1 : stage == 0 ? 2 : 3);
            const std::string col = " p" + N(p + 1);
            SetClass("mdl" + n, "hide", !shown);
            SetClass("face" + n, "hide", shown);
            SetClass("ride" + n, "hide", shown || front_end::Standing(p));
            SetClasses("who" + n, "nstrip t-white" + col);
            // The vehicle's name, a step under the name (one line centred in its two, or two); "Vehicle" till then.
            // (With the vehicles all shown, the one they would drive, dim: the bars are its and theirs.)
            const auto [line1, line2] = stage == 0 && !garage ? std::pair<std::string, std::string>{"Vehicle", ""}
                                                   : rowA.oneLine ? std::pair<std::string, std::string>{VehicleName(front_end::VehicleOf(p)), ""}
                                                                 : TwoLines(VehicleName(front_end::VehicleOf(p)), rowA.narrow);
            SetText("vn" + n, line1);
            SetText("vb" + n, line2);
            const int vx = rowA.vehicleX, vw = rowA.vehicleW, vy = rowA.vehicleY + (line2.empty() && !rowA.oneLine ? rowA.lineH / 2 : 0);
            SetBox("vn" + n, vx, vy, vw, rowA.lineH);
            SetBox("vb" + n, vx, rowA.vehicleY + rowA.lineH, vw, rowA.lineH);
            SetClasses("vn" + n, std::string("vline ") + (stage == 0 ? "t-dim" : "t-lit"));
            SetClasses("vb" + n, std::string("vline t-lit") + (line2.empty() ? " hide" : ""));
            SetClasses("al" + n, "apan pl lit" + col + (arrows ? "" : " hide"));
            SetClasses("ar" + n, "apan pl lit flip" + col + (arrows ? "" : " hide"));
            const bool modern = front_end::DriftOf(p) == 0;
            SetText("dc" + n, "Classic");
            SetText("dm" + n, "Modern");
            SetClasses("dc" + n, std::string("dbtn pl") + (!modern && stage == 2 ? " lit t-lit" : " t-dim") + col + (stage == 2 || (garage && stage < 2) ? "" : " hide"));
            SetClasses("dm" + n, std::string("dbtn pl") + (modern && stage == 2 ? " lit t-lit" : " t-dim") + col + (stage == 2 || (garage && stage < 2) ? "" : " hide"));
            for (const char* piece : {"veh", "vl", "vr", "dl", "dr", "db"}) SetClass(piece + n, "hide", true);
            SetClass("ok" + n, "hide", stage < 3);
            if (stage >= 3) {
                SetBox("ok" + n, rowX + rowA.okX, rowY + rowA.okY, rowA.okW, rowA.okH);
                SetProp("ok" + n, "font-size", std::to_string(rowA.okH * 9 / 10) + "dp");
                SetProp("ok" + n, "line-height", std::to_string(rowA.okH) + "dp");
            }
            FitText("who" + n, rowA.nameRoom, rowA.text);
            if (tiny) {
                for (const char* piece : {"vn", "vb", "al", "ar", "dc", "dm"}) SetClass(piece + n, "hide", true);
                continue;
            }
            // (The vehicle never larger than the name once the name has shrunk to fit.)
            float vehicleText = rowA.vehicleText;
            if (Rml::Element* w = Find("who" + n); w != nullptr && w->IsVisible()) {
                const float scale = aurora::rmlui::get_ui_scale() > 0.0f ? aurora::rmlui::get_ui_scale() : 1.0f;
                vehicleText = std::min(vehicleText, std::max(w->GetComputedValues().font_size() / scale * 0.8f, layout.style == front_end_layout::Panel::Classic ? 0.0f : 27.0f));
            }
            FirstSize("vb" + n, vehicleText); // (these three come up later, on a page already there)
            for (const char* id : {"dc", "dm"}) FirstSize(id + n, std::min(rowA.text, rowA.driftText));
            FitText("vn" + n, rowA.vehicleRoom, vehicleText);
            FitText("vb" + n, rowA.vehicleRoom, vehicleText);
            FitText("dc" + n, rowA.driftRoom, std::min(rowA.text, rowA.driftText));
            FitText("dm" + n, rowA.driftRoom, std::min(rowA.text, rowA.driftText));
            if (garage) DrawGarage(split ? inTv + (far && tvs.ownGarage ? std::popcount(own) : 0) : index, p, panel, far);
            continue;
        }
        LogPicture(p, model != 0 ? 1 : stage == 0 || far ? 2 : 3);
        SetClass("vn" + n, "hide", stage == 0);
        SetClass("mdl" + n, "hide", !model);
        SetClass("face" + n, "hide", model != 0);
        SetClasses("who" + n, stage == 0 ? "name t-dim" : "name t-white");
        SetClass("ride" + n, "hide", stage == 0 || far);
        SetClass("veh" + n, "hide", stage != 0 || far);
        SetClass("vl" + n, "hide", stage != 1 || far);
        SetClass("vr" + n, "hide", stage != 1 || far);
        SetClass("dl" + n, "hide", stage != 2 || far);
        SetClass("dr" + n, "hide", stage != 2 || far);
        SetClasses("db" + n, std::string(stage < 2 ? "dbox empty" : stage == 2 ? "dbox opt picking" : "dbox opt picked") + (far ? " hide" : ""));
        // OK! on a done player's card, at the driver's feet.
        const bool ok = !far && stage >= 3;
        SetClass("ok" + n, "hide", !ok);
        if (ok) SetBox("ok" + n, place[p].x, modelBox.y + modelBox.h - 84, place[p].w, 80);
        // Text never past its box: the name and the vehicle's name shrink to fit the card's width.
        const int room = place[p].w - 16;
        FitText("who" + n, room, far ? 45.3f : 56.7f);
        FitText("vn" + n, room, 36.0f);
    }
    for (uint32_t i = 0; i < static_cast<uint32_t>(kCardCount); ++i) {
        const Box4 cell = CardCell(i, cards, gridLeft, layout);
        const bool wide = !cards && i >= 24 && !layout.miiTiles;
        SetBox("card" + N(i), cell.x, cell.y, cell.w, cell.h);
        // (The picture grows with the card.)
        if (cards) SetBox("cimg" + N(i), 12, 16, 80, 80);
        else if (wide) SetBox("cimg" + N(i), 16, 10 + (cell.h - 116) / 2, 96, 96);
        else SetBox("cimg" + N(i), 13 * cell.w / 106, 18 * cell.h / 116, 80 * cell.w / 106, 80 * cell.w / 106);
        who::Fill("cfl" + N(i), cell.w - 4, cell.h - 4, onCard[i] & picked, "ff");
        SetClasses("card" + N(i), std::string("card glass") + (cards ? " mini" : " six") + (wide ? " wide" : "") + (onCard[i] != 0 ? " who" : "") +
                                      ((cards && !anyChoosing) || i >= front_end::CardCount() ? " hide" : ""));
        if (wide) {
            SetBox("olab" + N(i), 126, 0, cell.w - 138, cell.h - 4);
            SetProp("olab" + N(i), "line-height", std::to_string(cell.h - 4) + "dp");
            FitText("olab" + N(i), cell.w - 148, 50.0f);
        }
    }
}

void SetAttr(const std::string& id, const char* name, const std::string& value) {
    if (Rml::Element* e = Find(id); e != nullptr && e->GetAttribute<Rml::String>(name, "") != value) {
        e->SetAttribute(name, value);
    }
}

// A course's or an arena's name in two lines (the names under their pictures, a player's own panel): split at the space
// that leaves the shorter longest line.
std::string TwoLineName(const std::string& name, std::string* longest = nullptr) {
    size_t best = std::string::npos;
    for (size_t i = name.find(' '); i != std::string::npos; i = name.find(' ', i + 1)) {
        const auto longer = [&](size_t at) { return std::max(at, name.size() - at - 1); };
        if (best == std::string::npos || longer(i) < longer(best)) best = i;
    }
    if (name.size() <= 13 || best == std::string::npos) {
        if (longest != nullptr) *longest = name;
        return name;
    }
    const std::string first = name.substr(0, best), second = name.substr(best + 1);
    if (longest != nullptr) *longest = first.size() > second.size() ? first : second;
    return first + "<br/>" + second;
}
// The part of a course's strip (400 x 144 in its cup's movie) or an arena's picture (336 x 250) that fills W x H
// without stretching it.
std::string CoverRect(bool arena, uint32_t i, int W, int H) {
    const int fullW = arena ? static_cast<int>(front_end_movie::kArenaW) : 400;
    const int fullH = static_cast<int>(arena ? front_end_movie::kArenaH : front_end_movie::kBandHeight);
    const int w = std::min(fullW, fullH * W / std::max(H, 1)), h = std::min(fullH, fullW * H / std::max(W, 1));
    const uint32_t r = i % 5;
    const int x = arena ? static_cast<int>(r / 3 * front_end_movie::kArenaW) : 0;
    const int y = static_cast<int>(arena ? r % 3 * front_end_movie::kArenaH : i % 4 * front_end_movie::kBandHeight);
    return std::to_string(x + (fullW - w) / 2) + " " + std::to_string(y + (fullH - h) / 2) + " " + std::to_string(w) + " " + std::to_string(h);
}
void SetSize(Rml::Element* e, int w, int h) {
    if (w >= 0) e->SetProperty("width", std::to_string(w) + "dp");
    if (h >= 0) e->SetProperty("height", std::to_string(h) + "dp");
}
void SetTop(Rml::Element* e, int top) { e->SetProperty("top", std::to_string(top) + "dp"); }

// The course (or arena) page's fixed pieces at this window's shape: the tiles and what is in them, the cups, the vote
// rows' insides. Placed once a page, shape, player count and TV; true while the names still wait for their size.
struct CourseLayout {
    front_end_layout::Courses c;
    front_end_layout::Arenas a;
};
CourseLayout PlaceCourses(bool bt, int players) {
    CourseLayout l;
    l.c = front_end_layout::CoursesFor(g_shape, players);
    if (bt) l.a = front_end_layout::ArenasFor(g_shape, players, l.c);
    const front_end_layout::Courses& c = l.c;
    struct Placed {
        Rml::ElementDocument* doc = nullptr;
        int width = 0, players = 0;
        bool named = false;
        int wait = 0; // frames until the names are measured: a resized page's boxes are laid out again first
    };
    static std::array<std::array<Placed, 2>, 2> s_placed{};
    Placed& placed = s_placed[g_tv % 2][bt ? 1 : 0];
    if (placed.doc != g_doc || placed.width != g_shape.width || placed.players != players) {
        placed = {g_doc, g_shape.width, players, false, placed.doc == g_doc ? 2 : 0};
        const int total = bt ? 10 : 32;
        for (int i = 0; i < total; ++i) {
            const front_end_layout::Rect r = bt ? front_end_layout::ArenaTile(l.a, i)
                                                : front_end_layout::TileRect(c, static_cast<int>(front_end::CupColumn(static_cast<uint32_t>(i / 4))), i % 4);
            const std::string id = (bt ? "arena" : "course") + N(static_cast<uint32_t>(i));
            SetBox(id, r.x, r.y, r.w, r.h);
            Rml::Element* tile = Find(id);
            if (tile == nullptr) continue;
            // (Inside the 2 dp border: the picture, over its whole height or above the name's plate; the wash; the rails.)
            const int w = r.w - 4, h = r.h - 4, pictureH = c.under && !bt ? h - c.nameH : h;
            SetSize(tile->GetChild(0), w, pictureH);
            if (!g_shape.exact) tile->GetChild(0)->SetAttribute("rect", CoverRect(bt, static_cast<uint32_t>(i), w, pictureH));
            else tile->GetChild(0)->SetAttribute("rect", bt ? ArenaRect(static_cast<uint32_t>(i), 70)
                                                            : "0 " + N(static_cast<uint32_t>(i % 4) * front_end_movie::kBandHeight) + " 400 " + N(front_end_movie::kBandHeight));
            SetSize(tile->GetChild(1), w, pictureH);
            Rml::Element* name = Find((bt ? "an" : "cn") + N(static_cast<uint32_t>(i)));
            if (name == nullptr) continue;
            if (bt) {
                SetSize(name, w, -1);
                SetTop(name, h - 50); // (clear of the picked fill's white edge)
                continue;
            }
            SetSize(tile->GetChild(2), w, -1);
            SetSize(tile->GetChild(3), w, -1);
            SetTop(tile->GetChild(3), pictureH - 5);
            const std::string text = CourseName(front_end::CupCourse(static_cast<uint32_t>(i / 4), static_cast<uint32_t>(i % 4)));
            // (16:10: a long name on two lines, or it is too small to read.)
            const std::string shown = c.under || (!g_shape.exact && !c.rows && text.size() > 14) ? TwoLineName(text) : text;
            if (name->GetInnerRML() != shown) name->SetInnerRML(shown);
            const bool two = shown.size() > text.size();
            SetSize(name, w - 4, c.under ? c.nameH - 4 : two ? 64 : 46);
            SetTop(name, c.under ? pictureH + 2 : (h - (two ? 64 : 46)) / 2);
            name->SetProperty("line-height", std::to_string(!c.under ? two ? 32 : 46 : two ? (c.nameH - 4) / 2 : c.nameH - 4) + "dp");
        }
        if (bt) {
            for (int k = 0; k < 2; ++k) SetBox("acup" + N(static_cast<uint32_t>(k)), l.a.x + k * l.a.stepX + (l.a.w - l.a.cupSize) / 2, l.a.cupY, l.a.cupSize, l.a.cupSize);
        }
        for (int k = 0; k < 8 && !bt; ++k) {
            const std::string n = N(static_cast<uint32_t>(k));
            const front_end_layout::Rect r = front_end_layout::TileRect(c, static_cast<int>(front_end::CupColumn(static_cast<uint32_t>(k))), 0);
            SetText("cban" + n, std::string(kCupArt[k].name) + (c.rows ? "" : " Cup"));
            if (c.rows) { // (before the row: the icon, the name)
                SetBox("cup" + n, r.x - 180, r.y + (r.h - 46) / 2, 46, 46);
                SetBox("cban" + n, r.x - 132, r.y + (r.h - 36) / 2, 124, 36);
            } else if (c.under) { // (over the column: the icon, the name beside it)
                SetBox("cup" + n, r.x, c.cupY, 46, 46);
                SetBox("cban" + n, r.x + 46, c.cupY + 5, r.w - 46, 36);
            } else {
                SetBox("cup" + n, r.x + (r.w - 46) / 2, c.cupY, 46, 46);
                SetBox("cban" + n, r.x, c.cupY + 46, r.w, 36);
            }
        }
        const front_end_layout::Rect& v = c.previewShown ? c.preview : c.winner;
        SetBox("prev", v.x, v.y, v.w, v.h);
        SetBox("pvimg", 0, 0, v.w - 6, v.h - 6);
        SetBox("pvname", v.x, c.previewShown ? c.previewNameY : v.Bottom() - 76, v.w, c.previewShown ? 57 : 72);
        SetProp("pvname", "line-height", c.previewShown ? "56.7dp" : "72dp");
        const int left = front_end_layout::FrameFor(g_shape, front_end_layout::Reach(g_shape, players)).title;
        SetBox("pfacts", g_shape.exact ? 860 : std::max(c.factsRight - 1000, left + 270), 42, g_shape.exact ? 1000 : std::min(1000, c.factsRight - left - 270), 65);
        SetProp("pfacts", "top", "31dp");
        for (int p = 0; p < players && front_end_layout::VoteCardsFor(c, players); ++p) {
            const std::string n = N(static_cast<uint32_t>(p));
            const front_end_layout::Rect r = front_end_layout::VoteCardRect(g_shape, c, bt, players, p);
            const front_end_layout::VoteCard v = front_end_layout::VoteCardFor(r.w - 4, r.h - 4);
            const auto put = [&](const char* id, const front_end_layout::Rect& at) { SetBox(id + n, at.x, at.y, at.w, at.h); };
            SetBox("own" + n, r.x, r.y, r.w, r.h);
            put("ownv", v.picture);
            put("ownf", v.face);
            put("ownt", v.tag);
            put("ownw", v.who);
            put("ownk", v.voted);
            put("ownn", v.name);
            SetProp("ownw" + n, "line-height", std::to_string(v.who.h) + "dp");
            SetProp("ownk" + n, "line-height", std::to_string(v.voted.h) + "dp");
            SetProp("ownk" + n, "text-align", v.beside ? "left" : "right");
            SetProp("ownn" + n, "line-height", std::to_string(v.name.h) + "dp");
            SetProp("ownn" + n, "text-align", v.beside ? "left" : "center");
        }
        for (int p = 0; p < players && c.ownPanels; ++p) {
            const std::string n = N(static_cast<uint32_t>(p)); // (the panel's place: its owner is DrawOwn's)
            const front_end_layout::Rect r = front_end_layout::OwnRect(c, players, p);
            SetBox("own" + n, r.x, r.y, r.w, r.h);
            const int w = r.w - 4, h = r.h - 4;
            SetBox("ownv" + n, 0, 52, w, h - 52 - 70);
            SetBox("ownk" + n, w - 118, 2, 110, 46);
            SetBox("ownf" + n, 94, 4, 44, 44);
            SetBox("ownt" + n, 8, 8);
            SetProp("ownk" + n, "text-align", "right");
            SetProp("ownk" + n, "line-height", "46dp");
            SetProp("ownw" + n, "line-height", "36dp");
            SetProp("ownn" + n, "text-align", "center");
            SetBox("ownw" + n, 0, 52, w, 36);
            SetBox("ownn" + n, 4, h - 68, w - 8, 66);
        }
    }
    // The names' size. The course buttons at 16:9 and narrower: each name its own fit, from 40 dp; under their pictures
    // and the arenas': one size, the longest name's fit. (Measured once the page has laid them out: hidden, its
    // widths are 0.)
    if (placed.wait > 0) {
        --placed.wait;
    } else if (!placed.named) {
        const uint32_t total = bt ? 10 : 32;
        const float base = bt ? 45.3f : c.under ? 36.0f : 40.0f;
        std::array<float, 32> fit{};
        bool ready = true;
        for (uint32_t i = 0; i < total && ready; ++i) {
            Rml::Element* e = Find((bt ? "an" : "cn") + N(i));
            std::string text = bt ? ArenaName(i) : CourseName(front_end::CupCourse(i / 4, i % 4));
            if (e != nullptr && !bt && e->GetNumChildren() > 1) TwoLineName(text, &text);
            const float font = e != nullptr ? e->GetComputedValues().font_size() / Dp() : 0.0f;
            const int width = e != nullptr && e->GetClientWidth() > 0 ? Rml::ElementUtilities::GetStringWidth(e, text) : 0;
            ready = width > 0 && font > 0.0f;
            // (What the width would be at the base size.)
            if (ready) fit[i] = std::min(1.0f, e->GetClientWidth() * 0.96f / (static_cast<float>(width) * base / font));
        }
        if (ready) {
            placed.named = true;
            const float one = *std::min_element(fit.begin(), fit.begin() + total);
            for (uint32_t i = 0; i < total; ++i) {
                Find((bt ? "an" : "cn") + N(i))->SetProperty("font-size", std::to_string(base * (bt || c.under ? one : fit[i])) + "dp");
            }
        }
    }
    return l;
}

float NowFrames();

// Teams (screen 3) and Screens (4): each panel's boxes in rows of 3 (big), or 4 when more than 6 hover there.
void DrawPanels(uint32_t joined, bool tvs) {
    const front_end_layout::Panels at = front_end_layout::PanelsFor(g_shape);
    PlaceFrame(at.reach);
    SetText("title", tvs ? "Screen Settings" : "Team Settings");
    const uint32_t cap = front_end::PanelCap();
    static const char* const kHeads[2][2] = {{"Red Team", "Blue Team"}, {"Screen 1", "Screen 2"}};
    static const char* const kFrames[2][2] = {{"#d23c32", "#3c8cf0"}, {"#c8c800", "#c8c800"}};
    static const char* const kPanelFrames[2][2] = {{"#742820", "#24508c"}, {"#6b6900", "#6b6900"}};
    static const char* const kText[2][2] = {{"pht t-red", "pht t-blue"}, {"pht t-lit", "pht t-lit"}};
    uint32_t members[2][12], count[2] = {}, picked = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        if ((joined >> p & 1u) == 0) continue;
        const uint32_t k = tvs ? front_end::TvOf(p) : front_end::TeamOf(p);
        members[k][count[k]++] = p;
        picked += front_end::Picked(p) ? 1 : 0;
    }
    for (uint32_t k = 0; k < 2; ++k) {
        const std::string n = N(k);
        SetText("pht" + n, kHeads[tvs ? 1 : 0][k]);
        char text[32];
        std::snprintf(text, sizeof(text), "%u / %u", count[k], cap);
        SetText("pcn" + n, tvs ? N(count[k]) : text); // (a TV takes all but one)
        SetClasses("pcn" + n, count[k] > cap ? "pcn t-red" : "pcn t-white"); // (one too many: someone moves over)
        SetProp("ph" + n, "border-color", kFrames[tvs ? 1 : 0][k]);
        SetProp("pn" + n, "border-color", kPanelFrames[tvs ? 1 : 0][k]);
        SetClasses("pht" + n, kText[tvs ? 1 : 0][k]);
        SetClass("pfl" + n, "hide", tvs);
        const int panel = k == 0 ? at.left : at.right;
        SetBox("pn" + n, panel, 178, at.w, 484);
        SetBox("ph" + n, panel + at.head, 144, at.headW, 68);
        SetBox("pfl" + n, panel + at.flag, 139);
        const front_end_layout::Boxes boxes = front_end_layout::BoxesFor(at, static_cast<int>(count[k]));
        const front_end_layout::ScreenCells cells = front_end_layout::ScreenCellsFor(g_shape, at, panel, static_cast<int>(count[k]));
        for (uint32_t i = 0; i < 12; ++i) {
            const bool on = tvs && count[k] > 0 && i < static_cast<uint32_t>(cells.columns * cells.rows);
            const front_end_layout::Rect c = front_end_layout::ScreenCell(cells, static_cast<int>(i));
            SetClass("pc" + N(k * 12 + i), "hide", !on);
            if (on) SetBox("pc" + N(k * 12 + i), c.x, c.y, c.w, c.h);
        }
        const uint32_t size = static_cast<uint32_t>(tvs ? cells.size : boxes.size);
        const bool cpus = !tvs && front_end::CpuPlaces() && std::popcount(joined) <= front_end_layout::kVoteCards;
        const int places = static_cast<int>(cpus ? std::max(count[k], std::min(cap, 6u)) : count[k]);
        const auto box = [&](uint32_t i) { return front_end_layout::PanelBox(at, boxes, panel, places, static_cast<int>(i)); };
        // (2 to 4 players: the places the CPUs fill, doc 119. From 5 the page as it was.)
        for (uint32_t i = 0; i < 6; ++i) {
            const std::string e = "pe" + N(k * 6 + i);
            const bool cpu = cpus && i >= count[k] && i < cap;
            SetClass(e, "hide", !cpu);
            if (cpu) SetBox(e, box(i).x, box(i).y, static_cast<int>(size), static_cast<int>(size));
        }
        for (uint32_t i = 0; i < count[k]; ++i) {
            const uint32_t p = members[k][i];
            const std::string b = "pb" + N(p);
            const front_end_layout::Rect cell = front_end_layout::ScreenCell(cells, static_cast<int>(i));
            if (tvs) SetBox(b, cell.x + (cell.w - static_cast<int>(size)) / 2, cell.y + (cell.h - static_cast<int>(size)) / 2);
            else SetBox(b, box(i).x, box(i).y);
            SetClasses(b, "pbox pk pl p" + N(p + 1) + (tvs ? " pad" : " team") + (size == 160 ? " s1" : size == 124 ? " s2" : "") +
                              (front_end::Picked(p) ? " lit picked" : "") + (front_end::TagOf(p).empty() ? "" : " named"));
            if (const std::string tag = front_end::TagOf(p); !tag.empty()) { // (their P tag to the corner, the name where it was)
                SetText("pbn" + N(p), tag);
                FitText("pbn" + N(p), static_cast<int>(size) - 24, size == 124 ? 30.0f : 36.0f);
            }
            SetSrc("pbf" + N(p), tvs ? std::string(kPadArt) : FaceSrc(p));
            if (!tvs) SetSrc("pbt" + N(p), TeamFlag(k));
        }
    }
    for (uint32_t p = 0; p < 12; ++p) {
        if ((joined >> p & 1u) == 0) SetClass("pb" + N(p), "hide", true);
    }
    SetClass("prand", "hide", tvs);
    if (!tvs) { // (the leader's button; the mouse clicks it)
        SetText("prandt", ButtonName(front_end::PickerPort() % 12, PAD_BUTTON_Y, "Y") + ": Random Teams");
        FitText("prandt", 490, 64.2f);
    }
    const bool all = picked == static_cast<uint32_t>(std::popcount(joined)) && picked > 0;
    SetClasses("pok", std::string("okb t-ok") + (all ? "" : " off"));
    SetBox("pok", tvs ? 690 : at.ok, 720);
    SetBox("prand", at.random, 720);
    // L beside the left panel's head (left of its flag), R past the right one's.
    SetBox("pL", at.left + (tvs ? at.leftKeyAlone : at.leftKey), 147);
    SetBox("pR", at.right + at.rightKey, 147);
    std::string band = tvs ? "L / R: change screen." : "L / R: change team.";
    for (uint32_t k = 0; k < 2; ++k) {
        if (count[k] <= cap) continue;
        char text[96];
        std::snprintf(text, sizeof(text), "%s takes %u.  %u to move to %s.", kHeads[tvs ? 1 : 0][k], cap, count[k] - cap,
                      kHeads[tvs ? 1 : 0][k ^ 1u]);
        band = text;
    }
    if (front_end::OneTeamOnly()) band = tvs ? std::string("Everyone is on ") + kHeads[1][count[0] == 0 ? 1 : 0] + ".  Someone has to switch." : "Everyone is on one team.  Someone has to switch.";
    SetText("band", band);
    FitBand(at.reach);
}

// ---- The cup's pages (doc 115) ------------------------------------------------------------------------------------
std::string Ordinal(int n) { return std::to_string(n) + (n == 1 ? "st" : n == 2 ? "nd" : n == 3 ? "rd" : "th"); }
// A player of the night: their face as last raced, and their tag, or a guest's character.
// (`here`: false for someone who left, whose number may be another's by now, that one's Mii with it.)
std::string NightFace(const cup_score::Player& p, bool here) {
    if (here && front_end::CardOf(p.port) == p.card) return FaceSrc(p.port);
    return std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[p.card % kCardCount].code + "_64x64.tpl";
}
std::string NightName(const cup_score::Player& p, bool here) {
    if (!p.tag.empty()) return p.tag;
    if (!p.elsewhere.empty()) return p.elsewhere;
    return here && front_end::CardOf(p.port) == p.card ? WhoText(p.port) : std::string(kCardArt[p.card % kCardCount].name);
}
// A text in a row (or on a plate): its box, its line the box's height, its size.
void PlaceText(const std::string& id, int x, int w, int h, float size, const char* cls, const std::string& text, int y = -2) {
    SetBox(id, x, y, std::max(w, 10), h);
    SetProp(id, "line-height", std::to_string(h) + "dp");
    SetClasses(id, cls);
    SetText(id, text);
    FitText(id, w, size);
}
// The size a text is drawn at: FitText's, once it has settled.
float SizeOf(const std::string& id, float base) {
    Rml::Element* const e = Find(id);
    return e == nullptr || e->GetAttribute<Rml::String>("data-fit", "").empty() ? base : e->GetComputedValues().font_size() / Dp();
}
// A number and its word in a row (NumberWordAt): the number's right edge, the word's left one, each one's room.
struct PairText {
    std::string id, classes, text;
    int at, room;
    float size;
};
void PlacePair(const PairText& number, const PairText& word, int h) {
    using namespace front_end_layout;
    const FontInk ink{front_end_font::ClearRoom(word.text.empty() ? '0' : word.text.front(), false),
                      front_end_font::ClearRoom(number.text.empty() ? '0' : number.text.back(), true), front_end_font::Feet()};
    const NumberWord to = NumberWordAt(number.at, word.at, SizeOf(number.id, number.size), SizeOf(word.id, word.size), ink);
    PlaceText(number.id, to.edge - number.room, number.room, h, number.size, number.classes.c_str(), number.text);
    PlaceText(word.id, to.from, word.room, h, word.size, word.classes.c_str(), word.text, to.down - 2);
}

// The question before a cup or the night ends early (menu_front_end_early.part.h): what happens, from the night as it would be.
std::string NightLine(const cup_score::Night& n) {
    const std::vector<cup_score::Player> all = n.Standing();
    if (all.empty()) return "";
    const auto name = [&](size_t i) { return NightName(all[i], n.Playing(all[i].id)); };
    const std::string cups = std::to_string(all[0].cups) + (all[0].cups == 1 ? " cup" : " cups");
    const int level = n.NightLeaders();
    if (level == 1) return name(0) + " wins the night" + (n.sudden.Over() ? "." : " with " + cups + ".");
    return (level == 2 ? name(0) + " and " + name(1) : std::to_string(level) + " players") + " are level on " + cups + ".";
}
void DrawAsk() {
    const front_end::AskView ask = front_end::AskNow();
    SetClass("askbg", "hide", !ask.open);
    SetClass("askp", "hide", !ask.open);
    if (!ask.open) return;
    const cup_score::Cup& cup = ask.then.cup;
    std::string head, line;
    if (ask.night) {
        head = "End the night after cup " + std::to_string(cup.number) + "?";
        line = NightLine(ask.then);
    } else {
        const cup_score::Won& w = ask.then.won.back();
        head = "End cup " + std::to_string(cup.number) + " after " + (cup.battle ? "battle " : "race ") + std::to_string(cup.race) + "?";
        const cup_score::Player* const p = w.winners.empty() ? nullptr : ask.then.Find(w.winners[0]);
        line = w.team == cup_score::kBothTeams ? "Both teams win it." : w.team >= 0 ? std::string(w.team == 0 ? "Red Team" : "Blue Team") + " wins it."
             : p != nullptr ? NightName(*p, ask.then.Playing(p->id)) + " wins it." : "";
    }
    const int count = ask.sudden ? 3 : 2, w = 1060, h = 200 + count * 106 + 14;
    SetBox("askbg", g_shape.left, 0, g_shape.width, 1080);
    SetBox("askp", 960 - w / 2, 500 - h / 2, w, h);
    SetText("ask0", head);
    SetText("ask1", line);
    FitText("ask0", w - 60, 75.6f);
    FitText("ask1", w - 60, 56.7f);
    const char* const kAnswers[3] = {"Go on", ask.sudden ? "Sudden death" : ask.night ? "End the night" : "End cup", "End as a tie"};
    for (int b = 0; b < 3; ++b) {
        const std::string id = "askb" + std::to_string(b);
        const bool picked = ask.pick == static_cast<uint32_t>(b);
        SetClasses(id, std::string(picked ? "cbtn opt picked t-lit" : "cbtn opt t-dim") + (b >= count ? " hide" : ""));
        if (b >= count) continue;
        SetBox(id, 200, 196 + 106 * b, w - 404, 96);
        SetProp(id, "line-height", picked ? "88dp" : "90dp");
        SetText(id, kAnswers[b]);
        FitText(id, w - 440, 64.2f);
    }
}

// Online's Join (menu_front_end_address.part.h): the code or address as typed, the ones reached before, the pad and Call.
std::string AddressRml() {
    std::string out = "<div class=\"opt\" id=\"nfield\"><div class=\"t-lit\" id=\"ntext\"></div></div>";
    for (int k = 0; k < 45; ++k) {
        if (k > 36 && k < 40) continue;
        out += "<div class=\"cbtn opt\" id=\"nk" + std::to_string(k) + "\"></div>";
    }
    return out;
}
void DrawAddress() {
    const front_end::AddressView v = front_end::AddressNow();
    const int known = static_cast<int>(std::min<size_t>(v.known.size(), 5));
    constexpr int kGap = 12, kKeyW = 84, kKeyH = 80, kRowH = 116, kPadW = 6 * kKeyW + 5 * kGap, kListW = 700, kListGap = 48, kTop = 168, kFieldH = 104;
    const int w = known != 0 ? kListW + kListGap + kPadW : kPadW, x = 960 - w / 2, padX = x + w - kPadW, rows = kTop + kFieldH + kGap + 8;
    PlaceFrame(std::max(w, front_end_layout::CupFor(g_shape).w) + 60); // (the title and Back keep off the curves on a wide window)
    SetText("title", "Join");
    SetBox("nfield", padX, kTop, kPadW, kFieldH);
    SetBox("ntext", 0, 0, kPadW - 4, kFieldH - 4);
    SetProp("ntext", "line-height", std::to_string(kFieldH - 4) + "dp");
    SetText("ntext", v.text);
    FitText("ntext", kPadW - 40, 83.1f);
    const auto button = [&](int k, int bx, int by, int bw, int bh, const std::string& text, float size, int room = 36) {
        const std::string id = "nk" + std::to_string(k);
        const bool on = v.focus == static_cast<uint32_t>(k);
        SetClasses(id, on ? "cbtn opt picked t-lit" : "cbtn opt t-dim");
        SetBox(id, bx, by, bw, bh);
        SetProp(id, "line-height", std::to_string(bh - (on ? 8 : 6)) + "dp");
        SetText(id, text);
        FitText(id, bw - room, size);
    };
    static constexpr std::string_view kKeys = "ABCDEFGHJKLMNPQRSTUVWXYZ2345678901."; // (menu_front_end_address.part.h kAddressKeys)
    for (int k = 0; k < 36; ++k) {
        button(k, padX + k % 6 * (kKeyW + kGap), rows + k / 6 * (kKeyH + kGap), kKeyW, kKeyH, k < 35 ? std::string(1, kKeys[static_cast<size_t>(k)]) : "Del", 64.2f, k < 35 ? 14 : 28);
    }
    button(36, padX, rows + 6 * (kKeyH + kGap), kPadW, kKeyH - 4, "Call", 64.2f);
    for (int k = 0; k < 5; ++k) {
        SetClass("nk" + std::to_string(40 + k), "hide", k >= known);
        if (k >= known) continue;
        const front_end::AddressView::Known& o = v.known[static_cast<size_t>(k)];
        button(40 + k, x, rows + k * (kRowH + kGap), kListW, kRowH, o.names.empty() ? o.address : o.names, 64.2f); // (who, or where)
    }
    std::string band = v.says;
    if (band.empty() && v.focus >= 40 && v.focus - 40 < v.known.size()) band = "Call " + v.known[v.focus - 40].address + ".";
    if (band.empty() && v.text.empty()) band = "Type the code on the host's screen.";
    SetText("band", band);
    FitBand(w + 60);
}

// Online's space and globe, behind both of its pages: it comes and goes with them, the globe itself never slides.
constexpr int kCurveTop = 540, kCurveBottom = 378, kCurveColumn = 2130; // (front_end_globe.h Space, at 16:9)
void DrawSpace(uint32_t screen) {
    static std::array<float, 2> s_shown{}, s_at{};
    float& shown = s_shown[g_tv];
    const bool on = screen >= 11;
    const float now = NowFrames(), step = std::clamp((now - s_at[g_tv]) / 16.0f, 0.0f, 1.0f);
    s_at[g_tv] = now;
    shown = std::clamp(shown + (on ? step : -step), 0.0f, 1.0f);
    SetClass("space", "hide", shown <= 0);
    if (shown <= 0) return;
    const int w = g_shape.width, left = 960 - w / 2;
    SetBox("space", left, 0, w, 1080);
    SetBox("spbg", 0, front_end_globe::kSpaceY, w, front_end_globe::kSpaceH);
    // (The game squeezes its bars' curves on a narrower window; on a wider one they keep their size and stay with the middle.)
    const int narrow = std::min(w, 1920), out = (w - narrow) / 2;
    SetSrc("spbg", front_end_globe::Space(w, kCurveTop * narrow / 1920 + out, kCurveBottom * narrow / 1920 + out, kCurveColumn * narrow / 1920));
    SetProp("spearth", "left", std::to_string(w / 2 - 396) + "dp");
    SetProp("space", "opacity", std::to_string(shown));
}
std::string GlobeRml() {
    std::string out = "<div id=\"gwin\"><div class=\"gl\" id=\"gtext\"></div>";
    for (int k = 0; k < 5; ++k) out += "<div class=\"gd\" id=\"gd" + std::to_string(k) + "\" style=\"left: " + std::to_string(348 + k * 36) + "dp;\"></div>";
    return out + "</div>";
}
void DrawGlobe() {
    PlaceFrame(front_end_layout::CupFor(g_shape).w + 60);
    SetText("title", "Online");
    SetText("gtext", front_end::GlobeNow().calling ? "Joining a friend..." : "Waiting for friends...");
    const int lit = static_cast<int>(NowFrames() / 20.0f) % 6; // (one more each third of a second, then none)
    for (int k = 0; k < 5; ++k) SetClass("gd" + std::to_string(k), "on", k < lit);
    SetText("band", "");
    FitBand(front_end_layout::CupFor(g_shape).w + 60);
}
// The game's own members' page (Pages::VR, common_w100_earth_mii_point_wifi): a grey plate each, left and right in turn, with their
// face, name and VR; the ones at home have the gold frame.
std::string HomesRml() {
    std::string out;
    for (uint32_t p = 0; p < 12; ++p) {
        const std::string n = N(p);
        out += "<div class=\"hplate hide\" id=\"hp" + n + "\"><div class=\"hg\"></div><div class=\"hi\"></div><div class=\"hw\"></div><img class=\"hsh\" id=\"hs" + n +
               "\" src=\"\"/><img id=\"hf" + n + "\" src=\"\"/><div id=\"hn" + n + "\"></div><div id=\"ht" + n + "\" class=\"tag\"></div><div id=\"hv" + n + "\"></div><div id=\"hu" + n +
               "\"></div></div>";
    }
    return out;
}
void DrawHomes(uint32_t joined) {
    const front_end_layout::CupPage at = front_end_layout::CupFor(g_shape);
    constexpr int kTop = 168, kArea = 716, kPitch = 119, kH = 104;
    const int count = std::max(std::popcount(joined), 1), rows = (count + 1) / 2, gap = g_shape.kind == front_end_layout::Kind::Narrow ? 20 : 40;
    const int w = (std::min(at.w, 1800) - gap) / 2, x0 = 960 - w - gap / 2, y0 = kTop + (kArea - rows * kPitch + kPitch - kH) / 2;
    PlaceFrame(at.w + 60);
    SetText("title", "Players (" + std::to_string(count) + ")");
    int k = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        const bool in = (joined >> p & 1u) != 0;
        const std::string n = N(p);
        SetClass("hp" + n, "hide", !in);
        if (!in) continue;
        SetClass("hp" + n, "own", !front_end::SeatElsewhere(p));
        SetBox("hp" + n, x0 + k % 2 * (w + gap), y0 + k / 2 * kPitch, w, kH);
        ++k;
        SetSrc("hf" + n, FaceSrc(p));
        SetSrc("hs" + n, FaceSrc(p));
        SetBox("hs" + n, 27, 15, 80, 80);
        SetBox("hf" + n, 22, 10, 80, 80);
        const std::string tag = front_end::TagOf(p);
        const int vr = front_end::HomesVr(p);
        const int number = front_end::SeatNumber(p), nameX = number < 0 ? 122 : 208; // (the other home's: no number, as the game's own online)
        players::SeatTag("ht" + n, number, 152, kH / 2 - 1);
        players::Words("hn" + n, nameX, kH / 2 - 2, w - nameX - 240, 72.0f, "t-white", tag.empty() && number < 0 ? WhoText(p) : tag);
        players::Words("hv" + n, w - 232, kH / 2 - 2, 136, 72.0f, "t-vr", vr < 0 ? "" : std::to_string(vr));
        players::Words("hu" + n, vr < 0 ? w - 196 : w - 86, vr < 0 ? kH / 2 - 2 : kH / 2 + 9, vr < 0 ? 176 : 66, vr < 0 ? 56.7f : 42.0f, vr < 0 ? "t-grey" : "t-vru", vr < 0 ? "Guest" : "VR");
    }
    SetText("band", "Your opponents have been chosen!");
    FitBand(at.w + 60);
}

void DrawTwist() {
    const front_end_layout::CupPage at = front_end_layout::CupFor(g_shape);
    const cup_score::Night night = front_end::NightNow();
    const cup_score::Cup& cup = night.cup;
    PlaceFrame(at.w + 60);
    for (int i = 0; i < 12; ++i) SetClass("sdC" + std::to_string(i), "hide", true);
    SetText("title", "Cup " + std::to_string(cup.number) + ": the twist");
    SetClass("slevel", "hide", true);
    const uint32_t lit = front_end::CupTwistLit();
    const bool picked = front_end::CupTwistPicked();
    for (uint32_t k = 0; k < 5; ++k) {
        SetBox("tcard" + N(k), at.x + static_cast<int>(k) * at.cardPitch, 170, at.cardW, 250);
        SetClass("tcard" + N(k), "picked", k + 1 == lit);
    }
    SetBox("tplate", at.x, 460, at.w, 420);
    const TwistArt& t = kTwists[(lit + 4) % 5];
    SetText("tname", picked ? t.name : "");
    SetText("trule", picked ? t.rule : "");
    FitText("trule", at.w - 60, 75.6f);
    // (The coin and its words, centred together: about 830 dp of words at 64 dp.)
    int words = 830;
    if (Rml::Element* e = Find("tpays"); e != nullptr && e->IsVisible()) words = static_cast<int>(static_cast<float>(Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML())) / Dp()) + 8;
    const int left = (at.w - words - 100) / 2;
    SetBox("tcoin", left, 282);
    SetProp("tpays", "top", "288dp");
    SetProp("tpays", "left", std::to_string(left + 100) + "dp");
    SetProp("tpays", "width", std::to_string(words) + "dp");
    std::string band;
    if (picked) band = cup.length == 1 ? "This race." : "All " + std::to_string(cup.length) + " races of this cup.";
    SetText("band", band);
    FitBand(at.w + 60);
}

// Sudden death: the leaders level on cups who are here, each a card in their colour, and what is about to happen.
void DrawSudden() {
    using namespace front_end_layout;
    const CupPage at = CupFor(g_shape);
    const cup_score::Night night = front_end::NightNow();
    std::vector<const cup_score::Player*> who;
    for (const cup_score::Player& p : night.players) {
        const std::vector<uint32_t> ids = night.SuddenDeath();
        if (std::find(ids.begin(), ids.end(), p.id) != ids.end()) who.push_back(&p);
    }
    std::sort(who.begin(), who.end(), [](const cup_score::Player* a, const cup_score::Player* b) { return a->port < b->port; });
    const int count = std::min(static_cast<int>(who.size()), 12);
    PlaceFrame(at.w + 60);
    SetText("title", "Sudden death");
    int tall = kTallPercent;
    for (int i = 0; i < count; ++i) {
        const uint32_t seat = front_end::SuddenSeat(who[static_cast<size_t>(i)]->port);
        tall = std::max(tall, TallPercent(front_end::CardOf(seat), front_end::VehicleOf(seat)));
    }
    const SuddenCards c = SuddenCardsFor(at, count, tall);
    float size = 72.0f; // (one size for all: the longest name's)
    int models = 0;
    for (int i = 0; i < 12; ++i) {
        const std::string n = std::to_string(i);
        SetClass("sdC" + n, "hide", i >= count);
        if (i >= count) continue;
        const cup_score::Player& p = *who[static_cast<size_t>(i)];
        cup_score::Player seated = p; // (their face and Mii are where they sit now)
        seated.port = front_end::SuddenSeat(p.port);
        const Rect r = SuddenCard(at, c, count, i);
        SetClasses("sdC" + n, "sdc pl " + ColourClass(front_end::TableNumber(p)));
        SetBox("sdC" + n, r.x, r.y, r.w, r.h);
        // Their 3D model on their vehicle (the user, Dec 24: the icons aren't made to be that big), one size for all, its
        // wheels (94% down its picture) on the name's strip. No model: the icon, near its own size.
        constexpr int kStrip = kSuddenStrip;
        SetBox("sdB" + n, 0, 0, r.w - 4, r.h - 4);
        const std::string model = PosedModel(seated.port);
        const int s = model.empty() ? kSuddenIcon : c.model;
        SetBox("sdF" + n, (r.w - 4 - s) / 2, r.h - kStrip - 4 - (model.empty() ? s : s * 94 / 100), s, s);
        SetSrc("sdF" + n, model.empty() ? NightFace(seated, true) : model);
        models += model.empty() ? 0 : 1;
        SetClasses("sdT" + n, "tag " + ColourClass(front_end::TableNumber(p)));
        SetBox("sdT" + n, 12, 12);
        SetText("sdT" + n, NumberText(front_end::TableNumber(p)));
        const std::string name = "sdN" + n;
        SetBox(name, 0, r.h - kStrip, r.w, kStrip);
        SetProp(name, "line-height", "76dp");
        SetClasses(name, "sdn t-lit");
        SetText(name, NightName(seated, true));
        if (Rml::Element* e = Find(name); e != nullptr && e->IsVisible()) { // (as FitText measures)
            const float now = e->GetComputedValues().font_size();
            const int width = Rml::ElementUtilities::GetStringWidth(e, e->GetInnerRML());
            if (width > 0 && now > 0.0f) size = std::min(size, now * static_cast<float>(r.w - 28) * 0.95f / static_cast<float>(width));
        }
    }
    for (int i = 0; i < count; ++i) SetProp("sdN" + std::to_string(i), "font-size", std::to_string(static_cast<int>(size)) + "dp");
    static int s_models = -1; // (the check: every model up)
    if (models != s_models) RT_LOGF("front-end", "front end: sudden death: %d of %d on their models%c", models, count, 10);
    s_models = models;
    const int cups = count > 0 ? who[0]->cups : 0;
    SetClass("slevel", "hide", false);
    SetBox("slevel", at.x, c.plate, at.w, c.plateH);
    SetProp("slevel", "line-height", std::to_string(c.plateH - 8) + "dp");
    SetText("slevel", "Level on " + std::to_string(cups) + (cups == 1 ? " cup" : " cups") + ".  One race for the night.");
    FitText("slevel", at.w - 80, 83.1f);
    SetText("band", "No CPUs, no coins.  First over the line wins.");
    FitBand(at.w + 60);
}

// "N64 DK's Jungle Parkway" without its console, if no other course has the name that is left.
std::string WithoutConsole(const std::string& name) {
    const size_t space = name.find(' ');
    if (space == std::string::npos) return name;
    const std::string first = name.substr(0, space), bare = name.substr(space + 1);
    if (first != "SNES" && first != "N64" && first != "GBA" && first != "GCN" && first != "DS") return name;
    for (uint32_t c = 0; c < 32; ++c) {
        if (CourseName(c) == bare) return name;
    }
    return bare;
}

std::string RowFace(const cup_score::Row* row, const cup_score::Player* player, bool here) {
    if (row == nullptr || row->cpu < 0) return NightFace(*player, here);
    return std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[front_end::CardOfCharacter(static_cast<uint32_t>(row->cpu))].code + "_64x64.tpl";
}
std::string RowName(const cup_score::Row* row, const cup_score::Player* player, bool here) {
    return row == nullptr || row->cpu < 0 ? NightName(*player, here) : std::string(kCardArt[front_end::CardOfCharacter(static_cast<uint32_t>(row->cpu))].name);
}
struct TableRow {
    int team = -1;                            // a team's own row
    const cup_score::Row* row = nullptr;      // a player's
    const cup_score::Player* player = nullptr;
    int rank = 0;                             // 0: none shown
    int gained = 0, coins = 0, total = 0, gap = 0;
    bool live = false, lit = false, here = true;
    const char* words = nullptr; // (the night: what ordered them among those level on cups, when it wasn't points)
    bool Cpu() const { return row != nullptr && row->cpu >= 0; } // (no player: its character's name and icon, no P-tag)
    bool playing = true; // (false: left. No P-tag and no player colour: the number may be another's now)
};
// The last race's VR (the user, Dec 28: the game's page has the score, ours the VR): a name's, nothing for guests and CPUs.
const cup_score::Row* VrRowOf(const cup_score::Night& night, const TableRow& t) {
    const cup_score::Row* row = t.row;
    for (const cup_score::Row& r : night.cup.rows) {
        if (row == nullptr && t.player != nullptr && r.id == t.player->id) row = &r; // (the night's table)
    }
    return row != nullptr && row->here && row->vr >= 0 ? row : nullptr;
}
// It counts to its new number once the page is in place, as the game's results rows count.
constexpr uint32_t kVrCountFrom = 40;
int32_t VrShown(const cup_score::Row& row) {
    const uint32_t f = front_end::ScreenFrames();
    return vr_count::Shown(row.vr, row.vrChange, f > kVrCountFrom ? f - kVrCountFrom : 0u);
}
// Once a page (the check): everyone's has counted to the end.
void NoteVrCounted(const cup_score::Night& night, const std::vector<TableRow>& rows, bool over) {
    static uint32_t s_noted = 0, s_last = 0; // (the page's frame, or a new page)
    const uint32_t f = front_end::ScreenFrames();
    if (f < s_last) s_noted = 0;
    s_last = f;
    int names = 0;
    for (const TableRow& t : rows) {
        const cup_score::Row* const row = VrRowOf(night, t);
        if (row != nullptr && VrShown(*row) != row->vr) return;
        names += row != nullptr ? 1 : 0;
    }
    if (s_noted != 0 || names == 0 || f < kVrCountFrom) return;
    s_noted = f;
    RT_LOGF("front-end", "front end: %s: the VR counted: %d names, by frame %u%c", over ? "the end" : "standings", names, f, 10);
}
std::string VrChange(const cup_score::Row& row) { return !row.vrMoved ? "" : (row.vrChange < 0 ? "" : "+") + std::to_string(row.vrChange); }
// One square of a card or a row: its place, or empty.
void PutSquare(const std::string& id, const front_end_layout::Squares& q, int i, int x, int y, int place, bool win, int number) {
    SetBox(id, x + q.x + i % q.across * (q.w + q.gap), y + q.y + i / q.across * (q.h + q.gap), q.w, q.h);
    SetClasses(id, win ? "csq win " + ColourClass(number) + " t-lit" : std::string("csq t-dim"));
    SetProp(id, "line-height", std::to_string(q.h - (win ? 6 : 4)) + "dp");
    SetText(id, place <= 0 ? "" : q.number ? std::to_string(place) : Ordinal(place));
    if (q.text > 0.0f) FitText(id, q.w - (q.number ? 6 : 10), q.text);
}
// The roulette's gold on a box, its shine turning (doc 108 fix 4); and a team's, for a cup it won: its flag's colour on the
// Teams page (measured), its frame's, its name's.
struct Shine {
    const char *deep, *light, *frame; // (the frame: the bright one, where the light stays)
    const char *plain, *plainFrame;   // (the light going by)
};
constexpr Shine kGold = {"#8a6814f0", "#f4d468f0", "#fff0a0", "#b08a24f0", "#c89c30"};
constexpr Shine kTeamShine[2] = {{"#903030f0", "#d23c32f0", "#ff4c4a", "#903030f0", "#d23c32"}, {"#3018ccf0", "#3c8cf0f0", "#6ac0ff", "#3018ccf0", "#3c8cf0"}};
std::string Shining(const Shine& s) {
    char shine[160];
    std::snprintf(shine, sizeof(shine), "linear-gradient(%.1fdeg, %s, %s 50%%, %s)", std::fmod(NowFrames() * 7.2f, 360.0f), s.deep, s.light, s.deep);
    return shine;
}
std::string GoldShine() { return Shining(kGold); }
// Cup is over's second half (cup_night.h), as this frame's page has it.
struct CupHalf {
    bool on = false;    // the page has one
    bool night = false; // the night's rows are up (or on their way in)
    int frame = 0;
    float at = 0;       // (between two of the game's frames, for what moves)
    cup_night::Reveal reveal;
    int team = -1;                 // the team that won the cup (cup_score.h: Won::team)
    std::vector<uint32_t> red = {}; // (level teams: who was in the red one, the others in the blue)
    const Shine& Light(uint32_t player) const {
        if (team < 0) return kGold;
        return kTeamShine[team != cup_score::kBothTeams ? team : std::find(red.begin(), red.end(), player) != red.end() ? 0 : 1];
    }
};
CupHalf g_half;
float PageSlide();
void StepCupHalf(const cup_score::Night& night, bool over) {
    static int s_frame = cup_night::kOff;
    static float s_since = 0;
    const int frame = over && !night.over && !night.won.empty() ? front_end::CupNight() : cup_night::kOff;
    if (frame != s_frame) s_frame = frame, s_since = NowFrames();
    g_half.on = frame != cup_night::kOff;
    g_half.night = frame >= cup_night::kIn;
    g_half.frame = frame;
    g_half.at = static_cast<float>(frame) + (frame > 0 && frame < cup_night::kDone ? std::clamp(NowFrames() - s_since, 0.0f, 1.0f) : 0.0f);
    g_half.reveal = g_half.on ? cup_night::RevealOf(night) : cup_night::Reveal{};
    g_half.team = g_half.on ? night.won.back().team : -1;
    g_half.red.clear();
    if (g_half.team == cup_score::kBothTeams) {
        for (const cup_score::Row& row : night.cup.rows) {
            if (row.team == 0) g_half.red.push_back(row.id);
        }
    }
}
// Row `row` of `rows` on its way out or in, as a page's (page_change.h), and the light on it.
void PlaceHalfRow(const std::string& id, int row, int rows, uint32_t player) {
    Rml::Element* const e = Find(id);
    if (e == nullptr) return;
    const float f = g_half.at - static_cast<float>(g_half.night ? cup_night::kIn : cup_night::kStill);
    const float off = g_half.on && f >= 0.0f ? page_change::Offset(f, page_change::RowDelay(row, rows, false), g_half.night, false) * PageSlide() : 0.0f;
    if (off != 0.0f) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "translateX(%.1fdp)", off);
        e->SetProperty("transform", buf);
        e->SetAttribute("data-half", true);
    } else if (e->HasAttribute("data-half")) {
        e->RemoveAttribute("data-half");
        e->RemoveProperty("transform");
    }
    const bool gold = g_half.night && player != 0 && g_half.reveal.Gold(player, g_half.frame);
    if (gold) {
        const bool won = g_half.reveal.Won(player); // (the shine and the bright frame are theirs, the light going by is plain)
        const Shine& s = g_half.Light(player);
        e->SetProperty("decorator", won ? Shining(s) : "linear-gradient(90deg, " + std::string(s.plain) + ", " + s.plain + ")");
        e->SetProperty("border-color", won ? s.frame : s.plainFrame);
    } else if (e->GetLocalProperty("decorator") != nullptr) {
        e->RemoveProperty("decorator");
        for (const char* side : {"border-top-color", "border-right-color", "border-bottom-color", "border-left-color"}) e->RemoveProperty(side);
    }
}
void PlaceCountLight(const std::string& light, const std::string& number, const std::string& word, uint32_t player); // below, by the buttons' lights

// 2 to 4 players: a card each in place of the table (doc 119). Between races and at the cup's end the cup's races, at the
// night's its cups.
void DrawCupCards(bool over, const cup_score::Night& night, const std::vector<TableRow>& rows, const front_end_layout::CupPage& at) {
    using namespace front_end_layout;
    const cup_score::Cup& cup = night.cup;
    const bool nightEnd = over && (night.over || g_half.night);
    const int count = static_cast<int>(rows.size());
    const bool vr = !g_half.night && std::any_of(rows.begin(), rows.end(), [&](const TableRow& t) { return VrRowOf(night, t) != nullptr; });
    const int length = nightEnd ? static_cast<int>(night.won.size()) : cup.length, done = nightEnd ? length : cup.race;
    int digitsMost = 1;
    for (const TableRow& t : rows) digitsMost = std::max(digitsMost, static_cast<int>(std::to_string(nightEnd ? t.coins : t.total).size()));
    const CupCards c = CupCardsFor(over ? at.tableW : at.w, count, cup.coins && !nightEnd, vr, length, digitsMost, nightEnd);
    const Squares sq = SquaresFor(c.w - 4 - 16, c.rows * c.pitch - 6, c.squares);
    int wrong = 0; // (the check: as many lit places as cups)
    const int in = c.w - 4, right = in - c.inset;
    const auto put = [&](const std::string& id, int x, int y, int w, int h, float size, const char* cls, const std::string& text) {
        SetBox(id, x, y, std::max(w, 10), h);
        SetProp(id, "line-height", std::to_string(h) + "dp");
        SetClasses(id, cls);
        SetText(id, text);
        FitText(id, w, size);
    };
    int tall = kTallPercent; // (one size for the models: the tallest one's)
    const auto seated = [&](const TableRow& t) { return t.playing && front_end::CardOf(t.player->port) == t.player->card; };
    for (const TableRow& t : rows) {
        if (seated(t)) tall = std::max(tall, TallPercent(t.player->card, front_end::VehicleOf(t.player->port)));
    }
    // (Its picture as wide as the widest vehicle needs; most take less, so beside the total it is a little larger.)
    const int model = std::min(c.kartW * 100 / (c.side ? 73 : 78), c.kartH * 100 / tall);
    float names = c.courseText; // (one size for every course)
    std::unordered_map<std::string, float> fits; // (what each name has room for)
    std::array<std::string, 4 * kCupCardRaces> cells;
    int models = 0;
    for (int k = 0; k < 4; ++k) {
        const std::string n = std::to_string(k);
        SetClass("cdR" + n, "hide", k >= count);
        if (k >= count) continue;
        const TableRow& t = rows[static_cast<size_t>(k)];
        const char* const st = t.live || t.lit ? "t-lit" : "t-white";
        const std::string how = st;
        SetClasses("cdR" + n, "ccard " + (t.playing ? "pl " + ColourClass(front_end::TableNumber(*t.player)) + (t.lit ? " lit" : "") : std::string("glass left")));
        SetBox("cdR" + n, at.x + k * (c.w + c.step), kCupTop, c.w, c.h);
        PlaceHalfRow("cdR" + n, 0, 1, t.player->id);
        const bool waits = g_half.night && !g_half.reveal.Shown(t.player->id, g_half.frame); // (this cup isn't on their card yet)
        const int cupsNow = g_half.night ? g_half.reveal.Cups(*t.player, g_half.frame) : t.coins;
        put("cdP" + n, c.inset, c.nameY < 40 ? c.nameY : 0, c.nameY < 40 ? c.nameX - c.inset - 8 : in - 130, c.nameY < 40 ? c.nameH : 64, c.placeText, ("cl " + how).c_str(), Ordinal(t.rank));
        SetClasses("cdT" + n, t.playing && front_end::TableNumber(*t.player) >= 0 ? "tag " + ColourClass(front_end::TableNumber(*t.player)) : "tag hide");
        SetBox("cdT" + n, in - 96, 20);
        SetText("cdT" + n, NumberText(front_end::TableNumber(*t.player)));
        put("cdN" + n, c.nameX, c.nameY, c.nameW, c.nameH, c.nameText, ("cl " + how).c_str(), NightName(*t.player, t.playing));
        // The vehicle in the middle of its area (its picture: the figure from 94% down up to `tall`).
        const std::string posed = seated(t) ? PosedModel(t.player->port) : std::string();
        const int s = posed.empty() ? kSuddenIcon : model, figure = posed.empty() ? s : s * tall / 100;
        SetBox("cdF" + n, c.kartX + (c.kartW - s) / 2, c.kartY + (c.kartH - figure) / 2 + figure - (posed.empty() ? s : s * 94 / 100), s, s);
        SetSrc("cdF" + n, posed.empty() ? NightFace(*t.player, t.playing) : posed);
        models += posed.empty() ? 0 : 1;
        const cup_score::Row* const rated = g_half.night ? nullptr : VrRowOf(night, t);
        SetClass("cdV" + n, "hide", rated == nullptr);
        SetClass("cdW" + n, "hide", rated == nullptr);
        if (rated != nullptr) { // ("5130 VR  +130": two texts, so the count doesn't move the change)
            const std::string moved = VrChange(*rated), change = c.vrShort ? "" : moved;
            const std::string now = !c.vrShort ? std::to_string(VrShown(*rated)) + " VR" : moved.empty() ? "" : moved + " VR";
            const int changeW = change.empty() || c.vrTwo ? 0 : static_cast<int>(c.vrText * 2.4f), nowW = static_cast<int>(c.vrText * 4.2f), line = c.vrTwo ? c.vrH / 2 : c.vrH;
            if (c.side) {
                put("cdV" + n, right - changeW - std::min(nowW, c.totalW - changeW), c.vrY, std::min(nowW, c.totalW - changeW), line, c.vrText, "cr t-white", now);
                put("cdW" + n, c.vrTwo ? right - nowW : right - changeW, c.vrTwo ? c.vrY + line : c.vrY, c.vrTwo ? nowW : changeW, line, c.vrText, "cr t-white", change);
            } else {
                const int first = c.vrShort ? c.totalW - 10 : std::min(nowW, c.totalW * 62 / 100);
                put("cdV" + n, c.inset, c.vrY, first, line, c.vrText, "cl t-white", now);
                put("cdW" + n, c.inset + first + 6, c.vrY, std::min(changeW, c.totalW - first - 6), line, c.vrText, "cl t-white", change);
            }
        }
        int litPlaces = 0;
        for (int i = 0; i < kCardSquares; ++i) { // (longer than there are squares: the last ones)
            const std::string id = "cdz" + std::to_string(k * kCardSquares + i);
            SetClass(id, "hide", i >= c.squares);
            if (i >= c.squares) continue;
            const size_t at2 = static_cast<size_t>(i + std::max(length - c.squares, 0));
            int place = 0;
            const bool wait = waits && at2 + 1 == static_cast<size_t>(length);
            if (nightEnd) place = wait ? 0 : night.won[at2].Of(t.player->id).place;
            else if (at2 < t.row->races.size() && t.row->races[at2].in) place = t.row->races[at2].place;
            const bool win = nightEnd ? night.won[at2].WonBy(t.player->id) && !wait : place == 1;
            litPlaces += win ? 1 : 0;
            PutSquare(id, sq, i, 8, c.rowY, place, win, front_end::TableNumber(*t.player));
        }
        const std::vector<cup_score::CardLine> lines = nightEnd || c.squares != 0 ? std::vector<cup_score::CardLine>{} : cup_score::CardLines(*t.row, done, c.rows);
        for (int r = 0; r < kCupCardRaces; ++r) {
            const std::string m = std::to_string(k * kCupCardRaces + r);
            const int y = c.rowY + r * c.pitch;
            const bool used = c.squares != 0 ? false : nightEnd ? r < std::min(length, c.rows) : r < static_cast<int>(lines.size());
            for (const char* id : {"cdc", "cdq", "cdg", "cdi", "cdo"}) SetClass(id + m, "hide", !used);
            SetClasses("cdr" + m, r >= c.rows || c.squares != 0 ? "cell hide" : used ? "cell" : "cell none"); // (a race to come: its strip, faint)
            if (r < c.rows) SetBox("cdr" + m, 6, y, in - 12, c.rowH);
            if (!used) continue;
            const cup_score::CardLine line = nightEnd ? cup_score::CardLine{length - 1 - r, {}} : lines[static_cast<size_t>(r)];
            const int race = line.race;
            std::string label = nightEnd ? "Cup " + std::to_string(night.won[static_cast<size_t>(race)].number)
                                         : std::string(cup.battle ? "Battle " : "Race ") + std::to_string(race + 1);
            std::string place, points, coins;
            bool best = false, grey = false;
            if (nightEnd) {
                const cup_score::Won& w = night.won[static_cast<size_t>(race)];
                const cup_score::Finish f = w.Of(t.player->id);
                const bool wait = waits && race == length - 1;
                best = w.WonBy(t.player->id) && !wait;
                litPlaces += best ? 1 : 0;
                grey = f.id == 0; // (they weren't in it)
                place = f.place > 0 && !wait ? Ordinal(f.place) : "";
                if (!grey && !wait) points = std::to_string(f.points);
            } else {
                const int course = cup.courses[static_cast<size_t>(race)];
                if (course >= 0) label = course >= 0x20 ? ArenaName(static_cast<uint32_t>(course) - 0x20u) : CourseName(static_cast<uint32_t>(course));
                const cup_score::Past& x = line.past;
                grey = !x.in; // (they weren't in it: nothing, not a zero)
                if (x.in) {
                    best = x.place == 1;
                    place = x.place > 0 ? Ordinal(x.place) : "";
                    points = "+" + std::to_string(x.Total()); // (with its coins, as the total below counts them)
                    coins = std::to_string(x.coins);
                }
            }
            const int nameW = c.courseW;
            const bool two = c.two;
            const int nameH = two ? c.nameLine : c.rowH;
            SetBox("cdc" + m, c.inset, two ? y + 1 : y, nameW, nameH);
            SetProp("cdc" + m, "line-height", std::to_string(nameH) + "dp");
            SetClasses("cdc" + m, grey ? "cl t-dim" : "cl t-white");
            SetText("cdc" + m, label);
            if (Rml::Element* e = Find("cdc" + m); e != nullptr && e->IsVisible(true)) { // (as FitText measures)
                const float now = e->GetComputedValues().font_size();
                int width = Rml::ElementUtilities::GetStringWidth(e, label);
                if (const std::string bare = WithoutConsole(label); !nightEnd && width > 0 && bare != label && now * static_cast<float>(nameW) * 0.95f < c.vrText * static_cast<float>(width)) {
                    SetText("cdc" + m, bare); // (too long for the card at the size of the lines above it)
                    width = Rml::ElementUtilities::GetStringWidth(e, bare);
                }
                if (width > 0 && now > 0.0f) {
                    const float fit = now * static_cast<float>(nameW) * 0.95f / static_cast<float>(width);
                    fits[label] = fits.count(label) != 0 ? std::min(fits[label], fit) : fit;
                    cells[static_cast<size_t>(k * kCupCardRaces + r)] = label;
                }
            }
            const int low = two ? y + c.nameLine - 1 : y, lowH = two ? c.rowH - c.nameLine : c.rowH;
            put("cdq" + m, two ? c.inset : c.place - c.placeW, low, c.placeW, lowH, c.racePlaceText,
                (std::string(two ? "cl" : "cr") + (best ? " t-focus" : " t-white")).c_str(), place); // (on a line of its own: under the name's start)
            put("cdg" + m, c.points - c.pointsW, low, c.pointsW, lowH, c.pointsText, "cr t-white", points);
            const bool coin = c.coins != 0 && !coins.empty();
            SetClass("cdi" + m, "hide", !coin);
            SetClass("cdo" + m, "hide", !coin);
            if (coin) {
                SetBox("cdi" + m, c.coins, low + (lowH - c.icon) / 2, c.icon, c.icon);
                put("cdo" + m, c.coins + c.icon + 3, low, c.coinW - c.icon - 3 + 4, lowH, c.coinText, "cl t-white", coins);
            }
        }
        if (nightEnd && length <= kCardSquares && litPlaces != cupsNow) ++wrong;
        // The total, and how far behind; the night's end: the cups, and the points (or what else ordered them).
        const int big = nightEnd ? cupsNow : t.total;
        const std::string unit = nightEnd ? (big == 1 ? "cup" : "cups") : big == 1 ? "pt" : "pts";
        int unitAt = c.side ? right - c.unitW : c.inset + (c.totalText > 0 ? static_cast<int>(std::to_string(big).size()) * static_cast<int>(c.totalText) * 58 / 100 + 12 : 0);
        const int drop = Nearest((SizeOf("cdO" + n, c.totalText) - SizeOf("cdU" + n, c.unitText)) * front_end_font::Feet()); // (both on one line at their feet)
        put("cdO" + n, c.side ? unitAt - 8 - c.numberW : c.inset, c.totalY, c.side ? c.numberW : unitAt - 6 - c.inset, c.totalH, c.totalText, ((c.side ? "cr " : "cl ") + how).c_str(), std::to_string(big));
        if (Rml::Element* e = Find("cdO" + n); !c.side && e != nullptr && e->IsVisible(true)) { // (from the card's left edge, the unit right after it)
            const int width = static_cast<int>(static_cast<float>(Rml::ElementUtilities::GetStringWidth(e, std::to_string(big))) / Dp());
            if (width > 0) unitAt = std::min(unitAt, c.inset + width + 10);
        }
        put("cdU" + n, unitAt, c.totalY + drop, c.unitW, c.totalH, c.unitText, ("cl " + how).c_str(), unit);
        PlaceCountLight("cdL" + n, "cdO" + n, "cdU" + n, t.player->id);
        const std::string behind = nightEnd ? (t.words != nullptr ? std::string(t.words) : std::to_string(t.total) + (t.total == 1 ? " pt" : " pts"))
                                   : !t.here ? "left" : t.gap > 0 ? std::to_string(t.gap) + " behind" : t.rank > 1 ? "level" : "";
        const char* const align = !nightEnd ? (c.under ? "cl t-white" : "cr t-white") : t.live && t.words != nullptr ? "cl t-lit" : "cl t-white";
        put("cdG" + n, c.behindX, c.behindY, c.behindW, c.behindH, c.behindText, align, behind);
    }
    // One size for the page's names. If one name alone would hold them down, that one is smaller and the others keep theirs.
    const float most = names;
    std::string longest;
    for (const auto& [name, fit] : fits) {
        if (longest.empty() || fit < fits[longest]) longest = name;
    }
    for (const auto& [name, fit] : fits) {
        if (name != longest || fits.size() == 1) names = std::min(names, fit);
    }
    for (int m = 0; m < 4 * kCupCardRaces; ++m) {
        const std::string& name = cells[static_cast<size_t>(m)];
        const float size = !name.empty() && name == longest ? std::min(most, std::min(names, fits[name])) : names;
        SetProp("cdc" + std::to_string(m), "font-size", std::to_string(static_cast<int>(size)) + "dp");
    }
    static int s_models = -1; // (the check: every model up)
    if (models != s_models) RT_LOGF("front-end", "front end: %s: %d of %d cards with their models%c", over ? "the end" : "standings", models, count, 10);
    s_models = models;
    static int s_nights = 0; // (cups and forms, once each)
    if (const int now = nightEnd ? length * 10 + count : 0; now != s_nights) {
        s_nights = now;
        if (now != 0) RT_LOGF("front-end", "front end: the night's cards: %d cups as %s, %s%c", length, c.squares != 0 ? "squares" : "rows", wrong == 0 ? "every card lights as many as it won" : "WRONG: a card lights another number than it won", 10);
    }
}

// (The night's table with its cups as squares in the rows, in place of the last race's VR; MKW_NIGHT_TABLE_SQUARES=0: the VR.)
bool g_nightTable = false; // (it shows them now)

// The table: the standings (over: false; each race's gains and the gaps), or the cup's or the night's end.
void DrawTable(bool over) {
    using namespace front_end_layout;
    CupPage at = CupFor(g_shape);
    const cup_score::Night night = front_end::NightNow();
    const cup_score::Cup& cup = night.cup;
    StepCupHalf(night, over);
    PlaceFrame(at.w + 60);
    std::vector<TableRow> rows;
    const std::vector<const cup_score::Row*> table = cup.Table(); // (the CPUs too)
    const std::vector<cup_score::Player> standing = night.Standing();
    const int canWin = night.CanWinCount();
    const int nightLeaders = night.over ? night.NightLeaders() : 0; // (more than one: the night is a tie)
    if (over && (night.over || g_half.night)) { // the night: cups won, then points
        for (const cup_score::Player& p : standing) {
            if (!night.Listed(p)) continue;
            TableRow t;
            t.player = &p;
            t.playing = night.Playing(p.id);
            t.coins = p.cups;
            t.total = p.points;
            // (Level on cups and points: the same place. A tie nobody is here to settle: all first. Sudden death settled the rest,
            // also with one leader here and no race: nobody shares their first place.)
            const int place = static_cast<int>(rows.size()) + 1;
            const bool same = !rows.empty() && rows.back().coins == t.coins && rows.back().total == t.total && place > std::max(static_cast<int>(night.sudden.rows.size()), night.sudden.Over() ? 2 : 0);
            t.rank = nightLeaders > 1 && place <= nightLeaders ? 1 : same ? rows.back().rank : place;
            t.live = t.lit = t.rank == 1;
            // (The leaders level on cups: the race ordered them, not their points; who left before it is under them.)
            if (night.sudden.Over() && p.cups == standing[0].cups) {
                const std::vector<cup_score::Row>& raced = night.sudden.rows;
                const bool in = std::any_of(raced.begin(), raced.end(), [&](const cup_score::Row& r) { return r.id == p.id; });
                if (in && raced.size() > 1) t.words = t.live ? "won sudden death" : "sudden death";
                else if (!in && !t.playing) t.words = "left";
            }
            rows.push_back(t);
        }
    } else {
        const auto add = [&](const cup_score::Row& x, int rank, int lead, bool live) {
            TableRow t;
            t.row = &x;
            t.player = night.Find(x.id);
            t.playing = x.here;
            t.rank = rank;
            t.gained = x.LastTotal(); // (with its coins, as on the cards)
            t.coins = over ? x.coins : x.lastCoins;
            t.total = x.Total();
            t.gap = lead - x.Total();
            t.here = x.here;
            t.live = live;
            t.lit = rank == 1;
            if (t.player != nullptr || t.Cpu()) rows.push_back(t);
        };
        if (cup.teams) { // each team, the leading one first, then its players
            for (int k = 0; k < 2; ++k) {
                const int team = k == 0 ? cup.leadTeam : 1 - cup.leadTeam;
                const size_t i = static_cast<size_t>(team);
                TableRow t;
                t.team = team;
                t.rank = cup.teamsLevel ? 1 : k + 1; // (level: both first, and at the end both win)
                t.gained = cup.TeamLastTotal(team);
                t.coins = over ? cup.teamCoins[i] : cup.teamLastCoins[i];
                t.total = cup.TeamTotal(team);
                t.gap = cup.TeamTotal(cup.leadTeam) - t.total;
                t.live = t.lit = t.rank == 1;
                rows.push_back(t);
                for (const cup_score::Row* x : table) {
                    if (x->team == team) add(*x, 0, 0, false);
                }
            }
        } else {
            for (size_t i = 0; i < table.size(); ++i) add(*table[i], static_cast<int>(i) + 1, table[0]->Total(), over ? i == 0 : night.CanWin(i));
        }
    }
    // More rows than fit: whoever left goes first, from the bottom, never someone playing (or a team's row).
    cup_score::Trim(rows, static_cast<size_t>(kCupRowsMost), [](const TableRow& t) { return t.team < 0 && !t.playing; });
    const bool cards = (night.AsCards() || g_half.night) && !rows.empty() && rows.size() <= cup_score::Night::kCards;
    if (cards && over) at = CardsPage(at, static_cast<int>(rows.size()));
    if (cards) DrawCupCards(over, night, rows, at);
    for (int k = 0; k < 4 && !cards; ++k) SetClass("cdR" + std::to_string(k), "hide", true);
    const int count = std::min(static_cast<int>(rows.size()), kCupRowsMost);
    const bool levelTop = cup.teams ? cup.TeamTotal(0) == cup.TeamTotal(1) : table.size() > 1 && table[0]->Total() == table[1]->Total();
    // The night: a small gap between those who won a cup and those who didn't.
    const bool nightEnd = over && (night.over || g_half.night);
    const int withCups = nightEnd ? static_cast<int>(std::count_if(rows.begin(), rows.begin() + count, [](const TableRow& t) { return t.coins > 0; })) : 0;
    const bool gapped = withCups > 0 && withCups < count;
    // The end tables: each winner's row larger, not only lit, and the night's a little for anyone with a cup (the user, Dec 24).
    const int winners = over ? static_cast<int>(std::count_if(rows.begin(), rows.begin() + count, [](const TableRow& t) { return t.live; })) : 0;
    const int others = std::max(withCups - winners, 0);
    const EndRows size = EndRowsFor(winners, others, count - winners - others, gapped ? kNightGap : 0);
    const int w = over ? at.tableW : at.w;
    int top = kCupTop;
    const bool showCoins = cup.coins && !nightEnd;
    static const bool s_squares = [] { const char* v = EnvSwitches::Get("MKW_NIGHT_TABLE_SQUARES"); return v == nullptr || *v != '0'; }();
    const int nightCups = static_cast<int>(night.won.size());
    g_nightTable = s_squares && nightEnd && !cards;
    const bool vr = !g_nightTable && std::any_of(rows.begin(), rows.begin() + count, [&](const TableRow& t) { return VrRowOf(night, t) != nullptr; });
    const NightColumns nc = g_nightTable ? NightSquareColumnsFor(at.tableW) : NightColumnsFor(at.tableW, vr);
    int mostWon = 0;
    bool anyWords = false;
    for (int i = 0; i < count && g_nightTable; ++i) mostWon = std::max(mostWon, rows[static_cast<size_t>(i)].coins), anyWords = anyWords || rows[static_cast<size_t>(i)].words != nullptr;
    const NightSquares ns = g_nightTable ? NightSquaresFor(at.tableW, size.low, nightCups, mostWon, anyWords) : NightSquares{};
    int unlit = 0; // (the check: a row with another number of lit squares than cups)
    static std::array<int, kCupRowsMost> s_shown{}; // (how many squares each row shows)
    const EndColumns ec = EndColumnsFor(at.tableW, vr);
    const TableColumns tc = TableColumnsFor(at, size.low, vr); // (between races the rows are all one height)
    for (int i = 0; i < kCupRowsMost; ++i) {
        const std::string n = std::to_string(i);
        SetClass("cuR" + n, "hide", i >= count || cards);
        if (i >= count || cards) continue;
        const TableRow& t = rows[static_cast<size_t>(i)];
        // (`out`: a larger row is wider, its pieces stay where the others' are. What ordered them, before the cups, stays small.)
        const int h = over && t.live ? size.win : nightEnd && t.coins > 0 ? size.cup : size.low;
        const int out = h == size.low ? 0 : t.live ? kWinnerOut : kCupOut;
        const int more = 100 * h / size.low - 100; // (% larger, up to 25: the place, face and tag closer together by it)
        const float small = static_cast<float>(size.low) / 56.0f, k = static_cast<float>(h) / 56.0f;
        if (gapped && i == withCups) top += kNightGap;
        SetBox("cuR" + n, at.x - out, top, w + 2 * out, h);
        PlaceHalfRow("cuR" + n, i, count, t.player != nullptr ? t.player->id : 0u);
        const bool waits = g_half.night && !g_half.reveal.Shown(t.player->id, g_half.frame); // (this cup isn't in their row yet)
        const int cupsNow = g_half.night ? g_half.reveal.Cups(*t.player, g_half.frame) : t.coins;
        top += h + 6;
        SetClasses("cuR" + n, t.team >= 0 ? std::string(t.team == 0 ? "crow glass tred" : "crow glass tblue") : (t.playing && !t.Cpu() ? "crow pl " + ColourClass(front_end::TableNumber(*t.player)) + (t.lit ? " lit" : "") : std::string("crow glass")) + (t.here ? "" : " left"));
        const char* const st = t.live ? "t-lit" : "t-white";
        const std::string right = "cr ", leftText = "cl ";
        // (Across: the places of the mockup, squeezed or spread with the page past the names.)
        const auto x = [&](int x16) { return over ? x16 * w / 1190 + out : at.At(x16); };
        const int name = (t.team >= 0 ? 124 : 272) + out, coinsEnd = ec.coins + out, first = nightEnd ? (vr && (nc.vr != 0 || t.words == nullptr) ? nc.change - kVrChangeW : t.words != nullptr ? nc.words : nc.points - NightColumns::kPointsW) - 8 + out
                                                                       : over ? (showCoins ? coinsEnd - 80 : ec.total + out - 120) : vr ? tc.coin - 8 : x(800);
        // The last race's VR, one size in every row: the change, the new number, its unit.
        const cup_score::Row* const rated = g_nightTable ? nullptr : VrRowOf(night, t);
        const int change = nightEnd ? nc.change : over ? ec.change : tc.change, number = nightEnd ? nc.vr : over ? ec.vr : tc.vr, unit = nightEnd ? nc.vrUnit : over ? ec.unit : tc.unit;
        const bool rate = rated != nullptr && !(nightEnd && number == 0 && t.words != nullptr); // (a narrow table: sudden death's words are there)
        for (const char* id : {"cuX", "cuY", "cuZ"}) SetClass(id + n, "hide", !rate || (id[2] == 'Y' && number == 0) || (id[2] == 'X' && !rated->vrMoved));
        if (rate) {
            if (rated->vrMoved && number != 0) PlaceText("cuX" + n, change - kVrChangeW + out, kVrChangeW, h, 45.3f * small, "cr sub t-white", VrChange(*rated));
            const PairText vrWord{"cuZ" + n, "cl sub t-white", "VR", unit + out, kVrUnitW, 32 * small};
            if (number != 0) PlacePair({"cuY" + n, "cr sub t-white", std::to_string(VrShown(*rated)), number + out, kVrW, 48 * small}, vrWord, h);
            else if (rated->vrMoved) PlacePair({"cuX" + n, "cr sub t-white", VrChange(*rated), change + out, kVrChangeW, 48 * small}, vrWord, h);
        }
        PlaceText("cuP" + n, 0, 104 + out - more * 4 / 25, h, 50 * k, (right + st).c_str(), t.rank > 0 ? Ordinal(t.rank) : "");
        SetClass("cuF" + n, "hide", t.team >= 0);
        SetClass("cuT" + n, "hide", t.team >= 0 || !t.playing || t.Cpu());
        if (t.team < 0) {
            const int face = std::min(h * 52 / 56, 60), th = std::min(34 + more * 6 / 25, h - 8), tw = 78 + more * 12 / 25;
            SetBox("cuF" + n, 146 + out - face / 2 - more * 2 / 25, (h - face) / 2 - 2, face, face);
            SetSrc("cuF" + n, RowFace(t.row, t.player, t.playing));
            const int number = t.Cpu() ? -1 : front_end::TableNumber(*t.player);
            SetClasses("cuT" + n, "tag " + ColourClass(number) + (t.playing && number >= 0 ? "" : " hide"));
            SetBox("cuT" + n, 180 + out - more * 6 / 25, (h - th) / 2 - 2, tw, th);
            SetProp("cuT" + n, "font-size", std::to_string(36 + more * 6 / 25) + "dp");
            SetProp("cuT" + n, "line-height", std::to_string(th - 4) + "dp");
            SetText("cuT" + n, NumberText(number));
        }
        PlaceText("cuN" + n, name, (ns.count > 0 ? ns.x - 8 + out : first) - name, h, 56.7f * k, (leftText + (t.team == 0 ? "t-red" : t.team == 1 ? "t-blue" : st)).c_str(),
                  t.team >= 0 ? (t.team == 0 ? "Red Team" : "Blue Team") : RowName(t.row, t.player, t.playing));
        int shown = 0, lit = 0;
        if (g_nightTable && t.player != nullptr) {
            const Squares q{kTableSquares, ns.w, h - 8, ns.gap, 0, 0, ns.text, true};
            for (int c = 0; c < nightCups && shown < ns.count; ++c) { // (longer than there is room for with places: the cups won alone)
                const cup_score::Won& cupWon = night.won[static_cast<size_t>(c)];
                const bool wait = waits && c == nightCups - 1, win = cupWon.WonBy(t.player->id) && !wait;
                if (ns.tally && !win) continue;
                lit += win ? 1 : 0;
                PutSquare("cuz" + std::to_string(i * kTableSquares + shown), q, shown, ns.x + out, 2, ns.tally || wait ? 0 : cupWon.Of(t.player->id).place, win, front_end::TableNumber(*t.player));
                ++shown;
            }
            unlit += lit != cupsNow ? 1 : 0;
        }
        for (int c = shown; c < s_shown[static_cast<size_t>(i)]; ++c) SetClass("cuz" + std::to_string(i * kTableSquares + c), "hide", true);
        s_shown[static_cast<size_t>(i)] = shown;
        if (nightEnd) { // (cups decide the night: big, at the right. What ordered those level on them: small, before it)
            SetClass("cuA" + n, "hide", t.words != nullptr);
            if (t.words == nullptr) PlacePair({"cuA" + n, "cr sub t-white", std::to_string(t.total), nc.points + out, NightColumns::kPointsW, 46 * small},
                                              {"cuC" + n, "cl sub t-white", t.total == 1 ? "pt" : "pts", nc.unit + out, NightColumns::kUnitW, 32 * small}, h);
            else { // (the winner's words are longer: the room their name leaves)
                const int room = std::max(nc.right - nc.words, t.live && !g_nightTable ? nc.right + out - name - TextWidth("cuN" + n) - 16 : 0);
                PlaceText("cuC" + n, nc.right + out - room, room, h, 40 * small, t.live ? "cr t-lit" : "cr sub t-white", t.words);
            }
            SetClass("cuI" + n, "hide", true);
            SetClass("cuG" + n, "hide", true);
            const std::string how = std::string(cupsNow == 0 ? "none " : "") + st;
            PlacePair({"cuO" + n, right + how, std::to_string(cupsNow), nc.cups + out, NightColumns::kCupsW, 63 * k},
                      {"cuU" + n, leftText + how, cupsNow == 1 ? "cup" : "cups", nc.cupsUnit + out, NightColumns::kCupsUnitW, 38 * k}, h);
            PlaceCountLight("cuL_" + n, "cuO" + n, "cuU" + n, t.player->id);
            continue;
        }
        SetClass("cuA" + n, "hide", over || !tc.gains);
        if (!over && tc.gains) PlaceText("cuA" + n, tc.points - tc.pointsW, tc.pointsW, h, 56.7f * k, "cr t-white", t.here ? "+" + std::to_string(t.gained) : "");
        const bool coins = showCoins && (over || t.here) && !t.Cpu(); // (CPUs' coins don't count)
        SetClass("cuC" + n, "hide", !coins);
        SetClass("cuI" + n, "hide", !coins);
        if (coins && !over) {
            PlaceText("cuC" + n, tc.number, tc.numberW, h, 45.3f * k, "cl t-white", std::to_string(t.coins));
            SetBox("cuI" + n, tc.coin, (h - tc.icon) / 2 - 2, tc.icon, tc.icon);
        } else if (coins) {
            const int edge = coinsEnd, room = 66, icon = h * 46 / 56;
            PlaceText("cuC" + n, edge - room, room, h, 50 * k, "cr t-white", std::to_string(t.coins));
            SetBox("cuI" + n, edge - room - icon + 14, (h - icon) / 2 - 2, icon, icon);
        }
        const int total = over ? ec.total + out : tc.total;
        PlacePair({"cuO" + n, right + st, std::to_string(t.total), total, 110, 63 * k}, {"cuU" + n, leftText + st, t.total == 1 ? "pt" : "pts", total + 9, 70, 38 * k}, h);
        SetClass("cuG" + n, "hide", over);
        if (!over) {
            const std::string gap = !t.here ? "left" : t.team < 0 && cup.teams ? "" : t.gap == 0 ? (t.rank == 1 && !levelTop ? "leads" : "level") : std::to_string(t.gap) + " behind";
            PlaceText("cuG" + n, tc.gap, x(1770) - tc.gap, h, 45.3f * k, (right + (t.live ? "t-lit" : "t-dim")).c_str(), gap);
        }
    }
    if (!g_half.night) NoteVrCounted(night, rows, over);
    // The line under the last one who can still win (when someone can't).
    const bool line = !over && canWin > 0 && canWin < count;
    static int s_table = 0; // (the check, once for each number of cups)
    static int s_wrong = 0; // (a cup's reveal: the rows wrong in any of its frames, said once it has landed)
    s_wrong = !g_half.night || g_half.frame == cup_night::kIn ? 0 : s_wrong + unlit;
    const bool steps = g_half.night && g_half.frame < g_half.reveal.Last();
    if (g_half.night) unlit = s_wrong;
    if (const int now = steps ? s_table : g_nightTable ? nightCups * 100 + count : 0; now != s_table) {
        s_table = now;
        if (now != 0) RT_LOGF("front-end", "front end: the night's table: %d cups as %s, %s%c", nightCups, ns.tally ? "a tally" : "places", unlit == 0 ? "every row lights as many as it won" : "WRONG: a row lights another number than it won", 10);
    }
    SetClass("cuLine", "hide", !line || cards);
    if (line && !cards) SetBox("cuLine", at.x, kCupTop + canWin * (size.low + 6) - 5, w, 5);
    for (const char* id : {"cuS", "cubtn0", "cubtn1"}) SetClass(id, "hide", !over || (id[2] == 'b' && id[5] != '0' && (night.over || front_end::LinkFollows())));
    const std::string cupName = "Cup " + std::to_string(cup.number);
    const char* const race = cup.battle ? "battle" : "race";
    if (!over) {
        SetText("title", cupName + ": " + race + " " + std::to_string(cup.race) + " of " + std::to_string(cup.length));
        const int left = night.RacesLeft();
        // (The cup's twist by name; once someone can't win, who still can.)
        std::string band = cup.coins && front_end::CupTwist() != 0 && !line ? std::string(kTwists[(front_end::CupTwist() - 1) % 5].name) : "";
        if (line) {
            band += (left == 1 ? std::string("One") : std::to_string(left)) + " " + race + (left == 1 ? "" : "s") + " left";
            if (canWin == 1) band += ": " + RowName(table[0], night.Find(table[0]->id), table[0]->here) + " can't be caught.";
            else band += ": the top " + std::to_string(canWin) + " can still win.";
        }
        SetText("band", band + (band.empty() ? "" : band.back() == '.' ? "  " : ".  ") + "P" + N(front_end::PickerPort() + 1) + "'s B: join or leave.");
        FitBand(at.w + 60, 1180); // (on the dark band)
        return;
    }
    SetText("title", night.over ? "The night is over" : cupName + " is over");
    SetText("band", night.over ? "" : "B: join or change characters.");
    FitBand(at.w + 60);
    SetBox("cuS", at.sideX, 148, at.sideW, night.over ? 598 : 492); // (the night's end has one button)
    // Who has the plate: the night's winner, or all level; in Cup is over's second half that cup's.
    std::vector<const cup_score::Player*> best;
    for (int i = 0; i < nightLeaders; ++i) best.push_back(&standing[static_cast<size_t>(i)]);
    for (const uint32_t id : g_half.reveal.winners) {
        if (const cup_score::Player* const p = night.Find(id)) best.push_back(p);
    }
    const int leaders = static_cast<int>(best.size());
    const bool noList = (night.over && (cards || g_nightTable)) || g_half.on; // (the squares say who won which cup: the winner has the plate)
    const int winnerHigh = g_half.on ? 226 : noList ? 250 : kWinnerHigh, winnerFoot = g_half.on ? 298 : noList ? 388 : 250; // (two buttons: a lower plate)
    SetProp("cuH", "top", noList && !g_half.on ? "44dp" : "14dp");
    SetProp("cuWN", "top", std::to_string(winnerFoot + (noList ? 10 : -2)) + "dp");
    for (int i = 0; i < 12; ++i) SetClass("cuW" + std::to_string(i), "hide", i >= leaders);
    SetClass("cuWN", "hide", !night.over && !g_half.on);
    SetClass("cuWC", "hide", !night.over && !g_half.on);
    SetClass("cuWD", "hide", !night.over);
    // The plate's lines: a label, a face, words.
    const int value = at.sideW * 260 / 570;
    const auto put = [&](int i, int y, const std::string& label, const std::string& face, const std::string& words, const char* cls, float big = 54.0f) {
        const std::string n = std::to_string(i);
        const int room = value - 36 - (face.empty() ? 0 : 76); // (up to the face, or the words)
        SetBox("cuK" + n, 28, y - 30, room, 56);
        SetText("cuK" + n, label);
        FitText("cuK" + n, room, big - 4.0f);
        SetClass("cuE" + n, "hide", face.empty());
        if (!face.empty()) {
            const int size2 = static_cast<int>(big) - 2;
            SetBox("cuE" + n, value - 50 - size2 / 2, y - 1 - size2 / 2, size2, size2);
            SetSrc("cuE" + n, face);
        }
        SetBox("cuV" + n, value, y - 30, at.sideW - value - 24, 56);
        SetClasses("cuV" + n, std::string("cv ") + cls);
        SetText("cuV" + n, words);
        FitText("cuV" + n, at.sideW - value - 28, big);
    };
    const auto wonBy = [&](const cup_score::Won& w2, std::string& face) -> std::string {
        if (w2.team == cup_score::kBothTeams) return "Tie";
        if (w2.team >= 0) return w2.team == 0 ? "Red Team" : "Blue Team";
        const cup_score::Player* p = w2.winners.empty() ? nullptr : night.Find(w2.winners[0]);
        if (p == nullptr) return "";
        face = NightFace(*p, night.Playing(p->id));
        return NightName(*p, night.Playing(p->id));
    };
    int used = 0;
    if (night.over || g_half.on) {
        SetText("cuH", g_half.on ? "Tonight" : leaders > 1 ? "Tonight is a tie" : "Tonight's winner");
        if (!best.empty() && !night.won.empty()) {
            // The winner's face, or all of theirs, near the icons' own size: one row of up to 6, else two.
            const int faces = std::min(leaders, 12), across = faces > 6 ? (faces + 1) / 2 : faces;
            const int pitch = std::min(faces > 6 ? 90 : kSuddenIcon + 10, (at.sideW - 30) / across), face = pitch - (faces > 1 ? 6 : 10);
            for (int i = 0; i < faces; ++i) {
                const int row = i / across, inRow = row == 0 ? across : faces - across;
                // (One winner here: their 3D model on their vehicle, over the plate's middle; its picture's edges are empty.)
                const cup_score::Player& w1 = *best[static_cast<size_t>(i)];
                const std::string model = faces == 1 && night.Playing(w1.id) && front_end::CardOf(w1.port) == w1.card ? PosedModel(w1.port) : std::string();
                if (!model.empty()) {
                    const int s = std::min((at.sideW - 20) * 100 / 78, winnerHigh * 100 / TallPercent(w1.card, front_end::VehicleOf(w1.port)));
                    SetBox("cuW0", at.sideW / 2 - s / 2, winnerFoot - s * 94 / 100, s, s);
                    SetSrc("cuW0", model);
                    break;
                }
                const int mid = g_half.on ? 188 : noList ? 256 : 162, top = faces > 6 ? mid - pitch + row * pitch : mid - face / 2;
                SetBox("cuW" + std::to_string(i), at.sideW / 2 - inRow * pitch / 2 + i % across * pitch + (pitch - face) / 2, top, face, face);
                SetSrc("cuW" + std::to_string(i), NightFace(w1, night.Playing(w1.id)));
            }
            const cup_score::Won& lastCup = night.won.back();
            std::string names = NightName(*best[0], night.Playing(best[0]->id));
            if (g_half.on && lastCup.team >= 0) names = lastCup.team == cup_score::kBothTeams ? "Tie" : lastCup.team == 0 ? "Red Team" : "Blue Team";
            else if (leaders > 1 && leaders == count) names = "Everyone";
            else if (leaders > 3) names = std::to_string(leaders) + " players";
            else for (int i = 1; i < leaders; ++i) names += (i + 1 == leaders ? " and " : ", ") + NightName(*best[static_cast<size_t>(i)], night.Playing(best[static_cast<size_t>(i)]->id));
            SetText("cuWN", names);
            FitText("cuWN", at.sideW - 40, 83.1f);
            // How they won, and under it, smaller, the detail (the user, Dec 24: "3 cups, then sudden death" didn't read). A win in
            // sudden death is its own thing, gold: neither a fourth cup nor a cup's afterthought.
            const std::string cups = std::to_string(best[0]->cups) + (best[0]->cups == 1 ? " cup" : " cups");
            const bool raced = night.sudden.rows.size() > 1, stayed = !raced && night.sudden.Over();
            const std::string detail = leaders > 1 ? (night.tie ? "" : "They left before sudden death") : raced || stayed ? "Tied on " + cups : "";
            SetClasses("cuWC", raced ? "cm t-lit" : "cm t-white");
            SetText("cuWC", leaders > 1 ? cups + " each" : raced ? "Won sudden death" : stayed ? "Last leader here" : cups);
            SetProp("cuWC", "top", noList ? "486dp" : detail.empty() ? "346dp" : "328dp");
            SetProp("cuWD", "top", noList ? "540dp" : "384dp");
            if (g_half.on) { // (as the light lands; a team's players with the same number, else the rows say it)
                const bool same = std::all_of(best.begin(), best.end(), [&](const cup_score::Player* p) { return p->cups == best[0]->cups; });
                SetText("cuWC", g_half.frame < g_half.reveal.Landed() || !same ? "" : leaders > 1 ? cups + " each" : cups);
                SetProp("cuWC", "top", std::to_string(winnerFoot + 100) + "dp");
            }
            SetText("cuWD", detail);
            FitText("cuWD", at.sideW - 40, 40.0f);
            FitText("cuWC", at.sideW - 40, 50.0f);
        }
        const int cupsShown = noList ? 0 : static_cast<int>(std::min<size_t>(night.won.size(), 3)); // (the last ones, the newest first)
        for (int i = 0; i < cupsShown; ++i) {
            const cup_score::Won& cupWon = night.won[night.won.size() - 1 - static_cast<size_t>(i)];
            std::string face;
            const std::string who = wonBy(cupWon, face);
            put(used++, 516 + (2 * i - cupsShown + 1) * 26, "Cup " + std::to_string(cupWon.number), face, who, "t-dim", 44.0f);
        }
    } else {
        SetText("cuH", "Tonight");
        for (size_t i = night.won.size(); i-- > 0 && used < 3;) { // (the newest first, as on the night's cards: the user, Dec 25)
            std::string face;
            const std::string who = wonBy(night.won[i], face);
            put(used, 110 + 60 * used, "Cup " + std::to_string(night.won[i].number), face, who, "t-white");
            ++used;
        }
        // (The most cups; more level on them than there are lines: how many, not the first few.)
        int shown = 0;
        const int lines = cup.coins ? 2 : 3;
        const int level = standing.empty() ? 0 : static_cast<int>(std::count_if(standing.begin(), standing.end(), [&](const cup_score::Player& p) { return p.cups == standing[0].cups; }));
        for (const cup_score::Player& p : standing) {
            if (p.cups == 0 || shown >= lines) break;
            if (level > lines) {
                put(used++, 308, "Cups won", "", (level == static_cast<int>(standing.size()) ? std::string("Everyone ") : std::to_string(level) + " players: ") + std::to_string(p.cups), "t-focus");
                break;
            }
            put(used++, 308 + 44 * shown, shown == 0 ? "Cups won" : "", "", NightName(p, night.Playing(p.id)) + " " + std::to_string(p.cups), p.cups == standing[0].cups ? "t-focus" : "t-white");
            ++shown;
        }
        if (const std::vector<size_t> most = night.MostCoins(); cup.coins && !most.empty()) {
            // (Two level: both names, if they stay big enough to read across a room; else how many, as the cups won above.)
            constexpr size_t kTwoNames = 12; // (letters)
            const auto name = [&](size_t i) { return NightName(*night.Find(cup.rows[most[i]].id), cup.rows[most[i]].here); };
            const std::string who = most.size() == 1 ? name(0) + " " : most.size() == 2 && name(0).size() + name(1).size() <= kTwoNames ? name(0) + ", " + name(1) + ": "
                                  : most.size() == cup.rows.size() ? std::string("Everyone ") : std::to_string(most.size()) + " players: ";
            put(used++, 440, "Most coins", "", who + std::to_string(cup.rows[most[0]].coins), "t-focus");
        }
    }
    for (; used < 7; ++used) put(used, 110, "", "", "", "t-white");
    SetProp("cuL0", "top", night.over ? "434dp" : "272dp");
    SetClass("cuL0", "hide", noList);
    SetClass("cuL1", "hide", noList || night.over || !cup.coins);
    SetProp("cuL1", "top", "392dp");
    const uint32_t pick = night.over ? 0u : front_end::CupOverPick();
    SetText("cubtn0", night.over ? "OK" : "Next cup");
    for (uint32_t b = 0; b < (night.over || front_end::LinkFollows() ? 1u : 2u); ++b) {
        const int h = b == 0 ? 130 : 90; // (the two reach down to the cards' and the table's foot)
        SetClasses("cubtn" + N(b), pick == b ? "cbtn opt picked t-lit" : "cbtn opt t-dim");
        SetBox("cubtn" + N(b), at.sideX, night.over ? 762 : b == 0 ? 656 : 802, at.sideW, h);
        SetProp("cubtn" + N(b), "line-height", std::to_string(h - (pick == b ? 8 : 6)) + "dp");
        FitText("cubtn" + N(b), at.sideW - 40, b == 0 ? 83.1f : 64.2f);
    }
}

void DrawCourses(uint32_t joined) {
    // Battle: the arena page, the same vote over the 10 arenas (front_end::Picks).
    const bool bt = front_end::Mode() >= 2;
    const uint32_t picks = bt ? 10u : 32u;
    SetClass("page", "arenas", bt);
    const int players = std::popcount(joined);
    const int reach = front_end_layout::Reach(g_shape, players);
    PlaceFrame(reach);
    SetText("title", bt ? "Arenas" : "Courses");
    // (Everyone's vote on both TVs, whatever the split: the roulette's light goes to each of them.)
    const CourseLayout layout = PlaceCourses(bt, players);
    const bool cards = front_end_layout::VoteCardsFor(layout.c, players); // (2 to 4: a card each, doc 119)
    g_voteCards = cards;
    const bool own = layout.c.ownPanels || cards;
    front_end::SetCourseRows(g_tv, layout.c.rows && !bt);
    if (g_tv == 0) front_end::SetVotesByPort(own); // (32:9 and the cards)
    const auto tileId = [&](uint32_t i) { return (bt ? "arena" : "course") + N(i); };
    const auto tile = [&](uint32_t i) {
        return bt ? front_end_layout::ArenaTile(layout.a, static_cast<int>(i))
                  : front_end_layout::TileRect(layout.c, static_cast<int>(front_end::CupColumn(i / 4)), static_cast<int>(i % 4));
    };
    const auto name = [&](uint32_t i) { return bt ? ArenaName(i) : CourseName(front_end::CupCourse(i / 4, i % 4)); };
    const bool in = front_end::VoteIn();
    const int32_t drawn = front_end::Drawn();
    const bool decided = front_end::Decided();
    // Where each player is: their vote, else their cursor.
    std::array<int32_t, 12> at{};
    std::array<int, 32> count{};
    for (uint32_t p = 0; p < 12; ++p) {
        const int32_t v = front_end::VoteOf(p);
        at[p] = (joined >> p & 1u) == 0 ? -1 : v >= 0 ? v : static_cast<int32_t>(front_end::CursorOf(p));
        if (at[p] >= 0) ++count[static_cast<uint32_t>(at[p])];
    }
    // The vote list's order (the game's online vote rows): the votes in the order cast, then those still choosing.
    std::array<uint32_t, 12> order{};
    uint32_t n = 0;
    for (uint32_t pass = 0; pass < 2; ++pass) {
        for (uint32_t p = 0; p < 12; ++p) {
            if ((joined >> p & 1u) == 0 || (front_end::VoteOf(p) >= 0) != (pass == 0)) continue;
            order[n++] = p;
        }
        if (pass == 0 && !own) {
            std::sort(order.begin(), order.begin() + n,
                      [](uint32_t a, uint32_t b) { return front_end::VoteOrderOf(a) < front_end::VoteOrderOf(b); });
        }
    }
    // (Two TVs, or two linked games: the others' players a step back, except the one under the roulette's light, the drawn one too.)
    const auto far = [&](uint32_t p) { return (front_end::SeatElsewhere(p) || (g_perTv && front_end::Tv(p) != g_tv)) && static_cast<int32_t>(p) != front_end::RoulettePlayer() ? " far" : ""; };
    // (No draw, every vote for one course: once it is chosen, everyone who voted for it is as the drawn one.)
    const auto chosen = [&](uint32_t p) {
        return static_cast<int32_t>(p) == front_end::RoulettePlayer() ||
               (front_end::OneCourse() && decided && drawn >= 0 && front_end::VoteOf(p) == front_end::VoteOf(static_cast<uint32_t>(drawn)));
    };
    // The vote list's row under the roulette's light (-1 none).
    int32_t gold = -1;
    for (uint32_t k = 0; k < n; ++k) gold = static_cast<int32_t>(order[k]) == front_end::RoulettePlayer() ? static_cast<int32_t>(k) : gold;
    // The preview: the vote under the roulette's light, the drawn one once decided, else the course most players
    // are on (the first such).
    int32_t shown = (decided || front_end::OneCourse()) && drawn >= 0 && drawn < 12 ? front_end::VoteOf(static_cast<uint32_t>(drawn))
                    : gold >= 0 && static_cast<uint32_t>(gold) < n ? front_end::VoteOf(order[static_cast<uint32_t>(gold)])
                                                                   : -1;
    if (shown < 0) {
        shown = 0;
        for (int i = 1; i < static_cast<int>(picks); ++i) shown = count[static_cast<uint32_t>(i)] > count[static_cast<uint32_t>(shown)] ? i : shown;
    }
    const uint32_t sh = static_cast<uint32_t>(shown) % picks;
    const uint32_t sc = bt ? 8 + sh / 5 : sh / 4, sr = sh % 4;
    uint32_t want = 1u << sc;
    // The tags in a strip along the tile's top, above the name: up to 4; more, and the first 3 and "+N".
    std::array<int, 32> placed{};
    std::array<uint32_t, 32> on{}, voted{};
    for (uint32_t p = 0; p < 12; ++p) {
        if (at[p] < 0) {
            SetClass("cur" + N(p), "hide", true);
            continue;
        }
        const uint32_t i = static_cast<uint32_t>(at[p]);
        on[i] |= 1u << p;
        if (front_end::VoteOf(p) >= 0) voted[i] |= 1u << p;
        want |= in && !own ? 0u : 1u << (bt ? 8 + i / 5 : i / 4);
    }
    // The tabs on a tile: this TV's players who are still choosing, its others, then the other TV's.
    uint32_t choosing = 0, otherTv = 0;
    for (uint32_t p = 0; p < 12; ++p) {
        if (at[p] < 0) continue;
        if (front_end::SeatElsewhere(p) || (g_perTv && front_end::Tv(p) != g_tv)) otherTv |= 1u << p;
        else if (front_end::VoteOf(p) < 0) choosing |= 1u << p;
    }
    const std::string tileClass = bt ? "ctile atile" : "ctile";
    int mores = 0;
    const bool covered = !layout.c.previewShown && decided; // (the drawn course's picture is over the tiles)
    if (covered) {
        for (uint32_t p = 0; p < 12; ++p) SetClass("cur" + N(p), "hide", true);
    }
    for (uint32_t i = 0; i < 32; ++i) {
        const bool here = i < picks && on[i] != 0 && !covered;
        // (the frame, 3 dp off `cell` and 4 wide, starts at the tile's own edge, as the resting ones do; the tabs 2 lower)
        const front_end_layout::Rect t = i < picks ? tile(i) : front_end_layout::Rect{};
        const Box4 cell{t.x + 3, t.y + 3, t.w - 6, t.h - 6};
        who::Draw("tf", i, cell, on[i], voted[i], here, "cur", "tm", 4, mores, choosing, otherTv, 12);
        if (i >= picks) continue;
        const bool lit = in && i == sh && !covered;
        for (uint32_t side = 0; lit && side < 4; ++side) SetClass("tf" + N(i) + "_" + N(side), "hide", true); // (its own gold edge)
        // (Voted for: its picture stays bright through the vote; the one under the vote's light gold.)
        const bool filled = here && voted[i] != 0 && !lit;
        SetClasses(tileId(i), lit ? tileClass + " gold live" : here && (!in || filled) ? tileClass + " glass lit live who" : tileClass + " glass" + (bt ? "" : " cup" + N(i / 4)));
        // (Every name white, someone on it or not, so all 32 can be read; only the vote's light dims the others.)
        if (!bt) SetClasses("cn" + N(i), filled && in ? "cname t-white" : lit || (here && !in) ? "cname t-lit" : in ? "cname t-dim" : "cname t-white");
    }
    who::EndMores("tm", mores);
    front_end_movie::Want(want);
    SetSrc("pvimg", std::string("movie://") + kMovies[sc]);
    const front_end_layout::Rect& pv = layout.c.previewShown ? layout.c.preview : layout.c.winner;
    SetAttr("pvimg", "rect", !g_shape.exact ? CoverRect(bt, sh, pv.w - 6, pv.h - 6) : bt ? ArenaRect(sh, 121) : "0 " + N(sr * front_end_movie::kBandHeight) + " 400 " + N(front_end_movie::kBandHeight));
    SetClass("prev", "gold", decided);
    SetText("pvname", name(sh));
    // (No preview at 4:3 and 32:9: the drawn course's picture comes up big over the tiles, which step back.)
    const bool big = !layout.c.previewShown;
    SetClass("prev", "hide", big ? !decided : cards);
    SetClass("pvname", "hide", big ? !decided : cards);
    SetProp(bt ? "agrid" : "cgrid", "opacity", big && decided ? "0.4" : "1");
    FitText("pvname", g_shape.exact ? 10000 : pv.w - 24, big ? 83.1f : g_shape.kind == front_end_layout::Kind::Wide ? 64.2f : 56.7f);
    // The vote list. The roulette's light: the row gold, its shine turning as the game's (common_w058_vote_gold_loop:
    // gold_parts' texture turns 7.2 degrees a frame, a turn every 50 frames); decided, the drawn row's name darkens and
    // comes back (decision_color, 50 frames, looping: the name's colour 197 197 112, 55 55 55 at 25, 192 192 100 at 50).
    // (doc 108 fix 4)
    const float now = NowFrames();
    const std::string goldShine = GoldShine();
    const float df = std::fmod(now, 50.0f);
    const auto lerp = [&](float a, float b, float c) { return df < 25.0f ? a + (b - a) * df / 25.0f : b + (c - b) * (df - 25.0f) / 25.0f; };
    char decidedColour[48];
    std::snprintf(decidedColour, sizeof(decidedColour), "rgb(%d, %d, %d)", static_cast<int>(lerp(197, 55, 192)),
                  static_cast<int>(lerp(197, 55, 192)), static_cast<int>(lerp(112, 55, 100)));
    for (uint32_t k = 0; k < 12; ++k) {
        SetClass("vote" + N(k), "hide", k >= n || own);
        if (k >= n || own) continue;
        // (Each player's row keeps its place, by player number; which element it is goes by the votes' order.)
        const uint32_t p = order[k];
        const front_end_layout::Rect row = front_end_layout::VoteRect(layout.c, std::popcount(joined & ((1u << p) - 1u)));
        const std::string kn = N(k);
        SetBox("vote" + kn, row.x, row.y, row.w, row.h);
        const bool voted = front_end::VoteOf(p) >= 0, lit = chosen(p), away = *far(p) != 0;
        SetClasses("vote" + kn, std::string(!voted ? "vplate wait" : lit ? "vplate gold" : "vplate") + far(p));
        // (Its base, frame and face are 239, 235 and 230 wide and 41 high; who is at home has a face 1.2 times the others'. The lit frame a
        // little wider than theirs on a low plate, to be seen from a sofa.)
        const int h = row.h, rim = lit ? 1 : std::max(h * 2 / 41, 2), edge = std::max(h * 9 / 82, lit ? 7 : rim + 3), face = away ? h * 35 / 41 : h * 42 / 41, mid = h / 2;
        SetBox("vote-g" + kn, rim, rim, row.w - 2 * rim, h - 2 * rim);
        SetBox("vote-i" + kn, edge, edge, row.w - 2 * edge, h - 2 * edge);
        SetBox("vote-w" + kn, edge, edge, row.w - 2 * edge, mid - edge);
        if (lit) SetProp("vote-g" + kn, "decorator", goldShine);
        SetBox("vote-face" + kn, 4 + (h - face) / 2, (h - face) / 2 - 1, face, face);
        SetBox("vote-sh" + kn, 7 + (h - face) / 2, (h - face) / 2 + 2, face, face);
        SetSrc("vote-face" + kn, FaceSrc(p));
        SetSrc("vote-sh" + kn, FaceSrc(p));
        const int number = front_end::SeatNumber(p), shift = number < 0 ? 88 : 0; // (no number: the name right after the face)
        players::SeatTag("vote-tag" + kn, number, h + 52, mid);
        // (Their name tag between the P tag and the course; a plate too short for both, at 4:3, has the course alone.)
        const std::string tag = front_end::TagOf(p).empty() && number < 0 ? WhoText(p) : front_end::TagOf(p);
        const int nameX = h + 104 - shift, room = row.w - nameX - 12, whoW = (bt ? 116 : 180) + shift, both = room - whoW - 10;
        const bool who = !tag.empty() && (g_shape.exact || both >= (bt ? 200 : 290));
        const float size = std::min(50.0f, 42.0f * static_cast<float>(h) / 38.0f);
        players::Words("vote-who" + kn, nameX, mid, whoW, size * 0.86f, voted ? "vl t-white" : "vl t-dim", who ? tag : "");
        players::Words("vote-name" + kn, who ? nameX + whoW + 10 : nameX, mid, who ? both : room, size, voted ? "t-vote" : "t-dim", name(static_cast<uint32_t>(at[p]) % picks)); // (dim: where they are, not voted yet)
        if (Rml::Element* nameEl = Find("vote-name" + kn)) {
            if (decided && lit) nameEl->SetProperty("color", decidedColour);
            else if (nameEl->GetLocalProperty("color") != nullptr) nameEl->RemoveProperty("color");
        }
    }
    // 2 to 4 players: a card a player in place of the list and its one preview (doc 119).
    // 32:9: a panel a player, half each side in port order, as on Characters & Vehicles: the course they are on, OK! once
    // voted; the roulette's light goes from panel to panel, the drawn one's stays lit.
    for (uint32_t k = 0, p = 0; k < 12; ++k) {
        while (p < 12 && (joined >> p & 1u) == 0) ++p;
        const std::string id = N(k);
        const bool has = own && p < 12;
        if (!has) {
            SetClass("own" + id, "hide", true);
            continue;
        }
        const uint32_t i = static_cast<uint32_t>(at[p]) % picks;
        const bool voted = front_end::VoteOf(p) >= 0, lit = chosen(p);
        SetClasses("own" + id, "own " + ColourClass(front_end::SeatNumber(p)) + (voted ? " voted" : "") + (lit ? " gold" : "") + far(p));
        Rml::Element* tag = Find("ownt" + id);
        if (const std::string number = NumberText(front_end::SeatNumber(p)); tag != nullptr && tag->GetInnerRML() != number) {
            tag->SetInnerRML(number);
            tag->SetClassNames(number.empty() ? "tag hide" : "tag " + ColourClass(front_end::SeatNumber(p)));
        }
        SetSrc("ownf" + id, FaceSrc(p));
        SetSrc("ownv" + id, std::string("movie://") + kMovies[bt ? 8 + i / 5 : i / 4]);
        if (cards) {
            const front_end_layout::Rect c = front_end_layout::VoteCardRect(g_shape, layout.c, bt, players, static_cast<int>(k));
            const front_end_layout::VoteCard at2 = front_end_layout::VoteCardFor(c.w - 4, c.h - 4);
            SetClasses("own" + id, "own vcard " + ColourClass(front_end::SeatNumber(p)) + (voted ? " voted" : "") + (lit ? " gold" : "") + far(p));
            SetAttr("ownv" + id, "rect", CoverRect(bt, i, at2.picture.w - 6, at2.picture.h - 6));
            SetProp("ownv" + id, "opacity", *far(p) != 0 ? "0.627" : "1"); // (its own: a child's opacity replaces its card's)
            SetClasses("ownw" + id, "owho t-white");
            const int whoX = front_end::SeatNumber(p) < 0 ? at2.tag.x : at2.who.x, whoW = at2.who.x + at2.who.w - whoX; // (no number: from its place)
            SetBox("ownw" + id, whoX, at2.who.y, whoW, at2.who.h);
            SetText("ownw" + id, front_end::TagOf(p).empty() ? WhoText(p) : front_end::TagOf(p));
            FitText("ownw" + id, whoW, at2.beside ? 50.0f : 45.3f);
            SetClass("ownk" + id, "hide", !voted);
            SetText("ownk" + id, "Voted");
            FitText("ownk" + id, at2.voted.w, at2.beside ? 40.0f : 36.0f);
            SetClasses("ownn" + id, voted ? "on t-vote" : "on t-white");
            SetText("ownn" + id, name(i));
            FitText("ownn" + id, at2.name.w, 50.0f);
            ++p;
            continue;
        }
        const front_end_layout::Rect r = front_end_layout::OwnRect(layout.c, players, static_cast<int>(k));
        SetClasses("ownw" + id, "owho t-lit");
        SetClasses("ownn" + id, voted ? "on t-vote" : "on t-white");
        SetText("ownk" + id, "OK!");
        SetProp("ownk" + id, "font-size", "45.3dp");
        SetAttr("ownv" + id, "rect", CoverRect(bt, i, r.w - 4, r.h - 4 - 122));
        SetProp("ownv" + id, "opacity", *far(p) != 0 ? (voted ? "0.627" : "0.376") : voted ? "1" : "0.6");
        SetClass("ownk" + id, "hide", !voted);
        const std::string who = front_end::TagOf(p);
        SetClass("ownw" + id, "hide", who.empty());
        if (!who.empty()) {
            SetText("ownw" + id, who);
            FitText("ownw" + id, r.w - 24, 40.0f);
        }
        std::string line;
        const std::string two = TwoLineName(name(i), &line);
        SetText("ownn" + id, two);
        SetProp("ownn" + id, "line-height", two.size() > std::strlen(name(i)) ? "33dp" : "66dp");
        // (One size in every panel: the longest line of any course's name at it is 15 letters.)
        SetProp("ownn" + id, "font-size", "36dp");
        ++p;
    }
    char text[96];
    const std::string random = ButtonNames(front_end::Joined(), PAD_BUTTON_Y, "Y");
    SetText("band", decided ? std::string(name(sh)) + "!"
                    : in    ? std::string()
                            : std::string(front_end::CoursesBackToJoin() ? random + ": random.  B: take it back.  P" + N(front_end::PickerPort() + 1) + "'s B again: join or leave." : "B: take it back.  " + random + ": random."));
    const std::array<uint32_t, 5> rules = front_end::Rules();
    const uint32_t mode = front_end::Mode() % 4;
    if (bt) std::snprintf(text, sizeof(text), "Battle %u of %u   %s", front_end::SeriesRace(), front_end::SeriesRaces(), kRowOptions[0][mode]);
    else std::snprintf(text, sizeof(text), "Race %u of %u   %s %s", front_end::SeriesRace(), front_end::SeriesRaces(),
                       kRowOptions[1][rules[0] % 4], kRowOptions[0][mode]);
    SetText("pfacts", text);
    const int left = front_end_layout::FrameFor(g_shape, reach).title;
    FitText("pfacts", g_shape.exact ? 10000 : std::min(1000, layout.c.factsRight - left - 270), 50.0f);
    FitBand(reach);
}


// ---- The game's menu animations (its BRLAN files, frontend-study/x/MenuMulti/button/anim) ----------------------
// Keyframes as the game has them (frame, value, slope; NW4R's hermite curves), at 60 frames a second:
//  - select (common_w004_menu_free_to_select / w006_chara_free_to_select, 4 frames): the button grows from 0.9 to
//    1 in 3 frames, and its light (text_light_01 / chara_light_01, a bright copy of its text or picture) flashes:
//    stretched 1.849 wide and 0.603 tall, back to 1 over 29 frames while it fades from 255 to 0 in 25;
//  - ok (text_light_01_ok, 31 frames): the same grow and light when a button is chosen, and the text's own pulse
//    (text_light_02_select: 1.054 wide at frame 5, 1.012 at 11, 1 at 30; 0.852 tall at 1, back to 1 at 30);
//  - the focused button's loop (fuchi_check_loop, 200 frames): the light and the grow again at frame 100;
//  - the page change (doc 108 fix 2, measured from the game's own pages: SNDREF frames every 3rd, Dec 22): the old
//    page's controls slide off the side in about 11 frames, speeding up (UIControl::SetPositionAnim on the page's
//    exit), then after about 3 frames the new page's slide in from the other side in about 11, slowing; no fade. The
//    title and the band's words fade out with the old page and in with the new.
// Each is a light element (a copy of the button, drawn over it, no plate) and the button's own transform.
struct Key {
    float frame, value, slope;
};
float Curve(const Key* keys, size_t n, float f) {
    if (f <= keys[0].frame) return keys[0].value;
    for (size_t i = 0; i + 1 < n; ++i) {
        const Key& a = keys[i];
        const Key& b = keys[i + 1];
        if (f > b.frame) continue;
        const float span = b.frame - a.frame;
        if (span <= 0.0f) return b.value;
        const float t = (f - a.frame) / span, t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * a.value + (-2 * t3 + 3 * t2) * b.value + (t3 - 2 * t2 + t) * a.slope * span +
               (t3 - t2) * b.slope * span;
    }
    return keys[n - 1].value;
}
constexpr Key kGrow[] = {{0, 0.9f, 0.033f}, {3, 1.0f, 0.033f}};
constexpr Key kLightW[] = {{0, 1, 0}, {1, 1.849f, 0.441f}, {1, 1.849f, 0.027f}, {30, 1, -0.029f}};
constexpr Key kLightH[] = {{0, 1, -0.397f}, {1, 0.603f, -0.397f}, {1, 0.603f, 0.027f}, {30, 1, 0}};
constexpr Key kLightAlpha[] = {{0, 255, -10.2f}, {25, 0, 0}};
// A driver's card (CharacterSelect4_0, common_w006_chara): its picture's shape over it, from its bottom middle. SelectIn is
// chara_light_02, a white one hardly larger than the picture; OK is chara_light_01, pale green, stretched as the others'. The card stays.
constexpr Key kCardSelectAlpha[] = {{0, 150, 0}, {30, 0, 0}};
// Moved onto (a rule's option, common_w024_rule_icon text_light_02): the words in white, hardly larger, fading. OK's is the wide one.
constexpr Key kSelectSize[] = {{0, 1.057f, 0}, {30, 1, 0}}, kSelectAlpha[] = {{0, 200, 0}, {30, 0, 0}};
constexpr float kCardSelectSize = 50.0f / 48.0f, kCardOkSize = 1.0f / 0.9f; // (to the picture's 48 units at 0.9)
constexpr Key kPulseW[] = {{0, 1, 0}, {5, 1.054f, 0}, {11, 1.012f, -0.002f}, {30, 1, 0}};
constexpr Key kPulseH[] = {{0, 1, -0.148f}, {1, 0.852f, -0.397f}, {1, 0.852f, 0.014f}, {21, 0.993f, 0.001f}, {30, 1, 0}};
// An arrow pressed (common_w134 / w135_rule_rap_yaji_l / r_chara_light_01_ok, 31 frames: the game's left / right arrow
// buttons): its light, a bright copy of the arrow, 2.79 wide and 2.244 tall at frame 1, back to 1 at 30, fading from 255
// to 0 in 28 (doc 108 fix 5).
constexpr Key kArrowLightW[] = {{0, 1, 0}, {1, 2.79f, 0.441f}, {1, 2.79f, 0.027f}, {30, 1, -0.062f}};
constexpr Key kArrowLightH[] = {{0, 1, 0}, {1, 2.244f, 0.441f}, {1, 2.244f, 0.027f}, {30, 1, -0.043f}};
constexpr Key kArrowLightAlpha[] = {{0, 255, -9.107f}, {28, 0, 0}};
constexpr float kPageOutFrames = 11, kPageGapFrames = 3, kPageInFrames = 11;
// dp: a whole screen, off the side (the game's controls leave the screen)
float PageSlide() { return static_cast<float>(std::max(1920, g_shape.width)); }
template <size_t N> float Curve(const Key (&keys)[N], float f) { return Curve(keys, N, f); }

// For the checks: does the countdown lie over any of the page's texts? (Once each time it comes, on each TV.)
void CheckClockClear() {
    Rml::Element* const clock = Find("clock");
    if (clock == nullptr) return;
    const Rml::Vector2f c = clock->GetAbsoluteOffset(Rml::BoxArea::Padding), cs = clock->GetBox().GetSize(Rml::BoxArea::Padding);
    int over = 0;
    std::vector<Rml::Element*> stack{g_doc};
    while (!stack.empty()) {
        Rml::Element* e = stack.back();
        stack.pop_back();
        for (int i = 0; i < e->GetNumChildren(); ++i) stack.push_back(e->GetChild(i));
        auto* text = dynamic_cast<Rml::ElementText*>(e);
        Rml::Element* owner = text != nullptr ? e->GetParentNode() : nullptr;
        if (owner == nullptr || text->GetText().find_first_not_of(" \n") == Rml::String::npos || !owner->IsVisible(true)) continue;
        const Rml::Vector2f at = owner->GetAbsoluteOffset(Rml::BoxArea::Content), size = owner->GetBox().GetSize(Rml::BoxArea::Content);
        const float width = static_cast<float>(Rml::ElementUtilities::GetStringWidth(owner, text->GetText()));
        const auto align = owner->GetComputedValues().text_align();
        const float left = align == Rml::Style::TextAlign::Center ? at.x + (size.x - width) / 2.0f : align == Rml::Style::TextAlign::Right ? at.x + size.x - width : at.x;
        const float font = owner->GetComputedValues().font_size(), middle = at.y + owner->GetComputedValues().line_height().value / 2.0f;
        if (left >= c.x + cs.x || left + width <= c.x || middle - 0.36f * font >= c.y + cs.y || middle + 0.36f * font <= c.y) continue;
        ++over;
        RT_LOGF("front-end", "front end: page: countdown over \"%s\"%c", text->GetText().c_str(), 10);
    }
    RT_LOGF("front-end", "front end: page: countdown (TV %u, %d dp wide): %s%c", g_tv + 1, g_shape.width, over == 0 ? "clear of the texts" : "OVER THE TEXTS", 10);
}
// The countdown for people who haven't picked (menu_front_end_countdown.part.h), as the game's own: seconds, then
// thousandths; it flies in from the right over 10 frames and out again (wifi_timer_fadein, _fadeout; here it fades too, the
// screen's edge being further off); in its last 10 s wifi_timer_color_anim: a little redder each second, red for the last 5
// frames of it, red on and off in the ninth, white and red in the last.
void DrawCountdown(bool step) { // (step: once a frame, the first TV's draw)
    static float s_at = -1000.0f;
    static bool s_in = false;
    static int32_t s_left = 0;
    const int32_t left = front_end::CountdownLeft();
    if (step) {
        if ((left >= 0) != s_in) {
            s_in = left >= 0;
            s_at = NowFrames();
        }
        if (left >= 0) s_left = left;
    }
    static constexpr Key kIn[] = {{0, 200, 0}, {10, 0, 17.159f}}, kOut[] = {{0, 0, -17.093f}, {10, 200, 0}};
    const float f = NowFrames() - s_at;
    const bool shown = s_in || f < 10.0f;
    static uint32_t s_checked = 0; // (a bit a TV)
    SetClass("clock", "hide", !shown);
    if (!shown || f < 1.0f) s_checked = 0;
    if (!shown) return;
    // (16:9: over the bottom band. The arena votes, 2 to 4 players' vote cards and other shapes' players or votes reach down to the band: under it.)
    const bool low = front_end::Screen() == 1 ? g_clockLow : front_end::Screen() == 2 && (front_end::Mode() >= 2 || g_voteCards);
    SetBox("clock", front_end::Screen() == 1 ? g_clockX : 783, g_shape.exact && !low ? (front_end::Screen() == 2 ? 844 : 839) : 1000, 354, 76); // (844: clear of the votes' last row)
    if (Rml::Element* e = Find("clock")) {
        char buf[48];
        std::snprintf(buf, sizeof(buf), "translateX(%.1fdp)", (s_in ? Curve(kIn, f) : Curve(kOut, f)) * 2.368f);
        SetProp("clock", "transform", buf);
        std::snprintf(buf, sizeof(buf), "%.2f", std::clamp(s_in ? f / 10.0f : 1.0f - f / 10.0f, 0.0f, 1.0f));
        SetProp("clock", "opacity", buf);
    }
    const uint32_t ms = static_cast<uint32_t>(s_left) * 1000u / 60u;
    const uint32_t digits[6] = {ms / 10000 % 10, ms / 1000 % 10, 10, ms / 100 % 10, ms / 10 % 10, ms % 10};
    static constexpr int kPink[8] = {255, 240, 224, 208, 192, 176, 161, 146};
    int pink = 255;
    if (s_left < 600) {
        const int32_t at = 600 - s_left, second = at / 60, in = at % 60;
        pink = second < 8 ? (in >= 55 ? 0 : kPink[second]) : second == 8 ? (in % 10 < 5 ? 0 : 131) : in % 10 < 5 ? 255 : 0;
    }
    char colour[16];
    std::snprintf(colour, sizeof(colour), "#ff%02x%02x", pink, pink);
    for (int k = 0; k < 6; ++k) {
        const std::string n = std::to_string(k), d = " d" + std::to_string(digits[k]);
        SetClasses("ckd" + n, "dg" + d);
        SetClasses("cks" + n, "dg sh" + d);
        SetProp("ckd" + n, "image-color", colour);
    }
    static std::array<std::string, 2> s_shows; // (for the checks: the digits as each TV's page has them this frame)
    const uint32_t tv = g_tv & 1u;
    if (s_in && f >= 20.0f && (s_checked >> tv & 1u) == 0 && (tv == 0 || (s_checked & 1u) != 0)) { // (TV 1 first: frame 20 can fall between the two pages' draws)
        s_shows[tv].clear();
        for (int k = 0; k < 6; ++k) {
            if (Rml::Element* e = Find("ckd" + std::to_string(k))) s_shows[tv] += e->GetClassNames() + (k < 5 ? "," : "");
        }
        s_checked |= 1u << tv;
        CheckClockClear();
        if (tv == 1) RT_LOGF("front-end", "front end: page: countdown: TV 2 shows %s%c", s_shows[1] == s_shows[0] ? "the same number" : "ANOTHER NUMBER", 10);
    }
}

enum AnimKind { kAnimSelect, kAnimFocus, kAnimOk, kAnimPress, kAnimPageIn, kAnimPageOut, kAnimArrow }; // (focus: a rule or button moved onto; press: OK's light alone, the button still)
struct Anim {
    Rml::Element* target = nullptr;
    Rml::Element* light = nullptr;
    AnimKind kind = kAnimSelect;
    float start = 0;
    float slide = 0;      // the page in: from this many dp to the side (out: to it)
    float wait = 0;       // the page in: frames before it starts (the old page's way out)
    std::string outClass; // the page out: #page's class that shows it, taken off at the end
    bool wash = false; // the light is a course's .wash: it stays the tile's size
    bool card = false; // a driver's card: the light is its picture's shape
};
std::vector<Anim> g_anims;
uint32_t g_draws = 0;
float NowFrames() { // (every frame saved as a picture, MKW_CAPTURE_FRAMES: by drawn frames, so each step is in one)
    static const bool s_counted = EnvSwitches::Get("MKW_CAPTURE_FRAMES") != nullptr;
    return s_counted ? static_cast<float>(g_draws) : static_cast<float>(SDL_GetTicks()) * 0.06f;
}

void EndAnim(Anim& a) {
    if (a.light != nullptr && a.light->GetParentNode() != nullptr) {
        Rml::Element* const parent = a.light->GetParentNode();
        if (parent->IsClassSet("lclip") && parent->GetParentNode() != nullptr) parent->GetParentNode()->RemoveChild(parent);
        else parent->RemoveChild(a.light);
    }
    a.light = nullptr;
    if (a.target != nullptr) {
        a.target->RemoveProperty("transform");
    }
    if (!a.outClass.empty() && g_doc != nullptr) {
        SetClass("page", a.outClass.c_str(), false);
    }
}
// Where `from` is and how its words are set, onto a copy of it.
void CopyPlace(const Rml::Element& from, Rml::Element& to) {
    for (const char* name : {"left", "top", "width", "height", "line-height", "font-size", "text-align"}) {
        if (const Rml::Property* p = const_cast<Rml::Element&>(from).GetProperty(name)) to.SetProperty(name, p->ToString());
    }
}
void Animate(const std::string& id, AnimKind kind, float slide = 0, float wait = 0, const std::string& outClass = {}) {
    Rml::Element* target = g_doc != nullptr ? Find(id) : nullptr;
    if (target == nullptr) {
        return;
    }
    for (Anim& a : g_anims) { // a new one on the same button replaces the one playing
        if (a.target == target) {
            EndAnim(a);
            a.target = nullptr;
        }
    }
    std::erase_if(g_anims, [](const Anim& a) { return a.target == nullptr; });
    Anim a{target, nullptr, kind, NowFrames(), slide, wait, outClass};
    // (No light for the focus frame, a plate only, a player's row, whose parts have ids of their own, or a course row:
    // grown as one piece, a light as wide as the row drew its name a second time, well off the first.)
    // (Nor for Back: its parts are placed by its id, so the copy drew its word over the arrow.)
    // (A course or an arena has its light over its whole tile instead, on OK: .wash. Nor for a vote's row or card.)
    const bool tile = id.rfind("course", 0) == 0 || id.rfind("arena", 0) == 0;
    const bool light = !tile && id.rfind("card", 0) != 0 && id != "back" && id != "fr" && id != "prev" && id.rfind("row", 0) != 0 && id.rfind("tcard", 0) != 0 && id.rfind("vote", 0) != 0 && id.rfind("own", 0) != 0;
    if (tile && kind == kAnimOk) {
        Rml::ElementPtr wash = target->GetOwnerDocument()->CreateElement("div");
        wash->SetClass("wash", true);
        wash->SetProperty("opacity", "0");
        a.light = target->AppendChild(std::move(wash));
        a.wash = true;
    }
    if (id.rfind("card", 0) == 0) {
        a.card = true;
        const Rml::Element* const picture = Find("cimg" + id.substr(4));
        const std::string src = picture != nullptr ? picture->GetAttribute<Rml::String>("src", "") : "";
        if (src.size() > 4 && src.substr(src.size() - 4) == ".tpl") {
            Rml::ElementPtr shape = target->GetOwnerDocument()->CreateElement("img");
            shape->SetAttribute("src", src + "#white");
            CopyPlace(*picture, *shape);
            if (kind == kAnimOk) shape->SetProperty("image-color", "#f0ffd2");
            shape->SetProperty("transform-origin", "50% 100%");
            shape->SetProperty("pointer-events", "none");
            shape->SetProperty("opacity", "0");
            Rml::Element* over = target;
            if (target->IsClassSet("wide")) { // (a Mii's outfit: its picture is by the button's left edge, the light stays inside)
                Rml::ElementPtr clip = target->GetOwnerDocument()->CreateElement("div");
                clip->SetClass("lclip", true);
                over = target->AppendChild(std::move(clip));
            }
            a.light = over->AppendChild(std::move(shape));
        }
    }
    if (kind != kAnimPageIn && kind != kAnimPageOut && light && target->GetParentNode() != nullptr) {
        // The light: a copy of the button without its plate, over it, letting the mouse through.
        Rml::ElementPtr copy = target->Clone();
        copy->SetId("");
        copy->SetProperty("decorator", "none");
        // (Its id is gone, and with it what the style sheet gives that id. Only for those: a box whose class has just changed its
        // size, as Teams' and Screens', still answers with the old one here.)
        static constexpr const char* kById[] = {"go", "start", "rulesbtn", "playersbtn", "endbtn", "races", "twistv", "pvname"};
        if (std::find(std::begin(kById), std::end(kById), id) != std::end(kById)) CopyPlace(*target, *copy);
        copy->SetProperty("border-color", "#00000000"); // (as wide as the button's: the words lie where its do)
        copy->SetProperty("background-color", "#00000000");
        copy->SetProperty("font-family", "KartWhite");
        copy->SetProperty("pointer-events", "none");
        copy->SetProperty("opacity", "0");
        for (int i = 0; i < copy->GetNumChildren(); ++i) { // (its picture and words only)
            if (copy->GetChild(i)->IsClassSet("fill") || copy->GetChild(i)->IsClassSet("sd")) copy->GetChild(i)->SetProperty("display", "none");
        }
        a.light = target->GetParentNode()->AppendChild(std::move(copy));
    }
    g_anims.push_back(a);
}
void StepAnims() {
    const float now = NowFrames();
    char buf[64];
    for (Anim& a : g_anims) {
        const float f = now - a.start;
        float sx = 1, sy = 1;
        bool done = false;
        if (a.kind == kAnimPageIn) { // (waits off the side while the old page goes, then slides in, slowing)
            const float t = std::clamp((f - a.wait) / kPageInFrames, 0.0f, 1.0f);
            std::snprintf(buf, sizeof(buf), "translateX(%.1fdp)", a.slide * (1.0f - t) * (1.0f - t));
            a.target->SetProperty("transform", buf);
            done = f >= a.wait + kPageInFrames;
        } else if (a.kind == kAnimPageOut) { // (slides off, speeding up)
            const float t = std::min(f / kPageOutFrames, 1.0f);
            std::snprintf(buf, sizeof(buf), "translateX(%.1fdp)", a.slide * t * t);
            a.target->SetProperty("transform", buf);
            done = f >= kPageOutFrames;
        } else if (a.kind == kAnimArrow) { // (the arrow stays; its light flashes over it)
            if (a.light != nullptr) {
                std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", Curve(kArrowLightW, f), Curve(kArrowLightH, f));
                a.light->SetProperty("transform", buf);
                std::snprintf(buf, sizeof(buf), "%.3f", Curve(kArrowLightAlpha, f) / 255.0f);
                a.light->SetProperty("opacity", buf);
            }
            done = f >= 30;
        } else {
            sx = sy = Curve(kGrow, f);
            if (a.kind == kAnimOk) {
                sx *= Curve(kPulseW, f);
                sy *= Curve(kPulseH, f);
            }
            if ((a.card && a.kind == kAnimOk) || a.kind == kAnimPress) sx = sy = 1;
            std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", sx, sy);
            a.target->SetProperty("transform", buf);
            if (a.light != nullptr && a.card) {
                const bool ok = a.kind == kAnimOk;
                std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", ok ? kCardOkSize * Curve(kLightW, f) : kCardSelectSize, ok ? kCardOkSize * Curve(kLightH, f) : kCardSelectSize);
                a.light->SetProperty("transform", buf);
                std::snprintf(buf, sizeof(buf), "%.3f", (ok ? Curve(kLightAlpha, f) : Curve(kCardSelectAlpha, f)) / 255.0f);
                a.light->SetProperty("opacity", buf);
            } else if (a.light != nullptr) {
                const bool select = a.kind == kAnimFocus;
                std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", select ? sx * Curve(kSelectSize, f) : Curve(kLightW, f), select ? sy * Curve(kSelectSize, f) : Curve(kLightH, f));
                if (!a.wash) a.light->SetProperty("transform", buf);
                std::snprintf(buf, sizeof(buf), "%.3f", (select ? Curve(kSelectAlpha, f) : Curve(kLightAlpha, f)) / 255.0f);
                a.light->SetProperty("opacity", buf);
            }
            done = f >= 30;
        }
        if (done) {
            EndAnim(a);
            a.target = nullptr;
        }
    }
    std::erase_if(g_anims, [](const Anim& a) { return a.target == nullptr; });
}

// A count that has just gone up (Cup is over's winners, cup_night.h): OK's light once, on its number and word together, kept
// inside its row or card.
void PlaceCountLight(const std::string& light, const std::string& number, const std::string& word, uint32_t player) {
    const float f = g_half.at - static_cast<float>(g_half.reveal.At(player));
    const bool shown = g_half.night && g_half.frame < cup_night::kDone && f >= 0.0f && f < 25.0f && g_half.reveal.Won(player);
    SetClass(light, "hide", !shown);
    if (!shown) return;
    Rml::Element *const n = Find(number), *const w = Find(word), *const n2 = Find(light + "n"), *const w2 = Find(light + "w");
    if (n == nullptr || w == nullptr || n2 == nullptr || w2 == nullptr) return;
    CopyPlace(*n, *n2);
    CopyPlace(*w, *w2);
    SetText(light + "n", n->GetInnerRML());
    SetText(light + "w", w->GetInnerRML());
    // (About the middle of the two: the number ends at its box's right edge in the table, starts at its left on some cards.)
    const auto left = [](Rml::Element* e) { return e->GetOffsetLeft() / Dp(); };
    const float from = n->GetComputedValues().text_align() == Rml::Style::TextAlign::Right ? left(n) + n->GetClientWidth() / Dp() - static_cast<float>(TextWidth(number)) : left(n);
    // (Stretched about their middle, or as near it as keeps all of it inside the row or card.)
    const float to = left(w) + static_cast<float>(TextWidth(word)), wide = kLightW[2].value, room = Find(light)->GetClientWidth() / Dp() - 6.0f;
    const float middle = std::min(std::max((from + to) / 2.0f, (to * wide - room) / (wide - 1.0f)), std::max((from * wide - 6.0f) / (wide - 1.0f), 0.0f));
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.1fdp %.1fdp", middle, (n->GetOffsetTop() + n->GetClientHeight() / 2.0f) / Dp());
    SetProp(light + "s", "transform-origin", buf);
    std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", Curve(kLightW, f), Curve(kLightH, f));
    SetProp(light + "s", "transform", buf);
    std::snprintf(buf, sizeof(buf), "%.3f", Curve(kLightAlpha, f) / 255.0f);
    SetProp(light + "s", "opacity", buf);
}

#include "front_end_page_change.part.h"

// The title and the band during a page change: the old page's words stay and fade out with it, the new page's fade in
// with it (as the game's band texts, measured with the slides above).
float g_pageChangeAt = -1000;
bool TextFrozen(const std::string& id) {
    if (PageRows()) return (id == "title" || id == "band") && g_change.phase == PageChange::kOut;
    return (id == "title" || id == "band") && NowFrames() - g_pageChangeAt < kPageOutFrames;
}
void StepPageTexts() {
    if (PageRows()) return StepPageRows();
    const float f = NowFrames() - g_pageChangeAt;
    const float in = kPageOutFrames + kPageGapFrames;
    float opacity = 1.0f;
    if (f < kPageOutFrames) opacity = 1.0f - f / kPageOutFrames;
    else if (f < in) opacity = 0.0f;
    else if (f < in + kPageInFrames) opacity = (f - in) / kPageInFrames;
    for (const char* id : {"title", "band"}) {
        if (Rml::Element* e = Find(id)) {
            if (opacity >= 1.0f) {
                e->RemoveProperty("opacity");
            } else {
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%.3f", opacity);
                e->SetProperty("opacity", buf);
            }
        }
    }
}

// What changed since the last frame, and the game's animation for it.
struct Seen {
    int screen = -1;
    std::string focusId;
    std::array<uint32_t, 12> card{}, stage{}, vehicle{}, drift{};
    std::array<int32_t, 12> vote{};
    bool decided = false;
    std::array<uint32_t, 12> cursor{};
    std::array<uint32_t, 12> panel{}, picked{};
    std::array<uint32_t, 12> arrow{};
};
Seen g_seen;
// The pages in the order they come (lobby, Screens, characters, Teams, the twist, courses), for which way a page slides in.
int PageOrder(int screen) {
    if (screen == 10) return -1; // (the other PC's address, before Join)
    if (screen >= 11) return 4; // (the globe and the players, between the picks and the twist)
    static constexpr int kOrder[9] = {0, 2, 6, 3, 1, 5, 4, 7, 8}; // (then the cup's: the standings, the twist before Courses)
    return screen >= 0 && screen < 9 ? kOrder[screen] : screen;
}
void Watch(uint32_t joined) {
    const int screen = static_cast<int>(front_end::Screen());
    const float now = NowFrames();
    // B (a page or a step back): the Back plate lights, as the game's does on B (its select light).
    bool back = g_seen.screen >= 0 && (g_seen.screen < 5 || screen == 0) && PageOrder(screen) < PageOrder(g_seen.screen);
    for (uint32_t p = 0; p < 12 && screen == 1 && screen == g_seen.screen; ++p) {
        back = back || ((joined >> p & 1u) != 0 && front_end::StageOf(p) < g_seen.stage[p]);
    }
    if (back) {
        Animate("back", kAnimOk);
    }
    static bool s_rules = false; // (Rules opened or closed: a page change, its first focus no move)
    if (PageRows() && screen == g_seen.screen && s_rules != front_end::RulesOpen()) {
        if (!front_end::RulesOpen()) Animate("back", kAnimOk);
        g_seen.focusId.clear();
    }
    s_rules = front_end::RulesOpen();
    if (screen != g_seen.screen) {
        // The page change (doc 108 fix 2): the old page slides off one side, then the new one in from the other
        // (forward: out to the left, in from the right; back: the other way). When our page first shows, only the in.
        static const char* const kScreens[13] = {"lobby", "chars", "courses", "panels", "panels", "twist", "ctable", "ctable", "twist", "lobby", "address", "globe", "homes"};
        const float dir = g_seen.screen < 0 || g_seen.screen >= 5 && screen != 0 || PageOrder(screen) > PageOrder(g_seen.screen) ? 1.0f : -1.0f; // (Cup is over to the next cup: on)
        float wait = 0;
        if (!PageRows() && g_seen.screen >= 0 && std::strcmp(kScreens[g_seen.screen % 13], kScreens[screen % 13]) != 0) {
            const std::string old = kScreens[g_seen.screen % 13];
            SetClass("page", ("out-" + old).c_str(), true);
            Animate(old, kAnimPageOut, -dir * PageSlide(), 0, "out-" + old);
            wait = kPageOutFrames + kPageGapFrames;
            g_pageChangeAt = now;
        }
        if (!PageRows()) Animate(kScreens[screen % 13], kAnimPageIn, dir * PageSlide(), wait);
        g_seen.screen = screen;
        g_seen.focusId.clear();
        for (uint32_t p = 0; p < 12; ++p) {
            g_seen.card[p] = front_end::CardOf(p) % kCardCount;
            g_seen.stage[p] = front_end::StageOf(p);
            g_seen.vehicle[p] = front_end::VehicleOf(p);
            g_seen.drift[p] = front_end::DriftOf(p);
            g_seen.vote[p] = front_end::VoteOf(p);
            g_seen.cursor[p] = front_end::CursorOf(p);
            g_seen.panel[p] = screen == 4 ? front_end::TvOf(p) : front_end::TeamOf(p);
            g_seen.picked[p] = front_end::Picked(p) ? 1u : 0u;
            g_seen.arrow[p] = front_end::ArrowPress(p);
        }
        return;
    }
    // The one focus (the lobby's row pick, the course): select when it moves. At rest only its frame's light moves (PlaceFocusRing).
    std::string focusId;
    if (screen == 0) {
        const uint32_t focus = front_end::Focus();
        const std::array<uint32_t, 5> rules = front_end::Rules();
        const uint32_t picked[8] = {front_end::Mode(), rules[0], rules[1], rules[2], rules[4], 0, 0, front_end::Tvs() >= 2 ? 1u : 0u};
        const int target = front_end::PointerTarget(front_end::PickerPort());
        if (front_end::PlayersShown()) focusId.clear();
        else if (!front_end::RulesOpen()) focusId = target == front_end::kPointGo ? "go" : target == front_end::kPointRules ? "rulesbtn" : target == front_end::kPointPlayers ? "playersbtn" : target == front_end::kPointEnd ? "endbtn" : "";
        else focusId = focus == kRowStart ? "start" : focus == kRowRaces ? "races" : focus == kRowTwist ? "twistv" : "o" + std::to_string(focus * 8 + picked[focus]);
    }
    if (screen == 5 && front_end::CupTwist() != 0) focusId = "tcard" + std::to_string((front_end::CupTwistLit() + 4) % 5);
    if (screen == 10) focusId = "nk" + std::to_string(front_end::AddressNow().focus);
    if (screen == 7) focusId = "cubtn" + std::to_string(front_end::CupOverPick());
    static uint32_t s_pressed = 0; // (OK: the button it was on, which a rule's OK leaves for the next)
    if (const uint32_t pressed = page_change::g_pressed.load(); pressed != s_pressed) {
        s_pressed = pressed;
        if (!g_seen.focusId.empty() && !(PageRows() && g_change.phase != PageChange::kNone)) Animate(g_seen.focusId, kAnimPress);
    }
    static uint32_t s_started = 0;
    if (const uint32_t started = page_change::g_started.load(); started != s_started) {
        s_started = started;
        Animate(front_end::RulesOpen() ? "start" : "go", kAnimPress);
    }
    if (focusId != g_seen.focusId) {
        if (!focusId.empty() && !g_seen.focusId.empty()) {
            for (Anim& a : g_anims) { // (left before its light was over: the box is small again, the light isn't)
                if (a.kind == kAnimFocus) {
                    EndAnim(a);
                    a.target = nullptr;
                }
            }
            std::erase_if(g_anims, [](const Anim& a) { return a.target == nullptr; });
            Animate(focusId, kAnimFocus);
            if (screen == 0) Animate("fr", kAnimSelect);
        }
        g_seen.focusId = focusId;
    }
    if (screen == 1) {
        for (uint32_t p = 0; p < 12; ++p) {
            if ((joined >> p & 1u) == 0) continue;
            const std::string n = std::to_string(p);
            const uint32_t card = front_end::CardOf(p) % kCardCount, stage = front_end::StageOf(p);
            const uint32_t vehicle = front_end::VehicleOf(p), drift = front_end::DriftOf(p);
            if (card != g_seen.card[p] && stage == 0) Animate("card" + std::to_string(card), kAnimSelect); // the card light
            if (stage > g_seen.stage[p]) { // a pick: its OK
                Animate(stage == 1 ? "card" + std::to_string(card) : stage == 2 ? "ride" + n : stage == 3 ? "dt" + n : "row" + n, kAnimOk);
                if (stage == 1) Animate("face" + n, kAnimOk);
                // Done: the player's plate lights and jumps. With the vehicles in it (2 to 4 players) the plate stays, its tiles and
                // bars lie over it and would cut into the vehicle's name: the OK! jumps.
                const Rml::Element* const vehicles = Find("gar0");
                if (stage == 3) Animate((vehicles != nullptr && vehicles->IsVisible() ? "ok" : "row") + n, kAnimOk);
            } else if (stage == 1 && vehicle != g_seen.vehicle[p]) {
                Animate("ride" + n, kAnimSelect);
            } else if (stage == 2 && drift != g_seen.drift[p]) {
                Animate("dt" + n, kAnimSelect);
            }
            if (const uint32_t arrow = front_end::ArrowPress(p); arrow != g_seen.arrow[p]) { // an arrow pressed: its light
                Animate(((arrow & 1u) != 0 ? "ar" : "al") + n, kAnimArrow);
                g_seen.arrow[p] = arrow;
            }
            g_seen.card[p] = card;
            g_seen.stage[p] = stage;
            g_seen.vehicle[p] = vehicle;
            g_seen.drift[p] = drift;
        }
    } else if (screen == 3 || screen == 4) {
        for (uint32_t p = 0; p < 12; ++p) { // a box moved: its select; picked: its OK
            if ((joined >> p & 1u) == 0) continue;
            const uint32_t panel = screen == 4 ? front_end::TvOf(p) : front_end::TeamOf(p), picked = front_end::Picked(p) ? 1u : 0u;
            if (picked > g_seen.picked[p]) Animate("pb" + std::to_string(p), kAnimOk);
            else if (panel != g_seen.panel[p]) Animate("pb" + std::to_string(p), kAnimSelect);
            g_seen.panel[p] = panel;
            g_seen.picked[p] = picked;
        }
    } else if (screen == 2) {
        // (The drawn course's big picture, where there is no preview: it comes up growing, as the buttons do.)
        if (front_end::Decided() && !g_seen.decided && (g_shape.kind == front_end_layout::Kind::Narrow || g_shape.kind == front_end_layout::Kind::Ultra)) {
            Animate("prev", kAnimSelect);
            Animate("pvname", kAnimSelect);
        }
        g_seen.decided = front_end::Decided();
        for (uint32_t p = 0; p < 12; ++p) { // a cursor's move: the tile's select; a vote: its OK
            if ((joined >> p & 1u) == 0) continue;
            const int32_t v = front_end::VoteOf(p);
            const uint32_t cursor = front_end::CursorOf(p);
            const std::string tile = front_end::Mode() >= 2 ? "arena" : "course";
            if (cursor != g_seen.cursor[p]) Animate(tile + std::to_string(cursor), kAnimSelect);
            if (v != g_seen.vote[p] && v >= 0) { // (the course itself, and with it the player's number, and their row or card)
                Animate(tile + std::to_string(v), kAnimOk);
                Animate("cur" + std::to_string(p), kAnimOk);
                uint32_t row = 0;
                for (uint32_t o = 0; o < 12; ++o) row += (joined >> o & 1u) != 0 && front_end::VoteOf(o) >= 0 && front_end::VoteOrderOf(o) < front_end::VoteOrderOf(p) ? 1u : 0u;
                Animate("vote" + std::to_string(row), kAnimOk);
                Animate("own" + std::to_string(std::popcount(joined & ((1u << p) - 1u))), kAnimOk);
            }
            g_seen.vote[p] = v;
            g_seen.cursor[p] = cursor;
        }
    }
}


// Our page goes out under the game's fade, into a race (front_end::Leaving): the rows as in a page change, with no page after
// them. What it shows stays as it was: the race's start has already moved the players to their seats.
bool g_leaving = false;
void BeginLeaving() {
    g_leaving = true;
    if (!PageRows()) return;
    if (g_change.phase == PageChange::kOut) EndPageOut();
    else if (g_change.phase == PageChange::kIn) RestItems(g_change.to);
    const int view = g_change.to;
    g_change = {PageChange::kOut, view, view, false, NowFrames(), page_change::kLastDelay, {}, NowFrames(), 0};
    for (Anim& a : g_anims) EndAnim(a); // (a button's light would stay behind)
    g_anims.clear();
}
// The game's fade over our page: what is drawn, darker by as much as the picture under it.
void DimPage(float cover) {
    static float s_last = 0;
    if (cover == s_last && cover == 0.0f) return;
    s_last = cover;
    ForDocs([&] {
        if (cover <= 0.0f) g_doc->RemoveProperty("filter");
        else g_doc->SetProperty("filter", "brightness(" + std::to_string(1.0f - cover) + ")");
    });
}

bool DrawRml(bool active) {
    if (!aurora::rmlui::is_initialized()) {
        return false;
    }
    // Two TVs with the second display's window up: each TV its own page (TV 2's in aurora's second context).
    const bool perTv = active && front_end::Tvs() >= 2 && aurora::rmlui::second_context_shown();
    if (!perTv && g_doc2 != nullptr) {
        g_doc2->Close();
        g_ids.clear();
        g_doc2 = nullptr;
    }
    if (!active) {
        g_leaving = false;
        if (g_doc != nullptr) {
            g_anims.clear();
            g_seen = {};
            g_change = {};
            g_doc->Close(); // (closed, aurora skips RmlUi's pass again)
            g_ids.clear();
            g_doc = nullptr;
            aurora::rmlui::set_ui_scale(0.0f);
        }
        return true;
    }
    Rml::Context* context = aurora::rmlui::get_context();
    if (g_doc == nullptr) {
        front_end_art::Register();
        front_end_movie::Register();
        front_end_globe::Register();
        static bool s_prepared = false; // (the archives of the pages after Join)
        if (!s_prepared) {
            s_prepared = true;
            front_end_art::Prepare("/Scene/UI/MenuSingle.szs");
            front_end_art::Prepare("/Scene/UI/Race.szs");
        }
        front_end_pointer::Register();
        if (const char* test = EnvSwitches::Get("MKW_TEST_FRONT_END_MOVIE")) {
            front_end_movie::SelfTest(test);
        }
        (void)front_end_font::Registered();
        static bool s_checked = false;
        if (!s_checked) {
            s_checked = true;
            CheckIds(PageRml());
        }
        g_ids.clear();
        g_doc = context->LoadDocumentFromMemory(PageRml());
        if (g_doc == nullptr) {
            return false;
        }
        g_doc->AddEventListener(Rml::EventId::Click, &g_clicks);
        g_doc->Show();
    }
    if (perTv && g_doc2 == nullptr) {
        g_ids.clear();
        g_doc2 = aurora::rmlui::get_second_context()->LoadDocumentFromMemory(PageRml());
        if (g_doc2 != nullptr) {
            g_doc2->Show();
        }
    }
    if (front_end::Screen() == 1) front_end_movie::Ahead(); // (Characters: Courses is next)
    front_end_movie::Pump();
    if (front_end::GlobeNow().online) front_end_globe::Ahead();
    front_end_globe::Want(front_end::Screen() == 11 || front_end::Screen() == 12);
    front_end_globe::Pump();
    FeedMouse(context);
    // dp: 1080 to the window's height at every shape, 4:3 the narrowest (doc 113, front_end_layout.h): each page
    // places itself by the window's width. (At 16:9 the scale is the one it always had: settings_scale.h.)
    const Rml::Vector2i size = context->GetDimensions();
    const float sizeX = static_cast<float>(size.x), sizeY = static_cast<float>(size.y);
    const front_end_layout::Shape shape = front_end_layout::ShapeFor(sizeX, sizeY);
    const bool fitted = shape.exact;
    if (const float dp = fitted ? ResolutionScale(sizeX, sizeY) : front_end_layout::PageScale(sizeX, sizeY); dp > 0.0f) {
        aurora::rmlui::set_ui_scale(dp);
    }
    const uint32_t joined = front_end::Joined();
    const uint32_t count = static_cast<uint32_t>(std::popcount(joined));
    const uint32_t screen = front_end::Screen();
    g_linkSays = front_end::LinkSays();
    ++g_draws;
    DimPage(front_end::Cover());
    if (front_end::Leaving()) {
        if (!g_leaving) BeginLeaving();
        if (PageRows()) StepPageRows();
        return true;
    }
    if (PageRows()) BeginPageRows();
    const bool held = PageHeld(); // (the page as it was, going out)
    Rml::ElementDocument* const main = g_doc;
    for (uint32_t tv = 0; tv < (g_doc2 != nullptr ? 2u : 1u); ++tv) {
        g_doc = tv == 0 ? main : g_doc2;
        g_tv = tv;
        g_perTv = g_doc2 != nullptr;
        // (TV 2's page is laid out at the first window's size: aurora's record_second_frame.)
        g_shape = fitted ? front_end_layout::Shape{} : shape;
        static std::array<int, 2> s_width{};
        if (s_width[tv] != g_shape.width) {
            s_width[tv] = g_shape.width;
            RT_LOGF("front-end", "front end: page: TV %u is %d dp wide (%d x %d)%c", tv + 1, g_shape.width, size.x, size.y, 10);
        }
        if (!held) SetClass("page", "on-lobby", screen == 0);
        if (!held) SetClass("page", "on-chars", screen == 1);
        if (!held) SetClass("page", "on-courses", screen == 2);
        if (!held) SetClass("page", "on-teams", screen == 3);
        if (!held) SetClass("page", "on-tvs", screen == 4);
        if (!held) SetClass("page", "on-twist", screen == 5 || screen == 8);
        if (PageRows() ? !held && (screen == 5 || screen == 8) : screen != g_seen.screen || screen == 8) SetClass("page", "sudden", screen == 8);
        if (!held) SetClass("page", "on-ctable", screen == 6 || screen == 7);
        if (!held) SetClass("page", "on-address", screen == 10);
        if (!held) SetClass("page", "on-globe", screen == 11);
        if (!held) SetClass("page", "on-homes", screen == 12);
        DrawSpace(screen);
        // (No Back where it does nothing: the twist, the standings and the night's end go on by themselves or by A.)
        const bool backShown = screen < 5 || screen >= 10 || (screen == 7 && !front_end::NightNow().over);
        if (!PageRows() || g_change.phase != PageChange::kOut) { // (it goes and comes between the two pages)
            SetClass("back", "hide", !backShown);
            SetClass("back-shadow", "hide", !backShown);
        }
        DrawAsk();
        if (held) {
        } else if (screen == 0) {
            DrawLobby(joined, count);
        } else if (screen == 1) {
            // (MKW_PERF_STATS: our part of the page's frame, apart from RmlUi's layout and drawing.)
            static const bool s_perf = EnvSwitches::Get("MKW_PERF_STATS") != nullptr;
            const uint64_t start = s_perf ? SDL_GetPerformanceCounter() : 0;
            DrawChars(joined);
            if (s_perf) {
                static uint64_t s_ticks = 0;
                static uint32_t s_frames = 0;
                s_ticks += SDL_GetPerformanceCounter() - start;
                if (++s_frames == 240) {
                    RT_LOGF("front-end", "front end: page: characters: our part %.3f ms/frame%c",
                            static_cast<double>(s_ticks) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency()) / 240.0, 10);
                    s_ticks = 0;
                    s_frames = 0;
                }
            }
        } else if (screen == 10) {
            DrawAddress();
        } else if (screen == 11) {
            DrawGlobe();
        } else if (screen == 12) {
            DrawHomes(joined);
        } else if (screen == 5) {
            DrawTwist();
        } else if (screen == 8) {
            DrawSudden();
        } else if (screen == 6 || screen == 7) {
            DrawTable(screen == 7);
        } else if (screen >= 3) {
            DrawPanels(joined, screen == 4);
        } else {
            // (MKW_PERF_STATS: as the characters', our part of the course page's frame.)
            static const bool s_perf = EnvSwitches::Get("MKW_PERF_STATS") != nullptr;
            const uint64_t start = s_perf ? SDL_GetPerformanceCounter() : 0;
            DrawCourses(joined);
            if (s_perf) {
                static uint64_t s_ticks = 0;
                static uint32_t s_frames = 0;
                s_ticks += SDL_GetPerformanceCounter() - start;
                if (++s_frames == 240) {
                    RT_LOGF("front-end", "front end: page: courses: our part %.3f ms/frame%c",
                            static_cast<double>(s_ticks) * 1000.0 / static_cast<double>(SDL_GetPerformanceFrequency()) / 240.0, 10);
                    s_ticks = 0;
                    s_frames = 0;
                }
            }
        }
        // A player's controller gone: the game's own reconnect window is up (menu_front_end.part.h PadWait), drawn
        // under our page, so the page steps aside until it has closed.
        if (front_end::PadWindowDrawn()) {
            DrawPadWindow(tv == 0);
            // (The window's text check, once a wait and TV, 20 frames in.)
            static uint32_t s_waitFrames = 0;
            if (tv == 0) {
                s_waitFrames = front_end::WaitingPort() >= 0 ? s_waitFrames + 1 : 0;
            }
            if (s_waitFrames == 20) {
                CheckTextFits("reconnect window");
            }
        } else {
            SetClass("page", "hide", front_end::WaitingPort() >= 0);
        }
        // (The text check, once a page and TV, 20 frames in: the page laid out, the fitted sizes settled.)
        static uint32_t s_screen = ~0u, s_frames = 0, s_checked = 0;
        if (tv == 0) {
            s_frames = screen == s_screen ? s_frames + 1 : 0;
            s_screen = screen;
        }
        const uint32_t bit = 1u << (screen * 2 + tv);
        static const char* const kNames[8] = {"lobby", "characters", "courses", "teams", "screens", "twist", "standings", "cup over"};
        const bool still = !PageRows() || g_change.phase == PageChange::kNone;
        if ((PageRows() ? s_frames >= 20 && still : s_frames == 20) && screen < 8 && (s_checked & bit) == 0) {
            s_checked |= bit;
            CheckTextFits(kNames[screen]);
        }
        DrawCountdown(tv == 0);
        if (Rml::Element* const words = Find("band"); words != nullptr) { // (the strip comes and goes with its words)
            SetClass("bandbg", "hide", words->GetInnerRML().empty());
            SetProp("bandbg", "opacity", words->GetProperty("opacity")->ToString());
            SetProp("bandbg", "width", std::to_string(g_shape.right - 612) + "dp");
        }
        static uint32_t s_clicked = 0, s_noAsk = 0;
        if (tv == 0) s_noAsk = front_end::AskNow().open ? 0 : s_noAsk + 1;
        if (tv == 0 && s_frames >= 40 && still && screen < 8 && (s_clicked & bit) == 0 && s_noAsk > 5) { // (the question gone, the page laid out without it) // (the page has slid in: about 25 frames)
            s_clicked |= bit;
            CheckClicks(kNames[screen]);
        }
        static uint32_t s_ask = 0; // (a question: its own check, each time it opens)
        if (tv == 0) {
            s_ask = front_end::AskNow().open ? s_ask + 1 : 0;
            if (s_ask == 20) {
                CheckTextFits("question");
                CheckClicks("question");
            }
        }
        if (tv == 0 && screen < 8) TestResize(screen, kNames[screen]);
        static uint32_t s_rules = 0; // (the rules, over Join: their own check, once)
        if (tv == 0 && s_rules < 40) {
            s_rules = screen == 0 && front_end::RulesOpen() && still ? s_rules + 1 : 0;
            if (s_rules == 40) {
                CheckTextFits("rules");
                CheckClicks("rules");
            }
        }
        if (screen == 0) players::Check();
    }
    g_doc = main;
    g_tv = 0;
    Watch(joined);
    StepAnims();
    StepPageTexts();
    PlaceFocusRing();
    return true;
}
#endif
} // namespace

#ifdef AURORA_ENABLE_RMLUI
// A player's P-tag as the Join boxes draw it (.jb .tag: a rounded box in the player's colour, a dark frame, "P<n>"
// in white in the game's font), drawn w x h into rgba (straight alpha), for the game's own connect boxes and its
// reconnect window (eight_view reconnect.part.h; the user, Dec 19: "switch to ptags too"). False when the font
// isn't read.
bool DrawPlayerTag(uint32_t player, int w, int h, std::vector<uint8_t>& rgba) {
    if (player >= 12) return false;
    // (.jb .tag 187 x 82, frame 5, corners 14, at the cell's width)
    const float tw = static_cast<float>(w) - 3.0f, k = tw / 187.0f, th = 82.0f * k, frame = std::max(1.5f, 5.0f * k),
                r = 14.0f * k;
    std::vector<float> cover, fill;
    if (!front_end_font::RasterText("P" + std::to_string(player + 1), th * 0.7f, w, h, cover, fill)) return false;
    const uint8_t* c = kColours[player];
    rgba.assign(size_t(w) * h * 4, 0);
    const float cx = w / 2.0f, cy = h / 2.0f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // The rounded box's distance (negative inside).
            const float qx = std::fabs(x + 0.5f - cx) - (tw / 2 - r), qy = std::fabs(y + 0.5f - cy) - (th / 2 - r);
            const float d = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
            const float box = std::clamp(0.5f - d, 0.0f, 1.0f), inner = std::clamp(0.5f - (d + frame), 0.0f, 1.0f);
            float rgb[3];
            for (int i = 0; i < 3; ++i) rgb[i] = c[i] * inner + 20.0f * (1 - inner);
            const size_t at = size_t(y) * w + x;
            const float a = cover[at], f = fill[at];
            for (int i = 0; i < 3; ++i) rgb[i] = rgb[i] * (1 - a) + 255.0f * f + 16.0f * (a - f);
            const float alpha = std::max(box, a);
            uint8_t* o = &rgba[at * 4];
            for (int i = 0; i < 3; ++i) o[i] = static_cast<uint8_t>(std::clamp(rgb[i], 0.0f, 255.0f) + 0.5f);
            o[3] = static_cast<uint8_t>(alpha * 255.0f + 0.5f);
        }
    }
    return true;
}
#else
bool DrawPlayerTag(uint32_t, int, int, std::vector<uint8_t>&) { return false; }
#endif
namespace {

void DrawImGui() {
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 size(io.DisplaySize.x * 0.42f, io.DisplaySize.y * 0.5f);
    ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - size.x) / 2, (io.DisplaySize.y - size.y) / 2), ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.92f);
    if (ImGui::Begin("Front end (doc 102)", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
        ImGui::Text("Players in: %d (A on a controller joins, B leaves)", std::popcount(front_end::Joined()));
        if (const int32_t wait = front_end::WaitingPort(); wait >= 0) {
            ImGui::TextColored(ImVec4(1.0f, 0.88f, 0.3f, 1.0f), "Player %d's controller: communication interrupted. Press A.", wait + 1);
        }
        int tvs = static_cast<int>(front_end::Tvs());
        if (ImGui::SliderInt("TVs", &tvs, 1, 2)) {
            front_end::Tvs() = static_cast<uint32_t>(tvs);
        }
        ImGui::Checkbox("Teams", &front_end::Teams());
        int course = static_cast<int>(front_end::Course());
        if (ImGui::InputInt("Course (0x00-0x1F)", &course)) {
            front_end::Course() = static_cast<uint32_t>(course < 0 ? 0 : course > 0x1F ? 0x1F : course);
        }
        ImGui::Spacing();
        if (ImGui::Button("Start", ImVec2(-1, 60))) {
            front_end::Start();
        }
        ImGui::TextWrapped("Player 1: A or Start starts too. The game's menu pages under this get no input.");
    }
    ImGui::End();
}

} // namespace

// Test switch MKW_TEST_COVER_SHOTS=1 (with MKW_CAPTURE_DIR): from our page's first frame on, every frame of every fade of the
// game's is saved, and the 15 after it: cover-NNNNN.bmp. The ways into and out of races as pictures, however long the races.
void CoverShots() {
    static const bool s_on = EnvSwitches::Get("MKW_TEST_COVER_SHOTS") != nullptr;
    if (!s_on) return;
    static bool s_page = false;
    static uint32_t s_frame = 0, s_left = 0;
    ++s_frame;
    s_page = s_page || front_end::Active();
    if (s_page && front_end::GameFade() > 0.0f) s_left = 15;
    if (s_left == 0) return;
    --s_left;
    char name[24];
    std::snprintf(name, sizeof(name), "cover-%05u", s_frame);
    FrameCaptureNamed(name);
}

void Draw() noexcept {
    CoverShots();
    // (Leaving: up until the fade has covered it, and only if it was up.)
    const bool active = front_end::Active() || (front_end::Leaving() && front_end::Cover() < 1.0f);
#ifdef AURORA_ENABLE_RMLUI
    if (DrawRml(active)) {
        return;
    }
#endif
    if (active) {
        DrawImGui();
    }
}

} // namespace settings_overlay::front_end_page
