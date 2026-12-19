// Our own front end (docs/8-player/102-own-front-end-study.md): the game's own art for RmlUi. A page asks for
//   <img src="game://Scene/UI/MenuMulti.szs/button/timg/tt_mario_64x64.tpl"/>
// (the disc path of the archive, then the file inside it) and gets the texture decoded from the disc as the game
// would read it (the DVD layer's file, after MKW_MODS_DIR overlays): Yaz0, the U8 table, the TPL's first image.
// Archives and textures are kept once read. Nothing here runs unless a front-end page asks.
#include "env_switches.h"
#include "runtime_log.h"

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

extern "C" const char* DVDResolveHostPathForTest(const char* dvdPath); // hle/storage/dvd.cpp

namespace front_end_art {
namespace {

using Bytes = std::vector<uint8_t>;

uint32_t Be32(const Bytes& b, size_t at) {
    return at + 4 <= b.size() ? (uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3]) : 0;
}
uint16_t Be16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? static_cast<uint16_t>(b[at] << 8 | b[at + 1]) : 0; }

Bytes Yaz0Decode(const Bytes& src) {
    if (src.size() < 16 || std::memcmp(src.data(), "Yaz0", 4) != 0) {
        return src;
    }
    const uint32_t size = Be32(src, 4);
    Bytes out;
    out.reserve(size);
    size_t i = 16;
    while (out.size() < size && i < src.size()) {
        const uint8_t code = src[i++];
        for (int bit = 0; bit < 8 && out.size() < size; ++bit) {
            if (code & (0x80 >> bit)) {
                if (i >= src.size()) return {};
                out.push_back(src[i++]);
                continue;
            }
            if (i + 1 >= src.size()) return {};
            const uint8_t b1 = src[i], b2 = src[i + 1];
            i += 2;
            const size_t dist = ((b1 & 0xFu) << 8 | b2) + 1;
            size_t n = b1 >> 4;
            if (n == 0) {
                if (i >= src.size()) return {};
                n = src[i++] + 0x12u;
            } else {
                n += 2;
            }
            if (dist > out.size()) return {};
            for (size_t k = 0; k < n; ++k) {
                out.push_back(out[out.size() - dist]);
            }
        }
    }
    return out;
}

// A file's bytes inside a U8 archive, by its path ("button/timg/x.tpl"; a leading "." directory is skipped).
std::optional<Bytes> U8Find(const Bytes& u8, std::string_view path) {
    if (Be32(u8, 0) != 0x55AA382Du) {
        return std::nullopt;
    }
    const uint32_t root = Be32(u8, 4);
    const uint32_t count = Be32(u8, root + 8);
    const size_t names = root + size_t(count) * 12;
    if (count == 0 || names > u8.size()) {
        return std::nullopt;
    }
    auto name = [&](uint32_t k) {
        const size_t at = names + (Be32(u8, root + k * 12) & 0xFFFFFFu);
        std::string s;
        for (size_t c = at; c < u8.size() && u8[c] != 0; ++c) s.push_back(static_cast<char>(u8[c]));
        return s;
    };
    std::vector<std::string_view> parts;
    for (size_t a = 0; a <= path.size();) {
        const size_t b = path.find('/', a);
        parts.push_back(path.substr(a, b == std::string_view::npos ? std::string_view::npos : b - a));
        if (b == std::string_view::npos) break;
        a = b + 1;
    }
    uint32_t first = 1, end = count;
    if (first < end && (Be32(u8, root + 12) >> 24) == 1 && name(1) == ".") {
        end = Be32(u8, root + 12 + 8);
        first = 2;
    }
    for (size_t p = 0; p < parts.size(); ++p) {
        bool found = false;
        for (uint32_t k = first; k < end;) {
            const bool dir = (Be32(u8, root + k * 12) >> 24) == 1;
            const uint32_t next = dir ? Be32(u8, root + k * 12 + 8) : k + 1;
            if (name(k) == parts[p]) {
                if (p + 1 == parts.size()) {
                    if (dir) return std::nullopt;
                    const uint32_t off = Be32(u8, root + k * 12 + 4), size = Be32(u8, root + k * 12 + 8);
                    if (size_t(off) + size > u8.size()) return std::nullopt;
                    return Bytes(u8.begin() + off, u8.begin() + off + size);
                }
                if (!dir) return std::nullopt;
                first = k + 1;
                end = next;
                found = true;
                break;
            }
            if (next <= k) return std::nullopt;
            k = next;
        }
        if (!found) return std::nullopt;
    }
    return std::nullopt;
}

