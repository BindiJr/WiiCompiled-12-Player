// Part of eight_view_mode.cpp: the cup twist's coin stack over each screen's count, Coin Runners' own coins.
// Included once from cup_twist_hud.part.h (above its count code), so it is compiled in eight_view_mode.cpp. Not a
// standalone header. docs/8-player/114 section 7.4.
//
// A VS race has no coin manager, so the game's stack (USA 0x808841F0) can't be built. Instead the stack is drawn the
// way that object draws it, once, into one picture, and each screen's count gets a picture pane showing it:
//   - The model: "pile_coin" from coin.brres, read from the player's own disc at run time (Coin Runners' arena archive,
//     nothing of the game's in the repo): one flat cylinder (radius 71.6, 15.9 thick) whose rim texture shows one coin;
//     the game's stack is that cylinder scaled up by the count (rim tiled once per coin).
//   - The game's numbers, read from its stack in Coin Runners (Dec 23, coin_matrix.part.h's probe, 4 and 8 screens):
//     the HUD's 3D layer is orthographic (view = world moved in z), the model turned 17.19 degrees about x (cos 0.9553,
//     sin 0.2955), scaled 0.25 across and 0.32 per coin at 4 screens; its centre at the HUD's point + (0, 1.1446 +
//     2.4456 per coin), the point being the count's root + (1, 30), the root at scale 1.3. So, in the count's root
//     units: 0.1923 across, 0.2462 per coin, centre (0.77, 23.08 + 0.8805 + 1.8812 per coin).
//   - The materials, from the file (MDL0 v11): unlit (lighting off, material colour white), stage 0 the face or rim
//     texture, stage 1 adds half of "metal_4" (a sphere map), looked up from the view-space normal by the material's
//     environment matrix and its Maya-style SRT. The sphere map is read with (0.5 nx + 0.5, 0.5 - 0.5 nz): of the
//     ways to read it, the one that gives the game's own face colour (255, 239, 96 against the game's 255, 250, 100;
//     the others were 40-160 off).
//   - The picture: rendered 4x supersampled at the window's size, once per game, into one RGBA8 texture (the five
//     stacks one above the other) on the system heap.
//   - Each count's pane: a copy of the place's "position" picture (its material passes the texture and vertex colours
//     through), made with the layouts' own allocator (nw4r::lyt::Layout::mspAllocator) and appended to the count's
//     root, so it moves, scales, fades and pauses with the count and is freed with the layout; its texture is ours and
//     its texture coordinates pick the stack for the count. Hidden at 0. (Appended to the count's "race_null", which
//     the twist moves the count by; it sits at the root's origin in Coin Runners, so the game's numbers hold.)
//     MainLayout::Draw draws its pane managers' list, not the pane tree, so the copy is also given a
//     PicturePaneManager entry at the end of the count layout's list.
// MKW_CUP_TWIST_STACK=0: no stack (the count alone). 2: the stack see-through (for comparison pictures: the game's own
// coins are solid), by the mean of the count's fill (twist_digits::kFillAlpha: 0.62).
namespace front_end_art {
std::vector<uint8_t> ReadFile(const std::string& archive, std::string_view path); // front_end_art.cpp
bool ReadPicture(const std::string& archive, std::string_view path, uint32_t& w, uint32_t& h, std::vector<uint8_t>& rgba);
}

namespace {
namespace twist_coins {

using Bytes = std::vector<uint8_t>;

bool On() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_STACK");
        return v == nullptr || v[0] != '0';
    }();
    return on;
}

uint8_t StackAlpha() {
    static const uint8_t a = [] {
        const char* v = EnvSwitches::Get("MKW_CUP_TWIST_STACK");
        return static_cast<uint8_t>(v != nullptr && v[0] == '2' ? 159 : 255);
    }();
    return a;
}

