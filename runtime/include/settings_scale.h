#pragma once

#include <algorithm>

namespace settings_overlay {

// The one size step both menus share (doc 111 fix 3): the window against a 1920x1080 screen, the smaller of width
// and height, so a 4:3 window fits by its width. Our front-end page is a whole 1920x1080 layout and uses this alone
// (its dp); F10 also takes the display's DPI and its own small-window fit below.
inline float ResolutionScale(float width, float height) {
    if (width <= 0 || height <= 0) return 0.0f;
    return std::min(width / 1920.0f, height / 1080.0f);
}

// ImGui lays out in window coordinates. SDL's display scale also includes
// any pixel density the renderer already applies to those coordinates.
inline float SettingsScale(float width, float height, float displayScale, float framebufferScale) {
    if (width <= 0 || height <= 0) return 1.0f;
    const float dpi = framebufferScale > 0 ? displayScale / framebufferScale : 1.0f;
    const float resolution = ResolutionScale(width, height);
    const float fit = std::max(1.0f, std::min(width / 760.0f, height / 420.0f));
    return std::min(fit, std::max({1.0f, dpi, resolution}));
}

// Keep the full menu strip accessible in a narrow window. Popups can
// still use the normal font size.
inline float MenuBarScale(float width) {
    return std::clamp((width - 120.0f) / 640.0f, 0.75f, 1.0f);
}

} // namespace settings_overlay
