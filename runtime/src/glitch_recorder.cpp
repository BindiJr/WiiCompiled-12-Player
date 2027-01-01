// Glitch recorder (B36): a flight recorder for "something flickered just now" playtest reports.
//
// Always on (MKW_GLITCH_RECORDER=0 turns it off; a number above 1 also dumps once at that drawn frame, for tests). Every drawn game frame adds one row to a ring of the last
// 1800 frames (30 s at 60 fps, a minute at 30): frame times, the split-screen frame rate level and the interpolation
// state, and aurora's counters. Level switches, scene changes and setting changes go to a second small ring of
// events with their reason. F7 writes both rings, plus aurora's own history of the last presents (real and
// generated frames, with their waits), to UserData\Logs\glitch-<date>-<time>.csv and logs one line.
//
// Dark frames: each window's final picture (aurora's window probe: after scaling, menus and overlay) is watched for a
// whole player's screen, or the whole window, going dark for a few pictures and coming back. Such an event saves
// flicker-<date>-<time>-<kind>.csv and .png beside the log folders: small pictures from before, during and after it (first
// row the player window, second row the second display). Start-up, the game's own fades and blanked moments and the
// fall wipe are counted, not saved. F7 writes glitch-<date>-<time>.csv and .png the same way and logs that the player saw
// something, whatever was measured. See docs/8-player/47-env-switches.md for the switches.
//
// Cost: one row of plain values per frame; files are written by a thread of their own.
//
// From aurora (Dec 10): its graphics events (swapchain configured / render targets made again, surface refresh,
// surface textures not acquired, present failed, device lost, uniform staging resizes and a full uniform range)
// and the last frame's bloom per screen. presented_fps / generated_fps now come from aurora every second.
// Not recorded yet: a RenderDoc trigger.

#include "env_switches.h"
#include "glitch_recorder_game.h"
#include "hle/eight_view_counts.h"
#include "perf_stats.h"
#include "runtime_log.h"
#include "system_bridge.h"

#include <aurora/aurora.h>
#include <aurora/gfx.h>

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_thread.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

const char* SplitScreenFrameRateLabel(); // split_screen_experiment.cpp (nullptr outside a 30 fps race)
uint32_t GameRetracesPerFrame();         // split_screen_experiment.cpp
extern bool g_inRaceScene;               // eight_view/screens.part.h (went false right after a 12-screen race started)
bool FrameRateInRace();                  // split_screen_experiment.cpp: the game's Raceinfo exists
std::string ResultsExportCourseName(uint32_t course); // hle/results_export.cpp

namespace {
using Clock = std::chrono::steady_clock;

struct FrameRow {
    double atMs = 0.0;          // since the game started
    float intervalMs = 0.0f;    // since the previous drawn frame
    float workMs = 0.0f;        // the frame's work (interval minus the game thread's idle time)
    float endFrameMs = 0.0f;    // the previous frame's hand-over to aurora
    float slackMs = 0.0f;       // time left to the retrace when the frame was ready (negative: late)
    uint8_t retracesElapsed = 0;
    uint8_t retracesPerFrame = 0;
    uint8_t missed = 0;
    uint8_t inRace = 0;         // the game's Raceinfo exists (what the menu interpolation rule uses)
    uint8_t eightViewInRace = 0; // eight_view's g_inRaceScene (a disagreement with in_race is worth seeing)
    uint8_t level = 0;          // 0 not a split-screen race, 60, 61 (30 interpolated to 60), 30
    uint8_t levelAuto = 0;
    uint8_t msaa = 0;
    uint16_t interpolationFps = 0;
    uint32_t presented = 0;     // aurora: frames presented / generated frames among them, in its last second
    uint32_t generated = 0;
    uint32_t drawCalls = 0;
    uint32_t uniformBytes = 0;
    uint32_t queuedPipelines = 0;
    uint32_t skippedDraws = 0;  // total so far (a step up = draws dropped for a pipeline still compiling)
    uint64_t skippedSlots = 0;  // total generated frames dropped so far
    uint64_t lateSealDrops = 0; // total frames sealed without their generated frames
    uint64_t slotReductions = 0;
    float longestMapMs = 0.0f;  // aurora: longest staging buffer map since the previous frame began
    float longestWaitMs = 0.0f; // aurora: longest wait of the frame producer for a frame slot / mapped staging buffer
    uint32_t videoUsedMiB = 0;  // aurora (DXGI, once a second): video memory use / budget, system (GPU-visible) too
    uint32_t videoBudgetMiB = 0;
    uint32_t systemUsedMiB = 0;
    uint32_t systemBudgetMiB = 0;
    uint16_t wiping = 0;        // bit n: screen n + 1 is in the fall wipe
};

struct EventRow {
    double atMs = 0.0;
    char text[160] = {};
};

constexpr size_t kFrames = 1800; // 30 s at 60 fps, a minute at 30 (about 200 KB)
constexpr size_t kEvents = 64;

struct Recorder {
    std::array<FrameRow, kFrames> frames{};
    size_t frameCount = 0; // rows ever written
    std::array<EventRow, kEvents> events{};
    size_t eventCount = 0;
    Clock::time_point start = Clock::now();
    Clock::time_point lastFrame{};
    float lastEndFrameMs = 0.0f;
    bool keyDown = false;
    uint8_t lastMsaa = 0;
    uint16_t lastInterpolation = 0xFFFF;
    uint8_t lastInRace = 0xFF;
    uint8_t lastRetraces = 0;
    uint32_t dumps = 0;
    uint64_t startNanos = 0;      // `start` on the present samples' clock
    GlitchGameNow game;           // this frame's
};

bool Enabled() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_GLITCH_RECORDER");
        return v == nullptr || v[0] != '0';
    }();
    return s_on;
}

uint64_t Nanos(Clock::time_point t) {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count());
}