uint32_t Be32(const Bytes& b, size_t at) {
    return at + 4 <= b.size() ? (uint32_t(b[at]) << 24 | uint32_t(b[at + 1]) << 16 | uint32_t(b[at + 2]) << 8 | b[at + 3]) : 0u;
}
uint16_t Be16(const Bytes& b, size_t at) { return at + 2 <= b.size() ? static_cast<uint16_t>(b[at] << 8 | b[at + 1]) : 0u; }
int32_t BeS32(const Bytes& b, size_t at) { return static_cast<int32_t>(Be32(b, at)); }
float BeF(const Bytes& b, size_t at) {
    const uint32_t u = Be32(b, at);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

// A BRRES index group at `o`: (name, offset of its data).
std::vector<std::pair<std::string, size_t>> Group(const Bytes& d, size_t o) {
    std::vector<std::pair<std::string, size_t>> out;
    const uint32_t n = Be32(d, o + 4);
    for (uint32_t i = 1; i <= n && i < 256; ++i) {
        const size_t e = o + 8 + size_t(i) * 16;
        const uint32_t nameOff = Be32(d, e + 8), dataOff = Be32(d, e + 12);
        std::string name;
        for (size_t c = o + nameOff; nameOff != 0 && c < d.size() && d[c] != 0 && name.size() < 64; ++c) name.push_back(static_cast<char>(d[c]));
        out.emplace_back(name, o + dataOff);
    }
    return out;
}
size_t Find(const std::vector<std::pair<std::string, size_t>>& g, const char* name) {
    for (const auto& [n, o] : g) {
        if (n == name) return o;
    }
    return 0;
}

struct V3 {
    float x = 0, y = 0, z = 0;
};
struct Vtx {
    V3 p, n;
    float u = 0, v = 0;
};
struct Srt {
    float sx = 1, sy = 1, r = 0, tx = 0, ty = 0;
};
struct Part {
    std::vector<std::array<Vtx, 3>> tris;
    Srt env;          // the sphere map's SRT (the material's second texture)
    bool rim = false; // the side: its texture shows one coin, tiled once per coin
};
struct Rgba {
    uint32_t w = 0, h = 0;
    std::vector<float> px; // straight RGBA, 0..1
};
struct Model {
    std::vector<Part> parts;
    Rgba face, metal;
};

// A TEX0's first level: CMPR or I8 (what coin.brres holds).
std::optional<Rgba> Texture(const Bytes& d, size_t o) {
    if (Be32(d, o) != 0x54455830u) return std::nullopt; // 'TEX0'
    const size_t data = o + Be32(d, o + 0x10);
    const uint32_t w = Be16(d, o + 0x1C), h = Be16(d, o + 0x1E), fmt = Be32(d, o + 0x20);
    if (w == 0 || h == 0 || w > 1024 || h > 1024) return std::nullopt;
    Rgba t{w, h, std::vector<float>(size_t(w) * h * 4, 0.0f)};
    const auto put = [&](uint32_t x, uint32_t y, float r, float g, float b, float a) {
        if (x >= w || y >= h) return;
        float* q = &t.px[(size_t(y) * w + x) * 4];
        q[0] = r, q[1] = g, q[2] = b, q[3] = a;
    };
    size_t p = data;
    if (fmt == 1) { // I8: 8x4 blocks
        if (data + size_t((w + 7) / 8 * 8) * ((h + 3) / 4 * 4) > d.size()) return std::nullopt;
        for (uint32_t by = 0; by < h; by += 4)
            for (uint32_t bx = 0; bx < w; bx += 8)
                for (uint32_t i = 0; i < 32; ++i, ++p) {
                    const float v = d[p] / 255.0f;
                    put(bx + i % 8, by + i / 8, v, v, v, 1.0f);
                }
        return t;
    }
    if (fmt != 14) return std::nullopt; // CMPR: 8x8 blocks of four 4x4 DXT1
    if (data + size_t((w + 7) / 8 * 8) * ((h + 7) / 8 * 8) / 2 > d.size()) return std::nullopt;
    const auto c565 = [](uint16_t c, float out[3]) {
        out[0] = ((c >> 11) & 31) * 255 / 31 / 255.0f;
        out[1] = ((c >> 5) & 63) * 255 / 63 / 255.0f;
        out[2] = (c & 31) * 255 / 31 / 255.0f;
    };
    for (uint32_t by = 0; by < h; by += 8)
        for (uint32_t bx = 0; bx < w; bx += 8)
            for (uint32_t sub = 0; sub < 4; ++sub, p += 8) {
                const uint16_t c0 = Be16(d, p), c1 = Be16(d, p + 2);
                const uint32_t bits = Be32(d, p + 4);
                float pal[4][4];
                c565(c0, pal[0]);
                c565(c1, pal[1]);
                for (int k = 0; k < 3; ++k) {
                    if (c0 > c1) {
                        pal[2][k] = std::floor((2 * pal[0][k] * 255 + pal[1][k] * 255) / 3) / 255.0f;
                        pal[3][k] = std::floor((pal[0][k] * 255 + 2 * pal[1][k] * 255) / 3) / 255.0f;
                    } else {
                        pal[2][k] = std::floor((pal[0][k] * 255 + pal[1][k] * 255) / 2) / 255.0f;
                        pal[3][k] = 0.0f;
                    }
                }
                pal[0][3] = pal[1][3] = pal[2][3] = 1.0f;
                pal[3][3] = c0 > c1 ? 1.0f : 0.0f;
                const uint32_t sx = bx + (sub % 2) * 4, sy = by + (sub / 2) * 4;
                for (uint32_t i = 0; i < 16; ++i) {
                    const float* c = pal[(bits >> (30 - i * 2)) & 3];
                    put(sx + i % 4, sy + i / 4, c[0], c[1], c[2], c[3]);
                }
            }
    return t;
}

// One vertex array of an MDL0 (positions, normals or texture coordinates): its values as floats.
std::vector<std::array<float, 3>> Array(const Bytes& d, size_t go, int kind /*0 pos, 1 nrm, 2 uv*/) {
    std::vector<std::array<float, 3>> out;
    const uint32_t comp = Be32(d, go + 0x14), fmt = Be32(d, go + 0x18);
    const uint32_t div = d.size() > go + 0x1C ? d[go + 0x1C] : 0u, stride = d.size() > go + 0x1D ? d[go + 0x1D] : 0u;
    const uint32_t count = Be16(d, go + 0x1E);
    const uint32_t n = kind == 0 ? (comp == 1 ? 3u : 2u) : kind == 1 ? 3u : (comp == 1 ? 2u : 1u);
    const uint32_t size = fmt == 4 ? 4u : fmt >= 2 ? 2u : 1u;
    const size_t base = go + Be32(d, go + 8);
    if (fmt > 4 || stride < n * size || base + size_t(count) * stride > d.size()) return out;
    const float scale = fmt == 4 ? 1.0f : 1.0f / static_cast<float>(1u << std::min(div, 15u));
    for (uint32_t i = 0; i < count; ++i) {
        std::array<float, 3> v{};
        for (uint32_t k = 0; k < n; ++k) {
            const size_t at = base + size_t(i) * stride + k * size;
            float f = 0.0f;
            switch (fmt) {
            case 0: f = d[at]; break;
            case 1: f = static_cast<int8_t>(d[at]); break;
            case 2: f = Be16(d, at); break;
            case 3: f = static_cast<int16_t>(Be16(d, at)); break;
            default: f = BeF(d, at); break;
            }
            v[k] = fmt == 4 ? f : f * scale;
        }
        out.push_back(v);
    }
    return out;
}

// coin.brres's "pile_coin": its polygons as triangles, each with its material's sphere-map SRT, and its two textures.
std::optional<Model> LoadModel(const Bytes& d) {
    if (Be32(d, 0) != 0x62726573u) return std::nullopt; // 'bres'
    const size_t root = Be16(d, 12);
    const auto top = Group(d, root + 8);
    const size_t models = Find(top, "3DModels(NW4R)"), textures = Find(top, "Textures(NW4R)");
    if (models == 0 || textures == 0) return std::nullopt;
    const size_t mo = Find(Group(d, models), "pile_coin");
    const auto texs = Group(d, textures);
    const size_t faceTex = Find(texs, "pile_coin"), metalTex = Find(texs, "metal_4");
    if (mo == 0 || faceTex == 0 || metalTex == 0 || Be32(d, mo) != 0x4D444C30u || Be32(d, mo + 8) != 11) return std::nullopt;
    auto face = Texture(d, faceTex), metal = Texture(d, metalTex);
    if (!face || !metal) return std::nullopt;
    const auto section = [&](uint32_t i) { const int32_t o = BeS32(d, mo + 16 + 4 * i); return o > 0 ? Group(d, mo + o) : decltype(Group(d, 0)){}; };
    std::vector<std::vector<std::array<float, 3>>> pos, nrm, uv;
    for (const auto& [n, go] : section(2)) pos.push_back(Array(d, go, 0));
    for (const auto& [n, go] : section(3)) nrm.push_back(Array(d, go, 1));
    for (const auto& [n, go] : section(5)) uv.push_back(Array(d, go, 2));
    std::vector<Srt> envs;
    for (const auto& [n, m] : section(8)) {
        // Material: texture SRTs from +0x1B0 (scale x y, rotation, translation x y; 0x14 each); the second is the
        // sphere map's.
        Srt s;
        s.sx = BeF(d, m + 0x1C4), s.sy = BeF(d, m + 0x1C8), s.r = BeF(d, m + 0x1CC), s.tx = BeF(d, m + 0x1D0), s.ty = BeF(d, m + 0x1D4);
        envs.push_back(s);
    }
    Model model{{}, std::move(*face), std::move(*metal)};
    uint32_t index = 0;
    for (const auto& [n, po] : section(10)) {
        // Polygon: its arrays (+0x48 position, +0x4A normal, +0x50 texture 0), its vertex descriptor (+0x0C, +0x10:
        // each attribute 8-bit indexed) and its display list (+0x24 size, +0x2C offset from +0x24).
        const int32_t vi = static_cast<int16_t>(Be16(d, po + 0x48)), ni = static_cast<int16_t>(Be16(d, po + 0x4A)),
                      ti = static_cast<int16_t>(Be16(d, po + 0x50));
        const uint32_t vcdLo = Be32(d, po + 0x0C), vcdHi = Be32(d, po + 0x10);
        if (vi < 0 || ni < 0 || ti < 0 || size_t(vi) >= pos.size() || size_t(ni) >= nrm.size() || size_t(ti) >= uv.size() ||
            vcdLo != 0x1400u || vcdHi != 0x2u || index >= envs.size()) {
            return std::nullopt;
        }
        const auto& P = pos[vi];
        const auto& N = nrm[ni];
        const auto& T = uv[ti];
        const size_t start = po + 0x24 + Be32(d, po + 0x2C), end = start + Be32(d, po + 0x24);
        if (end > d.size()) return std::nullopt;
        Part part;
        part.env = envs[index];
        const auto vtx = [&](size_t at, Vtx& v) {
            const uint8_t a = d[at], b = d[at + 1], c = d[at + 2];
            if (a >= P.size() || b >= N.size() || c >= T.size()) return false;
            v.p = {P[a][0], P[a][1], P[a][2]};
            v.n = {N[b][0], N[b][1], N[b][2]};
            v.u = T[c][0], v.v = T[c][1];
            return true;
        };
        for (size_t o = start; o < end;) {
            const uint8_t op = d[o];
            if (op == 0) { ++o; continue; }
            if (op != 0x90 && op != 0x98 && op != 0xA0) break;
            const uint32_t count = Be16(d, o + 1);
            o += 3;
            if (o + size_t(count) * 3 > end) return std::nullopt;
            std::vector<Vtx> vs(count);
            for (uint32_t k = 0; k < count; ++k) {
                if (!vtx(o + k * 3, vs[k])) return std::nullopt;
            }
            o += size_t(count) * 3;
            for (uint32_t k = 0; k + 2 < count; k += op == 0x90 ? 3 : 1) {
                if (op == 0x90) part.tris.push_back({vs[k], vs[k + 1], vs[k + 2]});
                else if (op == 0x98) part.tris.push_back(k % 2 == 0 ? std::array<Vtx, 3>{vs[k], vs[k + 1], vs[k + 2]} : std::array<Vtx, 3>{vs[k + 1], vs[k], vs[k + 2]});
                else part.tris.push_back({vs[0], vs[k + 1], vs[k + 2]});
            }
        }
        // The side's normals lie flat (the faces' point up and down).
        part.rim = !part.tris.empty() && std::fabs(part.tris[0][0].n.y) < 0.5f;
        model.parts.push_back(std::move(part));
        ++index;
    }
    if (model.parts.empty()) return std::nullopt;
    return model;
}

// Bilinear, as the GPU reads it (repeat or clamp).
void Sample(const Rgba& t, float u, float v, bool repeat, float out[4]) {
    if (repeat) {
        u -= std::floor(u);
        v -= std::floor(v);
    } else {
        u = std::clamp(u, 0.0f, 1.0f);
        v = std::clamp(v, 0.0f, 1.0f);
    }
    const float x = u * t.w - 0.5f, y = v * t.h - 0.5f;
    const int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    const float fx = x - x0, fy = y - y0;
    const auto at = [&](int xx, int yy) {
        if (repeat) {
            xx = ((xx % int(t.w)) + int(t.w)) % int(t.w);
            yy = ((yy % int(t.h)) + int(t.h)) % int(t.h);
        } else {
            xx = std::clamp(xx, 0, int(t.w) - 1);
            yy = std::clamp(yy, 0, int(t.h) - 1);
        }
        return &t.px[(size_t(yy) * t.w + xx) * 4];
    };
    const float *a = at(x0, y0), *b = at(x0 + 1, y0), *c = at(x0, y0 + 1), *e = at(x0 + 1, y0 + 1);
    for (int k = 0; k < 4; ++k) out[k] = (a[k] * (1 - fx) + b[k] * fx) * (1 - fy) + (c[k] * (1 - fx) + e[k] * fx) * fy;
}
// A texture SRT in Maya's convention (v flipped; scale, then rotate, then move).
void Maya(const Srt& s, float& u, float& v) {
    const float r = s.r * 3.14159265f / 180.0f, vm = 1.0f - v;
    const float u2 = s.sx * (u * std::cos(r) - vm * std::sin(r)) - s.tx;
    const float v2 = s.sy * (u * std::sin(r) + vm * std::cos(r)) - s.ty;
    u = u2;
    v = 1.0f - v2;
}

constexpr float kTiltCos = 0.9553f, kTiltSin = 0.2955f;     // the stack's turn about x
constexpr float kScaleX = 0.25f / 1.3f, kScaleY = 0.32f / 1.3f; // per coin, in the count's root units
constexpr float kPointX = 1.0f / 1.3f, kPointY = 30.0f / 1.3f; // the HUD's point from the count's root
constexpr float kLift0 = 1.1446f / 1.3f, kLiftPerCoin = 2.4456f / 1.3f;
constexpr uint32_t kMaxCoins = 5;
constexpr uint32_t kSuper = 4;

// The stack of n coins as the game draws it: an image at `k` pixels per root unit, and where the model's centre
// falls in it (pixels from its top left).
struct Stack {
    Rgba img;
    float cx = 0, cy = 0;
};
Stack Render(const Model& m, uint32_t n, float k) {
    // World: turn(x) * scale(sx, sy * n, sx); orthographic, the camera looking down +z (nearer: smaller z).
    const float sx = kScaleX, sy = kScaleY * static_cast<float>(n);
    const auto world = [&](const V3& p) {
        const float x = p.x * sx, y = p.y * sy, z = p.z * sx;
        return V3{x, kTiltCos * y + kTiltSin * z, -kTiltSin * y + kTiltCos * z};
    };
    const auto normal = [&](const V3& q) { // inverse transpose of the same
        const float x = q.x / sx, y = q.y / sy, z = q.z / sx;
        V3 r{x, kTiltCos * y + kTiltSin * z, -kTiltSin * y + kTiltCos * z};
        const float l = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
        if (l > 0) r.x /= l, r.y /= l, r.z /= l;
        return r;
    };
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
    for (const Part& part : m.parts)
        for (const auto& t : part.tris)
            for (const Vtx& v : t) {
                const V3 w = world(v.p);
                x0 = std::min(x0, w.x), x1 = std::max(x1, w.x), y0 = std::min(y0, w.y), y1 = std::max(y1, w.y);
            }
    const float ks = k * kSuper;
    const uint32_t pad = kSuper * 2;
    const uint32_t W = static_cast<uint32_t>(std::ceil((x1 - x0) * ks)) + 2 * pad, H = static_cast<uint32_t>(std::ceil((y1 - y0) * ks)) + 2 * pad;
    std::vector<float> col(size_t(W) * H * 4, 0.0f), depth(size_t(W) * H, 1e30f);
    for (const Part& part : m.parts) {
        for (const auto& t : part.tris) {
            float X[3], Y[3], Z[3];
            V3 Nn[3];
            for (int i = 0; i < 3; ++i) {
                const V3 w = world(t[i].p);
                X[i] = (w.x - x0) * ks + pad;
                Y[i] = (y1 - w.y) * ks + pad;
                Z[i] = w.z;
                Nn[i] = normal(t[i].n);
            }
            const float den = (Y[1] - Y[2]) * (X[0] - X[2]) + (X[2] - X[1]) * (Y[0] - Y[2]);
            if (std::fabs(den) < 1e-9f) continue;
            const int bx0 = std::max(0, static_cast<int>(std::floor(std::min({X[0], X[1], X[2]})))),
                      bx1 = std::min(int(W) - 1, static_cast<int>(std::ceil(std::max({X[0], X[1], X[2]})))),
                      by0 = std::max(0, static_cast<int>(std::floor(std::min({Y[0], Y[1], Y[2]})))),
                      by1 = std::min(int(H) - 1, static_cast<int>(std::ceil(std::max({Y[0], Y[1], Y[2]}))));
            for (int py = by0; py <= by1; ++py)
                for (int px = bx0; px <= bx1; ++px) {
                    const float gx = px + 0.5f, gy = py + 0.5f;
                    const float a = ((Y[1] - Y[2]) * (gx - X[2]) + (X[2] - X[1]) * (gy - Y[2])) / den;
                    const float b = ((Y[2] - Y[0]) * (gx - X[2]) + (X[0] - X[2]) * (gy - Y[2])) / den;
                    const float c = 1.0f - a - b;
                    if (a < 0 || b < 0 || c < 0) continue;
                    const float z = a * Z[0] + b * Z[1] + c * Z[2];
                    float& zb = depth[size_t(py) * W + px];
                    if (z >= zb) continue;
                    zb = z;
                    float u = a * t[0].u + b * t[1].u + c * t[2].u, v = a * t[0].v + b * t[1].v + c * t[2].v;
                    if (part.rim) v *= static_cast<float>(n);
                    V3 q{a * Nn[0].x + b * Nn[1].x + c * Nn[2].x, a * Nn[0].y + b * Nn[1].y + c * Nn[2].y, a * Nn[0].z + b * Nn[1].z + c * Nn[2].z};
                    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
                    if (l > 0) q.x /= l, q.y /= l, q.z /= l;
                    float eu = 0.5f * q.x + 0.5f, ev = 0.5f - 0.5f * q.z;
                    Maya(part.env, eu, ev);
                    float base[4], env[4];
                    Sample(m.face, u, v, true, base);
                    Sample(m.metal, eu, ev, false, env);
                    float* o = &col[(size_t(py) * W + px) * 4];
                    for (int ch = 0; ch < 3; ++ch) o[ch] = std::min(1.0f, base[ch] + 0.5f * env[ch]);
                    o[3] = base[3];
                }
        }
    }
    // Down to k pixels per unit: the average of each kSuper x kSuper block, weighted by alpha (straight alpha out).
    Stack s;
    s.img.w = (W + kSuper - 1) / kSuper;
    s.img.h = (H + kSuper - 1) / kSuper;
    s.img.px.assign(size_t(s.img.w) * s.img.h * 4, 0.0f);
    for (uint32_t y = 0; y < s.img.h; ++y)
        for (uint32_t x = 0; x < s.img.w; ++x) {
            float acc[4] = {0, 0, 0, 0};
            for (uint32_t j = 0; j < kSuper; ++j)
                for (uint32_t i = 0; i < kSuper; ++i) {
                    const uint32_t xx = x * kSuper + i, yy = y * kSuper + j;
                    if (xx >= W || yy >= H) continue;
                    const float* p = &col[(size_t(yy) * W + xx) * 4];
                    for (int ch = 0; ch < 3; ++ch) acc[ch] += p[ch] * p[3];
                    acc[3] += p[3];
                }
            float* o = &s.img.px[(size_t(y) * s.img.w + x) * 4];
            if (acc[3] > 0) {
                for (int ch = 0; ch < 3; ++ch) o[ch] = acc[ch] / acc[3];
            }
            o[3] = acc[3] / static_cast<float>(kSuper * kSuper);
        }
    s.cx = (-x0 * ks + pad) / kSuper;
    s.cy = (y1 * ks + pad) / kSuper;
    return s;
}

// The picture of all five stacks, one above the other, in guest memory (RGBA8 tiles), and where each one is.
struct Atlas {
    uint32_t image = 0, w = 0, h = 0; // guest address (32-byte aligned), size in texels
    float k = 0;                      // pixels per root unit
    struct Slot {
        uint32_t x = 0, y = 0, w = 0, h = 0; // texels
        float cx = 0, cy = 0;               // the model's centre in it (texels from its top left)
    };
    std::array<Slot, kMaxCoins> slots{};
    bool tried = false;
};
Atlas g_atlas;

uint32_t SystemHeap(CpuContext* ctx) {
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(80008E84)(ctx); // RKSystem::GetStaticInstance
    const uint32_t system = ctx->gpr[3];
    *ctx = saved;
    return IsGuestPointer(system) ? Memory::Read32(system + 100) : 0u;
}
uint32_t HeapCall(CpuContext* ctx, uint32_t heap, uint32_t slot, uint32_t arg) {
    const uint32_t fn = Memory::Read32(Memory::Read32(heap) + slot);
    if (!IsGuestPointer(fn)) return 0;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = heap;
    ctx->gpr[4] = arg;
    ctx->gpr[12] = fn;
    ctx->ctr = fn;
    InvokeIndirectCpu(fn, ctx);
    const uint32_t r = ctx->gpr[3];
    *ctx = saved;
    return r;
}
uint32_t HeapAlloc(CpuContext* ctx, uint32_t heap, uint32_t size, uint32_t align) {
    const CpuContext saved = *ctx;
    ctx->gpr[3] = size;
    ctx->gpr[4] = align;
    ctx->gpr[5] = heap;
    MKW_GUEST_FUNC(80229814)(ctx); // EGG::Heap::Alloc(size, align, heap)
    const uint32_t p = ctx->gpr[3];
    *ctx = saved;
    return IsGuestPointer(p) ? p : 0u;
}

// Made once per game, at the first twist race's count (nothing with the twist Off).
const Atlas* MakeAtlas(CpuContext* ctx) {
    if (g_atlas.tried) return g_atlas.image != 0 ? &g_atlas : nullptr;
    g_atlas.tried = true;
    const auto t0 = std::chrono::steady_clock::now();
    const Bytes file = front_end_art::ReadFile("/Race/Course/block_battle.szs", "coin.brres");
    const std::optional<Model> model = file.empty() ? std::nullopt : LoadModel(file);
    if (!model) {
        RT_LOGF("cup-twist", "coins: coin.brres %s: no stack%c", file.empty() ? "not read from the disc" : "not as expected", 10);
        return nullptr;
    }
    // The window's size: the stack at 4 screens is 1.3 root units a layout unit, 456 layout units the window's height.
    uint32_t sw = 0, sh = 0;
    AuroraGetSurfaceSize(&sw, &sh);
    const float k = std::clamp(1.3f * static_cast<float>(sh != 0 ? sh : 1080u) / 456.0f, 2.0f, 7.0f);
    std::array<Stack, kMaxCoins> stacks;
    uint32_t w = 0, h = 0;
    for (uint32_t n = 1; n <= kMaxCoins; ++n) {
        stacks[n - 1] = Render(*model, n, k);
        w = std::max(w, stacks[n - 1].img.w);
        h += stacks[n - 1].img.h + 2;
    }
    w = (w + 2 + 3) & ~3u;
    h = (h + 3) & ~3u;
    const uint32_t bytes = w * h * 4;
    const uint32_t heap = SystemHeap(ctx);
    const uint32_t room = IsGuestPointer(heap) && (Memory::Read16(heap + 28) & 1u) == 0 ? HeapCall(ctx, heap, 36, 4) : 0u; // getAllocatableSize
    const uint32_t image = room > bytes * 2 ? HeapAlloc(ctx, heap, bytes, 32) : 0u;
    if (image == 0) {
        RT_LOGF("cup-twist", "coins: no room for the stacks' picture (%u bytes, %u free on the system heap %08X)%c", bytes, room, heap, 10);
        return nullptr;
    }
    // Into RGBA8 tiles (4x4: 32 bytes of alpha-red, then 32 of green-blue).
    std::vector<uint8_t> tex(bytes, 0);
    uint32_t y = 0;
    for (uint32_t n = 0; n < kMaxCoins; ++n) {
        const Stack& s = stacks[n];
        Atlas::Slot& slot = g_atlas.slots[n];
        slot = {1, y + 1, s.img.w, s.img.h, s.cx, s.cy};
        for (uint32_t yy = 0; yy < s.img.h; ++yy)
            for (uint32_t xx = 0; xx < s.img.w; ++xx) {
                const float* p = &s.img.px[(size_t(yy) * s.img.w + xx) * 4];
                const uint32_t X = slot.x + xx, Y = slot.y + yy;
                const size_t tile = (size_t(Y / 4) * (w / 4) + X / 4) * 64, in = (Y % 4) * 4 + X % 4;
                const auto b = [](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f)); };
                tex[tile + in * 2] = b(p[3]);
                tex[tile + in * 2 + 1] = b(p[0]);
                tex[tile + 32 + in * 2] = b(p[1]);
                tex[tile + 32 + in * 2 + 1] = b(p[2]);
            }
        y += s.img.h + 2;
    }
    for (uint32_t i = 0; i < bytes; ++i) Memory::Write8(image + i, tex[i]);
    g_atlas.image = image, g_atlas.w = w, g_atlas.h = h, g_atlas.k = k;
    RT_LOGF("cup-twist", "coins: stacks of 1-5 coins drawn from coin.brres: %ux%u texels at %.2f a root unit, %u bytes at %08X (%.0f ms)%c", w, h, k, bytes,
            image, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), 10);
    return &g_atlas;
}

