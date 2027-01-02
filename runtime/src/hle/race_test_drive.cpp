// Test switch MKW_TEST_DRIVE=<seed>[,<players>[,rough]]: scripted pads that really race (docs/8-player/29-race-replays.md).
//
// MKW_TEST_PADS presses buttons at fixed times, which drives the menus but no kart past the first corner. Here every
// virtual pad 1-<players> (default 12) steers its racer (pad N drives racer N) along the course's own CPU route (the
// KMP file's ENPH / ENPT sections) with an ordinary GameCube pad's stick and buttons, written into the PADRead
// statuses before the game sees them. So the inputs take the real controller path (dead zones, trigger click, Simple
// controls, the holders) and can be recorded there. Each pad drives differently: its own line across the road, its
// own branch at a fork, its own gains, noise, drifts, tricks, item timing and start; a third of them now and then
// hold the stick over for a second and a half, so there are falls and walls.
//
// The driver only looks at the race (kart position, route, held item) and only writes pad statuses. It draws its noise
// from its own generator, never the game's. A different seed drives a different race: a playback run uses one (or none)
// to show that a match can't come from the pads. "rough" has every pad throw the stick over, let go, hop, brake or tap the gas
// for a moment several times a second, as no CPU would: a linked game's guesses about them are wrong far more often (doc 130).
#include "env_switches.h"
#include "guest_abi/guest_region.h"
#include "memory.h"
#include "mkw/guest_addresses.h"
#include "mkw/guest_types.h"
#include "runtime_log.h"

#include <dolphin/pad.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

struct DriveConfig {
    uint32_t seed = 0; // 0: off
    uint32_t players = 12;
    bool rough = false;
};
const DriveConfig& Config() {
    static const DriveConfig s_config = [] {
        DriveConfig c;
        if (const char* v = EnvSwitches::Get("MKW_TEST_DRIVE"); v != nullptr) {
            char* end = nullptr;
            c.seed = static_cast<uint32_t>(std::strtoul(v, &end, 10));
            if (end != nullptr && *end == ',') {
                c.players = std::clamp<uint32_t>(static_cast<uint32_t>(std::strtoul(end + 1, nullptr, 10)), 1, 12);
                c.rough = std::strstr(end, ",rough") != nullptr;
            }
        }
        return c;
    }();
    return s_config;
}

struct Vec {
    float x = 0, y = 0, z = 0;
};
struct RoutePoint {
    Vec at;
    std::array<int16_t, 6> next{-1, -1, -1, -1, -1, -1};
    uint8_t nextCount = 0;
    bool needsMushroom = false;
    float width = 0; // how far from the point the CPUs may drive, in 50 units
};
struct Route {
    uint32_t file = 0; // the KMP it was read from
    std::vector<RoutePoint> points;
};

float ReadF32(uint32_t address) {
    const uint32_t bits = Memory::Read32(address);
    float f = 0;
    std::memcpy(&f, &bits, sizeof(f));
    return std::isfinite(f) ? f : 0.0f;
}

