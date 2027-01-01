// The race order strip's spacing (src/hle/eight_view/order_strip_fit.h, docs/8-player/132).
#include "order_strip_fit.h"
#include <cmath>
#include <cstdio>
#include <random>

int main() {
    using namespace strip_fit;
    int failures = 0;
    const auto check = [&](bool ok, const char* what) {
        if (!ok) ++failures, std::printf("FAIL: %s\n", what);
    };
    const auto near = [](float a, float b) { return std::fabs(a - b) < 1e-4f; };
    {
        Face f[3] = {{2.5f, 0.025f}, {2.4f, 0.025f}, {2.1f, 0.025f}};
        Place(f, 3);
        check(near(f[0].at, 1) && near(f[1].at, 0.75f) && near(f[2].at, 0), "spaced as on the track, from end to end");
    }
    {
        Face f[3] = {{2.5f, 0.025f}, {2.3f, 0.025f}, {0.5f, 0.025f}};
        Place(f, 3);
        check(near(f[1].at, 1 - 0.2f / kMost) && near(f[2].at, 0), "one far behind doesn't push the rest together");
    }
    {
        Face f[1] = {{1.0f, 0.025f}};
        Place(f, 1);
        check(near(f[0].at, 1), "one racer");
    }
    std::mt19937 random(1);
    std::uniform_real_distribution<float> gap(0.0f, 0.3f);
    for (int run = 0; run < 20000; ++run) {
        Face f[kMostFaces];
        const uint32_t n = 1 + random() % kMostFaces;
        const float spread = run % 3 == 0 ? 0.0f : run % 3 == 1 ? 0.05f : 1.0f;
        float done = 4.0f;
        for (uint32_t i = 0; i < n; ++i) done -= spread * gap(random), f[i] = {done, random() % 2 == 0 ? 0.025f : 0.0185f};
        Place(f, n);
        bool ok = true;
        for (uint32_t i = 0; i < n; ++i) ok = ok && f[i].at >= -1e-4f && f[i].at <= 1.0001f;
        for (uint32_t i = 1; i < n; ++i) ok = ok && f[i - 1].at - f[i].at >= 0.7199f * (f[i].half + f[i - 1].half);
        if (!ok) return check(false, "in order, apart and on the strip"), 1;
    }
    std::printf("order strip: %d failures\n", failures);
    return failures != 0;
}
