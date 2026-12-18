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

#include <dolphin/pad.h>
#include <SDL3/SDL_gamepad.h>

#include "hle/input/pad_hle.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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
#title { left: 95dp; top: 44dp; font-family: "KartPlain"; font-size: 64dp; color: #7a7a7a; }
#hint { right: 100dp; top: 930dp; font-size: 40dp; white-space: pre; }
.plate { decorator: vertical-gradient(#222228d7 #0c0c0ed7); border: 2dp #50505a; }
.pad { width: 178dp; height: 150dp; }
.pad img.pad-art { left: 45dp; top: 20dp; width: 88dp; height: 88dp; display: none; }
.pad .badge { left: 7dp; top: 7dp; width: 32dp; height: 32dp; border-radius: 16dp; border: 3dp #ffffff; font-size: 30dp;
              line-height: 27dp; text-align: center; display: none; }
.pad .badge.two { font-size: 25dp; letter-spacing: -2dp; }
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
.mode .name { left: 200dp; top: 0dp; line-height: 170dp; }
.mode img { width: 110dp; height: 110dp; left: 55dp; top: 30dp; }
.mode img.duo { width: 64dp; height: 64dp; top: 53dp; }
.rule { left: 860dp; width: 980dp; height: 54dp; }
.rule .label { left: 24dp; top: 0dp; line-height: 54dp; color: #c8c8c8; }
.rule .value { left: 680dp; width: 160dp; top: 0dp; line-height: 54dp; text-align: center; }
.rule .arrow { top: 5dp; width: 14dp; height: 44dp; image-color: #ffdc28;
               decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl); }
.rule .arrow.right { decorator: image(game://Scene/UI/MenuMulti.szs/control/timg/tt_yajirushi_type1.tpl flip-horizontal); }
.focus { border: 4dp #ffc828; }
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

std::string Hex(const uint8_t* c, double k, const char* alpha) {
    char out[16];
    std::snprintf(out, sizeof(out), "#%02x%02x%02x%s", static_cast<int>(c[0] * k), static_cast<int>(c[1] * k), static_cast<int>(c[2] * k), alpha);
    return out;
}

std::string LobbyRml() {
    std::string css = kStyle, body;
    char buf[640];
    for (int p = 0; p < 12; ++p) {
        const uint8_t* c = kColours[p];
        const bool dark = p == 0 || p == 9 || p == 10;
        std::snprintf(buf, sizeof(buf),
                      ".pad.in.p%d { border-color: %s; decorator: vertical-gradient(%s %s); }\n"
                      ".pad.p%d .badge { background-color: %s; color: %s; }\n",
                      p + 1, Hex(c, 1, "").c_str(), Hex(c, 0.55, "d7").c_str(), Hex(c, 0.18, "d7").c_str(), p + 1,
                      Hex(c, 1, "").c_str(), dark ? "#141414" : "#ffffff");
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
                      "<div class=\"arrow\" style=\"left: 633dp;\"></div><div class=\"value\" id=\"v%d\"></div>"
                      "<div class=\"arrow right\" style=\"left: 873dp;\"></div></div>\n",
                      4 + i, 540 + i * 62, kRuleNames[i], i);
        body += buf;
    }
    return "<rml><head><style>" + css +
           "</style></head><body><div id=\"page\">"
           "<div id=\"title\">Lobby</div>" +
           body +
           "<div id=\"info\"></div>"
           "<div class=\"plate\" id=\"f9\" style=\"left: 70dp; top: 692dp; width: 748dp; height: 68dp;\">"
           "<div class=\"label\" style=\"left: 24dp; line-height: 68dp;\">Screen Settings</div>"
           "<div class=\"label\" style=\"right: 24dp; line-height: 68dp; color: #ffdc3c;\">X</div></div>"
           "<div id=\"f10\" style=\"left: 232dp; top: 780dp; width: 400dp; height: 141dp; "
           "decorator: image(game://Scene/UI/MenuMulti.szs/button/timg/tt_ok_button.tpl);\">"
           "<div style=\"left: 0dp; width: 400dp; line-height: 141dp; text-align: center; font-size: 64dp;\">Start</div></div>"
           "<div id=\"hint\">A: join.  Pick a mode, check the rules, then Start.</div>"
           "</div></body></rml>";
}

Rml::ElementDocument* g_doc = nullptr;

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
        g_doc->Show();
    }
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