Recorder& R() {
    static Recorder* s_recorder = [] {
        auto* r = new Recorder();
        r->startNanos = Nanos(r->start);
        return r;
    }();
    return *s_recorder;
}

double NowMs(const Recorder& r) {
    return std::chrono::duration<double, std::milli>(Clock::now() - r.start).count();
}

void AddEvent(Recorder& r, const char* text) {
    EventRow& e = r.events[r.eventCount++ % kEvents];
    e.atMs = NowMs(r);
    std::snprintf(e.text, sizeof(e.text), "%s", text);
}

uint8_t LevelCode(const char* label, uint8_t& isAuto) {
    isAuto = 0;
    if (label == nullptr) {
        return 0;
    }
    const std::string text(label);
    isAuto = text.find("(auto)") != std::string::npos ? 1 : 0;
    if (text.find("interpolated") != std::string::npos) {
        return 61;
    }
    return text.find("native 60") != std::string::npos ? 60 : 30;
}

// What the game is doing, for a saved event: no names or tags of people.
std::string Doing(const GlitchGameNow& g, const FrameRow& x) {
    char text[200];
    if (g.screens == 0) {
        std::snprintf(text, sizeof(text), "menus or loading (section 0x%02X)", g.section);
        return text;
    }
    static constexpr const char* kStages[] = {"intro", "countdown", "racing", "race", "finished"};
    std::snprintf(text, sizeof(text), "%s, %u screens, %s, %.1f s into it, section 0x%02X, level %u",
                  ResultsExportCourseName(g.course).c_str(), g.screens, g.stage < 5 ? kStages[g.stage] : "race",
                  static_cast<double>(g.stageFrames) / 60.0, g.section, x.level);
    return text;
}

constexpr uint32_t kDisplays = 2;
constexpr uint32_t kPicW = AURORA_WINDOW_PICTURE_WIDTH, kPicH = AURORA_WINDOW_PICTURE_HEIGHT;
constexpr size_t kPicBytes = static_cast<size_t>(kPicW) * kPicH * 3;

// One save, copied from the recorder on the game thread; everything else is done by the writer's thread.
struct Save {
    std::array<FrameRow, kFrames> frames;
    size_t frameCount = 0;
    std::array<EventRow, kEvents> events;
    size_t eventCount = 0;
    double atMs = 0.0;
    uint64_t atNanos = 0;
    std::time_t clock = 0;
    int clockMs = 0;
    std::string kind;    // "f7", "window1", "window2", "screen"
    std::string what;    // one line on what was measured
    std::string doing;
    std::string notSaved; // the counts so far
    uint64_t darkFrom = 0, darkTo = 0; // the event, on the samples' clock (0: none)
};

// The pictures to show, by time: around the event, or spread over what is still in memory.
std::vector<uint64_t> PickTimes(const Save& save, const std::vector<AuroraWindowSample>& main) {
    std::vector<uint64_t> times;
    std::vector<size_t> have;
    for (size_t i = main.size() > 90 ? main.size() - 90 : 0; i < main.size(); ++i) {
        if (main[i].brightness >= 0.0f) have.push_back(i);
    }
    if (have.empty()) return times;
    if (save.darkFrom == 0) {
        const size_t n = std::min<size_t>(have.size(), 12);
        for (size_t k = 0; k < n; ++k) times.push_back(main[have[k * (have.size() - 1) / std::max<size_t>(n - 1, 1)]].atNanos);
        return times;
    }
    std::vector<uint64_t> before, during, after;
    for (const size_t i : have) {
        const uint64_t t = main[i].atNanos;
        (t < save.darkFrom ? before : t < save.darkTo ? during : after).push_back(t);
    }
    for (const size_t back : {size_t{8}, size_t{3}, size_t{2}, size_t{1}}) {
        if (before.size() >= back) times.push_back(before[before.size() - back]);
    }
    const size_t n = std::min<size_t>(during.size(), 4);
    for (size_t k = 0; k < n; ++k) times.push_back(during[n > 1 ? k * (during.size() - 1) / (n - 1) : 0]);
    for (const size_t on : {size_t{0}, size_t{1}, size_t{2}, size_t{5}}) {
        if (on < after.size()) times.push_back(after[on]);
    }
    return times;
}

// The pictures as one image: a column each, the player window above the second display. The captions go in the CSV.
struct Sheet {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> pixels;
    std::string captions;
};
Sheet TakePictures(const Save& save, const std::array<std::vector<AuroraWindowSample>, kDisplays>& windows) {
    Sheet out;
    uint32_t base = 0;
    const std::vector<uint64_t> times = [&] {
        // Around an event on the second display, its own samples pick the times.
        if (save.kind == "window2") base = 1;
        return PickTimes(save, windows[base]);
    }();
    if (times.empty()) return out;
    const bool second = !windows[1].empty() && save.atNanos < windows[1].back().atNanos + 2'000'000'000ull;
    constexpr uint32_t kGap = 4;
    const uint32_t cols = static_cast<uint32_t>(times.size()), rows = second ? 2 : 1;
    const uint32_t w = cols * (kPicW + kGap), h = rows * (kPicH + kGap);
    std::vector<uint8_t> sheet(static_cast<size_t>(w) * h * 3, 0x60);
    std::vector<uint8_t> picture(kPicBytes);
    uint32_t shown = 0;
    for (uint32_t row = 0; row < rows; ++row) {
        for (uint32_t col = 0; col < cols; ++col) {
            const AuroraWindowSample* best = nullptr; // the one nearest in time
            for (const AuroraWindowSample& s : windows[row]) {
                const auto off = [&](const AuroraWindowSample& a) {
                    return a.atNanos > times[col] ? a.atNanos - times[col] : times[col] - a.atNanos;
                };
                if (best == nullptr || off(s) < off(*best)) best = &s;
            }
            if (best == nullptr || !aurora_get_window_picture(row, best->serial, picture.data())) continue;
            ++shown;
            for (uint32_t y = 0; y < kPicH; ++y) {
                std::copy_n(picture.data() + static_cast<size_t>(y) * kPicW * 3, kPicW * 3,
                            sheet.data() + (static_cast<size_t>(row * (kPicH + kGap) + y) * w + col * (kPicW + kGap)) * 3);
            }
            const bool dark = save.darkFrom != 0 && best->atNanos >= save.darkFrom && best->atNanos < save.darkTo;
            char line[128];
            std::snprintf(line, sizeof(line), "picture,%u,%u,%.1f,%llu,%.1f,%u,%u\n", col + 1, row + 1,
                         (static_cast<double>(save.atNanos) - static_cast<double>(best->atNanos)) / 1e6,
                         static_cast<unsigned long long>(best->serial), best->brightness, best->generated, dark ? 1u : 0u);
            out.captions += line;
        }
    }
    if (shown != 0) {
        out.w = w, out.h = h;
        out.pixels = std::move(sheet);
    }
    return out;
}

