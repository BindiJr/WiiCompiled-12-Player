// Race stats (docs/8-player/114-race-stats.md): what happens in each race, per racer and per name tag, for analytics
// and for fun. On by default (Dec 23, 2026); MKW_RACE_STATS=0 turns it off, MKW_RACE_STATS=probe also logs
// the raw arguments of each hook's first calls (how the offsets in section 1 of the doc were checked).
//
// Read only: every hook calls the game's own function and changes nothing in the game.
// No allocation and no file work on the game thread during a race: totals are a fixed array, events go in a fixed
// buffer (kEvents; a full buffer counts the overflow). At race end (RacedataScenario::UpdatePoints, results_export.cpp)
// both are copied to a writer thread, which writes:
//   <user data>/Stats/races/<YYYY-MM>/<time>_<mode>_<course>.jsonl   header line, racer lines, then one line per event
//   <user data>/Stats/tags/<tag id>.jsonl                             one summary line per race the tag played
// A guest (a player with no tag) or a CPU has no tag id: the race file says so ("guest": "Guest P5" / "cpu": true) and no
// tag file is written for them.
// The race file is written as .tmp and renamed over (whole or absent); tag lines are appended with one write each.
//
// Sources (PAL addresses; USA in the doc):
//   step sample   Item::Manager::Update (80799850), once per race step: place, kart state bits, speed, the
//                 drafting charge, the offroad factor, the held item.
//   hits          Kart::Damage::SetDamage (805675DC), Item::Obj::OnPlayerCollision (807A3790)
//   items lost    Item::Player::LoseItemFromDmg (80798A30)
//   falls         Kart::Collision::ActivateOOB (80573B00)
//   mini-turbos   Kart::Movement::ReleaseMT (80582F9C)
//   battle        GMDataBalloonBattle::OnItemCollision / OnKartCollision / OnOOBCollision (80538770 / 80538994 /
//                 80538BC0), GMDataCoinBattle::OnItemCollision / OnKartCollision / OnOOBCollision (80539A90 / 80539B30 /
//                 80539BE8)

#include "abi_bridge.h"
#include "env_switches.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "mkw/guest_types.h"
#include "runtime_config.h"
#include "runtime_log.h"

#include "cup_twist.h"
#include "eight_view_race_table.h"
#include "front_end_profiles.h"
#include "race_recorder.h"
#include "vr.h"

#include <vector>
#include <type_traits>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// results_export.cpp: names and the player number of a racer
std::string ResultsExportCourseName(uint32_t course);
std::string ResultsExportCharacterName(uint32_t character);
std::string ResultsExportVehicleName(uint32_t vehicle);
std::string ResultsExportModeName(uint32_t scenario);
std::string ResultsExportSetId(uint32_t& race); // the set's id and this race's number in it, or empty
uint32_t ResultsExportPlayerNumber(uint32_t scenario, uint32_t racer);
namespace front_end {
bool SeatElsewhere(uint32_t port); // menu_front_end.part.h: that player is another linked game's (doc 130)
std::string TagOf(uint32_t port); // menu_front_end.part.h: player `port`'s name tag, or empty
bool SuddenDeath(); // the race that settles a night level on cups (doc 115)
}

namespace race_stats {
namespace {

constexpr uint32_t kRacers = mkw::kRacerCount;
constexpr size_t kEvents = 8192;
constexpr uint32_t kFormat = 1;

// KartStatus words (guest_types.h; Kinoko KartState bit numbers).
constexpr uint32_t kWallStart = 1u << 14;   // +0x4: a wall touched this step (Kinoko WallCollisionStart)
constexpr uint32_t kMushroomBoost = 1u << 26; // +0x4: Kinoko MushroomBoost
// KartMove fields (read from the translated code: Kart::Link::GetEngineSpeed reads +0x20; Kart::Movement::UpdateOffroad
// writes the surface speed factor at +184; UpdateSlipStream writes the drafting state +236 and charge +240).
constexpr uint32_t kMoveSpeed = 0x20;
constexpr uint32_t kMoveSurfaceFactor = 184;
constexpr uint32_t kMoveSlipCharge = 240;
constexpr uint32_t kPlaceHold = 60;          // steps (1 s) a place must hold to count in gained / lost / best / worst
constexpr uint32_t kLapsMax = 10;
constexpr uint32_t kObjOwner = 0xC;          // Item::Obj: u8 owner racer, 0-based (Dec 23 probe)

enum Kind : uint8_t {
    kPlace = 1, // racer's place changed: place = new, value = old
    kGot,       // item = id, value = count
    kUsed,      // item = id, value = how many
    kLost,      // item = id, value = how many (to a hit)
    kTouch,     // an item met the racer: other = its owner, item = the object's kind (raw, doc 114)
    kHit,       // damage: value = damage type, other = owner of the last item that touched it this step (or 0xFF)
    kFall,
    kMiniTurbo,
    kWall,
    kTrick,
    kBattleItem, // raw arguments of the battle hooks: other/item/value as the probe settles them
    kBattleKart,
    kBattleFall,
};
const char* KindName(uint8_t k) {
    static constexpr const char* kNames[] = {"?", "place", "got", "used", "lost", "touch", "hit", "fall", "mt",
                                            "wall", "trick", "battle-item", "battle-kart", "battle-fall"};
    return k < std::size(kNames) ? kNames[k] : "?";
}
constexpr std::array<const char*, 19> kItems{{
    "green", "red", "banana", "fake", "mushroom", "triple-mushroom", "bomb", "blue", "lightning", "star", "golden",
    "mega", "blooper", "pow", "cloud", "bullet", "triple-green", "triple-red", "triple-banana",
}};
std::string ItemName(uint32_t id) { return id < kItems.size() ? kItems[id] : "item" + std::to_string(id); }
// An item object's kind (obj +0x4) is its own numbering, not the held item's: 1 red and 5 blue are known
// (name_balloons.part.h); 0 green, 3 mushroom and 7 fake box matched their throwers in the Dec 23 probe; the rest
// follow the same list (the decomp's ItemObjId order).
constexpr std::array<const char*, 15> kObjs{{
    "green", "red", "banana", "mushroom", "star", "blue", "lightning", "fake", "mega", "bomb", "blooper", "pow",
    "golden", "bullet", "cloud",
}};
std::string ObjName(uint32_t id) { return id < kObjs.size() ? kObjs[id] : "obj" + std::to_string(id); }

struct Event {
    uint32_t step;
    uint8_t kind, racer, other, item;
    uint8_t place, otherPlace;
    uint16_t value;
    uint32_t extra;
};
static_assert(sizeof(Event) == 16);

struct Totals {
    uint32_t steps = 0, boostSteps = 0, mushroomSteps = 0, airSteps = 0, wheelieSteps = 0, offroadSteps = 0,
             draftSteps = 0, firstSteps = 0;
    uint32_t walls = 0, tricks = 0, miniTurbos = 0, falls = 0, got = 0, used = 0, lost = 0, hitsTaken = 0, hitsDealt = 0,
             selfHits = 0, blueSent = 0, gained = 0, dropped = 0;
    uint32_t finishStep = 0;
    float distance = 0.0f, topSpeed = 0.0f;
    uint8_t bestPlace = 0, worstPlace = 0, lastPlace = 0, itemId = 0, itemCount = 0;
    bool finished = false;
    uint32_t prevFlags0 = 0, prevFlags1 = 0;
    // Places that count: a place is taken once held kPlaceHold steps (the start and close fights shuffle every step).
    uint8_t heldPlace = 0, candPlace = 0;
    uint32_t candSince = 0;