// ---- the pane ----
constexpr uint32_t kPictureSize = 240, kMaterialSize = 92;   // nw4r::lyt::Picture, Material (Layout::BuildPaneObj, Picture::Picture)
constexpr uint32_t kLayoutAllocator = 0x6A90;                 // nw4r::lyt::Layout::mspAllocator: r13 - 0x6A90 (USA and PAL)
constexpr uint32_t kPicTexCoords = 0xE8;                      // TexCoordAry: u8 capacity, u8 count, TexCoord* at +4
constexpr uint32_t kPicVtxColours = 0xD8;
constexpr uint32_t kMatGxMem = 0x40, kMatUserAllocated = 0x59;
constexpr const char* kPaneName = "twist_coins";
constexpr uint32_t kHolderHead = 0x7C, kHolderTail = 0x80; // MainLayout's PaneManagerHolder: its draw list
constexpr uint32_t kCtrlMainLayout = 0xA8;                  // LayoutUIControl -> MainLayout

uint32_t LytAlloc(CpuContext* ctx, uint32_t size) {
    const uint32_t allocator = Memory::Read32(ctx->gpr[13] - kLayoutAllocator);
    if (!IsGuestPointer(allocator)) return 0;
    const CpuContext saved = *ctx;
    ctx->gpr[3] = allocator;
    ctx->gpr[4] = size;
    MKW_GUEST_FUNC(80199B98)(ctx); // MEM::AllocFromAllocator
    const uint32_t p = ctx->gpr[3];
    *ctx = saved;
    RollbackKeep(p, size);
    return IsGuestPointer(p) ? p : 0u;
}
void Copy(uint32_t to, uint32_t from, uint32_t n) {
    for (uint32_t i = 0; i < n; i += 4) Memory::Write32(to + i, Memory::Read32(from + i));
}
void EmptyList(uint32_t list) { // ut::LinkList: u32 count, then its node {next, prev} pointing at itself
    Memory::Write32(list, 0);
    Memory::Write32(list + 4, list + 4);
    Memory::Write32(list + 8, list + 4);
}
// The ExpHeap block size of `p` (its header's size field, 12 bytes before it).
uint32_t BlockSize(uint32_t p) {
    return Memory::Read16(p - 16) == 0x5544u ? Memory::Read32(p - 12) : 0u; // "UD"
}

