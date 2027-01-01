// Our own front end (docs/8-player/102-own-front-end-study.md): the game's own art for RmlUi. A page asks for
//   <img src="game://Scene/UI/MenuMulti.szs/button/timg/tt_mario_64x64.tpl"/>
// (the disc path of the archive, then the file inside it) and gets the texture decoded from the disc as the game
// would read it (the DVD layer's file, after MKW_MODS_DIR overlays): Yaz0, the U8 table, the TPL's first image.
// Archives and textures are kept once read. Nothing here runs unless a front-end page asks.
#include "runtime_log.h"

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#endif

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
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

struct ArchiveSlot {
    std::once_flag read;
    Bytes bytes;
};
// (Both never freed: a thread of Prepare's may still be reading as the game closes.)
std::mutex& g_archivesMutex = *new std::mutex; // the map only: a slot stays where it is
auto& g_archives = *new std::map<std::string, ArchiveSlot, std::less<>>;
std::map<std::string, std::shared_ptr<Image>, std::less<>> g_images;

const Bytes* Archive(const std::string& discPath) {
    ArchiveSlot* slot;
    {
        const std::lock_guard lock(g_archivesMutex);
        slot = &g_archives[discPath];
    }
    std::call_once(slot->read, [&] { // (someone else reading it: wait for the rest)
        try {
            if (const char* host = DVDResolveHostPathForTest(discPath.c_str())) {
                std::ifstream f(host, std::ios::binary);
                slot->bytes = Yaz0Decode(Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>()));
            }
        } catch (...) { // (not read: empty, as a file that isn't there)
            slot->bytes = Bytes{};
        }
        RT_LOGF("front-end", "art: %s %s (%zu bytes)%c", discPath.c_str(), slot->bytes.empty() ? "not read" : "read", slot->bytes.size(), 10);
    });
    return &slot->bytes;
}

} // namespace

// Read an archive ahead on its own thread, for a page that comes later: read as the page opened, it held the picture
// (Race.szs for Screens up to 1.8 s from a cold disk, MenuSingle.szs for Characters 14 ms).
void Prepare(const char* archive) {
    try {
        std::thread([disc = std::string(archive)] {
            try {
                (void)Archive(disc);
            } catch (...) { // (nothing may leave the thread: it would end the game)
            }
        }).detach();
    } catch (...) { // (no thread: read when its page asks)
    }
}

// A file inside a disc archive: ReadFile("/Scene/UI/Font.szs", "kart_kanji_font.brfnt"), or empty.
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path) {
    const Bytes* bytes = Archive(archive);
    if (bytes == nullptr || bytes->empty()) {
        return {};
    }
    auto file = U8Find(*bytes, path);
    return file ? std::move(*file) : Bytes{};
}

// A picture inside a disc archive, decoded (straight alpha, not kept); false when it isn't there.
bool ReadPicture(const std::string& archive, std::string_view path, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba) {
    const Bytes file = ReadFile(archive, path);
    auto picture = file.empty() ? std::nullopt : DecodeTpl(file);
    if (!picture) return false;
    w = picture->width, h = picture->height, rgba = std::move(picture->rgba);
    return w > 0 && h > 0 && rgba.size() >= size_t(w) * h * 4;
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
    // "...tpl#ink": its dark part as black ink, its light part clear (a material lerping a colour to black by the
    // texel, as the game's checkers over their buttons' colour), at half the size (2 x 2 texels averaged: the game
    // draws its checker textures at half their texels).
    const bool ink = rest.size() > 4 && rest.substr(rest.size() - 4) == "#ink";
    if (ink) {
        rest = rest.substr(0, rest.size() - 4);
    }
    // "...tpl#shade": black by how dark it is, clear where it is white (a layout material multiplying the texel by the
    // picture's vertex colours: those colours are drawn under it). Its clear texels are black.
    const bool shade = rest.size() > 6 && rest.substr(rest.size() - 6) == "#shade";
    if (shade) {
        rest = rest.substr(0, rest.size() - 6);
    }
    const size_t cut = rest.find(".szs/");
    if (cut != std::string_view::npos) {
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
                    if (shade) {
                        for (size_t o = 0; o + 3 < image->rgba.size(); o += 4) {
                            image->rgba[o + 3] = static_cast<uint8_t>(255 - image->rgba[o + 1] * image->rgba[o + 3] / 255);
                            image->rgba[o] = image->rgba[o + 1] = image->rgba[o + 2] = 0;
                        }
                    }
                    if (ink && image->width >= 2 && image->height >= 2) {
                        const uint32_t w = image->width / 2, h = image->height / 2;
                        std::vector<uint8_t> half(size_t(w) * h * 4, 0);
                        for (uint32_t y = 0; y < h; ++y) {
                            for (uint32_t x = 0; x < w; ++x) {
                                uint32_t level = 0, alpha = 0;
                                for (uint32_t k = 0; k < 4; ++k) {
                                    const size_t o = (size_t(y * 2 + k / 2) * image->width + x * 2 + k % 2) * 4;
                                    level += image->rgba[o + 1];
                                    alpha += image->rgba[o + 3];
                                }
                                half[(size_t(y) * w + x) * 4 + 3] = static_cast<uint8_t>((255 - level / 4) * (alpha / 4) / 255);
                            }
                        }
                        image->width = w;
                        image->height = h;
                        image->rgba = std::move(half);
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
