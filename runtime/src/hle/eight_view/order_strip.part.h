// Part of eight_view_mode.cpp: every racer's face on the line between two rows of screens, in race order (docs/8-player/132).
// Included once, after small_hud.part.h. Not a standalone header: don't include it anywhere else.
//
// Where a TV's race has no minimap (9 players on it, a coin twist) and its screens lie in rows: on each line between two
// rows, as far apart as they are on the track, the leader on the right. This TV's players are larger and in their colour's
// frame. Read from the race only. The faces are the character select's, from the disc; a Mii's is the one the game made for its
// minimap. MKW_ORDER_STRIP=0: none.
#include "order_strip_fit.h"
namespace {
namespace order_strip {
using namespace strip_fit;
using small_hud::Canvas;
using small_hud::Piece;
constexpr uint32_t kMii = 24; // characters from here on are Miis
struct Picture {
    uint32_t w = 0, h = 0;
    std::vector<uint8_t> rgba; // empty: not on this disc
};
std::array<Picture, kMii> g_faces; // kept from race to race
struct Strip { // a TV's
    bool on = false;
    int rows = 1;
    float x0 = 0, x1 = 0;  // its ends, and the TV's screens' height, in window pixels
    float rowH = 0;
    int big = 0, small = 0;
    std::array<float, kMostFaces> at{};
};
std::array<Strip, 2> g_strips{};
uint32_t g_brush = 0, g_host = 0, g_block = 0; // the pane they are drawn with, its parent, and its DrawInfo
uint32_t g_frame = 0;
bool g_first = true;
std::array<uint32_t, kMostFaces> g_mapIcon{}; // each racer's icon on the minimap

bool Wanted() {
    static const bool off = [] {
        const char* v = EnvSwitches::Get("MKW_ORDER_STRIP");
        return v != nullptr && *v == '0';
    }();
    return !off;
}
bool Load(uint32_t character) {
    static constexpr const char* kCodes[kMii] = {"mario", "baby_peach", "waluigi", "koopa", "baby_daisy", "karon", "baby_mario", "luigi", "kinopio", "donky", "yoshi", "wario",
                                                 "baby_luigi", "kinopico", "noko", "daisy", "peach", "catherine", "didy", "teresa", "koopa_jr", "hone_koopa", "funky", "roseta"};
    Picture& p = g_faces[character];
    if (p.w == 0) {
        p.w = p.h = 1;
        uint32_t w = 0, h = 0;
        if (std::vector<uint8_t> rgba; front_end_art::ReadPicture("/Scene/UI/MenuMulti.szs", std::string("button/timg/tt_") + kCodes[character] + "_64x64.tpl", w, h, rgba)) p = {w, h, std::move(rgba)};
    }
    return !p.rgba.empty();
}
// A piece's number: the character, and the frame's colour (kTones', from 1; 0: none).
uint32_t PieceOf(uint32_t character, uint32_t tone) { return std::min(character, kMii) | tone << 8; }
int Border(int px, bool framed) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(px) * (framed ? 4.0f : 1.0f) / (framed ? 46.0f : 34.0f)))); }
// Painted at its own size: a black edge, the frame, a dark ground and the face on it.
void Paint(Piece& p) {
    const int n = p.px;
    p.w = p.h = p.inkW = p.inkH = n, p.layers = 1;
    p.texW = p.texH = (static_cast<uint32_t>(n) + 3u) & ~3u;
    p.texels.assign(size_t(p.texW) * p.texH * 4, 0);
    const uint32_t character = p.n & 0xFFu, tone = p.n >> 8;
    const small_hud::Rgb frame = tone != 0 ? small_hud::kTones[tone - 1].lit : small_hud::Rgb{};
    const int edge = std::max(1, static_cast<int>(std::lround(static_cast<float>(n) / 46.0f))), in = Border(n, tone != 0);
    const Picture* face = character < kMii && !g_faces[character].rgba.empty() ? &g_faces[character] : nullptr;
    // (The face to its own edges, as large as fits, standing on the frame.)
    int fx0 = 0, fy0 = 0, fx1 = 0, fy1 = 0;
    if (face != nullptr) {
        fx0 = static_cast<int>(face->w), fy0 = static_cast<int>(face->h);
        for (int y = 0; y < static_cast<int>(face->h); ++y)
            for (int x = 0; x < static_cast<int>(face->w); ++x)
                if (face->rgba[(size_t(y) * face->w + size_t(x)) * 4 + 3] > 24) fx0 = std::min(fx0, x), fy0 = std::min(fy0, y), fx1 = std::max(fx1, x + 1), fy1 = std::max(fy1, y + 1);
        if (fx1 <= fx0) face = nullptr;
    }
    const float room = static_cast<float>(n - 2 * in), k = face != nullptr ? static_cast<float>(std::max(fx1 - fx0, fy1 - fy0)) / (room - 1.0f) : 1.0f; // texels a pixel
    const float left = 0.5f * static_cast<float>(n) - 0.5f * static_cast<float>(fx1 - fx0) / k, top = static_cast<float>(n - in) - static_cast<float>(fy1 - fy0) / k;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x) {
            const int out = std::min({x, y, n - 1 - x, n - 1 - y});
            float c[3] = {34, 36, 44};
            if (out < edge) c[0] = c[1] = c[2] = 0;
            else if (out < in) c[0] = frame.r, c[1] = frame.g, c[2] = frame.b;
            else if (face != nullptr) {
                constexpr int kTimes = 4; // across and down, each between four texels
                float sum[4] = {};
                for (int s = 0; s < kTimes * kTimes; ++s) {
                    const float u = static_cast<float>(fx0) + (static_cast<float>(x) + (static_cast<float>(s % kTimes) + 0.5f) / kTimes - left) * k - 0.5f;
                    const float v = static_cast<float>(fy0) + (static_cast<float>(y) + (static_cast<float>(s / kTimes) + 0.5f) / kTimes - top) * k - 0.5f;
                    const int iu = static_cast<int>(std::floor(u)), iv = static_cast<int>(std::floor(v));
                    for (int j = 0; j < 4; ++j) {
                        const int tx = iu + (j & 1), ty = iv + (j >> 1);
                        if (tx < 0 || ty < 0 || tx >= static_cast<int>(face->w) || ty >= static_cast<int>(face->h)) continue;
                        const uint8_t* t = &face->rgba[(size_t(ty) * face->w + size_t(tx)) * 4];
                        const float fu = u - static_cast<float>(iu), fv = v - static_cast<float>(iv);
                        const float a = ((j & 1) != 0 ? fu : 1 - fu) * ((j >> 1) != 0 ? fv : 1 - fv) * static_cast<float>(t[3]) / 255.0f;
                        for (int i = 0; i < 3; ++i) sum[i] += a * static_cast<float>(t[i]);
                        sum[3] += a;
                    }
                }
                for (int i = 0; i < 3; ++i) c[i] = sum[i] / (kTimes * kTimes) + c[i] * (1.0f - sum[3] / (kTimes * kTimes));
            }
            const size_t tile = (size_t(y / 4) * (p.texW / 4) + size_t(x / 4)) * 64, at = size_t(((y % 4) * 4 + x % 4) * 2);
            const auto b = [](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f, 0.0f, 255.0f))); };
            p.texels[tile + at] = 255, p.texels[tile + at + 1] = b(c[0]), p.texels[tile + 32 + at] = b(c[1]), p.texels[tile + 32 + at + 1] = b(c[2]);
        }
}