// Each count's pane: by count control.
std::map<uint32_t, uint32_t> g_panes;

// A picture pane copied from `source` (its material and GX block too) showing `image` (w x h texels, GX format `format`),
// appended to `parent` and given a PicturePaneManager entry at the end of `ctrl`'s layout list (drawn last). Its
// material's colours are black 0 and white 255 (the texture as it is) unless `keepColours`.
uint32_t MakePicture(CpuContext* ctx, uint32_t ctrl, uint32_t parent, uint32_t source, uint32_t image, uint32_t w, uint32_t h, uint32_t format,
                     const char* name, bool keepColours) {
    const uint32_t srcMat = Memory::Read32(source + 0x28);
    const uint32_t srcGx = IsGuestPointer(srcMat) ? Memory::Read32(srcMat + kMatGxMem) : 0u;
    const uint32_t gxSize = IsGuestPointer(srcGx) ? BlockSize(srcGx) : 0u;
    const uint32_t srcCoords = Memory::Read32(source + kPicTexCoords + 4);
    const uint32_t coordCount = Memory::Read8(source + kPicTexCoords + 1);
    if (gxSize == 0 || gxSize > 0x400 || !IsGuestPointer(srcCoords) || coordCount == 0) return 0;
    const uint32_t pic = LytAlloc(ctx, kPictureSize), mat = LytAlloc(ctx, kMaterialSize), gx = LytAlloc(ctx, gxSize),
                   coords = LytAlloc(ctx, 32);
    if (pic == 0 || mat == 0 || gx == 0 || coords == 0) return 0; // (what was made is freed with the layout's heap)
    Copy(pic, source, kPictureSize);
    Copy(mat, srcMat, kMaterialSize);
    Copy(gx, srcGx, gxSize & ~3u);
    // The pane: no links, no children, no animations, our material; centred, white, shown.
    Memory::Write32(pic + 4, 0);
    Memory::Write32(pic + 8, 0);
    Memory::Write32(pic + 0x0C, 0);
    EmptyList(pic + 0x10);
    EmptyList(pic + 0x1C);
    Memory::Write32(pic + 0x28, mat);
    Memory::Write32(pic + 0xB4, 0);
    Memory::Write8(pic + 0xB8, 255);
    Memory::Write8(pic + 0xBA, 4); // (origin: centre)
    for (uint32_t i = 0; i < 16; ++i) Memory::Write8(pic + 0xBC + i, i < std::strlen(name) ? name[i] : 0);
    for (uint32_t i = 0; i < 4; ++i) Memory::Write32(pic + kPicVtxColours + i * 4, 0xFFFFFFFFu);
    Memory::Write8(pic + kPicTexCoords, 1);
    Memory::Write8(pic + kPicTexCoords + 1, 1);
    Memory::Write32(pic + kPicTexCoords + 4, coords);
    // The material (+4 its animation list, +0x10 its colours, +0x40 its GX block, +0x44 its name): no animations, our
    // GX block, its texture ours; its colours "black" 0 and "white" 255 (s10 each, as the place's are), so the texture
    // passes through as it is, unless kept.
    EmptyList(mat + 4);
    for (uint32_t c = 0; c < 4 && !keepColours; ++c) {
        Memory::Write16(mat + 0x10 + c * 2, 0);
        Memory::Write16(mat + 0x18 + c * 2, 255);
    }
    Memory::Write32(mat + kMatGxMem, gx);
    Memory::Write8(mat + kMatUserAllocated, 0);
    for (uint32_t i = 0; i < 20; ++i) Memory::Write8(mat + 0x44 + i, i < std::strlen(name) ? name[i] : 0);
    Memory::Write32(gx + 0x00, image);
    Memory::Write32(gx + 0x04, 0);
    Memory::Write16(gx + 0x08, static_cast<uint16_t>(w));
    Memory::Write16(gx + 0x0A, static_cast<uint16_t>(h));
    Memory::Write32(gx + 0x18, (Memory::Read32(srcGx + 0x18) & 0x0FFFFFFFu) | (format << 28)); // (the texture's GX format)
    const CpuContext saved = *ctx;
    ctx->gpr[3] = parent;
    ctx->gpr[4] = pic;
    MKW_GUEST_FUNC(80078C00)(ctx); // nw4r::lyt::Pane::AppendChild
    *ctx = saved;
    // MainLayout::Draw doesn't walk the panes: it draws its PaneManagerHolder's list (MainLayout +0x7C head, +0x80
    // tail; entries {vtable, next, pane}, made by MainLayout::Build for the panes it found). One more entry for ours,
    // last (drawn after the count's text); the holder's destructor frees only its own arrays.
    const uint32_t entry = LytAlloc(ctx, 12);
    const uint32_t layout = ctrl + kCtrlMainLayout;
    if (entry == 0) return pic;
    ctx->gpr[3] = entry;
    MKW_GUEST_FUNC(805E7D94)(ctx); // PicturePaneManager::PicturePaneManager
    *ctx = saved;
    Memory::Write32(entry + 8, pic);
    Memory::Write32(entry + 4, 0);
    const uint32_t tail = Memory::Read32(layout + kHolderTail);
    if (IsGuestPointer(tail)) {
        Memory::Write32(tail + 4, entry);
    } else {
        Memory::Write32(layout + kHolderHead, entry);
    }
    Memory::Write32(layout + kHolderTail, entry);
    return pic;
}
uint32_t MakePane(CpuContext* ctx, uint32_t ctrl, uint32_t root, uint32_t source, const Atlas& atlas) {
    return MakePicture(ctx, ctrl, root, source, atlas.image, atlas.w, atlas.h, 6 /*RGBA8*/, kPaneName, false);
}

