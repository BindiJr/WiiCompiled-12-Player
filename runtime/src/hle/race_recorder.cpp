// See race_recorder.h and docs/8-player/125-race-recorder.md. On by default; MKW_RACE_REPLAYS=0 turns it off, and so does
// MKW_RACE_STATS=0 (the file belongs to a race log).
//
// Nothing touches the disk and nothing is allocated from GO to the finish: the race goes into one buffer taken as the race
// loads (race_file::Stream). At the finish the buffer goes to race_stats.cpp's writer thread. Anything that goes wrong
// drops the recording, never the race.
//
// Steps: the file counts race steps. An input update without a step after it (the game is paused) doesn't count; the
// inputs of the last update before a step are that step's, and what the holders had the update before goes in too then.
#include "race_recorder.h"

#include "env_switches.h"
#include "guest_abi/guest_region.h"
#include "hle/input/pad_hle.h"
#include "memory.h"
#include "mkw/guest_addresses.h"
#include "mkw/guest_types.h"
#include "mods/mods_dir.h"
#include "recomp_mod_loader.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <fstream>
#include <system_error>
#if defined(_WIN32)
#include <sys/stat.h>
#endif

extern const char* const kMkwSetupVersion; // game/setup_version.cpp: the build's version and commit
bool RaceStatsOn();                        // race_stats.cpp

// zstd, from the archive aurora's shader cache already links (level 19: a race takes milliseconds, on the writer thread).
// Its header isn't in the runtime's include path, so its stable functions are named here.
extern "C" {
size_t ZSTD_compressBound(size_t size);
size_t ZSTD_compress(void* to, size_t capacity, const void* from, size_t size, int level);
size_t ZSTD_decompress(void* to, size_t capacity, const void* from, size_t size);
unsigned ZSTD_isError(size_t code);
}

namespace race_recorder {
namespace {

using race_file::Input;
using race_file::kInputBytes;
using race_file::kRacers;
using Clock = std::chrono::steady_clock;

static_assert(kRacers == mkw::kRacerCount);
static_assert(kInputBytes == mkw::input::RaceInputState::kDataSize);

constexpr uint32_t kCapacity = 8u << 20;            // over ten minutes of 12 sticks that never rest
constexpr uint64_t kFreeSpace = 256ull << 20;       // with less than this left on the disk no race file is written
constexpr uint32_t kTimerCaller = 1;                // the race timer's generator, as a caller (no return address)
constexpr uint32_t kScenarioSize = mkw::Racedata::kMenuScenarioOffset - mkw::Racedata::kRaceScenarioOffset;

// MKW_TEST_RACE_REPLAY_FAIL=memory, size, space or write: that goes wrong.
bool TestFails(const char* what) {
    static const std::string s_fails = [] {
        const char* v = EnvSwitches::Get("MKW_TEST_RACE_REPLAY_FAIL");
        return std::string(v != nullptr ? v : "");
    }();
    return s_fails == what;
}
bool On() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_RACE_REPLAYS");
        const char* play = EnvSwitches::Get("MKW_RACE_PLAY"); // (a playback isn't a race of its own)
        return (v == nullptr || std::strcmp(v, "0") != 0) && (play == nullptr || play[0] == 0) && RaceStatsOn();
    }();
    return on;
}

enum class Phase { Idle, Loading, Racing };
struct State {
    Phase phase = Phase::Idle; // Loading: a scene has begun, its seeds are being kept; Racing: from the first input update
    std::shared_ptr<Recording> recording;
    int32_t lastStage = -1;
    uint32_t step = 0;
    bool stepped = false; // the current step has run: the next input update is the next step's
    bool paused = false;  // more than one input update for this step
    bool oneScreen = false, endWritten = false, secondWritten = false;
    uint64_t secondAtEnd = 0; // Raceinfo's second generator as the last step ended
    uint32_t humans = 0, humansWritten = 0xFFFFFFFFu;
    std::array<Input, kRacers> now{}, before{}, written{};
    std::array<uint8_t, kRacers> farWritten{};                  // 1 + the last flag (0: none)
    std::array<uint8_t, race_file::kCoinGroups> coinsWritten{}; // the same
    // How many generators each caller has seeded since the scene began.
    std::array<std::pair<uint32_t, uint32_t>, 64> callers{};
    uint32_t callerCount = 0;
    std::chrono::nanoseconds spent{}, longest{};
};
State g;

race_file::Stream& Out() { return g.recording->stream; }

