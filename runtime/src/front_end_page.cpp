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
uint32_t Row();
} // namespace front_end

namespace front_end_art {
void Register(); // front_end_art.cpp
}

namespace settings_overlay::front_end_page {
namespace {

#ifdef AURORA_ENABLE_RMLUI
// Phase 1, milestone 1: the lobby's rows as plates (doc 102 mockup 1's look: dark glass plates, the lit one gold).
// The game's own art and font come in milestone 2.
constexpr const char* kLobby = R"RML(
<rml>
<head>
<style>
body { width: 100%; height: 100%; font-family: "Segoe UI"; font-size: 2.78vh; color: #ffffff;
       background-color: #0a0c14e0; }
#title { position: absolute; left: 6%; top: 6%; font-size: 4.81vh; font-weight: bold; color: #00e6ff;
         font-effect: outline(0.28vh #000000); }
#rows { position: absolute; left: 30%; top: 22%; width: 40%; }
.row { display: block; height: 6.48vh; margin-bottom: 1.3vh; padding: 0 2.59vh; line-height: 6.48vh;
       decorator: vertical-gradient(#22222a #0c0c0e); border: 0.19vh #6e6e78; border-radius: 0.93vh;
       font-effect: outline(0.19vh #000000); color: #cdcdcd; }
.row.lit { decorator: vertical-gradient(#8c6e16 #2d240a); border-color: #ffc828; color: #ffffff; }
.label { display: inline-block; width: 50%; }
.value { display: inline-block; width: 50%; text-align: right; }
#start { text-align: center; font-size: 3.52vh; font-weight: bold; height: 7.96vh; line-height: 7.96vh; margin-top: 2.78vh; }
#art { position: absolute; left: 6%; top: 22%; width: 20%; }
#art img { display: block; height: 9vh; margin-bottom: 1vh; }
#hint { position: absolute; left: 6%; bottom: 5%; font-size: 2.04vh; color: #aaaaaa; }
</style>
</head>
<body>
<div id="title">VS Race</div>
<div id="art">
  <img src="game://Scene/UI/MenuMulti.szs/button/timg/tt_mario_64x64.tpl"/>
  <img src="game://Scene/UI/MenuMulti.szs/button/timg/tt_luigi_64x64.tpl"/>
  <img src="game://Scene/UI/MenuSingle.szs/control/timg/st_mdf_kart.tpl"/>
  <img src="game://Scene/UI/MenuMulti.szs/button/timg/tt_cup_icon_kinoko_00.tpl"/>
  <img src="game://Scene/UI/MenuMulti.szs/button/timg/st_battle_icon_balloon.tpl"/>
</div>
<div id="rows">
  <div class="row" id="r0"><span class="label">Players</span><span class="value" id="v0"></span></div>
  <div class="row" id="r1"><span class="label">TVs</span><span class="value" id="v1"></span></div>
  <div class="row" id="r2"><span class="label">Teams</span><span class="value" id="v2"></span></div>
  <div class="row" id="r3"><span class="label">Course</span><span class="value" id="v3"></span></div>
  <div class="row" id="start">Start</div>
</div>
<div id="hint">Player 1: up / down a row, left / right to change, A to start</div>
</body>
</rml>
)RML";

Rml::ElementDocument* g_doc = nullptr;
bool g_fontTried = false;

void LoadFont() {
    if (g_fontTried) {
        return;
    }
    g_fontTried = true;
    // Milestone 1 only: Windows' own Segoe UI, read where it is (nothing shipped). The game's font comes next.
    std::string windir = "C:\\Windows";
    if (const char* w = std::getenv("WINDIR")) {
        windir = w;
    }
    Rml::LoadFontFace(windir + "\\Fonts\\segoeui.ttf");
    Rml::LoadFontFace(windir + "\\Fonts\\segoeuib.ttf");
}

void SetText(const char* id, const std::string& text) {
    if (Rml::Element* e = g_doc->GetElementById(id); e != nullptr && e->GetInnerRML() != text) {
        e->SetInnerRML(text);
    }
}

bool DrawRml(bool active) {
    if (!aurora::rmlui::is_initialized()) {
        return false;
    }
    if (!active) {
        if (g_doc != nullptr) {
            g_doc->Close(); // (closed, aurora skips RmlUi's pass again)
            g_doc = nullptr;
        }
        return true;
    }
    if (g_doc == nullptr) {
        LoadFont();
        front_end_art::Register();
        g_doc = aurora::rmlui::get_context()->LoadDocumentFromMemory(kLobby);
        if (g_doc == nullptr) {
            return false;
        }
        g_doc->Show();
    }
    char course[16];
    std::snprintf(course, sizeof(course), "0x%02X", front_end::Course());
    SetText("v0", std::to_string(front_end::Players()));
    SetText("v1", front_end::Tvs() >= 2 ? "Two" : "One");
    SetText("v2", front_end::Teams() ? "Red vs Blue" : "Off");
    SetText("v3", course);
    const char* rows[] = {"r0", "r1", "r2", "r3", "start"};
    for (uint32_t i = 0; i < 5; ++i) {
        if (Rml::Element* e = g_doc->GetElementById(rows[i])) {
            e->SetClass("lit", i == front_end::Row());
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
        int players = static_cast<int>(front_end::Players());
        if (ImGui::SliderInt("Players", &players, 2, 12)) {
            front_end::Players() = static_cast<uint32_t>(players);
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
