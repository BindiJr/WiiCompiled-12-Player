// Deterministic random seeds for replay work (docs/8-player/29-race-replays.md).
//
// The game's Random class seeds itself from the CPU time base when it is built or reset without a seed
// (Random::__ct, Random::Reset). GameScene::enter resets one such generator at every race start, so two
// runs of the same race with the same inputs still take different random branches (the CPU racers
// diverged within a second in the Dec 2, 2026 trace test). With MKW_RACE_DETERMINISTIC=1, those seeds
// come from a counter instead: the n-th time-seeded generator since boot always gets the same seed.
// The game's own code still runs; only the clock reading it seeds from is replaced.

#include "abi_bridge.h"
#include "hle/input/pad_hle.h"
#include "env_switches.h"
#include "guest_abi/guest_region.h"
#include "guest_flat_memory.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "mkw/guest_addresses.h"
#include "mkw/guest_types.h"
#include "race_recorder.h"
#include "runtime_config.h"
#include "runtime_log.h"
#include "system_bridge.h"

#include "cup_twist.h"
#include "gx_guest_write.h"
#include "music_log.h"
#include "net/race_link_files.h"
#include "net/race_link_socket.h"
#include "race_link_night.h"
#include "race_link_plan.h"
#include "race_link_address.h"

void EightViewSetDriverRandom(uint64_t state); // eight_view/race_input.part.h
#include "race_rollback_sound.h"

#include <dolphin/pad.h>

#include <map>
#include <memory>
#include <set>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <ctime>
#include <random>
#include <string>
#include <tuple>
#include <unordered_map>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
extern "C" IMAGE_DOS_HEADER __ImageBase; // (race_rollback.part.h reads our data section)
#endif

namespace {

// Two linked games have agreed on a race: its seeds and where the counters below begin (race_link.part.h).
struct AgreedSeeds {
    bool on = false;
    uint32_t seed1 = 0, seed2 = 0, count = 0;
};
AgreedSeeds s_agreed;
uint32_t s_seatsHere = 0xFFF; // the racers whose controllers are on this PC

bool Deterministic() {
    static const bool on = [] {
        const char* text = EnvSwitches::Get("MKW_RACE_DETERMINISTIC");
        return text != nullptr && text[0] != '\0' && text[0] != '0';
    }();
    return on || s_agreed.on;
}

// Writes the seed the way the game does: the low words of the state (+12) and of the seed (+20),
// 28 bits, high words zero.
uint32_t s_seedCount = 0; // time-seeded generators reseeded since boot (stored in race files)

void Reseed(uint32_t random, const char* what) {
    uint32_t& s_count = s_seedCount;
    ++s_count;
    const uint32_t seed = (s_count * 0x2545F491u + 0x9E3779B9u) & 0x0FFFFFFFu;
    const mkw::Random r(random);
    r.StateHigh().Set(0);
    r.StateLow().Set(seed);
    r.SeedHigh().Set(0);
    r.SeedLow().Set(seed);
    if (s_count <= 64) {
        RT_LOGF("determinism", "%s #%u at 0x%08X seeded 0x%07X%c", what, s_count, random, seed, 10);
    }
}

// For MKW_RACE_STATE_TRACE (below): every time-seeded generator, named by who made it (the return
// address of its Random::__ct call) and how many that caller had made before, so the same generator
// has the same name in two runs even when one run allocates more (8-view's extra objects shift
// addresses and the seed counter's order).
struct TracedRandom {
    uint32_t address = 0;
    uint32_t caller = 0;
    uint32_t ordinal = 0;
    uint32_t high = 0, low = 0; // state at the last trace line
    bool fresh = true;          // not yet in a trace line
    uint32_t seedIndex = 0;     // MKW_RACE_DETERMINISTIC's counter when it was (re)seeded: its seed's number
    uint32_t seedLow = 0;       // its state right after seeding
};
std::vector<TracedRandom>& TracedRandoms() {
    static auto& list = *new std::vector<TracedRandom>;
    return list;
}
bool StateTraceOn() {
    static const bool on = [] {
        const char* path = EnvSwitches::Get("MKW_RACE_STATE_TRACE");
        return path != nullptr && path[0] != 0;
    }();
    return on;
}
void TraceRandom(uint32_t random, uint32_t caller, bool constructed) {
    if (!StateTraceOn()) {
        return;
    }
    auto& list = TracedRandoms();
    for (TracedRandom& t : list) {
        if (t.address == random) {
            if (constructed) { // a new generator where an old one was: a new name
                break;
            }
            t.fresh = true; // reseeded (Random::Reset): shown again
            t.seedIndex = s_seedCount;
            t.seedLow = mkw::Random(random).StateLow().Get();
            return;
        }
    }
    static auto& ordinals = *new std::unordered_map<uint32_t, uint32_t>;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const TracedRandom& t) { return t.address == random; }),
               list.end());
    TracedRandom added{random, caller, ordinals[caller]++};
    added.seedIndex = s_seedCount;
    added.seedLow = mkw::Random(random).StateLow().Get();
    list.push_back(added);
}

} // namespace

// Random::__ct (no seed): seeds from the time base.
extern "C" void Random_Ct_80555464(CpuContext* ctx) {
    const uint32_t random = ctx->gpr[3];
    const uint32_t caller = ctx->lr;
    MKW_GUEST_FUNC(80555464)(ctx);
    if (Deterministic()) {
        Reseed(random, "Random::__ct");
    }
    TraceRandom(random, caller, true);
    race_recorder::RandomSeeded(random, caller, true);
}
REGISTER_NATIVE_FUNCTION_AS(0x80555464, Random_Ct_80555464, "Random_Ct_80555464");

// Random::Reset: seeds again from the time base (GameScene::enter, every race start).
extern "C" void Random_Reset_805554d0(CpuContext* ctx) {
    const uint32_t random = ctx->gpr[3];
    const uint32_t caller = ctx->lr;
    MKW_GUEST_FUNC(805554D0)(ctx);
    if (Deterministic()) {
        Reseed(random, "Random::Reset");
    }
    TraceRandom(random, caller, false);
    race_recorder::RandomSeeded(random, caller, false);
}
REGISTER_NATIVE_FUNCTION_AS(0x805554D0, Random_Reset_805554d0, "Random_Reset_805554d0");

// The race timer's own generator (the Random inside RaceTimerMgr, +40; its draws jitter the race clock's
// milliseconds every tick). RaceTimerMgrBase::Reset and RaceTimerMgr::Reset seed it straight from the time
// base (an inlined OS::GetTick, not Random::Reset), so the two hooks above never saw it: it came out
// different in every configuration even with MKW_RACE_DETERMINISTIC=1 (Launcher/Test-SimDiff.ps1, Dec 7,
// 2026: generator 8052DE88.0 differed between 8-view on and off from tick 0). Its seed now comes from a
// counter of timer resets, separate from s_seedCount so the seeds of every other generator, and so old
// race files, stay as they were.
namespace {
uint32_t s_resets = 0;
void ReseedRaceTimer(uint32_t timer) {
    if (!Deterministic() || !mkw::IsGuestPointer(timer)) {
        return;
    }
    ++s_resets;
    const uint32_t seed = (s_resets * 0x2545F491u + 0x7F4A7C15u) & 0x0FFFFFFFu;
    const mkw::Random r(timer + 40);
    r.StateHigh().Set(0);
    r.StateLow().Set(seed);
    r.SeedHigh().Set(0);
    r.SeedLow().Set(seed);
}
} // namespace

