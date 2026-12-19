#pragma once
// What the F10 menu's own files share (settings_overlay.cpp, settings_widgets.cpp, settings_page_*.cpp,
// settings_live_video.cpp, hle/eight_view_tv_board_draw.cpp). Doc 79 step C4 (doc 79 d-config-switches.md
// section 5.2): settings_overlay.cpp's anonymous namespace became settings_overlay::detail so these can live
// in their own files. Keep it small: only what more than one of those files needs.
#include <atomic>
#include <chrono>
#include <cstdint>

namespace settings_overlay {
namespace detail {
using Clock = std::chrono::steady_clock;
inline constexpr auto kBootShaderWaitLimit = std::chrono::minutes(3);

// settings_overlay.cpp
extern const bool g_debugOptions;
extern bool g_debugOverlay;
extern bool g_vblankPacedPresents;
extern bool g_forceAspect;
extern bool g_startupAudioHeld;
extern uint64_t g_presentedFrame;

// settings_live_video.cpp: the live changes (MSAA samples, per-pixel lighting 0/1) the menu asks for;
// ApplyLiveVideoChanges applies them between two frames. 0 / -1 = none.
extern std::atomic<uint32_t> g_liveMsaaRequest;
extern std::atomic<int> g_livePerPixelLightingRequest;

// settings_overlay.cpp: a menu size in 1080p pixels, grown with the menu (upstream 83a385e scales the F10 menu
// with the window: x2 at 4K).
float Scaled(float size);

// settings_widgets.cpp
void PushMenuTextWrap();
void Hint(const char* text);
bool DependentCheckbox(const char* label, bool* value, bool available, const char* reason);

// settings_page_players.cpp, settings_page_testing.cpp
void DrawPlayersSettings();
bool TestingMenuShown();
void DrawTestingSettings();
} // namespace detail

// settings_live_video.cpp
void ApplyLiveVideoChanges() noexcept;
void RunLiveVideoTestSchedule() noexcept;
// hle/eight_view_tv_board_draw.cpp
void DrawTvBoard();
} // namespace settings_overlay