void WritePictures(Sheet& sheet, const std::filesystem::path& path) {
    if (sheet.w == 0) return;
    SDL_Surface* surface = SDL_CreateSurfaceFrom(static_cast<int>(sheet.w), static_cast<int>(sheet.h), SDL_PIXELFORMAT_RGB24,
                                                 sheet.pixels.data(), static_cast<int>(sheet.w * 3));
    const auto name = path.u8string();
    if (surface == nullptr || !SDL_SavePNG(surface, reinterpret_cast<const char*>(name.c_str()))) {
        RT_LOGF("glitch", "could not write the pictures%c", 10);
    }
    if (surface != nullptr) SDL_DestroySurface(surface);
}

// The recorder's own automatic files (flicker-*) keep to 200 MB: the oldest go first. F7's are never touched.
void TrimSaves(const std::filesystem::path& dir) {
    constexpr uintmax_t kMost = 200ull << 20;
    std::error_code ec;
    std::vector<std::pair<std::string, uintmax_t>> files; // the names sort by date
    uintmax_t total = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        const std::string name = entry.path().filename().string();
        std::error_code one;
        if (name.rfind("flicker-2", 0) != 0 || !entry.is_regular_file(one)) continue;
        const uintmax_t size = entry.file_size(one);
        if (one) continue;
        files.emplace_back(name, size);
        total += size;
    }
    std::sort(files.begin(), files.end());
    for (size_t i = 0; i < files.size() && total > kMost; ++i) {
        std::error_code one;
        if (std::filesystem::remove(dir / files[i].first, one)) total -= files[i].second;
    }
}

void Write(const Save& r) {
    static std::mutex s_one; // one file at a time
    std::lock_guard lock{s_one};
    // First, before they leave memory (the pictures cover the last second or so).
    std::array<std::vector<AuroraWindowSample>, kDisplays> windows;
    for (uint32_t d = 0; d < kDisplays; ++d) {
        windows[d].resize(1024);
        windows[d].resize(aurora_get_window_history(d, windows[d].data(), 1024));
    }
    Sheet sheet = TakePictures(r, windows);
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &r.clock);
#else
    localtime_r(&r.clock, &local);