int DisplayOf(uint32_t screen, const Canvas& canvas) { return static_cast<int>((small_hud::SpotsOf(screen, canvas).cellX + 1.0f) / canvas.tv); }
uint32_t Screens() {
    if (g_state.active) return g_state.screens;
    const uint32_t scenario = RaceScenario();
    return scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get() : 0u;
}
uint32_t Racers() {
    const uint32_t scenario = RaceScenario();
    return scenario != 0 ? std::min<uint32_t>(mkw::RaceScenario(scenario).RacerCount().Get(), kMostFaces) : 0u;
}
// The frame's colour for a racer on one TV, 0 when it isn't one of that TV's players.
uint32_t ToneOn(uint32_t racer, int display, const Canvas& canvas) {
    for (uint32_t o = 0; o < kMaxScreens; ++o)
        if (small_hud::g_screens[o].on && ScreenRacerAt(o) == static_cast<int32_t>(racer) && DisplayOf(o, canvas) == display)
            return static_cast<uint32_t>(&small_hud::ToneOf(o) - small_hud::kTones) + 1u;
    return 0;
}
// Large enough to tell apart from a couch (user, Jan 1, 2027: 46 pixels at 1080 lines wasn't, 72 was too much): 9 players' 58 and the others' 44.
int HalfOf(int place, bool player) { return std::max(6, static_cast<int>(std::lround((player ? 0.268f : 0.204f) * static_cast<float>(place)))); }
bool On(int display) { return Wanted() && !small_hud::g_battle && (MapOffThisRace() || MapOffDisplay(static_cast<uint32_t>(display))); }
// Which TVs have one, and where, as the window is now.
void Measure(const Canvas& canvas) {
    const int displays = canvas.w > 1.5f * canvas.tv ? 2 : 1;
    const uint32_t screens = Screens();
    for (int d = 0; d < 2; ++d) {
        Strip& s = g_strips[static_cast<size_t>(d)];
        s.on = false;
        if (d >= displays || !On(d)) continue;
        for (uint32_t o = 0; o < screens && o < kMaxScreens; ++o) {
            if (DisplayOf(o, canvas) != d) continue;
            const small_hud::Spots at = small_hud::SpotsOf(o, canvas);
            if (at.down < 2) break;
            const float half = std::min(0.275f * canvas.tv, 0.488f * canvas.h), mid = (static_cast<float>(d) + 0.5f) * canvas.tv;
            s.on = true, s.rows = at.down, s.rowH = canvas.h / static_cast<float>(at.down), s.x0 = mid - half, s.x1 = mid + half;
            // (Even, so their middle can be on the line.)
            s.big = 2 * HalfOf(at.place, true), s.small = 2 * HalfOf(at.place, false);
            break;
        }
    }
}
// How far along everyone is, once a race frame. The faces slide to their new places.
void Move(const Canvas& canvas) {
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    if (!race.Valid() || race.PlayersArray() == 0) return;
    const uint32_t now = race.FrameCounter().Get(), n = Racers();
    if (now == g_frame && !g_first) return;
    const bool set = g_first || now < g_frame;
    const float keep = set ? 0.0f : std::pow(0.86f, static_cast<float>(now - g_frame));
    g_frame = now, g_first = false;
    struct Racer {
        uint32_t racer = 0, place = 0;
        float done = 0;
    };
    std::array<Racer, kMostFaces> order{};
    const float laps = static_cast<float>(small_hud::Laps()) + 1.0f; // (1 on the first lap)
    for (uint32_t r = 0; r < n; ++r) {
        const mkw::RaceinfoPlayer p = race.Player(r);
        order[r] = {r, 99, 0};
        if (!p.Valid()) continue;
        const float done = p.Completion().Get();
        const uint32_t place = p.Position().Get();
        order[r] = {r, place >= 1 && place <= kMostFaces ? place : 99u, std::isfinite(done) ? (p.Finished() ? laps : std::min(done, laps)) : 0.0f};
    }
    std::sort(order.begin(), order.begin() + n, [](const Racer& a, const Racer& b) { return std::tie(a.place, b.done, a.racer) < std::tie(b.place, a.done, b.racer); });
    for (int d = 0; d < 2; ++d) {
        Strip& s = g_strips[static_cast<size_t>(d)];
        if (!s.on) continue;
        std::array<Face, kMostFaces> faces{};
        for (uint32_t i = 0; i < n; ++i) faces[i] = {order[i].done, 0.5f * static_cast<float>(ToneOn(order[i].racer, d, canvas) != 0 ? s.big : s.small) / (s.x1 - s.x0), 0};
        Place(faces.data(), n);
        for (uint32_t i = 0; i < n; ++i) {
            float& at = s.at[order[i].racer];
            at = faces[i].at + (at - faces[i].at) * keep;
        }
    }
}
// It comes in and goes out with the players' own places: how much of it is there.
float Shown() {
    float most = 0.0f;
    for (const small_hud::Screen& s : small_hud::g_screens) {
        if (!s.on || s.place == 0 || UIControl(s.place).Hidden().Get() != 0) continue;
        const uint32_t null = FindChildPane(UIControl(s.place).RootPanePointer().Get(), "race_null");
        if (null != 0) most = std::max(most, 1.0f - std::max(std::fabs(Pane(null).TransX().Get()), std::fabs(Pane(null).TransY().Get())) / 200.0f);
    }
    return most;
}
bool Ready(CpuContext* ctx, const Piece& any) {
    const small_hud::Screen* host = nullptr;
    for (const small_hud::Screen& s : small_hud::g_screens)
        if (host == nullptr && s.on && s.place != 0) host = &s;
    if (host == nullptr) return false;
    const uint32_t null = FindChildPane(UIControl(host->place).RootPanePointer().Get(), "race_null"), position = null != 0 ? FindChildPane(null, "position") : 0u;
    if (position == 0 || KindOf(position) != PaneKind::Picture) return false;
    if (g_brush == 0) {
        g_brush = twist_coins::MakePicture(ctx, host->place, null, position, any.image, any.texW, any.texH, 6 /*RGBA8*/, small_hud::kName, false);
        g_block = twist_coins::LytAlloc(ctx, small_hud::Brush::kSize);
        if (g_brush == 0 || g_block == 0) return g_brush = 0, false;
        for (uint32_t i = 0; i < small_hud::Brush::kSize; i += 4) Memory::Write32(g_block + i, 0);
        small_hud::Show(g_brush, false); // (never by the layout itself)
    }
    return true;
}
// `image` over a rectangle, its middle at (x, y) in window pixels.
void Draw(CpuContext* ctx, const small_hud::Layer& l, uint32_t image, uint32_t texW, uint32_t texH, uint32_t format, float u, float v, float x, float y, float w, float h, float alpha) {
    const uint32_t gx = Memory::Read32(Memory::Read32(g_brush + 0x28) + twist_coins::kMatGxMem), tc = Memory::Read32(g_brush + twist_coins::kPicTexCoords + 4);
    Memory::Write32(gx, image);
    Memory::Write16(gx + 0x08, static_cast<uint16_t>(texW)), Memory::Write16(gx + 0x0A, static_cast<uint16_t>(texH));
    Memory::Write32(gx + 0x18, (Memory::Read32(gx + 0x18) & 0x0FFFFFFFu) | format << 28);
    const float uv[8] = {0, 0, u, 0, 0, v, u, v};
    for (uint32_t i = 0; i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
    for (uint32_t i = 0; i < 4; ++i) Memory::Write32(g_brush + twist_coins::kPicVtxColours + i * 4, 0xFFFFFFFFu);
    Pane(g_brush).Width().Set(w), Pane(g_brush).Height().Set(h);
    const float m[12] = {l.ux, 0, 0, l.x0 + x * l.ux, 0, l.uy, 0, l.y0 - y * l.uy, 0, 0, 1, 0};
    for (uint32_t i = 0; i < 12; ++i) Memory::WriteFloat32(g_brush + twist_digits::kGlbMtx + i * 4, m[i]);
    Memory::Write8(g_brush + twist_digits::kGlbAlpha, static_cast<uint8_t>(std::lround(255.0f * std::clamp(alpha, 0.0f, 1.0f))));
    ctx->gpr[3] = g_brush, ctx->gpr[4] = g_block;
    MKW_GUEST_FUNC(8007B220)(ctx); // nw4r::lyt::Picture::DrawSelf(DrawInfo)
}
} // namespace order_strip
} // namespace

