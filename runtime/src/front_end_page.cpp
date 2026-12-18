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
#include <SDL3/SDL_video.h>

#include "hle/input/pad_hle.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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
enum : int {
    kClickMode, kClickRuleLeft, kClickRuleRight, kClickScreens, kClickStart, kClickCard, kClickBox,
    kClickVehicleLeft, kClickVehicleRight, kClickVehicle, kClickBack, kClickCup, kClickCourse
};
void Clicked(int kind, uint32_t index);
} // namespace front_end

namespace front_end_art {
void Register(); // front_end_art.cpp
}
namespace front_end_font {
bool Registered(); // front_end_font.cpp: the game's font is RmlUi's (keeps that file linked)
}

namespace settings_overlay::front_end_page {
namespace {

#ifdef AURORA_ENABLE_RMLUI
// The lobby, doc 102 mockup 1. Sizes are the mockup's pixels at 1920x1080, in dp: while the page is up aurora's UI
// scale is the window's height / 1080, so the page is the mockup at any window size (centred, 16:9). The game's own
// art from the disc (game://, front_end_art.cpp) and its own font (front_end_font.cpp); one text size (cap 28 px).
constexpr const char* kStyle = R"RCSS(
@spritesheet glass {
  src: game://Scene/UI/MenuMulti.szs/button/timg/tt_glass_waku_180.tpl;
  glass-outer: 0px 0px 160px 88px;
  glass-inner: 24px 24px 112px 40px;
}
body { width: 100%; height: 100%; font-family: "Kart"; font-size: 53dp; color: #ffffff; background-color: #00000000; }
#page { position: absolute; left: 50%; top: 50%; width: 1920dp; height: 1080dp; margin-left: -960dp; margin-top: -540dp; }
div, img { position: absolute; box-sizing: border-box; }
#title { left: 95dp; top: 44dp; font-size: 64dp; }
#hint { right: 100dp; top: 930dp; font-size: 40dp; white-space: pre; }
.plate { decorator: vertical-gradient(#222228d7 #0c0c0ed7); border: 2dp #50505a; }
.pad { width: 178dp; height: 150dp; }
.pad img.pad-art { left: 45dp; top: 20dp; width: 88dp; height: 88dp; display: none; }
.pad .badge { left: 7dp; top: 7dp; width: 32dp; height: 32dp; border-radius: 16dp; border: 3dp #ffffff; font-size: 30dp;
              line-height: 27dp; text-align: center; display: none; }
.pad .badge.two { width: 44dp; font-size: 28dp; }
.pad .tv { right: 10dp; bottom: 6dp; font-size: 36dp; display: none; }
.pad .press { left: 0dp; width: 178dp; top: 52dp; text-align: center; color: #8c8c8c; }
.pad.in img.pad-art, .pad.in .badge, .pad.in .tv { display: block; }
.pad.in .press { display: none; }
.pad.in { border-width: 3dp; }
#info { left: 70dp; top: 632dp; white-space: pre; }
#info.refused { color: #ff5a46; }
#f10.off { opacity: 0.45; }
.mode { width: 480dp; height: 170dp; decorator: ninepatch(glass-outer, glass-inner); }
.mode.picked { image-color: #ffd24a; }
.mode .name { left: 178dp; top: 0dp; line-height: 170dp; }
.mode img { width: 110dp; height: 110dp; left: 45dp; top: 30dp; }
.mode img.duo { width: 64dp; height: 64dp; top: 53dp; }
.rule { left: 860dp; width: 980dp; height: 54dp; }
.rule .label { left: 24dp; top: 0dp; line-height: 54dp; color: #c8c8c8; }
.rule .value { left: 640dp; width: 240dp; top: 0dp; line-height: 54dp; text-align: center; }
.rule .hit { top: 0dp; width: 40dp; height: 54dp; }
.rule .arrow { left: 13dp; top: 5dp; width: 14dp; height: 44dp; image-color: #ffdc28;
               decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl); }
.rule .arrow.right { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
.focus { border: 4dp #ffc828; }
#lobby, #chars { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; }
#lobby, #chars, #courses { left: 0dp; top: 0dp; width: 1920dp; height: 1080dp; display: none; }
#page.on-lobby #lobby, #page.on-chars #chars, #page.on-courses #courses { display: block; }
.cup { top: 150dp; width: 196dp; height: 150dp; color: #bebebe; }
.cup img { left: 55dp; top: 19dp; width: 86dp; height: 86dp; }
.cup .name { left: 0dp; width: 196dp; top: 96dp; line-height: 54dp; text-align: center; }
.cup.lit { color: #ffffff; border: 3dp #ffc828; decorator: vertical-gradient(#8c6e16d7 #2d240ad7); }
.cup.lit img { left: 48dp; top: 12dp; width: 100dp; height: 100dp; }
.course { left: 90dp; width: 820dp; height: 92dp; color: #c8c8c8; }
.course .name { left: 30dp; top: 0dp; line-height: 92dp; }
.course.lit { color: #ffffff; }
.vote { top: 31dp; width: 30dp; height: 30dp; border-radius: 15dp; border: 3dp #ffffff; font-size: 26dp; line-height: 25dp;
        text-align: center; display: none; }
.vote.two { width: 40dp; font-size: 24dp; }
#preview { left: 940dp; top: 320dp; width: 900dp; height: 432dp; decorator: ninepatch(glass-outer, glass-inner); }
#preview .inner { left: 10dp; top: 10dp; width: 880dp; height: 412dp; }
#preview img { left: 350dp; top: 76dp; width: 180dp; height: 180dp; }
#preview .strip { left: 10dp; top: 358dp; width: 880dp; height: 64dp; background-color: #00000096; }
#preview .strip .name { left: 24dp; top: 0dp; line-height: 64dp; }
#preview .strip .race { right: 24dp; top: 0dp; line-height: 64dp; color: #ffdc3c; }
.fact { top: 776dp; width: 276dp; height: 56dp; line-height: 56dp; text-align: center; }
.card { width: 356dp; height: 72dp; color: #cdcdcd; }
.card img { left: 10dp; top: 4dp; width: 64dp; height: 64dp; }
.card .name { left: 80dp; top: 0dp; line-height: 72dp; font-size: 47dp; } /* the grid's one size: fits Koopa Troopa */
.card.lit { color: #ffffff; border-width: 3dp; }
.course.lit.p1, .course.lit.p2, .course.lit.p3, .course.lit.p4, .course.lit.p5, .course.lit.p6, .course.lit.p7, .course.lit.p8,
.course.lit.p9, .course.lit.p10, .course.lit.p11, .course.lit.p12 { border-width: 3dp; }
.cur { width: 28dp; height: 28dp; border-radius: 14dp; border: 3dp #ffffff; font-size: 26dp; line-height: 24dp;
       text-align: center; display: none; }
.cur.two { width: 38dp; font-size: 24dp; }
.box { width: 300dp; height: 150dp; border-width: 3dp; display: none; }
.box.in { display: block; }
.box .badge { left: 7dp; top: 9dp; width: 32dp; height: 32dp; border-radius: 16dp; border: 3dp #ffffff; font-size: 30dp;
              line-height: 27dp; text-align: center; }
.box .badge.two { width: 48dp; font-size: 28dp; }
.box.two .who { left: 62dp; }
.box .who { left: 46dp; top: 0dp; line-height: 54dp; }
.box.choosing .who { color: #aaaaaa; }
.box img.face { left: 12dp; top: 62dp; width: 80dp; height: 80dp; }
.box img.ride { left: 127dp; top: 70dp; width: 118dp; height: 61dp; }
.box .hit { top: 68dp; width: 40dp; height: 64dp; }
.box .arrow { left: 13dp; top: 10dp; width: 14dp; height: 44dp;
              decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl); }
.box .arrow.right { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
.box .done { left: 225dp; top: 117dp; width: 70dp; height: 25dp;
             decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_ok_button.tpl); }
.box.choosing img.ride, .box.choosing .hit, .box .done, .box.done-stage .hit { display: none; }
.box.done-stage .done { display: block; }
.mode.focus { border-radius: 18dp; }
)RCSS";

constexpr uint8_t kColours[12][3] = {{235, 215, 30}, {40, 120, 255}, {235, 40, 40},  {40, 200, 70},   {150, 80, 230}, {255, 140, 20},
                                     {20, 190, 180}, {255, 90, 190}, {150, 95, 50},  {160, 230, 30}, {235, 235, 235}, {70, 70, 70}};
constexpr const char* kModeNames[4] = {"VS Race", "Team VS", "Balloon Battle", "Coin Runners"};
constexpr const char* kRuleNames[5] = {"Class", "CPU", "Items", "Races", "Courses"};
const char* const kRuleValues[5][6] = {{"50cc", "100cc", "150cc", "Mirror"},
                                       {"Easy", "Normal", "Hard"},
                                       {"Balanced", "Frantic", "Strategic", "None"},
                                       {"1", "2", "4", "8", "16", "32"},
                                       {"Choose", "In order", "Random"}};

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
    std::snprintf(out, sizeof(out), "#%02x%02x%02x%s", static_cast<int>(c[0] * k), static_cast<int>(c[1] * k), static_cast<int>(c[2] * k), alpha);
    return out;
}

std::string LobbyRml() {
    std::string css = kStyle, body;
    char buf[1024];
    for (int p = 0; p < 12; ++p) {
        const uint8_t* c = kColours[p];
        const bool dark = p == 0 || p == 9 || p == 10;
        const std::string full = Hex(c, 1, ""), top = Hex(c, 0.55, "d7"), bottom = Hex(c, 0.18, "d7");
        const char* ink = dark ? "#141414" : "#ffffff";
        std::snprintf(buf, sizeof(buf),
                      ".pad.in.p%d, .card.lit.p%d, .box.done-stage.p%d, .course.lit.p%d { border-color: %s; decorator: vertical-gradient(%s %s); }\n"
                      ".box.p%d { border-color: %s; }\n"
                      ".pad.p%d .badge, .box.p%d .badge, .cur.p%d, .vote.p%d { background-color: %s; color: %s; }\n"
                      ".box.p%d .arrow { image-color: %s; }\n",
                      p + 1, p + 1, p + 1, p + 1, full.c_str(), top.c_str(), bottom.c_str(), p + 1, full.c_str(), p + 1, p + 1, p + 1,
                      p + 1, full.c_str(), ink, p + 1, full.c_str());
        css += buf;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"pad plate p%d\" id=\"pad%d\" style=\"left: %ddp; top: %ddp;\">"
                      "<img class=\"pad-art\" id=\"art%d\" src=\"game://Scene/UI/MenuMulti.szs/pad_recognize/timg/tt_gccon_body.tpl\"/>"
                      "<div class=\"badge%s\">%d</div><div class=\"tv\" id=\"tv%d\"></div><div class=\"press\">Press A</div></div>\n",
                      p + 1, p, 70 + (p % 4) * 190, 150 + (p / 4) * 162, p, p >= 9 ? " two" : "", p + 1, p);
        body += buf;
    }
    constexpr const char* kIcons[4] = {nullptr, "button/timg/fm_team_color_flag_red_00", "button/timg/st_battle_icon_balloon",
                                       "button/timg/st_battle_icon_coin"};
    for (int i = 0; i < 4; ++i) {
        std::string icon;
        if (kIcons[i] == nullptr) {
            icon = "<img class=\"duo\" style=\"left: 48dp;\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_mario_64x64.tpl\"/>"
                   "<img class=\"duo\" style=\"left: 108dp;\" src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_luigi_64x64.tpl\"/>";
        } else {
            icon = std::string("<img src=\"game://Scene/UI/MenuMulti.szs/") + kIcons[i] + ".tpl\"/>";
        }
        std::snprintf(buf, sizeof(buf), "<div class=\"mode\" id=\"f%d\" style=\"left: %ddp; top: %ddp;\">%s<div class=\"name\">%s</div></div>\n",
                      i, 860 + (i % 2) * 500, 150 + (i / 2) * 190, icon.c_str(), kModeNames[i]);
        body += buf;
    }
    for (int i = 0; i < 5; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"rule plate\" id=\"f%d\" style=\"top: %ddp;\"><div class=\"label\">%s</div>"
                      "<div class=\"hit\" id=\"rl%d\" style=\"left: 596dp;\"><div class=\"arrow\"></div></div>"
                      "<div class=\"value\" id=\"v%d\"></div>"
                      "<div class=\"hit\" id=\"rr%d\" style=\"left: 884dp;\"><div class=\"arrow right\"></div></div></div>\n",
                      4 + i, 540 + i * 62, kRuleNames[i], 4 + i, i, 4 + i);
        body += buf;
    }
    // Characters & Vehicles (mockup 2): the 25 cards (5 x 5, by weight down the columns), the cursors' badges, and
    // a box per player (6 x 2).
    std::string chars;
    for (int i = 0; i < 25; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"card plate\" id=\"card%d\" style=\"left: %ddp; top: %ddp;\">"
                      "<img src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_%s_64x64.tpl\"/><div class=\"name\">%s</div></div>\n",
                      i, 50 + (i / 5) * 366, 150 + (i % 5) * 82, kCardArt[i].code, kCardArt[i].name);
        chars += buf;
    }
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf), "<div class=\"cur p%d%s\" id=\"cur%d\">%d</div>\n", p + 1, p >= 9 ? " two" : "", p, p + 1);
        chars += buf;
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"box plate p%d%s\" id=\"box%d\" style=\"left: %ddp; top: %ddp;\">"
                      "<div class=\"badge%s\">%d</div><div class=\"who\" id=\"who%d\"></div>"
                      "<img class=\"face\" id=\"face%d\" src=\"\"/><img class=\"ride\" id=\"ride%d\" src=\"\"/>"
                      "<div class=\"hit\" id=\"vl%d\" style=\"left: 94dp;\"><div class=\"arrow\"></div></div>"
                      "<div class=\"hit\" id=\"vr%d\" style=\"left: 242dp;\"><div class=\"arrow right\"></div></div>"
                      "<div class=\"done\"></div></div>\n",
                      p + 1, p >= 9 ? " two" : "", p, 35 + (p % 6) * 310, 578 + (p / 6) * 160, p >= 9 ? " two" : "", p + 1, p, p, p, p, p);
        chars += buf;
    }
    // Courses (mockup 3): the 8 cups, the cup's 4 courses with the votes, the preview, the race's facts.
    std::string courses;
    for (int i = 0; i < 8; ++i) {
        std::snprintf(buf, sizeof(buf),
                      "<div class=\"cup plate\" id=\"cup%d\" style=\"left: %ddp;\">"
                      "<img src=\"game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_%s_00.tpl\"/><div class=\"name\">%s</div></div>\n",
                      i, 127 + i * 210, kCupArt[i].code, kCupArt[i].name);
        courses += buf;
    }
    for (int r = 0; r < 4; ++r) {
        std::snprintf(buf, sizeof(buf), "<div class=\"course plate\" id=\"course%d\" style=\"top: %ddp;\"><div class=\"name\" id=\"cn%d\"></div></div>\n",
                      r, 330 + r * 106, r);
        courses += buf;
    }
    for (int p = 0; p < 12; ++p) {
        std::snprintf(buf, sizeof(buf), "<div class=\"vote p%d%s\" id=\"vote%d\">%d</div>\n", p + 1, p >= 9 ? " two" : "", p, p + 1);
        courses += buf;
    }
    courses += "<div id=\"preview\"><div class=\"inner plate\"></div><img id=\"pcup\" src=\"\"/>"
               "<div class=\"strip\"><div class=\"name\" id=\"pname\"></div><div class=\"race\" id=\"prace\"></div></div></div>";
    for (int i = 0; i < 6; ++i) {
        std::snprintf(buf, sizeof(buf), "<div class=\"fact plate\" id=\"fact%d\" style=\"left: %ddp;\"></div>", i, 90 + i * 290);
        courses += buf;
    }
    return "<rml><head><style>" + css +
           "</style></head><body><div id=\"page\" class=\"on-lobby\">"
           "<div id=\"title\">Lobby</div><div id=\"chars\">" + chars + "</div><div id=\"courses\">" + courses +
           "</div><div id=\"lobby\">" +
           body +
           "<div id=\"info\"></div>"
           "<div class=\"plate\" id=\"f9\" style=\"left: 70dp; top: 692dp; width: 748dp; height: 68dp;\">"
           "<div class=\"label\" style=\"left: 24dp; line-height: 68dp;\">Screen Settings</div>"
           "<div class=\"label\" style=\"right: 24dp; line-height: 68dp; color: #ffdc3c;\">X</div></div>"
           "<div id=\"f10\" style=\"left: 232dp; top: 780dp; width: 400dp; height: 141dp; "
           "decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_ok_button.tpl);\">"
           "<div style=\"left: 0dp; width: 400dp; line-height: 141dp; text-align: center; font-size: 64dp;\">Start</div></div>"
           "</div><div id=\"hint\"></div>"
           "</div></body></rml>";
}

Rml::ElementDocument* g_doc = nullptr;

// The mouse's clicks: the clicked element (or the nearest one above it with an id we know) to front_end::Clicked.
bool IdNumber(const Rml::String& id, const char* prefix, uint32_t& out) {
    const size_t n = std::strlen(prefix);
    if (id.size() <= n || id.compare(0, n, prefix) != 0) {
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
            if (IdNumber(id, "rl", n)) return front_end::Clicked(front_end::kClickRuleLeft, n);
            if (IdNumber(id, "rr", n)) return front_end::Clicked(front_end::kClickRuleRight, n);
            if (IdNumber(id, "vl", n)) return front_end::Clicked(front_end::kClickVehicleLeft, n);
            if (IdNumber(id, "vr", n)) return front_end::Clicked(front_end::kClickVehicleRight, n);
            if (IdNumber(id, "ride", n) || IdNumber(id, "face", n)) return front_end::Clicked(front_end::kClickVehicle, n);
            if (IdNumber(id, "box", n)) return front_end::Clicked(front_end::kClickBox, n);
            if (IdNumber(id, "card", n)) return front_end::Clicked(front_end::kClickCard, n);
            if (IdNumber(id, "cup", n)) return front_end::Clicked(front_end::kClickCup, n);
            if (IdNumber(id, "course", n)) return front_end::Clicked(front_end::kClickCourse, n);
            if (IdNumber(id, "f", n)) {
                if (n <= 3) return front_end::Clicked(front_end::kClickMode, n);
                if (n == 9) return front_end::Clicked(front_end::kClickScreens, n);
                if (n == 10) return front_end::Clicked(front_end::kClickStart, n);
                return;
            }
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

void SetText(const char* id, const std::string& text) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetInnerRML() != text) {
        e->SetInnerRML(text);
    }
}
void SetClass(const std::string& id, const char* cls, bool on) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->IsClassSet(cls) != on) {
        e->SetClass(cls, on);
    }
}
void SetSrc(const std::string& id, const std::string& src) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetAttribute<Rml::String>("src", "") != src) {
        e->SetAttribute("src", src);
    }
}

// The pad picture for a port: the GameCube pad for GameCube pads, the keyboard and the bridge pads with none;
// the Classic Controller for any other gamepad.
const char* PadArt(uint32_t port) {
    const s32 index = PADGetIndexForPort(port);
    SDL_Gamepad* gamepad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
    return gamepad == nullptr || PAD_HLE_IsGameCubePad(gamepad) ? "tt_gccon_body" : "tt_clacon_body";
}

bool DrawRml(bool active) {
    if (!aurora::rmlui::is_initialized()) {
        return false;
    }
    if (!active) {
        if (g_doc != nullptr) {
            g_doc->Close(); // (closed, aurora skips RmlUi's pass again)
            g_doc = nullptr;
            aurora::rmlui::set_ui_scale(0.0f);
        }
        return true;
    }
    Rml::Context* context = aurora::rmlui::get_context();
    if (g_doc == nullptr) {
        front_end_art::Register();
        (void)front_end_font::Registered();
        g_doc = context->LoadDocumentFromMemory(LobbyRml());
        if (g_doc == nullptr) {
            return false;
        }
        g_doc->AddEventListener(Rml::EventId::Click, &g_clicks);
        g_doc->Show();
    }
    FeedMouse(context);
    // dp = the mockup's pixels: the window's height over 1080.
    const float height = static_cast<float>(context->GetDimensions().y);
    if (height > 0.0f) {
        aurora::rmlui::set_ui_scale(height / 1080.0f);
    }
    const uint32_t joined = front_end::Joined();
    const uint32_t count = static_cast<uint32_t>(std::popcount(joined));
    const bool two = front_end::Tvs() >= 2;
    for (uint32_t p = 0; p < 12; ++p) {
        const std::string n = std::to_string(p);
        const bool in = (joined >> p & 1u) != 0;
        SetClass("pad" + n, "in", in);
        if (in) {
            SetSrc("art" + n, std::string("game://Scene/UI/MenuMulti.szs/pad_recognize/timg/") + PadArt(p) + ".tpl");
            SetText(("tv" + n).c_str(), two ? "TV " + std::to_string(front_end::Tv(p) + 1) : "");
        }
    }
    char info[96];
    if (front_end::Refused()) {
        std::snprintf(info, sizeof(info), "2 players or more to start.");
    } else if (two) {
        std::snprintf(info, sizeof(info), "%u player%s.  Two TVs: %u + %u.", count, count == 1 ? "" : "s", (count + 1) / 2, count / 2);
    } else {
        std::snprintf(info, sizeof(info), "%u player%s.  One TV.", count, count == 1 ? "" : "s");
    }
    SetText("info", info);
    SetClass("info", "refused", front_end::Refused());
    const std::array<uint32_t, 5> rules = front_end::Rules();
    for (uint32_t i = 0; i < 5; ++i) {
        SetText(("v" + std::to_string(i)).c_str(), kRuleValues[i][rules[i]]);
    }
    for (uint32_t f = 0; f <= 10; ++f) {
        SetClass("f" + std::to_string(f), "focus", f == front_end::Focus());
        if (f <= 3) {
            SetClass("f" + std::to_string(f), "picked", f == front_end::Mode());
        }
    }
    SetClass("f10", "off", count < 2);

    const uint32_t screen = front_end::Screen();
    const bool chars = screen == 1;
    SetClass("page", "on-lobby", screen == 0);
    SetClass("page", "on-chars", screen == 1);
    SetClass("page", "on-courses", screen == 2);
    SetText("title", screen == 1 ? "Characters &amp; Vehicles" : screen == 2 ? "Courses" : "Lobby");
    SetText("hint", screen == 1   ? "Pick a character, then a vehicle.  Everyone at once."
                    : screen == 2 ? "Player 1 picks.  Everyone else: A to vote.  Random: Y."
                                  : "A: join.  Pick a mode, check the rules, then Start.");
    if (screen == 2) {
        const uint32_t cup = front_end::Cup(), row = front_end::CourseRow(), picker = front_end::PickerPort();
        for (uint32_t i = 0; i < 8; ++i) {
            SetClass("cup" + std::to_string(i), "lit", i == cup);
        }
        std::array<int, 4> votes{};
        for (uint32_t r = 0; r < 4; ++r) {
            SetText(("cn" + std::to_string(r)).c_str(), CourseName(front_end::CupCourse(cup, r)));
            const std::string cls = r == row ? "course plate lit p" + std::to_string(picker + 1) : "course plate";
            if (Rml::Element* e = g_doc->GetElementById("course" + std::to_string(r)); e != nullptr && e->GetClassNames() != cls) {
                e->SetClassNames(cls);
            }
        }
        for (uint32_t p = 0; p < 12; ++p) {
            Rml::Element* v = g_doc->GetElementById("vote" + std::to_string(p));
            const int32_t r = (joined >> p & 1u) != 0 ? front_end::VoteOf(p) : -1;
            if (v == nullptr) continue;
            v->SetProperty("display", r >= 0 ? "block" : "none");
            if (r >= 0) {
                const int k = votes[static_cast<uint32_t>(r)]++;
                v->SetProperty("left", std::to_string(90 + 820 - 50 - k * 38) + "dp");
                v->SetProperty("top", std::to_string(330 + r * 106 + 31) + "dp");
            }
        }
        SetSrc("pcup", std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_") + kCupArt[cup].code + "_00.tpl");
        SetText("pname", CourseName(front_end::CupCourse(cup, row)));
        char race[32];
        std::snprintf(race, sizeof(race), "Race %u of %u", front_end::SeriesRace(), front_end::SeriesRaces());
        SetText("prace", race);
        static constexpr const char* kModeShort[4] = {"VS", "Team VS", "Balloon", "Coin Runners"};
        char facts[6][32];
        std::snprintf(facts[0], 32, "%s", kRuleValues[0][rules[0]]);
        std::snprintf(facts[1], 32, "%s", kModeShort[front_end::Mode() % 4]);
        std::snprintf(facts[2], 32, "Items: %s", kRuleValues[2][rules[2]]);
        std::snprintf(facts[3], 32, "CPU: %s", kRuleValues[1][rules[1]]);
        std::snprintf(facts[4], 32, "%u race%s", front_end::SeriesRaces(), front_end::SeriesRaces() == 1 ? "" : "s");
        std::snprintf(facts[5], 32, "%s", two ? "Two TVs" : "One TV");
        for (int i = 0; i < 6; ++i) {
            SetText(("fact" + std::to_string(i)).c_str(), facts[i]);
        }
    }
    if (chars) {
        // Cards: lit in the first player's colour whose cursor is on it; each cursor's badge at its card's right end.
        std::array<int, 25> first{};
        std::array<int, 25> onCard{};
        first.fill(-1);
        for (uint32_t p = 0; p < 12; ++p) {
            const std::string n = std::to_string(p);
            const bool in = (joined >> p & 1u) != 0;
            Rml::Element* cur = g_doc->GetElementById("cur" + n);
            const uint32_t card = front_end::CardOf(p);
            const bool shown = in && front_end::StageOf(p) == 0;
            if (cur != nullptr) {
                cur->SetProperty("display", shown ? "block" : "none");
                if (shown) {
                    const int k = onCard[card]++;
                    const int x = 50 + static_cast<int>(card / 5) * 366 + 356 - 36 - (k % 4) * 32;
                    const int y = 150 + static_cast<int>(card % 5) * 82 + 4 + (k / 4) * 32;
                    cur->SetProperty("left", std::to_string(x) + "dp");
                    cur->SetProperty("top", std::to_string(y) + "dp");
                }
            }
            if (in && first[card] < 0) {
                first[card] = static_cast<int>(p);
            }
            // The player's box.
            const uint32_t stage = front_end::StageOf(p);
            std::string boxClass = "box plate p" + std::to_string(p + 1) + (p >= 9 ? " two" : "");
            if (in) boxClass += " in";
            if (stage == 0) boxClass += " choosing";
            if (stage == 2) boxClass += " done-stage";
            if (Rml::Element* box = g_doc->GetElementById("box" + n); box != nullptr && box->GetClassNames() != boxClass) {
                box->SetClassNames(boxClass);
            }
            if (in) {
                SetText(("who" + n).c_str(), stage == 0 ? "Choosing" : kCardArt[card].name);
                SetSrc("face" + n, std::string("game://Scene/UI/MenuMulti.szs/button/timg/tt_") + kCardArt[card].code + "_64x64.tpl");
                SetSrc("ride" + n, VehicleArt(front_end::VehicleOf(p)));
            }
        }
        for (uint32_t i = 0; i < 25; ++i) {
            std::string cls = "card plate";
            if (first[i] >= 0) cls += " lit p" + std::to_string(first[i] + 1);
            if (Rml::Element* card = g_doc->GetElementById("card" + std::to_string(i)); card != nullptr && card->GetClassNames() != cls) {
                card->SetClassNames(cls);
            }
        }
    }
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