    float prevSlip = 0.0f;
    std::array<uint16_t, kItems.size()> usedBy{};
};

struct State {
    bool active = false;
    uint32_t lastStage = 0;
    uint32_t step = 0;
    uint32_t racers = 0;
    std::array<Totals, kRacers> t{};
    std::array<uint32_t, kRacers> lostItemStep{};
    std::array<uint32_t, kRacers> touchStep{};
    std::array<uint8_t, kRacers> touchOwner{};
    std::array<uint8_t, kRacers> touchItem{};
    std::array<uint32_t, kRacers> damageStep{};
    std::array<uint32_t, kRacers> touchObj{};
    std::array<uint32_t, kRacers> trickStep{};
    std::array<uint32_t, 32> edges0{}, edges1{}; // probe mode: rising edges per flag bit, all racers
    uint32_t count = 0, overflow = 0;
};
State g;
bool g_ended = false; // the race ended (results): no new one until the stage goes back (the next race's start)
Event g_events[kEvents]; // the game thread's; copied at race end

int Mode() { // 0 off, 1 on (the default), 2 probe
    static const int mode = [] {
        const char* v = EnvSwitches::Get("MKW_RACE_STATS");
        if (v == nullptr || *v == 0) return 1;
        if (std::strcmp(v, "0") == 0) return 0;
        return std::strcmp(v, "probe") == 0 ? 2 : 1;
    }();
    return mode;
}

// The hooks run when the recorder is on or a cup twist is set: the twist's coins are counted from the same hooks, also
// with MKW_RACE_STATS=0 (then nothing is written).
bool Running() { return Mode() != 0 || cup_twist::CurrentTwist() != cup_twist::Twist::Off; }

uint8_t PlaceOf(uint32_t r) { return r < kRacers ? g.t[r].lastPlace : 0; }
std::array<uint8_t, kRacers> Places() {
    std::array<uint8_t, kRacers> p{};
    for (uint32_t r = 0; r < kRacers; ++r) p[r] = g.t[r].lastPlace;
    return p;
}

void Add(uint8_t kind, uint32_t racer, uint32_t other, uint32_t item, uint32_t value, uint32_t extra = 0) {
    if (g.count >= kEvents) {
        ++g.overflow;
        return;
    }
    Event& e = g_events[g.count++];
    e.step = g.step;
    e.kind = kind;
    e.racer = static_cast<uint8_t>(racer);
    e.other = static_cast<uint8_t>(other);
    e.item = static_cast<uint8_t>(item);
    e.place = PlaceOf(racer);
    e.otherPlace = PlaceOf(other);
    e.value = static_cast<uint16_t>(std::min<uint32_t>(value, 0xFFFF));
    e.extra = extra;
}

void Begin(uint32_t racers, uint32_t scenario) {
    g = State{};
    g.active = true;
    g.racers = racers;
    const mkw::RaceScenario race(scenario);
    const mkw::Settings settings = race.Settings();
    const bool teams = (settings.ModeFlags().Get() & mkw::Settings::kModeFlagTeams) != 0;
    std::array<int8_t, kRacers> team{};
    team.fill(-1);
    for (uint32_t r = 0; teams && r < racers; ++r) team[r] = static_cast<int8_t>(race.Player(r).Team().Get() & 1);
    cup_twist::RaceBegin(racers, settings.GameMode().Get() == mkw::Settings::kGameModeBattle, team);
}

// The racer a kart sub-object belongs to (its first word is the KartPointers*), or kRacers.
uint32_t RacerOfKartPart(uint32_t part) {
    if (!mkw::IsGuestPointer(part)) return kRacers;
    const mkw::KartParams params = mkw::KartProxy(part).Pointers().Params();
    const uint32_t r = params.Valid() ? params.PlayerIndex().Get() : kRacers;
    return r < kRacers ? r : kRacers;
}

float ReadFloat(uint32_t address) {
    const uint32_t bits = Memory::Read32(address);
    float f;
    std::memcpy(&f, &bits, sizeof(f));
    return f;
}

// probe: the first calls of each hook, raw.
void Probe(const char* what, const CpuContext* ctx, uint32_t dump = 0, uint32_t dumpBytes = 0) {
    if (Mode() != 2) return;
    static std::array<std::pair<const char*, uint32_t>, 32> s_seen{};
    uint32_t* seen = nullptr;
    for (auto& [name, n] : s_seen) {
        if (name == what || name == nullptr) {
            name = what;
            seen = &n;
            break;
        }
    }
    if (seen == nullptr || (*seen)++ >= 24) return;
    std::string hex;
    char b[8];
    for (uint32_t i = 0; mkw::IsGuestPointer(dump) && i < dumpBytes; ++i) {
        std::snprintf(b, sizeof(b), i % 4 == 0 ? " %02X" : "%02X", Memory::Read8(dump + i));
        hex += b;
    }
    RT_LOGF("race-stats", "probe %s step %u: r3 %08X r4 %08X r5 %08X r6 %08X r7 %08X r8 %08X |%s%c", what, g.step,
            ctx->gpr[3], ctx->gpr[4], ctx->gpr[5], ctx->gpr[6], ctx->gpr[7], ctx->gpr[8], hex.c_str(), 10);
}

void Sample() {
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    if (!info.Valid() || info.PlayersArray() == 0) return;
    const uint32_t stage = info.RaceStage().Get();
    const uint32_t scenario = mkw::Racedata::Get().Valid() ? mkw::Racedata::Get().Race().Address() : 0;
    if (scenario == 0) return;
    // A new race: the first step of one, or the stage going back (a race quit, a restart).
    if ((!g.active && !g_ended) || stage < g.lastStage) {
        g_ended = false;
        Begin(std::min<uint32_t>(Memory::Read8(scenario + 4), kRacers), scenario);
    }
    g.lastStage = stage;
    if (stage != mkw::Raceinfo::kStageRace) return;
    ++g.step;
    const mkw::KartObjectManager karts = mkw::KartObjectManager::Get();
    const mkw::item::Manager items = mkw::item::Manager::Get();
    for (uint32_t r = 0; r < g.racers; ++r) {
        const mkw::RaceinfoPlayer ip = info.Player(r);
        if (!ip.Valid()) continue;
        Totals& t = g.t[r];
        const uint8_t place = ip.Position().Get();
        if (place != 0 && place != t.lastPlace) { // raw: every change is an event
            const uint8_t old = t.lastPlace;
            t.lastPlace = place; // first: Add reads it as the event's place (until Dec 27, 2026 "p" was the old place too)
            if (old != 0) Add(kPlace, r, 0xFF, 0, old);
        }
        if (place != 0 && !t.finished) { // counted: only a place held for kPlaceHold steps
            if (place != t.candPlace) {
                t.candPlace = place;
                t.candSince = g.step;
            }
            if (g.step - t.candSince + 1 >= kPlaceHold && t.candPlace != t.heldPlace) {
                const uint8_t now = t.candPlace;
                if (t.heldPlace != 0) (now < t.heldPlace ? t.gained : t.dropped) += now < t.heldPlace ? t.heldPlace - now : now - t.heldPlace;
                t.heldPlace = now;
                t.bestPlace = t.bestPlace == 0 ? now : std::min(t.bestPlace, now);
                t.worstPlace = std::max(t.worstPlace, now);
            }
        }
        if (ip.Finished()) {
            if (!t.finished) {
                t.finished = true;
                t.finishStep = g.step;
            }
            continue;
        }
        ++t.steps;
        t.firstSteps += place == 1;
        const mkw::KartStatus st = karts.Valid() ? karts.Status(r) : mkw::KartStatus();
        if (st.Valid()) {
            const uint32_t f0 = st.Flags0().Get(), f1 = st.Flags1().Get();
            const bool boost = (f0 & mkw::KartStatus::kBoost) != 0;
            t.boostSteps += boost;
            t.mushroomSteps += (f0 & kMushroomBoost) != 0;
            t.airSteps += st.Airtime().Get() > 0;
            t.wheelieSteps += (f0 & mkw::KartStatus::kWheelie) != 0;
            if ((f0 & kWallStart) != 0 && (t.prevFlags0 & kWallStart) == 0) {
                ++t.walls;
                Add(kWall, r, 0xFF, 0, 0);
            }
            const mkw::KartMove mv = karts.Move(r);
            if (mv.Valid()) {
                const float speed = std::fabs(ReadFloat(mv.Address() + kMoveSpeed));
                if (std::isfinite(speed) && speed < 1000.0f) {
                    t.distance += speed;
                    t.topSpeed = std::max(t.topSpeed, speed);
                }
                const float surface = ReadFloat(mv.Address() + kMoveSurfaceFactor);
                t.offroadSteps += (f0 & mkw::KartStatus::kTouchingGround) != 0 && !boost && surface > 0.0f && surface < 0.95f;
                const float slip = ReadFloat(mv.Address() + kMoveSlipCharge);
                t.draftSteps += slip > t.prevSlip;
                if (slip > t.prevSlip) cup_twist::OnDraftStep(r);
                t.prevSlip = slip;
            }
            if (Mode() == 2) {
                for (uint32_t b = 0; b < 32; ++b) {
                    g.edges0[b] += ((f0 & ~t.prevFlags0) >> b) & 1;
                    g.edges1[b] += ((f1 & ~t.prevFlags1) >> b) & 1;
                }
            }
            t.prevFlags0 = f0;
            t.prevFlags1 = f1;
        }
        const mkw::item::Player item = items.Valid() ? items.PlayerFor(r) : mkw::item::Player();
        if (item.Valid()) {
            const uint32_t id = item.ItemId().Get(), count = item.ItemCount().Get();
            if (count > t.itemCount || (count > 0 && id != t.itemId && t.itemCount == 0)) {
                ++t.got;
                Add(kGot, r, 0xFF, id, count);
            } else if (count < t.itemCount) {
                const uint32_t n = t.itemCount - count;
                if (g.lostItemStep[r] != 0 && g.step - g.lostItemStep[r] <= 1) {
                    t.lost += n;
                    Add(kLost, r, 0xFF, t.itemId, n);
                } else {
                    t.used += n;
                    if (t.itemId < t.usedBy.size()) t.usedBy[t.itemId] = static_cast<uint16_t>(t.usedBy[t.itemId] + n);
                    t.blueSent += t.itemId == 7 ? n : 0;
                    Add(kUsed, r, 0xFF, t.itemId, n);
                    cup_twist::OnItemUsed(r, t.itemId, g.step);
                }
            }
            t.itemId = static_cast<uint8_t>(count > 0 ? id : t.itemId);
            t.itemCount = static_cast<uint8_t>(std::min<uint32_t>(count, 255));
        }
    }
    cup_twist::OnStep(g.step, Places());
}

// ---- writing (the writer thread) ----

struct Racer {
    uint32_t racer = 0, player = 0, character = 0, vehicle = 0, place = 0, points = 0, total = 0;
    int32_t team = -1, timeMs = -1;
    bool finished = false, estimated = false, modern = false;
    float completion = 0.0f;
    std::array<uint32_t, kLapsMax> splits{}; // the game's lap splits: race time (ms) at each line crossing, 0 = not reached
    std::string tag, tagId;
    int32_t vr = -1, vrChange = 0; // the tag's VR after this race and the change, when the race counted for it (vr.h)
};
struct Snapshot {
    State state;
    std::unique_ptr<Event[]> events;
    std::array<Racer, kRacers> racers;
    std::string mode, course;
    uint32_t courseId = 0, raceNumber = 0, engine = 0, players = 0, laps = 0, setRace = 0;
    bool battle = false, suddenDeath = false;
    std::string setId;
    cup_twist::Twist twist = cup_twist::Twist::Off; // the race's cup twist (doc 114 section 7)
    std::array<uint8_t, kRacers> coins{};
    std::time_t when = 0;
    std::shared_ptr<race_recorder::Recording> recording; // what it takes to run the race again (doc 125), or null
    // Filled by Tally() on the writer thread, from the events (so a cut-short race undercounts them).
    std::array<std::map<std::string, uint16_t>, kRacers> hitBy{};   // item, "kart" or "other": adds up to hitsTaken
    std::array<std::map<std::string, uint16_t>, kRacers> otherTypes{}; // the "other" hits by damage type
    std::array<std::array<uint16_t, kObjs.size()>, kRacers> hitWith{};
    std::array<std::array<uint16_t, kRacers>, kRacers> hitsFrom{}; // [victim][attacker]
    std::array<uint16_t, kRacers> balloonsPopped{}, balloonsLost{};
};

constexpr uint32_t kByTiming = 0x80000000u; // event extra: the attacker was matched by timing, not by an item touch
constexpr uint32_t kDamageLightning = 10, kDamagePow = 11; // SetDamage types seen with no touch (Dec 23 probe)
constexpr uint32_t kDamageKart = 3;
constexpr uint32_t kDamageCloud = 17; // the thundercloud's strike on whoever has it at the end (Dec 27)

// Area items hit with no item touch: give the hit to the racer who used the item (lightning: the same step +-3;
// POW: the last POW used in the 4 s before, it shakes first). Then counts hits by item and by attacker.
void Tally(Snapshot& s) {
    Event* ev = s.events.get();
    const uint32_t n = s.state.count;
    for (uint32_t i = 0; i < n; ++i) {
        Event& e = ev[i];
        if (e.kind != kHit || e.other != 0xFF || (e.value != kDamageLightning && e.value != kDamagePow)) continue;
        const uint8_t want = e.value == kDamageLightning ? 8 : 13; // held-item ids: lightning, pow
        uint32_t best = 0xFF, bestStep = 0;
        for (uint32_t j = 0; j < n; ++j) {
            const Event& u = ev[j];
            if (u.kind != kUsed || u.item != want || u.racer == e.racer) continue;
            const bool fits = want == 8 ? (u.step + 3 >= e.step && u.step <= e.step + 3)
                                        : (u.step <= e.step && e.step - u.step <= 240);
            if (fits && (best == 0xFF || u.step > bestStep)) {
                best = u.racer;
                bestStep = u.step;
            }
        }
        if (best == 0xFF) continue;
        e.other = static_cast<uint8_t>(best);
        e.otherPlace = 0;
        e.item = static_cast<uint8_t>(want == 8 ? 6 : 11); // object kinds: lightning, pow
        e.extra |= kByTiming;
        ++s.state.t[best].hitsDealt;
    }
    for (uint32_t i = 0; i < n; ++i) {
        const Event& e = ev[i];
        if (e.racer >= kRacers) continue;
        if (e.kind == kHit) {
            // What hit: the item that touched (or was matched by timing), else kart contact (damage type 3: a star,
            // mega or bullet kart; repeats while they overlap), else "other" with its damage type (course objects and
            // the rest, not named yet; doc 114).
            if (e.item < kObjs.size()) ++s.hitBy[e.racer][kObjs[e.item]];
            else if (e.value == kDamageKart) ++s.hitBy[e.racer]["kart"];
            else if (e.value == kDamageCloud) ++s.hitBy[e.racer]["cloud"];
            else {
                ++s.hitBy[e.racer]["other"];
                ++s.otherTypes[e.racer][std::to_string(e.value)];
            }
            if (e.other < kRacers && e.other != e.racer) {
                if (e.item < kObjs.size()) ++s.hitWith[e.other][e.item];
                ++s.hitsFrom[e.racer][e.other];
            }
        } else if (e.kind == kBattleItem && e.other < kRacers) {
            ++s.balloonsLost[e.racer];
            if (e.other != e.racer) ++s.balloonsPopped[e.other];
        }
    }
}

std::string Json(const std::string& s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) >= 0x20) out += c;
    }
    return out + "\"";
}
std::string Fmt(const char* format, double v) {
    char text[32];
    std::snprintf(text, sizeof(text), format, v);
    return text;
}

