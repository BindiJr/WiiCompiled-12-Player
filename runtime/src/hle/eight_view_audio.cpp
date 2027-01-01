// Race audio for 8 screens (docs/8-player/10-audio-inventory.md).
//
// The race audio keeps per-screen state in structures sized for 4 screens. This file gives them room
// for 8 where the layout allows, and keeps screens 4-7 out of the ones where it doesn't, so that the
// racers on screens 5-8 can have their kart sounds set up as players' (screen 4-7) without writing
// past the end of anything.
//
// Stage 1 (this file so far):
//  - Audio::SoundTriggerMgr (24 bytes): one byte per screen at +18 (the track's sound-trigger area the
//    screen's kart is in, -1 for none). Grown to 8 bytes (+18..+25); the 4 new ones start at -1, as
//    the constructor sets the first 4.
//  - Audio::EchoMgr (256 bytes): one 60-byte block per screen from +16 (two EGG::AudioTrack value
//    faders). Grown to 8 blocks; blocks 4-7 are copies of block 0 as constructed. Its update still
//    walks 4 blocks, so screens 4-7 get no echo of their own yet, but writes for them land inside the
//    object.
//  - Audio::RaceAmbienceMgr (400 bytes): 3 ambience sounds of 116 bytes, each with 4 per-screen
//    faders of 28 bytes; the 116-byte stride is in the code, so it can't grow. Volume changes for
//    screens 4-7 (SetAllAmbiencesVolume, SetAmbienceVolume) are dropped: the ambiences follow screens
//    0-3 until the two-bank design is in.
//  - A guard: each of the three objects is allocated 8 bytes longer, with a known pattern in those 8
//    bytes. Audio::RaceMgr::Calc checks the patterns every frame and logs once if one changed (a
//    per-screen write that missed all of the above).
//
// Most Audio:: methods are reached through generated indirect dispatch, so a build adding a hook here
// must be a full LocalBuild (the translator rescans native hooks); a ninja-only build stops at boot.
#include "abi_bridge.h"
#include "eight_view_counts.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "hle/mkw/guest_addresses.h"
#include "runtime_log.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>

uint32_t EightViewScreenCount(); // eight_view_mode.cpp: 6 or 8 in a 6/8-screen race, else 0
bool EightViewIsPlayerScreen(uint32_t screen); // eight_view_mode.cpp: not a TV screen, within the count
#include "eight_view_race_table.h"
bool EightViewHere(uint32_t screen); // eight_view_mode.cpp: false for the other linked game's players (doc 130)
float EightViewColumnPan(uint32_t screen); // eight_view_mode.cpp: the screen's pan by grid column

namespace {
// MEM1 or MEM2 (the race data and parts of the race heap live in MEM2).
bool IsRam(uint32_t p) { return (p >= 0x80000000u && p < 0x81800000u) || (p >= 0x90000000u && p < 0xA0000000u); }


constexpr uint32_t kGuardBytes = 8;
constexpr uint32_t kGuardPattern = 0xA0D10A8Bu;

// The allocation to grow: while armed, every operator new of `from` bytes becomes `to` (+ the guard).
// Every one, not only the first: another allocation of the same size earlier in the same creation
// must not leave the manager's own block small (the game would then write past it). The blocks grown
// are kept, and the created object counts as grown only if it is one of them.
struct Grow {
    uint32_t from = 0;
    uint32_t to = 0;
    std::array<uint32_t, 8> blocks{};
    uint32_t count = 0;
    bool Has(uint32_t block) const {
        return std::find(blocks.begin(), blocks.begin() + count, block) != blocks.begin() + count;
    }
};
Grow g_grow;

constexpr uint32_t kTriggerMgrSize = 24;
constexpr uint32_t kTriggerScreens = 18; // u8[4] -> u8[8]
// The race managers below keep one entry per screen: room for 8 in the 6- and 8-screen races (as before),
// for every screen with more (12 screens, MKW_TWELVE_VIEW).
uint32_t GrownScreens() { return std::max(EightViewScreenCount(), kBankedScreens); }
uint32_t TriggerMgrSize8() { return kTriggerScreens + GrownScreens(); }

constexpr uint32_t kEchoMgrSize = 256;
constexpr uint32_t kEchoBlocks = 16;
constexpr uint32_t kEchoBlockSize = 60;
uint32_t EchoMgrSize8() { return kEchoBlocks + GrownScreens() * kEchoBlockSize; }

constexpr uint32_t kAmbienceMgrSize = 400;

struct Guarded {
    const char* name = nullptr;
    uint32_t object = 0;
    uint32_t end = 0; // where the guard bytes start
    bool reported = false;
};
std::array<Guarded, 3> g_guarded{};

void WriteGuard(Guarded& g, const char* name, uint32_t object, uint32_t end) {
    g = {name, object, end, false};
    Memory::Write32(end, kGuardPattern);
    Memory::Write32(end + 4, kGuardPattern);
}

// Arms g_grow, runs the creation, and returns the new object if its allocation was the grown one.
template <typename Fn>
uint32_t CreateGrown(CpuContext* ctx, uint32_t from, uint32_t to, Fn&& create) {
    const bool grow = EightViewScreenCount() > kNativeLocals;
    g_grow = {grow ? from : 0u, to + kGuardBytes};
    struct Disarm { // off again even if the creation throws
        ~Disarm() { g_grow = {}; }
    };
    Grow grown_blocks;
    {
        const Disarm disarm;
        create();
        grown_blocks = g_grow;
    }
    const uint32_t object = ctx->gpr[3];
    const bool grown = grow && grown_blocks.Has(object);
    if (grow && !grown && IsRam(object)) {
        RT_LOGF("eight-view", "audio: ERROR: the %u-byte manager at %08X was not grown (%u grown)%c", from, object,
                grown_blocks.count, 10);
    }
    return grown && IsRam(object) ? object : 0;
}
} // namespace