// Adds the time from here to the scope's end to the race's.
struct Timed {
    Clock::time_point from = Clock::now();
    ~Timed() {
        const auto took = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - from);
        g.spent += took;
        g.longest = std::max(g.longest, took);
    }
};

void Drop(const char* why) {
    if (g.phase == Phase::Racing) {
        RT_LOGF("race-recorder", "dropped at step %u: %s%c", g.step, why, 10);
    }
    g.phase = Phase::Idle;
}

void SceneBegins() {
    if (g.phase == Phase::Racing) {
        Drop("the race was left before its end");
    }
    std::shared_ptr<Recording> recording = std::move(g.recording);
    const int32_t lastStage = g.lastStage;
    g = State{};
    g.lastStage = lastStage;
    try {
        if (!recording) {
            recording = std::make_shared<Recording>();
        }
        recording->race.scenario.reserve(kScenarioSize);
        const uint32_t capacity = TestFails("size") ? 20000u : kCapacity;
        if (recording->stream.Data() == nullptr && (TestFails("memory") || !recording->stream.Reserve(capacity))) {
            RT_LOGF("race-recorder", "no memory for the next race's recording%c", 10);
            return;
        }
    } catch (const std::bad_alloc&) {
        RT_LOGF("race-recorder", "no memory for the next race's recording%c", 10);
        return;
    }
    recording->stream.Restart();
    g.recording = std::move(recording);
    g.phase = Phase::Loading;
}

void Seeded(uint32_t random, uint32_t caller, uint32_t ordinal) {
    const mkw::Random r(random);
    Out().Seed(caller, ordinal, static_cast<uint64_t>(r.StateHigh().Get()) << 32 | r.StateLow().Get(),
               static_cast<uint64_t>(r.SeedHigh().Get()) << 32 | r.SeedLow().Get());
}

uint32_t RacerCount(const mkw::Racedata& racedata) { // (past them is the next heap block)
    return std::min<uint32_t>(Memory::Read8(racedata.Race().Address() + 4), kRacers);
}

uint64_t RandomState(uint32_t random) {
    if (!mkw::IsGuestPointer(random)) {
        return 0;
    }
    const mkw::Random r(random);
    return static_cast<uint64_t>(r.StateHigh().Get()) << 32 | r.StateLow().Get();
}
uint64_t SecondState() {
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    return raceinfo.Valid() ? RandomState(Memory::Read32(raceinfo.Address() + 8)) : 0;
}

Input ReadInput(const mkw::input::RaceInputState& state) {
    Input out{};
    for (uint32_t b = 0; b < kInputBytes; ++b) {
        out[b] = Memory::Read8(state.Data() + b);
    }
    return out;
}

bool StartRace() {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (!racedata.Valid()) {
        return false;
    }
    const mkw::RaceScenario scenario = racedata.Race();
    const uint32_t mode = scenario.Settings().GameMode().Get();
    if (mode != 0 && mode != mkw::Settings::kGameModeVs && mode != mkw::Settings::kGameModeBattle) {
        return false; // (0 Grand Prix; not time trials, whose ghosts the file doesn't have, and nothing online)
    }
    race_file::Race& race = g.recording->race;
    race.scenario.resize(kScenarioSize); // (reserved as the scene began)
    for (uint32_t b = 0; b < kScenarioSize; ++b) {
        race.scenario[b] = Memory::Read8(scenario.Address() + b);
    }
    race.soloTesting = PAD_HLE_SoloTesting() ? 1 : 0;
    race.soloPlayer = static_cast<uint8_t>(PAD_HLE_SoloPlayer());
    g.oneScreen = Memory::Read8(racedata.Address() + 39) == 1;
    return true;
}