// Hangs (once per count control) and sets the stack for `coins`: its size, place and texture coordinates in the
// count's root units (the game's centre, the same on both sides of the screen); hidden at 0. Returns the stack's top
// above the root (0 when none).
float Show(CpuContext* ctx, uint32_t ctrl, uint32_t countRoot, uint32_t placeRoot, uint32_t coins) {
    // (Under the count's "race_null", which the twist moves the count by: in Coin Runners at the root's origin.)
    const uint32_t root = IsGuestPointer(countRoot) ? FindChildPane(countRoot, "race_null") : 0u;
    if (!On() || !IsGuestPointer(root)) return 0.0f;
    uint32_t& pane = g_panes[ctrl];
    const auto named = [](uint32_t p) {
        for (uint32_t i = 0; kPaneName[i] != 0; ++i) {
            if (Memory::Read8(p + 0xBC + i) != static_cast<uint8_t>(kPaneName[i])) return false;
        }
        return true;
    };
    if (pane != 0 && (Memory::Read32(pane + 0x0C) != root || !named(pane))) pane = 0; // (its layout gone)
    if (pane == 0) {
        const Atlas* atlas = MakeAtlas(ctx);
        const uint32_t source = IsGuestPointer(placeRoot) ? FindPaneDeep(placeRoot, "position") : 0u;
        if (atlas == nullptr || source == 0 || KindOf(source) != PaneKind::Picture) return 0.0f;
        pane = MakePane(ctx, ctrl, root, source, *atlas);
        RT_LOGF("cup-twist", "coins: stack pane %08X on count %08X (from %08X)%c", pane, ctrl, source, 10);
        if (pane == 0) return 0.0f;
    }
    const uint32_t n = std::min(coins, kMaxCoins);
    Pane p(pane);
    if (n == 0 || g_atlas.image == 0) {
        p.Flags().Set(static_cast<uint8_t>(p.Flags().Get() & ~Pane::kFlagVisible));
        return 0.0f;
    }
    const Atlas::Slot& s = g_atlas.slots[n - 1];
    const float k = g_atlas.k;
    const float w = s.w / k, h = s.h / k;
    // The model's centre where the game puts it; the pane's centre from there.
    const float cx = kPointX, cy = kPointY + kLift0 + kLiftPerCoin * static_cast<float>(n);
    const float px = cx + (0.5f * s.w - s.cx) / k, py = cy - (0.5f * s.h - s.cy) / k;
    p.Width().Set(w);
    p.Height().Set(h);
    p.TransX().Set(px);
    p.TransY().Set(py);
    p.ScaleX().Set(1.0f);
    p.ScaleY().Set(1.0f);
    p.Flags().Set(static_cast<uint8_t>(p.Flags().Get() | Pane::kFlagVisible));
    for (uint32_t i = 0; i < 4; ++i) Memory::Write32(pane + kPicVtxColours + i * 4, 0xFFFFFF00u | StackAlpha());
    const uint32_t tc = Memory::Read32(pane + kPicTexCoords + 4);
    const float u0 = static_cast<float>(s.x) / g_atlas.w, u1 = static_cast<float>(s.x + s.w) / g_atlas.w;
    const float v0 = static_cast<float>(s.y) / g_atlas.h, v1 = static_cast<float>(s.y + s.h) / g_atlas.h;
    const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1}; // top left, top right, bottom left, bottom right
    for (uint32_t i = 0; i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
    return py + 0.5f * h;
}
void Forget(uint32_t ctrl) { g_panes.erase(ctrl); }
uint32_t PaneOf(uint32_t ctrl) {
    const auto it = g_panes.find(ctrl);
    return it != g_panes.end() ? it->second : 0u;
}
// The top of the 5-coin stack above the count's root (root units), for the room kept above the count; 0 before the
// picture is made or without it.
float FullTop() {
    if (!On() || g_atlas.image == 0) return 0.0f;
    const Atlas::Slot& s = g_atlas.slots[kMaxCoins - 1];
    const float cy = kPointY + kLift0 + kLiftPerCoin * static_cast<float>(kMaxCoins);
    return cy + s.cy / g_atlas.k; // (the picture's top: the model's centre is s.cy texels below it)
}

} // namespace twist_coins
} // namespace