struct Image {
    uint32_t width = 0, height = 0;
    Bytes rgba; // straight alpha
};

void Rgb565(uint16_t v, uint8_t* c) {
    c[0] = static_cast<uint8_t>(((v >> 11) & 31) * 255 / 31);
    c[1] = static_cast<uint8_t>(((v >> 5) & 63) * 255 / 63);
    c[2] = static_cast<uint8_t>((v & 31) * 255 / 31);
    c[3] = 255;
}
void Rgb5a3(uint16_t v, uint8_t* c) {
    if (v & 0x8000) {
        c[0] = static_cast<uint8_t>(((v >> 10) & 31) * 255 / 31);
        c[1] = static_cast<uint8_t>(((v >> 5) & 31) * 255 / 31);
        c[2] = static_cast<uint8_t>((v & 31) * 255 / 31);
        c[3] = 255;
    } else {
        c[0] = static_cast<uint8_t>(((v >> 8) & 15) * 17);
        c[1] = static_cast<uint8_t>(((v >> 4) & 15) * 17);
        c[2] = static_cast<uint8_t>((v & 15) * 17);
        c[3] = static_cast<uint8_t>(((v >> 12) & 7) * 255 / 7);
    }
}

// The TPL's first image: I4, I8, IA4, IA8, RGB565, RGB5A3, RGBA8, CMPR (the formats the menus' textures use).
std::optional<Image> DecodeTpl(const Bytes& d) {
    if (Be32(d, 0) != 0x0020AF30u) {
        return std::nullopt;
    }
    const uint32_t table = Be32(d, 8);
    const uint32_t header = Be32(d, table);
    const uint32_t h = Be16(d, header), w = Be16(d, header + 2), fmt = Be32(d, header + 4);
    size_t p = Be32(d, header + 8);
    struct Block { uint32_t bw, bh, bpp; };
    Block blk{};
    switch (fmt) {
    case 0: blk = {8, 8, 4}; break;
    case 1: blk = {8, 4, 8}; break;
    case 2: blk = {8, 4, 8}; break;
    case 3: case 4: case 5: blk = {4, 4, 16}; break;
    case 6: blk = {4, 4, 32}; break;
    case 14: blk = {8, 8, 4}; break;
    default: return std::nullopt;
    }
    if (w == 0 || h == 0 || w > 2048 || h > 2048) {
        return std::nullopt;
    }
    Image img{w, h, Bytes(size_t(w) * h * 4, 0)};
    const size_t need = size_t((w + blk.bw - 1) / blk.bw) * ((h + blk.bh - 1) / blk.bh) * blk.bw * blk.bh * blk.bpp / 8;
    if (p + need > d.size()) {
        return std::nullopt;
    }
    auto put = [&](uint32_t x, uint32_t y, const uint8_t* c) {
        if (x < w && y < h) std::memcpy(&img.rgba[(size_t(y) * w + x) * 4], c, 4);
    };
    for (uint32_t by = 0; by < h; by += blk.bh) {
        for (uint32_t bx = 0; bx < w; bx += blk.bw) {
            if (fmt == 6) {
                for (uint32_t i = 0; i < 16; ++i) {
                    const uint8_t c[4] = {d[p + i * 2 + 1], d[p + 32 + i * 2], d[p + 32 + i * 2 + 1], d[p + i * 2]};
                    put(bx + i % 4, by + i / 4, c);
                }
                p += 64;
                continue;
            }
            if (fmt == 14) {
                for (uint32_t sub = 0; sub < 4; ++sub) {
                    const uint32_t sx = bx + (sub % 2) * 4, sy = by + (sub / 2) * 4;
                    const uint16_t c0 = Be16(d, p), c1 = Be16(d, p + 2);
                    const uint32_t bits = Be32(d, p + 4);
                    p += 8;
                    uint8_t pal[4][4];
                    Rgb565(c0, pal[0]);
                    Rgb565(c1, pal[1]);
                    for (int k = 0; k < 3; ++k) {
                        if (c0 > c1) {
                            pal[2][k] = static_cast<uint8_t>((2 * pal[0][k] + pal[1][k]) / 3);
                            pal[3][k] = static_cast<uint8_t>((pal[0][k] + 2 * pal[1][k]) / 3);
                        } else {
                            pal[2][k] = static_cast<uint8_t>((pal[0][k] + pal[1][k]) / 2);
                            pal[3][k] = 0;
                        }
                    }
                    pal[2][3] = 255;
                    pal[3][3] = c0 > c1 ? 255 : 0;
                    for (uint32_t i = 0; i < 16; ++i) {
                        put(sx + i % 4, sy + i / 4, pal[(bits >> (30 - i * 2)) & 3]);
                    }
                }
                continue;
            }
            const uint32_t n = blk.bw * blk.bh;
            for (uint32_t i = 0; i < n; ++i) {
                const uint32_t x = bx + i % blk.bw, y = by + i / blk.bw;
                uint8_t c[4] = {0, 0, 0, 255};
                switch (fmt) {
                case 0: { uint8_t v = d[p + i / 2]; v = (i % 2 == 0 ? v >> 4 : v & 15) * 17; c[0] = c[1] = c[2] = v; break; }
                case 1: c[0] = c[1] = c[2] = d[p + i]; break;
                case 2: { const uint8_t v = d[p + i]; c[0] = c[1] = c[2] = static_cast<uint8_t>((v & 15) * 17); c[3] = static_cast<uint8_t>((v >> 4) * 17); break; }
                case 3: c[3] = d[p + i * 2]; c[0] = c[1] = c[2] = d[p + i * 2 + 1]; break;
                case 4: Rgb565(Be16(d, p + i * 2), c); break;
                case 5: Rgb5a3(Be16(d, p + i * 2), c); break;
                default: break;
                }
                put(x, y, c);
            }
            p += n * blk.bpp / 8;
        }
    }
    return img;
}

