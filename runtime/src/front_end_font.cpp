// Our own front end (docs/8-player/102-own-front-end-study.md): RmlUi's text in the game's own font. The menus draw
// with the fonts in the disc's Scene/UI/Font.szs, not the Wii system font: a text pane's font is the layout's
// tt_kart_font_rodan_ntlg_pro_b.brfnt (capitals, digits and a few marks, 30 glyphs), and the rest comes from
// kart_kanji_font.brfnt (850 glyphs, the whole ASCII range and more), drawn in the same rounded bold face. This
// engine does the same: rodan first, kart_kanji for what rodan lacks, the font's own missing-glyph mark after that.
//
// Glyph sheets are IA4: intensity is the white fill against the black outline, alpha the coverage. They become
// RGBA textures (served to RmlUi as "gamefont://<font>/<sheet>") with colour = intensity * alpha (premultiplied), so
// the text colour multiplies the fill and the outline stays black, as the game's panes draw them with a white and a
// black colour. Every family name gets this face; sizes scale the glyph cells (font-size = the line's cell height).
// A family named "KartPlain" draws the outline in the text colour too, as the bands' titles are drawn (one grey).
// The families "KartLit", "KartDim", "KartWhite", "KartFocus" and "KartTitle" are the game's text styles (doc 102,
// measured off its own pages): a fill running from a top to a bottom colour down the line, and an outline colour,
// drawn as the game's panes lerp from their black to their white colour by intensity. Two layers: the whole glyph
// in the outline colour ("plain" sheets), then the fill alone over it ("fill" sheets: intensity as coverage). The
// text colour's alpha still fades them.
//
// The engine is handed to aurora before RmlUi starts (aurora::rmlui::set_font_engine, from a static initializer)
// and does nothing until a page asks for text: the fonts are read from the disc then.
#ifdef AURORA_ENABLE_RMLUI
#include "runtime_log.h"

#include <aurora/rmlui.hpp>
#include <RmlUi/Core.h>
#include <RmlUi/Core/FontEngineInterface.h>
#include <RmlUi/Core/MeshUtilities.h>

#include <algorithm>
#include <cctype>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace front_end_art {
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path); // front_end_art.cpp
}

namespace front_end_font {
namespace {

uint32_t Be32(const std::vector<uint8_t>& b, size_t at) {
    return at + 4 <= b.size() ? (uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3]) : 0;
}
uint16_t Be16(const std::vector<uint8_t>& b, size_t at) { return at + 2 <= b.size() ? static_cast<uint16_t>(b[at] << 8 | b[at + 1]) : 0; }

struct Width {
    int8_t left = 0;
    uint8_t glyph = 0;
    int8_t advance = 0;
};

// The glyphs redrawn at a higher resolution (the user, Dec 19: the game's look, "beautifully upscaled", not its texels
// blown up). Text drawn bigger than the font's cells takes its glyphs from an atlas made s times as fine (s 2-4, by
// how big it is drawn): each glyph, the first time it is drawn, is resampled from its sheet (bilinear, the coverage
// and the fill each) and its edges sharpened back to about a texel and a half, so the outline and the fill keep the
// game's shapes with smooth edges at any size. Pages of 1024 x 1024, three layers as the sheets (combined, plain, fill).
constexpr int kHiPage = 1024;
struct HiPage {
    std::array<std::vector<uint8_t>, 3> layer;
    bool dirty = false;
};
struct HiAtlas {
    int x = 0, y = 0, rowH = 0;
    std::vector<HiPage> pages;
    std::map<uint16_t, std::array<int, 3>> at; // glyph -> page, its cell's top-left
};

// One brfnt: its glyph grid, widths, character map and decoded sheets.
struct Brfnt {
    std::string name;
    bool ok = false;
    int lineFeed = 0, ascent = 0, cellW = 0, cellH = 0, baseline = 0;
    int cols = 0, rows = 0, sheetW = 0, sheetH = 0;
    uint16_t missing = 0;
    std::vector<Width> widths; // by glyph index
    std::map<char32_t, uint16_t> map;
    std::vector<std::vector<uint8_t>> sheets; // RGBA, premultiplied (colour = intensity * alpha)
    std::vector<std::vector<uint8_t>> plain;  // the same, colour = alpha (the outline in the text colour)
    std::vector<std::vector<uint8_t>> fill;   // the fill alone: colour = alpha = intensity * alpha
    std::array<HiAtlas, 5> hi;                // by scale (2-4)