std::string RacerSummary(const Snapshot& s, uint32_t r, const std::string& file) {
    const Totals& t = s.state.t[r];
    const Racer& x = s.racers[r];
    std::string o = "{\"v\":" + std::to_string(kFormat) + ",\"race\":" + Json(file) + ",\"racer\":" + std::to_string(r + 1);
    o += ",\"player\":" + std::to_string(x.player);
    if (s.twist != cup_twist::Twist::Off) o += ",\"twist\":" + Json(cup_twist::TwistName(s.twist)) + ",\"coins\":" + std::to_string(s.coins[r]);
    if (!x.tagId.empty()) o += ",\"tag\":{\"id\":\"" + x.tagId + "\",\"name\":" + Json(x.tag) + "}";
    else if (!x.tag.empty()) o += ",\"tag\":{\"id\":null,\"name\":" + Json(x.tag) + "}"; // ids file unreadable: no tag file
    else if (x.player != 0) o += ",\"guest\":" + Json("Guest P" + std::to_string(x.player));
    else o += ",\"cpu\":true";
    if (x.vr >= 0) o += ",\"vr\":" + std::to_string(x.vr) + ",\"vrChange\":" + std::to_string(x.vrChange);
    if (s.suddenDeath) o += ",\"suddenDeath\":true";
    o += ",\"mode\":" + Json(s.mode) + ",\"course\":" + Json(s.course) + ",\"racers\":" + std::to_string(s.state.racers);
    o += ",\"players\":" + std::to_string(s.players) + ",\"drift\":" + (x.modern ? "\"modern\"" : "\"classic\"");
    o += std::string(",\"finished\":") + (x.finished ? "true" : "false");
    // The race ended before this racer reached the line (the game, or the test switch, gave a time): an estimate.
    if (x.estimated) o += ",\"finishEstimated\":true";
    if (!s.setId.empty()) o += ",\"set\":" + Json(s.setId) + ",\"setRace\":" + std::to_string(s.setRace);
    o += ",\"character\":" + Json(ResultsExportCharacterName(x.character)) + ",\"vehicle\":" + Json(ResultsExportVehicleName(x.vehicle));
    if (x.team >= 0) o += std::string(",\"team\":") + (x.team == 0 ? "\"red\"" : "\"blue\"") /* team 0 is drawn red */;
    o += ",\"place\":" + std::to_string(x.place) + ",\"points\":" + std::to_string(x.points) + ",\"total\":" + std::to_string(x.total);
    if (x.timeMs >= 0) o += ",\"timeMs\":" + std::to_string(x.timeMs);
    const auto sec = [](uint32_t steps) { return Fmt("%.2f", steps / 60.0); };
    o += ",\"raceSec\":" + sec(t.steps) + ",\"firstSec\":" + sec(t.firstSteps) + ",\"boostSec\":" + sec(t.boostSteps);
    o += ",\"mushroomBoostSec\":" + sec(t.mushroomSteps) + ",\"airSec\":" + sec(t.airSteps) + ",\"wheelieSec\":" + sec(t.wheelieSteps);
    o += ",\"offroadSec\":" + sec(t.offroadSteps) + ",\"draftSec\":" + sec(t.draftSteps);
    if (!s.battle) { // lap times: the game's own splits (the last one is the finish time), laps completed only
        o += ",\"lapsMs\":[";
        uint32_t prev = 0;
        for (uint32_t i = 0; i < kLapsMax && i < s.laps && x.splits[i] > prev; ++i) {
            o += (i ? "," : "") + std::to_string(x.splits[i] - prev);
            prev = x.splits[i];
        }
        o += "]";
    }
    o += ",\"distance\":" + Fmt("%.0f", t.distance) + ",\"topSpeed\":" + Fmt("%.1f", t.topSpeed);
    o += ",\"bestPlace\":" + std::to_string(t.bestPlace) + ",\"worstPlace\":" + std::to_string(t.worstPlace);
    o += ",\"placesGained\":" + std::to_string(t.gained) + ",\"placesLost\":" + std::to_string(t.dropped);
    o += ",\"walls\":" + std::to_string(t.walls); // bit 14 rose with bit 6 in 3 probes (0 on Luigi Circuit, 30 on DK Summit)
    o += ",\"tricks\":" + std::to_string(t.tricks); // Kart::Trick::Start / TrickBike::Start (doc 114)
    o += ",\"miniTurbos\":" + std::to_string(t.miniTurbos);
    o += ",\"falls\":" + std::to_string(t.falls) + ",\"itemsGot\":" + std::to_string(t.got) + ",\"itemsUsed\":" + std::to_string(t.used);
    o += ",\"itemsLost\":" + std::to_string(t.lost) + ",\"blueShellsSent\":" + std::to_string(t.blueSent);
    o += ",\"hitsTaken\":" + std::to_string(t.hitsTaken) + ",\"hitsDealt\":" + std::to_string(t.hitsDealt) + ",\"selfHits\":" + std::to_string(t.selfHits);
    o += ",\"used\":{";
    bool first = true;
    for (size_t i = 0; i < t.usedBy.size(); ++i) {
        if (t.usedBy[i] == 0) continue;
        o += (first ? "" : ",") + Json(kItems[i]) + ":" + std::to_string(t.usedBy[i]);
        first = false;
    }
    o += "}";
    const auto byObj = [&](const char* key, const std::array<uint16_t, kObjs.size()>& a) {
        o += std::string(",\"") + key + "\":{";
        bool any = false;
        for (size_t i = 0; i < a.size(); ++i) {
            if (a[i] == 0) continue;
            o += (any ? "," : "") + Json(kObjs[i]) + ":" + std::to_string(a[i]);
            any = true;
        }
        o += "}";
    };
    const auto byName = [&](const char* key, const std::map<std::string, uint16_t>& m) {
        o += std::string(",\"") + key + "\":{";
        bool any = false;
        for (const auto& [k, v] : m) {
            o += (any ? "," : "") + Json(k) + ":" + std::to_string(v);
            any = true;
        }
        o += "}";
    };
    byName("hitBy", s.hitBy[r]);
    if (!s.otherTypes[r].empty()) byName("otherHitTypes", s.otherTypes[r]);
    byObj("hitWith", s.hitWith[r]);
    uint32_t nemesis = 0xFF, most = 0;
    for (uint32_t a = 0; a < s.state.racers; ++a) {
        if (s.hitsFrom[r][a] > most) {
            most = s.hitsFrom[r][a];
            nemesis = a;
        }
    }
    if (nemesis != 0xFF) o += ",\"nemesis\":{\"racer\":" + std::to_string(nemesis + 1) + ",\"hits\":" + std::to_string(most) + "}";
    if (s.mode == "balloon") {
        o += ",\"balloonsPopped\":" + std::to_string(s.balloonsPopped[r]) + ",\"balloonsLost\":" + std::to_string(s.balloonsLost[r]);
    } else if (s.mode == "coin") { // a hit that made the victim drop coins (how many is not read)
        o += ",\"coinHitsDealt\":" + std::to_string(s.balloonsPopped[r]) + ",\"coinHitsTaken\":" + std::to_string(s.balloonsLost[r]);
    }
    return o + "}";
}

