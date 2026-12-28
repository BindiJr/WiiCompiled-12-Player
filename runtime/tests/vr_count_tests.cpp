// VR counting up or down on the race's results page (vr_count.h).
#include "vr_count.h"

#include <cstdio>

int main() {
    using vr_count::Shown;
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        if (!ok) ++failures, std::printf("FAIL %s\n", what);
    };
    expect(Shown(5058, 58, 0) == 5000 && Shown(4942, -58, 0) == 5000, "from what it was");
    expect(Shown(5058, 58, 100) == 5058 && Shown(4942, -58, 101) == 4942, "to what it is, in 100 frames");
    expect(Shown(5058, 58, 50) == 5029 && Shown(4942, -58, 50) == 4971, "evenly, up and down");
    expect(Shown(5005, 5, 5) == 5001 && Shown(5005, 5, 25) == 5005, "a small change: one every 5 frames");
    expect(Shown(5000, 0, 0) == 5000 && Shown(5058, 58, 100000) == 5058, "none, and long after");
    int32_t was = 5000;
    bool even = true;
    for (uint32_t f = 0; f < 120; ++f) even = even && Shown(5090, 90, f) >= was, was = Shown(5090, 90, f);
    expect(even, "never back");
    if (failures == 0) std::printf("vr count: all pass\n");
    return failures == 0 ? 0 : 1;
}
