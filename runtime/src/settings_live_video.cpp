// Live MSAA / per-pixel lighting changes from F10 and their test schedule (MKW_TEST_LIVE_VIDEO), moved out
// of settings_overlay.cpp (doc 79 C4).
#include "settings_overlay.h"
#include "settings_overlay_internal.h"
#include "audio_backend.h"
#include "aurora_events.h"
#include "env_switches.h"
#include "runtime_log.h"

#include <aurora/aurora.h>
#include <aurora/gfx.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

namespace settings_overlay {
namespace detail {
// Live changes (MSAA samples, per-pixel lighting 0/1) the menu asks for; ApplyLiveVideoChanges applies
// them between two frames. 0 / -1 = none.
std::atomic<uint32_t> g_liveMsaaRequest{0};
std::atomic<int> g_livePerPixelLightingRequest{-1};
} // namespace detail
using namespace detail;

// Live video settings (doc 55): MSAA and per-pixel lighting apply during play. The menu only records
// the request; it is applied here, on the game thread between two presented frames, and the game
// waits behind the "Preparing shaders" box until every pipeline it has used is built for the new
// setting, so no model blinks out or draws with an old pipeline afterwards. The frames drawn meanwhile
// carry only the box. MKW_SHADER_WARMUP_WAIT=0 applies the change without waiting (as at start-up).
void ApplyLiveVideoChanges() noexcept {
    const uint32_t msaa = g_liveMsaaRequest.exchange(0, std::memory_order_acq_rel);
    const int ppl = g_livePerPixelLightingRequest.exchange(-1, std::memory_order_acq_rel);
    if (msaa == 0 && ppl < 0) {
        return;
    }
    if (msaa != 0) {
        aurora_set_msaa(msaa);
    }
    if (ppl >= 0) {
        aurora_set_per_pixel_lighting(ppl != 0);
    }
    RT_LOG(RT_TAG_RUNTIME) << "live video change:" << (msaa != 0 ? " msaa " + std::to_string(msaa) + "x" : "")
                           << (ppl >= 0 ? (ppl != 0 ? " per-pixel lighting on" : " per-pixel lighting off") : "")
                           << std::endl;
    if (const char* v = EnvSwitches::Get("MKW_SHADER_WARMUP_WAIT"); v != nullptr && v[0] == '0') {
        return;
    }
    const auto start = Clock::now();
    const bool audioWasHeld = g_startupAudioHeld;
    if (!audioWasHeld) {
        AudioBackend::Instance().SetStartupHold(true);
    }
    // These frames have no game frame to pace against.
    aurora_set_present_schedule(0, 0);
    uint32_t total = 0;
    uint32_t frames = 0;
    // The change and the warm-up it queues take effect at the next frame's begin, so the count is
    // only trusted from the third frame on.
    while (true) {
        const uint32_t left = aurora_get_queued_pipeline_count();
        total = std::max(total, left);
        if (frames >= 3 && left == 0) {
            break;
        }
        if (Clock::now() - start > kBootShaderWaitLimit) {
            RT_LOG(RT_TAG_RUNTIME) << "live video change: warm-up wait gave up with " << left << " left" << std::endl;
            break;
        }
        UpdateAuroraAndProcessEvents();
        if (BeginAuroraFrame()) {
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(420.f, 0.f), ImGuiCond_Always);
            ImGui::Begin("##live_shader_warmup", nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoInputs);
            ImGui::TextUnformatted("Preparing shaders");
            const uint32_t done = total - std::min(total, left);
            char label[64];
            std::snprintf(label, sizeof(label), "%u / %u", done, total);
            ImGui::ProgressBar(total != 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.f,
                               ImVec2(-1.f, 0.f), label);
            ImGui::End();
            EndAuroraFrame();
            ++frames;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    if (!audioWasHeld) {
        AudioBackend::Instance().SetStartupHold(false);
    }
    const double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    RT_LOG(RT_TAG_RUNTIME) << "live video change: " << total << " pipelines waited for, " << seconds << " s, "
                           << frames << " frames" << std::endl;
}
// MKW_TEST_LIVE_VIDEO=<frame>:<change>,... (testing): makes the menu's live changes at those presented
// frames: msaa1/msaa2/msaa4/msaa8, ppl0/ppl1, ws0/ws1 (4:3 / 16:9). It also turns "Skip draws while
// shaders compile" on, as players have it, and logs the skipped-draw count at each change, so a check
// can see that no draw was dropped after the wait.
void RunLiveVideoTestSchedule() noexcept {
    struct Change {
        uint64_t frame;
        std::string what;
    };
    static const std::vector<Change> s_changes = [] {
        std::vector<Change> changes;
        const char* text = EnvSwitches::Get("MKW_TEST_LIVE_VIDEO");
        for (const char* p = text; p != nullptr && *p != 0;) {
            char* end = nullptr;
            const unsigned long long frame = std::strtoull(p, &end, 10);
            if (end == p || *end != ':') {
                ++p;
                continue;
            }
            const char* what = end + 1;
            const char* stop = what;
            while (*stop != 0 && *stop != ',') {
                ++stop;
            }
            changes.push_back({frame, std::string(what, stop)});
            p = stop;
        }
        if (!changes.empty()) {
            aurora_set_skip_unready_pipelines(true);
        }
        return changes;
    }();
    for (const auto& change : s_changes) {
        if (change.frame != g_presentedFrame) {
            continue;
        }
        RT_LOG(RT_TAG_RUNTIME) << "live video test: frame " << g_presentedFrame << " " << change.what
                               << ", skipped draws so far " << aurora_get_skipped_draw_count() << std::endl;
        if (change.what.rfind("msaa", 0) == 0) {
            g_liveMsaaRequest.store(static_cast<uint32_t>(std::strtoul(change.what.c_str() + 4, nullptr, 10)),
                                    std::memory_order_release);
        } else if (change.what == "ppl0" || change.what == "ppl1") {
            g_livePerPixelLightingRequest.store(change.what[3] == '1' ? 1 : 0, std::memory_order_release);
        } else if (change.what == "ws0" || change.what == "ws1") {
            SetMkwWidescreen(change.what[2] == '1');
        }
    }
    static uint64_t s_lastReport = 0;
    if (!s_changes.empty() && g_presentedFrame >= s_lastReport + 60) {
        s_lastReport = g_presentedFrame;
        RT_LOG(RT_TAG_RUNTIME) << "live video test: frame " << g_presentedFrame << ", skipped draws so far "
                               << aurora_get_skipped_draw_count() << std::endl;
    }
}
} // namespace settings_overlay