// KMP::Manager (PAL global 0x809BD6E8) +4 -> RawHolder +0 -> the KMP file: "RKMD", u32 size, u16 sections, u16 header
// size, u32 version, then a u32 offset (from the header's end) per section. A section: magic, u16 entries, u16 extra.
bool ReadRoute(Route& route) {
    const uint32_t manager = Memory::Read32(MKW_GADDR(809BD6E8));
    const uint32_t holder = mkw::IsGuestPointer(manager) ? Memory::Read32(manager + 4) : 0;
    const uint32_t file = mkw::IsGuestPointer(holder) ? Memory::Read32(holder) : 0;
    if (!mkw::IsGuestPointer(file) || Memory::Read32(file) != 0x524B4D44u) {
        return false;
    }
    if (file == route.file && !route.points.empty()) {
        return true;
    }
    route = Route{};
    const uint32_t sections = Memory::Read16(file + 8);
    const uint32_t header = Memory::Read16(file + 10);
    uint32_t enpt = 0, enph = 0;
    for (uint32_t s = 0; s < sections && s < 32; ++s) {
        const uint32_t at = file + header + Memory::Read32(file + 0x10 + 4 * s);
        const uint32_t magic = Memory::Read32(at);
        if (magic == 0x454E5054u) {
            enpt = at;
        } else if (magic == 0x454E5048u) {
            enph = at;
        }
    }
    if (enpt == 0 || enph == 0) {
        return false;
    }
    const uint32_t count = Memory::Read16(enpt + 4);
    const uint32_t groups = Memory::Read16(enph + 4);
    route.points.resize(count);
    for (uint32_t i = 0; i < count; ++i) { // 0x14 bytes: position, width, u16 setting 1 (1: only with a mushroom), 2 x u8
        const uint32_t p = enpt + 8 + 0x14 * i;
        route.points[i].at = {ReadF32(p), ReadF32(p + 4), ReadF32(p + 8)};
        route.points[i].width = ReadF32(p + 0xC);
        route.points[i].needsMushroom = Memory::Read16(p + 0x10) == 1;
    }
    for (uint32_t g = 0; g < groups; ++g) { // 0x10 bytes: u8 first point, u8 points, s8 previous[6], s8 next[6]
        const uint32_t h = enph + 8 + 0x10 * g;
        const uint32_t first = Memory::Read8(h), length = Memory::Read8(h + 1);
        for (uint32_t i = first; i < first + length && i < count; ++i) {
            RoutePoint& point = route.points[i];
            if (i + 1 < first + length) {
                point.next[point.nextCount++] = static_cast<int16_t>(i + 1);
                continue;
            }
            for (uint32_t n = 0; n < 6; ++n) {
                const uint32_t to = Memory::Read8(h + 8 + n);
                const uint32_t start = to < groups ? Memory::Read8(enph + 8 + 0x10 * to) : count;
                if (start < count) {
                    point.next[point.nextCount++] = static_cast<int16_t>(start);
                }
            }
        }
    }
    route.file = file;
    RT_LOGF("test-drive", "route: %u points in %u groups%c", count, groups, 10);
    return !route.points.empty();
}

struct Driver {
    uint32_t random = 1;
    Vec last;
    float headingX = 0, headingZ = 1;
    bool hasLast = false;
    int32_t target = -1;
    uint32_t reads = 0, stuck = 0, reverse = 0, drift = 0, wide = 0, press = 0, trick = 0, careful = 0;
    float driftSide = 0, wideSide = 0;
    uint32_t nextItem = 0, nextWide = 0;
    float noise = 0;
    bool throwBack = false;
    uint32_t roughFor = 0, roughWhat = 0;

    uint32_t Next() {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    }
    float Unit() { return static_cast<float>(Next() & 0xFFFF) / 65535.0f; } // 0..1
};

float Distance2(const Vec& a, const Vec& b) {
    const float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
    return x * x + y * y + z * z;
}

int32_t Nearest(const Route& route, const Vec& at) {
    int32_t best = -1;
    float bestD = 0;
    for (size_t i = 0; i < route.points.size(); ++i) {
        const float d = Distance2(route.points[i].at, at);
        if (best < 0 || d < bestD) {
            best = static_cast<int32_t>(i);
            bestD = d;
        }
    }
    return best;
}

// The next point; at a fork each pad takes its own way, a mushroom-only way only one time in eight.
int32_t Follow(const Route& route, int32_t from, Driver& d) {
    const RoutePoint& p = route.points[static_cast<size_t>(from)];
    if (p.nextCount == 0) {
        return -1;
    }
    for (uint32_t k = 0; k < 6; ++k) {
        const int32_t n = p.next[d.Next() % p.nextCount];
        if (!route.points[static_cast<size_t>(n)].needsMushroom || d.Next() % 8 == 0) {
            return n;
        }
    }
    return p.next[0];
}