extern "C" void RaceTimerMgrBase_Reset_80532d44(CpuContext* ctx) {
    const uint32_t timer = ctx->gpr[3];
    MKW_GUEST_NEXT(80532D44)(ctx);
    ReseedRaceTimer(timer);
    if (mkw::IsGuestPointer(timer)) {
        race_recorder::TimerSeeded(timer + 40);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80532D44, RaceTimerMgrBase_Reset_80532d44, "RaceTimerMgrBase_Reset_80532d44");

extern "C" void RaceTimerMgr_Reset_80535864(CpuContext* ctx) {
    const uint32_t timer = ctx->gpr[3];
    MKW_GUEST_NEXT(80535864)(ctx);
    ReseedRaceTimer(timer);
    if (mkw::IsGuestPointer(timer)) {
        race_recorder::TimerSeeded(timer + 40);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80535864, RaceTimerMgr_Reset_80535864, "RaceTimerMgr_Reset_80535864");

// Recording and playing back the human racers' inputs (docs/8-player/29-race-replays.md).
//
// The boundary is the one the game's own ghosts use: each racer's controller holder (RaceinfoPlayer
// +72) holds the frame's race input state at +0x28 (a vtable, then 20 bytes: buttons, raw buttons, the
// stick, the raw stick, trick, raw trick, flags). After Input::Manager::Update (players 5-8's holders
// included, eight_view_mode.cpp), MKW_RACE_RECORD=<file> saves that state for every racer driven by a
// real controller holder; MKW_RACE_PLAY=<file> writes the saved state back on the same input tick, so
// the karts read the recorded inputs and the race runs again (CPUs, items and physics re-simulated,
// which needs MKW_RACE_DETERMINISTIC=1).
//
// The race file (v3, little-endian): "MKWRACE3" (v2 files, "MKWRACE2", load too), then blocks, each a
// u8 type and its body:
//   1 race:   u32 race, u32 seed counter (MKW_RACE_DETERMINISTIC's), u32 scenario size, the race's
//             Racedata scenario (Racedata +0x20: every racer's character, vehicle, type, team, the
//             course, mode, CC, laps, seeds), as it was when the race started.
//   2 input:  u32 race, u32 tick, u8 stage, u8 racer, 20 bytes of input state.
//   3 humans: u32 race, u32 tick, u32 mask: the racers driven by a real controller holder from this
//             tick on (written at tick 0 and whenever it changes). v3.
//   4 solo:   u32 race, u8 solo testing, u8 solo player (as in effect when the race started). v3.
// A tick is one Input::Manager::Update from the race's start (stage 0), so loading time does not
// matter. Playback checks each race's scenario against the recorded one and logs any difference.
//
// Who is human is not only in the scenario: players 5-8 drive with a pad only when one is connected
// (eight_view/pads.part.h), and solo testing hands players 2-8 to the CPU. So a recording played back
// with other pads connected used to change who drives, and the replay drifted with no error
// (docs/8-player/44-technical-audit.md D4). Now, on playback, players 5-8's "pad there" follows the
// recorded mask (RaceReplayPadThere, called from race_input.part.h) whatever is connected, and a
// difference that can't be forced (players 1-4, solo testing) is logged once per race.
namespace {

// The race scenario is copied whole into the race file: from Racedata +0x20 up to the menu scenario.
constexpr uint32_t kScenarioSize = mkw::Racedata::kMenuScenarioOffset - mkw::Racedata::kRaceScenarioOffset;
constexpr uint32_t kScenarioCompared = mkw::RaceScenario::kSettingsOffset + 0x34; // racers and settings (not the ghost pointers after)
constexpr uint32_t kStateBytes = mkw::input::RaceInputState::kDataSize;
constexpr uint32_t kMaxRacers = mkw::kRacerCount;
// The race's racers: Raceinfo's list has one entry each (race scenario +0x4, u8) and past them is the next heap block.
uint32_t RaceRacers() {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    return racedata.Valid() ? std::min<uint32_t>(Memory::Read8(racedata.Race().Address() + 4), kMaxRacers) : 0u;
}

std::array<uint8_t, kStateBytes> ReadInput(const mkw::input::RaceInputState& state) {
    std::array<uint8_t, kStateBytes> s{};
    for (uint32_t b = 0; b < kStateBytes; ++b) {
        s[b] = Memory::Read8(state.Data() + b);
    }
    return s;
}
void WriteInput(const mkw::input::RaceInputState& state, const std::array<uint8_t, kStateBytes>& s) {
    for (uint32_t b = 0; b < kStateBytes; ++b) {
        Memory::Write8(state.Data() + b, s[b]);
    }
}
// The racer's current input state, when its kart reads a real controller holder (not a CPU's or a ghost's).
mkw::input::RaceInputState HumanInput(const mkw::Raceinfo& raceinfo, uint32_t racer, uint32_t realHolderVtable) {
    const mkw::input::ControllerHolder holder(raceinfo.Player(racer).ControllerHolder().Get());
    if (!holder || holder.Vtable().Get() != realHolderVtable) {
        return mkw::input::RaceInputState();
    }
    return holder.CurrentInput();
}
constexpr char kMagic[8] = {'M', 'K', 'W', 'R', 'A', 'C', 'E', '3'};
constexpr char kMagicV2[8] = {'M', 'K', 'W', 'R', 'A', 'C', 'E', '2'};
constexpr uint8_t kBlockRace = 1;
constexpr uint8_t kBlockInput = 2;
constexpr uint8_t kBlockHumans = 3;
constexpr uint8_t kBlockSolo = 4;

uint64_t Key(uint32_t race, uint32_t tick, uint32_t racer) {
    return (static_cast<uint64_t>(race) << 40) | (static_cast<uint64_t>(tick & 0xFFFFFFFF) << 8) | (racer & 0xFF);
}

struct RecordedRace {
    uint32_t seedCounter = 0;
    std::vector<uint8_t> scenario;
    std::vector<std::pair<uint32_t, uint32_t>> humans; // (tick, mask), in tick order (v3)
    int32_t soloTesting = -1;                           // -1: not recorded (v2)
    int32_t soloPlayer = 0;
};

struct InputTape {
    bool loaded = false;
    std::FILE* out = nullptr;
    std::unordered_map<uint64_t, std::array<uint8_t, kStateBytes>> play;
    std::unordered_map<uint32_t, RecordedRace> races;
    int32_t race = -1;
    int32_t lastStage = -1;
    uint32_t tick = 0;
    uint32_t recorded = 0, played = 0, missing = 0;
    int32_t loggedRace = -1;
    uint32_t humansWritten = 0xFFFFFFFFu; // recording: the mask last written this race
    int32_t humansDifferLogged = -1;      // playback: the race whose human mask difference was logged
};

template <typename T>
bool ReadValue(std::FILE* in, T& value) {
    return std::fread(&value, sizeof(T), 1, in) == 1;
}
template <typename T>
void WriteValue(std::FILE* out, const T& value) {
    std::fwrite(&value, sizeof(T), 1, out);
}

void LoadTape(InputTape& t, const char* path) {
    std::FILE* in = std::fopen(path, "rb");
    if (in == nullptr) {
        RT_LOGF("race-inputs", "cannot open %s%c", path, 10);
        return;
    }
    char magic[8] = {};
    if (std::fread(magic, 1, sizeof(magic), in) != sizeof(magic) ||
        (std::memcmp(magic, kMagic, 8) != 0 && std::memcmp(magic, kMagicV2, 8) != 0)) {
        RT_LOGF("race-inputs", "%s is not a race file (v2 or v3)%c", path, 10);
        std::fclose(in);
        return;
    }
    uint8_t type = 0;
    while (ReadValue(in, type)) {
        if (type == kBlockRace) {
            uint32_t race = 0, counter = 0, size = 0;
            if (!ReadValue(in, race) || !ReadValue(in, counter) || !ReadValue(in, size) || size > 0x10000) {
                break;
            }
            RecordedRace& r = t.races[race];
            r.seedCounter = counter;
            r.scenario.resize(size);
            if (std::fread(r.scenario.data(), 1, size, in) != size) {
                break;
            }
        } else if (type == kBlockInput) {
            uint32_t race = 0, tick = 0;
            uint8_t stage = 0, racer = 0;
            std::array<uint8_t, kStateBytes> s{};
            if (!ReadValue(in, race) || !ReadValue(in, tick) || !ReadValue(in, stage) || !ReadValue(in, racer) ||
                std::fread(s.data(), 1, kStateBytes, in) != kStateBytes) {
                break;
            }
            t.play[Key(race, tick, racer)] = s;
        } else if (type == kBlockHumans) {
            uint32_t race = 0, tick = 0, mask = 0;
            if (!ReadValue(in, race) || !ReadValue(in, tick) || !ReadValue(in, mask)) {
                break;
            }
            t.races[race].humans.emplace_back(tick, mask);
        } else if (type == kBlockSolo) {
            uint32_t race = 0;
            uint8_t testing = 0, player = 0;
            if (!ReadValue(in, race) || !ReadValue(in, testing) || !ReadValue(in, player)) {
                break;
            }
            t.races[race].soloTesting = testing;
            t.races[race].soloPlayer = player;
        } else {
            RT_LOGF("race-inputs", "%s: unknown block %u, stopped reading%c", path, type, 10);
            break;
        }
    }
    std::fclose(in);
    t.loaded = true;
    RT_LOGF("race-inputs", "playing back %zu racer-ticks of %zu race(s) from %s%c", t.play.size(), t.races.size(), path, 10);
}

InputTape& Tape() {
    static InputTape tape = [] {
        InputTape t;
        if (const char* path = EnvSwitches::Get("MKW_RACE_RECORD"); path != nullptr && path[0] != 0) {
            t.out = std::fopen(path, "wb");
            if (t.out != nullptr) {
                std::fwrite(kMagic, 1, sizeof(kMagic), t.out);
            }
            RT_LOGF("race-inputs", "recording racers' inputs to %s%s%c", path, t.out != nullptr ? "" : " (cannot open)", 10);
        }
        if (const char* path = EnvSwitches::Get("MKW_RACE_PLAY"); path != nullptr && path[0] != 0) {
            LoadTape(t, path);
        }
        return t;
    }();
    return tape;
}

// A race started: write its scenario (recording), or compare it with the recorded one (playback).

// The recorded human mask in effect at a tick of a recorded race (0xFFFFFFFF: none recorded, v2).
uint32_t RecordedHumans(const RecordedRace& r, uint32_t tick, bool sticky) {
    if (r.humans.empty()) {
        return 0xFFFFFFFFu;
    }
    uint32_t mask = 0;
    for (const auto& [from, m] : r.humans) {
        if (from > tick) {
            break;
        }
        mask = sticky ? (mask | m) : m;
    }
    return mask;
}

void StartRace(InputTape& tape) {
    const mkw::RaceScenario raceScenario = mkw::Racedata::Get().Race();
    std::vector<uint8_t> scenario(kScenarioSize);
    for (uint32_t b = 0; raceScenario && b < kScenarioSize; ++b) {
        scenario[b] = Memory::Read8(raceScenario.Address() + b);
    }
    const uint32_t race = static_cast<uint32_t>(tape.race);
    if (tape.out != nullptr) {
        WriteValue(tape.out, kBlockRace);
        WriteValue(tape.out, race);
        WriteValue(tape.out, s_seedCount);
        WriteValue(tape.out, kScenarioSize);
        std::fwrite(scenario.data(), 1, scenario.size(), tape.out);
        WriteValue(tape.out, kBlockSolo);
        WriteValue(tape.out, race);
        WriteValue(tape.out, static_cast<uint8_t>(PAD_HLE_SoloTesting() ? 1 : 0));
        WriteValue(tape.out, static_cast<uint8_t>(PAD_HLE_SoloPlayer()));
        std::fflush(tape.out);
        tape.humansWritten = 0xFFFFFFFFu;
    }
    if (tape.loaded) {
        const auto it = tape.races.find(race);
        if (it == tape.races.end()) {
            RT_LOGF("race-inputs", "race %u: not in the race file%c", race, 10);
            return;
        }
        const std::vector<uint8_t>& want = it->second.scenario;
        uint32_t differ = 0, first = 0;
        for (uint32_t b = 0; b < kScenarioCompared && b < want.size(); ++b) {
            if (want[b] != scenario[b]) {
                if (differ++ == 0) {
                    first = b;
                }
            }
        }
        RT_LOGF("race-inputs", "race %u: scenario %s (%u byte(s) differ, first at +0x%X); seed counter %u, recorded %u%c",
                race, differ == 0 ? "matches the recording" : "DIFFERS from the recording", differ, first, s_seedCount,
                it->second.seedCounter, 10);
        const bool solo = PAD_HLE_SoloTesting();
        const int32_t soloPlayer = PAD_HLE_SoloPlayer();
        if (it->second.soloTesting >= 0 &&
            (solo != (it->second.soloTesting != 0) || (solo && soloPlayer != it->second.soloPlayer))) {
            RT_LOGF("race-inputs", "race %u: solo testing DIFFERS from the recording (now %s, player %d; recorded %s, "
                    "player %d): set MKW_SOLO_TESTING / MKW_SOLO_PLAYER to match%c", race, solo ? "on" : "off",
                    soloPlayer, it->second.soloTesting != 0 ? "on" : "off", it->second.soloPlayer, 10);
        }
    }
}

} // namespace

// MKW_RACE_MEMDIFF=1 (research for live replays, docs/8-player/29): which guest memory one second and ten
// seconds of racing change. Copies all of MEM1 and MEM2 ten seconds into the race, then logs the changed
// 4 KB pages, merged into ranges (gaps under 64 KB joined), 1 s and 10 s later.
namespace {

struct MemDiffProbe {
    std::vector<uint8_t> mem1, mem2;
    int32_t stage2Ticks = -1;
    bool done = false;
};

void LogChangedRanges(const std::vector<uint8_t>& before, uint32_t base, size_t size, const char* name, uint32_t seconds) {
    const uint8_t* now = Memory::GetPointer(base, size);
    if (now == nullptr) {
        return;
    }
    constexpr size_t kPage = 4096;
    constexpr size_t kJoin = 16; // pages
    size_t changed = 0;
    std::vector<std::pair<size_t, size_t>> ranges; // first page, last page
    for (size_t page = 0; page < size / kPage; ++page) {
        if (std::memcmp(before.data() + page * kPage, now + page * kPage, kPage) == 0) {
            continue;
        }
        ++changed;
        if (!ranges.empty() && page - ranges.back().second <= kJoin) {
            ranges.back().second = page;
        } else {
            ranges.emplace_back(page, page);
        }
    }
    RT_LOGF("race-memdiff", "%u s: %s %zu of %zu pages changed (%zu KB) in %zu ranges%c", seconds, name, changed,
            size / kPage, changed * 4, ranges.size(), 10);
    for (const auto& r : ranges) {
        size_t inRange = 0;
        for (size_t page = r.first; page <= r.second; ++page) {
            inRange += std::memcmp(before.data() + page * kPage, now + page * kPage, kPage) != 0 ? 1 : 0;
        }
        RT_LOGF("race-memdiff", "  0x%08X-0x%08X %6zu KB span, %5zu KB changed%c",
                base + static_cast<uint32_t>(r.first * kPage), base + static_cast<uint32_t>((r.second + 1) * kPage),
                (r.second - r.first + 1) * 4, inRange * 4, 10);
    }
}

void RunMemDiffProbe(int32_t stage) {
    static const bool on = EnvSwitches::Get("MKW_RACE_MEMDIFF") != nullptr;
    static MemDiffProbe probe;
    if (!on || probe.done) {
        return;
    }
    probe.stage2Ticks = stage == 2 ? probe.stage2Ticks + 1 : -1;
    if (probe.stage2Ticks == 600) {
        const uint8_t* m1 = Memory::GetPointer(Memory::kMem1CachedBase, Memory::kMem1Size);
        const uint8_t* m2 = Memory::GetPointer(Memory::kMem2CachedBase, Memory::kMem2Size);
        if (m1 == nullptr || m2 == nullptr) {
            RT_LOGF("race-memdiff", "no host view of guest memory%c", 10);
            probe.done = true;
            return;
        }
        probe.mem1.assign(m1, m1 + Memory::kMem1Size);
        probe.mem2.assign(m2, m2 + Memory::kMem2Size);
        RT_LOGF("race-memdiff", "baseline copied 10 s into the race%c", 10);
    } else if (probe.stage2Ticks == 660 || probe.stage2Ticks == 1200) {
        const uint32_t seconds = probe.stage2Ticks == 660 ? 1u : 10u;
        LogChangedRanges(probe.mem1, Memory::kMem1CachedBase, Memory::kMem1Size, "MEM1", seconds);
        LogChangedRanges(probe.mem2, Memory::kMem2CachedBase, Memory::kMem2Size, "MEM2", seconds);
        if (seconds == 10) {
            probe.done = true;
            probe.mem1 = {};
            probe.mem2 = {};
        }
    }
}

} // namespace

// MKW_RACE_REWIND=all|heaps (research for live replays, docs/8-player/29): can a race go back in time and
// re-run? 10 s into the race the whole of guest memory is copied; at 20 s every page that changed since is
// copied back (except the OS's low memory, every guest thread's OSThread and stack, and with "heaps" also
// the program's static data), the input tick goes back to the snapshot's, and the human racers' inputs of
// those 10 s are played back from memory. If the race state is all in what was restored, seconds 21-30 of
// MKW_RACE_TRACE repeat seconds 11-20 exactly, and the race then carries on live.
namespace {


struct Rewind {
    int mode = 0; // 0 off, 1 all, 2 heaps
    std::vector<uint8_t> mem1, mem2;
    std::unordered_map<uint64_t, std::array<uint8_t, kStateBytes>> inputs; // (race, tick, racer)
    int32_t stage2Ticks = -1;
    uint32_t snapshotTick = 0;
    uint32_t replayUntil = 0; // play inputs from memory up to this tick (after a rewind)
    bool rewound = false;
};

Rewind& RewindState() {
    static Rewind r = [] {
        Rewind x;
        if (const char* text = EnvSwitches::Get("MKW_RACE_REWIND"); text != nullptr) {
            x.mode = std::strcmp(text, "heaps") == 0 ? 2 : 1;
        }
        return x;
    }();
    return r;
}

// Guest ranges the rewind must not touch: [begin, end).
std::vector<std::pair<uint32_t, uint32_t>> ExcludedRanges(int mode) {
    std::vector<std::pair<uint32_t, uint32_t>> out;
    out.emplace_back(MKW_ADDR(kOsLowMemory), MKW_ADDR(kOsGlobalsEnd)); // OS low memory and globals
    if (mode == 2) {
        out.emplace_back(MKW_ADDR(kOsGlobalsEnd), Memory::Read32(MKW_ADDR(kOsArenaLow))); // the program's static data
    }
    mkw::os::Thread thread = mkw::os::Thread::First();
    for (int guard = 0; thread && guard < 64; ++guard) {
        out.emplace_back(thread.Address(), thread.Address() + mkw::os::Thread::kSize);
        const uint32_t top = thread.StackTop().Get();
        const uint32_t end = thread.StackEnd().Get();
        if (mkw::IsGuestPointer(end) && top > end && top - end < 0x100000) {
            out.emplace_back(end, top);
        }
        thread = thread.Next();
    }
    return out;
}

// Copies back the bytes of [base, base+size) that differ from the snapshot, outside the excluded ranges.
// Returns the bytes copied.
size_t RestoreRegion(const std::vector<uint8_t>& snap, uint32_t base, size_t size,
                     const std::vector<std::pair<uint32_t, uint32_t>>& excluded) {
    uint8_t* now = Memory::GetPointer(base, size);
    if (now == nullptr || snap.size() != size) {
        return 0;
    }
    constexpr size_t kPage = 4096;
    size_t copied = 0;
    for (size_t page = 0; page < size / kPage; ++page) {
        const size_t off = page * kPage;
        if (std::memcmp(snap.data() + off, now + off, kPage) == 0) {
            continue;
        }
        const uint32_t a = base + static_cast<uint32_t>(off);
        const uint32_t b = a + static_cast<uint32_t>(kPage);
        // Walk the page, skipping excluded parts.
        uint32_t cur = a;
        while (cur < b) {
            uint32_t stop = b;
            bool skip = false;
            for (const auto& [ea, eb] : excluded) {
                if (cur >= ea && cur < eb) {
                    skip = true;
                    stop = std::min(stop, eb);
                } else if (ea > cur && ea < stop) {
                    stop = ea;
                }
            }
            if (!skip) {
                std::memcpy(now + (cur - base), snap.data() + (cur - base), stop - cur);
                copied += stop - cur;
            }
            cur = stop;
        }
    }
    return copied;
}

// Runs after the tape's own work each input tick. Returns true when it rewound (the caller then skips
// this tick's playback: memory already holds the snapshot tick's inputs).
bool RunRewind(InputTape& tape, int32_t stage, uint32_t humans, const mkw::Raceinfo& raceinfo, uint32_t realHolderVtable) {
    Rewind& r = RewindState();
    if (r.mode == 0) {
        return false;
    }
    r.stage2Ticks = stage == 2 ? r.stage2Ticks + 1 : (r.rewound ? r.stage2Ticks : -1);
    const uint32_t race = static_cast<uint32_t>(tape.race);
    // Keep every human input in memory (the rewind plays them back).
    for (uint32_t i = 0; i < kMaxRacers; ++i) {
        if ((humans & (1u << i)) == 0) {
            continue;
        }
        const mkw::input::RaceInputState state = HumanInput(raceinfo, i, realHolderVtable);
        if (!state) {
            continue;
        }
        if (r.rewound && tape.tick <= r.replayUntil) {
            const auto it = r.inputs.find(Key(race, tape.tick, i));
            if (it != r.inputs.end()) {
                WriteInput(state, it->second);
            }
            continue;
        }
        r.inputs[Key(race, tape.tick, i)] = ReadInput(state);
    }
    if (!r.rewound && r.stage2Ticks == 600) {
        const uint8_t* m1 = Memory::GetPointer(Memory::kMem1CachedBase, Memory::kMem1Size);
        const uint8_t* m2 = Memory::GetPointer(Memory::kMem2CachedBase, Memory::kMem2Size);
        if (m1 != nullptr && m2 != nullptr) {
            r.mem1.assign(m1, m1 + Memory::kMem1Size);
            r.mem2.assign(m2, m2 + Memory::kMem2Size);
            r.snapshotTick = tape.tick;
            RT_LOGF("race-rewind", "snapshot at input tick %u (10 s of race)%c", tape.tick, 10);
        }
    } else if (!r.rewound && r.stage2Ticks == 1200 && !r.mem1.empty()) {
        const auto excluded = ExcludedRanges(r.mode);
        const auto t0 = std::chrono::steady_clock::now();
        const size_t b1 = RestoreRegion(r.mem1, Memory::kMem1CachedBase, Memory::kMem1Size, excluded);
        const size_t b2 = RestoreRegion(r.mem2, Memory::kMem2CachedBase, Memory::kMem2Size, excluded);
        const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
        r.replayUntil = tape.tick;
        tape.tick = r.snapshotTick;
        r.rewound = true;
        r.mem1 = {};
        r.mem2 = {};
        RT_LOGF("race-rewind", "rewound to input tick %u (%s): restored %zu KB of MEM1, %zu KB of MEM2 in %lld us, %zu ranges kept; replaying inputs up to tick %u%c",
                r.snapshotTick, r.mode == 2 ? "heaps" : "all", b1 / 1024, b2 / 1024, static_cast<long long>(us),
                excluded.size(), r.replayUntil, 10);
        return true;
    }
    return false;
}

} // namespace

// For race_input.part.h: whether player 5-8's racer has a pad this input tick. Live (the pads connected)
// unless a race file plays back; then whether the recording had the racer on a real controller holder
// at any tick of this race so far (sticky, as a pad that drops out mid-race keeps its racer: the race
// pauses instead). Called before RaceInputsAfterInputUpdate counts the tick, so it looks one tick ahead.
bool RaceReplayPadThere(uint32_t racer, bool live) {
    if (racer < mkw::kRacerCount && (s_seatsHere >> racer & 1u) == 0) {
        return true; // the other linked game's player
    }
    const InputTape& tape = Tape();
    if (!tape.loaded || racer >= 32) {
        return live;
    }
    const uint32_t race = static_cast<uint32_t>(tape.lastStage < 0 ? tape.race + 1 : tape.race);
    const uint32_t tick = tape.lastStage < 0 ? 0u : tape.tick + 1;
    const auto it = tape.races.find(race);
    const uint32_t mask = it != tape.races.end() ? RecordedHumans(it->second, tick, true) : 0xFFFFFFFFu;
    return mask == 0xFFFFFFFFu ? live : (mask & (1u << racer)) != 0;
}

// MKW_RACE_STATE_TRACE=<file>: one text line per input tick of every race, for comparing two runs of the
// same race step by step (Launcher/Test-SimDiff.ps1: the same seeded race with 8-view on and off, which
// must simulate identically, as 8-view only adds screens; docs/8-player/44-technical-audit.md section 3).
// Line: "<race> <tick> <stage>", then per racer " <completion f32 bits>/<place>/<20 input bytes>/<x y z>" (the
// input its kart read this tick, from whatever holder: a CPU's is the AI's decision, so a diverging AI
// shows on the tick it happens; then its position as three f32 bits, which battle needs as its completion is
// always 0), then " |" and every time-seeded random generator that drew (or was made
// or reseeded) since the last line, as " <caller>.<n>=<state high><state low>" sorted by name (see
// TracedRandom). Two runs whose racers part ways can then be told apart: did the random draws differ
// first (an extra draw somewhere, e.g. cosmetic code for the extra screens), or did a decision differ
// with the same draws (a logic difference). Written with the inputs as they stand after the update, players 5-8's
// included, and after playback has written a race file's inputs.
std::FILE* StateTrace() {
    static std::FILE* const file = [] {
        const char* path = EnvSwitches::Get("MKW_RACE_STATE_TRACE");
        std::FILE* f = path != nullptr && path[0] != 0 ? std::fopen(path, "w") : nullptr;
        if (path != nullptr && path[0] != 0) {
            RT_LOGF("race-inputs", "state trace to %s%s%c", path, f != nullptr ? "" : " (cannot open)", 10);
        }
        return f;
    }();
    return file;
}

void WriteStateTrace(const InputTape& tape, int32_t stage, const mkw::Raceinfo& raceinfo) {
    std::FILE* out = StateTrace();
    if (out == nullptr) {
        return;
    }
    std::fprintf(out, "%d %u %d", tape.race, tape.tick, stage);
    for (uint32_t i = 0, racers = RaceRacers(); i < racers; ++i) {
        const mkw::RaceinfoPlayer player = raceinfo.Player(i);
        if (!player) {
            break;
        }
        const uint32_t completion = Memory::Read32(player.Completion().Address());
        std::fprintf(out, " %08X/%u/", completion, player.Position().Get());
        const mkw::input::ControllerHolder holder(player.ControllerHolder().Get());
        const mkw::input::RaceInputState state = holder ? holder.CurrentInput() : mkw::input::RaceInputState();
        if (!state) {
            std::fputc('-', out);
            continue;
        }
        const std::array<uint8_t, kStateBytes> bytes = ReadInput(state);
        for (const uint8_t b : bytes) {
            std::fprintf(out, "%02X", b);
        }
        // The kart's position (Item::Player +36/+40/+44, the copy the item code keeps each tick), as f32
        // bits. Race completion is always 0 in battle, so this is what shows two battle runs parting.
        const mkw::item::Player items = mkw::item::Manager::Get().PlayerFor(i);
        if (items) {
            std::fprintf(out, "/%08X%08X%08X", Memory::Read32(items.Address() + 36), Memory::Read32(items.Address() + 40),
                         Memory::Read32(items.Address() + 44));
        }
    }
    std::fputs(" |", out);
    struct Drew {
        uint64_t name, state;
        bool fresh;
        uint32_t seedIndex, seedLow;
        bool operator<(const Drew& o) const { return name < o.name; }
    };
    std::vector<Drew> drew;
    for (TracedRandom& t : TracedRandoms()) {
        const mkw::Random r(t.address);
        const uint32_t high = r.StateHigh().Get();
        const uint32_t low = r.StateLow().Get();
        if (t.fresh || high != t.high || low != t.low) {
            drew.push_back(Drew{(static_cast<uint64_t>(t.caller) << 32) | t.ordinal,
                                (static_cast<uint64_t>(high) << 32) | low, t.fresh, t.seedIndex, t.seedLow});
            t.fresh = false;
            t.high = high;
            t.low = low;
        }
    }
    // Raceinfo's own two generators, seeded from the race settings' Seed1 and Seed2 (Raceinfo::__ct, USA
    // 0x8052DC58: Random* at +4 and +8, built with the explicit-seed constructor, so not in the list above):
    // the race's gameplay randomness. Shown as RI1 / RI2 when they drew.
    static std::array<uint64_t, 2> s_raceRandom{};
    for (uint32_t k = 0; k < 2; ++k) {
        const uint32_t p = Memory::Read32(raceinfo.Address() + 4 + 4 * k);
        if (!mkw::IsGuestPointer(p)) {
            continue;
        }
        const mkw::Random r(p);
        const uint64_t state = (static_cast<uint64_t>(r.StateHigh().Get()) << 32) | r.StateLow().Get();
        if (tape.tick == 0 || state != s_raceRandom[k]) {
            std::fprintf(out, " RI%u=%016llX", k + 1, static_cast<unsigned long long>(state));
            s_raceRandom[k] = state;
        }
    }
    std::sort(drew.begin(), drew.end());
    for (const Drew& d : drew) {
        // A generator's first appearance (or after a reseed) also gives its seed: "@<seed number>:<seed>".
        std::fprintf(out, " %08X.%u=%016llX", static_cast<uint32_t>(d.name >> 32), static_cast<uint32_t>(d.name),
                     static_cast<unsigned long long>(d.state));
        if (d.fresh) {
            std::fprintf(out, "@%u:%08X", d.seedIndex, d.seedLow);
        }
    }
    std::fputc(10, out);
    if (tape.tick % 60 == 0) {
        std::fflush(out);
    }
}

void RaceInputsAfterInputUpdate(uint32_t manager) {
    race_recorder::InputUpdated(manager);
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    RunMemDiffProbe(raceinfo ? static_cast<int32_t>(raceinfo.RaceStage().Get()) : -1);
    InputTape& tape = Tape();
    if (tape.out == nullptr && !tape.loaded && RewindState().mode == 0 && StateTrace() == nullptr) {
        return;
    }
    const mkw::input::Manager input(manager);
    if (!raceinfo || !input) {
        tape.lastStage = -1;
        return;
    }
    const int32_t stage = static_cast<int32_t>(raceinfo.RaceStage().Get());
    if (raceinfo.PlayersArray() == 0 || stage < 0 || stage > static_cast<int32_t>(mkw::Raceinfo::kStageFinished)) {
        tape.lastStage = -1;
        return;
    }
    if (tape.lastStage < 0 || stage < tape.lastStage) {
        ++tape.race; // a new race started
        tape.tick = 0;
        StartRace(tape);
    } else {
        ++tape.tick;
    }
    tape.lastStage = stage;
    const uint32_t race = static_cast<uint32_t>(tape.race);
    // A real controller holder's vtable: the first of the manager's own (players 5-8's are built the same way).
    const uint32_t realHolderVtable = mkw::input::ControllerHolder(input.RealHolder(0).Address()).Vtable().Get();
    uint32_t humans = 0;
    for (uint32_t i = 0, racers = RaceRacers(); i < racers; ++i) {
        if (!raceinfo.Player(i)) {
            break;
        }
        const mkw::input::RaceInputState state = HumanInput(raceinfo, i, realHolderVtable);
        if (!state) {
            continue; // CPU (AI holder) or ghost: re-simulated, not recorded
        }
        humans |= 1u << i;
        if (tape.out != nullptr) {
            const std::array<uint8_t, kStateBytes> s = ReadInput(state);
            WriteValue(tape.out, kBlockInput);
            WriteValue(tape.out, race);
            WriteValue(tape.out, tape.tick);
            WriteValue(tape.out, static_cast<uint8_t>(stage));
            WriteValue(tape.out, static_cast<uint8_t>(i));
            std::fwrite(s.data(), 1, kStateBytes, tape.out);
            ++tape.recorded;
        }
        if (tape.loaded) {
            const auto it = tape.play.find(Key(race, tape.tick, i));
            if (it == tape.play.end()) {
                ++tape.missing;
                continue;
            }
            WriteInput(state, it->second);
            ++tape.played;
        }
    }
    if (tape.out != nullptr && humans != tape.humansWritten) {
        WriteValue(tape.out, kBlockHumans);
        WriteValue(tape.out, race);
        WriteValue(tape.out, tape.tick);
        WriteValue(tape.out, humans);
        tape.humansWritten = humans;
    }
    if (tape.loaded && tape.humansDifferLogged != tape.race) {
        const auto it = tape.races.find(race);
        const uint32_t want = it != tape.races.end() ? RecordedHumans(it->second, tape.tick, false) : 0xFFFFFFFFu;
        if (want != 0xFFFFFFFFu && want != humans) {
            tape.humansDifferLogged = tape.race;
            RT_LOGF("race-inputs", "race %u tick %u: human racers 0x%03X DIFFER from the recording's 0x%03X%c", race,
                    tape.tick, humans, want, 10);
        }
    }
    WriteStateTrace(tape, stage, raceinfo);
    RunRewind(tape, stage, humans, raceinfo, realHolderVtable);
    if (tape.out != nullptr && tape.tick % 60 == 0) {
        std::fflush(tape.out);
    }
    if (tape.loggedRace != tape.race && stage == 2) {
        tape.loggedRace = tape.race;
        RT_LOGF("race-inputs", "race %u: human racers mask 0x%03X at tick %u (real holder vtable 0x%08X)%c", race, humans,
                tape.tick, realHolderVtable, 10);
    }
    if (tape.tick % 600 == 0 && tape.tick != 0) {
        RT_LOGF("race-inputs", "race %u tick %u (stage %d): recorded %u, played %u, missing %u%c", race, tape.tick, stage,
                tape.recorded, tape.played, tape.missing, 10);
    }
}

// MKW_RACE_SEEDS=<hex>,<hex>: every race's Seed1 and Seed2, which the game takes from the clock.
void RaceSeedsAfterInitRace() {
    if (s_agreed.on) {
        if (const mkw::RaceScenario scenario = mkw::Racedata::Get().Race(); scenario.Valid()) {
            scenario.Settings().Seed1().Set(s_agreed.seed1);
            scenario.Settings().Seed2().Set(s_agreed.seed2);
        }
        s_seedCount = s_resets = s_agreed.count;
        EightViewSetDriverRandom(s_agreed.seed1 | 1u);
        return;
    }
    const char* seeds = EnvSwitches::Get("MKW_RACE_SEEDS");
    if (seeds == nullptr || seeds[0] == 0) {
        return;
    }
    char* end = nullptr;
    const auto first = static_cast<uint32_t>(std::strtoul(seeds, &end, 16));
    const auto second = *end == ',' ? static_cast<uint32_t>(std::strtoul(end + 1, nullptr, 16)) : first;
    if (const mkw::RaceScenario scenario = mkw::Racedata::Get().Race(); scenario.Valid()) {
        scenario.Settings().Seed1().Set(first);
        scenario.Settings().Seed2().Set(second);
    }
}

void EightViewCpuTakes(CpuContext* ctx, uint32_t racers); // eight_view/race_input.part.h
void RaceLinkBye() noexcept; // race_link_notice.h
#include "race_rollback_sound.part.h"
#include "race_rollback.part.h"
#include "race_link_meeting.h"
#include "race_link_line.h"
#include "race_link.part.h"

// The half of the screens this game shows when it plays with another (screens.part.h), or -1.
int32_t EightViewLinkedHalf() { return Link().on && Link().own && (!Link().agree || Link().together) ? static_cast<int32_t>(Link().side) : -1; }
// Whether the race stands still in this frame, waiting for the other game: what follows a step (the cameras, what each
// screen shows) must then not move on either, or the two games' next steps would begin from different cameras.
bool EightViewLinkStands() { return Link().on && Link().standing; }
bool EightViewLinkOn() { return Link().on; }

bool RaceLinkAgrees() { return Link().on && Link().agree && !Link().absent; }
uint32_t RaceLinkSide() { return Link().side; }
bool RaceLinkTogether() { return Link().on && Link().agree && Link().together; }
bool RaceLinkRefused() { return Link().refused; }
bool RaceLinkOtherFiles() { return Link().otherFiles; }
// A camera angle as both games must have it: worked out with this processor's own tangent, whose last bits may differ.
float RaceLinkSameAngle(float degrees) {
    if (!Link().on) return degrees;
    if (Link().bend) degrees = std::nextafter(degrees, 1000.0f);
    return std::round(degrees * 4096.0f) / 4096.0f;
}
constexpr uint32_t kLinkCourses = 42; // 32 courses, 10 arenas
bool RaceLinkTooMany() { return Link().tooMany; }
bool RaceLinkOtherMods() { return Link().otherMods; }
static void LinkOwnFiles(RaceLink& l, const race_link_files::Sums& files) {
    std::snprintf(l.offer.game.data(), l.offer.game.size(), "%s", race_recorder::GameNameFor(files.program).c_str());
    l.offer.files = files.race;
    if (EnvSwitches::Get("MKW_TEST_ONLINE") != nullptr && std::strstr(EnvSwitches::Get("MKW_TEST_ONLINE"), "other=1") != nullptr) {
        l.offer.game[0] = '?'; // (the test of another version)
    }
}
bool RaceLinkAgree(RaceLinkOffer& ours, RaceLinkOffer& theirs) {
    RaceLink& l = Link();
    if (l.refused) {
        return false;
    }
    const race_link_files::Sums* const files = race_link_files::Ready();
    if (files == nullptr) {
        return false; // (a second or so after the start)
    }
    if (l.offerWait++ == 0) { // this game's people have just got ready
        std::random_device random;
        l.offer.size = sizeof(LinkOffer);
        l.offer.seed1 = random(), l.offer.seed2 = random(), l.offer.count = random() & 0xFFFFFu;
        if (l.seeds[0] != 0) {
            l.offer.seed1 = l.seeds[0], l.offer.seed2 = l.seeds[1], l.offer.count = l.seeds[2];
            l.seeds = {};
        }
        LinkOwnFiles(l, *files);
        l.offer.offer = ours;
        if (static bool s_said = false; !s_said) {
            s_said = true;
            LinkSay("this game: %s%c", l.offer.game.data(), 10);
        }
        l.meeting.Offer();
        LinkSay("race %u: our players are ready; asking the other game%c", l.meeting.Plan(), 10);
    }
    if (l.meeting.Heard()) {
        LinkCompare(l, l.theirOffer);
        if (l.refused) return false;
    }
    // (Both games see the same two offers, so neither starts. Someone goes back to Join and leaves: another offer.)
    const uint32_t here = l.offer.offer.players, there = l.theirOffer.offer.players;
    l.tooMany = l.meeting.Heard() && here + there > kRaceLinkAll;
    if (l.tooMany || (l.meeting.Heard() && (there == 0 || there > kRaceLinkSeats))) {
        if (l.offerWait % 600 == 1) {
            LinkSay("race %u: %u players here and %u there, it takes %u%c", l.meeting.Plan(), here, there, kRaceLinkAll, 10);
        }
        return false;
    }
    if (!l.meeting.Starts()) {
        if (l.offerWait % 600 == 0) {
            LinkSay("race %u: the other game isn't ready yet%c", l.meeting.Plan(), 10);
        }
        return false;
    }
    l.together = true;
    l.gone = l.apart = false;
    l.race = l.meeting.Plan();
    l.heardAt = RollClock::now();
    const LinkOffer& first = l.side == 0 ? l.offer : l.theirOffer;
    s_agreed = {true, first.seed1, first.seed2, first.count};
    ours = l.offer.offer;
    theirs = l.theirOffer.offer;
    l.first = l.side == 0 ? here : there;
    l.humans = here + there;
    for (RaceLinkSeat& seat : theirs.seats) {
        seat.name.back() = 0;
    }
    // (Whatever the other game says: only what there is.)
    theirs.rules.course = theirs.rules.course < kLinkCourses ? theirs.rules.course : 8u;
    theirs.rules.courses %= 3, theirs.rules.twist %= 6, theirs.rules.twistRule %= 7, theirs.rules.races %= 16;
    theirs.rules.cup = std::min(theirs.rules.cup, 9999u), theirs.rules.cupRace = std::min(theirs.rules.cupRace, 99u);
    LinkSay("race %u: agreed (%u and %u players, seeds %08X %08X, counter %u)%c", l.meeting.Plan(), l.first, l.humans - l.first, s_agreed.seed1, s_agreed.seed2, s_agreed.count, 10);
    l.last = l.offer;
    l.last.word = l.meeting.Start();
    LinkForgetNight(l);
    l.lastNeeded = true;
    l.offerWait = 0;
    return true;
}
void RaceLinkTakeBack() {
    RaceLink& l = Link();
    l.meeting.TakeBack();
    LinkSay("race %u: taken back; the other game must know first%c", l.meeting.Plan(), 10);
}
bool RaceLinkTakenBack() {
    RaceLink& l = Link();
    const bool gone = RollClock::now() - l.heardAt > std::chrono::seconds(3); // (nobody there to start without us)
    if (!l.refused && !gone && !l.absent && !l.meeting.TakenBack()) {
        return false;
    }
    LinkSay("race %u: it is off%s%c", l.meeting.Plan(), l.refused ? " (no race with that game)" : gone ? " (the other game isn't there)" : "", 10);
    l.offerWait = 0;
    return true;
}
bool RaceLinkTestBack() {
    RaceLink& l = Link();
    if (!l.testBack || l.meeting.Plan() != 1 || l.offerWait < 90) {
        return false;
    }
    l.testBack = false;
    l.testLeave = true;
    return true;
}
bool RaceLinkTestEarly() { return Link().testBack && Link().meeting.Plan() == 1 && !Link().meeting.Wants(); }
bool RaceLinkTestDrop() { return Link().testDrop && Link().meeting.Plan() <= 2; }
bool RaceLinkTestLeave() { return std::exchange(Link().testLeave, false); }
void RaceLinkWithdraw() {
    Link().meeting.TakeBack();
    Link().offerWait = 0;
}
void RaceLinkTell(const RaceLinkVotes& votes, const RaceLinkEnd& end) {
    Link().table.votes = votes;
    Link().table.end = end;
}
void RaceLinkTellNight(const race_link_night::Standing& standing, const std::vector<uint8_t>& night) {
    RaceLink& l = Link();
    l.ourStanding = standing;
    if (l.night != night) l.night = night;
}
bool RaceLinkTheirNight(race_link_night::Standing& ours, race_link_night::Standing& theirs) {
    const RaceLink& l = Link();
    ours.plan = l.meeting.Plan();
    theirs = l.theirStanding;
    return l.standingHeard;
}
const std::vector<uint8_t>* RaceLinkNightBytes() {
    const RaceLink& l = Link();
    const bool all = !l.theirPieces.empty() && l.theirNightNumber == l.theirStanding.number && std::find(l.theirPieces.begin(), l.theirPieces.end(), false) == l.theirPieces.end();
    return all ? &l.theirNight : nullptr;
}
void RaceLinkNightSay(const char* what) { LinkSay("race %u: %s%c", Link().meeting.Plan(), what, 10); }
bool RaceLinkTheirVotes(RaceLinkVotes& votes) {
    const RaceLink& l = Link();
    if (!l.together || l.theirTable.number == 0 || l.theirTable.race != l.race + 1) {
        return false;
    }
    votes = l.theirTable.votes;
    votes.course = votes.course < kLinkCourses ? votes.course : uint8_t{8};
    return true;
}
RaceLinkEnd RaceLinkTheirEnd() { return Link().theirTable.end; }
bool RaceLinkPagesOff() {
    const RaceLink& l = Link();
    return l.together && (l.absent || l.gone || l.theirLeft == l.race + 1);
}
// (Also when the other one left: the same way to the next meeting. A word about it gets lost as any other, so it is said as
// "left the race" for good; should the other game have started it already, the CPU drives our six there.)
void RaceLinkLeavePages() {
    RaceLink& l = Link();
    LinkSay("race %u: off before its start (%s)%c", l.race, RaceLinkPagesOff() ? "the other game" : "this game", 10);
    l.leftRace = l.race + 1;
    l.lastNeeded = false;
    l.meeting.Forget();
}
void RaceLinkKeepTalking(bool racing) {
    RaceLink& l = Link();
    if (!l.on || !l.agree) {
        return;
    }
    if (!racing) {
        race_link_files::Start();
        if (const race_link_files::Sums* const files = race_link_files::Ready(); files != nullptr && l.offer.game[0] == 0) {
            LinkOwnFiles(l, *files); // (told from here on: LinkCompare)
        }
    }
    const auto say = [&l](const LinkOffer& o) {
        std::vector<uint8_t> bytes(sizeof(o));
        std::memcpy(bytes.data(), &o, sizeof(o));
        LinkPost(l, std::move(bytes));
    };
    if (l.lastNeeded) { // (until the other game is in the race too: LinkRead)
        l.last.session = l.session;
        say(l.last);
    } else if (l.meeting.Wants() || l.meeting.Heard() || (!racing && ++l.talk % 8 == 0)) {
        l.offer.size = sizeof(LinkOffer);
        l.offer.session = l.session;
        l.offer.word = l.meeting.Say();
        say(l.offer);
    }
    if ((!racing || l.lastNeeded) && ++l.tableIn % 4 == 0) {
        l.table.session = l.session;
        l.table.race = l.together ? l.race + 1 : 0;
        ++l.table.number;
        std::vector<uint8_t> bytes(sizeof(l.table));
        std::memcpy(bytes.data(), &l.table, sizeof(l.table));
        LinkPost(l, std::move(bytes));
    }
    if (!racing && !l.together) LinkSayNight(l);
    if (++l.noteIn % 8 == 0) { // (a paused race or a page with nothing to say: still there)
        LinkNote n;
        n.session = l.session, n.leftRace = l.leftRace, n.doneRace = l.doneRace, n.number = ++l.notes;
        n.clock = LinkClock(), n.echo = l.theirClock;
        n.held = l.theirClock == 0 ? 0u : static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(RollClock::now() - l.theirClockAt).count());
        std::vector<uint8_t> bytes(sizeof(n));
        std::memcpy(bytes.data(), &n, sizeof(n));
        LinkPost(l, std::move(bytes));
    }
    if (racing && l.together && !l.lastNeeded) { // (in the race LinkHolds reads, between two steps)
        LinkFlush(l);
        return;
    }
    LinkPump(l);
    if (l.together && racing) {
        return; // (LinkHolds looks)
    }
    const bool there = l.theirSession != 0 && l.theirSession != l.goneSession && !LinkSilent(l, kGoneSeconds);
    if (l.refused && l.theirSession == 0 && LinkSilent(l, kGoneSeconds)) { // (a build whose every word is another: it has gone)
        l.refused = false;
        race_link_socket::Forget();
    }
    if (l.absent && there) {
        l.absent = l.gone = false;
        l.hereAt = RollClock::now();
        LinkSay("the other game is back%c", 10);
    } else if (!l.absent && !there && l.theirSession != 0) {
        l.absent = l.apart = true;
        l.absentAt = RollClock::now();
        l.lastNeeded = false;
        l.offerWait = 0;
        l.meeting.TakeBack();
        l.meeting.Forget();
        LinkForgetNight(l);
        l.refused = l.otherFiles = l.otherMods = false;
        race_link_socket::Forget();
        LinkSay("the other game has gone; this one goes on alone%c", 10);
    }
}
// This game is being closed: the other one needn't wait to find out (a crash it finds out by itself).
void RaceLinkBye() noexcept {
    if (!s_linkOpen) {
        return;
    }
    LinkNote n;
    n.session = Link().session, n.leftRace = Link().leftRace, n.bye = 1;
    for (int i = 0; i < 5; ++i) {
        race_link_socket::Send(reinterpret_cast<const uint8_t*>(&n), sizeof(n));
    }
}
bool RaceLinkLeftNotice() { return Link().absent && RollClock::now() - Link().absentAt < std::chrono::seconds(8); }
bool RaceLinkHereNotice() { return Link().on && !Link().absent && Link().theirSession != 0 && RollClock::now() - Link().hereAt < std::chrono::seconds(6); }
bool RaceLinkApart() { return Link().apart; }
uint32_t RaceLinkTheirSession() { return Link().theirSession; }
void RaceLinkLeaveRace() {
    RaceLink& l = Link();
    if (!l.on || !l.agree || !l.together || l.over) {
        return;
    }
    LinkSay("race %u, step %u: our players quit the race%c", l.race, l.step, 10);
    l.over = l.alone = l.apart = true;
    l.leftRace = l.race + 1;
    l.lastNeeded = false;
    l.meeting.Forget();
    if (l.tracking) {
        GuestFlat::StopTrackingWrites();
        l.tracking = false;
    }
}
void RaceLinkBackOnPage() {
    Link().together = false;
    s_agreed.on = false;
}
// What a race shows: 1 it stands still for the other game, 2 the other game has just gone, 3 the two races are no longer the
// same, 4 the line, 5 the other PC or 6 this one is slow, 0 nothing.
int RaceLinkRaceNotice() {
    const RaceLink& l = Link();
    if (!l.on || !l.agree || !l.together) return 0;
    const auto since = [now = RollClock::now()](RollClock::time_point at, int seconds) { return at != RollClock::time_point{} && now - at < std::chrono::seconds(seconds); };
    if (l.alone && l.desyncs == 0) return since(l.aloneAt, 6) ? 2 : 0;
    if (!l.alone && l.standFrames >= 60) return 1;
    return since(l.partedAt, 8) ? 3 : !l.over && since(l.troubleAt, 6) ? 3 + static_cast<int>(l.trouble) : 0;
}
uint32_t RaceLinkEased(std::array<race_link_ease::Place, 12>& shifts) {
    const RaceLink& l = Link();
    uint32_t racers = 0;
    for (uint32_t i = 0; l.on && l.tracking && i < mkw::kRacerCount; ++i) {
        if (race_link_ease::Place now; l.ease[i].On() && KartPlace(i, now)) {
            shifts[i] = l.ease[i].Shift(now);
            racers |= 1u << i;
        }
    }
    return racers;
}
uint32_t RaceLinkEaseStep() { return Link().step; }
void RaceLinkSeatsHere(uint32_t seats) { s_seatsHere = seats; }

// ---- Linked from the menus --------------------------------------------------------------------------------------------------
// MKW_TEST_ONLINE=[lag=<ms>][,jitter=<ms>][,loss=<percent>][,show=<address>][,other=1]: the host listens on this PC only (no firewall question),
// with a made-up line; another address is shown as this PC's, and every call goes to this PC; other: as another version.
constexpr uint16_t kLinkPort = 47110; // the host's; the other game's is the next (Play-Online.cmd's too)
bool RaceLinkPossible() { return GuestRegion::Current() == GuestRegion::Id::NtscU; }
bool RaceLinkOn() { return Link().on && Link().agree; }
bool RaceLinkThere() { return RaceLinkOn() && Link().theirSession != 0 && !Link().absent; }
race_link_line::Line RaceLinkLine() { return race_link_line::LineOf(Link().ping, Link().missing); }
int RaceLinkLost() { return Link().missing.Percent(); }
bool RaceLinkRefusedCall() { return race_link_socket::Unreachable(); }
bool RaceLinkOnHomeNetworkOf(uint32_t address) { return race_link_socket::SameHome(address); }
float RaceLinkWay() { return Link().ping.Known() ? Link().ping.OneWay() : 0.0f; }
void RaceLinkClose() {
    RaceLink& l = Link();
    if (!l.on) {
        return;
    }
    RaceLinkBye();
    race_link_socket::Close();
    s_linkOpen = false;
    if (l.tracking) {
        GuestFlat::StopTrackingWrites();
    }
    const auto fresh = std::make_unique<RaceLink>();
    l = std::move(*fresh);
    s_agreed = {};
    s_seatsHere = 0xFFF;
    Probe().steps = 0; // (race_rollback.part.h)
    Probe().fast = false;
    LinkSay("off%c", 10);
}
bool RaceLinkOpen(uint32_t side, const char* host) {
    if (!RaceLinkPossible()) {
        return false;
    }
    RaceLinkClose();
    const char* const test = EnvSwitches::Get("MKW_TEST_ONLINE");
    const auto number = [test](const char* name) {
        const char* at = test == nullptr ? nullptr : std::strstr(test, name);
        return at == nullptr ? 0u : static_cast<uint32_t>(std::strtoul(at + std::strlen(name), nullptr, 10));
    };
    RaceLink& l = Link();
    l.side = side & 1u;
    l.autoSteps = l.own = l.agree = true;
    l.lag = number("lag="), l.jitter = number("jitter="), l.loss = number("loss=");
    l.random ^= l.side * 0x9E3779B9u;
    l.session = std::random_device{}() | 1u;
    if (test != nullptr && side != 0) {
        host = "127.0.0.1"; // (a test's call never leaves this PC)
    }
    l.on = race_link_socket::Open(side == 0 ? kLinkPort : kLinkPort + 1, kLinkPort, side != 0 ? host : test != nullptr ? "anyhere" : "any");
    LinkSay("%s, from the menus: %s%c", l.on ? "on" : "CANNOT OPEN THE PORT, or not a home or private network's address", side == 0 ? "waiting to be called" : "calling", 10);
    if (!l.on) {
        return false;
    }
    Probe().steps = 1; // the menus' memory is kept track of, from the next section on
    Probe().fast = true;
    s_linkOpen = true;
    static const bool s_bye = std::atexit(RaceLinkBye) == 0;
    (void)s_bye;
    return true;
}
uint32_t RaceLinkOwnAddress() {
    if (const char* test = EnvSwitches::Get("MKW_TEST_ONLINE"); test != nullptr) {
        const char* const at = std::strstr(test, "show=");
        return at != nullptr ? race_link_address::Parse(std::string_view(at + 5, std::strcspn(at + 5, ","))) : 0x7F000001u;
    }
    return race_link_socket::OwnAddress();
}
// The pad read, before the game sees it: the other game's players have a controller here too, which nobody touches (their
// presses come over the line).
void RaceLinkPads(PADStatus* statuses) {
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
        if ((s_seatsHere >> i & 1u) == 0) {
            statuses[i] = {};
            statuses[i].err = PAD_ERR_NONE;
        }
    }
}