std::mutex g_writeLock;

void AppendLine(const std::filesystem::path& file, const std::string& line) {
    std::ofstream out(file, std::ios::binary | std::ios::app);
    const std::string whole = line + "\n";
    out.write(whole.data(), static_cast<std::streamsize>(whole.size())); // one write: a crash leaves at most a torn last line
    out.flush();
}

void Write(std::shared_ptr<Snapshot> s) {
    const std::lock_guard<std::mutex> lock(g_writeLock);
    Tally(*s);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &s->when);
#else
    localtime_r(&s->when, &local);
#endif
    char month[16], stamp[40];
    std::strftime(month, sizeof(month), "%Y-%m", &local);
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
    std::string course;
    for (const char c : s->course) course += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(c)) : (course.empty() || course.back() == '-' ? '\0' : '-');
    course.erase(std::remove(course.begin(), course.end(), '\0'), course.end());
    const std::filesystem::path root = RuntimeConfigFile::ApplicationDataDirectory() / "Stats";
    const std::string name = std::string(stamp) + "_" + s->mode + "_" + course + ".jsonl";
    const std::filesystem::path dir = root / "races" / month;
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    std::filesystem::create_directories(root / "tags", error);
    const std::string fileRef = std::string("races/") + month + "/" + name;

    std::string text = "{\"v\":" + std::to_string(kFormat) + ",\"type\":\"race\",\"mode\":" + Json(s->mode) + ",\"course\":" +
                       Json(s->course) + ",\"courseId\":" + std::to_string(s->courseId) + ",\"cc\":" + std::to_string(s->engine) +
                       ",\"raceNumber\":" + std::to_string(s->raceNumber) + ",\"set\":" + Json(s->setId) + ",\"setRace\":" + std::to_string(s->setRace) + ",\"laps\":" + std::to_string(s->battle ? 0 : s->laps) + ",\"racers\":" + std::to_string(s->state.racers) +
                       ",\"steps\":" + std::to_string(s->state.step) + ",\"events\":" + std::to_string(s->state.count) +
                       ",\"eventsDropped\":" + std::to_string(s->state.overflow) + ",\"cutShort\":" + (s->state.overflow != 0 ? "true" : "false") +
                       ",\"players\":" + std::to_string(s->players) +
                       (s->twist != cup_twist::Twist::Off ? std::string(",\"twist\":") + Json(cup_twist::TwistName(s->twist)) : std::string()) +
                       (s->suddenDeath ? ",\"suddenDeath\":true" : "") +
                       ",\"stepsPerSecond\":60}\n";
    for (uint32_t r = 0; r < s->state.racers; ++r) {
        text += RacerSummary(*s, r, fileRef) + "\n";
    }
    for (uint32_t i = 0; i < s->state.count; ++i) {
        const Event& e = s->events[i];
        text += "{\"t\":" + std::to_string(e.step) + ",\"k\":\"" + KindName(e.kind) + "\",\"r\":" + std::to_string(e.racer + 1);
        if (e.other < kRacers) text += ",\"o\":" + std::to_string(e.other + 1) + ",\"op\":" + std::to_string(e.otherPlace);
        if (e.kind == kGot || e.kind == kUsed || e.kind == kLost) text += ",\"item\":" + Json(ItemName(e.item));
        else if ((e.kind == kTouch || e.kind == kHit) && e.item != 0xFF) text += ",\"item\":" + Json(ObjName(e.item));
        text += ",\"p\":" + std::to_string(e.place) + ",\"n\":" + std::to_string(e.value);
        if ((e.extra & kByTiming) != 0) text += ",\"from\":\"timing\"";
        if ((e.extra & ~kByTiming) != 0) text += ",\"x\":" + std::to_string(e.extra & ~kByTiming);
        text += "}\n";
    }
    const std::filesystem::path file = dir / name, tmp = dir / (name + ".tmp");
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) {
            RT_LOGF("race-stats", "could not write %s%c", tmp.string().c_str(), 10);
            return;
        }
    }
    std::filesystem::rename(tmp, file, error);
    if (s->recording) {
        std::string details = "\"date\":" + Json(stamp) + ",\"log\":" + Json(name) + ",\"mode\":" + Json(s->mode) + ",\"course\":" + Json(s->course) +
                              ",\"courseId\":" + std::to_string(s->courseId) + ",\"twist\":" + Json(cup_twist::TwistName(s->twist)) +
                              ",\"players\":" + std::to_string(s->players) + ",\"racers\":[";
        for (uint32_t r = 0; r < s->state.racers; ++r) { // (player 0: a CPU; no tag: a guest)
            const Racer& x = s->racers[r];
            details += (r == 0 ? "" : ",") + ("{\"player\":" + std::to_string(x.player)) +
                       (x.tagId.empty() ? std::string() : ",\"id\":" + Json(x.tagId) + ",\"name\":" + Json(x.tag)) +
                       ",\"character\":" + std::to_string(x.character) + ",\"vehicle\":" + std::to_string(x.vehicle) +
                       ",\"team\":" + std::to_string(x.team) + ",\"place\":" + std::to_string(x.place) +
                       ",\"timeMs\":" + std::to_string(x.timeMs) + "}";
        }
        std::filesystem::path replay = file;
        race_recorder::WriteFile(*s->recording, replay.replace_extension(".mkwrace"), details + "]");
        s->recording.reset();
    }
    for (uint32_t r = 0; r < s->state.racers; ++r) {
        if (!s->racers[r].tagId.empty()) AppendLine(root / "tags" / (s->racers[r].tagId + ".jsonl"), RacerSummary(*s, r, fileRef));
    }
    RT_LOGF("race-stats", "written: %s (%u events, %u dropped)%c", file.string().c_str(), s->state.count, s->state.overflow, 10);
}

