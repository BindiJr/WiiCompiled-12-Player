#include "race_link_notice.h"

#include <imgui.h>

#include <algorithm>

int RaceLinkRaceNotice(); // hle/race_determinism.cpp

namespace race_link_notice {
void Draw() {
    const int notice = RaceLinkRaceNotice();
    if (notice == 0) {
        return;
    }
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##race-link", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(std::max(1.0f, screen.y / 540.0f)); // (read from a couch)
        ImGui::TextUnformatted(notice == 1 ? "Waiting for the other game." : "The other game has left. CPUs drive for them.");
    }
    ImGui::End();
}
} // namespace race_link_notice
