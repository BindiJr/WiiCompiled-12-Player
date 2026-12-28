// Who guides the group on our menu pages (group_lead.h).
#include "group_lead.h"

#include <cstdio>

int main() {
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        if (!ok) ++failures, std::printf("FAIL %s\n", what);
    };
    std::array<std::string, group_lead::kSeats> pads{"a", "b", "c", "d"};
    group_lead::Lead l;
    uint32_t in = 0;
    const auto now = [&](uint32_t seats) {
        in = seats;
        l.Update(in, [&](uint32_t s) { return pads[s]; });
        return l.Seat(in);
    };
    expect(now(0) == -1, "nobody in");
    expect(now(0x1) == 0 && now(0x7) == 0, "the first in leads");
    expect(now(0x6) == 1, "player 1 left: player 2");
    pads[0] = "new";
    expect(now(0x7) == 1, "someone new in seat 1 doesn't take over");
    pads[3] = "a";
    expect(now(0xF) == 3, "the first one back on their controller leads again, in another seat too");
    l.Swap(3, 0), std::swap(pads[3], pads[0]);
    expect(l.Seat(in) == 0, "seats traded: the lead goes with the player");
    expect(now(0xE) == 1, "gone again: whoever led after them");
    expect(now(0xC) == 2, "and gone: the lowest number still in");
    pads[1] = "b";
    expect(now(0xE) == 1, "player 2 back: before player 3");
    pads[1] = "";
    expect(now(0xE) == 1, "a controller gone for a moment: still theirs");
    expect(l.Seat(in & ~2u) == 2, "without them: the next one");
    l.Reset();
    pads = {"x", "y"};
    expect(now(0x3) == 0, "a new night");
    if (failures == 0) std::printf("group lead: all pass\n");
    return failures == 0 ? 0 : 1;
}