// The set: the results export's (the same id as its files, "<set start>_<mode>"), or the same rule kept here when it
// is off: a set starts at the game's race number 0, a change of mode, or a race number that doesn't follow.
void SetOf(Snapshot& s) {
    uint32_t race = 0;
    std::string id = ResultsExportSetId(race);
    static std::string s_id, s_mode;
    static uint32_t s_number = 0, s_count = 0;
    if (id.empty()) {
        if (s_id.empty() || s.raceNumber == 0 || s.mode != s_mode || s.raceNumber != s_number + 1) {
            std::tm local{};
#ifdef _WIN32
            localtime_s(&local, &s.when);
#else
            localtime_r(&s.when, &local);
#endif
            char stamp[40];
            std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
            s_id = std::string(stamp) + "_" + s.mode;
            s_count = 0;
        }
        id = s_id;
        race = ++s_count;
    }
    s_mode = s.mode;
    s_number = s.raceNumber;
    s.setId = id;
    s.setRace = race;
}

void Finish(uint32_t scenarioAddress) {
    if (!g.active || g.racers == 0) {
        RT_LOGF("race-stats", "race end: nothing recorded (active %d, racers %u)%c", g.active, g.racers, 10);
        return;
    }
    if (Mode() == 2) {
        std::string a, b;
        for (uint32_t i = 0; i < 32; ++i) {
            a += " " + std::to_string(g.edges0[i]);
            b += " " + std::to_string(g.edges1[i]);
        }
        RT_LOGF("race-stats", "probe rising edges by bit, f0:%s | f1:%s%c", a.c_str(), b.c_str(), 10);
    }
    const auto start = std::chrono::steady_clock::now();
    auto s = std::make_shared<Snapshot>();
    s->state = g;
    s->events.reset(new Event[g.count > 0 ? g.count : 1]);
    std::memcpy(s->events.get(), g_events, g.count * sizeof(Event));
    const mkw::RaceScenario race(scenarioAddress);
    const mkw::Settings settings = race.Settings();
    const bool teams = (settings.ModeFlags().Get() & mkw::Settings::kModeFlagTeams) != 0;
    s->mode = ResultsExportModeName(scenarioAddress);
    s->courseId = settings.CourseId().Get();
    s->course = ResultsExportCourseName(s->courseId);
    s->raceNumber = settings.RaceNumber().Get();
    s->engine = settings.EngineClass().Get();
    s->laps = settings.LapCount().Get();
    s->battle = settings.GameMode().Get() == mkw::Settings::kGameModeBattle;
    s->when = std::time(nullptr);
    s->recording = race_recorder::Take();
    SetOf(*s);
    s->suddenDeath = front_end::SuddenDeath();
    s->twist = cup_twist::Counting() ? cup_twist::CurrentTwist() : cup_twist::Twist::Off;
    for (uint32_t r = 0; r < kRacers; ++r) s->coins[r] = static_cast<uint8_t>(cup_twist::CoinsThisRace(r));
    const mkw::Raceinfo info = mkw::Raceinfo::Get();
    for (uint32_t r = 0; r < g.racers; ++r) {
        const mkw::ScenarioPlayer p = race.Player(r);
        Racer& x = s->racers[r];
        x.racer = r;
        x.player = ResultsExportPlayerNumber(scenarioAddress, r);
        x.character = p.CharacterId().Get();
        x.vehicle = p.KartId().Get();
        x.team = teams ? static_cast<int32_t>(p.Team().Get() & 1) : -1;
        x.total = Memory::Read16(p.Address() + 0xDA);
        const uint32_t prev = Memory::Read16(p.Address() + 0xD8);
        x.points = x.total >= prev ? x.total - prev : 0;
        const mkw::RaceinfoPlayer ip = info.Valid() ? info.Player(r) : mkw::RaceinfoPlayer();
        if (ip.Valid()) {
            x.place = ip.Position().Get();
            const uint32_t timer = Memory::Read32(ip.Address() + 0x40);
            if (settings.GameMode().Get() != mkw::Settings::kGameModeBattle && mkw::IsGuestPointer(timer)) {
                const mkw::Timer tm(timer);
                x.timeMs = static_cast<int32_t>(tm.Minutes().Get() * 60000u + tm.Seconds().Get() * 1000u + tm.Milliseconds().Get());
            }
        }
        x.tag = x.player != 0 ? front_end::TagOf(x.player - 1) : std::string();
        // (Another game's Alex isn't ours: their race goes to no name here.)
        x.tagId = x.tag.empty() || front_end::SeatElsewhere(x.player - 1) ? std::string() : front_end_profiles::IdOf(x.tag);
        x.vr = x.player != 0 ? vr::LastVr(x.player - 1) : -1;
        x.vrChange = x.player != 0 ? vr::LastChange(x.player - 1) : 0;
        s->players += x.player != 0;
        x.completion = ip.Valid() ? ip.Completion().Get() : 0.0f;
        // Crossed the line: completion reached laps + 1. A racer the race ended for (the game's estimate for those
        // still racing, or MKW_TEST_END_RACE) is marked finished by the game with less.
        const bool ended = ip.Valid() && ip.Finished();
        x.estimated = ended && !s->battle && x.completion < static_cast<float>(s->laps) + 1.0f - 1e-3f;
        x.finished = ended && !x.estimated;
        // RaceinfoPlayer +0x3C: Timer[laps] (0xC each), the race time at each lap's line; checked Dec 23 (the last equals
        // the finish time; a lap not reached reads 0).
        const uint32_t splits = ip.Valid() ? Memory::Read32(ip.Address() + 0x3C) : 0;
        for (uint32_t i = 0; !s->battle && mkw::IsGuestPointer(splits) && i < s->laps && i < kLapsMax; ++i) {
            const mkw::Timer tm(splits + i * 0xC);
            x.splits[i] = tm.Minutes().Get() * 60000u + tm.Seconds().Get() * 1000u + tm.Milliseconds().Get();
        }
        const mkw::KartObjectManager karts = mkw::KartObjectManager::Get();
        const mkw::KartStatus st = karts.Valid() ? karts.Status(r) : mkw::KartStatus();
        x.modern = st.Valid() && st.Flags().Has(mkw::KartStatus::kFlagAutoDrift);
    }
    g.active = false;
    std::thread(Write, s).detach();
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    RT_LOGF("race-stats", "race end: %u racers, %u steps, %u events (%u dropped); game thread %lld us%c", s->state.racers,
            s->state.step, s->state.count, s->state.overflow, static_cast<long long>(us.count()), 10);
}

} // namespace
} // namespace race_stats

