// The countdown for people who haven't picked (pick_countdown.h).
#include "pick_countdown.h"

#include <cstdio>

using namespace pick_countdown;

namespace {
int failures = 0;
void Expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}
constexpr Times kT{20, 30};
// Frames until `want` comes (0: not within `most`).
uint32_t Until(Countdown& c, Event want, uint32_t in, uint32_t done, uint32_t most, uint32_t page = 1) {
    for (uint32_t f = 1; f <= most; ++f) {
        if (c.Step(page, &kT, in, done, false) == want) return f;
    }
    return 0;
}
} // namespace

int main() {
    {
        Countdown c;
        Expect(Until(c, Event::Starts, 0xF, 0x1, 1000000) == 0 && !c.runs && !c.shown, "several still choosing: never, however long");
        Expect(Until(c, Event::Starts, 0xF, 0x7, 10) == 1, "then only one is: at once");
        Expect(!c.shown && c.left == 30 * kFps, "then its whole time, not seen yet");
        uint32_t ticks = 0, last = 0, f = 0, seen = 0;
        for (Event e = Event::None; e != Event::Zero && f < 10000; ++f) {
            e = c.Step(1, &kT, 0xF, 0x7, false);
            seen += c.shown;
            ticks += e == Event::Tick, last += e == Event::LastTicks;
        }
        Expect(f == 30 * kFps && ticks == 7 && last == 3 && c.up, "9 to 3 tick, 2 to 0 the other sound, then zero");
        Expect(seen == kShows * kFps, "seen for its last 20 seconds");
        Expect(c.Step(1, &kT, 0xF, 0x7, false) == Event::None && c.up, "zero once");
        c.Step(1, &kT, 0xF, 0x3, false);
        Expect(c.up, "nor again with a pick taken back at zero");
    }
    {
        Countdown c;
        Expect(Until(c, Event::Starts, 0xF, 0x7, 10000) == 20 * kFps, "one left: not before the page has been up a while");
        Countdown d, e;
        Expect(Until(d, Event::Starts, 0xFF, 0x3F, 10000) == 20 * kFps && Until(e, Event::Starts, 0xFF, 0x1F, 100000) == 0, "eight: two left, not three");
        Expect(LastFew(12) == 3 && LastFew(11) == 2 && LastFew(8) == 2 && LastFew(7) == 1 && LastFew(4) == 1 && LastFew(2) == 1, "a quarter, at least one");
    }
    { // More are choosing again: it stops and hides, and starts over, its whole time.
        Countdown c;
        Until(c, Event::Starts, 0xF, 0x7, 10000);
        for (int i = 0; i < 700; ++i) c.Step(1, &kT, 0xF, 0x7, false);
        const bool seen = c.shown;
        c.Step(1, &kT, 0xF, 0x3, false);
        Expect(seen && !c.shown && !c.runs, "a pick taken back: it stops");
        Expect(Until(c, Event::Starts, 0xF, 0x3, 100000) == 0, "and stays off");
        Expect(Until(c, Event::Starts, 0xF, 0x7, 10) == 1 && c.left == 30 * kFps && !c.shown, "picked again: from the start");
    }
    {
        Countdown c;
        Expect(Until(c, Event::Starts, 0x1, 0x0, 100000) == 0 && !c.shown, "one player: none");
        Expect(Until(c, Event::Zero, 0xF, 0xF, 100000) == 0 && !c.shown, "everyone has picked: none");
    }
    {
        Countdown c;
        Until(c, Event::Starts, 0xF, 0x7, 10000);
        for (int i = 0; i < 700; ++i) c.Step(1, &kT, 0xF, 0x7, false);
        const uint32_t left = c.left;
        for (int i = 0; i < 5000; ++i) c.Step(1, &kT, 0xF, 0x7, true);
        Expect(c.left == left && c.shown, "paused: it stands still");
        c.Step(1, &kT, 0x7, 0x3, false);
        Expect(c.runs && c.left == left - 1, "someone carried on without: it goes on");
        c.Step(1, &kT, 0x17, 0x3, false);
        Expect(c.left != left - 2, "someone new: from the start");
        c.Step(2, &kT, 0x17, 0x1, false);
        Expect(!c.runs && !c.shown && c.frames == 1, "another page: from the start");
        c.Step(1, &kT, 0x17, 0x1, false);
        Expect(!c.runs && c.frames == 1, "the page again: from the start");
        c.Step(0, nullptr, 0x17, 0, false);
        Expect(!c.shown && c.page == ~0u, "a page without one");
    }
    {
        Countdown c;
        Until(c, Event::Starts, 0x3, 0x1, 10000);
        for (int i = 0; i < 700; ++i) c.Step(1, &kT, 0x3, 0x1, false);
        c.Step(1, &kT, 0x3, 0x3, false);
        const bool hidden = !c.shown;
        c.Step(1, &kT, 0x3, 0x1, false);
        Expect(hidden && c.shown && c.runs, "everyone had picked for a moment: it goes on from where it was");
    }
    if (failures == 0) std::printf("pick countdown: all pass\n");
    return failures == 0 ? 0 : 1;
}