// The race's state in 32 bits: every racer's progress, place, item and motion, and the gameplay generator.
template <typename Add, typename Racer>
void EachStateWord(const mkw::Raceinfo& raceinfo, uint32_t racers, Add&& add, Racer&& racer) {
    const uint64_t random = RandomState(Memory::Read32(raceinfo.Address() + 4));
    add(static_cast<uint32_t>(random >> 32));
    add(static_cast<uint32_t>(random));
    const mkw::KartObjectManager karts = mkw::KartObjectManager::Get();
    const mkw::item::Manager items = mkw::item::Manager::Get();
    for (uint32_t i = 0; i < racers; ++i) {
        const mkw::RaceinfoPlayer player = raceinfo.Player(i);
        if (!player) {
            break;
        }
        racer(i);
        add(Memory::Read32(player.Completion().Address()));
        add(player.Position().Get());
        if (const mkw::item::Player item = items.Valid() ? items.PlayerFor(i) : mkw::item::Player(); item) {
            add(item.ItemId().Get() << 8 | (item.ItemCount().Get() & 0xFF));
        }
        // The kart's body, as race_determinism.cpp's state trace finds it: position to rotation, all floats.
        uint32_t body = karts.Valid() ? karts.Kart(i).Pointers().Address() : 0;
        for (const uint32_t offset : {8u, 144u, 4u}) {
            body = mkw::IsGuestPointer(body) ? Memory::Read32(body + offset) : 0;
        }
        for (uint32_t w = 104; mkw::IsGuestPointer(body) && w < 272; w += 4) {
            add(Memory::Read32(body + w));
        }
    }
}
uint32_t StateHash(const mkw::Raceinfo& raceinfo, uint32_t racers) {
    uint32_t hash = race_file::kFnvStart;
    EachStateWord(raceinfo, racers, [&hash](uint32_t word) { hash = (hash ^ word) * 16777619u; }, [](uint32_t) {});
    return hash;
}

std::string Json(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) >= 0x20) out += c;
    }
    return out + "\"";
}

// The build's version and commit. A playtest build has none: when its program file was written tells it from others.
std::string BuildName() {
    if (kMkwSetupVersion != nullptr && kMkwSetupVersion[0] != '\0') {
        return kMkwSetupVersion;
    }
#if defined(_WIN32)
    wchar_t program[1024] = L"";
    struct __stat64 file {};
    if (GetModuleFileNameW(nullptr, program, 1023) != 0 && _wstat64(program, &file) == 0) {
        std::tm at{};
        char text[48] = "";
        _localtime64_s(&at, &file.st_mtime);
        std::strftime(text, sizeof(text), "playtest build of %Y-%m-%d %H:%M:%S", &at);
        return text;
    }
#endif
    return "unknown";
}

// The mods' folder names (not where they are).
std::string Mods() {
    std::string out;
    const auto add = [&out](const std::filesystem::path& folder) {
        const std::filesystem::path name = folder.has_filename() ? folder.filename() : folder.parent_path().filename();
        out += (out.empty() ? "" : ",") + Json(RuntimeConfigFile::PathToUtf8(name));
    };
    for (const std::filesystem::path& root : ModsDir::Roots()) add(root);
    for (const std::filesystem::path& root : RecompMod::DvdOverlayRoots()) add(root);
    for (const std::string& root : RuntimeConfigFile::OverlayRoots()) add(RuntimeConfigFile::PathFromUtf8(root));
    return out;
}

} // namespace

bool HasVersion() { return kMkwSetupVersion != nullptr && kMkwSetupVersion[0] != '\0'; }
static std::string NameWith(const std::string& build) {
    return build + ", race version " + std::to_string(race_file::kRaceVersion) + ", " + GuestRegion::CurrentFacts().area + ", mods [" + Mods() + "]";
}
std::string GameName() { return NameWith(BuildName()); }
std::string GameNameFor(uint64_t program) {
    char text[40];
    std::snprintf(text, sizeof(text), "program %016llX", static_cast<unsigned long long>(program));
    return NameWith(HasVersion() ? BuildName() : text);
}

std::string Pack(const std::string& data) {
    std::string out(ZSTD_compressBound(data.size()), '\0');
    const size_t size = ZSTD_compress(out.data(), out.size(), data.data(), data.size(), 19);
    out.resize(ZSTD_isError(size) != 0 ? 0 : size);
    return out;
}
std::string Unpack(const uint8_t* data, size_t packed, size_t size) {
    std::string out(size, '\0');
    const size_t got = ZSTD_decompress(out.data(), out.size(), data, packed);
    out.resize(ZSTD_isError(got) != 0 ? 0 : got);
    return out;
}

void RandomSeeded(uint32_t random, uint32_t caller, bool constructed) {
    if (!On()) {
        return;
    }
    // GameScene::enter's own Random::Reset is where a scene begins; each caller's generators are counted from there, so a
    // race's have the same names whatever ran before it.
    const uint32_t sceneEnter = MKW_GADDR(8051AB58);
    if (!constructed && caller > sceneEnter && caller < sceneEnter + 0x400) {
        SceneBegins();
    }
    if (g.phase == Phase::Idle) {
        return;
    }
    const uint32_t name = caller | (constructed ? 0u : 1u); // (the low bit of a return address is free)
    uint32_t i = 0;
    while (i < g.callerCount && g.callers[i].first != name) {
        ++i;
    }
    if (i == g.callers.size()) {
        Drop("too many places seed generators");
        return;
    }
    if (i == g.callerCount) {
        g.callers[g.callerCount++] = {name, 0};
    }
    Seeded(random, name, g.callers[i].second++);
}