// For a rollback (race_rollback.part.h): what the race has counted so far, taken (load false) or put back. The event list
// only grows, so its length (in g) is enough: a rerun writes over the rest.
void RaceStatsState(std::vector<uint8_t>& bytes, bool load) {
    static_assert(std::is_trivially_copyable_v<race_stats::State>);
    if (load) {
        std::memcpy(&race_stats::g, bytes.data(), sizeof(race_stats::g));
        race_stats::g_ended = bytes[sizeof(race_stats::g)] != 0;
    } else {
        bytes.resize(sizeof(race_stats::g) + 1);
        std::memcpy(bytes.data(), &race_stats::g, sizeof(race_stats::g));
        bytes[sizeof(race_stats::g)] = race_stats::g_ended;
    }
}
uint32_t RaceStatsHash() { // the counts and the last events
    uint32_t h = 2166136261u;
    const auto add = [&h](const void* p, size_t n) {
        for (const auto* b = static_cast<const uint8_t*>(p); n-- != 0; ++b) h = (h ^ *b) * 16777619u;
    };
    race_stats::State counts = race_stats::g;
    counts.touchObj.fill(0); // (where an item is in memory: another place in another game)
    add(&counts, sizeof(counts));
    const uint32_t count = race_stats::g.count, from = count > 64 ? count - 64 : 0;
    add(race_stats::g_events + from, (count - from) * sizeof(race_stats::Event));
    return h;
}

