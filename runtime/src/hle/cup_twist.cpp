// Cup twist (cup_twist.h; doc 114 section 7): the twist of the race and each racer's coins.
#include "cup_twist.h"

#include "env_switches.h"

#include <array>
#include <atomic>
#include <cstring>

namespace cup_twist {
namespace {

constexpr uint32_t kRacers = 12;

std::atomic<Twist> g_twist{Twist::Off};
std::array<std::atomic<uint8_t>, kRacers> g_coins{};

constexpr const char* kNames[] = {"off", "bounty", "giant-killer", "revenge", "slipstream", "untouchable"};

// MKW_CUP_TWIST=<name> (test switch): this twist in every race, whatever the menus set.
bool ForcedTwist(Twist& twist) {
    static const int s_forced = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST");
        if (v == nullptr || v[0] == 0) return -1;
        for (int i = 0; i < static_cast<int>(std::size(kNames)); ++i) {
            if (std::strcmp(v, kNames[i]) == 0) return i;
        }
        return -1;
    }();
    if (s_forced < 0) return false;
    twist = static_cast<Twist>(s_forced);
    return true;
}

} // namespace

void SetTwist(Twist twist) {
    g_twist.store(twist, std::memory_order_relaxed);
}

Twist CurrentTwist() {
    Twist forced{};
    if (ForcedTwist(forced)) return forced;
    return g_twist.load(std::memory_order_relaxed);
}

const char* TwistName(Twist twist) {
    const auto i = static_cast<size_t>(twist);
    return i < std::size(kNames) ? kNames[i] : "off";
}

uint32_t CoinsThisRace(uint32_t racer) {
    return racer < kRacers ? g_coins[racer].load(std::memory_order_relaxed) : 0u;
}

} // namespace cup_twist