// Called from operator new (eight_view_mode.cpp, OperatorNew_80229dcc) before the allocation.
bool EightViewAudioGrowAllocation(CpuContext* ctx) {
    if (g_grow.from != 0 && ctx->gpr[3] == g_grow.from) {
        ctx->gpr[3] = g_grow.to;
        return true;
    }
    return false;
}

// Called from operator new after an allocation EightViewAudioGrowAllocation grew.
void EightViewAudioAllocated(uint32_t block) {
    if (g_grow.count < g_grow.blocks.size()) {
        g_grow.blocks[g_grow.count++] = block;
    }
}

// Called from ResetPerRaceState (eight_view_mode.cpp) when the race scene ends: the objects belong to
// the race heap.
namespace {
void ResetAmbienceBank(); // with the ambience code below
void ResetItemSound();    // with the item sound code below
}
void EightViewAudioReset() {
    g_guarded = {};
    g_grow = {};
    ResetAmbienceBank();
    ResetItemSound();
}

// Audio::SoundTriggerMgr::CreateInstance (USA 0x80710548).
extern "C" void SoundTriggerMgr_CreateInstance_80718414(CpuContext* ctx) {
    const uint32_t mgr = CreateGrown(ctx, kTriggerMgrSize, TriggerMgrSize8(),
                                     [&] { MKW_GUEST_NEXT(80718414)(ctx); });
    if (mgr == 0) {
        return;
    }
    for (uint32_t s = kNativeLocals; s < GrownScreens(); ++s) {
        Memory::Write8(mgr + kTriggerScreens + s, 0xFF);
    }
    WriteGuard(g_guarded[0], "SoundTriggerMgr", mgr, mgr + TriggerMgrSize8());
    RT_LOGF("eight-view", "audio: sound triggers for %u screens%c", GrownScreens(), 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x80718414, SoundTriggerMgr_CreateInstance_80718414,
                           "SoundTriggerMgr_CreateInstance_80718414");

// Audio::EchoMgr::CreateInstance (USA 0x807170B4).
extern "C" void EchoMgr_CreateInstance_80717f60(CpuContext* ctx) {
    const uint32_t mgr = CreateGrown(ctx, kEchoMgrSize, EchoMgrSize8(), [&] { MKW_GUEST_NEXT(80717F60)(ctx); });
    if (mgr == 0) {
        return;
    }
    // Block 0 as the constructor left it (two faders: vtable at +8, values at +16..+24; nothing
    // points into the block itself).
    for (uint32_t b = kNativeLocals; b < GrownScreens(); ++b) {
        for (uint32_t off = 0; off < kEchoBlockSize; off += 4) {
            Memory::Write32(mgr + kEchoBlocks + b * kEchoBlockSize + off, Memory::Read32(mgr + kEchoBlocks + off));
        }
    }
    WriteGuard(g_guarded[1], "EchoMgr", mgr, mgr + EchoMgrSize8());
    RT_LOGF("eight-view", "audio: echo blocks for %u screens%c", GrownScreens(), 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x80717F60, EchoMgr_CreateInstance_80717f60, "EchoMgr_CreateInstance_80717f60");

// ---- Stage 3: ambience for 8 screens -----------------------------------------------------------
// Audio::RaceAmbienceMgr: 3 ambiences of 116 bytes from +28. Each: +0 the playing nw4r BasicSound
// (0 when none), then one EGG::AudioTrack fader per screen, 28 bytes each from +4 (value at fader +20,
// vtable at +8, Calc at vtable +12). The 116-byte stride is in the code, so screens 4-7 get a second
// manager instead: a copy made right after the real one is built ("shadow"), whose faders 0-3 stand
// for screens 4-7. Calls for screens 4-7 run the game's own code on the shadow with the screen
// lowered by 4; the shadow's sound pointers are copied from the real manager first, so the game sees
// the same sounds.
//
// Audio::Ambience::Update (USA 0x806F88B0) turns the faders into what is heard: volume = the average
// of the screens' fader values (clamped to 0..1; 0 stops the sound), pan = (right-hand screens'
// values - left-hand ones) / their sum, written to the sound at +168. Its pan has cases for 2, 3 and
// 4 screens only, so in an 8-screen race it runs here instead, over all 8 faders, with the pan by
// grid column (-1, -0.4, +0.4, +1, as the per-player sounds on screens 4-7).
namespace {
constexpr uint32_t kAmbiences = 28;
constexpr uint32_t kAmbienceSize = 116;
constexpr uint32_t kAmbienceCount = 3;
constexpr uint32_t kFaders = 4;
// Each shadow holds one bank of screens in the game's per-ambience fader slots (slot = BankSlot(screen)).
static_assert(kBankSize <= kFaders, "an ambience shadow needs a fader slot per screen of its bank");
constexpr uint32_t kFaderSize = 28;
constexpr uint32_t kFaderValue = 20;
constexpr uint32_t kSoundPan = 168;
const uint32_t kRaceRsarPlayer = MKW_ADDR(kRaceRsarPlayerInstance); // its +20 (u8) set: paused, ambiences untouched
uint32_t g_ambienceMgr = 0;
std::array<uint32_t, kExtraBanks> g_ambienceShadows{}; // bank b + 1's copy of the manager
// The manager holding a screen's faders: the game's for screens 0-3, its bank's shadow after that.
uint32_t AmbienceMgrFor(uint32_t screen) {
    return BankOf(screen) == 0 ? g_ambienceMgr : g_ambienceShadows[BankOf(screen) - 1];
}


uint32_t Fader(uint32_t mgr, uint32_t ambience, uint32_t slot) {
    return mgr + kAmbiences + ambience * kAmbienceSize + 4 + slot * kFaderSize;
}

// A shadow sees the same sounds as the real manager.
void SyncShadowSounds(uint32_t shadow) {
    for (uint32_t k = 0; k < kAmbienceCount; ++k) {
        const uint32_t off = kAmbiences + k * kAmbienceSize;
        Memory::Write32(shadow + off, Memory::Read32(g_ambienceMgr + off));
    }
}

// Every shadow this race needs is there (one per bank past the game's own).
bool ShadowReady() {
    if (g_ambienceMgr == 0) {
        return false;
    }
    const uint32_t screens = std::min(EightViewScreenCount(), kMaxScreens);
    for (uint32_t b = 1; b < kBanks && b * kBankSize < screens; ++b) {
        if (g_ambienceShadows[b - 1] == 0) {
            return false;
        }
    }
    return true;
}

void ResetAmbienceBank() {
    g_ambienceMgr = 0;
    g_ambienceShadows = {};
}

void DroppedAmbience(const char* what, uint32_t screen) {
    static bool s_logged = false;
    if (!s_logged) {
        s_logged = true;
        RT_LOGF("eight-view", "audio: %s for screen %u dropped (ambiences follow screens 0-3)%c", what, screen, 10);
    }
}
} // namespace

// Audio::RaceAmbienceMgr::CreateInstance (USA 0x806F6950): not grown (fixed stride); guarded, and
// its shadow for screens 4-7 made from the freshly built manager.
extern "C" void RaceAmbienceMgr_CreateInstance_806fb8b8(CpuContext* ctx) {
    g_ambienceMgr = 0;
    g_ambienceShadows = {};
    const uint32_t mgr = CreateGrown(ctx, kAmbienceMgrSize, kAmbienceMgrSize, [&] { MKW_GUEST_NEXT(806FB8B8)(ctx); });
    if (mgr == 0) {
        return;
    }
    WriteGuard(g_guarded[2], "RaceAmbienceMgr", mgr, mgr + kAmbienceMgrSize);
    const uint32_t screens = std::min(EightViewScreenCount(), kMaxScreens);
    for (uint32_t b = 1; b < kBanks && b * kBankSize < screens; ++b) {
        const CpuContext saved = *ctx;
        ctx->gpr[3] = kAmbienceMgrSize;
        MKW_GUEST_FUNC(80229DCC)(ctx); // operator new, from the same heap as the manager
        const uint32_t shadow = ctx->gpr[3];
        *ctx = saved;
        if (!IsRam(shadow)) {
            RT_LOGF("eight-view", "audio: no memory for screens %u-%u's ambience faders%c", b * kBankSize, b * kBankSize + 3, 10);
            g_ambienceShadows = {};
            return;
        }
        for (uint32_t off = 0; off < kAmbienceMgrSize; off += 4) {
            Memory::Write32(shadow + off, Memory::Read32(mgr + off));
        }
        g_ambienceShadows[b - 1] = shadow;
        RT_LOGF("eight-view", "audio: ambience faders for screens %u-%u at %08X%c", b * kBankSize, b * kBankSize + 3, shadow, 10);
    }
    g_ambienceMgr = mgr;
}
REGISTER_NATIVE_WRAPPER_AS(0x806FB8B8, RaceAmbienceMgr_CreateInstance_806fb8b8,
                           "RaceAmbienceMgr_CreateInstance_806fb8b8");

// Audio::RaceAmbienceMgr::SetAllAmbiencesVolume(mgr, screen, ...) (USA 0x806F8038).
extern "C" void RaceAmbienceMgr_SetAllAmbiencesVolume_806fcfa0(CpuContext* ctx) {
    const uint32_t screen = ctx->gpr[4];
    if (screen >= kNativeLocals && screen < kMaxScreens) {
        if (!ShadowReady() || ctx->gpr[3] != g_ambienceMgr) {
            DroppedAmbience("SetAllAmbiencesVolume", screen);
            return;
        }
        const uint32_t shadow = AmbienceMgrFor(screen);
        SyncShadowSounds(shadow);
        ctx->gpr[3] = shadow;
        ctx->gpr[4] = BankSlot(screen);
    }
    MKW_GUEST_NEXT(806FCFA0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x806FCFA0, RaceAmbienceMgr_SetAllAmbiencesVolume_806fcfa0,
                           "RaceAmbienceMgr_SetAllAmbiencesVolume_806fcfa0");

// Audio::RaceAmbienceMgr::SetAmbienceVolume(mgr, sound, ..., screen) (USA 0x806F7F94).
extern "C" void RaceAmbienceMgr_SetAmbienceVolume_806fcefc(CpuContext* ctx) {
    const uint32_t screen = ctx->gpr[6];
    if (screen >= kNativeLocals && screen < kMaxScreens) {
        if (!ShadowReady() || ctx->gpr[3] != g_ambienceMgr) {
            DroppedAmbience("SetAmbienceVolume", screen);
            return;
        }
        const uint32_t shadow = AmbienceMgrFor(screen);
        SyncShadowSounds(shadow);
        ctx->gpr[3] = shadow;
        ctx->gpr[6] = BankSlot(screen);
    }
    MKW_GUEST_NEXT(806FCEFC)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x806FCEFC, RaceAmbienceMgr_SetAmbienceVolume_806fcefc,
                           "RaceAmbienceMgr_SetAmbienceVolume_806fcefc");

// Audio::RaceAmbienceMgr::PlayAmbience(mgr, sound, screen) (USA 0x806F7E40): if the sound already
// plays in an ambience, sets that screen's fader value to full; else starts it in a free ambience and
// does the same. The sound must start in the real manager, so for screen 4-7 it runs there as screen
// 0-3, and the fader values it wrote are moved to the shadow (the real ones put back).
extern "C" void RaceAmbienceMgr_PlayAmbience_806fcda8(CpuContext* ctx) {
    const uint32_t screen = ctx->gpr[5];
    if (screen < kNativeLocals || screen >= kMaxScreens) {
        MKW_GUEST_NEXT(806FCDA8)(ctx);
        return;
    }
    if (!ShadowReady() || ctx->gpr[3] != g_ambienceMgr) {
        DroppedAmbience("PlayAmbience", screen);
        return;
    }
    const uint32_t slot = BankSlot(screen);
    const uint32_t shadow = AmbienceMgrFor(screen);
    std::array<uint32_t, kAmbienceCount> before{};
    for (uint32_t k = 0; k < kAmbienceCount; ++k) {
        before[k] = Memory::Read32(Fader(g_ambienceMgr, k, slot) + kFaderValue);
    }
    ctx->gpr[5] = slot;
    MKW_GUEST_NEXT(806FCDA8)(ctx);
    for (uint32_t k = 0; k < kAmbienceCount; ++k) {
        const uint32_t real = Fader(g_ambienceMgr, k, slot) + kFaderValue;
        const uint32_t now = Memory::Read32(real);
        if (now != before[k]) {
            Memory::Write32(Fader(shadow, k, slot) + kFaderValue, now);
            Memory::Write32(real, before[k]);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x806FCDA8, RaceAmbienceMgr_PlayAmbience_806fcda8,
                           "RaceAmbienceMgr_PlayAmbience_806fcda8");

namespace {
// One fader's update, as Ambience::Update does it: its Calc (vtable +12), then the value clamped to
// 0..1. Returns the value.
float UpdateFader(CpuContext* ctx, uint32_t fader) {
    const uint32_t vtable = Memory::Read32(fader + 8);
    const uint32_t calc = IsRam(vtable) ? Memory::Read32(vtable + 12) : 0;
    if (IsRam(calc)) {
        ctx->gpr[3] = fader;
        ctx->ctr = calc;
        InvokeIndirectCpu(calc, ctx);
    }
    float v = Memory::ReadFloat32(fader + kFaderValue);
    if (v > 1.0f) {
        v = 1.0f;
        Memory::WriteFloat32(fader + kFaderValue, v);
    } else if (v < 0.0f) {
        v = 0.0f;
        Memory::WriteFloat32(fader + kFaderValue, v);
    }
    return v;
}
} // namespace

// Audio::Ambience::Update(ambience) (USA 0x806F88B0), for each of the 3 ambiences every frame.
extern "C" void Ambience_Update_806fd818(CpuContext* ctx) {
    const uint32_t ambience = ctx->gpr[3];
    const uint32_t first = g_ambienceMgr + kAmbiences;
    if (!ShadowReady() || ambience < first || ambience >= first + kAmbienceCount * kAmbienceSize ||
        (ambience - first) % kAmbienceSize != 0) {
        MKW_GUEST_NEXT(806FD818)(ctx);
        return;
    }
    const uint32_t k = (ambience - first) / kAmbienceSize;
    const uint32_t rsar = Memory::Read32(kRaceRsarPlayer);
    if (IsRam(rsar) && Memory::Read8(rsar + 20) != 0) {
        return; // as the game: nothing while that's set
    }
    const uint32_t sound = Memory::Read32(ambience);
    if (!IsRam(sound)) {
        return;
    }
    const CpuContext saved = *ctx;
    float sum = 0.0f;
    float panned = 0.0f;
    uint32_t heard = 0;
    const uint32_t screens = std::min<uint32_t>(std::max<uint32_t>(EightViewScreenCount(), kNativeLocals + 1), kMaxScreens); // 6, 8 or 12
    for (uint32_t s = 0; s < screens; ++s) {
        const float v = UpdateFader(ctx, Fader(AmbienceMgrFor(s), k, BankSlot(s)));
        if (!EightViewHere(s)) {
            continue;
        }
        ++heard;
        sum += v;
        panned += v * EightViewColumnPan(s);
    }
    const float volume = heard != 0 ? sum / static_cast<float>(heard) : 0.0f;
    if (volume <= 0.0f) {
        ctx->gpr[3] = sound;
        ctx->gpr[4] = 0;
        MKW_GUEST_FUNC(8008E330)(ctx); // nw4r BasicSound: stop (no fade)
    } else {
        ctx->gpr[3] = sound;
        ctx->gpr[4] = 0;
        ctx->fpr[1].d = volume;
        MKW_GUEST_FUNC(8008F560)(ctx); // nw4r BasicSound: set volume (no fade)
        Memory::WriteFloat32(sound + kSoundPan, panned / sum);
    }
    *ctx = saved;
}
REGISTER_NATIVE_WRAPPER_AS(0x806FD818, Ambience_Update_806fd818, "Ambience_Update_806fd818");

// ---- Stage 3: the leading local player ----------------------------------------------------------
// Audio::RaceMgr::UpdateLocalPlayerParams (USA 0x80709A70), every frame: finds the local player
// furthest ahead among the screen owners hudPlayerIds[0 .. screen count) (racedata +0xB84): the
// lowest race position (RaceinfoPlayer +32), and stores it in RaceMgr +62 (position), +63 (racer)
// and +60 (that racer's lap, RaceinfoPlayer +38; +61 keeps the previous +60). The race music follows
// it (the final-lap change). Screens 4-7's owners (hudPlayerIds[4..7]) are then weighed the same way.
extern "C" void RaceMgr_UpdateLocalPlayerParams_80711514(CpuContext* ctx) {
    const uint32_t raceMgr = ctx->gpr[3];
    MKW_GUEST_NEXT(80711514)(ctx);
    if (EightViewScreenCount() <= kNativeLocals || !IsRam(raceMgr)) {
        return;
    }
    const uint32_t racedata = Memory::Read32(MKW_ADDR(kRacedataInstance));
    const uint32_t raceinfo = Memory::Read32(MKW_ADDR(kRaceinfoInstance));
    const uint32_t players = IsRam(raceinfo) ? Memory::Read32(raceinfo + 0xC) : 0;
    if (!IsRam(racedata) || !IsRam(players)) {
        return;
    }
    const bool all = EightViewHere(0) && EightViewHere(kMaxScreens - 1); // (else only this game's players count)
    uint8_t best = all ? Memory::Read8(raceMgr + 62) : 0xFF;
    int32_t leader = -1;
    for (uint32_t screen = all ? kNativeLocals : 0; screen < kMaxScreens; ++screen) {
        // A TV screen's racer is a CPU, and in a 6-screen race hudPlayerIds[6..7] are other data.
        if (!EightViewIsPlayerScreen(screen) || !EightViewHere(screen)) {
            continue;
        }
        const auto racer = static_cast<int8_t>(EightViewRacerOnScreen(screen)); // the race screen table
        if (racer < 0 || racer >= 12) {
            continue;
        }
        const uint32_t info = Memory::Read32(players + static_cast<uint32_t>(racer) * 4);
        if (!IsRam(info)) {
            continue;
        }
        const uint8_t position = Memory::Read8(info + 32);
        if (position < best) {
            best = position;
            leader = racer;
        }
    }
    if (leader >= 0) {
        const uint32_t info = Memory::Read32(players + static_cast<uint32_t>(leader) * 4);
        Memory::Write8(raceMgr + 62, best);
        Memory::Write8(raceMgr + 63, static_cast<uint8_t>(leader));
        Memory::Write8(raceMgr + 60, Memory::Read8(info + 38));
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80711514, RaceMgr_UpdateLocalPlayerParams_80711514,
                           "RaceMgr_UpdateLocalPlayerParams_80711514");

// ---- Stage 3: item sounds for screens 4-7 -------------------------------------------------------
// The item roulette sound (id 226) is one 2D sound shared by the screens: Item::Player asks for it per
// screen with 0x8070DBA4(rsar, screen) (USA; RaceRSARPlayer at USA 0x809BDC10), which sets a flag byte
// at rsar +21 + screen, only for screen < the audio screen count (4), while rsar +16 != 68, outside
// one game type (racedata +0xB74 == 1) and while that screen's racer hasn't finished (Raceinfo player
// +0x38 bit 0x2). Once a frame 0x8070DC50 (from RaceRSARPlayer::Calc) counts the flags, plays the
// sound if any is set, pans it by which screens asked (even = left, odd = right: the 2x2 layout) and
// clears them. Item::Player only asks for screens below 4 (Item::Player +564, set from the racer's
// screen when it's built; refreshed for racers 5-8 in eight_view_mode.cpp).
//
// For screens 4-7 the flags are kept here (rsar +25.. holds other fields), the sound is started by the
// game's own code (one real flag raised for the call when only screens 4-7 asked), and the pan is set
// afterwards by grid column over all 8 screens, as for the other per-player sounds.
namespace {
std::array<uint8_t, kMaxScreens - kNativeLocals> g_itemFlags{}; // screens 4-11
const uint32_t kItemSound = MKW_ADDR(kItemSoundInstance); // the item sound (BasicSound*), pan at +168
void ResetItemSound() { g_itemFlags = {}; }
} // namespace

// 0x8070DBA4 (USA): a screen asks for the item sound. Item::Player's own checks only let screens
// 0-3 through (unsigned "+564 < 4"), so for racers 5-8 eight_view_mode.cpp keeps their Item::Player
// screen as 0-3 and, while one of their item updates runs, EightViewItemSoundBank() is true: the
// screen asked for is then screen + 4 (a per-call bank 1).
uint32_t EightViewItemSoundBank(); // eight_view_mode.cpp: 0, or the bank of the item call's screen
extern "C" void RaceRsarPlayer_RequestItemSound_80715648(CpuContext* ctx) {
    const uint32_t rsar = ctx->gpr[3];
    auto screen = static_cast<int8_t>(ctx->gpr[4] & 0xFF);
    if (EightViewScreenCount() > kNativeLocals && screen >= 0 && screen < static_cast<int32_t>(kNativeLocals) &&
        EightViewItemSoundBank() != 0) {
        screen = static_cast<int8_t>(screen + static_cast<int32_t>(kBankSize * EightViewItemSoundBank()));
    }
    if (EightViewScreenCount() > kNativeLocals && screen >= 0 && !EightViewHere(static_cast<uint32_t>(screen))) {
        return;
    }
    if (EightViewScreenCount() <= kNativeLocals || screen < static_cast<int32_t>(kNativeLocals) || screen >= static_cast<int32_t>(kMaxScreens)) {
        MKW_GUEST_NEXT(80715648)(ctx);
        return;
    }
    if (!EightViewIsPlayerScreen(static_cast<uint32_t>(screen))) {
        return; // a TV screen's CPU: no roulette sound, like any CPU
    }
    // The game's own conditions, for this screen.
    const uint32_t racedata = Memory::Read32(MKW_ADDR(kRacedataInstance));
    const uint32_t raceinfo = Memory::Read32(MKW_ADDR(kRaceinfoInstance));
    const uint32_t players = IsRam(raceinfo) ? Memory::Read32(raceinfo + 0xC) : 0;
    if (!IsRam(rsar) || Memory::Read32(rsar + 16) == 68 || !IsRam(racedata) ||
        Memory::Read32(racedata + 0xB74) == 1 || !IsRam(players)) {
        return;
    }
    const auto racer = static_cast<int8_t>(EightViewRacerOnScreen(screen)); // the race screen table
    const uint32_t info = racer >= 0 && racer < 12 ? Memory::Read32(players + static_cast<uint32_t>(racer) * 4) : 0;
    if (!IsRam(info) || (Memory::Read32(info + 0x38) & 2u) != 0) {
        return;
    }
    g_itemFlags[static_cast<size_t>(screen - static_cast<int32_t>(kNativeLocals))] = 1;
}
REGISTER_NATIVE_WRAPPER_AS(0x80715648, RaceRsarPlayer_RequestItemSound_80715648,
                           "RaceRsarPlayer_RequestItemSound_80715648");

// 0x8070DC50 (USA): plays the item sound for the screens that asked, once a frame.
extern "C" void RaceRsarPlayer_UpdateItemSound_807156f4(CpuContext* ctx) {
    const uint32_t rsar = ctx->gpr[3];
    if (EightViewScreenCount() <= kNativeLocals || !IsRam(rsar)) {
        MKW_GUEST_NEXT(807156F4)(ctx);
        return;
    }
    std::array<uint8_t, kMaxScreens> asked{};
    bool any = false;
    for (uint32_t s = 0; s < kMaxScreens; ++s) {
        asked[s] = s < kNativeLocals ? Memory::Read8(rsar + 21 + s) : g_itemFlags[s - kNativeLocals];
        any |= asked[s] != 0;
    }
    g_itemFlags = {};
    bool raised = false;
    if (any && std::none_of(asked.begin(), asked.begin() + kNativeLocals, [](uint8_t a) { return a != 0; })) {
        Memory::Write8(rsar + 21, 1); // only screens 4-7 asked: let the game start the sound
        raised = true;
    }
    MKW_GUEST_NEXT(807156F4)(ctx);
    if (raised) {
        Memory::Write8(rsar + 21, 0); // the game clears its flags; make sure
    }
    if (!any) {
        return;
    }
    float pan = 0.0f;
    int count = 0;
    for (uint32_t s = 0; s < kMaxScreens; ++s) {
        if (asked[s]) {
            pan += EightViewColumnPan(s);
            ++count;
        }
    }
    const uint32_t sound = Memory::Read32(kItemSound);
    if (IsRam(sound) && count > 0) {
        Memory::WriteFloat32(sound + kSoundPan, pan / static_cast<float>(count));
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x807156F4, RaceRsarPlayer_UpdateItemSound_807156f4,
                           "RaceRsarPlayer_UpdateItemSound_807156f4");

namespace {
void MirrorReverbEntries(); // B14, below
}
// Audio::RaceMgr::Calc (USA 0x807091FC), every frame: checks the guards.
extern "C" void RaceMgr_Calc_80710ca0(CpuContext* ctx) {
    MKW_GUEST_NEXT(80710CA0)(ctx);
    MirrorReverbEntries();
    for (Guarded& g : g_guarded) {
        if (g.object == 0 || g.reported) {
            continue;
        }
        const uint32_t a = Memory::Read32(g.end);
        const uint32_t b = Memory::Read32(g.end + 4);
        if (a != kGuardPattern || b != kGuardPattern) {
            g.reported = true;
            RT_LOGF("eight-view", "audio guard: %s (%08X) was written past its end: %08X %08X%c", g.name, g.object, a,
                    b, 10);
        }
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80710CA0, RaceMgr_Calc_80710ca0, "RaceMgr_Calc_80710ca0");

// ---- Voice stop for players 5-12 (doc 40 B14, doc 95 section 3) --------------------------------------
// Audio::CharacterActor::Update (USA 0x8085FBD0): with a voice pending (actor +1740 set), it stops the voice when
// a float of its own matches ReverbMgr entry `screen` (the manager at [USA 0x809BDB90], 172 bytes; 4 entries of
// 28 bytes from +60, the value at entry +20, so +80 + screen x 28; screen = the race scenario player's +5). The 4
// entries are EGG::AudioTrack faders that ReverbMgr's own Disable, Clear and Disable2 set (USA 0x806F97E8,
// 0x806F980C, 0x806F9AAC: all 4 to one value); the manager itself reads only entry 0. Screens 4-11 read 20-244
// bytes past the manager, into the next heap block. So the manager is made with room for 12 entries (it is made
// at boot, Audio::Manager::Init, so always), entries 4-11 start as copies of entries 0-3, and every frame entry s
// takes entry s % 4's value: a player 5-12 gets the answer the player 1-4 of the same place in their bank gets.
namespace {
constexpr uint32_t kReverbMgrSize = 172;
constexpr uint32_t kReverbEntriesAt = 60;
constexpr uint32_t kReverbEntrySize = 28;
constexpr uint32_t kReverbEntryValue = 20;
uint32_t ReverbMgrSize12() { return kReverbEntriesAt + kMaxScreens * kReverbEntrySize; }
uint32_t g_reverbMgr = 0;
uint32_t g_reverbVtable = 0; // its vtable when made: a destroyed manager isn't written to

void MirrorReverbEntries() {
    if (g_reverbMgr == 0 || Memory::Read32(g_reverbMgr) != g_reverbVtable) {
        return;
    }
    for (uint32_t s = kNativeLocals; s < kMaxScreens; ++s) {
        const uint32_t from = g_reverbMgr + kReverbEntriesAt + (s % kNativeLocals) * kReverbEntrySize + kReverbEntryValue;
        Memory::Write32(g_reverbMgr + kReverbEntriesAt + s * kReverbEntrySize + kReverbEntryValue, Memory::Read32(from));
    }
}
} // namespace

// Audio::ReverbMgr::CreateInstance (USA 0x806F94D4), from Audio::Manager::Init and CreateAudioInstances.
extern "C" void ReverbMgr_CreateInstance_806fe3e4(CpuContext* ctx) {
    g_grow = {kReverbMgrSize, ReverbMgrSize12() + kGuardBytes};
    Grow grown;
    {
        struct Disarm {
            ~Disarm() { g_grow = {}; }
        } disarm;
        MKW_GUEST_NEXT(806FE3E4)(ctx);
        grown = g_grow;
    }
    const uint32_t mgr = ctx->gpr[3];
    if (!IsRam(mgr) || !grown.Has(mgr)) {
        RT_LOGF("eight-view", "audio: ERROR: ReverbMgr at %08X was not grown (%u grown); players 5-12's voice stop "
                "reads past it%c", mgr, grown.count, 10);
        return;
    }
    // Entries 4-11 as entries 0-3 were made (a vtable and three values; nothing points into an entry).
    for (uint32_t s = kNativeLocals; s < kMaxScreens; ++s) {
        for (uint32_t off = 0; off < kReverbEntrySize; off += 4) {
            Memory::Write32(mgr + kReverbEntriesAt + s * kReverbEntrySize + off,
                            Memory::Read32(mgr + kReverbEntriesAt + (s % kNativeLocals) * kReverbEntrySize + off));
        }
    }
    g_reverbMgr = mgr;
    g_reverbVtable = Memory::Read32(mgr);
    Memory::Write32(mgr + ReverbMgrSize12(), kGuardPattern);
    Memory::Write32(mgr + ReverbMgrSize12() + 4, kGuardPattern);
    RT_LOGF("eight-view", "audio: ReverbMgr %08X with entries for %u screens%c", mgr, kMaxScreens, 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x806FE3E4, ReverbMgr_CreateInstance_806fe3e4, "ReverbMgr_CreateInstance_806fe3e4");

// ---- "Ahead of the other local players" for players 5-12 (doc 40 B15, doc 95 section 3) --------------------
// Audio::SoundTriggerMgr::ApplyTrigger(mgr, trigger, screen, kart) (USA 0x80711178) inlines
// IsPlayerAheadOfOtherLocal (USA 0x807110B8): for i below mgr +17 (4) it puts the place of hudPlayerIds[i]'s racer
// in a stack buffer and, when i is the screen, takes it as its own place (r25); then "ahead" is no buffered place
// below its own. 17 of its 45 trigger kinds act on that answer. For screens 4-11, i never reaches the screen, so
// its own place was whatever r25 held on entry. The buffer has room for 8 places (r20's save follows), and
// hudPlayerIds has 4 entries, so the count can't simply be raised.
// Players 5-12 get the base game's question within their own bank of 4 screens, as their ambience has a bank of
// its own: is any other player of the bank (screens 4-7, 8-11) ahead? For the call, the count is 1 and
// hudPlayerIds[0] is the best placed other player of the bank (count 0 when the bank has no other player), and r25
// (saved and restored by the function) comes in as their own place. Screens 0-3 run untouched.
namespace {
constexpr uint32_t kTriggerLocalCount = 17;
constexpr uint32_t kHudPlayerIds = 0xB84; // Racedata: race scenario settings +0x1C, hudPlayerIds[4]
uint32_t RacerPlace(uint32_t raceinfo, int32_t racer) {
    const uint32_t players = IsRam(raceinfo) ? Memory::Read32(raceinfo + 0xC) : 0u;
    const uint32_t p = racer >= 0 && racer < 12 && IsRam(players) ? Memory::Read32(players + racer * 4u) : 0u;
    return IsRam(p) ? Memory::Read8(p + 0x20) : 0u;
}
bool g_triggerLogged = false;
} // namespace

extern "C" void SoundTriggerMgr_ApplyTrigger_80719044(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    const int32_t screen = static_cast<int8_t>(ctx->gpr[5]);
    const uint32_t screens = EightViewScreenCount();
    const uint32_t racedata = Memory::Read32(MKW_ADDR(kRacedataInstance));
    const uint32_t raceinfo = Memory::Read32(MKW_ADDR(kRaceinfoInstance));
    if (screens <= kNativeLocals || screen < static_cast<int32_t>(kNativeLocals) || screen >= static_cast<int32_t>(screens) ||
        !IsRam(mgr) || !IsRam(racedata) || !IsRam(raceinfo)) {
        MKW_GUEST_NEXT(80719044)(ctx);
        return;
    }
    const int32_t own = EightViewRacerOnScreen(static_cast<uint32_t>(screen));
    const uint32_t first = static_cast<uint32_t>(screen) / kNativeLocals * kNativeLocals;
    int32_t best = -1;
    uint32_t bestPlace = 0;
    for (uint32_t s = first; s < first + kNativeLocals && s < screens; ++s) {
        const int32_t racer = EightViewRacerOnScreen(s);
        if (s == static_cast<uint32_t>(screen) || racer < 0 || racer == own) {
            continue;
        }
        const uint32_t place = RacerPlace(raceinfo, racer);
        if (best < 0 || place < bestPlace) {
            best = racer;
            bestPlace = place;
        }
    }
    const uint32_t ownPlace = RacerPlace(raceinfo, own);
    if (!g_triggerLogged) {
        g_triggerLogged = true;
        RT_LOGF("eight-view", "audio: sound trigger for screen %d: own place %u, best other of screens %u-%u: racer %d place %u%c",
                screen + 1, ownPlace, first + 1, std::min(first + kNativeLocals, screens), best + 1, bestPlace, 10);
    }
    const uint8_t count = Memory::Read8(mgr + kTriggerLocalCount);
    const uint8_t hud0 = Memory::Read8(racedata + kHudPlayerIds);
    const uint32_t r25 = ctx->gpr[25];
    Memory::Write8(mgr + kTriggerLocalCount, best >= 0 ? 1u : 0u);
    if (best >= 0) {
        Memory::Write8(racedata + kHudPlayerIds, static_cast<uint8_t>(best));
    }
    ctx->gpr[25] = ownPlace;
    MKW_GUEST_NEXT(80719044)(ctx);
    Memory::Write8(mgr + kTriggerLocalCount, count);
    Memory::Write8(racedata + kHudPlayerIds, hud0);
    ctx->gpr[25] = r25;
}
REGISTER_NATIVE_WRAPPER_AS(0x80719044, SoundTriggerMgr_ApplyTrigger_80719044, "SoundTriggerMgr_ApplyTrigger_80719044");
