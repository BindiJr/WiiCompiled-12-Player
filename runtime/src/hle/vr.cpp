// VR for name tags: see vr.h.
#include "vr.h"

#include "env_switches.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "mkw/guest_types.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include "front_end_profiles.h"
#include "vr_file.h"

#include <algorithm>
#include <chrono>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>

uint32_t ResultsExportPlayerNumber(uint32_t scenario, uint32_t racer); // results_export.cpp: 1-12, 0 for a CPU
namespace front_end {
bool SeatElsewhere(uint32_t port); // menu_front_end.part.h: that player is another linked game's (doc 130)
std::string TagOf(uint32_t port); // menu_front_end.part.h: player `port`'s name tag, or empty
bool SuddenDeath(); // the race that settles a night level on cups (doc 115): no VR
}

namespace vr {
namespace {
constexpr uint32_t kRacers = 12;
constexpr uint32_t kPlayers = 12;

bool Probe() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_VR_PROBE");
        return v != nullptr && v[0] == '1';
    }();
    return on;
}

using Rating = vr_file::Rating;
std::mutex g_lock;           // the table (read and updated on the game thread)
vr_file::Table g_ratings;    // by tag id
bool g_loaded = false;
// The file exists but didn't read cleanly (a bad line, cut short, a later version): it is copied aside and never
// written over this session (as the name tag ids file); the ratings that did read are used and updated in memory.
bool g_broken = false;
std::array<int32_t, kPlayers> g_lastChange{};
std::array<int32_t, kPlayers> g_lastVr = [] {
    std::array<int32_t, kPlayers> a{};
    a.fill(-1);
    return a;
}();
bool g_lastCounted = false;

std::filesystem::path File() { return RuntimeConfigFile::ApplicationDataDirectory() / "Stats" / "vr.txt"; }

// The file's format: vr_file.h (unit-tested).
void LoadOnce() {
    if (g_loaded) return;
    g_loaded = true;
    const std::filesystem::path file = File();
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) return; // a first run
    std::string text;
    bool readable = false;
    {
        std::ifstream in(file, std::ios::binary);
        if (in) {
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            readable = !in.bad();
        }
    }
    const vr_file::Parsed parsed = vr_file::Parse(text);
    g_ratings = parsed.table;
    if (readable && parsed.clean) {
        RT_LOGF("vr", "read %s: %zu ratings%c", file.string().c_str(), g_ratings.size(), 10);
        return;
    }
    std::filesystem::path aside = file;
    aside += ".unreadable-" + std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
                                  std::chrono::system_clock::now().time_since_epoch()).count());
    std::filesystem::copy_file(file, aside, std::filesystem::copy_options::overwrite_existing, ec);
    const bool copied = !ec && std::filesystem::file_size(aside, ec) == text.size() && !ec;
    // Repaired (user's rule, Dec 23) once the copy is on disk: the ratings that read are kept, a tag whose line didn't
    // gets its last VR from its own race history, else 5000, and the next race saves a clean file. A later version's
    // file, an unreadable one, or one that couldn't be copied aside is never written over this session.
    g_broken = !copied || parsed.later || !readable;
    RT_LOGF("vr", "%s did not read cleanly (%zu bytes, %zu ratings kept); %s; %s%c", file.string().c_str(), text.size(), g_ratings.size(),
            copied ? ("copied to " + aside.string()).c_str() : "could NOT copy it aside",
            g_broken ? "not written over this session" : "repaired from the race history, saved after the next race", 10);
    if (g_broken) return;
    const std::filesystem::path tags = file.parent_path() / "tags";
    for (std::filesystem::directory_iterator it(tags, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".jsonl") continue;
        const std::string id = it->path().stem().string();
        if (g_ratings.count(id) != 0) continue;
        std::ifstream in(it->path(), std::ios::binary);
        const std::string history((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const vr_file::FromHistory h = vr_file::LastFromHistory(history);
        g_ratings[id] = h.rating;
        RT_LOGF("vr", "  tag %s: race %d%s, battle %d%s%c", id.c_str(), h.rating.race, h.race ? " (race history)" : " (not recorded: start)",
                h.rating.battle, h.battle ? " (race history)" : " (not recorded: start)", 10);
    }
}

// Written whole to a new file, then put in the old one's place, as the race ends (a few hundred bytes: the game can be
// closed right after the results without losing it).
void Save(const vr_file::Table& table) {
    if (g_broken) return;
    std::error_code error;
    const std::filesystem::path file = File();
    std::filesystem::path part = file;
    part += ".new";
    std::filesystem::create_directories(file.parent_path(), error);
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << vr_file::Format(table);
        out.flush();
        if (!out) {
            RT_LOGF("vr", "could not write %s%c", part.string().c_str(), 10);
            return;
        }
    }
    std::filesystem::rename(part, file, error);
    if (error) RT_LOGF("vr", "could not replace %s: %s%c", file.string().c_str(), error.message().c_str(), 10);
}

