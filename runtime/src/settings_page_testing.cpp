// F10 > Testing, moved out of settings_overlay.cpp (doc 79 C4).
#include "settings_overlay_internal.h"
#include "hle/input/pad_hle.h"
#include "hle/eight_view_hud_tune.h"
#include "env_switches.h"
#include "perf_stats.h"
#include "runtime_config.h"

#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <imgui.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

std::vector<std::string> PAD_HLE_HealthLines(); // hle/input/pad_health.cpp

namespace settings_overlay::detail {
// The Testing menu (doc 77): developer and test tools, shown with `[video] debug_options = true`, and while solo
// testing is on (so it can be turned off; the banner at the top left points here).
bool TestingMenuShown() {
    return g_debugOptions || PAD_HLE_SoloTesting() || PAD_HLE_SoloTestingSetting() || g_debugOverlay;
}
void DrawTestingSettings() {
    {
        // Solo testing and its player: the boxes show what is in effect. While MKW_SOLO_TESTING or
        // MKW_SOLO_PLAYER sets it for this run they are locked, so a run's override is never saved to
        // Config.toml (conductor, Dec 5, 2026). Unchecking turns solo off at once on the menus (the pads read
        // the setting live); a race keeps the player it started with.
        const char* soloEnv = EnvSwitches::Get("MKW_SOLO_TESTING");
        const bool soloLocked = soloEnv != nullptr && *soloEnv != 0;
        bool solo = PAD_HLE_SoloTestingSetting();
        ImGui::BeginDisabled(soloLocked || PAD_HLE_TestPadsActive());
        if (ImGui::Checkbox("Solo testing: the CPU plays the other players", &solo)) {
            RuntimeConfigFile::SetEightPlayerSoloTesting(solo);
        }
        ImGui::EndDisabled();
        Hint("For testing the multi-player menus and races alone: the other players join on their own, pick "
             "as soon as player 1 has picked on a page, and the CPU drives them in races (they stay players). "
             "Turning it on or off applies at once on the menus; a race under way keeps going as it started.");
        if (solo != PAD_HLE_SoloTesting()) {
            ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.25f, 1.0f), "The race under way keeps solo testing %s until it ends.",
                               solo ? "off" : "on");
        }
        if (soloLocked) {
            ImGui::TextDisabled("Set for this run by MKW_SOLO_TESTING=%s (not saved).", soloEnv);
        } else if (PAD_HLE_TestPadsActive()) {
            ImGui::TextDisabled("Off this run: MKW_TEST_PADS scripts every pad.");
        }

