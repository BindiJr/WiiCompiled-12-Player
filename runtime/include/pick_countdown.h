#pragma once
// The countdown for people who haven't picked (doc 102 section 8.8; the pages in menu_front_end_countdown.part.h): its
// times and rules, apart from the game, for the unit tests.
//
// The game's own (its online pages, CountDownTimerControl; SELECTStageMgr runs it): 30 s for the character, the vehicle and
// the course together; it shows for the last 10 s, a sound a second (65, from 2 on 66, 67 at zero), and at zero the
// character and vehicle under the cursor are taken and the course is random. Ours has more time, a page at a time.
#include <bit>
#include <cstdint>

namespace pick_countdown {
// THE RULE (the user, Dec 27): it starts because most people have picked, never because a page has been up long. Only the last
// few are still choosing (a quarter of the people, at least one), and the page has been up `least` seconds. If a pick is taken
// back and more are choosing again, it stops, and starts over when enough have picked. It is seen for its last 20 seconds.
// THE TIMES, in seconds; `count`: how long it runs.
struct Times {
    uint32_t least, count;
};
constexpr Times kCharacters{45, 45}; // (a character, a vehicle and a drift, or a Mii)
constexpr Times kTeams{30, 30};
constexpr Times kScreens{30, 30};
constexpr Times kCourses{30, 30};
constexpr uint32_t kShows = 20;
constexpr uint32_t kUrgent = 10; // the last seconds: a sound each, and the digits redden and flash (the game's Alert)
constexpr uint32_t LastFew(uint32_t people) { return people < 8 ? 1 : people / 4; }

constexpr uint32_t kFps = 60;

enum class Event : uint8_t { None, Starts, Tick, LastTicks, Zero };

struct Countdown {
    uint32_t page = ~0u, joined = 0;
    uint32_t frames = 0; // the page's, up to `least`
    uint32_t left = 0;   // frames left
    bool runs = false;   // it has started on this page
    bool up = false;     // it reached zero: the picks are being taken
    bool shown = false;  // on screen

    // A frame. `page`: the page it is for (any other number: none, no countdown); `joined`, `done`: a bit a player;
    // `paused`: a controller is gone, or the page is changing.
    Event Step(uint32_t onPage, const Times* times, uint32_t in, uint32_t done, bool paused) {
        if (times == nullptr || onPage != page || (in & ~joined) != 0) { // (a page opened again, or someone new: from the start)
            *this = Countdown{};
            page = times != nullptr ? onPage : ~0u;
        }
        joined = in;
        done &= in;
        const auto people = static_cast<uint32_t>(std::popcount(in)), picked = static_cast<uint32_t>(std::popcount(done));
        if (times == nullptr || people < 2 || picked == people) { // (alone, or everyone has picked)
            shown = false;
            return Event::None;
        }
        const bool few = people - picked <= LastFew(people);
        if (!few && !up) runs = false;
        shown = runs && left <= kShows * kFps;
        if (paused || up) return Event::None;
        if (!runs) {
            if (frames < times->least * kFps) ++frames;
            if (!few || frames < times->least * kFps) return Event::None;
            runs = true;
            left = times->count * kFps;
            return Event::Starts;
        }
        const uint32_t second = left / kFps;
        --left;
        if (left == 0) {
            up = true;
            return Event::Zero;
        }
        if (left / kFps == second || left / kFps >= kUrgent) return Event::None;
        return left / kFps > 2 ? Event::Tick : Event::LastTicks;
    }
};
} // namespace pick_countdown
