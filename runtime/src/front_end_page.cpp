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
#include <dolphin/pad.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>

#include "hle/input/pad_hle.h"
#include "env_switches.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace front_end {
bool Active();
void Start();
uint32_t& Players();
uint32_t& Tvs();
bool& Teams();
uint32_t& Course();
uint32_t Joined();
uint32_t Focus();
uint32_t Mode();
std::array<uint32_t, 5> Rules();
bool Refused();
uint32_t Tv(uint32_t port);
uint32_t Screen();
uint32_t CardOf(uint32_t port);
uint32_t StageOf(uint32_t port);
uint32_t VehicleOf(uint32_t port);
uint32_t MousePort();
uint32_t Cup();
uint32_t CourseRow();
uint32_t CupCourse(uint32_t cup, uint32_t row);
int32_t VoteOf(uint32_t port);
uint32_t PickerPort();
uint32_t SeriesRace();
uint32_t SeriesRaces();
uint32_t DriftOf(uint32_t port);
uint32_t RaceCount();
enum : int {
    kClickOption, kClickRuleLeft, kClickRuleRight, kClickStart, kClickCard, kClickBox, kClickVehicleLeft,
    kClickVehicleRight, kClickVehicle, kClickDriftLeft, kClickDriftRight, kClickDrift, kClickBack, kClickCup, kClickCourse
};
void Clicked(int kind, uint32_t index);
} // namespace front_end

#include "front_end_movie.h"
namespace front_end_art {
void Register(); // front_end_art.cpp
}
namespace front_end_font {
bool Registered(); // front_end_font.cpp: the game's font is RmlUi's (keeps that file linked)
}

