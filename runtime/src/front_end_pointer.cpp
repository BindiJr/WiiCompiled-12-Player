// Our own front end: the players' pointers, drawn (doc 112). The game's Wii Remote pointer (Scene/UI/MenuMulti.szs
// dpd_pointer/, pointing_cursor.brlyt): the pin with its player's colour, its shadow, the plate on it and the trail of
// 15 glows. One element draws all 12 from one texture (built here from the game's own pictures), so a moving pointer
// costs no layout.
//   - The pin (tt_i_cursor_tongari): the layout's material runs white (the picture's black) to the player's colour (its
//     white). Players 1-4 the game's yellow, blue, red and green; 5-12 their colour everywhere else, the same way.
//   - The plate (tt_i_cursor_nakami): the game's shows which of the 4 Wii Remotes it is by its lights; 12 players don't
//     fit 4 lights, so everyone's says P1-P12 as their tag does, in the plate's own white edge, dark line and colour.
//   - Sizes and places: the layout's, at kScale (the game's pointer is made for 4 players' big boxes; Join's 12 boxes
//     are the game's window at about half size too).
#include "front_end_pointer.h"

#ifdef AURORA_ENABLE_RMLUI
#include <aurora/rmlui.hpp>
#include <RmlUi/Core.h>
#include <RmlUi/Core/ElementInstancer.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/RenderManager.h>
#include <SDL3/SDL_timer.h>

#include "runtime_log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace front_end_art {
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path); // front_end_art.cpp
}
namespace front_end_font {
bool RasterText(std::string_view text, float inkH, int w, int h, std::vector<float>& cover, std::vector<float>& fill);
}