int small_hud::OrderStripHalf(int display, int down, int place) { return down >= 2 && place > 0 && order_strip::On(display) ? order_strip::HalfOf(place, true) : 0; }

// The pieces this race's strips need (SmallHudBuilt).
template <typename Need>
void OrderStripNeeds(const small_hud::Canvas& canvas, const Need& need) {
    using namespace order_strip;
    g_strips = {}, g_brush = g_block = g_frame = 0, g_first = true, g_mapIcon = {};
    const uint32_t scenario = RaceScenario();
    if (!Wanted() || scenario == 0) return;
    Measure(canvas);
    for (int d = 0; d < 2; ++d) {
        const Strip& s = g_strips[static_cast<size_t>(d)];
        if (!s.on) continue;
        need(small_hud::kPieceFill, 0, 4), need(small_hud::kPieceFill, 1, 4);
        for (uint32_t r = 0; r < Racers(); ++r) {
            const uint32_t character = mkw::RaceScenario(scenario).Player(r).CharacterId().Get(), tone = ToneOn(r, d, canvas);
            if (character < kMii) Load(character);
            need(small_hud::kPieceFace, PieceOf(character, tone), tone != 0 ? s.big : s.small);
        }
    }
}
bool OrderStripShown(uint32_t owner) {
    using namespace order_strip;
    if (small_hud::g_page == 0 || !g_inRaceScene || !Wanted()) return false;
    const Canvas canvas = small_hud::CanvasNow();
    return g_strips[DisplayOf(owner, canvas) == 1 ? 1 : 0].on;
}
extern "C" void LayoutUIControl_Draw_8063db84(CpuContext* ctx); // wipe.part.h
void DrawLateAlerts(CpuContext* ctx) {
    const std::vector<LateAlert> alerts = std::move(g_lateAlerts);
    g_lateAlerts.clear();
    if (alerts.empty()) return;
    const small_hud::Canvas canvas = small_hud::CanvasNow();
    const small_hud::Layer l = small_hud::LayerNow(canvas);
    const CpuContext saved = *ctx;
    for (const LateAlert& a : alerts) {
        const small_hud::Spots cell = small_hud::SpotsOf(a.owner, canvas);
        // Its screen's layer onto this one.
        const float kx = 0.5f * cell.cellW * l.ux / a.halfW, ky = 0.5f * cell.cellH * l.uy / a.halfH;
        const float midX = l.x0 + (cell.cellX + 0.5f * cell.cellW) * l.ux, midY = l.y0 - (cell.cellY + 0.5f * cell.cellH) * l.uy;
        const Pane p(a.root);
        const float was[4] = {p.TransX().Get(), p.TransY().Get(), p.ScaleX().Get(), p.ScaleY().Get()};
        p.TransX().Set(midX + a.at[0] * kx), p.TransY().Set(midY + a.at[1] * ky), p.ScaleX().Set(a.at[2] * kx), p.ScaleY().Set(a.at[3] * ky);
        ctx->gpr[3] = a.ctrl, ctx->gpr[4] = 2 + a.owner;
        LayoutUIControl_Draw_8063db84(ctx);
        p.TransX().Set(was[0]), p.TransY().Set(was[1]), p.ScaleX().Set(was[2]), p.ScaleY().Set(was[3]);
    }
    *ctx = saved;
}
// After the lines between the screens (divider.part.h), in their layer.
void DrawOrderStrips(CpuContext* ctx) {
    using namespace order_strip;
    if (small_hud::g_page == 0 || !g_inRaceScene || !Wanted()) return;
    const Canvas canvas = small_hud::CanvasNow();
    Measure(canvas);
    if (!g_strips[0].on && !g_strips[1].on) return;
    Move(canvas);
    const float alpha = Shown();
    const Piece *black = small_hud::Find(small_hud::kPieceFill, 0, 4), *light = small_hud::Find(small_hud::kPieceFill, 1, 4);
    const uint32_t scenario = RaceScenario();
    if (alpha <= 0.0f || black == nullptr || light == nullptr || scenario == 0 || !Ready(ctx, *black)) return;
    const CpuContext saved = *ctx;
    const small_hud::Layer l = small_hud::LayerNow(canvas);
    GX__SetZMode_80172824(1, 7 /*GX_ALWAYS*/, 0); // (in the order drawn)
    const auto piece = [&](const Piece& p, float x, float y, float w, float h) {
        Draw(ctx, l, p.image, p.texW, p.texH, 6, static_cast<float>(p.w) / static_cast<float>(p.texW), static_cast<float>(p.h) / static_cast<float>(p.texH), x, y, w, h, alpha);
    };
    const uint32_t n = Racers();
    for (int d = 0; d < 2; ++d) {
        const Strip& s = g_strips[static_cast<size_t>(d)];
        if (!s.on) continue;
        struct One {
            uint32_t racer, tone;
        };
        std::array<One, kMostFaces> order{};
        for (uint32_t r = 0; r < n; ++r) order[r] = {r, ToneOn(r, d, canvas)};
        // (The others first, this TV's players over them, whoever is ahead on top.)
        std::sort(order.begin(), order.begin() + n, [&](const One& a, const One& b) { return std::make_tuple(a.tone != 0, s.at[a.racer], a.racer) < std::make_tuple(b.tone != 0, s.at[b.racer], b.racer); });
        const float px = canvas.h / 1080.0f, mid = 0.5f * (s.x0 + s.x1), w = s.x1 - s.x0;
        for (int row = 1; row < s.rows; ++row) {
            const float y = std::round(static_cast<float>(row) * s.rowH);
            piece(*black, mid, y, w + 6.0f * px, std::round(8.0f * px)), piece(*light, mid, y, w, std::max(2.0f, std::round(3.0f * px)));
            for (uint32_t i = 0; i < n; ++i) {
                const uint32_t r = order[i].racer, character = mkw::RaceScenario(scenario).Player(r).CharacterId().Get();
                const int size = order[i].tone != 0 ? s.big : s.small;
                const Piece* p = small_hud::Find(small_hud::kPieceFace, PieceOf(character, order[i].tone), size);
                if (p == nullptr) continue;
                const float x = std::round(s.x0 + s.at[r] * w), side = static_cast<float>(size);
                piece(*p, x, y, side, side);
                if (character < kMii || !IsGuestPointer(g_mapIcon[r]) || KindOf(g_mapIcon[r]) != PaneKind::Picture) continue;
                const uint32_t mat = Memory::Read32(g_mapIcon[r] + 0x28), gx = IsGuestPointer(mat) ? Memory::Read32(mat + twist_coins::kMatGxMem) : 0u;
                if (!IsGuestPointer(gx) || !IsGuestPointer(Memory::Read32(gx))) continue;
                const float in = side - 2.0f * static_cast<float>(Border(size, order[i].tone != 0));
                Draw(ctx, l, Memory::Read32(gx), Memory::Read16(gx + 8), Memory::Read16(gx + 10), Memory::Read32(gx + 0x18) >> 28, 1, 1, x, y, in, in, alpha);
            }
        }
    }
    *ctx = saved;
    GX__SetZMode_80172824(1, 3 /*GX_LEQUAL*/, 1); // (as Section::Draw sets it for the HUD)
}
void OrderStripMapIcon(uint32_t racer, uint32_t pane) {
    if (racer < order_strip::g_mapIcon.size()) order_strip::g_mapIcon[racer] = pane;
}
// How much of a screen's height the strip's faces take at its top and bottom, where its middle part `x0` to `x1` (shares of
// the screen's width) meets them; 0 without one.
void OrderStripOver(uint32_t owner, float x0, float x1, float& top, float& bottom) {
    using namespace order_strip;
    top = bottom = 0.0f;
    if (small_hud::g_page == 0 || (!g_strips[0].on && !g_strips[1].on)) return;
    const Canvas canvas = small_hud::CanvasNow();
    const small_hud::Spots at = small_hud::SpotsOf(owner, canvas);
    const Strip& s = g_strips[DisplayOf(owner, canvas) == 1 ? 1 : 0];
    const float half = 0.5f * static_cast<float>(s.big);
    if (!s.on || at.cellX + x1 * at.cellW < s.x0 - half || at.cellX + x0 * at.cellW > s.x1 + half) return;
    if (at.cellY > 1.0f) top = half / at.cellH;
    if (at.cellY + at.cellH < canvas.h - 1.0f) bottom = half / at.cellH;
}