// The race recorder (race_recorder.cpp) only reads in these three.
// USA 0x8054EAB4, called by RaceScene::OnCalc only: one step of the race (not while paused), before anything in it runs.
extern "C" void RaceScene_Step_80554ad4(CpuContext* ctx) {
    Link().standing = LinkHolds(ctx);
    Link().standFrames = Link().standing ? Link().standFrames + 1 : 0;
    if (Link().standing) {
        return; // the other game's inputs aren't here yet
    }
    race_recorder::StepBegins();
    const auto step = [ctx] { MKW_GUEST_NEXT(80554AD4)(ctx); };
    if (Link().on) {
        LinkStep(ctx, step);
    } else {
        RollbackStep(ctx, step);
    }
    race_recorder::StepEnded();
}
REGISTER_NATIVE_WRAPPER_AS(0x80554AD4, RaceScene_Step_80554ad4, "RaceScene_Step_80554ad4");

// USA 0x807BC738, every step for every driver: whether it is far from every camera (+180). A full-detail driver throws from
// its hands only when near, so on one screen a CPU's item leaves by where the camera is.
extern "C" void DriverController_Near_807cb198(CpuContext* ctx) {
    const mkw::DriverController driver(ctx->gpr[3]);
    MKW_GUEST_NEXT(807cb198)(ctx);
    if (!race_recorder::WatchesDrivers() || !driver.Valid()) {
        return;
    }
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const mkw::KartParams params = driver.Pointers().Params();
    const uint32_t racer = params.Valid() ? params.PlayerIndex().Get() : 0xFFu;
    if (racer < kMaxRacers && racedata.Valid() && racedata.Race().Player(racer).IsCpu()) {
        race_recorder::DriverFar(racer, driver.FarFromCameras().Get());
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x807cb198, DriverController_Near_807cb198, "DriverController_Near_807cb198");

// The coin manager's update (USA 0x80874C3C). Coin Runners moves a group of coins to another place only while no player is
// near and it is hidden on each of the first 4 screens (its model's flags, +32), so what the screens show decides where the
// coins are.
extern "C" void CoinMgr_Update_80881994(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    if ((race_recorder::Watching() || Link().on) && mkw::IsGuestPointer(mgr)) {
        constexpr uint32_t kHidden = 0x01010101u;
        const CpuContext saved = *ctx;
        const uint32_t groups = std::min<uint32_t>(Memory::Read8(mgr), race_file::kCoinGroups);
        for (uint32_t i = 0; i < groups; ++i) {
            const uint32_t object = Memory::Read32(mgr + i * 28 + 12);
            if (!mkw::IsGuestPointer(object)) {
                continue;
            }
            ctx->gpr[3] = object;
            InvokeIndirectCpu(Memory::Read32(Memory::Read32(object) + 48), ctx); // its model (a plain getter)
            if (const uint32_t model = ctx->gpr[3]; mkw::IsGuestPointer(model)) {
                const uint32_t hidden = Memory::Read32(model + 32) & kHidden;
                g_coinsInView = g_coinsInView * 31u + hidden;
                g_coinsHidden[i] = hidden;
                if (Link().on && Link().deep) { // what the culling goes by: the place, size, reach, area and all flags
                    char text[128];
                    const uint32_t pos = Memory::Read32(model);
                    const auto at = [&](uint32_t k) { return mkw::IsGuestPointer(pos) ? Memory::Read32(pos + k) : 0u; };
                    std::snprintf(text, sizeof(text), " g%u=%08X:%08X:%08X:%08X:%08X:%08X:%08X", i, at(0), at(4), at(8), Memory::Read32(model + 4), Memory::Read32(model + 8), Memory::Read32(model + 28), Memory::Read32(model + 32));
                    g_coinsDeep += text;
                }
                if (race_recorder::Watching()) {
                    race_recorder::CoinGroup(i, hidden == kHidden);
                }
            }
        }
        *ctx = saved;
        if (Link().on && Link().deep) { // the manager itself, 64 bytes a checksum, pointers left out
            for (uint32_t i = 0; i < groups; ++i) { // a group's own words (its object left out)
                char text[96];
                const uint32_t e = mgr + i * 28u;
                std::snprintf(text, sizeof(text), " e%u=%08X:%08X:%08X:%08X:%08X:%08X", i, Memory::Read32(e), Memory::Read32(e + 4), Memory::Read32(e + 8), Memory::Read32(e + 16), Memory::Read32(e + 20), Memory::Read32(e + 24));
                g_coinsDeep += text;
                const uint32_t object = Memory::Read32(mgr + i * 28u + 12u);
                if (!mkw::IsGuestPointer(object)) continue;
                std::snprintf(text, sizeof(text), " o%u=%08X:%08X:%08X", i, Memory::Read32(object + 356), Memory::Read32(object + 360), Memory::Read32(object + 364)); // its state machine
                g_coinsDeep += text;
            }
            for (uint32_t at = 0; at < 17280u; at += 64) {
                uint32_t h = 2166136261u;
                for (uint32_t k = 0; k < 64; k += 4) {
                    const uint32_t w = Memory::Read32(mgr + at + k);
                    h = (h ^ (mkw::IsGuestPointer(w) ? 1u : w)) * 16777619u;
                }
                char text[32];
                std::snprintf(text, sizeof(text), " c%u=%04X", at, (h >> 16 ^ h) & 0xFFFFu);
                g_coinsDeep += text;
            }
        }
    }
    // Which group moves, and where to, is drawn from the race's second generator (Raceinfo +8), the one for looks: effects and
    // the HUD draw from it too, between the steps as well, so two linked games are never at the same number for long (and a
    // step run again isn't either). For this call it stands at a number made of the race's own generator and clock.
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const uint32_t fair = raceinfo ? Memory::Read32(raceinfo.Address() + 4) : 0, looks = raceinfo ? Memory::Read32(raceinfo.Address() + 8) : 0;
    if (Link().on && mkw::IsGuestPointer(fair) && mkw::IsGuestPointer(looks)) {
        uint64_t n = (static_cast<uint64_t>(Memory::Read32(fair + 8)) << 32 | Memory::Read32(fair + 12)) + raceinfo.FrameCounter().Get() * 0x9E3779B97F4A7C15ull;
        n = (n ^ n >> 30) * 0xBF58476D1CE4E5B9ull;
        n ^= n >> 31;
        const mkw::ScopedGuestWrite<uint32_t> high(mkw::GuestRef<uint32_t>(looks + 8), static_cast<uint32_t>(n >> 32));
        const mkw::ScopedGuestWrite<uint32_t> low(mkw::GuestRef<uint32_t>(looks + 12), static_cast<uint32_t>(n));
        MKW_GUEST_NEXT(80881994)(ctx);
        return;
    }
    MKW_GUEST_NEXT(80881994)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80881994, CoinMgr_Update_80881994, "CoinMgr_Update_80881994");
