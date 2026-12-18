// Our own front end, phase 0 (docs/8-player/102-own-front-end-study.md): the page, a rough ImGui window. The state
// and the hand-off are in hle/eight_view/menu_front_end.part.h; this only draws while that says our page is up
// (MKW_FRONT_END=1 and the multiplayer menu section showing). Phase 1 replaces it with the designed page.
#include <imgui.h>

#include <cstdint>

namespace front_end {
bool Active();
void Start();
uint32_t& Players();
uint32_t& Tvs();
bool& Teams();
uint32_t& Course();
} // namespace front_end

namespace settings_overlay::front_end_page {

void Draw() noexcept {
    if (!front_end::Active()) {
        return;
    }
    const ImGuiIO& io = ImGui::GetIO();
    const ImVec2 size(io.DisplaySize.x * 0.42f, io.DisplaySize.y * 0.5f);
    ImGui::SetNextWindowPos(ImVec2((io.DisplaySize.x - size.x) / 2, (io.DisplaySize.y - size.y) / 2), ImGuiCond_Always);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.92f);
    if (ImGui::Begin("Front end (doc 102, phase 0)", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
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

} // namespace settings_overlay::front_end_page