const Bytes* Archive(const std::string& discPath);

// "game://light-icon/<0-11>": player p's light icon, the one the connect screen's boxes and the race's reconnect window
// show (hle/eight_view/reconnect.part.h MakeIndicatorGrids, M14), made the same way from the same pixels: the indicator
// font's player-1 Wii Remote bars (glyphs 3-6, square lights; 7-10 its GameCube bars with MKW_LIGHT_ICONS=round), the
// player's light pattern lit halfway to white in their colour, the frame in their colour, the rest the darkest bars'
// pixels, and each pixel through the font's RGB5A3 as the game's glyph is. (A copy of that code, which runs on the
// guest's font in memory: change both together.)
struct Texel {
    float r, g, b, a;
};
Texel FromRgb5a3(uint16_t v) {
    if (v & 0x8000u) {
        return {((v >> 10) & 31) * 255.0f / 31, ((v >> 5) & 31) * 255.0f / 31, (v & 31) * 255.0f / 31, 255.0f};
    }
    return {((v >> 8) & 15) * 17.0f, ((v >> 4) & 15) * 17.0f, (v & 15) * 17.0f, ((v >> 12) & 7) * 255.0f / 7};
}
uint16_t ToRgb5a3(const Texel& t) {
    auto c = [](float v, int bits) {
        return static_cast<uint32_t>(std::clamp(v, 0.0f, 255.0f) * static_cast<float>((1 << bits) - 1) / 255.0f + 0.5f);
    };
    return t.a >= 224.0f ? static_cast<uint16_t>(0x8000u | (c(t.r, 5) << 10) | (c(t.g, 5) << 5) | c(t.b, 5))
                         : static_cast<uint16_t>((c(t.a, 3) << 12) | (c(t.r, 4) << 8) | (c(t.g, 4) << 4) | c(t.b, 4));
}
std::optional<Image> LightIcon(uint32_t player) {
    static Bytes font; // indicator_font.brfnt
    if (font.empty()) {
        if (const Bytes* a = Archive("/Scene/UI/Font.szs"); a != nullptr && !a->empty()) {
            if (auto f = U8Find(*a, "indicator_font.brfnt")) font = std::move(*f);
        }
    }
    constexpr uint32_t kW = 89, kH = 50, kPerSheet = 11, kSheetW = 1024, kSheetSize = 0x20000;
    const size_t tglp = 0x30;
    if (font.size() < tglp + 32 || Be32(font, tglp) != 0x54474C50u || font[tglp + 8] != kW || font[tglp + 9] != kH ||
        Be32(font, tglp + 12) != kSheetSize || Be16(font, tglp + 18) != 5) {
        return std::nullopt;
    }
    const uint32_t sheets = Be32(font, tglp + 28);
    auto read = [&](uint32_t glyph, uint32_t x, uint32_t y) {
        const uint32_t sheet = sheets + (glyph / kPerSheet) * kSheetSize;
        const uint32_t px = (glyph % kPerSheet) * (kW + 1) + x;
        return FromRgb5a3(Be16(font, sheet + ((((y / 4) * (kSheetW / 4) + px / 4) * 16) + (y % 4) * 4 + px % 4) * 2));
    };
    static const bool s_round = [] {
        const char* v = EnvSwitches::Get("MKW_LIGHT_ICONS");
        return v != nullptr && std::strcmp(v, "round") == 0;
    }();
    const uint32_t first = s_round ? 7u : 3u;
    auto lum = [](const Texel& t) { return t.r * 3 + t.g * 6 + t.b; };
    // Colour A of players 1-12 (hle/eight_view/divider.part.h HudColourA).
    constexpr int16_t kColour[12][3] = {{255, 255, 0},  {0, 111, 255},  {255, 0, 0},    {0, 186, 0},
                                        {150, 70, 255}, {255, 130, 0},  {0, 190, 160},  {255, 80, 170},
                                        {150, 90, 40},  {170, 240, 30}, {235, 235, 240}, {40, 40, 48}};
    constexpr uint8_t kLightPattern[12] = {0x1, 0x3, 0x7, 0xF, 0x9, 0x5, 0xD, 0x6, 0xA, 0xB, 0xE, 0xC};
    player %= 12;
    float c[3] = {static_cast<float>(kColour[player][0]), static_cast<float>(kColour[player][1]), static_cast<float>(kColour[player][2])};
    if (std::max({c[0], c[1], c[2]}) < 80.0f) {
        c[0] = c[1] = 175.0f;
        c[2] = 190.0f;
    }
    const float glow[3] = {(c[0] + 255.0f) / 2.0f, (c[1] + 255.0f) / 2.0f, (c[2] + 255.0f) / 2.0f};
    Image img{kW, kH, Bytes(size_t(kW) * kH * 4, 0)};
    for (uint32_t y = 0; y < kH; ++y) {
        for (uint32_t x = 0; x < kW; ++x) {
            Texel lit[4];
            for (uint32_t l = 0; l < 4; ++l) lit[l] = read(first + l, x, y);
            Texel unlit = lit[0];
            for (uint32_t l = 1; l < 4; ++l) {
                if (lum(lit[l]) < lum(unlit)) unlit = lit[l];
            }
            Texel t = unlit;
            bool litPixel = false;
            for (uint32_t k = 0; k < 4; ++k) {
                if (((kLightPattern[player] >> k) & 1u) != 0 && std::abs(lum(lit[k]) - lum(unlit)) > 120.0f) {
                    t = lit[k];
                    litPixel = true;
                }
            }
            const float mx = std::max({t.r, t.g, t.b}), mn = std::min({t.r, t.g, t.b});
            const float sat = mx > 0.0f ? (mx - mn) / mx : 0.0f;
            const float bright = mx / 255.0f;
            if (litPixel) {
                const float g = std::min(1.0f, bright * 1.25f);
                t = {glow[0] * g, glow[1] * g, glow[2] * g, t.a};
            } else if (sat >= 0.25f) { // the frame
                const float g = std::min(1.0f, bright * 1.15f);
                t = {c[0] * g, c[1] * g, c[2] * g, t.a};
            }
            const Texel q = FromRgb5a3(ToRgb5a3(t));
            uint8_t* o = &img.rgba[(size_t(y) * kW + x) * 4];
            o[0] = static_cast<uint8_t>(q.r + 0.5f);
            o[1] = static_cast<uint8_t>(q.g + 0.5f);
            o[2] = static_cast<uint8_t>(q.b + 0.5f);
            o[3] = static_cast<uint8_t>(q.a + 0.5f);
        }
    }
    return img;
}