#endif
    char stamp[32], clock[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
    std::strftime(clock, sizeof(clock), "%Y-%m-%d %H:%M:%S", &local);
    const bool byHand = r.kind == "f7";
    const char* why = byHand ? "F7" : "dark frame";
    std::error_code ec;
    std::filesystem::path dir = RuntimeCrash::RunLogDirectory().parent_path();
    if (dir.empty()) {
        dir = RuntimeCrash::RunLogDirectory();
    }
    std::filesystem::create_directories(dir, ec);
    const std::string name = byHand ? std::string("glitch-") + stamp : std::string("flicker-") + stamp + "-" + r.kind;
    const std::filesystem::path path = dir / (name + ".csv");
    std::FILE* f = std::fopen(path.string().c_str(), "w");
    if (f == nullptr) {
        RT_LOGF("glitch", "%s: could not write %s%c", why, path.string().c_str(), 10);
        return;
    }
    const double dumpAt = r.atMs;
    std::fprintf(f, "# glitch recorder, %s: written %.0f ms after the game started; times below are ms before that (\"press\")\n",
                 why, dumpAt);
    std::fprintf(f, "# clock: %s.%03d\n# what: %s\n# game: %s\n# not saved so far: %s\n", clock, r.clockMs, r.what.c_str(),
                 r.doing.c_str(), r.notSaved.c_str());
    std::fprintf(f, "# level: 0 = not a split-screen race, 60 = native 60, 61 = 30 interpolated to 60, 30 = plain 30\n");
    std::fprintf(f, "section,ms_before_press,interval_ms,work_ms,end_frame_ms,slack_ms,retraces_elapsed,retraces_per_frame,"
                    "missed,in_race,eight_view_in_race,level,auto,interpolation_fps,msaa,presented_fps,generated_fps,draw_calls,uniform_bytes,"
                    "queued_pipelines,skipped_draws_total,skipped_slots_total,late_seal_drops_total,slot_reductions_total,"
                    "longest_map_ms,longest_wait_ms,video_used_mib,video_budget_mib,system_used_mib,system_budget_mib,wiping\n");
    const size_t frames = r.frameCount < kFrames ? r.frameCount : kFrames;
    for (size_t i = r.frameCount - frames; i < r.frameCount; ++i) {
        const FrameRow& x = r.frames[i % kFrames];
        std::fprintf(f, "frame,%.1f,%.2f,%.2f,%.2f,%.2f,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%llu,%llu,%llu,%.2f,%.2f,%u,%u,%u,%u,%03x\n",
                     dumpAt - x.atMs, x.intervalMs, x.workMs, x.endFrameMs, x.slackMs, x.retracesElapsed,
                     x.retracesPerFrame, x.missed, x.inRace, x.eightViewInRace, x.level, x.levelAuto, x.interpolationFps, x.msaa,
                     x.presented, x.generated, x.drawCalls, x.uniformBytes, x.queuedPipelines, x.skippedDraws,
                     static_cast<unsigned long long>(x.skippedSlots), static_cast<unsigned long long>(x.lateSealDrops),
                     static_cast<unsigned long long>(x.slotReductions), x.longestMapMs, x.longestWaitMs, x.videoUsedMiB,
                     x.videoBudgetMiB, x.systemUsedMiB, x.systemBudgetMiB, x.wiping);
    }
    std::fprintf(f, "section,ms_before_press,text\n");
    const size_t events = r.eventCount < kEvents ? r.eventCount : kEvents;
    for (size_t i = r.eventCount - events; i < r.eventCount; ++i) {
        const EventRow& e = r.events[i % kEvents];
        std::fprintf(f, "event,%.1f,\"%s\"\n", dumpAt - e.atMs, e.text);
    }
    // aurora's own record of what reached the display: every present, real or generated.
    static std::array<AuroraPresentSample, 2048> s_presents;
    const uint32_t presents = aurora_get_present_history(s_presents.data(), static_cast<uint32_t>(s_presents.size()));
    const uint64_t pressNanos = r.atNanos;
    // brightness: mean of the presented image, 0-255 (-1 not known); vi_black: the game had the screen blanked.
    // patches: the picture's brightness in 8 rows of 12 patches, top row first, one hex digit each (0 black, f
    // white), rows separated by '.'; in a 4x3 split screen each screen is 3 patches wide.
    std::fprintf(f, "section,ms_before_press,interval_ms,wait_ms,late_ms,slack_ms,wake_late_ms,generated,duplicated,"
                    "vi_black,efb_fallback,brightness,patches\n");
    for (uint32_t i = 0; i < presents; ++i) {
        const AuroraPresentSample& p = s_presents[i];
        char patches[8 * 13 + 1] = {};
        size_t at = 0;
        for (uint32_t row = 0; row < 8 && p.brightness >= 0.0f; ++row) {
            for (uint32_t column = 0; column < 12; ++column) {
                patches[at++] = "0123456789abcdef"[p.cells[row * 12 + column] >> 4];
            }
            if (row != 7) {
                patches[at++] = '.';
            }
        }
        std::fprintf(f, "present,%.1f,%.2f,%.2f,%.2f,%.2f,%.2f,%u,%u,%u,%u,%.1f,%s\n",
                     (static_cast<double>(pressNanos) - static_cast<double>(p.presentedAtNanos)) / 1e6, p.intervalMs,
                     p.waitMs, p.lateMs, p.slackMs, p.wakeLateMs, p.interpolated, p.duplicated, p.viBlack,
                     p.efbFallback, p.brightness, patches);
    }
    // The windows' final pictures (after scaling, menus and overlay), 12 rows of 12 patches of the game's part.
    std::fprintf(f, "section,window,ms_before_press,generated,half,brightness,patches\n");
    for (uint32_t d = 0; d < kDisplays; ++d) {
        for (const AuroraWindowSample& p : windows[d]) {
            char patches[12 * 13 + 1] = {};
            size_t at = 0;
            for (uint32_t k = 0; k < 144 && p.brightness >= 0.0f; ++k) {
                if (k != 0 && k % 12 == 0) patches[at++] = '.';
                patches[at++] = "0123456789abcdef"[p.cells[k] >> 4];
            }
            std::fprintf(f, "window,%u,%.1f,%u,%u,%.1f,%s\n", d + 1,
                         (static_cast<double>(pressNanos) - static_cast<double>(p.atNanos)) / 1e6, p.generated, p.half,
                         p.brightness, patches);
        }
    }
    std::fprintf(f, "section,column,window,ms_before_press,serial,brightness,generated,in_event\n%s", sheet.captions.c_str());
    WritePictures(sheet, dir / (name + ".png"));
    // aurora's graphics events (swapchain/surface, render targets made again, uniform resizes, device lost).
    static std::array<AuroraGfxEvent, 64> s_gfxEvents;
    const uint32_t gfxEvents = aurora_get_gfx_events(s_gfxEvents.data(), static_cast<uint32_t>(s_gfxEvents.size()));
    std::fprintf(f, "section,ms_before_press,text\n");
    for (uint32_t i = 0; i < gfxEvents; ++i) {
        const AuroraGfxEvent& e = s_gfxEvents[i];
        std::fprintf(f, "gfx_event,%.1f,\"%s\"\n",
                     (static_cast<double>(pressNanos) - static_cast<double>(e.atNanos)) / 1e6, e.text);
    }
    // The last finished frame's bloom, one row a screen (pass 0): rect in render-target pixels, the game's
    // threshold, and aurora's bloom options and racer light parts for it.
    static std::array<AuroraBloomCell, kMaxScreens> s_cells;
    const uint32_t cells = aurora_get_bloom_cells(s_cells.data(), static_cast<uint32_t>(s_cells.size()));
    std::fprintf(f, "section,index,x,y,width,height,threshold,soft_threshold,modern_blur,racer_mask,lightmap_mode,crisp\n");
    for (uint32_t i = 0; i < cells; ++i) {
        const AuroraBloomCell& c = s_cells[i];
        std::fprintf(f, "bloom_cell,%u,%d,%d,%d,%d,%.3f,%u,%u,%u,%u,%u\n", i, c.x, c.y, c.width, c.height, c.threshold,
                     c.softThreshold, c.modernBlur, c.racerMask, c.lightmapMode, c.crispLightmaps);
    }
    std::fclose(f);
    RT_LOGF("glitch", "%s: wrote %s (%s; %s; %zu frames, %zu events, %u presents, %u gfx events, %u bloom cells)%c", why,
            path.string().c_str(), r.what.c_str(), r.doing.c_str(), frames, events, presents, gfxEvents, cells, 10);
    if (!byHand) TrimSaves(dir);
}

