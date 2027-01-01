// The music log: one line, with the clock time, each time something about the music or the menus' state changes.
//   music: 23:41:07.512 music 85 (SEQ_O_SELECT) playing (sound player 0); now: 85 playing
//   music: 23:41:09.020 page characters (section 0x54), 1 TV, VS
// So a playtest's log says which music ran at every page, race and TV change (playtest notes 7, 10, 11, 19 and 34 of Dec 27,
// 2026: that night's logs had neither the music nor the time of day).
//
// The game's music is whatever is on the archive player's first SoundPlayer (PL_BGM, two at once): the menus' sequence, the
// races' streams, the fanfares. "prepared" is a sound loaded and waiting, silent (the game's character page prepares the
// race's opening fanfare that way: SinglePlayer::PrepareSound); "playing" is one that has begun. Read once a pad read, about
// ten guest reads; written only on a change.
#include "music_log.h"

#include "memory.h"
#include "mkw/guest_types.h"
#include "runtime_log.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>

namespace music_log {
namespace {
using mkw::IsGuestPointer;

// nw4r::snd::SoundArchivePlayer +52: its SoundPlayers, 92 bytes each. SoundPlayer: +0 the sounds on it (count), +4 the list's
// end node (next, prev), +44 its volume. BasicSound (USA 0x8008E040-0x8008F870, the same layout in every region): +120 told to
// start, +121 started, +123 fading out to stop, +124 pause state (1, 2 paused), +136 the frames it has played, +144 the sound's id, +152 the volume it is
// going to, +232 its node in the player's list.
constexpr uint32_t kPlayers = 52, kMusicPlayer = 0, kListEnd = 4, kPlayerVolume = 44;
constexpr uint32_t kStartFlag = 120, kStarted = 121, kFadingOut = 123, kPause = 124, kFrames = 136, kId = 144, kVolume = 152, kNode = 232;
constexpr uint32_t kMost = 6; // (the game allows two on this player)

enum State : uint8_t { kPrepared, kPlaying, kPaused, kSilent, kFading };
struct Sound {
    uint32_t address = 0, id = 0;
    State state = kPrepared;
    uint32_t frames = 0; // how long it has played; a sound stopped and another begun in its place counts from 0 again
    bool Same(const Sound& later) const { return address == later.address && id == later.id && frames <= later.frames; }
};
struct Sounds {
    std::array<Sound, kMost> at{};
    uint32_t count = 0;
};
uint32_t g_archivePlayer = 0;
Sounds g_now;
Menus g_menus;
uint32_t g_section = 0xFFFFFFFFu;

const char* Name(uint32_t id) {
    switch (id) {
    case 84: return " (title)";
    case 85: return " (menus)";
    case 86: return " (Grand Prix opening)";
    case 87: return " (battle opening)";
    case 89: return " (race start)";
    case 90: return " (battle start)";
    default: return "";
    }
}
const char* Text(State s) {
    switch (s) {
    case kPrepared: return "prepared, silent";
    case kPlaying: return "playing";
    case kPaused: return "paused";
    case kSilent: return "playing at volume 0";
    default: return "fading out";
    }
}
std::string Text(const Sounds& s) {
    std::string text;
    for (uint32_t i = 0; i < s.count; ++i) {
        text += (i > 0 ? ", " : "") + std::to_string(s.at[i].id) + " " + Text(s.at[i].state);
    }
    return text.empty() ? "none" : text;
}
std::string Clock() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    char text[32];
    std::snprintf(text, sizeof(text), "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min, local.tm_sec, static_cast<int>(ms));
    return text;
}

Sounds Read() {
    Sounds s;
    const uint32_t players = IsGuestPointer(g_archivePlayer) ? Memory::Read32(g_archivePlayer + kPlayers) : 0;
    if (!IsGuestPointer(players)) {
        return s;
    }
    const uint32_t player = players + kMusicPlayer * 92, end = player + kListEnd;
    const uint32_t count = Memory::Read32(player);
    if (count == 0 || count > 64) {
        return s;
    }
    const bool playerSilent = Memory::ReadFloat32(player + kPlayerVolume) <= 0.0f;
    uint32_t node = Memory::Read32(end);
    while (s.count < kMost && s.count < count && node != end && IsGuestPointer(node)) {
        const uint32_t sound = node - kNode;
        Sound& out = s.at[s.count++];
        out.address = sound;
        out.id = Memory::Read32(sound + kId);
        out.frames = Memory::Read32(sound + kFrames);
        const uint32_t pause = Memory::Read32(sound + kPause);
        out.state = Memory::Read8(sound + kFadingOut) != 0 ? kFading
                    : Memory::Read8(sound + kStartFlag) == 0 && Memory::Read8(sound + kStarted) == 0 ? kPrepared
                    : pause == 1 || pause == 2 ? kPaused
                    : playerSilent || Memory::ReadFloat32(sound + kVolume) <= 0.0f ? kSilent
                                                                                   : kPlaying;
        node = Memory::Read32(node);
    }
    return s;
}
const Sound* FindNow(const Sounds& now, const Sound& was) {
    for (uint32_t i = 0; i < now.count; ++i) {
        if (was.Same(now.at[i])) return &now.at[i];
    }
    return nullptr;
}
const Sound* FindBefore(const Sounds& before, const Sound& is) {
    for (uint32_t i = 0; i < before.count; ++i) {
        if (before.at[i].Same(is)) return &before.at[i];
    }
    return nullptr;
}
bool Changed(const Sounds& before, const Sounds& now) {
    if (before.count != now.count) return true;
    for (uint32_t i = 0; i < now.count; ++i) {
        if (!before.at[i].Same(now.at[i]) || before.at[i].state != now.at[i].state) return true;
    }
    return false;
}
} // namespace

uint32_t ArchivePlayer() { return g_archivePlayer; } // (race_rollback.part.h)
void SetArchivePlayer(uint32_t archivePlayer) { g_archivePlayer = archivePlayer; }

std::string Now() { return Text(Read()); }

void Step(uint32_t section, const Menus& menus) {
    if (section != g_section || !(menus == g_menus)) {
        static constexpr const char* kModes[] = {"VS", "Team VS", "Balloon Battle", "Coin Runners"};
        RT_LOGF("music", "%s page %s (section 0x%02X), %u TV%s, %s%c", Clock().c_str(), menus.page, section, menus.tvs,
                menus.tvs > 1 ? "s" : "", kModes[menus.mode % 4], 10);
        g_section = section;
        g_menus = menus;
    }
    const Sounds now = Read();
    if (!Changed(g_now, now)) {
        g_now = now; // (their frames)
        return;
    }
    const std::string all = Text(now);
    for (uint32_t i = 0; i < g_now.count; ++i) {
        const Sound& was = g_now.at[i];
        if (FindNow(now, was) == nullptr) {
            RT_LOGF("music", "%s music %u%s gone, was %s (sound player %u); now: %s%c", Clock().c_str(), was.id, Name(was.id),
                    Text(was.state), kMusicPlayer, all.c_str(), 10);
        }
    }
    for (uint32_t i = 0; i < now.count; ++i) {
        const Sound& is = now.at[i];
        const Sound* was = FindBefore(g_now, is);
        if (was == nullptr || was->state != is.state) {
            RT_LOGF("music", "%s music %u%s %s (sound player %u); now: %s%c", Clock().c_str(), is.id, Name(is.id),
                    Text(is.state), kMusicPlayer, all.c_str(), 10);
        }
    }
    g_now = now;
}
} // namespace music_log