        // Which player the solo tester races as (with solo testing on): any of 1-12 (2-4 in a 2-4 player
        // game, 5-8 in a 5-8 player game, 5-12 in a 9-12 player game).
        ImGui::Indent();
        const char* playerEnv = EnvSwitches::Get("MKW_SOLO_PLAYER");
        const bool playerLocked = playerEnv != nullptr && *playerEnv != 0;
        ImGui::BeginDisabled(!solo || playerLocked);
        static const uint32_t kPlayers[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
        const uint32_t saved = RuntimeConfigFile::EightPlayerSoloPlayer();
        const uint32_t current = playerLocked ? static_cast<uint32_t>(std::atoi(playerEnv)) : saved;
        char preview[16];
        std::snprintf(preview, sizeof(preview), "Player %u", current >= 1 && current <= 12 ? current : 1u);
        ImGui::SetNextItemWidth(Scaled(140.0f));
        if (ImGui::BeginCombo("Drive as player", preview)) {
            for (const uint32_t p : kPlayers) {
                char label[16];
                std::snprintf(label, sizeof(label), "Player %u", p);
                if (ImGui::Selectable(label, p == current)) {
                    RuntimeConfigFile::SetEightPlayerSoloPlayer(p);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (!solo) {
            ImGui::SameLine();
            ImGui::TextDisabled("(needs Solo testing on)");
        }
        Hint("Your controller drives this player's kart in races, and the CPU drives every other player, player 1 "
             "too. Pick one the race has (2-4 in a 2-4 player game, 5-8 in a 5-8 player game, 5-12 in a 9-12 "
             "player game); otherwise you drive player 1. The menus stay on your controller. Applies from the next "
             "race.");
        if (playerLocked) {
            ImGui::TextDisabled("Set for this run by MKW_SOLO_PLAYER=%s (not saved).", playerEnv);
        }
        ImGui::Unindent();
    }
    ImGui::Separator();
    // Debug: the HUD solver's margin, gap and lap size and each grid's element size, live (doc 40 T7).
    if (ImGui::TreeNode("HUD tuning (not saved)")) {
        EightViewHudTuning* t = EightViewHudTune();
        ImGui::SetNextItemWidth(Scaled(220.0f));
        ImGui::SliderFloat("Margin (share of cell height)", &t->marginShare, 0.0f, 0.2f, "%.3f");
        ImGui::SetNextItemWidth(Scaled(220.0f));
        ImGui::SliderFloat("Least margin (units)", &t->marginMin, 0.0f, 30.0f, "%.1f");
        ImGui::SetNextItemWidth(Scaled(220.0f));
        ImGui::SliderFloat("Gap (share of cell height)", &t->gapShare, 0.0f, 0.1f, "%.3f");
        ImGui::SetNextItemWidth(Scaled(220.0f));
        ImGui::SliderFloat("Lap size (of the place)", &t->lapRel, 0.5f, 1.2f, "%.2f");
        for (uint32_t i = 0; i < EightViewHudTuning::kGrids; ++i) {
            char label[48];
            std::snprintf(label, sizeof(label), "Element, %u-screen grid##%u", t->gridScreens[i], i);
            ImGui::SetNextItemWidth(Scaled(220.0f));
            ImGui::SliderFloat(label, &t->element[i], 0.3f, 1.2f, "%.2f");
        }
        if (ImGui::Button("Copy values")) {
            std::string text;
            char line[96];
            std::snprintf(line, sizeof(line), "margin share %.3f, least margin %.1f, gap share %.3f, lap %.2f\n",
                          t->marginShare, t->marginMin, t->gapShare, t->lapRel);
            text += line;
            for (uint32_t i = 0; i < EightViewHudTuning::kGrids; ++i) {
                std::snprintf(line, sizeof(line), "element %u screens: %.2f\n", t->gridScreens[i], t->element[i]);
                text += line;
            }
            ImGui::SetClipboardText(text.c_str());
        }
        ImGui::SameLine();
        if (ImGui::Button("Reset")) {
            EightViewHudTuneReset();
        }
        ImGui::TreePop();
    }
    // Controller connection health (input/pad_health.cpp, doc 40 C1): per pad, its report rate, longest gap,
    // lag spikes and drops over the last 10 s, while measuring.
    bool measuring = PAD_HLE_HealthMeasuring();
    if (ImGui::Checkbox("Measure each controller's connection", &measuring)) {
        PAD_HLE_SetHealthMeasuring(measuring);
    }
    if (measuring) {
        ImGui::Indent();
        const std::vector<std::string> lines = PAD_HLE_HealthLines();
        if (lines.empty()) {
            ImGui::TextDisabled("First numbers after 10 seconds.");
        }
        for (const std::string& line : lines) {
            ImGui::TextUnformatted(line.c_str());
        }
        ImGui::Unindent();
    }
    if (g_debugOptions) {
        ImGui::Separator();
        if (ImGui::Checkbox("Advanced debug overlay", &g_debugOverlay)) {
            PerfStats::SetOverlayEnabled(g_debugOverlay);
            RuntimeConfigFile::SetDebugOverlay(g_debugOverlay);
        }
        Hint("Frame time graphs for game frames and for every presented frame (interpolated included), "
             "interpolation health and renderer stats. Forces Show FPS on.");
#if defined(_WIN32)
        // The display vblank grid comes from DWM; elsewhere the option would do nothing (U2, upstream #465).
        if (ImGui::Checkbox("Pace presents on display vblanks", &g_vblankPacedPresents)) {
            aurora_set_vblank_paced_presents(g_vblankPacedPresents);
            RuntimeConfigFile::SetVblankPacedPresents(g_vblankPacedPresents);
        }
        Hint("With VSync and frame interpolation on Windows, times each present against the display's "
             "refresh instead of the game's frame grid: short system stalls drop fewer frames.");
#endif
    }
}
} // namespace settings_overlay::detail