// ---- Dark-frame detection ----
// Aurora measures every window's final picture in 12 x 12 patches (it arrives a frame or two after the present). Each
// player's screen, and the window as a whole, is dark when it falls below a fifth of its own running mean with two
// thirds of its patches (the window: five sixths) almost black. Going dark at once and coming back within 15 pictures and
// 300 ms is a flicker, and saved. Counted but not saved: the first 10 s, the fall wipe (the game's black blinds,
// GlitchGameNow::wiping), a fade (the picture was already sinking), a moment the game blanked the screen or drew no
// frame, and anything longer. Without the window probe the game's own picture is watched instead (8 pixel rows).
// MKW_GLITCH_DARK_FRAMES=0 turns the detection off.
enum Reason : uint32_t { kStartUp, kWipe, kFade, kBlanked, kLonger, kSpaced, kReasons };
constexpr const char* kReasonNames[kReasons] = {"start-up", "fall wipe", "fade", "game blanked or between scenes", "longer",
                                                "too soon after another"};
constexpr uint32_t kTargets = kMaxScreens + 1; // the whole window, then the screens

struct Run {
    uint32_t count = 0;      // dark pictures in a row so far
    uint64_t from = 0;
    bool sudden = false;     // the picture before was near normal
    float before = 1.0f;     // the last picture's brightness as a share of the running mean
    float lowest = 255.0f;
};
struct Watch {
    uint64_t checked = 0;    // samples up to here were looked at
    std::array<float, 144> mean{}; // running mean of each patch (0: not started)
    std::array<Run, kTargets> runs{};
    uint64_t wholeTo = 0;    // when the whole window last came back
    std::array<GlitchScreenPlace, kMaxScreens> places{};
    uint32_t screens = 0;
    bool half = false;       // the window shows its half of a two-display race
};
struct Detector {
    std::array<Watch, kDisplays> watches{};
    std::array<uint32_t, kReasons> counts{};
    uint32_t saved = 0;
    std::array<uint32_t, 3> savedOf{};     // by kind: window 1, window 2, screen
    std::array<double, 3> lastSaveMs{-1e9, -1e9, -1e9};
    uint32_t loggedTotal = 0;
    uint64_t lastDarkNanos = 0;            // the last flicker measured, saved or not
    std::string lastDark;
};
Detector& D() {
    static Detector* s_detector = new Detector();
    return *s_detector;
}

std::string NotSaved(const Detector& d) {
    std::string text;
    for (uint32_t i = 0; i < kReasons; ++i) {
        text += (i != 0 ? ", " : "") + std::string(kReasonNames[i]) + " " + std::to_string(d.counts[i]);
    }
    return text;
}

void StartSave(Recorder& r, const FrameRow& x, std::string kind, std::string what, uint64_t from, uint64_t to) {
    auto save = std::make_shared<Save>();
    save->frames = r.frames;
    save->frameCount = r.frameCount;
    save->events = r.events;
    save->eventCount = r.eventCount;
    save->atMs = NowMs(r);
    save->atNanos = Nanos(Clock::now());
    const auto wall = std::chrono::system_clock::now();
    save->clock = std::chrono::system_clock::to_time_t(wall);
    save->clockMs = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(wall.time_since_epoch()).count() % 1000);
    save->kind = std::move(kind);
    save->what = std::move(what);
    save->doing = Doing(r.game, x);
    save->notSaved = NotSaved(D());
    save->darkFrom = from;
    save->darkTo = to;
    std::thread([save] {
        // An event is seen as soon as it ends: a moment more for the pictures after it.
        if (save->darkTo > save->darkFrom && save->kind != "f7") std::this_thread::sleep_for(std::chrono::milliseconds(120));
        Write(*save);
    }).detach();
    ++r.dumps;
    char note[96];
    std::snprintf(note, sizeof(note), "%s (save %u)", save->kind.c_str(), r.dumps);
    AddEvent(r, note);
}

// Which screens were in the fall wipe between two times (with a margin: a picture is shown a little after its frame).
uint16_t WipingBetween(const Recorder& r, uint64_t from, uint64_t to) {
    const double a = (static_cast<double>(from) - static_cast<double>(r.startNanos)) / 1e6 - 250.0;
    const double b = (static_cast<double>(to) - static_cast<double>(r.startNanos)) / 1e6 + 100.0;
    uint16_t mask = 0;
    const size_t have = std::min<size_t>(r.frameCount, kFrames);
    for (size_t i = 0; i < have; ++i) {
        const FrameRow& x = r.frames[(r.frameCount - 1 - i) % kFrames];
        if (x.atMs < a) break;
        if (x.atMs <= b) mask |= x.wiping;
    }
    return mask;
}

// Whether the game blanked the screen or drew no frame around then.
bool BlankedBetween(uint64_t from, uint64_t to) {
    static std::array<AuroraPresentSample, 128> s_recent; // (game thread only)
    const uint32_t n = aurora_get_present_history(s_recent.data(), static_cast<uint32_t>(s_recent.size()));
    for (uint32_t i = 0; i < n; ++i) {
        const AuroraPresentSample& p = s_recent[i];
        if (p.presentedAtNanos + 20'000'000ull >= from && p.presentedAtNanos <= to + 20'000'000ull &&
            (p.viBlack != 0 || p.efbFallback != 0)) {
            return true;
        }
    }
    return false;
}

