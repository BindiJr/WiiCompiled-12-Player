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
    const bool drives = notice >= 3; // (people are driving: out of the middle)
    ImGui::SetNextWindowPos(ImVec2(screen.x * 0.5f, screen.y * (drives ? 0.98f : 0.5f)), ImGuiCond_Always, ImVec2(0.5f, drives ? 1.0f : 0.5f));
    ImGui::SetNextWindowBgAlpha(0.75f);
    constexpr ImGuiWindowFlags kFlags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
    if (ImGui::Begin("##race-link", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(std::max(1.0f, screen.y / 540.0f)); // (read from a couch)
        constexpr const char* kSays[] = {"Waiting for the other game.", "The other game has left. CPUs drive for them.",
                                         "The two games no longer match. CPUs drive for the other side,\nand game 1's result counts.", "The connection is slow.",
                                         "The other PC is running slowly.", "This PC is running slowly."};
        ImGui::TextUnformatted(kSays[std::min(notice, 6) - 1]);
    }
    ImGui::End();
}
} // namespace race_link_notice