// The kart's position and which way it points: Kart::Link::GetKartPosition / SetKartRotation (USA 0x805899E8,
// 0x80589A64), pointers +8 -> +144 -> +4 -> +104 and the quaternion at +240.
bool KartPosition(uint32_t racer, Vec& out, Vec& forward) {
    const mkw::KartObjectManager karts = mkw::KartObjectManager::Get();
    uint32_t p = karts.Valid() ? karts.Kart(racer).Pointers().Address() : 0;
    for (const uint32_t offset : {8u, 144u, 4u}) {
        p = mkw::IsGuestPointer(p) ? Memory::Read32(p + offset) : 0;
    }
    if (!mkw::IsGuestPointer(p)) {
        return false;
    }
    out = {ReadF32(p + 104), ReadF32(p + 108), ReadF32(p + 112)};
    const float x = ReadF32(p + 240), y = ReadF32(p + 244), z = ReadF32(p + 248), w = ReadF32(p + 252);
    forward = {2 * (x * z + w * y), 0, 1 - 2 * (x * x + y * y)};
    return true;
}

void Drive(uint32_t player, uint32_t stage, uint32_t frame, const Route& route, Driver& d, PADStatus& s) {
    const float self = static_cast<float>(player);
    ++d.reads;
    if (stage == mkw::Raceinfo::kStageCountdown) {
        // The gas from a different moment each: some start boosts, some stalls, some ordinary starts.
        if (frame > 95 + 11 * player) {
            s.button |= PAD_BUTTON_A;
        }
        return;
    }
    Vec at, forward;
    if (!KartPosition(player, at, forward)) {
        return;
    }
    const mkw::KartObjectManager karts = mkw::KartObjectManager::Get();
    const mkw::KartStatus status = karts.Status(player);
    const uint32_t f0 = status.Valid() ? status.Flags0().Get() : 0;
    const uint32_t f1 = status.Valid() ? status.Flags1().Get() : 0;
    const mkw::KartMove move = karts.Move(player);
    const float speed = move.Valid() ? ReadF32(move.Address() + 0x20) : 0.0f;
    // Which way the kart goes: from its steps, or where it points while slow (a jump, a respawn, starts again from the nearest route point).
    if (d.hasLast) {
        const float mx = at.x - d.last.x, mz = at.z - d.last.z;
        const float m2 = mx * mx + mz * mz;
        if (Distance2(at, d.last) > 1000.0f * 1000.0f) {
            d.target = -1; // fell and was put back: gently for the next five seconds
            d.careful = 300;
        } else if (m2 > 2.0f * 2.0f && d.reverse == 0) {
            const float m = std::sqrt(m2);
            d.headingX = mx / m;
            d.headingZ = mz / m;
        }
        if (const float f = std::sqrt(forward.x * forward.x + forward.z * forward.z); speed < 25.0f && f > 0.1f) {
            d.headingX = forward.x / f;
            d.headingZ = forward.z / f;
        }
        d.stuck = m2 < 3.0f * 3.0f && d.reverse == 0 && (f0 & mkw::KartStatus::kTouchingGround) != 0 ? d.stuck + 1 : 0;
    }
    d.last = at;
    d.hasLast = true;
    if (d.target < 0 || Distance2(route.points[static_cast<size_t>(d.target)].at, at) > 9000.0f * 9000.0f) {
        const int32_t nearest = Nearest(route, at);
        const int32_t next = nearest >= 0 ? Follow(route, nearest, d) : -1;
        d.target = next >= 0 ? next : nearest;
        if (d.target < 0) {
            return;
        }
    }
    Vec goal;
    for (uint32_t guard = 0; guard < 8; ++guard) {
        const RoutePoint& p = route.points[static_cast<size_t>(d.target)];
        const int32_t after = p.nextCount != 0 ? p.next[0] : -1;
        goal = p.at;
        float dirX = d.headingX, dirZ = d.headingZ;
        if (after >= 0) { // this pad's own line, beside the route
            const Vec& to = route.points[static_cast<size_t>(after)].at;
            const float x = to.x - goal.x, z = to.z - goal.z, m = std::sqrt(x * x + z * z);
            if (m > 1.0f) {
                dirX = x / m;
                dirZ = z / m;
            }
        }
        const float side = (self - 5.5f) * std::clamp(p.width * 3.0f, 0.0f, 35.0f);
        const float dx = at.x - goal.x, dz = at.z - goal.z;
        goal.x += -dirZ * side;
        goal.z += dirX * side;
        const bool passed = dx * dirX + dz * dirZ > -250.0f && dx * dx + dz * dz < 3500.0f * 3500.0f;
        const int32_t next = passed || dx * dx + dz * dz < 600.0f * 600.0f ? Follow(route, d.target, d) : -1;
        if (next < 0) {
            break;
        }
        d.target = next;
    }
    const float gx = goal.x - at.x, gz = goal.z - at.z;
    // Positive to the right: right = forward x up, y up.
    const float angle = std::atan2(d.headingX * gz - d.headingZ * gx, d.headingX * gx + d.headingZ * gz);
    if (d.reads % 20 == 0) {
        d.noise = (d.Unit() - 0.5f) * 0.25f;
    }
    float steer = std::clamp(angle * (1.5f + 0.08f * self) + d.noise, -1.0f, 1.0f);
    // Off the gas in a bend too sharp for the speed.
    d.careful -= d.careful > 0 ? 1 : 0;
    const bool sharp = d.drift == 0 && (d.careful > 0 ? std::fabs(angle) > 0.2f && speed > 45.0f
                                                      : std::fabs(angle) > 0.6f && speed > 68.0f);
    if (!sharp) {
        s.button |= PAD_BUTTON_A;
    }

    // Off the road on purpose, one pad in three: the stick held over for 1.5 s, first after 12-30 s.
    if (d.nextWide == 0) {
        d.nextWide = d.reads + 720 + d.Next() % 1080;
    }
    if (player % 3 == 1 && d.reads >= d.nextWide) {
        d.wide = 90;
        d.wideSide = (d.Next() & 1) != 0 ? 1.0f : -1.0f;
        d.nextWide = d.reads + 1200 + d.Next() % 1200;
    }
    if (d.wide > 0) {
        --d.wide;
        steer = d.wideSide;
    }
    // Drifts: R into a real corner, held until the kart points down the road again.
    // (R is the brake as well: only at speed.)
    if (d.drift == 0 && d.wide == 0 && d.careful == 0 && speed > 65.0f && std::fabs(angle) > 0.38f + 0.02f * self && (f0 & mkw::KartStatus::kTouchingGround) != 0) {
        d.drift = 1;
        d.driftSide = angle > 0 ? 1.0f : -1.0f;
    }
    if (d.drift > 0) {
        ++d.drift;
        s.button |= PAD_TRIGGER_R;
        s.triggerR = 255;
        if (d.drift < 14) {
            steer = d.driftSide;
        }
        if (d.drift > 150 || speed < 45.0f || (d.drift > 45 && angle * d.driftSide < 0.08f)) {
            d.drift = 0;
        }
    }
    // Stuck on a wall: back off the other way.
    if (d.stuck > 90 && d.reverse == 0) {
        d.reverse = 70;
        d.stuck = 0;
    }
    if (d.reverse > 0) {
        --d.reverse;
        d.drift = 0;
        s.button = static_cast<uint16_t>((s.button & ~(PAD_BUTTON_A | PAD_TRIGGER_R)) | PAD_BUTTON_B);
        s.triggerR = 0;
        steer = -steer;
        if (d.reverse == 0) {
            d.target = -1;
        }
    }
    // Tricks, off ramps and trickable ground.
    if ((f0 & mkw::KartStatus::kRampBoost) != 0 || (f1 & mkw::KartStatus::kTrickable) != 0) {
        if (++d.trick % 16 < 4) {
            static constexpr uint16_t kWay[4] = {PAD_BUTTON_UP, PAD_BUTTON_DOWN, PAD_BUTTON_LEFT, PAD_BUTTON_RIGHT};
            s.button |= kWay[(d.trick / 16 + player) % 4];
        }
    } else {
        d.trick = 0;
    }
    // Items: L for 6 reads some time after an item is there, now and then with the stick back or up.
    const mkw::item::Manager items = mkw::item::Manager::Get();
    const mkw::item::Player item = items.Valid() ? items.PlayerFor(player) : mkw::item::Player();
    const bool holds = item.Valid() && item.ItemCount().Get() != 0;
    if (holds && d.nextItem == 0) {
        d.nextItem = d.reads + 40 + d.Next() % (60 + 25 * player);
        d.throwBack = d.Next() % 3 == 0;
    }
    if (d.press == 0 && holds && d.nextItem != 0 && d.reads >= d.nextItem) {
        d.press = 6;
    }
    int32_t stickY = 0;
    if (d.press > 0) {
        s.button |= PAD_TRIGGER_L;
        s.triggerL = 255;
        stickY = d.throwBack ? -80 : 0;
        if (--d.press == 0) {
            d.nextItem = 0;
        }
    }
    if (Config().rough && d.reverse == 0) {
        if (d.roughFor == 0) { // 3 to 14 reads of one thing, half of the time the ordinary driving
            d.roughFor = 3 + d.Next() % 12;
            d.roughWhat = d.Next() % 10;
        }
        --d.roughFor;
        switch (d.roughWhat) {
        case 0: steer = 1.0f; break;
        case 1: steer = -1.0f; break;
        case 2: steer = 0.0f; break;
        case 3: s.button ^= PAD_TRIGGER_R; s.triggerR = (s.button & PAD_TRIGGER_R) != 0 ? 255 : 0; break; // hops and broken drifts
        case 4: s.button = static_cast<uint16_t>(s.button & ~PAD_BUTTON_A); break;
        default: break;
        }
    }
    s.stickX = static_cast<s8>(std::lround(steer * 90.0f));
    s.stickY = static_cast<s8>(stickY);
}

} // namespace