void TimerSeeded(uint32_t random) {
    if (On() && g.phase != Phase::Idle) {
        Seeded(random, kTimerCaller, 0); // (reset twice as a race is set up: the later one counts)
    }
}

void InputUpdated(uint32_t inputManager) {
    if (!On()) {
        return;
    }
    // The same rules for when a race starts as the playback's (RaceInputsAfterInputUpdate).
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const mkw::input::Manager input(inputManager);
    const int32_t stage = raceinfo && input && raceinfo.PlayersArray() != 0 ? static_cast<int32_t>(raceinfo.RaceStage().Get()) : -1;
    if (stage < 0 || stage > static_cast<int32_t>(mkw::Raceinfo::kStageFinished)) {
        g.lastStage = -1;
        return;
    }
    const bool starts = g.lastStage < 0 || stage < g.lastStage;
    g.lastStage = stage;
    if (starts) {
        if (g.phase == Phase::Racing) {
            Drop("another race started");
        }
        if (g.phase == Phase::Loading) {
            g.phase = StartRace() ? Phase::Racing : Phase::Idle;
            for (uint32_t i = 0; g.phase == Phase::Racing && i < kRacers; ++i) {
                const mkw::input::ControllerHolder cpu(input.AiHolder(i));
                Out().Held(i, 0, ReadInput(cpu.CurrentInput()));
                Out().Held(i, 1, ReadInput(cpu.PreviousInput()));
            }
        }
    }
    if (g.phase != Phase::Racing) {
        return;
    }
    if (!Out().Ok()) {
        Drop("over the size limit");
        return;
    }
    const Timed timed;
    if (g.stepped) {
        ++g.step;
        g.stepped = g.paused = false;
        Out().At(g.step);
    } else if (!starts) {
        g.paused = true;
    }
    if (stage == static_cast<int32_t>(mkw::Raceinfo::kStageFinished) && !g.endWritten) {
        g.endWritten = true;
        Out().End(g.step > 0 ? g.step - 1 : 0); // (let go in the step before)
    }
    // A real controller holder's vtable: the first of the manager's own (players 5-12's are built the same way).
    const uint32_t real = mkw::input::ControllerHolder(input.RealHolder(0).Address()).Vtable().Get();
    g.humans = 0;
    g.before = g.now;
    for (uint32_t i = 0, racers = RacerCount(mkw::Racedata::Get()); i < racers; ++i) {
        const mkw::RaceinfoPlayer player = raceinfo.Player(i);
        if (!player) {
            break;
        }
        const mkw::input::ControllerHolder holder(player.ControllerHolder().Get());
        const mkw::input::RaceInputState state =
            holder && holder.Vtable().Get() == real ? holder.CurrentInput() : mkw::input::RaceInputState();
        if (!state) {
            continue; // a CPU: it decides the same again
        }
        g.humans |= 1u << i;
        g.now[i] = ReadInput(state);
    }
}

void StepBegins() {
    if (g.phase != Phase::Racing || g.stepped) {
        return; // (stepped: two steps on one input update; the second has nothing new)
    }
    const Timed timed;
    g.stepped = true;
    race_file::Stream& out = Out();
    if (g.humans != g.humansWritten) {
        out.Humans(g.humans);
        g.humansWritten = g.humans;
    }
    for (uint32_t i = 0; i < kRacers; ++i) {
        if ((g.humans >> i & 1u) == 0) {
            continue;
        }
        if (g.paused && g.before[i] != g.written[i]) {
            out.Before(i, g.before[i]);
        }
        out.InputChange(i, g.written[i], g.now[i]);
        g.written[i] = g.now[i];
    }
    if (const uint64_t second = SecondState(); second != 0 && (second != g.secondAtEnd || !g.secondWritten)) {
        g.secondWritten = true;
        out.Second(second);
    }
    if (g.step % race_file::kHashSteps == 0) {
        out.Hash(StateHashNow());
    }
}

void StepEnded() {
    if (g.phase == Phase::Racing) {
        g.secondAtEnd = SecondState();
    }
}

uint32_t StateHashNow() {
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const mkw::Racedata racedata = mkw::Racedata::Get();
    return raceinfo.Valid() && racedata.Valid() ? StateHash(raceinfo, RacerCount(racedata)) : 0;
}

