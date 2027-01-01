// The game's online globe (its GlobeScene: contents/globe.arc's earth.brres, 28 patches with a 1024 x 1024 picture each, and the
// stars of Scene/Model/Earth.szs's galaxy.brres) as RmlUi textures. Our page's section has neither that scene nor its memory, so:
// a thread of ours flattens the model into one map of the world, once, and then only turns the map on a ball, 30 times a second.
// Read from the player's disc; nothing of it is kept in this project.
#include "front_end_globe.h"
#include "runtime_log.h"

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

extern "C" const char* DVDResolveHostPathForTest(const char* dvdPath); // hle/storage/dvd.cpp
namespace front_end_art { // front_end_art.cpp
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path);
bool ReadPicture(const std::string& archive, std::string_view path, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba);
}

namespace front_end_globe {
namespace {
using Bytes = std::vector<uint8_t>;
constexpr float kPi = 3.14159265f;
constexpr int kMapW = 2048, kMapH = 1024;

uint32_t Be32(const Bytes& b, size_t at) { return at + 4 <= b.size() ? uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3] : 0; }
uint32_t Be16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? uint32_t(b[at]) << 8 | b[at + 1] : 0; }
float BeF(const Bytes& b, size_t at) {
    const uint32_t v = Be32(b, at);
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// The archive's one file (U8), unpacked (LZ, type 0x10).
Bytes ReadEarth() {
    const char* host = DVDResolveHostPathForTest("/contents/globe.arc");
    if (host == nullptr) return {};
    std::ifstream in(host, std::ios::binary);
    const Bytes arc{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    const size_t root = Be32(arc, 4);
    size_t at = 0, size = 0;
    for (size_t k = 1, n = std::min<size_t>(Be32(arc, root + 8), 64); k < n; ++k) {
        const size_t node = root + k * 12;
        if (Be32(arc, node) >> 24 == 0 && Be32(arc, node + 8) > size) at = Be32(arc, node + 4), size = Be32(arc, node + 8);
    }
    if (size < 8 || at + size > arc.size() || arc[at] != 0x10) return {};
    const size_t end = at + size, full = arc[at + 1] | size_t(arc[at + 2]) << 8 | size_t(arc[at + 3]) << 16;
    size_t p = at + 4, want = full;
    if (want == 0) want = arc[p] | size_t(arc[p + 1]) << 8 | size_t(arc[p + 2]) << 16 | size_t(arc[p + 3]) << 24, p += 4;
    if (want > (64u << 20)) return {};
    Bytes out;
    out.reserve(want);
    while (out.size() < want && p < end) {
        const uint8_t code = arc[p++];
        for (int bit = 0; bit < 8 && out.size() < want; ++bit) {
            if ((code & 0x80 >> bit) == 0) {
                if (p >= end) return {};
                out.push_back(arc[p++]);
                continue;
            }
            if (p + 1 >= end) return {};
            const size_t n = (arc[p] >> 4) + 3u, back = ((arc[p] & 15u) << 8 | arc[p + 1]) + 1u;
            p += 2;
            if (back > out.size()) return {};
            for (size_t k = 0; k < n && out.size() < want; ++k) out.push_back(out[out.size() - back]);
        }
    }
    return out;
}

// A brres group's entries: name and place.
struct Entry {
    std::string name;
    size_t at;
};
std::string Name(const Bytes& b, size_t at) {
    std::string s;
    while (at < b.size() && b[at] != 0 && s.size() < 64) s += static_cast<char>(b[at++]);
    return s;
}
std::vector<Entry> Group(const Bytes& b, size_t at) {
    std::vector<Entry> out;
    for (size_t k = 1, n = std::min<size_t>(Be32(b, at + 4), 256); k <= n; ++k) {
        const size_t e = at + 8 + 16 * k;
        out.push_back({Name(b, at + Be32(b, e + 8)), at + Be32(b, e + 12)});
    }
    return out;
}
size_t Find(const Bytes& b, std::string_view folder, std::string_view name) {
    for (const Entry& f : Group(b, Be16(b, 12) + 8)) {
        if (f.name != folder) continue;
        for (const Entry& e : Group(b, f.at)) {
            if (e.name == name) return e.at;
        }
    }
    return 0;
}

struct Picture {
    int w = 0, h = 0;
    std::vector<std::array<uint8_t, 3>> texels;
};
Picture ReadTexture(const Bytes& b, size_t at) { // (CMPR, and I8 for the stars)
    Picture p;
    if (at == 0) return p;
    const int w = static_cast<int>(Be16(b, at + 0x1C)), h = static_cast<int>(Be16(b, at + 0x1E));
    const uint32_t format = Be32(b, at + 0x20);
    size_t q = at + Be32(b, at + 0x10);
    if (w <= 0 || h <= 0 || w > 1024 || h > 1024 || (format != 14 && format != 1) || q + size_t(w) * h / (format == 14 ? 2 : 1) > b.size()) return p;
    p.w = w, p.h = h;
    p.texels.resize(size_t(w) * h);
    if (format == 1) {
        for (int y = 0; y < h; y += 4) {
            for (int x = 0; x < w; x += 8) {
                for (int k = 0; k < 32; ++k, ++q) p.texels[size_t(y + k / 8) * w + x + k % 8] = {b[q], b[q], b[q]};
            }
        }
        return p;
    }
    for (int y = 0; y < h; y += 8) {
        for (int x = 0; x < w; x += 8) {
            for (int s = 0; s < 4; ++s, q += 8) {
                const uint32_t c[2] = {Be16(b, q), Be16(b, q + 2)}, bits = Be32(b, q + 4);
                int pal[4][3];
                for (int k = 0; k < 2; ++k) pal[k][0] = (c[k] >> 11) * 255 / 31, pal[k][1] = (c[k] >> 5 & 63) * 255 / 63, pal[k][2] = (c[k] & 31) * 255 / 31;
                for (int i = 0; i < 3; ++i) {
                    pal[2][i] = c[0] > c[1] ? (2 * pal[0][i] + pal[1][i]) / 3 : (pal[0][i] + pal[1][i]) / 2;
                    pal[3][i] = c[0] > c[1] ? (pal[0][i] + 2 * pal[1][i]) / 3 : pal[2][i];
                }
                for (int k = 0; k < 16; ++k) {
                    const int* t = pal[bits >> (30 - 2 * k) & 3];
                    p.texels[size_t(y + s / 2 * 4 + k / 4) * w + x + s % 2 * 4 + k % 4] = {static_cast<uint8_t>(t[0]), static_cast<uint8_t>(t[1]), static_cast<uint8_t>(t[2])};
                }
            }
        }
    }
    return p;
}

// The model as a map: longitude across, latitude down.
using Map = std::vector<std::array<uint8_t, 3>>;
struct Corner {
    float x, y, u, v; // on the map; in the patch's picture
};
void Fill(Map& map, const Picture& from, std::array<Corner, 3> c) {
    const float d = (c[1].x - c[0].x) * (c[2].y - c[0].y) - (c[2].x - c[0].x) * (c[1].y - c[0].y);
    if (std::fabs(d) < 1e-6f) return;
    const auto [x0, x1] = std::minmax({c[0].x, c[1].x, c[2].x});
    const auto [y0, y1] = std::minmax({c[0].y, c[1].y, c[2].y});
    for (int y = std::max(0, static_cast<int>(y0)); y <= std::min(kMapH - 1, static_cast<int>(y1)); ++y) {
        for (int x = static_cast<int>(std::floor(x0)); x <= static_cast<int>(x1); ++x) {
            const float px = x + 0.5f, py = y + 0.5f;
            const float b = ((px - c[0].x) * (c[2].y - c[0].y) - (c[2].x - c[0].x) * (py - c[0].y)) / d;
            const float a = ((c[1].x - c[0].x) * (py - c[0].y) - (px - c[0].x) * (c[1].y - c[0].y)) / d;
            if (b < -0.02f || a < -0.02f || a + b > 1.02f) continue;
            const float u = c[0].u + b * (c[1].u - c[0].u) + a * (c[2].u - c[0].u), v = c[0].v + b * (c[1].v - c[0].v) + a * (c[2].v - c[0].v);
            map[size_t(y) * kMapW + static_cast<size_t>((x % kMapW + kMapW) % kMapW)] =
                from.texels[static_cast<size_t>(std::clamp(static_cast<int>(v * from.h), 0, from.h - 1)) * from.w + std::clamp(static_cast<int>(u * from.w), 0, from.w - 1)];
        }
    }
}
bool Flatten(const Bytes& b, Map& map) {
    const size_t model = Find(b, "3DModels(NW4R)", "earth");
    if (model == 0 || Be32(b, model + 8) != 8) return false;
    const auto part = [&](int k) { return Group(b, model + Be32(b, model + 0x10 + 4 * k)); };
    const auto defs = part(0), points = part(2), coords = part(5), materials = part(6), shapes = part(8);
    const auto draws = std::find_if(defs.begin(), defs.end(), [](const Entry& e) { return e.name == "DrawOpa"; });
    if (draws == defs.end()) return false;
    map.assign(size_t(kMapW) * kMapH, {});
    for (size_t p = draws->at; p + 8 <= b.size() && b[p] == 4; p += 8) {
        const size_t m = Be16(b, p + 1), s = Be16(b, p + 3);
        if (m >= materials.size() || s >= shapes.size()) return false;
        const size_t shape = shapes[s].at, pi = Be16(b, shape + 0x48), ui = Be16(b, shape + 0x50), layer = materials[m].at + Be32(b, materials[m].at + 0x30);
        if (pi >= points.size() || ui >= coords.size()) return false;
        const Picture picture = ReadTexture(b, Find(b, "Textures(NW4R)", Name(b, layer + Be32(b, layer))));
        if (picture.w == 0) return false;
        const size_t xyz = points[pi].at + Be32(b, points[pi].at + 8), uv = coords[ui].at + Be32(b, coords[ui].at + 8);
        const auto wide = [](uint32_t kind) -> size_t { return kind == 3 ? 2 : kind == 2 ? 1 : 0; };
        const uint32_t lo = Be32(b, shape + 0xC), hi = Be32(b, shape + 0x10);
        const size_t pw = wide(lo >> 9 & 3), nw = wide(lo >> 11 & 3), tw = wide(hi & 3);
        size_t stride = pw + nw;
        for (int k = 0; k < 8; ++k) stride += wide(hi >> 2 * k & 3);
        size_t q = shape + 0x24 + Be32(b, shape + 0x2C);
        const size_t end = std::min(b.size(), q + Be32(b, shape + 0x28));
        if (pw == 0 || tw == 0) return false;
        const auto index = [&](size_t at, size_t w) { return w == 2 ? size_t(Be16(b, at)) : size_t(b[at]); };
        while (q + 3 <= end) {
            const uint8_t op = b[q] & 0xF8;
            if (b[q] == 0) { ++q; continue; }
            const size_t n = Be16(b, q + 1);
            q += 3;
            if ((op != 0x98 && op != 0x90) || q + n * stride > end) return false; // (strips and single triangles are all it has)
            for (size_t t = 0; t + 2 < n; t += op == 0x98 ? 1 : 3) {
                std::array<Corner, 3> c{};
                std::array<bool, 3> pole{};
                std::array<float, 3> lon{};
                for (size_t k = 0; k < 3; ++k) {
                    const size_t v = q + (t + k) * stride, at = xyz + 12 * index(v, pw), ut = uv + 8 * index(v + pw + nw, tw);
                    const float x = BeF(b, at), y = BeF(b, at + 4), z = BeF(b, at + 8), r = std::sqrt(x * x + y * y + z * z);
                    const float lat = r > 0 ? std::asin(std::clamp(y / r, -1.0f, 1.0f)) : 0;
                    pole[k] = std::fabs(lat) > 1.5695f;
                    lon[k] = std::atan2(x, z);
                    c[k] = {0, (0.5f - lat / kPi) * kMapH, BeF(b, ut), BeF(b, ut + 4)};
                }
                const size_t first = !pole[0] ? 0 : !pole[1] ? 1 : 2;
                for (size_t k = 0; k < 3; ++k) { // (all three the short way round from one of them)
                    const float l = pole[k] ? lon[first] : lon[first] + std::remainder(lon[k] - lon[first], 2 * kPi);
                    c[k].x = (l / kPi + 1) * kMapW / 2;
                }
                Fill(map, picture, c);
            }
            q += n * stride;
        }
    }
    // (Right at the poles the map has gaps, a triangle each: the nearest row that is full.)
    const auto full = [&](int y) { return std::none_of(map.begin() + y * kMapW, map.begin() + (y + 1) * kMapW, [](const auto& t) { return t[0] + t[1] + t[2] == 0; }); };
    for (const int step : {1, -1}) {
        int y = step > 0 ? 0 : kMapH - 1;
        const int from = y;
        while (y > 0 - 1 && y < kMapH && std::abs(y - from) < 60 && !full(y)) y += step;
        for (int k = from; k != y; k += step) std::copy_n(map.begin() + y * kMapW, kMapW, map.begin() + k * kMapW);
    }
    return true;
}

// ---- The ball --------------------------------------------------------------------------------------------------------------
struct Dot {         // one of its pixels
    float lon;       // in map columns
    int32_t row;     // and its row
    uint16_t down;   // the next row's share, of 256
    uint16_t light, shine, rim; // of 256
    uint8_t alpha;
};
std::vector<Dot> Ball() {
    std::vector<Dot> dots(size_t(kEarth) * kEarth);
    constexpr float kTilt = 0.30f; // (seen from a little above the equator, as the game's)
    const float r = kRadius * kEarth;
    for (int y = 0; y < kEarth; ++y) {
        for (int x = 0; x < kEarth; ++x) {
            Dot& d = dots[size_t(y) * kEarth + x];
            d = {};
            const float px = (x + 0.5f - kEarth / 2) / r, py = (kEarth / 2 - y - 0.5f) / r, away = std::sqrt(px * px + py * py);
            const float over = (away - 1) * r; // (pixels outside)
            const float in = std::clamp(0.5f - over, 0.0f, 1.0f);
            const float glow = std::clamp(1 - over / (kEarth * (0.5f - kRadius) - 1), 0.0f, 1.0f);
            d.alpha = static_cast<uint8_t>(std::max(in, 0.45f * glow * glow) * 255);
            const float k = away > 0.999f ? 0.999f / away : 1, nx = px * k, ny = py * k, nz = std::sqrt(std::max(0.0f, 1 - nx * nx - ny * ny));
            const float wy = ny * std::cos(kTilt) + nz * std::sin(kTilt), wz = nz * std::cos(kTilt) - ny * std::sin(kTilt);
            d.lon = (std::atan2(nx, wz) / kPi + 1) * kMapW / 2;
            const float row = std::clamp((0.5f - std::asin(std::clamp(wy, -1.0f, 1.0f)) / kPi) * kMapH - 0.5f, 0.0f, kMapH - 1.001f);
            d.row = static_cast<int32_t>(row);
            d.down = static_cast<uint16_t>((row - static_cast<float>(d.row)) * 256);
            const float sun = nx * -0.50f + ny * 0.45f + nz * 0.74f;
            const float edge = 1 - nz;
            d.light = static_cast<uint16_t>(256 * std::clamp(0.16f + 0.62f * std::max(sun, 0.0f), 0.0f, 1.0f));
            d.shine = static_cast<uint16_t>(256 * 0.22f * std::pow(std::max(sun, 0.0f), 14.0f));
            d.rim = static_cast<uint16_t>(256 * (in < 1 ? 0.8f : 0.55f * edge * edge * edge));
        }
    }
    return dots;
}
void Turn(const Map& map, const std::vector<Dot>& dots, float turned, std::vector<uint8_t>& rgba) {
    rgba.resize(dots.size() * 4);
    constexpr int kRim[3] = {40, 110, 220};
    for (size_t i = 0; i < dots.size(); ++i) {
        const Dot& d = dots[i];
        uint8_t* const out = &rgba[i * 4];
        if (d.alpha == 0) {
            out[0] = out[1] = out[2] = out[3] = 0;
            continue;
        }
        const int at = static_cast<int>((d.lon + turned) * 256), x = at >> 8, right = at & 255;
        const size_t x0 = static_cast<size_t>(x & (kMapW - 1)), x1 = static_cast<size_t>((x + 1) & (kMapW - 1)), row = size_t(d.row) * kMapW;
        const auto &a = map[row + x0], &b = map[row + x1], &c = map[row + kMapW + x0], &e = map[row + kMapW + x1];
        for (int k = 0; k < 3; ++k) {
            const int t = ((a[k] * (256 - right) + b[k] * right) * (256 - d.down) + (c[k] * (256 - right) + e[k] * right) * d.down) >> 16;
            const int lit = (t * d.light + 200 * d.shine + kRim[k] * d.rim) >> 8;
            out[k] = static_cast<uint8_t>(std::min(lit, 255) * d.alpha / 255);
        }
        out[3] = d.alpha;
    }
}

struct State {
    std::mutex mutex;
    std::condition_variable wake;
    bool started = false, wanted = false, fresh = false;
    std::vector<uint8_t> front;
};
State& S() { // (never freed: its thread may still draw as the game closes)
    static State& s = *new State;
    return s;
}
void Work() {
    using Clock = std::chrono::steady_clock;
    const auto began = Clock::now();
    Map map;
    {
        const Bytes earth = ReadEarth();
        if (earth.empty() || !Flatten(earth, map)) {
            RT_LOGF("front-end", "globe: not read: the page goes without it%c", 10);
            return;
        }
    }
    const std::vector<Dot> dots = Ball();
    RT_LOGF("front-end", "globe: ready after %d ms%c", static_cast<int>(std::chrono::duration<double, std::milli>(Clock::now() - began).count()), 10);
    State& s = S();
    std::vector<uint8_t> rgba;
    float turned = 0;
    double spent = 0;
    int drawn = 0;
    for (;;) {
        const auto start = Clock::now();
        Turn(map, dots, turned, rgba);
        spent += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        if (++drawn == 60) RT_LOGF("front-end", "globe: %.2f ms a picture%c", spent / drawn, 10);
        turned = std::fmod(turned + kMapW - 1.1f, static_cast<float>(kMapW)); // (once round in a minute, as the Earth: its west comes)
        std::unique_lock lock(s.mutex);
        s.front.swap(rgba);
        s.fresh = true;
        s.wake.wait_until(lock, start + std::chrono::milliseconds(33), [] { return false; });
        s.wake.wait(lock, [&] { return s.wanted; });
    }
}

// The space: the game's stars over its night blue, green-blue towards the bottom; clear where the two bands are, by the bands'
// own pictures (their curve pieces' last row that isn't clear or shadow).
std::vector<int> Curve(const char* file, uint32_t& w) {
    uint32_t h = 0;
    std::vector<uint8_t> rgba;
    std::vector<int> out;
    if (!front_end_art::ReadPicture("/Scene/UI/MenuMulti.szs", file, w, h, rgba)) return out;
    for (uint32_t x = 0; x < w; ++x) {
        int row = 0;
        for (uint32_t y = 0; y < h; ++y) {
            if (rgba[(size_t(y) * w + x) * 4 + 3] > 200) row = static_cast<int>(y);
        }
        out.push_back(row);
    }
    return out;
}
std::vector<uint8_t> MakeSpace(int width, int top, int bottom, int column) {
    std::vector<uint8_t> out(size_t(width) * kSpaceH * 4);
    Picture stars;
    if (const Bytes galaxy = front_end_art::ReadFile("/Scene/Model/Earth.szs", "galaxy.brres"); !galaxy.empty()) stars = ReadTexture(galaxy, Find(galaxy, "Textures(NW4R)", "galaxy3_2s"));
    uint32_t w = 0;
    const std::vector<int> above = Curve("bg/timg/tt_obi_top_curve_000.tpl", w), below = Curve("bg/timg/tt_obi_bottom_curve_000.tpl", w);
    constexpr float kRow = 1.32f; // (dp a row of those pictures)
    const auto edge = [&](const std::vector<int>& rows, int from, int x) { // rows, between two columns
        if (rows.size() < 2) return 0.0f;
        const float at = std::clamp((static_cast<float>(x - from) + 0.5f) * 1000.0f / static_cast<float>(column) - 0.5f, 0.0f, static_cast<float>(rows.size()) - 1.001f);
        const int i = static_cast<int>(at);
        const float k = at - static_cast<float>(i);
        // (Whole rows would show as steps: the mean of a few columns.)
        const auto mean = [&](int c) {
            int sum = 0;
            for (int j = -5; j <= 5; ++j) sum += rows[static_cast<size_t>(std::clamp(c + j, 0, static_cast<int>(rows.size()) - 1))];
            return static_cast<float>(sum) / 11.0f;
        };
        return mean(i) * (1 - k) + mean(i + 1) * k;
    };
    constexpr float kAt[7] = {0, 0.30f, 0.50f, 0.62f, 0.73f, 0.84f, 1};
    constexpr float kTint[7][3] = {{5, 9, 32}, {3, 8, 32}, {3, 11, 40}, {2, 28, 62}, {2, 52, 88}, {2, 78, 108}, {2, 96, 112}};
    for (int x = 0; x < width; ++x) {
        const float from = edge(above, top, x) * kRow - 17.0f - kSpaceY, to = edge(below, bottom, x) * -kRow + 1098.5f - kSpaceY;
        const float wave = 0.045f * std::sin(static_cast<float>(x) * 0.0041f + 0.8f) + 0.02f * std::sin(static_cast<float>(x) * 0.0097f);
        for (int y = 0; y < kSpaceH; ++y) {
            const float a = std::clamp(y + 1 - from, 0.0f, 1.0f) * std::clamp(to - y, 0.0f, 1.0f);
            uint8_t* const o = &out[(size_t(y) * width + x) * 4];
            if (a <= 0) continue;
            const float at = std::clamp(static_cast<float>(y) / kSpaceH + wave, 0.0f, 1.0f);
            int i = 0;
            while (i < 5 && at > kAt[i + 1]) ++i;
            const float k = (at - kAt[i]) / (kAt[i + 1] - kAt[i]);
            const float shine = stars.w == 0 ? 0 : stars.texels[size_t(y % stars.h) * stars.w + x % stars.w][0], star = shine * shine / 255 * 0.55f;
            for (int c = 0; c < 3; ++c) o[c] = static_cast<uint8_t>(std::min(255.0f, kTint[i][c] * (1 - k) + kTint[i + 1][c] * k + star) * a);
            o[3] = static_cast<uint8_t>(a * 255);
        }
    }
    return out;
}
void Start() {
    State& s = S();
    if (s.started) return;
    s.started = true;
    std::thread(Work).detach();
}
} // namespace

std::string Space(int width, int top, int bottom, int column) {
    char text[80];
    std::snprintf(text, sizeof(text), "globe://space/%d/%d/%d/%d", width, top, bottom, column);
    return text;
}
void Ahead() { Start(); }
void Want(bool shown) {
    State& s = S();
    if (shown) Start();
    const std::lock_guard lock(s.mutex);
    if (s.wanted == shown) return;
    s.wanted = shown;
    s.wake.notify_one();
}
void Pump() {
#ifdef AURORA_ENABLE_RMLUI
    State& s = S();
    const std::lock_guard lock(s.mutex);
    if (!s.fresh || s.front.empty() || !s.wanted) return;
    // (Not taken: no page has asked for it yet.)
    s.fresh = !aurora::rmlui::update_runtime_texture(
        "globe://earth", {.width = kEarth, .height = kEarth, .rgba8 = std::span(reinterpret_cast<const std::byte*>(s.front.data()), s.front.size()), .premultipliedAlpha = true});
#endif
}
void Register() {
#ifdef AURORA_ENABLE_RMLUI
    static bool done = false;
    if (std::exchange(done, true)) return;
    aurora::rmlui::register_texture_provider("globe", [](std::string_view source) -> std::optional<aurora::rmlui::RuntimeTexture> {
        static std::vector<uint8_t> s_earth, s_space;
        if (source.find("earth") != std::string_view::npos) {
            const std::lock_guard lock(S().mutex);
            s_earth = !S().front.empty() ? S().front : std::vector<uint8_t>(size_t(kEarth) * kEarth * 4);
            return aurora::rmlui::RuntimeTexture{
                .width = kEarth, .height = kEarth, .rgba8 = std::span(reinterpret_cast<const std::byte*>(s_earth.data()), s_earth.size()), .premultipliedAlpha = true};
        }
        int width = 0, top = 0, bottom = 0, column = 0;
        const size_t at = source.find("space/");
        if (at == std::string_view::npos || std::sscanf(std::string(source.substr(at)).c_str(), "space/%d/%d/%d/%d", &width, &top, &bottom, &column) != 4 || width < 16 ||
            width > 8192 || column < 100) {
            return std::nullopt;
        }
        s_space = MakeSpace(width, top, bottom, column);
        return aurora::rmlui::RuntimeTexture{.width = static_cast<uint32_t>(width), .height = kSpaceH,
                                             .rgba8 = std::span(reinterpret_cast<const std::byte*>(s_space.data()), s_space.size()), .premultipliedAlpha = true};
    });
#endif
}
} // namespace front_end_globe