namespace front_end_pointer {
namespace {
// The pin's colours (pointing_cursor_{yellow,blue,red,green}_cursor.brlan; 5-12 as front_end_page.cpp kColours) and
// the plate's (the tags').
constexpr uint8_t kPin[12][3] = {{230, 220, 0},  {50, 122, 255}, {220, 0, 0},   {0, 220, 0},    {150, 70, 255},  {255, 130, 0},
                                 {0, 190, 160}, {255, 80, 170}, {150, 90, 40}, {170, 240, 30}, {235, 235, 240}, {110, 110, 125}};
constexpr uint8_t kPlate[12][3] = {{240, 200, 0}, {20, 130, 240}, {225, 30, 30}, {40, 190, 70},  {150, 70, 255},  {255, 130, 0},
                                   {0, 190, 160}, {255, 80, 170}, {150, 90, 40}, {170, 240, 30}, {235, 235, 240}, {110, 110, 125}};
constexpr float kScale = 0.65f;
constexpr float kUnit = 1080.0f / 456.0f * kScale; // dp a layout unit
constexpr float kPlateW = 72.0f, kPlateH = 36.0f;  // dp
constexpr float kTrailAlpha[front_end::kPointerTrail] = {40, 37, 34, 31, 28, 25, 23, 21, 19, 17, 15, 13, 11, 9, 7};

// The texture: a cell a player (the pin over their plate), then the glow.
constexpr int kArt = 80, kCell = 96, kPad = 8, kPlateTexW = 120, kPlateTexH = 60;
constexpr int kAtlasW = 13 * 128, kAtlasH = 192;
constexpr int PinX(uint32_t p) { return static_cast<int>(p) * 128 + kPad; }
constexpr int PlateY = kCell + kPad;

// An 80x80 texture's texels: I8 (format 1, 8x4 blocks) or IA8 (format 3, 4x4 blocks, alpha then intensity).
bool Decode(const char* name, std::vector<uint8_t>& intensity, std::vector<uint8_t>& alpha) {
    const std::vector<uint8_t> d = front_end_art::ReadFile("/Scene/UI/MenuMulti.szs", std::string("dpd_pointer/timg/") + name);
    const auto u32 = [&](size_t o) { return o + 4 <= d.size() ? uint32_t(d[o]) << 24 | uint32_t(d[o + 1]) << 16 | uint32_t(d[o + 2]) << 8 | d[o + 3] : 0u; };
    const size_t image = u32(u32(8)); // the first image's header: height, width (u16 each), format, data
    const uint32_t size = u32(image), format = u32(image + 4), data = u32(image + 8);
    const uint32_t bytes = format == 1 ? 1u : 2u;
    if (size != (uint32_t(kArt) << 16 | kArt) || (format != 1 && format != 3) || data + size_t(kArt) * kArt * bytes > d.size()) {
        RT_LOGF("front-end", "front end: pointers: %s not read%c", name, 10);
        return false;
    }
    intensity.assign(size_t(kArt) * kArt, 0);
    alpha.assign(size_t(kArt) * kArt, 0);
    const int bw = format == 1 ? 8 : 4;
    size_t o = data;
    for (int by = 0; by < kArt; by += 4) {
        for (int bx = 0; bx < kArt; bx += bw) {
            for (int k = 0; k < bw * 4; ++k, o += bytes) {
                const size_t at = size_t(by + k / bw) * kArt + bx + k % bw;
                alpha[at] = d[o];
                intensity[at] = d[o + bytes - 1];
            }
        }
    }
    return true;
}

std::vector<std::byte> g_atlas;
void Put(int x, int y, float r, float g, float b, float a) { // (straight colour 0-255, alpha 0-1; kept premultiplied)
    if (x < 0 || y < 0 || x >= kAtlasW || y >= kAtlasH) return;
    std::byte* o = &g_atlas[(size_t(y) * kAtlasW + x) * 4];
    const auto to = [](float v) { return static_cast<std::byte>(static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f)); };
    o[0] = to(r * a);
    o[1] = to(g * a);
    o[2] = to(b * a);
    o[3] = to(a * 255.0f);
}
void BuildAtlas() {
    g_atlas.assign(size_t(kAtlasW) * kAtlasH * 4, std::byte{0});
    std::vector<uint8_t> level, alpha;
    if (Decode("tt_i_cursor_tongari.tpl", level, alpha)) {
        for (uint32_t p = 0; p < front_end::kPointers; ++p) {
            for (int y = 0; y < kArt; ++y) {
                for (int x = 0; x < kArt; ++x) {
                    const size_t at = size_t(y) * kArt + x;
                    const float t = level[at] / 255.0f;
                    float c[3];
                    for (int i = 0; i < 3; ++i) c[i] = 255.0f + (kPin[p][i] - 255.0f) * t;
                    Put(PinX(p) + x, kPad + y, c[0], c[1], c[2], alpha[at] / 255.0f);
                }
            }
        }
    }
    if (Decode("cursor0.tpl", level, alpha)) {
        for (int y = 0; y < kArt; ++y) {
            for (int x = 0; x < kArt; ++x) Put(PinX(12) + x, kPad + y, 255, 255, 255, level[size_t(y) * kArt + x] / 255.0f);
        }
    }
    for (uint32_t p = 0; p < front_end::kPointers; ++p) {
        std::vector<float> cover, fill;
        if (!front_end_font::RasterText("P" + std::to_string(p + 1), 34.0f, kPlateTexW, kPlateTexH, cover, fill)) {
            cover.assign(size_t(kPlateTexW) * kPlateTexH, 0.0f);
            fill = cover;
        }
        for (int y = 0; y < kPlateTexH; ++y) {
            for (int x = 0; x < kPlateTexW; ++x) {
                constexpr float r = 9.0f;
                const float qx = std::fabs(x + 0.5f - kPlateTexW / 2.0f) - (kPlateTexW / 2.0f - r), qy = std::fabs(y + 0.5f - kPlateTexH / 2.0f) - (kPlateTexH / 2.0f - r);
                const float d = std::hypot(std::max(qx, 0.0f), std::max(qy, 0.0f)) + std::min(std::max(qx, qy), 0.0f) - r;
                const float box = std::clamp(0.5f - d, 0.0f, 1.0f), dark = std::clamp(0.5f - (d + 4.0f), 0.0f, 1.0f), in = std::clamp(0.5f - (d + 8.0f), 0.0f, 1.0f);
                const size_t at = size_t(y) * kPlateTexW + x;
                float c[3];
                for (int i = 0; i < 3; ++i) {
                    c[i] = 255.0f * (1 - dark) + dark * (kPlate[p][i] * in + 16.0f * (1 - in));
                    c[i] = c[i] * (1 - cover[at]) + 255.0f * fill[at] + 16.0f * (cover[at] - fill[at]);
                }
                Put(PinX(p) - 4 + x, PlateY + y, c[0], c[1], c[2], box);
            }
        }
    }
}

class PointersElement final : public Rml::Element {
public:
    explicit PointersElement(const Rml::String& tag) : Rml::Element(tag) {}

protected:
    void OnRender() override {
        Rml::RenderManager* manager = GetRenderManager();
        if (manager == nullptr) return;
        Rml::Mesh mesh;
        const float dp = aurora::rmlui::get_ui_scale() > 0.0f ? aurora::rmlui::get_ui_scale() : 1.0f;
        // A quad in dp, the texture's rectangle in texels, the colour (premultiplied) at its top and bottom.
        const auto quad = [&](float x, float y, float w, float h, int tx, int ty, int tw, int th, Rml::ColourbPremultiplied top, Rml::ColourbPremultiplied bottom) {
            const int base = static_cast<int>(mesh.vertices.size());
            for (int k = 0; k < 4; ++k) {
                const float u = static_cast<float>(k % 2), v = static_cast<float>(k / 2);
                Rml::Vertex vertex;
                vertex.position = {(x + u * w) * dp, (y + v * h) * dp};
                vertex.colour = k < 2 ? top : bottom;
                vertex.tex_coord = {(tx + u * tw) / kAtlasW, (ty + v * th) / kAtlasH};
                mesh.vertices.push_back(vertex);
            }
            for (int i : {0, 1, 2, 2, 1, 3}) mesh.indices.push_back(base + i);
        };
        // (pointing_cursor_loop: 29 frames, the pin's alpha 255 to 180 and round.)
        const float frame = std::fmod(static_cast<float>(SDL_GetTicks() % 1000000) * 0.06f, 29.0f);
        const float wave = 0.5f - 0.5f * std::cos(frame / 29.0f * 6.2831853f);
        const uint8_t pin = static_cast<uint8_t>(255.0f - 75.0f * wave);
        for (uint32_t k = front_end::kPointers; k-- > 0;) { // (player 1 on top)
            const front_end::PointerView view = front_end::PointerOf(k);
            if (!view.shown) continue;
            for (uint32_t i = front_end::kPointerTrail; i-- > 0;) {
                const float s = 64.0f * kUnit, a = kTrailAlpha[i] / 255.0f;
                const Rml::ColourbPremultiplied c(static_cast<uint8_t>(kPin[k][0] * a), static_cast<uint8_t>(kPin[k][1] * a),
                                                  static_cast<uint8_t>(kPin[k][2] * a), static_cast<uint8_t>(kTrailAlpha[i]));
                quad(view.trail[i][0] - s / 2, view.trail[i][1], s, s, PinX(12), kPad, kArt, kArt, c, c);
            }
            const float n = 0.9f * kUnit, y = n * 1.1f; // point_null_1, yajirushi
            quad(view.x - 32 * n, view.y + 3 * n, 64 * n, 64 * n, PinX(k), kPad, kArt, kArt, {0, 0, 0, 0}, {0, 0, 0, 128});
            quad(view.x - 32 * y, view.y - 6.22f * y, 64 * y, 64 * y, PinX(k), kPad, kArt, kArt, {pin, pin, pin, pin}, {pin, pin, pin, pin});
            quad(view.x - kPlateW / 2, view.y + 38 * y - kPlateH / 2, kPlateW, kPlateH, PinX(k) - 4, PlateY, kPlateTexW, kPlateTexH,
                 {255, 255, 255, 255}, {255, 255, 255, 255});
        }
        if (mesh.vertices.empty()) return;
        if (!m_texture) m_texture = manager->LoadTexture("fepointer://pointers");
        m_geometry = manager->MakeGeometry(std::move(mesh));
        m_geometry.Render(GetAbsoluteOffset(Rml::BoxArea::Border), m_texture);
    }

private:
    Rml::Geometry m_geometry;
    Rml::Texture m_texture;
};
} // namespace

void Register() {
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    static Rml::ElementInstancerGeneric<PointersElement> s_instancer;
    Rml::Factory::RegisterElementInstancer("pointers", &s_instancer);
    aurora::rmlui::register_texture_provider("fepointer", [](std::string_view) -> std::optional<aurora::rmlui::RuntimeTexture> {
        if (g_atlas.empty()) BuildAtlas();
        return aurora::rmlui::RuntimeTexture{.width = kAtlasW, .height = kAtlasH, .rgba8 = std::span<const std::byte>(g_atlas),
                                             .premultipliedAlpha = true, .generateMipmaps = true};
    });
}
} // namespace front_end_pointer
#endif