std::map<std::string, std::shared_ptr<Bytes>, std::less<>> g_archives;
std::map<std::string, std::shared_ptr<Image>, std::less<>> g_images;

const Bytes* Archive(const std::string& discPath) {
    if (const auto it = g_archives.find(discPath); it != g_archives.end()) {
        return it->second.get();
    }
    auto bytes = std::make_shared<Bytes>();
    if (const char* host = DVDResolveHostPathForTest(discPath.c_str())) {
        std::ifstream f(host, std::ios::binary);
        *bytes = Yaz0Decode(Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
    }
    RT_LOGF("front-end", "art: %s %s (%zu bytes)%c", discPath.c_str(), bytes->empty() ? "not read" : "read", bytes->size(), 10);
    return g_archives.emplace(discPath, std::move(bytes)).first->second.get();
}

} // namespace

// A file inside a disc archive: ReadFile("/Scene/UI/Font.szs", "kart_kanji_font.brfnt"), or empty.
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path) {
    const Bytes* bytes = Archive(archive);
    if (bytes == nullptr || bytes->empty()) {
        return {};
    }
    auto file = U8Find(*bytes, path);
    return file ? std::move(*file) : Bytes{};
}

// "game://Scene/UI/MenuMulti.szs/button/timg/tt_mario_64x64.tpl" -> the decoded texture (straight alpha), or null.
const Image* Load(std::string_view source) {
    if (const auto it = g_images.find(source); it != g_images.end()) {
        return it->second.get();
    }
    std::shared_ptr<Image> image;
    std::string_view rest = source.substr(source.find("://") == std::string_view::npos ? 0 : source.find("://") + 3);
    // "...tpl#white": the picture's shape in white (a layout material lerping white-clear to white, as the reconnect
    // window's entry_light copies of its controller and frame).
    const bool white = rest.size() > 6 && rest.substr(rest.size() - 6) == "#white";
    if (white) {
        rest = rest.substr(0, rest.size() - 6);
    }
    const size_t cut = rest.find(".szs/");
    if (rest.rfind("light-icon/", 0) == 0) {
        if (auto icon = LightIcon(static_cast<uint32_t>(std::atoi(std::string(rest.substr(11)).c_str())))) {
            image = std::make_shared<Image>(std::move(*icon));
        }
    } else if (cut != std::string_view::npos) {
        const std::string disc = "/" + std::string(rest.substr(0, cut + 4));
        const Bytes* archive = Archive(disc);
        if (archive != nullptr && !archive->empty()) {
            if (const auto file = U8Find(*archive, rest.substr(cut + 5))) {
                if (auto decoded = DecodeTpl(*file)) {
                    image = std::make_shared<Image>(std::move(*decoded));
                    if (white) {
                        for (size_t o = 0; o + 3 < image->rgba.size(); o += 4) {
                            image->rgba[o] = image->rgba[o + 1] = image->rgba[o + 2] = 255;
                        }
                    }
                }
            }
        }
    }
    if (!image) {
        RT_LOGF("front-end", "art: %.*s not found or not decoded%c", static_cast<int>(source.size()), source.data(), 10);
    }
    return g_images.emplace(std::string(source), std::move(image)).first->second.get();
}

void Register() {
#ifdef AURORA_ENABLE_RMLUI
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    aurora::rmlui::register_texture_provider("game", [](std::string_view source) -> std::optional<aurora::rmlui::RuntimeTexture> {
        const Image* image = Load(source);
        if (image == nullptr) {
            return std::nullopt;
        }
        return aurora::rmlui::RuntimeTexture{
            .width = image->width,
            .height = image->height,
            .rgba8 = std::span<const std::byte>(reinterpret_cast<const std::byte*>(image->rgba.data()), image->rgba.size()),
            .premultipliedAlpha = false,
            .generateMipmaps = true,
        };
    });
#endif
}

} // namespace front_end_art