// Whether the game's own picture (before scaling, menus and overlay) went dark there too, or only the window. `screens`:
// those players' screens only (0: this window's whole part).
const char* InGamePicture(uint32_t display, uint16_t screens, uint64_t from, uint64_t to) {
    const Watch& w = D().watches[display];
    const auto level = [&](const AuroraPresentSample& p) {
        static constexpr std::array<float, 8> kRowAt{0.11f, 0.21f, 0.30f, 0.42f, 0.57f, 0.70f, 0.81f, 0.91f};
        uint32_t sum = 0, count = 0;
        for (uint32_t k = 0; k < 96; ++k) {
            const float px = (static_cast<float>(k % 12) + 0.5f) / 12.0f, py = kRowAt[k / 12];
            bool in = screens == 0;
            for (uint32_t s = 0; !in && s < w.screens; ++s) {
                const GlitchScreenPlace& c = w.places[s];
                const float x = c.display >= 0 ? 2.0f * px - static_cast<float>(c.display) : px; // (both halves in one picture)
                in = (screens >> s & 1u) != 0 && x >= c.x0 && x < c.x1 && py >= c.y0 && py < c.y1;
            }
            if (screens == 0 && w.half && (px >= 0.5f) != (display == 1)) in = false;
            if (in) sum += p.cells[k], ++count;
        }
        return count != 0 ? static_cast<float>(sum) / static_cast<float>(count) : -1.0f;
    };
    static std::array<AuroraPresentSample, 128> s_recent; // (game thread only)
    const uint32_t n = aurora_get_present_history(s_recent.data(), static_cast<uint32_t>(s_recent.size()));
    float low = 1e9f, high = -1.0f;
    for (uint32_t i = 0; i < n; ++i) {
        const AuroraPresentSample& p = s_recent[i];
        if (p.brightness < 0.0f) continue;
        // (the second display's picture is the one presented just before it)
        if (p.presentedAtNanos + (display == 1 ? 12'000'000ull : 0ull) >= from && p.presentedAtNanos < to + 1'000'000ull) {
            low = std::min(low, level(p));
        } else if (p.presentedAtNanos < from) {
            high = level(p);
        }
    }
    if (low > 1e8f || high < 0.0f) return "game's picture not measured";
    return low < 0.4f * high ? "the game's own picture was dark too" : "the game's own picture was fine";
}

