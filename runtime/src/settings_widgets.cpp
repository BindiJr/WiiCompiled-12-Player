// The F10 menu's small widgets shared by its pages, moved out of settings_overlay.cpp (doc 79 C4).
#include "settings_overlay_internal.h"

#include <imgui.h>

namespace settings_overlay::detail {
void PushMenuTextWrap() {
    ImGui::PushTextWrapPos(0.0f);
}

// Hint lines under a control: greyed, wrapped at the menu's width.
void Hint(const char* text) {
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + Scaled(400.0f));
    ImGui::TextDisabled("%s", text);
    ImGui::PopTextWrapPos();
}
// A checkbox that does nothing while another option is off (or on): greyed, with the reason.
bool DependentCheckbox(const char* label, bool* value, bool available, const char* reason) {
    ImGui::BeginDisabled(!available);
    const bool changed = ImGui::Checkbox(label, value);
    ImGui::EndDisabled();
    if (!available) {
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", reason);
    }
    return changed;
}
} // namespace settings_overlay::detail
