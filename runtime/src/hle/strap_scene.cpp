#include "env_switches.h"
#include "guest_function_imports.h"
#include "hle_stubs.h"
#include "memory.h"
#include "runtime_log.h"
#include "settings_overlay.h"
#include "system_bridge.h"

#include <array>
#include <cstdint>
#include <cstdio>

void FrameCaptureNamed(const char* name); // frame_capture.cpp

namespace {
int g_strapBootFadesRemaining = 0;

// On by default; MKW_FAST_STRAP=0 = the strap screen's own second of waiting and its two fades again.
bool FastStrapOn()
{
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_FAST_STRAP");
        return v == nullptr || v[0] != '0';
    }();
    return s_on;
}

// MKW_FADE_LOG=1 (testing, Launcher/Capture-Strap.ps1): the game's first 8 fades, the strap screen's two among
// them, one line each with its length in updates, and the time our start-up cover goes. With MKW_CAPTURE_DIR also a
// picture every 4th update of a fade: fade-<number>-<update>.bmp, so two runs' pictures pair up by name.
bool FadeLogOn()
{
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_FADE_LOG");
        return v != nullptr && v[0] == '1';
    }();
    return s_on;
}

constexpr uint32_t kFadingIn = 2, kFadingOut = 3; // EGG::ColorFader's status (+4)

// After each calc: `before` is the status it started with, `length` the fade's own length (+10).
void LogFade(uint32_t fader, uint32_t before, uint32_t after, uint32_t length)
{
    static bool s_coverGone = false;
    if (!s_coverGone && !settings_overlay::StartupScreenVisible()) {
        s_coverGone = true;
        RuntimeCrash::LogStartupStep("start-up cover gone");
    }
    struct Fade {
        uint32_t fader, number, updates;
    };
    static std::array<Fade, 4> s_running{};
    static uint32_t s_count = 0;
    if (before != kFadingIn && before != kFadingOut) {
        return;
    }
    Fade* fade = nullptr;
    for (Fade& f : s_running) {
        if (f.fader == fader) fade = &f;
    }
    if (fade == nullptr) {
        for (Fade& f : s_running) {
            if (f.fader == 0) fade = &f;
        }
        if (fade == nullptr || s_count >= 8) {
            return;
        }
        *fade = {fader, ++s_count, 0};
    }
    ++fade->updates;
    if (fade->updates % 4 == 1 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        char name[32];
        std::snprintf(name, sizeof(name), "fade-%u-%03u", fade->number, fade->updates);
        FrameCaptureNamed(name);
    }
    if (after != before) {
        RT_LOGF("fade", "%u %s: %u updates (its length %u)\n", fade->number, before == kFadingIn ? "in" : "out",
                fade->updates, length);
        *fade = {};
    }
}
} // namespace

// Fast-forward StrapScene::calc's hold counter past the 60-VBlank gate (upstream #510, veygax). Only the counter:
// calc still waits for its loads and then calls CheckInput, which is what lifts our start-up cover.
extern "C" void StrapScene__calc_FastBoot_800079D0(CpuContext* ctx)
{
    if (!FastStrapOn()) {
        MKW_GUEST_NEXT(800079D0)(ctx);
        return;
    }
    static bool s_armed = false;
    if (!s_armed) {
        s_armed = true;
        g_strapBootFadesRemaining = 2;
    }
    const uint32_t scene = ctx ? ctx->gpr[3] : 0u;
    if (scene && Memory::Contains(scene + 3264u, sizeof(uint32_t)) &&
        Memory::Read32(scene + 3264u) < 1250u) {
        Memory::Write32(scene + 3264u, 1250u);
    }
    MKW_GUEST_NEXT(800079D0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x800079D0, StrapScene__calc_FastBoot_800079D0, "StrapScene__calc_FastBoot_800079D0");

// The strap screen's fade-in, then its fade-out, end on their first frame. Every later fade is the game's own.
extern "C" void EGG_ColorFader_calc_FastBoot_802152D4(CpuContext* ctx)
{
    const uint32_t fader = ctx ? ctx->gpr[3] : 0u;
    const bool log = FadeLogOn() && fader && Memory::Contains(fader, 16u);
    const uint32_t before = log ? Memory::Read32(fader + 4u) : 0u;
    if (g_strapBootFadesRemaining > 0 && fader && Memory::Contains(fader, 16u)) {
        const uint32_t status = Memory::Read32(fader + 4u);
        if (status == (g_strapBootFadesRemaining == 2 ? 2u : 3u)) {
            --g_strapBootFadesRemaining;
            const uint16_t total = Memory::Read16(fader + 10u);
            Memory::Write16(fader + 12u, static_cast<uint16_t>(total < 0xFFFDu ? total + 2u : 0xFFFFu));
        }
    }
    MKW_GUEST_NEXT(802152D4)(ctx);
    if (log) {
        LogFade(fader, before, Memory::Read32(fader + 4u), Memory::Read16(fader + 10u));
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x802152D4, EGG_ColorFader_calc_FastBoot_802152D4, "EGG_ColorFader_calc_FastBoot_802152D4");

// StrapScene::calc calls CheckInput only after the scene's loading and timing
// gates have completed. Accepting that check advances on the first eligible
// frame without depending on a Code.pul function address or guest controller
// hardware. The PAL base DOL hash pins this entry point, and Retro Rewind
// overlays the same base-game function.
extern "C" uint32_t StrapScene__CheckInput_Skip(uint32_t scenePtr)
{
    (void)scenePtr;
    settings_overlay::NotifyStrapInputAccepted();
    return 1;
}
PPC_NATIVE_OVERRIDE(800077C8, StrapScene__CheckInput_Skip, uint32_t, (uint32_t scenePtr), (scenePtr));