// pad.cpp, PAD__Read_HLE: after MKW_TEST_PADS, before trigger clicks and Simple controls.
void RaceTestDrive(PADStatus* statuses) {
    const DriveConfig& config = Config();
    if (config.seed == 0) {
        return;
    }
    static std::array<Driver, 12> s_drivers{};
    static Route s_route;
    static bool s_racing = false;
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const uint32_t stage = raceinfo.Valid() && raceinfo.PlayersArray() != 0 ? raceinfo.RaceStage().Get() : 0u;
    // (A cup's ceremony runs as a race too, game mode 11: a held gas button would hide the press that leaves it.)
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const bool ceremony = racedata.Valid() && racedata.Race().Settings().GameMode().Get() == 11;
    if (ceremony || (stage != mkw::Raceinfo::kStageCountdown && stage != mkw::Raceinfo::kStageRace)) {
        s_racing = false;
        return;
    }
    if (!s_racing) {
        s_racing = true;
        s_route = Route{};
        for (uint32_t i = 0; i < s_drivers.size(); ++i) {
            s_drivers[i] = Driver{};
            s_drivers[i].random = (config.seed * 0x9E3779B1u) ^ ((i + 1) * 0x85EBCA6Bu);
            s_drivers[i].random |= 1u;
        }
    }
    if (!ReadRoute(s_route)) {
        return;
    }
    const uint32_t racers = racedata.Valid() ? Memory::Read8(racedata.Race().Address() + 4) : 0u;
    for (uint32_t i = 0; i < config.players && i < racers && i < PAD_MAX_CONTROLLERS; ++i) {
        const mkw::RaceinfoPlayer info = raceinfo.Player(i);
        if (!info || info.Finished()) {
            continue;
        }
        statuses[i].err = PAD_ERR_NONE;
        Drive(i, stage, raceinfo.FrameCounter().Get(), s_route, s_drivers[i], statuses[i]);
    }
}