void Finished(Recorder& r, const FrameRow& x, uint32_t display, bool whole, uint16_t screens, const Run& run, uint64_t to,
              float usual) {
    Detector& d = D();
    const double ms = static_cast<double>(to - run.from) / 1e6;
    const uint16_t wiping = WipingBetween(r, run.from, to);
    const uint32_t onDisplay = [&] {
        uint32_t mask = 0;
        const Watch& w = d.watches[display];
        for (uint32_t s = 0; s < w.screens; ++s) {
            if (w.places[s].display < 0 || w.places[s].display == static_cast<int8_t>(display)) mask |= 1u << s;
        }
        return mask;
    }();
    const uint32_t judged = whole ? onDisplay : screens;
    Reason reason = kReasons;
    if (run.from < r.startNanos + 10'000'000'000ull) reason = kStartUp;
    else if (judged != 0 && (wiping & judged) == judged) reason = kWipe;
    else if (BlankedBetween(run.from, to)) reason = kBlanked;
    else if (run.count > 15 || ms > 300.0) reason = kLonger;
    else if (!run.sudden) reason = kFade;
    if (reason != kReasons) {
        ++d.counts[reason];
        return;
    }
    std::string where = whole ? "whole window " + std::to_string(display + 1) : "screen";
    for (uint32_t s = 0; !whole && s < 12; ++s) {
        if ((screens >> s & 1u) != 0) where += " " + std::to_string(s + 1);
    }
    if (!whole) where += " (window " + std::to_string(display + 1) + ")";
    char text[160];
    std::snprintf(text, sizeof(text), "%s dark for %u picture(s), %.0f ms, brightness %.0f of %.0f, %s", where.c_str(), run.count,
                  ms, run.lowest, usual, InGamePicture(display, screens, run.from, to));
    AddEvent(r, text);
    d.lastDarkNanos = run.from;
    d.lastDark = text;
    // Three of a kind at once (20 s apart), then one after 5, 10, 20 and every 40 minutes, so the night's end is covered.
    const uint32_t kind = whole ? display : 2;
    const uint32_t n = d.savedOf[kind];
    const double gapMs = n == 0 ? 0.0 : n < 3 ? 20e3 : 300e3 * static_cast<double>(1u << std::min(n - 3, 3u));
    const double nowMs = NowMs(r);
    if (nowMs - d.lastSaveMs[kind] < gapMs) {
        ++d.counts[kSpaced];
        RT_LOGF("glitch", "flicker, not saved (too soon): %s; %s%c", text, Doing(r.game, x).c_str(), 10);
        return;
    }
    d.lastSaveMs[kind] = nowMs;
    ++d.savedOf[kind];
    ++d.saved;
    static constexpr const char* kKinds[] = {"window1", "window2", "screen"};
    StartSave(r, x, kKinds[kind], text, run.from, to);
}

// One measured picture: `rows` x 12 patches, row k centred at `rowAt(k)` of the height.
template <typename RowAt>
void Look(Recorder& r, const FrameRow& x, uint32_t display, uint64_t at, const uint8_t* cells, uint32_t rows, RowAt rowAt) {
    Watch& w = D().watches[display];
    const uint32_t patches = rows * 12;
    if (w.screens != r.game.screens) { // a race began or ended: the screens' runs start again
        w.screens = r.game.screens;
        for (uint32_t t = 1; t < kTargets; ++t) w.runs[t] = Run{};
        for (uint32_t s = 0; s < w.screens; ++s) w.places[s] = GlitchPlaceOfScreen(s, w.screens);
    }
    // Which screen each patch is in, and each target's sums.
    struct Sum { float now = 0.0f, mean = 0.0f; uint32_t all = 0, judged = 0, dark = 0; };
    std::array<Sum, kTargets> sums{};
    std::array<uint8_t, 144> owner{};
    for (uint32_t k = 0; k < patches; ++k) {
        const float px = (static_cast<float>(k % 12) + 0.5f) / 12.0f, py = rowAt(k / 12);
        for (uint32_t s = 0; s < w.screens; ++s) {
            const GlitchScreenPlace& p = w.places[s];
            if ((p.display < 0 || p.display == static_cast<int8_t>(display)) && px >= p.x0 && px < p.x1 && py >= p.y0 && py < p.y1) {
                owner[k] = static_cast<uint8_t>(s + 1);
                break;
            }
        }
        const auto add = [&](Sum& sum) {
            sum.now += cells[k];
            sum.mean += w.mean[k];
            ++sum.all;
            if (w.mean[k] > 16.0f) {
                ++sum.judged;
                sum.dark += static_cast<float>(cells[k]) < 0.05f * w.mean[k];
            }
        };
        add(sums[0]);
        if (owner[k] != 0) add(sums[owner[k]]);
    }
    std::array<bool, kTargets> dark{};
    uint16_t back = 0;
    Run first;
    float usual = 0.0f;
    const uint32_t targets = w.screens > 1 ? w.screens + 1 : 1; // one screen is the whole window
    for (uint32_t t = 0; t < targets; ++t) {
        const Sum& s = sums[t];
        if (s.all == 0) continue;
        const float now = s.now / static_cast<float>(s.all), mean = s.mean / static_cast<float>(s.all);
        Run& run = w.runs[t];
        dark[t] = mean > 16.0f && now < 0.2f * mean && s.judged * 2 >= s.all &&
                  (t == 0 ? s.dark * 6 >= s.judged * 5 : s.dark * 3 >= s.judged * 2);
        if (dark[t]) {
            if (run.count++ == 0) {
                run.from = at;
                run.sudden = run.before > 0.5f;
                run.lowest = now;
            }
            run.lowest = std::min(run.lowest, now);
            continue;
        }
        const Run done = run;
        run.count = 0;
        run.before = mean > 1.0f ? now / mean : 1.0f;
        if (done.count == 0) continue;
        if (t == 0) {
            w.wholeTo = at;
            Finished(r, x, display, true, 0, done, at, mean);
        } else if (done.from > w.wholeTo && !dark[0]) { // (otherwise it was part of the whole window's)
            if (back == 0) first = done, usual = mean;
            back |= static_cast<uint16_t>(1u << (t - 1));
        }
    }
    if (back != 0) Finished(r, x, display, false, back, first, at, usual);
    for (uint32_t k = 0; k < patches; ++k) {
        if (dark[0] || (owner[k] != 0 && dark[owner[k]])) continue; // a dark screen doesn't become its own normal
        const float value = static_cast<float>(cells[k]);
        w.mean[k] = w.mean[k] <= 0.0f ? value : w.mean[k] * 0.95f + value * 0.05f;
    }
}

void CheckDarkFrames(Recorder& r, const FrameRow& x) {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_GLITCH_DARK_FRAMES");
        return v == nullptr || v[0] != '0';
    }();
    if (!s_on) {
        return;
    }
    const uint64_t now = Nanos(Clock::now());
    bool windows = false;
    for (uint32_t d = 0; d < kDisplays; ++d) {
        std::array<AuroraWindowSample, 24> recent;
        const uint32_t count = aurora_get_window_history(d, recent.data(), static_cast<uint32_t>(recent.size()));
        windows = windows || count != 0;
        for (uint32_t i = 0; i < count; ++i) {
            const AuroraWindowSample& p = recent[i];
            if (p.atNanos <= D().watches[d].checked) continue;
            if (p.brightness < 0.0f && now < p.atNanos + 200'000'000ull) break; // still on its way
            D().watches[d].checked = p.atNanos;
            if (p.brightness < 0.0f) continue;
            D().watches[d].half = p.half != 0;
            Look(r, x, d, p.atNanos, p.cells, 12, [](uint32_t row) { return (static_cast<float>(row) + 0.5f) / 12.0f; });
        }
    }
    if (!windows) { // the window probe is off or can't read this system's windows
        std::array<AuroraPresentSample, 24> recent;
        const uint32_t count = aurora_get_present_history(recent.data(), static_cast<uint32_t>(recent.size()));
        for (uint32_t i = 0; i < count; ++i) {
            const AuroraPresentSample& p = recent[i];
            if (p.presentedAtNanos <= D().watches[0].checked) continue;
            if (p.brightness < 0.0f && now < p.presentedAtNanos + 200'000'000ull) break;
            D().watches[0].checked = p.presentedAtNanos;
            if (p.brightness < 0.0f) continue;
            constexpr std::array<float, 8> kRowAt{0.11f, 0.21f, 0.30f, 0.42f, 0.57f, 0.70f, 0.81f, 0.91f};
            Look(r, x, 0, p.presentedAtNanos, p.cells, 8, [&](uint32_t row) { return kRowAt[row]; });
        }
    }
}

// One log line when a race ends, if anything was counted since the last one.
void LogCounts(bool raceEnded) {
    Detector& d = D();
    uint32_t total = d.saved;
    for (const uint32_t n : d.counts) total += n;
    if (raceEnded && total != d.loggedTotal) {
        d.loggedTotal = total;
        RT_LOGF("glitch", "dark moments so far: %u saved; not saved: %s%c", d.saved, NotSaved(d).c_str(), 10);
    }
}

void PlayerSawIt(Recorder& r, const FrameRow& x) {
    const Detector& d = D();
    const uint64_t now = Nanos(Clock::now());
    std::string what = "the player saw it now; ";
    uint64_t from = 0, to = 0;
    if (d.lastDarkNanos != 0 && now - d.lastDarkNanos < 10'000'000'000ull) {
        char ago[48];
        std::snprintf(ago, sizeof(ago), "%.1f s before: ", static_cast<double>(now - d.lastDarkNanos) / 1e9);
        what += ago + d.lastDark;
        from = d.lastDarkNanos;
        to = from + 300'000'000ull;
    } else {
        what += "nothing dark was measured in the 10 s before";
    }
    if (now - from > 1'000'000'000ull) from = to = 0; // its pictures have left memory: show the last second instead
    RT_LOGF("glitch", "F7: %s; %s%c", what.c_str(), Doing(r.game, x).c_str(), 10);
    StartSave(r, x, "f7", what, from, to);
}
} // namespace