    std::optional<uint16_t> Glyph(char32_t c) const {
        const auto it = map.find(c);
        return it == map.end() ? std::nullopt : std::optional<uint16_t>(it->second);
    }
};

std::unique_ptr<Brfnt> LoadBrfnt(const char* name) {
    auto f = std::make_unique<Brfnt>();
    f->name = name;
    const std::vector<uint8_t> d = front_end_art::ReadFile("/Scene/UI/Font.szs", name);
    if (d.size() < 16 || Be32(d, 0) != 0x52464E54u) {
        RT_LOGF("front-end", "font: %s not read%c", name, 10);
        return f;
    }
    size_t p = Be16(d, 12);
    const uint16_t sections = Be16(d, 14);
    int sheetFormat = -1;
    uint32_t sheetSize = 0, sheetCount = 0, sheetData = 0;
    for (uint16_t s = 0; s < sections && p + 8 <= d.size(); ++s) {
        const uint32_t magic = Be32(d, p), size = Be32(d, p + 4);
        const size_t q = p + 8;
        if (magic == 0x46494E46u) { // FINF
            f->lineFeed = static_cast<int8_t>(d[q + 1]);
            f->missing = Be16(d, q + 2);
            f->ascent = d.size() > q + 22 ? d[q + 22] : 0;
        } else if (magic == 0x54474C50u) { // TGLP
            f->cellW = d[q];
            f->cellH = d[q + 1];
            f->baseline = static_cast<int8_t>(d[q + 2]);
            sheetSize = Be32(d, q + 4);
            sheetCount = Be16(d, q + 8);
            sheetFormat = Be16(d, q + 10);
            f->cols = Be16(d, q + 12);
            f->rows = Be16(d, q + 14);
            f->sheetW = Be16(d, q + 16);
            f->sheetH = Be16(d, q + 18);
            sheetData = Be32(d, q + 20);
        } else if (magic == 0x43574448u) { // CWDH
            const uint16_t first = Be16(d, q), last = Be16(d, q + 2);
            if (f->widths.size() <= last) {
                f->widths.resize(size_t(last) + 1);
            }
            for (uint32_t i = first; i <= last && q + 8 + (i - first) * 3 + 3 <= d.size(); ++i) {
                const size_t w = q + 8 + (i - first) * 3;
                f->widths[i] = {static_cast<int8_t>(d[w]), d[w + 1], static_cast<int8_t>(d[w + 2])};
            }
        } else if (magic == 0x434D4150u) { // CMAP
            const uint16_t first = Be16(d, q), last = Be16(d, q + 2), type = Be16(d, q + 4);
            if (type == 0) {
                const uint16_t offset = Be16(d, q + 12);
                for (uint32_t c = first; c <= last; ++c) f->map[c] = static_cast<uint16_t>(offset + c - first);
            } else if (type == 1) {
                for (uint32_t c = first; c <= last; ++c) {
                    const uint16_t g = Be16(d, q + 12 + (c - first) * 2);
                    if (g != 0xFFFF) f->map[c] = g;
                }
            } else if (type == 2) {
                const uint16_t count = Be16(d, q + 12);
                for (uint32_t i = 0; i < count; ++i) f->map[Be16(d, q + 14 + i * 4)] = Be16(d, q + 16 + i * 4);
            }
        }
        if (size == 0) break;
        p += size;
    }
    if (sheetFormat != 2 || f->sheetW == 0 || f->sheetH == 0 || size_t(sheetData) + size_t(sheetSize) * sheetCount > d.size()) {
        RT_LOGF("front-end", "font: %s: sheets not IA4 or cut short (format %d)%c", name, sheetFormat, 10);
        return f;
    }
    // IA4 tiles of 8x4: one byte a texel, alpha in the high nibble.
    for (uint32_t s = 0; s < sheetCount; ++s) {
        std::vector<uint8_t> rgba(size_t(f->sheetW) * f->sheetH * 4, 0);
        size_t at = sheetData + size_t(s) * sheetSize;
        for (int by = 0; by < f->sheetH; by += 4) {
            for (int bx = 0; bx < f->sheetW; bx += 8) {
                for (int i = 0; i < 32; ++i, ++at) {
                    const uint8_t v = d[at];
                    const uint32_t a = (v >> 4) * 17u, i8 = (v & 15) * 17u;
                    const uint8_t c = static_cast<uint8_t>(i8 * a / 255u);
                    const size_t o = (size_t(by + i / 8) * f->sheetW + bx + i % 8) * 4;
                    rgba[o] = rgba[o + 1] = rgba[o + 2] = c;
                    rgba[o + 3] = static_cast<uint8_t>(a);
                }
            }
        }
        std::vector<uint8_t> plain = rgba;
        for (size_t o = 0; o < plain.size(); o += 4) {
            plain[o] = plain[o + 1] = plain[o + 2] = plain[o + 3];
        }
        std::vector<uint8_t> fill = rgba;
        for (size_t o = 0; o < fill.size(); o += 4) {
            fill[o + 3] = fill[o];
        }
        f->sheets.push_back(std::move(rgba));
        f->plain.push_back(std::move(plain));
        f->fill.push_back(std::move(fill));
    }
    f->ok = true;
    RT_LOGF("front-end", "font: %s: %zu glyphs, cells %dx%d, %u sheets%c", name, f->map.size(), f->cellW, f->cellH, sheetCount, 10);
    return f;
}

// The button pictures' font (tt_kart_extension_font.brfnt: the pads' buttons, cups, stars; RGB5A3 colour sheets),
// served as textures only (gamefont://e/<sheet>) for the page's pictures: the red B of the Back button is glyph
// U+F058 (sheet 2, cell 4). Straight alpha, as the sheets are.
struct Pictures {
    int sheetW = 0, sheetH = 0;
    std::vector<std::vector<uint8_t>> sheets;
};
Pictures LoadPictures(const char* name) {
    Pictures p;
    const std::vector<uint8_t> d = front_end_art::ReadFile("/Scene/UI/Font.szs", name);
    if (d.size() < 16 || Be32(d, 0) != 0x52464E54u) {
        return p;
    }
    size_t at = Be16(d, 12);
    const uint16_t sections = Be16(d, 14);
    for (uint16_t s = 0; s < sections && at + 8 <= d.size(); ++s) {
        const uint32_t magic = Be32(d, at), size = Be32(d, at + 4);
        const size_t q = at + 8;
        if (magic == 0x54474C50u && Be16(d, q + 10) == 5) { // TGLP, RGB5A3
            const uint32_t sheetSize = Be32(d, q + 4), count = Be16(d, q + 8), data = Be32(d, q + 20);
            p.sheetW = Be16(d, q + 16);
            p.sheetH = Be16(d, q + 18);
            if (p.sheetW <= 0 || p.sheetH <= 0 || size_t(data) + size_t(sheetSize) * count > d.size()) {
                p.sheetW = p.sheetH = 0;
                return p;
            }
            for (uint32_t i = 0; i < count; ++i) {
                std::vector<uint8_t> rgba(size_t(p.sheetW) * p.sheetH * 4, 0);
                size_t o = data + size_t(i) * sheetSize;
                for (int by = 0; by < p.sheetH; by += 4) { // 4x4 tiles, a big-endian u16 a texel
                    for (int bx = 0; bx < p.sheetW; bx += 4) {
                        for (int t = 0; t < 16; ++t, o += 2) {
                            const uint16_t v = Be16(d, o);
                            uint8_t* px = &rgba[(size_t(by + t / 4) * p.sheetW + bx + t % 4) * 4];
                            if ((v & 0x8000) != 0) {
                                px[0] = static_cast<uint8_t>((v >> 10 & 31) * 255 / 31);
                                px[1] = static_cast<uint8_t>((v >> 5 & 31) * 255 / 31);
                                px[2] = static_cast<uint8_t>((v & 31) * 255 / 31);
                                px[3] = 255;
                            } else {
                                px[0] = static_cast<uint8_t>((v >> 8 & 15) * 17);
                                px[1] = static_cast<uint8_t>((v >> 4 & 15) * 17);
                                px[2] = static_cast<uint8_t>((v & 15) * 17);
                                px[3] = static_cast<uint8_t>((v >> 12 & 7) * 255 / 7);
                            }
                        }
                    }
                }
                p.sheets.push_back(std::move(rgba));
            }
        }
        if (size == 0) break;
        at += size;
    }
    return p;
}

// Glyph g of f in the atlas of scale s (made now if new): the page and the cell's top-left there.
std::array<int, 3> HiGlyph(Brfnt& f, int s, uint16_t g, uint32_t sheet, int cx, int cy, int w) {
    HiAtlas& atlas = f.hi[static_cast<size_t>(s)];
    if (const auto it = atlas.at.find(g); it != atlas.at.end()) return it->second;
    const int sw = w + 2, sh = f.cellH + 2, dw = sw * s, dh = sh * s; // (a texel of the sheet around the cell)
    if (atlas.x + dw > kHiPage) {
        atlas.x = 0;
        atlas.y += atlas.rowH + 2;
        atlas.rowH = 0;
    }
    if (atlas.pages.empty() || atlas.y + dh > kHiPage) {
        HiPage page;
        for (auto& l : page.layer) l.assign(size_t(kHiPage) * kHiPage * 4, 0);
        atlas.pages.push_back(std::move(page));
        atlas.x = atlas.y = atlas.rowH = 0;
    }
    HiPage& page = atlas.pages.back();
    const std::vector<uint8_t>& src = f.sheets[sheet];
    const int x0 = cx - 1, y0 = cy - 1;
    auto at = [&](int x, int y, int c) -> float {
        if (x < 0 || y < 0 || x >= f.sheetW || y >= f.sheetH) return 0.0f;
        return src[(size_t(y) * f.sheetW + x) * 4 + c] / 255.0f;
    };
    // The edges: the glyph's outer edge where its coverage is half; the fill's edge further out (a third), as the
    // game's bilinear draw of the fill against its outline makes it look: a chunkier fill, a thinner outline (the
    // user, Dec 19: "base game text is ever so slightly more chunky").
    const float h = 0.75f / static_cast<float>(s);
    auto sharpen = [h](float v, float centre) {
        const float t = std::clamp((v - (centre - h)) / (2.0f * h), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    for (int y = 0; y < dh; ++y) {
        const float fy = static_cast<float>(y0) + (static_cast<float>(y) + 0.5f) / static_cast<float>(s) - 0.5f;
        const int iy = static_cast<int>(std::floor(fy));
        const float ty = fy - static_cast<float>(iy);
        for (int x = 0; x < dw; ++x) {
            const float fx = static_cast<float>(x0) + (static_cast<float>(x) + 0.5f) / static_cast<float>(s) - 0.5f;
            const int ix = static_cast<int>(std::floor(fx));
            const float tx = fx - static_cast<float>(ix);
            float v[2];
            for (int k = 0; k < 2; ++k) {
                const int c = k == 0 ? 3 : 0; // (the coverage: alpha; the fill: the premultiplied intensity)
                const float top = at(ix, iy, c) * (1 - tx) + at(ix + 1, iy, c) * tx;
                const float bottom = at(ix, iy + 1, c) * (1 - tx) + at(ix + 1, iy + 1, c) * tx;
                v[k] = sharpen(top * (1 - ty) + bottom * ty, k == 0 ? 0.5f : 0.32f);
            }
            v[1] = std::min(v[1], v[0]);
            const uint8_t a = static_cast<uint8_t>(std::lround(v[0] * 255.0f)), fill = static_cast<uint8_t>(std::lround(v[1] * 255.0f));
            const size_t o = (size_t(atlas.y + y) * kHiPage + atlas.x + x) * 4;
            uint8_t* combined = &page.layer[0][o];
            combined[0] = combined[1] = combined[2] = fill;
            combined[3] = a;
            uint8_t* plain = &page.layer[1][o];
            plain[0] = plain[1] = plain[2] = plain[3] = a;
            uint8_t* fills = &page.layer[2][o];
            fills[0] = fills[1] = fills[2] = fills[3] = fill;
        }
    }
    page.dirty = true;
    const std::array<int, 3> where{static_cast<int>(atlas.pages.size()) - 1, atlas.x + s, atlas.y + s};
    atlas.at.emplace(g, where);
    atlas.x += dw + 2;
    atlas.rowH = std::max(atlas.rowH, dh);
    return where;
}

struct Fonts {
    bool tried = false;
    Pictures pictures;
    std::array<std::unique_ptr<Brfnt>, 2> list; // rodan first, then kart_kanji (the face's metrics)
    void Load() {
        if (tried) return;
        tried = true;
        list[0] = LoadBrfnt("tt_kart_font_rodan_ntlg_pro_b.brfnt");
        list[1] = LoadBrfnt("kart_kanji_font.brfnt");
        pictures = LoadPictures("tt_kart_extension_font.brfnt");
        aurora::rmlui::register_texture_provider("gamefont", [this](std::string_view source) -> std::optional<aurora::rmlui::RuntimeTexture> {
            // gamefont://<font index>/<sheet>, or gamefont://<font index>/p<sheet> for the plain one, /f<sheet> the fill;
            // gamefont://e/<sheet> a sheet of the button pictures
            const size_t at = source.find("://");
            if (at == std::string_view::npos || source.size() < at + 6) return std::nullopt;
            if (source[at + 3] == 'e') {
                const uint32_t si = static_cast<uint32_t>(std::strtoul(std::string(source.substr(at + 5)).c_str(), nullptr, 10));
                if (si >= pictures.sheets.size()) return std::nullopt;
                const std::vector<uint8_t>& pixels = pictures.sheets[si];
                return aurora::rmlui::RuntimeTexture{
                    .width = static_cast<uint32_t>(pictures.sheetW),
                    .height = static_cast<uint32_t>(pictures.sheetH),
                    .rgba8 = std::span<const std::byte>(reinterpret_cast<const std::byte*>(pixels.data()), pixels.size()),
                    .premultipliedAlpha = false,
                    .generateMipmaps = true,
                };
            }
            const uint32_t fi = static_cast<uint32_t>(source[at + 3] - '0');
            const char kind = source[at + 5] == 'p' || source[at + 5] == 'f' ? source[at + 5] : 0;
            // gamefont://<font index>/<kind>h<scale>.<page>: a page of the finer glyphs
            if (const size_t hp = at + (kind != 0 ? 6 : 5); hp < source.size() && source[hp] == 'h') {
                const std::string rest(source.substr(hp + 1));
                const int s = std::atoi(rest.c_str());
                const size_t dot = rest.find('.');
                const uint32_t page = dot == std::string::npos ? 0 : static_cast<uint32_t>(std::strtoul(rest.c_str() + dot + 1, nullptr, 10));
                if (fi >= list.size() || !list[fi] || s < 2 || s > 4 || page >= list[fi]->hi[static_cast<size_t>(s)].pages.size()) return std::nullopt;
                const std::vector<uint8_t>& pixels =
                    list[fi]->hi[static_cast<size_t>(s)].pages[page].layer[kind == 'p' ? 1 : kind == 'f' ? 2 : 0];
                return aurora::rmlui::RuntimeTexture{
                    .width = static_cast<uint32_t>(kHiPage),
                    .height = static_cast<uint32_t>(kHiPage),
                    .rgba8 = std::span<const std::byte>(reinterpret_cast<const std::byte*>(pixels.data()), pixels.size()),
                    .premultipliedAlpha = true,
                    .generateMipmaps = false,
                };
            }
            const uint32_t si = static_cast<uint32_t>(std::strtoul(std::string(source.substr(at + (kind != 0 ? 6 : 5))).c_str(), nullptr, 10));
            if (fi >= list.size() || !list[fi] || !list[fi]->ok || si >= list[fi]->sheets.size()) return std::nullopt;
            const Brfnt& f = *list[fi];
            const std::vector<uint8_t>& pixels = kind == 'p' ? f.plain[si] : kind == 'f' ? f.fill[si] : f.sheets[si];
            return aurora::rmlui::RuntimeTexture{
                .width = static_cast<uint32_t>(f.sheetW),
                .height = static_cast<uint32_t>(f.sheetH),
                .rgba8 = std::span<const std::byte>(reinterpret_cast<const std::byte*>(pixels.data()), pixels.size()),
                .premultipliedAlpha = true,
                .generateMipmaps = true,
            };
        });
    }
    const Brfnt* Main() const { return list[1] && list[1]->ok ? list[1].get() : nullptr; }
    // The font and glyph for a character: kart_kanji's (the whole ASCII range: one font in a word, so digits keep
    // one size and spacing), else rodan's, else kart_kanji's missing-glyph mark.
    std::pair<uint32_t, uint16_t> Find(char32_t c) const {
        for (const uint32_t i : {1u, 0u}) {
            if (list[i] && list[i]->ok) {
                if (const auto g = list[i]->Glyph(c)) return {i, *g};
            }
        }
        return {1, Main() != nullptr ? Main()->missing : 0};
    }
};

// The game's text styles (see the top): fill top, fill bottom, outline.
struct Style {
    const char* family;
    Rml::Colourb top, bottom, outline;
};
const std::array<Style, 15> kStyles{{
    {"kartlit", {255, 255, 246}, {250, 214, 120}, {58, 38, 8}},     // a lit button: cream to gold, brown outline
    {"kartdim", {168, 158, 138}, {138, 128, 108}, {28, 24, 16}},    // an unlit one
    {"kartwhite", {255, 255, 255}, {236, 236, 236}, {16, 16, 16}},  // names, tags, the band's message
    {"kartband", {255, 255, 255}, {255, 255, 255}, {47, 35, 71}},   // the band's words on their strip (obi_bottom_message)
    {"kartfocus", {255, 246, 120}, {244, 206, 30}, {56, 38, 0}},    // the focused row's label
    {"karttitle", {104, 104, 110}, {104, 104, 110}, {250, 250, 250}}, // the page title on the white band
    {"kartgrey", {92, 92, 92}, {86, 86, 86}, {34, 25, 10}},        // the game's unpicked option (Rules page, measured)
    {"kartok", {255, 255, 255}, {250, 250, 248}, {140, 105, 20}},  // its lit OK: white, a gold outline (measured)
    {"kartrevise", {156, 156, 156}, {150, 150, 148}, {85, 64, 12}}, // its unlit OK, Revise: grey, a bronze outline
    {"kartred", {255, 76, 74}, {244, 66, 64}, {44, 10, 8}},        // the team page's "Red Team" (measured)
    {"kartblue", {106, 192, 255}, {96, 172, 248}, {8, 22, 44}},    // its "Blue Team" (measured)
    {"kartvr", {255, 180, 0}, {255, 180, 0}, {0, 0, 0}},           // the VR on its members' page (common_w100_earth_mii_point_wifi: point_2)
    {"kartvrunit", {255, 250, 0}, {255, 250, 0}, {0, 0, 0}},       // and its "VR" (pts_2)
    {"kartvote", {255, 255, 100}, {255, 255, 100}, {0, 0, 0}},       // a vote's course (common_w058_vote: course_name)
    {"kartlight", {255, 255, 246}, {255, 255, 246}, {0, 0, 0, 0}}  // a light on the words: their fill alone, no outline
}};
int StyleOf(const Rml::String& family) {
    Rml::String lower = family;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (size_t i = 0; i < kStyles.size(); ++i) {
        if (lower == kStyles[i].family) return static_cast<int>(i);
    }
    return -1;
}

// A face's key: its size and its style (kStyles, or -1 the unstyled one), the plain family past them all. Each its own number: two
// that share one draw as whichever came first, in the wrong colours and a pixel off in size.
constexpr int kFaceKinds = static_cast<int>(kStyles.size()) + 2;
constexpr int FaceKey(int size, int style, bool plain) { return size * kFaceKinds + (plain ? kFaceKinds - 1 : style + 1); }
constexpr bool FaceKeysApart() {
    for (int size = 1; size <= 3; ++size) {
        for (int kind = 0; kind < kFaceKinds; ++kind) { // (in order, with none skipped: no two alike, at any size)
            const bool plain = kind == kFaceKinds - 1;
            if (FaceKey(size, plain ? -1 : kind - 1, plain) != size * kFaceKinds + kind) return false;
            if (plain && FaceKey(size, static_cast<int>(kStyles.size()) - 1, false) >= FaceKey(size, -1, true)) return false;
            if (plain && FaceKey(size, -1, true) >= FaceKey(size + 1, -1, false)) return false;
        }
    }
    return true;
}
static_assert(FaceKeysApart(), "every style and the plain family, at every size, has a face of its own");

struct Face {
    int size = 0;
    int style = -1; // kStyles, or -1 the text colour's fill and a black outline
    bool plain = false;
    float scale = 1.0f;
    Rml::FontMetrics metrics{};
};

class Engine final : public Rml::FontEngineInterface {
public:
    bool LoadFontFace(const Rml::String&, int, bool, Rml::Style::FontWeight) override { return true; }
    bool LoadFontFace(const Rml::String&, int, const Rml::String&, Rml::Style::FontStyle, Rml::Style::FontWeight, bool) override {
        return true;
    }
    bool LoadFontFace(Rml::Span<const Rml::byte>, int, const Rml::String&, Rml::Style::FontStyle, Rml::Style::FontWeight, bool) override {
        return true;
    }

    Rml::FontFaceHandle GetFontFaceHandle(const Rml::String& family, Rml::Style::FontStyle, Rml::Style::FontWeight, int size) override {
        fonts_.Load();
        const Brfnt* main = fonts_.Main();
        if (main == nullptr || size <= 0) {
            return 0;
        }
        const bool plain = family == "kartplain" || family == "KartPlain";
        const int style = StyleOf(family);
        auto& face = faces_[FaceKey(size, style, plain)];
        if (!face) {
            face = std::make_unique<Face>();
            face->size = size;
            face->style = style;
            face->plain = plain;
            face->scale = static_cast<float>(size) / static_cast<float>(main->cellH);
            const float s = face->scale;
            face->metrics.size = size;
            face->metrics.ascent = static_cast<float>(main->baseline) * s;
            face->metrics.descent = static_cast<float>(main->cellH - main->baseline) * s;
            face->metrics.line_spacing = static_cast<float>(main->lineFeed) * s;
            face->metrics.x_height = static_cast<float>(main->baseline) * 0.55f * s;
            face->metrics.underline_position = 2.0f * s;
            face->metrics.underline_thickness = std::max(1.0f, 2.0f * s);
            face->metrics.has_ellipsis = false;
        }
        return reinterpret_cast<Rml::FontFaceHandle>(face.get());
    }

    Rml::FontEffectsHandle PrepareFontEffects(Rml::FontFaceHandle, const Rml::FontEffectList&) override { return 0; }

    const Rml::FontMetrics& GetFontMetrics(Rml::FontFaceHandle handle) override {
        static const Rml::FontMetrics none{};
        return handle != 0 ? reinterpret_cast<Face*>(handle)->metrics : none;
    }

    int GetStringWidth(Rml::FontFaceHandle handle, Rml::StringView string, const Rml::TextShapingContext& shaping,
                       Rml::Character) override {
        if (handle == 0) return 0;
        const Face& face = *reinterpret_cast<Face*>(handle);
        float x = 0.0f;
        for (auto it = Rml::StringIteratorU8(string); it; ++it) {
            const auto [fi, g] = fonts_.Find(static_cast<char32_t>(*it));
            x += Advance(fi, g) * face.scale + shaping.letter_spacing;
        }
        return static_cast<int>(std::lround(x));
    }

    int GenerateString(Rml::RenderManager& render, Rml::FontFaceHandle handle, Rml::FontEffectsHandle, Rml::StringView string,
                       Rml::Vector2f position, Rml::ColourbPremultiplied colour, float opacity, const Rml::TextShapingContext& shaping,
                       Rml::TexturedMeshList& meshes) override {
        if (handle == 0) return 0;
        const Face& face = *reinterpret_cast<Face*>(handle);
        const Rml::ColourbPremultiplied tint = colour.ToNonPremultiplied().ToPremultiplied(opacity);
        // A style's colours, faded by the text colour's alpha.
        const Style* style = face.style >= 0 ? &kStyles[static_cast<size_t>(face.style)] : nullptr;
        const float fade = opacity * static_cast<float>(colour.ToNonPremultiplied().alpha) / 255.0f;
        auto styled = [fade](Rml::Colourb c) {
            c.alpha = 255;
            return c.ToPremultiplied(fade);
        };
        // One mesh per sheet in use (a style: one per sheet and layer, the outlines' first).
        std::map<std::tuple<uint32_t, uint32_t, int>, size_t> meshFor;
        Rml::TexturedMeshList fills;
        // The atlas scale for this size (1: the sheets as they are).
        const int fine = std::clamp(static_cast<int>(std::ceil(face.scale - 0.2f)), 1, 4);
        float x = position.x;
        for (auto it = Rml::StringIteratorU8(string); it; ++it) {
            const auto [fi, g] = fonts_.Find(static_cast<char32_t>(*it));
            Brfnt* f = fonts_.list[fi].get();
            if (f != nullptr && f->ok && f->cols > 0 && f->rows > 0) {
                const int perSheet = f->cols * f->rows;
                const uint32_t sheet = g / perSheet, cell = g % perSheet;
                const int cx = static_cast<int>(cell % f->cols) * (f->cellW + 1), cy = static_cast<int>(cell / f->cols) * (f->cellH + 1);
                const Width w = g < f->widths.size() ? f->widths[g] : Width{};
                if (sheet < f->sheets.size() && w.glyph > 0) {
                    // The glyph's cell, from its left edge for its width, with the cell's baseline on ours.
                    const float s = face.scale;
                    const Rml::Vector2f origin(x + static_cast<float>(w.left) * s, position.y - static_cast<float>(f->baseline) * s);
                    const Rml::Vector2f size(static_cast<float>(w.glyph) * s, static_cast<float>(f->cellH) * s);
                    const float sw = static_cast<float>(f->sheetW), sh = static_cast<float>(f->sheetH);
                    Rml::Vector2f uv0(cx / sw, cy / sh), uv1((cx + w.glyph) / sw, (cy + f->cellH) / sh);
                    uint32_t texture = sheet;
                    std::string hiName;
                    if (fine >= 2) {
                        const std::array<int, 3> where = HiGlyph(*f, fine, g, sheet, cx, cy, w.glyph);
                        constexpr float p = static_cast<float>(kHiPage);
                        uv0 = Rml::Vector2f(static_cast<float>(where[1]) / p, static_cast<float>(where[2]) / p);
                        uv1 = Rml::Vector2f(static_cast<float>(where[1] + w.glyph * fine) / p, static_cast<float>(where[2] + f->cellH * fine) / p);
                        texture = 1000u + static_cast<uint32_t>(fine) * 100u + static_cast<uint32_t>(where[0]);
                        hiName = "h" + std::to_string(fine) + "." + std::to_string(where[0]);
                    }
                    // layer 0: the plain text (or a style's outline), 1: a style's fill
                    for (int layer = style != nullptr && style->outline.alpha == 0 ? 1 : 0; layer < (style != nullptr ? 2 : 1); ++layer) {
                        Rml::TexturedMeshList& list = layer == 0 ? meshes : fills;
                        const auto key = std::make_tuple(fi, texture, layer);
                        auto found = meshFor.find(key);
                        if (found == meshFor.end()) {
                            const char* kind = style != nullptr ? (layer == 0 ? "/p" : "/f") : face.plain ? "/p" : "/";
                            Rml::TexturedMesh m;
                            m.texture = render.LoadTexture("gamefont://" + std::to_string(fi) + kind + (hiName.empty() ? std::to_string(sheet) : hiName));
                            list.push_back(std::move(m));
                            found = meshFor.emplace(key, list.size() - 1).first;
                        }
                        Rml::Mesh& mesh = list[found->second].mesh;
                        const size_t first = mesh.vertices.size();
                        const Rml::ColourbPremultiplied c = style == nullptr ? tint : styled(layer == 0 ? style->outline : style->top);
                        Rml::MeshUtilities::GenerateQuad(mesh, origin, size, c, uv0, uv1);
                        if (style != nullptr && layer == 1) {
                            // the fill's gradient: the quad's bottom corners (GenerateQuad: top-left, top-right,
                            // bottom-right, bottom-left) in the bottom colour
                            mesh.vertices[first + 2].colour = mesh.vertices[first + 3].colour = styled(style->bottom);
                        }
                    }
                }
            }
            x += Advance(fi, g) * face.scale + shaping.letter_spacing;
        }
        for (Rml::TexturedMesh& m : fills) {
            meshes.push_back(std::move(m));
        }
        // New glyphs on a page already loaded: its texels again (uploaded at the next draw).
        if (fine >= 2) {
            for (uint32_t fi = 0; fi < fonts_.list.size(); ++fi) {
                if (!fonts_.list[fi]) continue;
                HiAtlas& atlas = fonts_.list[fi]->hi[static_cast<size_t>(fine)];
                for (size_t pi = 0; pi < atlas.pages.size(); ++pi) {
                    HiPage& page = atlas.pages[pi];
                    if (!page.dirty) continue;
                    page.dirty = false;
                    for (int l = 0; l < 3; ++l) {
                        const std::string name = "gamefont://" + std::to_string(fi) + (l == 1 ? "/p" : l == 2 ? "/f" : "/") + "h" +
                                                 std::to_string(fine) + "." + std::to_string(pi);
                        (void)aurora::rmlui::update_runtime_texture(
                            name, aurora::rmlui::RuntimeTexture{.width = kHiPage,
                                                                .height = kHiPage,
                                                                .rgba8 = std::span<const std::byte>(
                                                                    reinterpret_cast<const std::byte*>(page.layer[static_cast<size_t>(l)].data()),
                                                                    page.layer[static_cast<size_t>(l)].size()),
                                                                .premultipliedAlpha = true});
                    }
                }
            }
        }
        return static_cast<int>(std::lround(x - position.x));
    }

    int GetVersion(Rml::FontFaceHandle) override { return 1; }
    void Preload() { fonts_.Load(); }
    Fonts& GameFonts() {
        fonts_.Load();
        return fonts_;
    }
    void ReleaseFontResources() override {}

    float Feet() const {
        const Brfnt* f = fonts_.Main();
        return f == nullptr || f->cellH == 0 ? 0.0f : static_cast<float>(f->baseline) / static_cast<float>(f->cellH) - 0.5f;
    }
    float ClearRoom(char32_t c, bool after) {
        const Brfnt* main = fonts_.Main();
        if (main == nullptr || main->cellH == 0) return 0.0f;
        if (const auto it = clear_.find(c); it != clear_.end()) return after ? it->second.second : it->second.first;
        std::pair<float, float> room{0.0f, 0.0f};
        const auto [fi, g] = fonts_.Find(c);
        const Brfnt* f = fonts_.list[fi].get();
        if (f != nullptr && f->ok && f->cols > 0 && f->rows > 0 && g < f->widths.size() && size_t(g / (f->cols * f->rows)) < f->sheets.size()) {
            const Width w = f->widths[g];
            const int cell = g % (f->cols * f->rows), cx = cell % f->cols * (f->cellW + 1), cy = cell / f->cols * (f->cellH + 1);
            const std::vector<uint8_t>& sheet = f->sheets[g / (f->cols * f->rows)];
            int first = w.glyph, last = -1;
            for (int y = 0; y < f->cellH; ++y) {
                for (int x = 0; x < w.glyph; ++x) {
                    if (sheet[(size_t(cy + y) * f->sheetW + cx + x) * 4 + 3] >= 128) first = std::min(first, x), last = std::max(last, x);
                }
            }
            if (last >= first) room = {static_cast<float>(w.left + first) / main->cellH, static_cast<float>(w.advance - w.left - last - 1) / main->cellH};
        }
        clear_[c] = room;
        return after ? room.second : room.first;
    }

private:
    float Advance(uint32_t fi, uint16_t g) const {
        const Brfnt* f = fonts_.list[fi].get();
        return f != nullptr && g < f->widths.size() ? static_cast<float>(f->widths[g].advance) : 0.0f;
    }

    Fonts fonts_;
    std::map<int, std::unique_ptr<Face>> faces_;
    std::map<char32_t, std::pair<float, float>> clear_; // (ClearRoom's)
};

Engine g_engine;
// Handed to aurora before it starts RmlUi (main runs after static initialisers); nothing loads until a page asks.
const bool g_registered = (aurora::rmlui::set_font_engine(&g_engine), true);

} // namespace
bool Registered() {
    g_engine.Preload(); // (the fonts and the button pictures' textures, before the page asks for them)
    return g_registered;
}

// How far below a line's middle its letters stand, as a share of their size (RmlUi centres a font's cell on the line).
float Feet() { return g_engine.Feet(); }
// The clear room before a letter's ink, or after it, as a share of the size.
float ClearRoom(char c, bool after) { return g_engine.ClearRoom(static_cast<unsigned char>(c), after); }

// The game's text drawn into a picture (the P-tags the game's own connect boxes and reconnect window show,
// front_end_page.cpp FrontEndDrawPlayerTag): per pixel of w x h, its coverage and its fill (0-1, the fill
// premultiplied by the coverage: the rest of the coverage is the outline), the ink inkH pixels tall, centred.
// Each pixel is 4 x 4 bilinear samples of the sheets. False when the fonts aren't read.
bool RasterText(std::string_view text, float inkH, int w, int h, std::vector<float>& cover, std::vector<float>& fill) {
    const Fonts& fonts = g_engine.GameFonts();
    struct Quad {
        const Brfnt* f;
        uint32_t sheet;
        int cx, cy, gw;
        float x; // the cell's left edge, baseline at y 0 (texels)
    };
    std::vector<Quad> quads;
    float pen = 0.0f;
    for (const char c : text) {
        const auto [fi, g] = fonts.Find(static_cast<unsigned char>(c));
        const Brfnt* f = fonts.list[fi].get();
        if (f == nullptr || !f->ok || f->cols == 0 || f->rows == 0) return false;
        const int perSheet = f->cols * f->rows;
        const Width wd = g < f->widths.size() ? f->widths[g] : Width{};
        const uint32_t cell = g % perSheet;
        if (g / perSheet < f->sheets.size() && wd.glyph > 0) {
            quads.push_back({f, static_cast<uint32_t>(g / perSheet), static_cast<int>(cell % f->cols) * (f->cellW + 1),
                             static_cast<int>(cell / f->cols) * (f->cellH + 1), wd.glyph, pen + wd.left});
        }
        pen += wd.advance;
    }
    if (quads.empty()) return false;
    auto texel = [](const Quad& q, int x, int y, int c) -> float {
        if (x < 0 || y < 0 || x >= q.gw || y >= q.f->cellH) return 0.0f;
        return q.f->sheets[q.sheet][(size_t(q.cy + y) * q.f->sheetW + q.cx + x) * 4 + c] / 255.0f;
    };
    // The ink's box (texels, baseline at 0).
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (const Quad& q : quads) {
        for (int y = 0; y < q.f->cellH; ++y) {
            for (int x = 0; x < q.gw; ++x) {
                if (texel(q, x, y, 3) > 0.1f) {
                    x0 = std::min(x0, q.x + x);
                    x1 = std::max(x1, q.x + x + 1);
                    y0 = std::min(y0, static_cast<float>(y - q.f->baseline));
                    y1 = std::max(y1, static_cast<float>(y + 1 - q.f->baseline));
                }
            }
        }
    }
    if (x1 <= x0 || y1 <= y0) return false;
    const float s = inkH / (y1 - y0); // output pixels a texel
    const float ox = (static_cast<float>(w) - (x1 - x0) * s) / 2.0f, oy = (static_cast<float>(h) - (y1 - y0) * s) / 2.0f;
    cover.assign(size_t(w) * h, 0.0f);
    fill.assign(size_t(w) * h, 0.0f);
    for (int py = 0; py < h; ++py) {
        for (int px = 0; px < w; ++px) {
            float sa = 0.0f, sf = 0.0f;
            for (int k = 0; k < 16; ++k) {
                const float tx = x0 + (px + (k % 4 + 0.5f) / 4.0f - ox) / s, ty = y0 + (py + (k / 4 + 0.5f) / 4.0f - oy) / s;
                float a = 0.0f, fl = 0.0f;
                for (const Quad& q : quads) {
                    const float gx = tx - q.x - 0.5f, gy = ty + q.f->baseline - 0.5f;
                    if (gx < -1.0f || gy < -1.0f || gx > q.gw || gy > q.f->cellH) continue;
                    const int ix = static_cast<int>(std::floor(gx)), iy = static_cast<int>(std::floor(gy));
                    const float fx = gx - ix, fy = gy - iy;
                    auto bil = [&](int c) {
                        return (texel(q, ix, iy, c) * (1 - fx) + texel(q, ix + 1, iy, c) * fx) * (1 - fy) +
                               (texel(q, ix, iy + 1, c) * (1 - fx) + texel(q, ix + 1, iy + 1, c) * fx) * fy;
                    };
                    const float qa = bil(3), qf = bil(0);
                    fl = qf + fl * (1 - qa);
                    a = qa + a * (1 - qa);
                }
                sa += a;
                sf += fl;
            }
            cover[size_t(py) * w + px] = sa / 16.0f;
            fill[size_t(py) * w + px] = sf / 16.0f;
        }
    }
    return true;
}
} // namespace front_end_font
#endif
