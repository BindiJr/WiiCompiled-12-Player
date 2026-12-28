// Our own front end (docs/8-player/102-own-front-end-study.md section 8.3): the game's course movies on our page.
// The disc has one THP per cup (thp/course/<cup>.thp: 400x576, 480 frames at 59.94 fps, video only): four 400x144
// bands, one per course, as the game's course buttons show them. A page asks for
//   <img src="movie://kinoko" rect="0 144 400 144"/>
// (a cup's movie, cropped to a course's band) and says which cups play (Want); a worker thread decodes those at
// 30 fps, and Pump (on the RmlUi thread, each frame) hands the newest frames to their textures. Cups nobody wants
// keep their last frame. Nothing here runs unless a front-end page asks.
//
// The frames are baseline JPEG (Y 2x2, Cb and Cr 1x1; their own tables) whose scan data isn't byte-stuffed: a 0xFF
// in it is data, and the scan ends at the frame's last FF D9. The decoder below is a plain baseline one for that.
#include "front_end_movie.h"

#include "runtime_log.h"

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

extern "C" const char* DVDResolveHostPathForTest(const char* dvdPath); // hle/storage/dvd.cpp

namespace front_end_movie {
namespace {

using Bytes = std::vector<uint8_t>;

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint16_t Be16(const uint8_t* p) { return static_cast<uint16_t>(p[0] << 8 | p[1]); }

// ---- A baseline JPEG decoder (THP's: no byte stuffing in the scan) --------------------------------------------
constexpr uint8_t kZigzag[64] = {0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
                                 41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
                                 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

struct Huffman {
    // Canonical codes: for each length, the largest code (-1 none) and where its values start.
    std::array<int32_t, 18> maxCode{};
    std::array<int32_t, 17> valPtr{};
    std::array<int32_t, 17> minCode{};
    std::array<uint8_t, 256> values{};
    // A fast table for codes of up to 9 bits: (length << 8) | value, 0 when longer.
    std::array<uint16_t, 512> fast{};
    bool ok = false;
};

bool BuildHuffman(Huffman& h, const uint8_t* counts, const uint8_t* values, size_t nValues) {
    h = Huffman{};
    if (nValues > 256) return false;
    std::memcpy(h.values.data(), values, nValues);
    int32_t code = 0, k = 0;
    for (int len = 1; len <= 16; ++len) {
        h.valPtr[len] = k;
        h.minCode[len] = code;
        code += counts[len - 1];
        k += counts[len - 1];
        h.maxCode[len] = counts[len - 1] != 0 ? code - 1 : -1;
        if (len <= 9) {
            for (int32_t c = h.minCode[len]; c < code; ++c) {
                const int shift = 9 - len;
                for (int32_t f = c << shift; f < ((c + 1) << shift); ++f) {
                    h.fast[f] = static_cast<uint16_t>(len << 8 | values[h.valPtr[len] + (c - h.minCode[len])]);
                }
            }
        }
        code <<= 1;
    }
    h.maxCode[17] = 0x7FFFFFFF;
    h.ok = true;
    return true;
}

struct Bits {
    const uint8_t* p;
    const uint8_t* end;
    uint64_t acc = 0;
    int count = 0;
    void Fill() {
        while (count <= 56) {
            const uint64_t byte = p < end ? *p++ : 0;
            acc |= byte << (56 - count);
            count += 8;
        }
    }
    uint32_t Peek(int n) {
        if (count < n) Fill();
        return static_cast<uint32_t>(acc >> (64 - n));
    }
    void Skip(int n) {
        acc <<= n;
        count -= n;
    }
    uint32_t Get(int n) {
        if (n == 0) return 0;
        const uint32_t v = Peek(n);
        Skip(n);
        return v;
    }
};

int Decode(Bits& bits, const Huffman& h) {
    const uint16_t f = h.fast[bits.Peek(9)];
    if (f != 0) {
        bits.Skip(f >> 8);
        return f & 0xFF;
    }
    int32_t code = static_cast<int32_t>(bits.Peek(16));
    for (int len = 10; len <= 16; ++len) {
        const int32_t c = code >> (16 - len);
        if (c <= h.maxCode[len]) {
            bits.Skip(len);
            return h.values[h.valPtr[len] + (c - h.minCode[len])];
        }
    }
    bits.Skip(16);
    return 0;
}

int Extend(uint32_t v, int n) { return n == 0 ? 0 : (v < (1u << (n - 1)) ? static_cast<int>(v) - (1 << n) + 1 : static_cast<int>(v)); }

// An 8x8 inverse DCT (separable, floating point), with level shift and clamping, into 8 bytes a row.
struct Idct {
    float c[8][8];
    Idct() {
        for (int x = 0; x < 8; ++x) {
            for (int u = 0; u < 8; ++u) {
                const float cu = u == 0 ? std::sqrt(0.125f) : 0.5f;
                c[x][u] = cu * std::cos((2.0f * x + 1.0f) * u * 3.14159265f / 16.0f);
            }
        }
    }
    void Run(const int32_t* in, uint8_t* out, int stride) const {
        float tmp[64];
        for (int v = 0; v < 8; ++v) { // columns of rows: tmp[y][v] over u
            const int32_t* row = in + v * 8;
            bool zero = true;
            for (int u = 1; u < 8; ++u) zero &= row[u] == 0;
            for (int x = 0; x < 8; ++x) {
                float s = c[x][0] * static_cast<float>(row[0]);
                if (!zero) {
                    for (int u = 1; u < 8; ++u) s += c[x][u] * static_cast<float>(row[u]);
                }
                tmp[v * 8 + x] = s;
            }
        }
        for (int x = 0; x < 8; ++x) {
            for (int y = 0; y < 8; ++y) {
                float s = 0;
                for (int v = 0; v < 8; ++v) s += c[y][v] * tmp[v * 8 + x];
                const int p = static_cast<int>(std::lround(s + 128.0f));
                out[y * stride + x] = static_cast<uint8_t>(std::clamp(p, 0, 255));
            }
        }
    }
};
const Idct& TheIdct() {
    static const Idct idct;
    return idct;
}

// One frame's JPEG into RGBA (w x h). False if it isn't the expected baseline 3-component Y 2x2 picture.
bool DecodeJpeg(const uint8_t* data, size_t size, uint32_t w, uint32_t h, std::vector<uint8_t>& rgba,
                std::vector<uint8_t>& planes) {
    std::array<std::array<uint16_t, 64>, 4> quant{};
    std::array<Huffman, 4> dc, ac; // tables 0-1 (DC classes 0-3, AC 0-3)
    struct Comp {
        int id = 0, hs = 1, vs = 1, tq = 0, td = 0, ta = 0;
    };
    std::array<Comp, 3> comps{};
    int nComps = 0;
    uint32_t fw = 0, fh = 0;
    size_t i = 2;
    if (size < 4 || data[0] != 0xFF || data[1] != 0xD8) return false;
    const uint8_t* scan = nullptr;
    while (i + 4 <= size) {
        if (data[i] != 0xFF) return false;
        const uint8_t m = data[i + 1];
        const size_t len = Be16(data + i + 2);
        const uint8_t* seg = data + i + 4;
        const size_t segLen = len >= 2 ? len - 2 : 0;
        if (i + 2 + len > size) return false;
        if (m == 0xDB) {
            for (size_t k = 0; k + 65 <= segLen;) {
                const int t = seg[k] & 3;
                if ((seg[k] >> 4) != 0) return false; // 16-bit tables: not in THP
                for (int z = 0; z < 64; ++z) quant[t][kZigzag[z]] = seg[k + 1 + z];
                k += 65;
            }
        } else if (m == 0xC0) {
            if (segLen < 6 || seg[0] != 8) return false;
            fh = Be16(seg + 1);
            fw = Be16(seg + 3);
            nComps = seg[5];
            if (nComps != 3 || segLen < 6u + 9u) return false;
            for (int k = 0; k < 3; ++k) {
                comps[k].id = seg[6 + k * 3];
                comps[k].hs = seg[7 + k * 3] >> 4;
                comps[k].vs = seg[7 + k * 3] & 15;
                comps[k].tq = seg[8 + k * 3] & 3;
            }
        } else if (m == 0xC4) {
            for (size_t k = 0; k + 17 <= segLen;) {
                const int cls = seg[k] >> 4, t = seg[k] & 3;
                size_t n = 0;
                for (int l = 0; l < 16; ++l) n += seg[k + 1 + l];
                if (k + 17 + n > segLen) return false;
                BuildHuffman(cls == 0 ? dc[t] : ac[t], seg + k + 1, seg + k + 17, n);
                k += 17 + n;
            }
        } else if (m == 0xDA) {
            const int ns = seg[0];
            if (ns != 3) return false;
            for (int k = 0; k < 3; ++k) {
                const int cid = seg[1 + k * 2];
                for (Comp& c : comps) {
                    if (c.id == cid) {
                        c.td = seg[2 + k * 2] >> 4;
                        c.ta = seg[2 + k * 2] & 15;
                    }
                }
            }
            scan = seg + segLen;
            break;
        } else if (m == 0xC1 || m == 0xC2 || m == 0xDD) {
            return false; // progressive, extended or restarts: not in THP
        }
        i += 2 + len;
    }
    if (scan == nullptr || fw != w || fh != h || comps[0].hs != 2 || comps[0].vs != 2 || comps[1].hs != 1 ||
        comps[1].vs != 1 || comps[2].hs != 1 || comps[2].vs != 1) {
        return false;
    }
    // The scan runs to the frame's last FF D9 (no stuffing: a 0xFF inside is data).
    const uint8_t* end = data + size;
    while (end - 2 > scan && !(end[-2] == 0xFF && end[-1] == 0xD9)) --end;
    end = end - 2 > scan ? end - 2 : data + size;
    for (const Comp& c : comps) {
        if (!dc[c.td].ok || !ac[c.ta].ok) return false;
    }
    const uint32_t mx = (w + 15) / 16, my = (h + 15) / 16;
    const uint32_t yw = mx * 16, yh = my * 16, cw = mx * 8, ch = my * 8;
    planes.resize(static_cast<size_t>(yw) * yh + 2 * static_cast<size_t>(cw) * ch);
    uint8_t* yp = planes.data();
    uint8_t* cbp = yp + static_cast<size_t>(yw) * yh;
    uint8_t* crp = cbp + static_cast<size_t>(cw) * ch;
    Bits bits{scan, end};
    int pred[3] = {0, 0, 0};
    int32_t block[64];
    const Idct& idct = TheIdct();
    for (uint32_t by = 0; by < my; ++by) {
        for (uint32_t bx = 0; bx < mx; ++bx) {
            for (int c = 0; c < 3; ++c) {
                const Comp& comp = comps[c];
                const int nb = comp.hs * comp.vs;
                for (int b = 0; b < nb; ++b) {
                    std::memset(block, 0, sizeof(block));
                    const int t = Decode(bits, dc[comp.td]);
                    pred[c] += Extend(bits.Get(t), t);
                    block[0] = pred[c] * quant[comp.tq][0];
                    for (int k = 1; k < 64;) {
                        const int rs = Decode(bits, ac[comp.ta]);
                        const int r = rs >> 4, s = rs & 15;
                        if (s == 0) {
                            if (r != 15) break;
                            k += 16;
                            continue;
                        }
                        k += r;
                        if (k > 63) break;
                        block[kZigzag[k]] = Extend(bits.Get(s), s) * quant[comp.tq][kZigzag[k]];
                        ++k;
                    }
                    if (c == 0) {
                        const uint32_t x = bx * 16 + (b & 1) * 8, y = by * 16 + (b >> 1) * 8;
                        idct.Run(block, yp + static_cast<size_t>(y) * yw + x, static_cast<int>(yw));
                    } else {
                        uint8_t* plane = c == 1 ? cbp : crp;
                        idct.Run(block, plane + static_cast<size_t>(by) * 8 * cw + bx * 8, static_cast<int>(cw));
                    }
                }
            }
        }
    }
    rgba.resize(static_cast<size_t>(w) * h * 4);
    for (uint32_t y = 0; y < h; ++y) {
        const uint8_t* yr = yp + static_cast<size_t>(y) * yw;
        const uint8_t* cbr = cbp + static_cast<size_t>(y / 2) * cw;
        const uint8_t* crr = crp + static_cast<size_t>(y / 2) * cw;
        uint8_t* out = rgba.data() + static_cast<size_t>(y) * w * 4;
        for (uint32_t x = 0; x < w; ++x) {
            const float Y = yr[x], Cb = cbr[x / 2] - 128.0f, Cr = crr[x / 2] - 128.0f;
            out[x * 4 + 0] = static_cast<uint8_t>(std::clamp(Y + 1.402f * Cr, 0.0f, 255.0f));
            out[x * 4 + 1] = static_cast<uint8_t>(std::clamp(Y - 0.344136f * Cb - 0.714136f * Cr, 0.0f, 255.0f));
            out[x * 4 + 2] = static_cast<uint8_t>(std::clamp(Y + 1.772f * Cb, 0.0f, 255.0f));
            out[x * 4 + 3] = 255;
        }
    }
    return true;
}

// ---- The movies ------------------------------------------------------------------------------------------------
constexpr const char* kCups[kMovieCount] = {"kinoko", "flower", "star",    "special",    "koura",
                                           "banana", "konoha", "thunder", "battle_wii", "battle_retro"};
constexpr double kStep = 2.0 / 59.94; // every other frame: 30 fps

struct Movie {
    std::ifstream file;
    bool opened = false, failed = false;
    uint32_t width = 0, height = 0, frames = 0, components = 0;
    uint32_t first = 0, firstSize = 0;
    uint32_t at = 0, atSize = 0, index = 0; // the next frame's offset, size and number
    Bytes frame;
    std::vector<uint8_t> planes;
    // The newest decoded picture (front) for Pump, and whether it is new.
    std::vector<uint8_t> front;
    bool fresh = false;
    double due = 0;
};

struct State {
    std::mutex mutex; // want, front, fresh, due
    std::mutex io;    // the files and the decoding (Open, Next)
    std::condition_variable wake;
    std::array<Movie, kMovieCount> movies;
    uint32_t want = 0;
    uint32_t ahead = kCupCount; // the next cup whose first picture is decoded ahead (Ahead), the count: none
    bool stop = false;
    std::thread worker;
    bool started = false;
};
State& S() {
    static State s;
    return s;
}

bool Open(Movie& m, uint32_t cup) {
    if (m.opened || m.failed) return m.opened;
    const std::string dvd = std::string(cup < kCupCount ? "/thp/course/" : "/thp/battle/") + kCups[cup] + ".thp";
    const char* host = DVDResolveHostPathForTest(dvd.c_str());
    if (host == nullptr || *host == 0) {
        m.failed = true;
        RT_LOGF("front-end", "movie: %s: not on the disc%c", dvd.c_str(), 10);
        return false;
    }
    m.file.open(host, std::ios::binary);
    uint8_t hdr[0x30];
    if (!m.file || !m.file.read(reinterpret_cast<char*>(hdr), sizeof(hdr)) || std::memcmp(hdr, "THP\0", 4) != 0) {
        m.failed = true;
        RT_LOGF("front-end", "movie: %s: not a THP%c", dvd.c_str(), 10);
        return false;
    }
    m.frames = Be32(hdr + 0x14);
    m.firstSize = Be32(hdr + 0x18);
    const uint32_t compInfo = Be32(hdr + 0x20);
    m.first = Be32(hdr + 0x28);
    uint8_t info[0x40];
    m.file.seekg(compInfo);
    if (!m.file.read(reinterpret_cast<char*>(info), sizeof(info))) {
        m.failed = true;
        return false;
    }
    m.components = Be32(info);
    // The component types (16 bytes), then each one's info: the video's is width, height (and a field).
    if (m.components == 0 || m.components > 16 || info[4] != 0) {
        m.failed = true;
        RT_LOGF("front-end", "movie: %s: no video first%c", dvd.c_str(), 10);
        return false;
    }
    m.width = Be32(info + 20);
    m.height = Be32(info + 24);
    m.at = m.first;
    m.atSize = m.firstSize;
    m.index = 0;
    m.opened = m.width > 0 && m.height > 0 && m.width <= 1024 && m.height <= 1024;
    m.failed = !m.opened;
    RT_LOGF("front-end", "movie: %s: %ux%u, %u frames%c", dvd.c_str(), m.width, m.height, m.frames, 10);
    return m.opened;
}

// Read the next frame (looping at the end); decode it if asked.
bool Next(Movie& m, bool decode, std::vector<uint8_t>& rgba) {
    if (m.index >= m.frames) {
        m.at = m.first;
        m.atSize = m.firstSize;
        m.index = 0;
    }
    m.frame.resize(m.atSize);
    m.file.clear();
    m.file.seekg(m.at);
    if (m.atSize < 8 + 4 * m.components || !m.file.read(reinterpret_cast<char*>(m.frame.data()), m.atSize)) {
        m.failed = true;
        return false;
    }
    const uint32_t nextSize = Be32(m.frame.data());
    const uint32_t videoSize = Be32(m.frame.data() + 8);
    m.at += m.atSize;
    m.atSize = nextSize;
    ++m.index;
    const size_t video = 8 + 4 * static_cast<size_t>(m.components);
    if (!decode) return true;
    if (video + videoSize > m.frame.size()) return false;
    return DecodeJpeg(m.frame.data() + video, videoSize, m.width, m.height, rgba, m.planes);
}

void Work() {
    State& s = S();
    std::vector<uint8_t> rgba;
    using Clock = std::chrono::steady_clock;
    const auto t0 = Clock::now();
    std::unique_lock lock(s.mutex);
    while (!s.stop) {
        const double now = std::chrono::duration<double>(Clock::now() - t0).count();
        double soonest = now + 0.1;
        for (uint32_t cup = 0; cup < kMovieCount; ++cup) {
            Movie& m = s.movies[cup];
            if ((s.want >> cup & 1u) == 0 || m.failed) continue;
            if (m.due > now) {
                soonest = std::min(soonest, m.due);
                continue;
            }
            lock.unlock();
            bool ok = false;
            {
                const std::lock_guard io(s.io);
                if (Open(m, cup)) {
                    (void)Next(m, false, rgba); // (skip one: 30 of the movie's 60 frames)
                    ok = Next(m, true, rgba);
                }
            }
            lock.lock();
            if (ok) {
                m.front.swap(rgba);
                m.fresh = true;
            }
            m.due = std::max(m.due + kStep, now);
            soonest = std::min(soonest, m.due);
        }
        // (Ahead: one first picture, then round again: the playing ones go first.)
        if (s.ahead < kCupCount) {
            const uint32_t cup = s.ahead++;
            Movie& m = s.movies[cup];
            if (!m.failed && m.front.empty()) {
                lock.unlock();
                bool ok = false;
                {
                    const std::lock_guard io(s.io);
                    ok = Open(m, cup) && Next(m, true, rgba);
                }
                lock.lock();
                if (ok) m.front.swap(rgba);
            }
            continue;
        }
        s.wake.wait_for(lock, std::chrono::duration<double>(std::max(0.0, soonest - now)));
    }
}

void Start() {
    State& s = S();
    if (!s.started) {
        s.started = true;
        s.worker = std::thread(Work);
        s.worker.detach();
    }
}

} // namespace

void Want(uint32_t cups) {
    State& s = S();
    const std::lock_guard lock(s.mutex);
    if (s.want != cups) {
        s.want = cups;
        s.wake.notify_one();
    }
}

void Ahead() {
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    State& s = S();
    const std::lock_guard lock(s.mutex);
    s.ahead = 0;
    s.wake.notify_one();
}

int CupOf(std::string_view source) {
    const size_t at = source.find("movie://");
    if (at == std::string_view::npos) return -1;
    const std::string_view name = source.substr(at + 8);
    for (uint32_t cup = 0; cup < kMovieCount; ++cup) {
        if (name.rfind(kCups[cup], 0) == 0) return static_cast<int>(cup);
    }
    return -1;
}

void Pump() {
#ifdef AURORA_ENABLE_RMLUI
    State& s = S();
    const std::lock_guard lock(s.mutex);
    for (uint32_t cup = 0; cup < kMovieCount; ++cup) {
        Movie& m = s.movies[cup];
        if (!m.fresh) continue;
        m.fresh = false;
        const std::string source = std::string("movie://") + kCups[cup];
        // (Logged once a movie: its first frame taken by a texture, or by none: no picture shows it.)
        static std::array<int, kMovieCount> s_logged{};
        const bool took = aurora::rmlui::update_runtime_texture(
            source, aurora::rmlui::RuntimeTexture{.width = m.width,
                                                  .height = m.height,
                                                  .rgba8 = std::span<const std::byte>(
                                                      reinterpret_cast<const std::byte*>(m.front.data()), m.front.size()),
                                                  .premultipliedAlpha = true});
        if (s_logged[cup] != (took ? 1 : 2)) {
            s_logged[cup] = took ? 1 : 2;
            RT_LOGF("front-end", "movie: %s: %s%c", kCups[cup], took ? "playing (a frame taken)" : "a frame taken by no texture", 10);
        }
    }
#endif
}

void Register() {
#ifdef AURORA_ENABLE_RMLUI
    static bool done = false;
    if (done) return;
    done = true;
    Start();
    aurora::rmlui::register_texture_provider("movie", [](std::string_view source) -> std::optional<aurora::rmlui::RuntimeTexture> {
        const int cup = CupOf(source);
        if (cup < 0) return std::nullopt;
        State& s = S();
        // The first picture: the movie's first frame, decoded here once (3 ms); then the worker's.
        static std::array<std::vector<uint8_t>, kMovieCount> s_first;
        Movie& m = s.movies[cup];
        {
            const std::lock_guard lock(s.mutex);
            if (!m.front.empty()) {
                s_first[cup] = m.front;
            }
        }
        if (s_first[cup].empty()) {
            const std::lock_guard io(s.io);
            if (!Open(m, static_cast<uint32_t>(cup))) return std::nullopt;
            std::vector<uint8_t> rgba;
            (void)Next(m, true, rgba);
            if (rgba.empty()) return std::nullopt;
            s_first[cup] = rgba;
        }
        return aurora::rmlui::RuntimeTexture{
            .width = m.width,
            .height = m.height,
            .rgba8 = std::span<const std::byte>(reinterpret_cast<const std::byte*>(s_first[cup].data()), s_first[cup].size()),
            .premultipliedAlpha = true,
            .generateMipmaps = false,
        };
    });
#endif
}

// A test of the decoder alone (MKW_TEST_FRONT_END_MOVIE): decode a cup's frames, log the time a frame.
void SelfTest(const char* dump) {
    State& s = S();
    const std::lock_guard io(s.io);
    Movie& m = s.movies[1];
    if (!Open(m, 1)) return;
    std::vector<uint8_t> rgba;
    const auto t0 = std::chrono::steady_clock::now();
    int ok = 0;
    for (int k = 0; k < 60; ++k) ok += Next(m, true, rgba) ? 1 : 0;
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 60.0;
    uint64_t sum = 0;
    for (size_t k = 0; k < rgba.size(); k += 997) sum += rgba[k];
    RT_LOGF("front-end", "movie: test: %d of 60 frames decoded, %.2f ms a frame, checksum %llu%c", ok, ms,
            static_cast<unsigned long long>(sum), 10);
    if (dump != nullptr && std::strlen(dump) > 1) {
        std::ofstream out(dump, std::ios::binary);
        out.write(reinterpret_cast<const char*>(rgba.data()), static_cast<std::streamsize>(rgba.size()));
    }
}

} // namespace front_end_movie
