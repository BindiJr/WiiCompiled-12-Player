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

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>

uint32_t ResultsExportPlayerNumber(uint32_t scenario, uint32_t racer); // results_export.cpp: 1-12, 0 for a CPU
namespace front_end {
std::string TagOf(uint32_t port); // menu_front_end.part.h: player `port`'s name tag, or empty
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

struct Rating {
    int32_t race = kStart;
    int32_t battle = kStart;
};
std::mutex g_lock;                         // the table: the game thread reads and updates it, a short-lived thread saves it
std::map<std::string, Rating> g_ratings;   // by tag id
bool g_loaded = false;
std::array<int32_t, kPlayers> g_lastChange{};
bool g_lastCounted = false;

std::filesystem::path File() { return RuntimeConfigFile::ApplicationDataDirectory() / "Stats" / "vr.txt"; }

// "<tag id> <race VR> <battle VR>" a line.
void LoadOnce() {
    if (g_loaded) return;
    g_loaded = true;
    std::ifstream in(File());
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        std::string id;
        Rating r;
        if (row >> id >> r.race >> r.battle) {
            r.race = std::clamp(r.race, kMin, kMax);
            r.battle = std::clamp(r.battle, kMin, kMax);
            g_ratings[id] = r;
        }
    }
}

void Save(std::map<std::string, Rating> table) {
    std::thread([table = std::move(table)] {
        std::error_code error;
        const std::filesystem::path file = File(), tmp = file.string() + ".tmp";
        std::filesystem::create_directories(file.parent_path(), error);
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            for (const auto& [id, r] : table) out << id << ' ' << r.race << ' ' << r.battle << '\n';
            if (!out) {
                RT_LOGF("vr", "could not write %s%c", tmp.string().c_str(), 10);
                return;
            }
        }
        std::filesystem::rename(tmp, file, error);
        if (error) RT_LOGF("vr", "could not replace %s%c", file.string().c_str(), 10);
    }).detach();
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
    const std::string id = tag.empty() ? std::string() : front_end_profiles::IdOf(tag);
    if (id.empty()) return -1;
    std::lock_guard<std::mutex> hold(g_lock);
    LoadOnce();
    const auto it = g_ratings.find(id);
    return it == g_ratings.end() ? kStart : battle ? it->second.battle : it->second.race;
}

int32_t LastChange(uint32_t player) { return player < kPlayers ? g_lastChange[player] : 0; }
bool LastRaceCounted() { return g_lastCounted; }

void OnRaceEnd(CpuContext* ctx, uint32_t scenarioAddress) {
    ProbeCurvesOnce(ctx);
    g_lastChange.fill(0);
    g_lastCounted = false;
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
        const std::string id = tag.empty() ? std::string() : front_end_profiles::IdOf(tag);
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
        g_lastCounted = true;
        if (Probe()) {
            RT_LOGF("vr", "%s: player %u place %u team %d: %d -> %d (%+d)%c", battle ? "battle" : "race", counted[i].player,
                    counted[i].place, counted[i].team, counted[i].before, value, value - counted[i].before, 10);
        }
    }
    Save(g_ratings);
}
} // namespace vr
