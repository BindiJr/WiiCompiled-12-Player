#include "race_link_ease.h"
#include "race_link_line.h"

#include <cstdio>
#include <utility>

using namespace race_link_line;
namespace {
int g_failed = 0;
void Check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL: %s\n", what), ++g_failed;
}
constexpr uint32_t A(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { return a << 24 | b << 16 | c << 8 | d; }
Steps At(float there, float slowest = 0) {
    Ping p;
    for (int i = 0; i < 100; ++i) p.Add(slowest != 0 && i % 10 == 0 ? slowest : there);
    return StepsFor(p);
}
} // namespace

int main() {
    Check(PrivateAddress(A(127, 0, 0, 1)) && PrivateAddress(A(10, 1, 2, 3)) && PrivateAddress(A(172, 16, 0, 1)) && PrivateAddress(A(172, 31, 255, 1)) &&
              PrivateAddress(A(192, 168, 0, 9)) && PrivateAddress(A(169, 254, 1, 1)),
          "a home network's");
    Check(PrivateAddress(A(100, 64, 0, 1)) && PrivateAddress(A(100, 127, 255, 254)), "a private network's over the internet");
    Check(!PrivateAddress(A(100, 63, 255, 255)) && !PrivateAddress(A(100, 128, 0, 0)) && !PrivateAddress(A(8, 8, 8, 8)) && !PrivateAddress(A(172, 32, 0, 1)) &&
              !PrivateAddress(A(172, 15, 0, 1)) && !PrivateAddress(A(192, 169, 0, 1)) && !PrivateAddress(0) && !PrivateAddress(0xFFFFFFFFu),
          "nobody else's");
    const uint8_t ours[4] = {'M', 'K', 'R', 'N'}, other[4] = {'G', 'E', 'T', ' '};
    Check(OurMessage(ours, 4) && !OurMessage(ours, 3) && !OurMessage(other, 4), "our messages");

    Check(StepsFor(Ping{}).delay == 3 && StepsFor(Ping{}).guess == 7, "nothing known yet");
    Check(At(4).delay == 1, "home: 1 step");
    Check(At(60).delay == 2, "30 ms one way: 2 steps");
    Check(At(90).delay == 3 && At(230).delay == 3, "up to 115 ms one way: 3");
    Check(At(260).delay == 4 && At(300).delay == 5 && At(900).delay == 5, "farther: 4, and never more than 5");
    uint32_t last = 0;
    for (float ms = 1; ms < 320; ms += 1) { // (up to 160 ms one way nothing ever has to wait)
        const Steps s = At(ms);
        Check(s.delay >= last && (s.delay + s.guess) * kStepMs >= ms / 2 + 2 * kStepMs - 0.01f, "the way is covered");
        last = s.delay;
    }
    Check(At(40, 260).delay == 2 && At(40, 260).guess == 8, "a slow message now and then: more guessing, not more delay");
    Ping p;
    p.Add(-1), p.Add(99999);
    for (int i = 0; i < 7; ++i) p.Add(20);
    Check(!p.Known(), "nonsense doesn't count");
    p.Add(20);
    Check(p.Known() && p.OneWay() == 10.0f, "one way is half");

    Ping way;
    Pace pace;
    const auto frames = [&](int count, float ms, bool same = true) { // (a note every 8)
        int changes = 0;
        for (int i = 0; i < count; ++i) {
            if (i % 8 == 0) way.Add(ms);
            changes += pace.Next(way, same) ? 1 : 0;
        }
        return changes;
    };
    frames(600, 30);
    pace.Start(way);
    Check(pace.Now().delay == 1 && frames(3000, 30) == 0, "a steady line: nothing changes");
    Check(frames(16, 400) == 0 && frames(1200, 30) == 0, "two slow messages change nothing");
    Check(frames(360, 120) == 2 && pace.Now().delay == 3, "it gets worse: two steps more within six seconds");
    Check(frames(600, 30) == 0 && frames(1000, 30, false) == 0, "better: not at once, and not in the middle of a press");
    Check(frames(1, 30) == 1 && frames(1200, 30) == 1 && pace.Now().delay == 1, "then one at a time");
    frames(600, 400);
    Check(pace.Now().delay == 5 && pace.Now().guess == 9, "far: 5 steps, guessing covers the rest");

    using race_link_ease::Ease;
    using race_link_ease::Place;
    const auto at = [](float x, float y, float z, float turn) {
        const float s = std::sin(turn), c = std::cos(turn);
        return Place{c, 0, s, x, 0, 1, 0, y, -s, 0, c, z};
    };
    const auto near = [](const Place& a, const Place& b, float by) {
        for (size_t i = 0; i < 12; ++i) {
            if (std::fabs(a[i] - b[i]) > (i % 4 == 3 ? by : 0.001f)) return false;
        }
        return true;
    };
    Ease ease;
    const Place before = at(5000, 100, -8000, 0.3f), after = at(5030, 90, -8020, 0.5f), then = at(5040, 90, -7990, 0.45f);
    Check(!ease.On() && ease.Shown(before) == before, "nothing to ease: as it is");
    ease.Correct(before, after);
    Check(ease.On() && near(ease.Shown(after), before, 0.05f), "put right: it stays where it was seen");
    ease.Fade();
    const Place half = ease.Shown(after);
    Check(half[3] > 5003 && half[3] < 5010, "then a fifth of the way a step");
    ease.Correct(after, then);
    Check(near(ease.Shown(then), half, 0.05f), "put right again on the way: no jump either");
    for (int i = 0; i < 40; ++i) ease.Fade();
    Check(!ease.On(), "and it gets there");
    ease.Correct(before, at(9000, 100, -8000, 0.3f));
    Check(!ease.On(), "put back on the course: at once");
    ease.Correct(before, at(5000, 100, -8000, 2.5f));
    Check(!ease.On(), "a spin: at once");

    const auto line = [](float there, float slowest = 0, int lose = 0) {
        Ping ping;
        Lost lost;
        for (int i = 0; i < 100; ++i) ping.Add(slowest != 0 && i % 10 == 0 ? slowest : there);
        for (uint32_t i = 1; i <= 100; ++i) {
            if (lose == 0 || i % static_cast<uint32_t>(lose) != 0) lost.Add(i);
        }
        return LineOf(ping, lost);
    };
    Check(LineOf(Ping{}, Lost{}) == Line::Unknown, "nothing known yet");
    Check(line(40) == Line::Good && line(160) == Line::Ok && line(300) == Line::Slow, "by the way's length");
    Check(line(40, 400) == Line::Uneven && line(40, 160) == Line::Ok, "now and then much slower");
    Check(line(40, 0, 10) == Line::Losing && line(40, 0, 50) == Line::Good, "one of ten lost, one of fifty");
    Lost late;
    for (uint32_t i = 1; i <= 64; ++i) late.Add(i % 2 == 0 ? i - 1 : i + 1); // (each two the wrong way round)
    Check(late.Percent() == 0, "late isn't lost");
    late.Add(5000);
    Check(late.Percent() >= 90, "a long silence is");
    late.Forget(), late.Add(900);
    Check(!late.Known() && late.Percent() == 0, "begins anywhere");

    Check(ExtraEvery(0.5f) == 0 && ExtraEvery(-5) == 0 && ExtraEvery(1) == 12 && ExtraEvery(2) == 4 && ExtraEvery(3) == 1, "the further behind, the more extra steps");
    Check(HoldsBack(-1, false) && !HoldsBack(-1, true) && HoldsBack(-4, true) && !HoldsBack(4, false), "the one ahead waits when that isn't enough");
    { // two games, one drawing at 45 a second: its race still goes at 60
        float ours = 0, theirs = 0, held = 0;
        uint32_t since = 0;
        for (int frame = 0; frame < 3600; ++frame) {
            theirs += 1;
            if (frame % 4 == 3) continue;
            ours += 1;
            if (const uint32_t every = ExtraEvery(theirs - ours); every != 0 && ++since >= every) since = 0, ours += 1;
            held = std::max(held, theirs - ours);
        }
        Check(held < 3.0f, "a slow PC keeps up");
    }
    Troubles troubles;
    const auto first = [&troubles](Line l, float behind, int frames) {
        for (int i = 1; i <= frames; ++i) {
            if (const Trouble t = troubles.Next(l, behind); t != Trouble::None) return std::pair(t, i);
        }
        return std::pair(Trouble::None, 0);
    };
    Check(first(Line::Good, 0, 2000).first == Trouble::None && first(Line::Losing, 0, 100).first == Trouble::None, "a short while is nothing");
    Check(first(Line::Good, 0, 1).first == Trouble::None && first(Line::Uneven, 0, 1000) == std::pair(Trouble::Line, 180), "a bad line for three seconds");
    Check(first(Line::Slow, 0, 2000).first == Trouble::None, "said once a race");
    Check(first(Line::Good, -4, 1000) == std::pair(Trouble::TheirPc, 300) && first(Line::Good, 4, 1000).first == Trouble::None, "who is slow, once too");
    troubles.Start();
    Check(first(Line::Good, 4, 1000) == std::pair(Trouble::OurPc, 300), "the next race says it again");
    if (g_failed == 0) std::printf("race_link_line: all pass\n");
    return g_failed;
}
