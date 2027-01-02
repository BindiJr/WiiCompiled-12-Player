#include "race_link_line.h"

#include <cstdio>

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
    Check(At(90).delay == 3 && At(400).delay == 3, "never more than 3");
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
    if (g_failed == 0) std::printf("race_link_line: all pass\n");
    return g_failed;
}
