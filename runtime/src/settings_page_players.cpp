// F10 > Players, moved out of settings_overlay.cpp (doc 79 C4).
#include "settings_overlay_internal.h"
#include "env_switches.h"
#include "runtime_config.h"

#include <imgui.h>

#include <cstdint>
#include <cstdio>

// For the eight_view units, which don't include runtime_config.h (doc 92: the two-screen preview).
extern "C" bool EightPlayerSettingTwoScreenPreview() { return RuntimeConfigFile::EightPlayerTwoScreenPreview(); }

namespace settings_overlay::detail {
// The F10 bar's "Players" menu (doc 77): the multi-player screens' saved settings (Config.toml [eight_player], and
// unlock_all). They apply from the next race. An MKW_EIGHT_VIEW* environment variable, when set, wins over them.
void DrawPlayersSettings() {
    const auto row = [](const char* label, bool value, bool (*save)(bool), const char* help, const char* env) {
        bool on = value;
        if (ImGui::Checkbox(label, &on)) {
            save(on);
        }
        Hint(help);
        const char* set = EnvSwitches::Get(env);
        if (set != nullptr && *set != 0) {
            ImGui::TextDisabled("Overridden this run by %s=%s.", env, set);
        }
    };
    {
        // The race HUD (doc 128): ours or the game's own, from the next race.
        const char* env = EnvSwitches::Get("MKW_SMALL_HUD");
        const bool locked = env != nullptr && *env != 0;
        const bool on = RuntimeConfigFile::EightPlayerNewRaceHud();
        ImGui::BeginDisabled(locked);
        ImGui::SetNextItemWidth(Scaled(140.0f));
        if (ImGui::BeginCombo("Race HUD", on ? "New" : "Original")) {
            for (const bool value : {true, false})
                if (ImGui::Selectable(value ? "New" : "Original", value == on)) RuntimeConfigFile::SetEightPlayerNewRaceHud(value);
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        if (locked) ImGui::TextDisabled("Set for this run by MKW_SMALL_HUD=%s (not saved).", env);
    }
    {
        // Race HUD size (doc 40 H1): one factor on the item, lap and place sizes at every player count; applies at once.
        static const uint32_t kSizes[] = {85, 100, 120, 140};
        const char* sizeEnv = EnvSwitches::Get("MKW_HUD_SIZE");
        const bool sizeLocked = sizeEnv != nullptr && *sizeEnv != 0;
        const uint32_t size = RuntimeConfigFile::EightPlayerHudSize();
        char sizeLabel[16];
        std::snprintf(sizeLabel, sizeof(sizeLabel), "%u%%", size);
        ImGui::BeginDisabled(sizeLocked);
        ImGui::SetNextItemWidth(Scaled(140.0f));
        if (ImGui::BeginCombo("Race HUD size", sizeLabel)) {
            for (const uint32_t s : kSizes) {
                char label[16];
                std::snprintf(label, sizeof(label), "%u%%", s);
                if (ImGui::Selectable(label, s == size)) {
                    RuntimeConfigFile::SetEightPlayerHudSize(s);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();
        Hint("The item box, lap and place, at any player count. With 6-12 screens, a size that doesn't fit is "
             "shrunk to fit.");
        if (sizeLocked) {
            ImGui::TextDisabled("Set for this run by MKW_HUD_SIZE=%s (not saved).", sizeEnv);
        }
    }
    ImGui::Separator();
    row("5-6 players on six screens", RuntimeConfigFile::EightPlayerSixScreen(),
        &RuntimeConfigFile::SetEightPlayerSixScreen,
        "5 or 6 players race on a 3x2 grid; with 5, the spare screen is a TV view. Off: the 8-screen grid with "
        "chase cameras on the spare screens.",
        "MKW_EIGHT_VIEW_SIX");
    row("Battle with 5-8 players", RuntimeConfigFile::EightPlayerBattle(), &RuntimeConfigFile::SetEightPlayerBattle,
        "Balloon Battle and Coin Runners on the 8-player screens. Off: the game's 4-screen battle.",
        "MKW_EIGHT_VIEW_BATTLE");
    // Doc 92: the two-display flow ("How many screens?", Screen Settings, then each display's half of the race) on
    // this one display, to try the menus without a second display. With a second display connected the page is
    // asked anyway. MKW_DUAL_DISPLAY=1 (test switch: always two displays, no page) wins over it.
    row("Two-screen menus: preview on one display", RuntimeConfigFile::EightPlayerTwoScreenPreview(),
        &RuntimeConfigFile::SetEightPlayerTwoScreenPreview,
        "A 5-12 player game asks \"How many screens?\" after Controller Registration as if a second display were "
        "connected. Two Screens then shows both displays' halves side by side in this window. With a second "
        "display connected the page is asked without this. Applies from the next game.",
        "MKW_DUAL_DISPLAY");
    ImGui::Separator();
    // (2-4 player races always use the game's own split screen since Dec 6, 2026: the old "Spectator
    // screens in 2-4 player races" and "Pads 5-8 drive the spectator screens' racers" rows are gone.
    // MKW_EIGHT_VIEW / MKW_EIGHT_VIEW_PADS remain as test switches for the headless checks.)
    row("Unlock everything", RuntimeConfigFile::UnlockAll(), &RuntimeConfigFile::SetUnlockAll,
        "Every cup, course, character and vehicle can be picked. Your save isn't changed: turn this off and "
        "only what you've earned is unlocked again.",
        "MKW_UNLOCK_ALL");
}
} // namespace settings_overlay::detail