// The game's own curves (RKSYS rating, USA 0x80528CA4 / 0x80528D4C, PAL 0x8052D118 / 0x8052D1C0): each takes two ratings (a u16 at +4
// of each argument) and returns the points for one opponent: the first, what a win over them is worth, the second,
// what a loss to them costs (negative). Probed Dec 23 (MKW_VR_PROBE=1), 5000 against 5000 / 6000 / 4000: win 13 / 19 / 9,
// loss -13 / -9 / -19, as doc 115's table.
int32_t Curve(CpuContext* ctx, bool win, int32_t self, int32_t other) {
    const ::GuestFunctions::Entry fn = win ? ::GuestFunctions::BaseTranslation(MKW_GADDR(8052D118))
                                           : ::GuestFunctions::BaseTranslation(MKW_GADDR(8052D1C0));
    if (fn == nullptr) return 0;
    const CpuContext saved = *ctx;
    const uint32_t at = (ctx->gpr[1] - 0x400u) & ~0xFu; // (scratch below the stack)
    Memory::Write16(at + 4, static_cast<uint16_t>(self));
    Memory::Write16(at + 0x14, static_cast<uint16_t>(other));
    ctx->gpr[1] = at - 0x100u;
    ctx->gpr[3] = at;
    ctx->gpr[4] = at + 0x10;
    fn(ctx);
    const int32_t points = static_cast<int16_t>(ctx->gpr[3] & 0xFFFFu);
    *ctx = saved;
    return points;
}

void ProbeCurvesOnce(CpuContext* ctx) {
    static bool s_done = false;
    if (s_done || !Probe()) return;
    s_done = true;
    for (const int32_t other : {5000, 6000, 4000, 9999, 1}) {
        RT_LOGF("vr", "curve 5000 vs %d: win %d, loss %d%c", other, Curve(ctx, true, 5000, other), Curve(ctx, false, 5000, other), 10);
    }
}
} // namespace

int32_t VrOf(uint32_t player, bool battle) {
    if (player >= kPlayers) return -1;
    const std::string tag = front_end::TagOf(player);
    const std::string id = tag.empty() || front_end::SeatElsewhere(player) ? std::string() : front_end_profiles::IdOf(tag);
    if (id.empty()) return -1;
    std::lock_guard<std::mutex> hold(g_lock);
    LoadOnce();
    const auto it = g_ratings.find(id);
    return it == g_ratings.end() ? kStart : battle ? it->second.battle : it->second.race;
}

int32_t LastVr(uint32_t player) { return player < kPlayers ? g_lastVr[player] : -1; }
int32_t LastChange(uint32_t player) { return player < kPlayers ? g_lastChange[player] : 0; }
bool LastRaceCounted() { return g_lastCounted; }

void OnRaceEnd(CpuContext* ctx, uint32_t scenarioAddress) {
    ProbeCurvesOnce(ctx);
    g_lastChange.fill(0);
    g_lastVr.fill(-1);
    g_lastCounted = false;
    if (front_end::SuddenDeath()) return;
    const mkw::RaceScenario race(scenarioAddress);
    const mkw::Settings settings = race.Settings();
    const uint32_t mode = settings.GameMode().Get();
    const bool battle = mode == mkw::Settings::kGameModeBattle;
    if (!battle && mode != mkw::Settings::kGameModeVs) return; // (time trials and the rest: no VR)
    const bool teams = (settings.ModeFlags().Get() & mkw::Settings::kModeFlagTeams) != 0;
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    if (!info.Valid()) return;
    struct Counted {
        uint32_t player = 0; // 1-12
        std::string id;
        uint32_t place = 0;
        int32_t team = -1;
        int32_t before = kStart, change = 0;
    };
    std::array<Counted, kRacers> counted{};
    uint32_t n = 0;
    const uint32_t racers = std::min<uint32_t>(Memory::Read8(scenarioAddress + 4), kRacers); // (the scenario's racer count)
    for (uint32_t r = 0; r < racers; ++r) {
        const uint32_t player = ResultsExportPlayerNumber(scenarioAddress, r);
        if (player == 0 || player > kPlayers) continue; // a CPU
        const std::string tag = front_end::TagOf(player - 1);
        const std::string id = tag.empty() || front_end::SeatElsewhere(player - 1) ? std::string() : front_end_profiles::IdOf(tag);
        const mkw::RaceinfoPlayer ip = info.Player(r);
        if (id.empty() || !ip.Valid()) continue; // a guest
        counted[n++] = {player, id, ip.Position().Get(), teams ? static_cast<int32_t>(race.Player(r).Team().Get() & 1) : -1};
    }
    if (n < 2) return;
    std::lock_guard<std::mutex> hold(g_lock);
    LoadOnce();
    for (uint32_t i = 0; i < n; ++i) {
        const auto it = g_ratings.find(counted[i].id);
        counted[i].before = it == g_ratings.end() ? kStart : battle ? it->second.battle : it->second.race;
    }
    // Each pair once, from the ratings before the race (the game works out every change before applying any).
    for (uint32_t i = 0; i < n; ++i) {
        for (uint32_t j = 0; j < n; ++j) {
            if (i == j || counted[i].place == counted[j].place) continue;
            if (teams && counted[i].team == counted[j].team) continue; // only against the other team
            const bool ahead = counted[i].place < counted[j].place;
            counted[i].change += Curve(ctx, ahead, counted[i].before, counted[j].before); // (a loss comes back negative)
        }
    }
    for (uint32_t i = 0; i < n; ++i) {
        Rating& r = g_ratings[counted[i].id];
        int32_t& value = battle ? r.battle : r.race;
        value = std::clamp(counted[i].before + counted[i].change, kMin, kMax);
        g_lastChange[counted[i].player - 1] = value - counted[i].before;
        g_lastVr[counted[i].player - 1] = value;
        g_lastCounted = true;
        if (Probe()) {
            RT_LOGF("vr", "%s: player %u place %u team %d: %d -> %d (%+d)%c", battle ? "battle" : "race", counted[i].player,
                    counted[i].place, counted[i].team, counted[i].before, value, value - counted[i].before, 10);
        }
    }
    Save(g_ratings);
}
} // namespace vr