// A test's trace (race_link.part.h, deep=1): every part of the counts by its checksum, and the events from number `from` on.
uint32_t RaceStatsCount() { return race_stats::g.count; }
std::string RaceStatsText(uint32_t from) {
    std::string out;
    char text[96];
    const auto add = [&](const char* name, const void* p, size_t n) {
        uint32_t h = 2166136261u;
        for (const auto* b = static_cast<const uint8_t*>(p); n-- != 0; ++b) h = (h ^ *b) * 16777619u;
        std::snprintf(text, sizeof(text), " %s=%08X", name, h);
        out += text;
    };
    const auto& s = race_stats::g;
    add("totals", &s.t, sizeof(s.t)), add("lostItem", &s.lostItemStep, sizeof(s.lostItemStep)), add("touchStep", &s.touchStep, sizeof(s.touchStep));
    add("touchOwner", &s.touchOwner, sizeof(s.touchOwner)), add("touchItem", &s.touchItem, sizeof(s.touchItem)), add("damage", &s.damageStep, sizeof(s.damageStep));
    add("trick", &s.trickStep, sizeof(s.trickStep)), add("edges", &s.edges0, sizeof(s.edges0) + sizeof(s.edges1));
    for (uint32_t i = from; i < s.count; ++i) {
        const race_stats::Event& e = race_stats::g_events[i];
        std::snprintf(text, sizeof(text), " event=%u:%u:%u:%u:%u:%u:%u:%u:%X", e.step, e.kind, e.racer, e.other, e.item, e.place, e.otherPlace, e.value, e.extra);
        out += text;
    }
    return out;
}

bool RaceStatsOn() { return race_stats::Mode() != 0; }
void RaceStatsOnPointsUpdated(uint32_t scenario) { // results_export.cpp's UpdatePoints hook
    if (race_stats::Mode() != 0) race_stats::Finish(scenario);
    race_stats::g.active = false;
    race_stats::g_ended = true;
    cup_twist::RaceEnd(); // (after Finish: it reads the coins)
}

using race_stats::g;
using race_stats::Mode;

// Item::Manager::Update (USA 0x80790844, PAL 0x80799850): once per race step, items and item players. (UpdatePlayers,
// PAL 0x80799ACC, is not called in an offline race: checked Dec 23, 2026.)
extern "C" void ItemManager_Update_80799850(CpuContext* ctx) {
    static bool s_said = false;
    if (!s_said && Mode() != 0) {
        s_said = true;
        RT_LOGF("race-stats", "recorder on (mode %d)%c", Mode(), 10);
    }
    MKW_GUEST_NEXT(80799850)(ctx);
    if (race_stats::Running()) race_stats::Sample();
}
REGISTER_NATIVE_WRAPPER_AS(0x80799850, ItemManager_Update_80799850, "ItemManager_Update_80799850");

// Item::Obj::OnPlayerCollision(obj, ?): an item object meets a kart (USA 0x8079A784).
extern "C" void ItemObj_OnPlayerCollision_807a3790(CpuContext* ctx) {
    race_stats::Probe("item-touch", ctx, ctx->gpr[3], 0x40);
    race_stats::Probe("item-touch-r4", ctx, ctx->gpr[4], 0x60);
    if (static int s_n = 0; Mode() == 2 && s_n++ < 24) {
        RT_LOGF("race-stats", "probe item-touch r4-racer %u (r5 racer %u) step %u%c", race_stats::RacerOfKartPart(ctx->gpr[4]) + 1,
                race_stats::RacerOfKartPart(ctx->gpr[5]) + 1, g.step, 10);
    }
    if (race_stats::Running() && g.active) {
        const uint32_t victim = race_stats::RacerOfKartPart(ctx->gpr[4]);
        if (victim < race_stats::kRacers && !g.t[victim].finished) {
            uint32_t owner = Memory::Read8(ctx->gpr[3] + race_stats::kObjOwner); // 0-based racer (Dec 23 probe)
            if (owner >= g.racers) owner = 0xFF;
            const uint32_t kind = Memory::Read32(ctx->gpr[3] + 4);
            // An object keeps touching every step it overlaps (a blue shell's blast): one event per contact.
            const bool again = g.touchObj[victim] == ctx->gpr[3] && g.touchStep[victim] != 0 && g.step - g.touchStep[victim] <= 1;
            g.touchStep[victim] = g.step;
            g.touchObj[victim] = ctx->gpr[3];
            g.touchOwner[victim] = static_cast<uint8_t>(owner);
            g.touchItem[victim] = static_cast<uint8_t>(kind);
            if (!again) race_stats::Add(race_stats::kTouch, victim, owner, kind, 0);
        }
    }
    MKW_GUEST_NEXT(807A3790)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x807A3790, ItemObj_OnPlayerCollision_807a3790, "ItemObj_OnPlayerCollision_807a3790");