void StateWordsNow(StateWords& out) {
    out.words.clear();
    out.from.fill(0);
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const mkw::Racedata racedata = mkw::Racedata::Get();
    if (raceinfo.Valid() && racedata.Valid()) {
        EachStateWord(raceinfo, RacerCount(racedata), [&out](uint32_t word) { out.words.push_back(word); },
                      [&out](uint32_t i) { out.from[i] = static_cast<uint32_t>(out.words.size()); });
    }
    for (uint32_t i = out.from.size(); i-- != 0 && out.from[i] == 0;) out.from[i] = static_cast<uint32_t>(out.words.size());
}

bool Watching() { return g.phase == Phase::Racing; }
bool WatchesDrivers() { return g.phase == Phase::Racing && g.oneScreen; }
void DriverFar(uint32_t racer, uint8_t away) {
    if (WatchesDrivers() && racer < kRacers && g.farWritten[racer] != away + 1) {
        g.farWritten[racer] = static_cast<uint8_t>(away + 1);
        Out().Far(racer, away);
    }
}
void CoinGroup(uint32_t group, bool hidden) {
    const uint8_t flag = hidden ? 1 : 0;
    if (Watching() && group < g.coinsWritten.size() && g.coinsWritten[group] != flag + 1) {
        g.coinsWritten[group] = static_cast<uint8_t>(flag + 1);
        Out().Coins(group, flag);
    }
}

std::shared_ptr<Recording> Take() {
    if (g.phase != Phase::Racing) {
        return nullptr;
    }
    if (!Out().Ok()) {
        Drop("over the size limit");
        return nullptr;
    }
    g.phase = Phase::Idle;
    g.recording->race.steps = g.step + (g.stepped ? 1 : 0);
    RT_LOGF("race-recorder", "race recorded: %u steps, %u bytes; %.2f us a step, %.1f us the longest%c", g.recording->race.steps,
            Out().Size(), static_cast<double>(g.spent.count()) / 1000.0 / std::max(g.recording->race.steps, 1u),
            static_cast<double>(g.longest.count()) / 1000.0, 10);
    return std::move(g.recording);
}

void WriteFile(const Recording& recording, const std::filesystem::path& file, const std::string& details) try {
    std::error_code error;
    const std::filesystem::space_info space = std::filesystem::space(file.parent_path(), error);
    if (TestFails("space") || (!error && space.available < kFreeSpace)) {
        RT_LOGF("race-recorder", "not saved: the disk is nearly full%c", 10);
        return;
    }
    std::string switches;
    for (const std::string& s : EnvSwitches::InEffect()) {
        switches += (switches.empty() ? "" : ",") + Json(s);
    }
    const std::string header = "{\"format\":" + std::to_string(race_file::kFormat) + ",\"raceVersion\":" +
                               std::to_string(race_file::kRaceVersion) + ",\"build\":" + Json(BuildName()) + ",\"region\":" +
                               Json(GuestRegion::CurrentFacts().area) + ",\"mods\":[" + Mods() + "],\"switches\":[" + switches + "]," +
                               "\"steps\":" + std::to_string(recording.race.steps) + "," + details + "}";
    race_file::Parsed race, again;
    race.race = recording.race;
    if (!race_file::ReadStream(recording.stream.Data(), recording.stream.Size(), race)) {
        RT_LOGF("race-recorder", "not saved: the recording doesn't read back%c", 10);
        return;
    }
    const std::string bytes = race_file::Build(header, race, Pack);
    if (const std::string wrong = race_file::Parse(bytes, again, Unpack); !wrong.empty() || !again.SameRace(race)) {
        RT_LOGF("race-recorder", "not saved: the file doesn't read back (%s)%c", wrong.c_str(), 10);
        return;
    }
    std::filesystem::path tmp = file;
    tmp += ".tmp";
    bool written = false;
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(TestFails("write") ? bytes.size() / 2 : bytes.size()));
        out.close(); // (what is still in the stream's buffer can fail too)
        written = out.good() && !TestFails("write");
    }
    if (written) {
        std::filesystem::rename(tmp, file, error);
        written = !error;
    }
    if (!written) {
        std::filesystem::remove(tmp, error);
        RT_LOGF("race-recorder", "not saved: %s could not be written%c", file.filename().string().c_str(), 10);
        return;
    }
    RT_LOGF("race-recorder", "saved: %s (%zu bytes)%c", file.filename().string().c_str(), bytes.size(), 10);
} catch (const std::exception& e) { // (no memory for the copy, a path that can't be): never past here
    RT_LOGF("race-recorder", "not saved: %s%c", e.what(), 10);
}

} // namespace race_recorder