namespace settings_overlay::front_end_page {
namespace {

#ifdef AURORA_ENABLE_RMLUI
// The pages, doc 102's redo mockups (frontend-study/redo/mock2.py; approved Dec 2026). Sizes are the mockups' pixels
// at 1920x1080, in dp: while the page is up aurora's UI scale is the window's height / 1080, so the page is the
// mockup at any window size (centred, 16:9). The game's own art from the disc (game://, front_end_art.cpp) and its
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
div, img { position: absolute; box-sizing: border-box; white-space: nowrap; }
.hide { display: none; }
.t-lit { font-family: "KartLit"; }
.t-dim { font-family: "KartDim"; }
.t-white { font-family: "KartWhite"; }
.t-focus { font-family: "KartFocus"; }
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
#band { right: 100dp; top: 929.65dp; line-height: 56.7dp; white-space: pre; }
.glass { border: 2dp #808088; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012cd #0c0c0ecd); }
.opt { border: 2dp #968c46; decorator: )RCSS" STRIPES R"RCSS(, vertical-gradient(#101012cd #0c0c0ecd); text-align: center; }
.opt.picked { border: 3dp #ecc046; image-color: #bb7f004d;
              decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_pattern_chek_alpha_nasi_32x32.tpl repeat),
                         vertical-gradient(#e02900eb #b02100eb); }
.frame { border: 3dp #ffec3c; }
.tag { width: 78dp; height: 34dp; border-radius: 6dp; border: 2dp #141414; text-align: center; font-size: 45.3dp; line-height: 30dp; }
.arrow { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl); }
.arrow.right { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
#lobby, #chars, #courses { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; display: none; }
#page.on-lobby #lobby, #page.on-chars #chars, #page.on-courses #courses { display: block; }
.tile { top: 146dp; width: 140dp; height: 150dp; }
.tile img.pad { left: 18dp; top: 32dp; width: 104dp; height: 104dp; }
.tile img.a { left: 44dp; top: 58dp; width: 52dp; height: 52dp; }
.tile .tag { left: 31dp; top: 7dp; }
.tile.out img.pad { opacity: 0.22; }
.tile.out .tag { opacity: 0.45; }
.tile.in img.a { display: none; }
.label { left: 92dp; width: 318dp; height: 59dp; background-color: #000000c8; border-bottom: 3dp #968c1e; }
.label div { left: 30dp; top: 0dp; line-height: 58dp; }
.row-opt { width: 344dp; height: 62dp; line-height: 58dp; }
.row-opt.picked { line-height: 56dp; }
#start { line-height: 130dp; text-align: center; }
#start.off { opacity: 0.45; }
.card { width: 128dp; height: 140dp; }
.card img { left: 18dp; top: 10dp; width: 92dp; height: 92dp; }
.player { width: 560dp; height: 116dp; }
.player .tag { left: 4dp; top: 13dp; }
.player img.face { left: 70dp; top: 34dp; width: 64dp; height: 64dp; }
.player .name { left: 150dp; top: 1.65dp; line-height: 56.7dp; }
.player img.ride { left: 188dp; top: 63dp; width: 88dp; height: 46dp; }
.player .vehicle { left: 147dp; width: 170dp; top: 57.65dp; line-height: 56.7dp; text-align: center; }
.player .arrow { width: 49dp; height: 40dp; top: 66dp; }
.dbox { left: 340dp; top: 66dp; width: 186dp; height: 40dp; text-align: center; }
.dbox div { left: 0dp; right: 0dp; top: -8.35dp; line-height: 56.7dp; }
.dbox.empty { border: 1dp #5a5a5a96; }
.dbox .frame { left: -5dp; top: -5dp; width: 192dp; height: 46dp; display: none; }
.dbox.picking .frame { display: block; }
.cup { top: 146dp; width: 206dp; height: 132dp; }
.cup img { left: 55dp; top: 18dp; width: 96dp; height: 96dp; }
.cup.pl img { left: 48dp; top: 11dp; width: 110dp; height: 110dp; }
.course { left: 90dp; width: 1110dp; height: 90dp; }
.course div { left: 40dp; top: 4.45dp; line-height: 83.1dp; }
#panel { left: 1240dp; top: 314dp; width: 620dp; height: 400dp; }
#pcup { left: 225dp; top: 33dp; width: 170dp; height: 170dp; }
#panel div { left: 0dp; right: 0dp; text-align: center; white-space: pre; }
.stack { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
/* The slanted look (MKW_FRONT_END_LOOK=slant, doc 102 section 8.4): as the game's pages, whole stacks of buttons turn
   a few degrees and step over each other on the flag; the buttons themselves stay square. */
#page.slant #lstack { transform: rotate(-1.5deg); transform-origin: 1000dp 560dp; }
#page.slant #lcol { transform: rotate(1.2deg); transform-origin: 310dp 520dp; }
#page.slant #rcol { transform: rotate(-1.2deg); transform-origin: 1610dp 520dp; }
#page.slant #cstack { transform: rotate(-2deg); transform-origin: 670dp 470dp; }
#page.slant #panel { transform: rotate(2.5deg); }
)RCSS";
#undef STRIPES

// The players' colours: 1-4 the game's (its HUD and controller page: yellow, blue, red, green), 5-12 the fork's
// (divider.part.h kExtraHudColours; 12 black draws with its light colour on the dark page). 13: the unlit courses.
constexpr uint8_t kColours[13][3] = {{240, 200, 0},   {20, 130, 240}, {225, 30, 30},   {40, 190, 70},  {150, 70, 255},
                                     {255, 130, 0},   {0, 190, 160},  {255, 80, 170},  {150, 90, 40},  {170, 240, 30},
                                     {235, 235, 240}, {110, 110, 125}, {150, 130, 40}};
constexpr const char* kRowNames[7] = {"Mode", "Class", "CPU", "Items", "Courses", "Races", "Screens"};
const char* const kRowOptions[7][4] = {{"VS", "Team VS", "Balloon Battle", "Coin Runners"},
                                       {"50cc", "100cc", "150cc", "Mirror"},
                                       {"Easy", "Normal", "Hard", "None"},
                                       {"Balanced", "Aggressive", "Strategic", "None"},
                                       {"Choose", "Random", "In Order"},
                                       {},
                                       {"One TV", "Two TVs"}};
constexpr uint32_t kRowCount = 7, kRowRaces = 5, kRowScreens = 6, kRowStart = 7;
constexpr int kRowY = 326, kRowPitch = 74, kOptX = 440, kOptW = 344, kOptPitch = 358;

// The cards (menu_front_end.part.h kCards, the same order): the game's 64x64 icon and the name.
struct CardArt {
    const char* code;
    const char* name;
};
constexpr CardArt kCardArt[25] = {
    {"baby_mario", "Baby Mario"}, {"baby_luigi", "Baby Luigi"}, {"baby_peach", "Baby Peach"}, {"baby_daisy", "Baby Daisy"},
    {"kinopio", "Toad"},          {"kinopico", "Toadette"},     {"noko", "Koopa Troopa"},     {"karon", "Dry Bones"},
    {"mario", "Mario"},           {"luigi", "Luigi"},           {"peach", "Peach"},           {"daisy", "Daisy"},
    {"yoshi", "Yoshi"},           {"catherine", "Birdo"},       {"didy", "Diddy Kong"},       {"koopa_jr", "Bowser Jr."},
    {"wario", "Wario"},           {"waluigi", "Waluigi"},       {"donky", "Donkey Kong"},     {"koopa", "Bowser"},
    {"teresa", "King Boo"},       {"roseta", "Rosalina"},       {"funky", "Funky Kong"},      {"hone_koopa", "Dry Bowser"},
    {"mii_suit_a", "Mii"}};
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

std::string Hex(const uint8_t* c, double k, const char* alpha) {
    char out[16];
    auto v = [k](uint8_t x) { return std::min(255, static_cast<int>(x * k + 0.5)); };
    std::snprintf(out, sizeof(out), "#%02x%02x%02x%s", v(c[0]), v(c[1]), v(c[2]), alpha);
    return out;
}

std::string Tag(const char* id, int player, int left, int top) {
    char buf[160];
    std::snprintf(buf, sizeof(buf), "<div class=\"tag p%d\" id=\"%s\" style=\"left: %ddp; top: %ddp;\">P%d</div>", player, id, left, top,
                  player);
    return buf;
}

// MKW_FRONT_END_LOOK=slant: the slanted look (the course rows also step right, Cascade() a row).
bool Slant() {
    static const bool s_slant = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_LOOK");
        return v != nullptr && std::strcmp(v, "slant") == 0;
    }();
    return s_slant;
}
int Cascade() { return Slant() ? 22 : 0; }

std::string PageRml() {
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
                      ".tag.p%d { background-color: %s; }\n.arrow.p%d { image-color: %s; }\n",
                      p + 1, Hex(c, 0.55, "").c_str(), Hex(c, 0.34 * 1.15, "c8").c_str(), Hex(c, 0.34 * 0.85, "c8").c_str(), p + 1,
                      Hex(c, 1, "").c_str(), Hex(c, 0.5 * 1.15, "e1").c_str(), Hex(c, 0.5 * 0.85, "e1").c_str(), p + 1,
                      Hex(c, 1, "").c_str(), p + 1, Hex(light, 1, "").c_str());
        css += buf;
    }
    // The lobby (mockup 1): the 12 controllers, then the rules rows (the game's Rules page), Races, Screens, Start.
    std::string lobby;
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"tile glass out\" id=\"tile%d\" style=\"left: %ddp;\">"
                      "<img class=\"pad\" id=\"art%d\" src=\"game://Scene/UI/MenuMulti.szs/pad_recognize/timg/tt_gccon_body.tpl\"/>"
                      "<img class=\"a\" src=\"game://Scene/UI/Race.szs/game_image/timg/tt_remokon_new_a.tpl\"/>%s</div>\n",
                      p, 60 + p * 152, p, Tag("", p + 1, 31, 7).c_str());
        lobby += buf;
    }
    lobby += "<div class=\"stack\" id=\"lstack\">";
    for (uint32_t r = 0; r < kRowCount; ++r) {
        const int y = kRowY + static_cast<int>(r) * kRowPitch;
        std::snprintf(buf, sizeof(buf), "<div class=\"label\" style=\"top: %ddp;\"><div id=\"lab%u\">%s</div></div>\n", y + 2, r,
                      kRowNames[r]);
        lobby += buf;
        for (uint32_t k = 0; k < 4 && kRowOptions[r][k] != nullptr; ++k) {
            std::snprintf(buf, sizeof(buf), "<div class=\"row-opt opt\" id=\"o%u\" style=\"left: %ddp; top: %ddp;\">%s</div>\n", r * 8 + k,
                          kOptX + static_cast<int>(k) * kOptPitch, y, kRowOptions[r][k]);
            lobby += buf;
        }
    }
    {
        const int y = kRowY + static_cast<int>(kRowRaces) * kRowPitch;
        const int x0 = kOptX + 44, x1 = kOptX + 2 * kOptW + (kOptPitch - kOptW) - 44;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"row-opt opt picked t-lit\" id=\"races\" style=\"left: %ddp; top: %ddp; width: %ddp;\"></div>\n"
                      "<div class=\"arrow\" id=\"rl%u\" style=\"left: %ddp; top: %ddp; width: 32dp; height: 52dp; image-color: #dcdcff;\"></div>\n"
                      "<div class=\"arrow right\" id=\"rr%u\" style=\"left: %ddp; top: %ddp; width: 32dp; height: 52dp; image-color: #dcdcff;\"></div>\n",
                      x0, y, x1 - x0, kRowRaces, kOptX + 2, y + 5, kRowRaces, x1 + 10, y + 5);
        lobby += buf;
        const int sx = kOptX + 2 * kOptPitch, sy = kRowY + static_cast<int>(kRowRaces) * kRowPitch;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"pl lit p1 large t-lit\" id=\"start\" style=\"left: %ddp; top: %ddp; width: %ddp; height: %ddp;\">"
                      "Start</div>\n<div class=\"frame\" id=\"fr\"></div>\n",
                      sx, sy, 2 * kOptW + (kOptPitch - kOptW), kRowPitch + 62);
        lobby += buf;
    }
    lobby += "</div>";
    // Characters & Vehicles (mockup 2): the cards in the middle (5 x 5, pictures only), the players in rows down both
    // sides (odd left, even right): tag, character and name; the vehicle, then the drift, each a step with arrows.
    std::string chars;
    for (int i = 0; i < 25; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"card glass\" id=\"card%d\" style=\"left: %ddp; top: %ddp;\">"
                      "<img src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_%s_64x64.tpl\"/></div>\n",
                      i, 620 + (i % 5) * 138, 146 + (i / 5) * 152, kCardArt[i].code);
        chars += buf;
    }
    std::string cols[2];
    for (int p = 0; p < 12; ++p) {
        const std::string id = "ct" + std::to_string(p);
        chars += Tag(id.c_str(), p + 1, 0, 0);
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"player pl p%d hide\" id=\"row%d\" style=\"left: %ddp; top: %ddp;\">%s"
                      "<img class=\"face\" id=\"face%d\" src=\"\"/><div class=\"name t-dim\" id=\"who%d\"></div>"
                      "<img class=\"ride\" id=\"ride%d\" src=\"\"/><div class=\"vehicle t-dim\" id=\"veh%d\">Vehicle</div>"
                      "<div class=\"arrow p%d\" id=\"vl%d\" style=\"left: 142dp;\"></div>"
                      "<div class=\"arrow right p%d\" id=\"vr%d\" style=\"left: 274dp;\"></div>"
                      "<div class=\"dbox empty\" id=\"db%d\"><div class=\"t-dim\" id=\"dt%d\">Drift</div><div class=\"frame\"></div></div>"
                      "<div class=\"arrow p%d\" id=\"dl%d\" style=\"left: 300dp;\"></div>"
                      "<div class=\"arrow right p%d\" id=\"dr%d\" style=\"left: 518dp;\"></div></div>\n",
                      p + 1, p, p % 2 == 0 ? 30 : 1890 - 560, 146 + (p / 2) * 125, Tag("", p + 1, 4, 13).c_str(), p, p, p, p, p + 1, p,
                      p + 1, p, p, p, p + 1, p, p + 1, p);
        cols[p % 2] += buf;
    }
    chars += "<div class=\"stack\" id=\"lcol\">" + cols[0] + "</div><div class=\"stack\" id=\"rcol\">" + cols[1] + "</div>";
    // Courses (mockup 3): the 8 cups (icons only, as the game's), the cup's 4 courses with the votes, the race panel.
    std::string courses;
    for (int i = 0; i < 8; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"cup glass\" id=\"cup%d\" style=\"left: %ddp;\">"
                      "<img src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_%s_00.tpl\"/></div>\n",
                      i, 60 + i * 226, kCupArt[i].code);
        courses += buf;
    }
    courses += "<div class=\"stack\" id=\"cstack\">";
    for (int r = 0; r < 4; ++r) {
        std::snprintf(buf, sizeof(buf), "<div class=\"course pl p13\" id=\"course%d\" style=\"left: %ddp; top: %ddp;\"><div class=\"large t-dim\" id=\"cn%d\"></div></div>\n",
                      r, 90 + r * Cascade(), 314 + r * 104, r);
        courses += buf;
    }
    for (int p = 0; p < 12; ++p) {
        const std::string id = "vote" + std::to_string(p);
        courses += Tag(id.c_str(), p + 1, 0, 0);
    }
    courses += "</div>";
    courses += "<div class=\"glass\" id=\"panel\"><img id=\"pcup\" src=\"\"/>"
               "<div class=\"large t-lit\" id=\"pname\" style=\"top: 198.45dp; line-height: 83.1dp;\"></div>"
               "<div class=\"t-focus\" id=\"prace\" style=\"top: 271.65dp; line-height: 56.7dp;\"></div>"
               "<div class=\"t-white\" id=\"pfacts\" style=\"top: 321.65dp; line-height: 56.7dp;\"></div></div>";
    return "<rml><head><style>" + css +
           "</style></head><body><div id=\"page\" class=\"on-lobby" + std::string(Slant() ? " slant" : "") + "\"><div id=\"title\"></div>"
           "<div id=\"lobby\">" + lobby + "</div><div id=\"chars\">" + chars + "</div><div id=\"courses\">" + courses +
           "</div><div id=\"band\"></div>"
           // The game's Back button (its menus' bottom left): the arrow, the red B (the button pictures' font) and Back,
           // in the title's grey, on the white plate. A click is a B press (menu_front_end.part.h).
           "<div id=\"back-shadow\"></div><div id=\"back\"><div class=\"inner\"></div><div class=\"arrow-glyph\">&#x2190;</div>"
           "<div class=\"b\"></div><div class=\"word\">Back</div></div></div></body></rml>";
}