// Kart::Damage::SetDamage(damage, type, ?, ?, ?, ?) (USA 0x8056325C): r3's first word is the KartPointers*.
// A hit event's "x" keeps two raw numbers until they are confirmed and used (doc 114): 0x10000 | what the game returned
// (1 = the hit counted, 0 = refused) << 8 | r8, read in the game's code as the attacking racer from 0, 12 = nobody.
extern "C" void KartDamage_SetDamage_805675dc(CpuContext* ctx) {
    const uint32_t attacker = ctx->gpr[8] & 0xFFu;
    const uint32_t victim = race_stats::RacerOfKartPart(ctx->gpr[3]);
    const uint32_t type = ctx->gpr[4];
    race_stats::Probe("set-damage", ctx);
    if (static int s_n = 0; Mode() == 2 && s_n++ < 24) {
        RT_LOGF("race-stats", "probe set-damage victim racer %u type %u step %u%c", victim + 1, type, g.step, 10);
    }
    MKW_GUEST_NEXT(805675DC)(ctx);
    const uint32_t raw = 0x10000u | (ctx->gpr[3] & 0xFFu) << 8 | attacker;
    if (race_stats::Running() && g.active && victim < race_stats::kRacers && !g.t[victim].finished) { // (after the line: not counted)
        // SetDamage repeats every step while the cause lasts (a star or mega kart overlapping): one hit per run.
        const bool again = g.damageStep[victim] != 0 && g.step - g.damageStep[victim] <= 1;
        g.damageStep[victim] = g.step;
        if (again) return;
        const bool touched = g.touchStep[victim] != 0 && g.step - g.touchStep[victim] <= 1;
        const uint32_t owner = touched ? g.touchOwner[victim] : 0xFF;
        ++g.t[victim].hitsTaken;
        if (owner < race_stats::kRacers) {
            if (owner == victim) ++g.t[victim].selfHits;
            else ++g.t[owner].hitsDealt;
        }
        race_stats::Add(race_stats::kHit, victim, owner, touched ? g.touchItem[victim] : 0xFF, type, raw);
        if (cup_twist::Counting()) {
            std::array<float, race_stats::kRacers> completion{};
            const mkw::Raceinfo info = mkw::Raceinfo::Get();
            for (uint32_t r = 0; info.Valid() && r < g.racers; ++r) {
                const mkw::RaceinfoPlayer ip = info.Player(r);
                completion[r] = ip.Valid() ? ip.Completion().Get() : 0.0f;
            }
            cup_twist::OnDamage(victim, type, touched ? g.touchObj[victim] : 0u, owner, g.step, race_stats::Places(), completion);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x805675DC, KartDamage_SetDamage_805675dc, "KartDamage_SetDamage_805675dc");

// Item::Player::LoseItemFromDmg(player) (USA 0x8078FA24): the held item goes with a hit.
extern "C" void ItemPlayer_LoseItemFromDmg_80798a30(CpuContext* ctx) {
    race_stats::Probe("lose-item", ctx, ctx->gpr[3], 0x20);
    if (race_stats::Running() && g.active) {
        const mkw::item::Manager items = mkw::item::Manager::Get();
        const uint32_t base = items.Valid() ? items.PlayerFor(0).Address() : 0;
        if (base != 0 && ctx->gpr[3] >= base) {
            const uint32_t r = (ctx->gpr[3] - base) / mkw::item::Player::kSize;
            if (r < race_stats::kRacers && !g.t[r].finished) g.lostItemStep[r] = g.step;
        }
    }
    MKW_GUEST_NEXT(80798A30)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80798A30, ItemPlayer_LoseItemFromDmg_80798a30, "ItemPlayer_LoseItemFromDmg_80798a30");

// Kart::Collision::ActivateOOB(collision, ...) (USA 0x8056ECB0): off the course. A Kart::Collision has its KartPointers
// at +4 (other kart parts at +0; read at +0 no racer was ever found, so every fall went uncounted until Dec 26, 2026).
// The game calls it again on many frames of the same fall and returns early then: state word +0x4 bit 0x10 (set by the
// first call until the kart is put back; its rises equal the respawns in two traced races), or +0x14 bit 8.
extern "C" void KartCollision_ActivateOOB_80573b00(CpuContext* ctx) {
    race_stats::Probe("oob", ctx);
    if (Mode() != 0 && g.active) {
        const uint32_t part = ctx->gpr[3] + 4;
        const uint32_t r = race_stats::RacerOfKartPart(part);
        const mkw::KartStatus status = r < race_stats::kRacers ? mkw::KartProxy(part).Pointers().Status() : mkw::KartStatus();
        const bool already = status.Valid() && ((status.Flags0().Get() & 0x10u) != 0 ||
                                                (Memory::Read32(status.Address() + 0x14) & 8u) != 0);
        if (r < race_stats::kRacers && !already && !g.t[r].finished) {
            ++g.t[r].falls;
            race_stats::Add(race_stats::kFall, r, 0xFF, 0, 0);
        }
    }
    MKW_GUEST_NEXT(80573B00)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80573B00, KartCollision_ActivateOOB_80573b00, "KartCollision_ActivateOOB_80573b00");

// Kart::Movement::ReleaseMT(move) (USA 0x8057C738): a mini-turbo let go.
extern "C" void KartMovement_ReleaseMT_80582f9c(CpuContext* ctx) {
    race_stats::Probe("release-mt", ctx);
    if (Mode() != 0 && g.active) {
        const uint32_t r = race_stats::RacerOfKartPart(ctx->gpr[3]);
        if (r < race_stats::kRacers && !g.t[r].finished) {
            ++g.t[r].miniTurbos;
            race_stats::Add(race_stats::kMiniTurbo, r, 0xFF, 0, 0);
        }
    }
    MKW_GUEST_NEXT(80582F9C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80582F9C, KartMovement_ReleaseMT_80582f9c, "KartMovement_ReleaseMT_80582f9c");

// Battle (GMDataBalloonBattle / GMDataCoinBattle): recorded raw (r4 = racer, r5/r6 as the probe settles; doc 114).
namespace race_stats {
void Battle(CpuContext* ctx, uint8_t kind, const char* what) {
    Probe(what, ctx);
    if (Mode() == 0 || !g.active) return;
    // Confirmed (Dec 23 probes: 21 of 21 balloon and 11 of 11 coin calls matched an item touch and hit): item hits,
    // r4 = attacker, r5 = victim, both 0-based. The kart and fall hooks fired once each: probe mode only.
    const bool confirmed = kind == kBattleItem;
    if (!confirmed && Mode() != 2) return;
    const uint32_t a = ctx->gpr[4] < g.racers ? ctx->gpr[4] : 0xFF, b = ctx->gpr[5] < g.racers ? ctx->gpr[5] : 0xFF;
    if (kind == kBattleFall) Add(kind, a, 0xFF, 0, 0, ctx->gpr[5] & ~kByTiming); // r4 the racer? r5 a pointer
    else Add(kind, b, a, 0, confirmed ? 0 : ctx->gpr[6] & 0xFFFF, confirmed ? 0 : ctx->gpr[7] & ~kByTiming); // (an item hit's r6 is what was left in it)
}
} // namespace race_stats
extern "C" void GMDataBalloonBattle_OnItemCollision_80538770(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleItem, "balloon-item");
    MKW_GUEST_NEXT(80538770)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80538770, GMDataBalloonBattle_OnItemCollision_80538770, "GMDataBalloonBattle_OnItemCollision_80538770");
extern "C" void GMDataBalloonBattle_OnKartCollision_80538994(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleKart, "balloon-kart");
    MKW_GUEST_NEXT(80538994)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80538994, GMDataBalloonBattle_OnKartCollision_80538994, "GMDataBalloonBattle_OnKartCollision_80538994");
extern "C" void GMDataBalloonBattle_OnOOBCollision_80538bc0(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleFall, "balloon-oob");
    MKW_GUEST_NEXT(80538BC0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80538BC0, GMDataBalloonBattle_OnOOBCollision_80538bc0, "GMDataBalloonBattle_OnOOBCollision_80538bc0");
extern "C" void GMDataCoinBattle_OnItemCollision_80539a90(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleItem, "coin-item");
    MKW_GUEST_NEXT(80539A90)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80539A90, GMDataCoinBattle_OnItemCollision_80539a90, "GMDataCoinBattle_OnItemCollision_80539a90");
extern "C" void GMDataCoinBattle_OnKartCollision_80539b30(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleKart, "coin-kart");
    MKW_GUEST_NEXT(80539B30)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80539B30, GMDataCoinBattle_OnKartCollision_80539b30, "GMDataCoinBattle_OnKartCollision_80539b30");
extern "C" void GMDataCoinBattle_OnOOBCollision_80539be8(CpuContext* ctx) {
    race_stats::Battle(ctx, race_stats::kBattleFall, "coin-oob");
    MKW_GUEST_NEXT(80539BE8)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80539BE8, GMDataCoinBattle_OnOOBCollision_80539be8, "GMDataCoinBattle_OnOOBCollision_80539be8");

// Kart::Trick::Start and Kart::TrickBike::Start: a trick begins (r3 = the kart's Trick object, its
// first word the KartPointers*). One per racer per step, in case one Start calls the other.
namespace race_stats {
void TrickStarted(const CpuContext* ctx, const char* what) {
    Probe(what, ctx);
    if (Mode() == 0 || !g.active) return;
    const uint32_t r = RacerOfKartPart(ctx->gpr[3]);
    if (r >= kRacers || g.t[r].finished || g.trickStep[r] == g.step) return;
    g.trickStep[r] = g.step;
    ++g.t[r].tricks;
    Add(kTrick, r, 0xFF, 0, 0);
}
} // namespace race_stats
extern "C" void KartTrick_Start_80575ee8(CpuContext* ctx) {
    race_stats::TrickStarted(ctx, "trick-start");
    MKW_GUEST_NEXT(80575EE8)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80575EE8, KartTrick_Start_80575ee8, "KartTrick_Start_80575ee8");
extern "C" void KartTrickBike_Start_80576758(CpuContext* ctx) {
    race_stats::TrickStarted(ctx, "trick-bike-start");
    MKW_GUEST_NEXT(80576758)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80576758, KartTrickBike_Start_80576758, "KartTrickBike_Start_80576758");