// Any thread's rare notes would need a lock; these come from the game thread only (level switches, scene
// changes), as do the frames.
void GlitchRecorderEvent(const char* format, ...) {
    if (!Enabled()) {
        return;
    }
    char text[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    AddEvent(R(), text);
}

// vi.cpp, once per drawn game frame (the paced present path), before the frame is handed to aurora.
void GlitchRecorderFrame(float workMs, float slackMs, uint32_t retracesElapsed, bool missed) {
    if (!Enabled()) {
        return;
    }
    Recorder& r = R();
    const auto now = Clock::now();
    FrameRow& x = r.frames[r.frameCount++ % kFrames];
    x = {};
    x.atMs = std::chrono::duration<double, std::milli>(now - r.start).count();
    x.intervalMs = r.lastFrame == Clock::time_point{}
                       ? 0.0f
                       : std::chrono::duration<float, std::milli>(now - r.lastFrame).count();
    r.lastFrame = now;
    x.workMs = workMs;
    x.endFrameMs = r.lastEndFrameMs;
    x.slackMs = slackMs;
    x.retracesElapsed = static_cast<uint8_t>(retracesElapsed > 255 ? 255 : retracesElapsed);
    x.retracesPerFrame = static_cast<uint8_t>(GameRetracesPerFrame());
    x.missed = missed ? 1 : 0;
    x.inRace = FrameRateInRace() ? 1 : 0;
    x.eightViewInRace = g_inRaceScene ? 1 : 0;
    x.level = LevelCode(SplitScreenFrameRateLabel(), x.levelAuto);
    x.interpolationFps = static_cast<uint16_t>(aurora_get_frame_interpolation_fps());
    x.msaa = static_cast<uint8_t>(aurora_get_msaa());
    if (const AuroraStats* stats = aurora_get_stats()) {
        x.presented = stats->presentedFrameCount;
        x.generated = stats->interpolatedFrameCount;
        x.drawCalls = stats->drawCallCount;
        x.uniformBytes = stats->lastUniformSize;
        x.longestMapMs = static_cast<float>(stats->longestMapUs) / 1000.0f;
        x.longestWaitMs = static_cast<float>(stats->longestProducerWaitUs) / 1000.0f;
        x.videoUsedMiB = stats->videoMemoryUsageMiB;
        x.videoBudgetMiB = stats->videoMemoryBudgetMiB;
        x.systemUsedMiB = stats->systemMemoryUsageMiB;
        x.systemBudgetMiB = stats->systemMemoryBudgetMiB;
    }
    r.game = GlitchGameState();
    x.wiping = r.game.wiping;
    x.queuedPipelines = aurora_get_queued_pipeline_count();
    x.skippedDraws = aurora_get_skipped_draw_count();
    x.skippedSlots = aurora_get_skipped_interpolation_slots();
    AuroraFrameInterpolationDiagnostics d{};
    aurora_get_frame_interpolation_diagnostics(&d);
    x.lateSealDrops = d.lateSealDrops;
    x.slotReductions = d.slotReductions;

    // Changes worth a line of their own.
    if (x.msaa != r.lastMsaa) {
        if (r.lastMsaa != 0) {
            GlitchRecorderEvent("MSAA %u -> %u (render targets made again)", r.lastMsaa, x.msaa);
        }
        r.lastMsaa = x.msaa;
    }
    if (x.interpolationFps != r.lastInterpolation) {
        if (r.lastInterpolation != 0xFFFF) {
            GlitchRecorderEvent("interpolation target %u -> %u (in race %u, game draws every %u retraces)",
                                r.lastInterpolation, x.interpolationFps, x.inRace, x.retracesPerFrame);
        }
        r.lastInterpolation = x.interpolationFps;
    }
    if (x.inRace != r.lastInRace) {
        if (r.lastInRace != 0xFF) {
            GlitchRecorderEvent("race scene check: %s", x.inRace ? "in a race" : "not in a race (menu rule: no interpolation)");
        }
        r.lastInRace = x.inRace;
        LogCounts(x.inRace == 0);
    }
    if (x.retracesPerFrame != r.lastRetraces) {
        if (r.lastRetraces != 0) {
            GlitchRecorderEvent("game draws every %u retrace(s) (was %u)", x.retracesPerFrame, r.lastRetraces);
        }
        r.lastRetraces = x.retracesPerFrame;
    }

    CheckDarkFrames(r, x);
    // The recorder's own cost on the game thread, once.
    static double s_ownUs = 0.0;
    s_ownUs += std::chrono::duration<double, std::micro>(Clock::now() - now).count();
    if (r.frameCount == 3600) {
        RT_LOGF("glitch", "the recorder takes %.1f us a frame on the game thread (3600 frames)%c", s_ownUs / 3600.0, 10);
    }

    // F7, on its press (read here so no other file needs a key handler).
    int keys = 0;
    const bool* state = SDL_GetKeyboardState(&keys);
    const bool down = state != nullptr && keys > SDL_SCANCODE_F7 && state[SDL_SCANCODE_F7];
    if (down && !r.keyDown) {
        PlayerSawIt(r, x);
    }
    r.keyDown = down;
    // MKW_GLITCH_RECORDER=<frame> (testing, where no key can be pressed): one dump at that drawn frame.
    static const size_t s_testFrame = [] {
        const char* v = EnvSwitches::Get("MKW_GLITCH_RECORDER");
        return v != nullptr ? static_cast<size_t>(std::strtoul(v, nullptr, 10)) : size_t{0};
    }();
    if (s_testFrame > 1 && r.frameCount == s_testFrame) {
        PlayerSawIt(r, x);
    }
}

// vi.cpp: how long handing the frame to aurora took (shown on the next frame's row).
void GlitchRecorderEndFrame(float endFrameMs) {
    if (Enabled()) {
        R().lastEndFrameMs = endFrameMs;
    }
}