Rml::ElementDocument* g_doc = nullptr;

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
class ClickListener final : public Rml::EventListener {
public:
    void ProcessEvent(Rml::Event& event) override {
        for (Rml::Element* e = event.GetTargetElement(); e != nullptr; e = e->GetParentNode()) {
            const Rml::String& id = e->GetId();
            uint32_t n = 0;
            if (id == "start") return front_end::Clicked(front_end::kClickStart, 0);
            if (id == "back") return front_end::Clicked(front_end::kClickBack, 0);
            if (IdNumber(id, "o", n)) return front_end::Clicked(front_end::kClickOption, n);
            if (IdNumber(id, "rl", n)) return front_end::Clicked(front_end::kClickRuleLeft, n);
            if (IdNumber(id, "rr", n)) return front_end::Clicked(front_end::kClickRuleRight, n);
            if (IdNumber(id, "vl", n)) return front_end::Clicked(front_end::kClickVehicleLeft, n);
            if (IdNumber(id, "vr", n)) return front_end::Clicked(front_end::kClickVehicleRight, n);
            if (IdNumber(id, "ride", n) || IdNumber(id, "face", n)) return front_end::Clicked(front_end::kClickVehicle, n);
            if (IdNumber(id, "dl", n)) return front_end::Clicked(front_end::kClickDriftLeft, n);
            if (IdNumber(id, "dr", n)) return front_end::Clicked(front_end::kClickDriftRight, n);
            if (IdNumber(id, "db", n)) return front_end::Clicked(front_end::kClickDrift, n);
            if (IdNumber(id, "row", n)) return front_end::Clicked(front_end::kClickBox, n);
            if (IdNumber(id, "card", n)) return front_end::Clicked(front_end::kClickCard, n);
            if (IdNumber(id, "cup", n)) return front_end::Clicked(front_end::kClickCup, n);
            if (IdNumber(id, "course", n)) return front_end::Clicked(front_end::kClickCourse, n);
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
void SetText(const std::string& id, const std::string& text) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetInnerRML() != text) {
        e->SetInnerRML(text);
    }
}
void SetClass(const std::string& id, const char* cls, bool on) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->IsClassSet(cls) != on) {
        e->SetClass(cls, on);
    }
}
void SetClasses(const std::string& id, const std::string& classes) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetClassNames() != classes) {
        e->SetClassNames(classes);
    }
}
void SetSrc(const std::string& id, const std::string& src) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetAttribute<Rml::String>("src", "") != src) {
        e->SetAttribute("src", src);
    }
}
void SetBox(const std::string& id, int left, int top, int width = -1, int height = -1) {
    Rml::Element* e = g_doc->GetElementById(id);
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
std::string N(uint32_t i) { return std::to_string(i); }

// The pad picture for a port: the GameCube pad for GameCube pads, the keyboard and the bridge pads with none;
// the Classic Controller for any other gamepad.
const char* PadArt(uint32_t port) {
    const s32 index = PADGetIndexForPort(port);
    SDL_Gamepad* gamepad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
    return gamepad == nullptr || PAD_HLE_IsGameCubePad(gamepad) ? "tt_gccon_body" : "tt_clacon_body";
}

void DrawLobby(uint32_t joined, uint32_t count) {
    char text[96];
    std::snprintf(text, sizeof(text), "Multiplayer (%uP)", count);
    SetText("title", text);
    for (uint32_t p = 0; p < 12; ++p) {
        const bool in = (joined >> p & 1u) != 0;
        SetClasses("tile" + N(p), in ? "tile pl lit p" + N(p + 1) + " in" : std::string("tile glass out"));
        SetSrc("art" + N(p), std::string("game://Scene/UI/MenuMulti.szs/pad_recognize/timg/") + (in ? PadArt(p) : "tt_gccon_body") + ".tpl");
    }
    const std::array<uint32_t, 5> rules = front_end::Rules(); // class, CPU, items, races, courses
    const uint32_t picked[7] = {front_end::Mode(), rules[0], rules[1], rules[2], rules[4], 0, front_end::Tvs() >= 2 ? 1u : 0u};
    const uint32_t focus = front_end::Focus();
    for (uint32_t r = 0; r < kRowCount; ++r) {
        SetClasses("lab" + N(r), r == focus ? "t-focus" : "t-white");
        for (uint32_t k = 0; k < 4 && kRowOptions[r][k] != nullptr; ++k) {
            SetClasses("o" + N(r * 8 + k), k == picked[r] ? "row-opt opt picked t-lit" : "row-opt opt t-dim");
        }
    }
    const uint32_t races = front_end::RaceCount();
    std::snprintf(text, sizeof(text), "%u race%s", races, races == 1 ? "" : "s");
    SetText("races", text);
    SetClass("start", "off", count < 2);
    // The focus frame: 3 dp outside the focused row's pick (Races: its value; Start: the button).
    const int y = kRowY + static_cast<int>(std::min(focus, kRowScreens)) * kRowPitch;
    if (focus == kRowStart) {
        SetBox("fr", kOptX + 2 * kOptPitch - 3, kRowY + static_cast<int>(kRowRaces) * kRowPitch - 3, 2 * kOptW + (kOptPitch - kOptW) + 6,
               kRowPitch + 62 + 6);
    } else if (focus == kRowRaces) {
        SetBox("fr", kOptX + 44 - 3, y - 3, 2 * kOptW + (kOptPitch - kOptW) - 88 + 6, 68);
    } else {
        SetBox("fr", kOptX + static_cast<int>(picked[focus]) * kOptPitch - 3, y - 3, kOptW + 6, 68);
    }
    SetText("band", front_end::Refused() ? "2 players or more to start." : "A: join.  Pick the mode and the rules, then Start.");
}

void DrawChars(uint32_t joined) {
    SetText("title", "Characters &amp; Vehicles");
    SetText("band", "Character, vehicle, then drift.  Everyone at once.");
    // Cards: lit in the colour of the first player choosing on it, with up to 4 of their tags at its foot.
    std::array<int, 25> onCard{};
    std::array<int, 25> first{};
    first.fill(-1);
    for (uint32_t p = 0; p < 12; ++p) {
        const bool in = (joined >> p & 1u) != 0;
        const uint32_t card = front_end::CardOf(p) % 25;
        const uint32_t stage = front_end::StageOf(p);
        const bool choosing = in && stage == 0;
        const int k = choosing ? onCard[card]++ : 4;
        SetClass("ct" + N(p), "hide", k >= 4);
        if (k < 4) {
            if (first[card] < 0) first[card] = static_cast<int>(p);
            const int cx = 620 + static_cast<int>(card % 5) * 138 + 30 + (k % 2) * 68, cy = 146 + static_cast<int>(card / 5) * 152 + 140 - 22 - (k / 2) * 38;
            SetBox("ct" + N(p), cx - 39, cy - 17);
        }
        // The player's row.
        const std::string n = N(p);
        SetClasses("row" + n, std::string("player pl p") + N(p + 1) + (stage >= 3 ? " lit" : "") + (in ? "" : " hide"));
        if (!in) {
            continue;
        }
        SetSrc("face" + n, std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[card].code + "_64x64.tpl");
        SetText("who" + n, kCardArt[card].name);
        SetClasses("who" + n, stage == 0 ? "name t-dim" : "name t-white");
        SetSrc("ride" + n, VehicleArt(front_end::VehicleOf(p)));
        SetClass("ride" + n, "hide", stage == 0);
        SetClass("veh" + n, "hide", stage != 0);
        SetClass("vl" + n, "hide", stage != 1);
        SetClass("vr" + n, "hide", stage != 1);
        SetClass("dl" + n, "hide", stage != 2);
        SetClass("dr" + n, "hide", stage != 2);
        SetClasses("db" + n, stage < 2 ? "dbox empty" : stage == 2 ? "dbox opt picking" : "dbox opt picked");
        SetText("dt" + n, stage < 2 ? "Drift" : front_end::DriftOf(p) == 0 ? "Modern" : "Classic");
        SetClasses("dt" + n, stage < 2 ? "t-dim" : "t-lit");
    }
    for (uint32_t i = 0; i < 25; ++i) {
        SetClasses("card" + N(i), first[i] >= 0 ? "card pl lit p" + N(static_cast<uint32_t>(first[i]) + 1) : std::string("card glass"));
    }
}

void DrawCourses(uint32_t joined, bool two) {
    SetText("title", "Courses");
    const uint32_t cup = front_end::Cup() % 8, row = front_end::CourseRow() % 4, picker = front_end::PickerPort();
    char text[96];
    std::snprintf(text, sizeof(text), "P%u picks.  Everyone else: A to vote.  Y: random.", picker + 1);
    SetText("band", text);
    for (uint32_t i = 0; i < 8; ++i) {
        SetClasses("cup" + N(i), i == cup ? "cup pl lit p" + N(picker + 1) : std::string("cup glass"));
    }
    std::array<int, 4> votes{};
    for (uint32_t r = 0; r < 4; ++r) {
        SetText("cn" + N(r), CourseName(front_end::CupCourse(cup, r)));
        SetClasses("course" + N(r), r == row ? "course pl lit p" + N(picker + 1) : std::string("course pl p13"));
        SetClasses("cn" + N(r), r == row ? "large t-lit" : "large t-dim");
    }
    for (uint32_t p = 0; p < 12; ++p) {
        const int32_t r = (joined >> p & 1u) != 0 ? front_end::VoteOf(p) : -1;
        const int k = r >= 0 && r < 4 ? votes[static_cast<uint32_t>(r)]++ : 6;
        SetClass("vote" + N(p), "hide", k >= 6);
        if (k < 6) {
            SetBox("vote" + N(p), 90 + r * Cascade() + 1110 - 50 - (k % 3) * 80 - 39, 314 + r * 104 + 25 + (k / 3) * 40 - 17);
        }
    }
    SetSrc("pcup", std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_") + kCupArt[cup].code + "_00.tpl");
    SetText("pname", std::string(kCupArt[cup].name) + " Cup");
    std::snprintf(text, sizeof(text), "Race %u of %u", front_end::SeriesRace(), front_end::SeriesRaces());
    SetText("prace", text);
    const std::array<uint32_t, 5> rules = front_end::Rules();
    const uint32_t mode = front_end::Mode() % 4;
    std::snprintf(text, sizeof(text), "%s  %s%s", mode >= 2 ? "50cc" : kRowOptions[1][rules[0] % 4], kRowOptions[0][mode],
                  two ? "  Two TVs" : "");
    SetText("pfacts", text);
}


// ---- The game's menu animations (its BRLAN files, frontend-study/x/MenuMulti/button/anim) ----------------------
// Keyframes as the game has them (frame, value, slope; NW4R's hermite curves), at 60 frames a second:
//  - select (common_w004_menu_free_to_select / w006_chara_free_to_select, 4 frames): the button grows from 0.9 to
//    1 in 3 frames, and its light (text_light_01 / chara_light_01, a bright copy of its text or picture) flashes:
//    stretched 1.849 wide and 0.603 tall, back to 1 over 29 frames while it fades from 255 to 0 in 25;
//  - ok (text_light_01_ok, 31 frames): the same grow and light when a button is chosen, and the text's own pulse
//    (text_light_02_select: 1.054 wide at frame 5, 1.012 at 11, 1 at 30; 0.852 tall at 1, back to 1 at 30);
//  - the focused button's loop (fuchi_check_loop, 200 frames): the light and the grow again at frame 100;
//  - the page in (fade_in, 11 frames).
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
constexpr Key kPulseW[] = {{0, 1, 0}, {5, 1.054f, 0}, {11, 1.012f, -0.002f}, {30, 1, 0}};
constexpr Key kPulseH[] = {{0, 1, -0.148f}, {1, 0.852f, -0.397f}, {1, 0.852f, 0.014f}, {21, 0.993f, 0.001f}, {30, 1, 0}};
constexpr float kPageInFrames = 11;
template <size_t N> float Curve(const Key (&keys)[N], float f) { return Curve(keys, N, f); }

enum AnimKind { kAnimSelect, kAnimOk, kAnimPageIn };
struct Anim {
    Rml::Element* target = nullptr;
    Rml::Element* light = nullptr;
    AnimKind kind = kAnimSelect;
    float start = 0;
    float slide = 0; // the page in: from this many dp to the side
};
std::vector<Anim> g_anims;
float NowFrames() { return static_cast<float>(SDL_GetTicks()) * 0.06f; }

void EndAnim(Anim& a) {
    if (a.light != nullptr && a.light->GetParentNode() != nullptr) {
        a.light->GetParentNode()->RemoveChild(a.light);
    }
    a.light = nullptr;
    if (a.target != nullptr) {
        a.target->RemoveProperty("transform");
        if (a.kind == kAnimPageIn) a.target->RemoveProperty("opacity");
    }
}
void Animate(const std::string& id, AnimKind kind, float slide = 0) {
    Rml::Element* target = g_doc != nullptr ? g_doc->GetElementById(id) : nullptr;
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
    Anim a{target, nullptr, kind, NowFrames(), slide};
    // (No light for the focus frame, a plate only, a player's row, whose parts have ids of their own, or a course row:
    // grown as one piece, a light as wide as the row drew its name a second time, well off the first.)
    const bool light = id != "fr" && id.rfind("row", 0) != 0 && id.rfind("course", 0) != 0;
    if (kind != kAnimPageIn && light && target->GetParentNode() != nullptr) {
        // The light: a copy of the button without its plate, over it, letting the mouse through.
        Rml::ElementPtr copy = target->Clone();
        copy->SetId("");
        copy->SetProperty("decorator", "none");
        copy->SetProperty("border-width", "0dp");
        copy->SetProperty("background-color", "#00000000");
        copy->SetProperty("font-family", "KartWhite");
        copy->SetProperty("pointer-events", "none");
        copy->SetProperty("opacity", "0");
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
        if (a.kind == kAnimPageIn) {
            const float t = std::min(f / kPageInFrames, 1.0f);
            std::snprintf(buf, sizeof(buf), "%.3f", t);
            a.target->SetProperty("opacity", buf);
            std::snprintf(buf, sizeof(buf), "translateX(%.1fdp)", a.slide * (1.0f - t) * (1.0f - t));
            a.target->SetProperty("transform", buf);
            done = f >= kPageInFrames;
        } else {
            sx = sy = Curve(kGrow, f);
            if (a.kind == kAnimOk) {
                sx *= Curve(kPulseW, f);
                sy *= Curve(kPulseH, f);
            }
            std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", sx, sy);
            a.target->SetProperty("transform", buf);
            if (a.light != nullptr) {
                std::snprintf(buf, sizeof(buf), "scale(%.4f, %.4f)", Curve(kLightW, f), Curve(kLightH, f));
                a.light->SetProperty("transform", buf);
                std::snprintf(buf, sizeof(buf), "%.3f", Curve(kLightAlpha, f) / 255.0f);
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

// What changed since the last frame, and the game's animation for it.
struct Seen {
    int screen = -1;
    std::string focusId;
    float focusAt = 0;
    uint32_t loops = 0;
    std::array<uint32_t, 12> card{}, stage{}, vehicle{}, drift{};
    std::array<int32_t, 12> vote{};
    uint32_t cup = 99, row = 99;
};
Seen g_seen;
void Watch(uint32_t joined) {
    const int screen = static_cast<int>(front_end::Screen());
    const float now = NowFrames();
    // B (a page or a step back): the Back plate lights, as the game's does on B (its select light).
    bool back = g_seen.screen >= 0 && screen < g_seen.screen;
    for (uint32_t p = 0; p < 12 && screen == 1 && screen == g_seen.screen; ++p) {
        back = back || ((joined >> p & 1u) != 0 && front_end::StageOf(p) < g_seen.stage[p]);
    }
    if (back) {
        Animate("back", kAnimOk);
    }
    if (screen != g_seen.screen) {
        // The page in (also when our page first shows): from the side it comes from (forward: the right; back: the left).
        static const char* const kScreens[3] = {"lobby", "chars", "courses"};
        Animate(kScreens[screen % 3], kAnimPageIn, g_seen.screen < 0 || screen > g_seen.screen ? 120.0f : -120.0f);
        g_seen.screen = screen;
        g_seen.focusId.clear();
        for (uint32_t p = 0; p < 12; ++p) {
            g_seen.card[p] = front_end::CardOf(p) % 25;
            g_seen.stage[p] = front_end::StageOf(p);
            g_seen.vehicle[p] = front_end::VehicleOf(p);
            g_seen.drift[p] = front_end::DriftOf(p);
            g_seen.vote[p] = front_end::VoteOf(p);
        }
        g_seen.cup = front_end::Cup() % 8;
        g_seen.row = front_end::CourseRow() % 4;
        return;
    }
    // The one focus (the lobby's row pick, the course): select when it moves, its loop's light every 200 frames.
    std::string focusId;
    if (screen == 0) {
        const uint32_t focus = front_end::Focus();
        const std::array<uint32_t, 5> rules = front_end::Rules();
        const uint32_t picked[7] = {front_end::Mode(), rules[0], rules[1], rules[2], rules[4], 0, front_end::Tvs() >= 2 ? 1u : 0u};
        focusId = focus == kRowStart ? "start" : focus == kRowRaces ? "races" : "o" + std::to_string(focus * 8 + picked[focus]);
    } else if (screen == 2) {
        focusId = "course" + std::to_string(front_end::CourseRow() % 4); // (the row: no light copy, see Animate)
    }
    if (focusId != g_seen.focusId) {
        if (!focusId.empty() && !g_seen.focusId.empty()) {
            Animate(focusId, kAnimSelect);
            if (screen == 0) Animate("fr", kAnimSelect);
        }
        g_seen.focusId = focusId;
        g_seen.focusAt = now;
        g_seen.loops = 0;
    } else if (!focusId.empty() && now - g_seen.focusAt >= 100.0f + 200.0f * static_cast<float>(g_seen.loops)) {
        ++g_seen.loops;
        Animate(focusId, kAnimSelect);
    }
    if (screen == 1) {
        for (uint32_t p = 0; p < 12; ++p) {
            if ((joined >> p & 1u) == 0) continue;
            const std::string n = std::to_string(p);
            const uint32_t card = front_end::CardOf(p) % 25, stage = front_end::StageOf(p);
            const uint32_t vehicle = front_end::VehicleOf(p), drift = front_end::DriftOf(p);
            if (card != g_seen.card[p] && stage == 0) Animate("card" + std::to_string(card), kAnimSelect); // the card light
            if (stage > g_seen.stage[p]) { // a pick: its OK
                Animate(stage == 1 ? "card" + std::to_string(card) : stage == 2 ? "ride" + n : stage == 3 ? "dt" + n : "row" + n, kAnimOk);
                if (stage == 1) Animate("face" + n, kAnimOk);
                if (stage == 3) Animate("row" + n, kAnimOk); // done: the player's plate lights
            } else if (stage == 1 && vehicle != g_seen.vehicle[p]) {
                Animate("ride" + n, kAnimSelect);
            } else if (stage == 2 && drift != g_seen.drift[p]) {
                Animate("dt" + n, kAnimSelect);
            }
            g_seen.card[p] = card;
            g_seen.stage[p] = stage;
            g_seen.vehicle[p] = vehicle;
            g_seen.drift[p] = drift;
        }
    } else if (screen == 2) {
        const uint32_t cup = front_end::Cup() % 8;
        if (cup != g_seen.cup) Animate("cup" + std::to_string(cup), kAnimSelect);
        g_seen.cup = cup;
        g_seen.row = front_end::CourseRow() % 4;
        for (uint32_t p = 0; p < 12; ++p) {
            const int32_t v = front_end::VoteOf(p);
            if (v != g_seen.vote[p] && v >= 0 && (joined >> p & 1u) != 0) Animate("vote" + std::to_string(p), kAnimOk);
            g_seen.vote[p] = v;
        }
    }
}

bool DrawRml(bool active) {
    if (!aurora::rmlui::is_initialized()) {
        return false;
    }
    if (!active) {
        if (g_doc != nullptr) {
            g_anims.clear();
            g_seen = {};
            g_doc->Close(); // (closed, aurora skips RmlUi's pass again)
            g_doc = nullptr;
            aurora::rmlui::set_ui_scale(0.0f);
        }
        return true;
    }
    Rml::Context* context = aurora::rmlui::get_context();
    if (g_doc == nullptr) {
        front_end_art::Register();
        front_end_movie::Register();
        if (const char* test = EnvSwitches::Get("MKW_TEST_FRONT_END_MOVIE")) {
            front_end_movie::SelfTest(test);
        }
        (void)front_end_font::Registered();
        g_doc = context->LoadDocumentFromMemory(PageRml());
        if (g_doc == nullptr) {
            return false;
        }
        g_doc->AddEventListener(Rml::EventId::Click, &g_clicks);
        g_doc->Show();
    }
    front_end_movie::Pump();
    FeedMouse(context);
    // dp = the mockup's pixels: the window's height over 1080.
    const float height = static_cast<float>(context->GetDimensions().y);
    if (height > 0.0f) {
        aurora::rmlui::set_ui_scale(height / 1080.0f);
    }
    const uint32_t joined = front_end::Joined();
    const uint32_t count = static_cast<uint32_t>(std::popcount(joined));
    const uint32_t screen = front_end::Screen();
    SetClass("page", "on-lobby", screen == 0);
    SetClass("page", "on-chars", screen == 1);
    SetClass("page", "on-courses", screen == 2);
    if (screen == 0) {
        DrawLobby(joined, count);
    } else if (screen == 1) {
        DrawChars(joined);
    } else {
        DrawCourses(joined, front_end::Tvs() >= 2);
    }
    Watch(joined);
    StepAnims();
    return true;
}
#endif

void DrawImGui() {
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 size(io.DisplaySize.x * 0.42f, io.DisplaySize.y * 0.5f);
    ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - size.x) / 2, (io.DisplaySize.y - size.y) / 2), ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.92f);
    if (ImGui::Begin("Front end (doc 102)", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
        ImGui::Text("Players in: %d (A on a controller joins, B leaves)", std::popcount(front_end::Joined()));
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

void Draw() noexcept {
    const bool active = front_end::Active();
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
