// Part of eight_view_mode.cpp: where each name tag goes on its screen (docs/8-player/129).
// Included once, at the end of name_balloons.part.h. Not a standalone header: don't include it anywhere else.
//
// The game puts a tag's root on its kart every frame (CtrlRaceNameBalloon::UpdatePosition), the name always up and to the
// right of it, and looks at nothing else. That root stays the game's, so a tag moves with its kart as one rigid picture. Just
// before a screen's tags are drawn the rule in name_tag_fit.h says on which side of the kart each goes, the game's or its
// mirror, and whether it shows; the panes are set for that side here. With up to four screens and the original HUD the
// tags are the game's own.
// MKW_NAME_TAG_FIT=0: the game's own placing.
#include "name_tag_fit.h"
namespace {
namespace name_tags {
constexpr uint32_t kFootPane = 0x180, kRacer = 376, kViews = 380; // CtrlRaceNameBalloon; kViews: its screen's RaceBalloons
constexpr const char* kEdgeName = "tag_face_edge";
constexpr const char *kLevelName = "tag_level", *kBendName = "tag_bend";

bool Grid() { return g_state.active && g_state.screens > kNativeLocals && !SmallSplit(); } // more than four screens
bool WantOn() {
    static const bool off = [] {
        const char* v = EnvSwitches::Get("MKW_NAME_TAG_FIT");
        return v != nullptr && *v == '0';
    }();
    return !off && (Grid() || small_hud::Wanted());
}
bool g_on = false;   // for this race's tags
bool g_grid = false;
// The flatter tag, for the small cells of 3 or more columns: its size there, 0 for the game's own shape and size.
float g_flat = 0;
float Flat() { return !Grid() || HudColumns() <= 2 ? 0.0f : HudGrid().balloon > 0.72f ? 0.65f : 0.55f; } // (3x2; the rest)
bool On() { return g_on; }
// MKW_TEST_NAME_TAG_COUNT=1: every 10 s, how many tags were cut off, on the HUD or on each other (with the old placing too).
bool Counting() {
    static const bool on = EnvSwitches::Get("MKW_TEST_NAME_TAG_COUNT") != nullptr;
    return on;
}

struct Child {
    uint32_t pane = 0;
    float x = 0, y = 0, scale = 1; // where the layout has it; on a small screen, where the flatter tag does
    bool text = false;
};
struct Control {
    uint32_t ctrl = 0, foot = 0, line = 0, bend = 0, level = 0; // (bend, level: the line's other parts in the flatter tag)
    uint32_t face = 0, edge = 0;  // the portrait, and the pane for its softened side (Soften)
    float faceX = 0, faceW = 0;
    std::array<Child, 4> child{}; // the name, the portrait, and a level or a wheel by it
    uint32_t children = 0;
    float lineX = 0, lineY = 0, lineW = 0, lineH = 0;
    name_tag::Box own;            // the name, coins, portrait and level part where the layout has them, this frame
    name_tag::Box body, stem;     // the tag on the game's side: `own`, on a small screen moved up to the bend; the slanted part
    float levelY = 0;             // the level part's middle
    float start = 0;              // where the flatter tag's name starts
    bool left = false;            // the side it was last set to
    float scale = 1;              // the size it has at this many players
    uint8_t rootFlags = 0;
    bool drawn = true;
};
std::vector<Control> g_controls;
struct ScreenTags {
    std::array<name_tag::State, name_tag::kMostTags> state{}; // one a racer: as one tag fades out, another may name the same kart
    uint32_t frame = 0;
};
std::array<ScreenTags, kMaxScreens> g_tags{};
bool g_placed = false; // these controls have drawn
uint32_t g_pass = 0;   // the pass drawing now
bool g_due = true;     // its tags haven't been placed yet
uint32_t g_drawing = 0; // the tag drawing now

Control* Of(uint32_t ctrl) {
    for (Control& c : g_controls)
        if (c.ctrl == ctrl) return &c;
    return nullptr;
}

// ---- what the HUD has on a screen ----
// The controls that aren't the new race HUD's own: the map, the shared timer and team score, and in battle or with the
// original HUD the numbers and the item window too. Where each was when it last drew, as shares of the window.
struct HudBox {
    uint32_t ctrl = 0;
    int32_t owner = -1;          // -1: on every screen
    const std::string* name = nullptr;
    InkBox ink;
    std::array<small_hud::Box, 2> box{}; // (two TVs: the shared ones draw on each)
    std::array<uint32_t, 2> at{};
    uint32_t measured = 0;
    bool time = false, map = false, item = false;
};
std::vector<HudBox> g_boxes;
uint32_t g_boxPage = 0;
size_t g_boxControls = 0;

uint32_t RaceFrame() {
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    return race.Valid() ? race.FrameCounter().Get() : 0u;
}
void NoteBox(CpuContext* ctx, uint32_t ctrl) {
    const bool grid = g_hudPage != 0 && !SmallSplit();
    const std::vector<HudControl>& all = grid ? g_hudControls : g_hud14Controls;
    const uint32_t page = grid ? g_hudPage : g_hud14Page;
    if (page == 0) return;
    if (page != g_boxPage || all.size() != g_boxControls) {
        g_boxPage = page, g_boxControls = all.size();
        g_boxes.clear();
        for (const HudControl& c : all) {
            const auto is = [&](const char* start) { return c.name.rfind(start, 0) == 0; };
            const bool shared = is("map_") || is("CtrlRaceTime") || is("total_point");
            const bool own = c.owner >= 0 && (is("CtrlRaceRankNum") || is("CtrlRaceLap") || is("CtrlRaceItemWindow") || is("CtrlRacePoint"));
            if (!shared && !own) continue;
            HudBox b;
            b.ctrl = c.ctrl, b.owner = shared ? -1 : c.owner, b.name = &c.name, b.time = is("CtrlRaceTime"), b.map = is("map_"), b.item = is("CtrlRaceItemWindow");
            g_boxes.push_back(b);
        }
    }
    for (HudBox& b : g_boxes) {
        if (b.ctrl != ctrl) continue;
        if (!small_hud::Drawing(ctx, ctrl) || (b.owner >= 0 && small_hud::OnFor(static_cast<uint32_t>(b.owner)))) return;
        const uint32_t root = UIControl(ctrl).RootPanePointer().Get(), now = RaceFrame();
        if (g_projectionVector[1] == 0.0f || g_projectionVector[3] == 0.0f) return;
        if (b.ink.panes == 0 || now - b.measured >= 60) b.ink = MeasureControl(root, *b.name, false), b.measured = now;
        if (b.ink.Empty()) return;
        // (No course reaches the edge of the map's picture: a tenth of it all round is empty.)
        InkBox ink = b.ink;
        if (b.map) {
            const float ix = 0.1f * (ink.x1 - ink.x0), iy = 0.1f * (ink.y1 - ink.y0);
            ink.x0 += ix, ink.x1 -= ix, ink.y0 += iy, ink.y1 -= iy;
        }
        const Pane p(root);
        const float kx = 0.5f * std::fabs(g_projectionVector[1]), ky = 0.5f * std::fabs(g_projectionVector[3]);
        const float x = p.TransX().Get(), y = p.TransY().Get(), sx = p.ScaleX().Get(), sy = p.ScaleY().Get();
        const small_hud::Box at{0.5f + kx * (x + sx * ink.x0), 0.5f + kx * (x + sx * ink.x1), 0.5f + ky * (y + sy * ink.y0), 0.5f + ky * (y + sy * ink.y1)};
        const size_t half = at.x0 + at.x1 > 1.0f ? 1 : 0;
        b.box[half] = at, b.at[half] = now + 1;
        return;
    }
}
bool ItemShown(uint32_t ctrl) { // (its glass: the window's other panes stay on while it is empty)
    const uint32_t null = FindChildPane(UIControl(ctrl).RootPanePointer().Get(), "race_null");
    const uint32_t group = null != 0 ? FindChildPane(null, "item_next_null") : 0u, glass = group != 0 ? FindChildPane(group, "hilight_next") : 0u;
    return glass != 0 && UIControl(ctrl).Hidden().Get() == 0 && twist_digits::ChainVisible(glass) && Memory::Read8(glass + twist_digits::kGlbAlpha) > 0;
}
constexpr float kTopMargin = 0.25f; // of the HUD's
// Everything on `owner`'s screen a tag keeps clear of; the cell is the layer.
name_tag::Screen ScreenOf(uint32_t owner, float halfW, float halfH, uint32_t now) {
    name_tag::Screen s;
    s.cell = {-halfW, halfW, -halfH, halfH};
    const small_hud::Canvas canvas = small_hud::CanvasNow();
    const small_hud::Spots at = small_hud::SpotsOf(owner, canvas);
    const float margin = static_cast<float>(at.margin);
    s.marginX = margin * 2 * halfW / at.w, s.marginY = margin * 2 * halfH / at.h, s.marginTop = kTopMargin * s.marginY;
    if (g_grid) s.most = 1; // (as the game does with four players)
    const auto take = [&](const small_hud::Box& b) { // shares of the screen
        s.Take({(2 * b.x0 - 1) * halfW, (2 * b.x1 - 1) * halfW, (2 * b.y0 - 1) * halfH, (2 * b.y1 - 1) * halfH});
    };
    if (small_hud::OnFor(owner)) {
        const small_hud::Taken& t = small_hud::g_taken[owner];
        const small_hud::Screen& hud = small_hud::g_screens[owner];
        if (t.on) take(t.place), take(t.lap), take(t.count);
        if (ItemShown(hud.item)) {
            const float size = static_cast<float>(at.item);
            take(small_hud::Share(at, at.right ? at.x + at.w - margin - size : at.x + margin, at.y + margin, size, size));
        }
        if (hud.time != 0) { // "0:00.000" (DrawTime)
            const float w = small_hud::ClockWide(at.time);
            take(small_hud::Share(at, at.x + at.w - margin - w, at.y + margin, w, static_cast<float>(at.time)));
        }
        if (small_hud::g_battle) { // the clock, the scores, and room for the "+1"
            for (const small_hud::Box& b : small_hud::BattleBoxes(owner, canvas))
                if (b.x1 > 0.0f && b.x0 < 1.0f && b.y1 > 0.0f && b.y0 < 1.0f) take(b);
        } else if (t.on && t.count.x1 > t.count.x0) { // the "+1" over the coins (ShowCount): its room is kept
            if (const small_hud::Piece* p = small_hud::Find(small_hud::kPieceCount, small_hud::kPlusOneTile, at.stack); p != nullptr) {
                const float w = static_cast<float>(p->inkW), h = static_cast<float>(p->inkH), place = static_cast<float>(at.place);
                const float top = at.y + at.h - margin - static_cast<float>(at.count + at.stack) - 1.05f * h - 0.09f * place;
                take(small_hud::Share(at, at.x + at.w - margin - w, top, w, h));
            }
        }
    }
    const Rect cell = small_hud::CellShare(owner); // (of a layer from -1 to 1)
    const float left = 0.5f * (cell.x + 1), low = 0.5f * (cell.top - cell.h + 1), w = 0.5f * cell.w, h = 0.5f * cell.h;
    for (const HudBox& b : g_boxes) {
        if (b.owner >= 0 && b.owner != static_cast<int32_t>(owner)) continue;
        if (b.item && !ItemShown(b.ctrl)) continue;
        if (b.time && small_hud::OnFor(owner) && small_hud::g_screens[owner].time != 0) continue; // (the new HUD's own timer is taken above; the game's control still holds its old digits)
        if (small_hud::g_battle && small_hud::OnFor(owner) && (b.ctrl == small_hud::g_shared.time || b.ctrl == small_hud::g_shared.total)) continue;
        for (size_t i = 0; i < b.box.size(); ++i) {
            if (b.at[i] == 0 || now + 1 - b.at[i] > 4) continue; // (not drawn now)
            const small_hud::Box in{(b.box[i].x0 - left) / w, (b.box[i].x1 - left) / w, (b.box[i].y0 - low) / h, (b.box[i].y1 - low) / h};
            if (in.x1 > 0.02f && in.x0 < 0.98f && in.y1 > 0.02f && in.y0 < 0.98f) take(in);
        }
    }
    return s;
}

// ---- drawing ----
void SetCorners(uint32_t pane, const std::array<float, 8>& uv) { // top left, top right, bottom left, bottom right
    const uint32_t tc = Memory::Read32(pane + twist_coins::kPicTexCoords + 4);
    for (uint32_t i = 0; IsGuestPointer(tc) && i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
}
void SetAlpha(const Control& c, float alpha) {
    const Pane root(UIControl(c.ctrl).RootPanePointer().Get());
    // (A pane passes its alpha on only with this flag; without a fade of ours the root is as the game has it.)
    const bool faded = alpha < 254.5f;
    root.Flags().Set(static_cast<uint8_t>(faded ? c.rootFlags | small_hud::kPassesAlpha : c.rootFlags));
    root.Alpha().Set(static_cast<uint8_t>(faded ? std::lround(std::max(0.0f, alpha)) : 255));
}
// Its line's picture is 150 texels wide: the foot from the 3rd, the bend at the 16th, and it has faded out by the 125th, where
// the portrait ends.
constexpr float kTexels = 150.0f, kFootTexel = 3.0f, kCutTexel = 18.0f, kEndTexel = 125.0f;
// The widest names start this far from the kart, a little over the slanted part.
constexpr float kStart = 8.0f;
// The flatter tag. A tag needs more height over its kart than a small cell has there, so its slanted part is 12 units lower,
// at the same slope: 12 rows of the picture less, and by them 8 texels. The portrait is a little taller than the letters. Every
// name starts where the widest do, and the level part ends with what is on it.
constexpr float kLower = 12.0f, kLowerTexels = 8.0f, kKeepRows = 7.0f, kRows = 26.0f, kPortrait = 29.0f / 40.0f;
void Apply(Control& c, bool left) {
    const float side = left ? -1.0f : 1.0f;
    // The whole box is on the other side; what is in it isn't turned round.
    const float dx = left ? -c.body.x1 - c.own.x0 : c.body.x0 - c.own.x0;
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        p.TransX().Set(c.child[i].x + dx);
        if (g_flat > 0) p.TransY().Set(c.child[i].y), p.ScaleX().Set(c.child[i].scale), p.ScaleY().Set(c.child[i].scale);
    }
    if (g_flat > 0) Pane(c.foot).ScaleX().Set(g_flat), Pane(c.foot).ScaleY().Set(g_flat);
    c.left = left;
    const Pane line(c.line);
    const float start = c.lineX - 0.5f * c.lineW, texel = c.lineW / kTexels;
    const auto part = [&](uint32_t pane, float from, float to, float u0, float u1) { // (its dark edge is below on both sides)
        const Pane p(pane);
        p.Width().Set(to - from), p.TransX().Set(side * 0.5f * (from + to));
        if (left) std::swap(u0, u1);
        SetCorners(pane, {u0, 0, u1, 0, u0, 1, u1, 1});
    };
    const auto rows = [&](uint32_t pane, float r0, float r1, float lower) { // from row r0 to r1 of the picture, set lower
        const Pane p(pane);
        const uint32_t tc = Memory::Read32(pane + twist_coins::kPicTexCoords + 4);
        const float row = c.lineH / kRows;
        p.Height().Set((r1 - r0) * row), p.TransY().Set(c.lineY + 0.5f * c.lineH - 0.5f * (r0 + r1) * row - lower);
        for (uint32_t i = 0; IsGuestPointer(tc) && i < 4; ++i) Memory::WriteFloat32(tc + i * 8 + 4, (i < 2 ? r0 : r1) / kRows);
    };
    if (g_flat <= 0) return part(c.line, start, start + c.lineW, 0, 1);
    const float bend = start + (kCutTexel - kLowerTexels) * texel, k = (c.body.x1 + 2.0f - bend) / ((kEndTexel - kCutTexel) * texel);
    part(c.line, start, start + kCutTexel * texel, 0, kCutTexel / kTexels);
    rows(c.line, kKeepRows + kLower, kRows, 0);
    part(c.bend, start, bend, kLowerTexels / kTexels, kCutTexel / kTexels);
    rows(c.bend, 0, kKeepRows, kLower);
    part(c.level, bend, bend + k * (kTexels - kCutTexel) * texel, kCutTexel / kTexels, 1);
    rows(c.level, 0, kKeepRows, kLower);
    for (const uint32_t pane : {c.bend, c.level}) {
        const uint32_t from = Memory::Read32(c.line + 0x28), mat = Memory::Read32(pane + 0x28); // (the racer's colour)
        twist_coins::Copy(mat + 0x10, from + 0x10, 0x30);
        twist_coins::Copy(pane + twist_coins::kPicVtxColours, c.line + twist_coins::kPicVtxColours, 16);
        Pane(pane).Alpha().Set(line.Alpha().Get());
        small_hud::Show(pane, (line.Flags().Get() & Pane::kFlagVisible) != 0);
    }
}
float Shift(const Control& c) { return Pane(c.child[0].pane).TransX().Get() - c.child[0].x; }
// These portraits' pictures stop in a straight line at the shoulder, on the right: beside the screen's edge that looks like a
// tag cut off by it. The last of it fades out instead: the portrait ends sooner, and a pane with the rest of the same picture
// goes from there to clear. The picture itself isn't touched.
bool HasCutSide(int32_t racer) {
    const uint32_t scenario = RaceScenario();
    if (scenario == 0 || racer < 0) return false;
    const uint32_t character = mkw::RaceScenario(scenario).Player(static_cast<uint32_t>(racer)).CharacterId().Get();
    return character == 3 || character == 9 || character == 21 || character == 22; // Bowser, Donkey Kong, Dry Bowser, Funky Kong
}
void Soften(const Control& c, int32_t racer, float dx) {
    if (c.edge == 0) return;
    constexpr float kPart = 12.0f / 64.0f; // (texels of its 64)
    const Pane face(c.face), edge(c.edge);
    const bool cut = HasCutSide(racer) && (face.Flags().Get() & Pane::kFlagVisible) != 0;
    const float part = cut ? kPart : 0.0f, w = (1 - part) * c.faceW;
    if (!cut && face.Width().Get() == c.faceW) return small_hud::Show(c.edge, false);
    const float x = c.faceX + dx; // (the whole picture's middle)
    face.Width().Set(w), face.TransX().Set(x - 0.5f * part * c.faceW * face.ScaleX().Get());
    SetCorners(c.face, {0, 0, 1 - part, 0, 0, 1, 1 - part, 1});
    small_hud::Show(c.edge, cut);
    if (!cut) return;
    const uint32_t from = Memory::Read32(c.face + 0x28), mat = Memory::Read32(c.edge + 0x28);
    const uint32_t fromGx = Memory::Read32(from + twist_coins::kMatGxMem), gx = Memory::Read32(mat + twist_coins::kMatGxMem);
    twist_coins::Copy(mat + 0x10, from + 0x10, 0x30);
    twist_coins::Copy(gx, fromGx, 0x20); // (its texture: the game sets the racer's)
    SetCorners(c.edge, {1 - part, 0, 1, 0, 1 - part, 1, 1, 1});
    for (uint32_t i = 0; i < 4; ++i) { // top left, top right, bottom left, bottom right
        const uint32_t colour = Memory::Read32(c.face + twist_coins::kPicVtxColours + 4 * i);
        Memory::Write32(c.edge + twist_coins::kPicVtxColours + 4 * i, (i & 1) != 0 ? colour & 0xFFFFFF00u : colour);
    }
    edge.Alpha().Set(face.Alpha().Get());
    edge.ScaleX().Set(face.ScaleX().Get()), edge.ScaleY().Set(face.ScaleY().Get());
    edge.Width().Set(part * c.faceW), edge.Height().Set(face.Height().Get());
    edge.TransX().Set(x + 0.5f * w * face.ScaleX().Get()), edge.TransY().Set(face.TransY().Get());
}
// Where a text's letters start and end in its pane: a name is at the right of its box, and most are shorter than it. From the
// glyphs the game last made for it (its Text::PaneHandler, results_music.part.h): 24 bytes each, left +4 and right +6 in 64ths.
bool LettersOf(const Control& c, uint32_t pane, float& x0, float& x1) {
    const uint32_t layout = c.ctrl + twist_coins::kCtrlMainLayout, all = Memory::Read32(layout + 0x6C), count = Memory::Read32(layout + 0x70);
    for (uint32_t i = 0; IsGuestPointer(all) && i < count && i < 8; ++i) {
        const uint32_t h = all + i * 28, glyphs = Memory::Read32(h + 4), n = Memory::Read32(h + 0x14);
        if (Memory::Read32(h) != pane) continue;
        if (!IsGuestPointer(glyphs) || n == 0 || n > Memory::Read32(h + 8) || Memory::Read32(h + 0x18) != 0) return false;
        x0 = 1e9f, x1 = -1e9f;
        for (uint32_t k = 0; k < n; ++k) {
            x0 = std::min(x0, static_cast<float>(static_cast<int16_t>(Memory::Read16(glyphs + 24 * k + 4))) / 64.0f);
            x1 = std::max(x1, static_cast<float>(static_cast<int16_t>(Memory::Read16(glyphs + 24 * k + 6))) / 64.0f);
        }
        return x1 > x0;
    }
    return false;
}
// The name with its coins and the portrait, as they are now, over the line.
constexpr float kLetters = 11.5f; // (half a name's height with its outline: its box is 32 tall)
name_tag::Box BodyOf(const Control& c) {
    name_tag::Box b{1e9f, -1e9f, c.levelY - 3.0f, -1e9f};
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        if ((p.Flags().Get() & Pane::kFlagVisible) == 0 || p.Alpha().Get() == 0) continue;
        if (c.child[i].text) { // (the wheel's mark keeps the layout's own circle, which its font doesn't have, unless the game sets it)
            const uint32_t text = Memory::Read32(c.child[i].pane + kTextBoxBuffer);
            if (Memory::Read16(c.child[i].pane + kTextBoxLength) == 0 || !IsGuestPointer(text) || Memory::Read16(text) == 0x25CB) continue;
        }
        const float k = g_flat > 0 ? c.child[i].scale : p.ScaleX().Get(), h = (c.child[i].text ? kLetters : 0.5f * p.Height().Get()) * k;
        float x1 = 0.5f * (c.child[i].pane == c.face ? c.faceW : p.Width().Get()), x0 = -x1;
        if (c.child[i].text) LettersOf(c, c.child[i].pane, x0, x1);
        b.x0 = std::min(b.x0, c.child[i].x + x0 * k), b.x1 = std::max(b.x1, c.child[i].x + x1 * k), b.y1 = std::max(b.y1, c.child[i].y + h);
    }
    return b;
}

// What the tag just drawn has on the screen, from its panes' own matrices: name, coins, portrait and the line's level part.
struct AsDrawn {
    uint32_t tags = 0, past = 0, cut = 0; // tag frames, past the margin, past the screen's edge
    float worst = 0;                      // the furthest past the margin, in pixels
} g_asDrawn;
void NoteDrawn(const Control& c, uint32_t owner) {
    if (g_projectionVector[1] == 0.0f || g_projectionVector[3] == 0.0f) return;
    const small_hud::Spots at = small_hud::SpotsOf(owner, small_hud::CanvasNow());
    const float kx = std::fabs(g_projectionVector[1]) * 0.5f * at.w, ky = std::fabs(g_projectionVector[3]) * 0.5f * at.h; // (pixels a unit)
    if (Pane(c.foot).Alpha().Get() == 0) return; // (its fade has just ended)
    float past = -1e9f;
    const auto add = [&](uint32_t pane, float x0, float x1, float h, float above = 0.0f) { // (its own units; `above` its middle)
        const Pane p(pane);
        if ((p.Flags().Get() & Pane::kFlagVisible) == 0 || x1 - x0 < 0.01f || Memory::Read8(pane + twist_digits::kGlbAlpha) == 0) return;
        const auto m = [&](uint32_t i) { return Memory::ReadFloat32(pane + 0x84 + 4 * i); };
        const float ax = kx * (m(3) + m(0) * x0) + 0.5f * at.w, bx = kx * (m(3) + m(0) * x1) + 0.5f * at.w, y = ky * (m(7) + m(5) * above) + 0.5f * at.h, up = ky * m(5) * h;
        past = std::max({past, -ax, bx - at.w, up - y, y + up - at.h - (1 - kTopMargin) * static_cast<float>(at.margin)});
    };
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        float x1 = 0.5f * p.Width().Get(), x0 = -x1;
        if (c.child[i].text) {
            const uint32_t text = Memory::Read32(c.child[i].pane + kTextBoxBuffer);
            if (Memory::Read16(c.child[i].pane + kTextBoxLength) == 0 || !IsGuestPointer(text) || Memory::Read16(text) == 0x25CB) continue;
            LettersOf(c, c.child[i].pane, x0, x1);
        }
        add(c.child[i].pane, x0, x1, c.child[i].text ? kLetters : 0.5f * p.Height().Get());
    }
    if (past < -1e8f) return; // (nothing of it shows)
    if (c.edge != 0) add(c.edge, -0.5f * Pane(c.edge).Width().Get(), 0.5f * Pane(c.edge).Width().Get(), 0.5f * Pane(c.edge).Height().Get());
    const auto line = [&](float x0, float x1, float h, float y) { c.left ? add(c.foot, -x1, -x0, h, y) : add(c.foot, x0, x1, h, y); };
    line(c.stem.x0, c.stem.x1, 0.5f * c.stem.H(), 0.5f * (c.stem.y0 + c.stem.y1));
    line(c.stem.x1, On() ? c.body.x1 : c.own.x1, 3.0f, c.levelY);
    ++g_asDrawn.tags;
    past += static_cast<float>(at.margin);
    g_asDrawn.past += past > 0.5f, g_asDrawn.cut += past > static_cast<float>(at.margin) + 0.5f;
    if (past > 0.5f) {
        static uint32_t s_told = 0;
        if (s_told++ < 40) RT_LOGF("eight-view", "name tags: frame %u screen %u: %.1f px past the margin%c", RaceFrame(), owner + 1, past, 10);
    }
    g_asDrawn.worst = std::max(g_asDrawn.worst, past);
}

// What each screen shows, race frame by race frame. A tag is there from a quarter of its full strength.
struct Tally {
    uint32_t could = 0, shown = 0, cut = 0, spells = 0, turns = 0, shortest = 0, frames = 0; // could: a kart a tag could be on
    uint32_t top = 0, sides = 0, hud = 0; // nothing shown, and what was in the way of the nearest on the game's side
    double spellFrames = 0;
    std::array<uint32_t, kMaxScreens> screens{};
    struct One {
        int32_t racer = -1;
        bool left = false;
        uint32_t since = 0;
    };
    std::array<std::array<One, name_tag::kMostTags>, kMaxScreens> now{};
    std::array<std::array<int8_t, mkw::kRacerCount>, kMaxScreens> side{}; // each racer's last
    double ms = 0;
} g_tally;
void Count(uint32_t owner, uint32_t frame, const name_tag::Screen& s, const std::array<name_tag::Tag, name_tag::kMostTags>& tags,
           const std::array<name_tag::Spot, name_tag::kMostTags>& at, const std::array<uint8_t, name_tag::kMostTags>& alpha, uint32_t n) {
    Tally& t = g_tally;
    uint32_t could = 0, shown = 0, cut = 0, nearest = 0;
    std::array<Tally::One, name_tag::kMostTags> now{};
    for (uint32_t i = 0; i < n; ++i) {
        const bool there = std::fabs(tags[i].x) <= s.cell.x1 && std::fabs(tags[i].y) <= s.cell.y1;
        if (there && (could == 0 || tags[i].depth < tags[nearest].depth)) nearest = i;
        could += there;
        if (at[i].alpha * static_cast<float>(alpha[i]) < 0.25f * 255 * 255) continue;
        cut += !name_tag::Within(name_tag::At(tags[i], tags[i].body, at[i].left), s.cell);
        now[shown] = {tags[i].racer, at[i].left, frame};
        for (const Tally::One& o : t.now[owner])
            if (o.racer == tags[i].racer) now[shown].since = o.since;
        if (const uint32_t racer = static_cast<uint32_t>(tags[i].racer); racer < mkw::kRacerCount) {
            int8_t& side = t.side[owner][racer];
            t.turns += side != 0 && side != (at[i].left ? -1 : 1), side = at[i].left ? -1 : 1;
        }
        ++shown;
    }
    for (const Tally::One& o : t.now[owner]) {
        if (o.racer < 0 || std::any_of(now.begin(), now.end(), [&](const Tally::One& k) { return k.racer == o.racer; })) continue;
        const uint32_t spell = frame - o.since;
        t.shortest = t.spells == 0 ? spell : std::min(t.shortest, spell), t.spellFrames += spell, ++t.spells;
    }
    t.now[owner] = now;
    t.screens[owner] = 1;
    t.could += could > 0, t.shown += could > 0 && shown > 0, t.cut += cut > 0;
    if (could > 0 && shown == 0) {
        const name_tag::Box b = name_tag::At(tags[nearest], tags[nearest].body, false), in = s.Inside();
        if (b.y1 > in.y1 || b.y0 < in.y0) ++t.top;
        else if (b.x1 > in.x1 || b.x0 < in.x0) ++t.sides;
        else ++t.hud;
    }
}
void LogCounts(uint32_t now) {
    static uint32_t s_last = 0;
    if (now < s_last) s_last = 0, g_tally = {}, g_asDrawn = {};
    if (now == s_last) return;
    Tally& t = g_tally;
    ++t.frames;
    if (now / 600 != s_last / 600) {
        uint32_t screens = 0;
        for (const uint32_t on : t.screens) screens += on;
        const float minutes = static_cast<float>(std::max(1u, t.frames)) / 3600.0f * static_cast<float>(std::max(1u, screens));
        RT_LOGF("eight-view", "name tags: placing %s, frame %u, %u screens: with a kart to name %u screen frames, a tag shown %.1f%%, cut off %.1f%%; a screen a minute: %.1f tags gone, %.1f changes of side; "
                "shown %.1f s on average, at least %u frames; none shown: too high %.1f%%, too near a side %.1f%%, other %.1f%%; past the margin %u of %u drawn (at most %.1f px; past the edge %u); %.4f ms a frame%c",
                On() ? "on" : "off", now, screens, t.could, 100.0f * t.shown / std::max(1u, t.could), 100.0f * t.cut / std::max(1u, t.could), t.spells / minutes, t.turns / minutes,
                t.spellFrames / 60.0 / std::max(1u, t.spells), t.shortest, 100.0f * t.top / std::max(1u, t.could), 100.0f * t.sides / std::max(1u, t.could), 100.0f * t.hud / std::max(1u, t.could),
                g_asDrawn.past, g_asDrawn.tags, g_asDrawn.worst, g_asDrawn.cut, t.ms / t.frames, 10);
    }
    s_last = now;
}

// All of one screen's tags, before the first of them draws.
void PlaceScreen(uint32_t owner, uint32_t pass) {
    const auto began = std::chrono::steady_clock::now();
    g_placed = true;
    ScreenTags& mine = g_tags[owner];
    const uint32_t now = RaceFrame();
    if (now < mine.frame) mine = {};
    const float halfW = g_projectionVector[1] != 0.0f ? 1.0f / std::fabs(g_projectionVector[1]) : 0.0f;
    const float halfH = g_projectionVector[3] != 0.0f ? 1.0f / std::fabs(g_projectionVector[3]) : 0.0f;
    if (halfW <= 0 || halfH <= 0) return;
    std::array<name_tag::Tag, name_tag::kMostTags> tags{};
    std::array<name_tag::State, name_tag::kMostTags> state{};
    std::array<name_tag::Spot, name_tag::kMostTags> at{};
    std::array<Control*, name_tag::kMostTags> control{};
    std::array<uint8_t, name_tag::kMostTags> alpha{};
    std::array<uint32_t, name_tag::kMostTags> of{}, first{}; // which of `tags` each control shows; a control for each
    uint32_t n = 0, controls = 0, seat = 0;
    for (Control& c : g_controls) {
        if (UIControl(c.ctrl).Pass().Get() != pass || seat >= name_tag::kMostTags) continue;
        ++seat;
        c.drawn = false;
        const int32_t racer = static_cast<int32_t>(Memory::Read32(c.ctrl + kRacer));
        const uint32_t views = Memory::Read32(c.ctrl + kViews);
        const Pane foot(c.foot);
        const bool live = racer >= 0 && racer < static_cast<int32_t>(mkw::kRacerCount) && c.scale > 0 && IsGuestPointer(views) &&
                          UIControl(c.ctrl).Hidden().Get() == 0 && foot.Alpha().Get() > 0;
        if (!live) {
            // (The game's fade moves on as the tag draws: one that was clear until now is there, faintly, before it has a
            // spot. It starts a frame later.)
            if (On()) SetAlpha(c, 0);
            continue;
        }
        c.own = BodyOf(c);
        if (c.own.x1 < c.own.x0) {
            if (On()) SetAlpha(c, 0);
            continue;
        }
        control[controls] = &c;
        uint32_t same = 0;
        while (same < n && tags[same].racer != racer) ++same;
        of[controls++] = same;
        if (same < n) { // (two shows of one tag: the bigger of the two)
            if (c.own.W() > control[first[same]]->own.W()) first[same] = controls - 1;
            alpha[same] = std::max(alpha[same], foot.Alpha().Get());
            continue;
        }
        first[n] = controls - 1;
        const uint32_t view = views + 32 + static_cast<uint32_t>(racer) * 12;
        tags[n] = {racer, foot.TransX().Get(), foot.TransY().Get(), std::fabs(Memory::ReadFloat32(view + 8)), g_flat > 0 && On() ? g_flat : c.scale};
        alpha[n] = foot.Alpha().Get();
        for (const name_tag::State& was : mine.state)
            if (was.racer == racer) state[n] = was;
        ++n;
    }
    if (n > 0) {
        const name_tag::Screen s = ScreenOf(owner, halfW, halfH, now);
        for (uint32_t k = 0; k < controls; ++k) { // (both shows of one tag in the one box)
            Control& c = *control[k];
            const name_tag::Box& own = control[first[of[k]]]->own;
            c.body = own;
            if (g_flat > 0 && On()) c.body.x1 += c.start - own.x0, c.body.x0 = c.start;
            tags[of[k]].body = c.body, tags[of[k]].stem = c.stem;
        }
        if (On()) {
            name_tag::Placer::Place(s, tags.data(), state.data(), at.data(), n, mine.frame != 0 ? now - mine.frame : 1u);
            for (uint32_t k = 0; k < controls; ++k) {
                SetAlpha(*control[k], at[of[k]].alpha);
                Apply(*control[k], at[of[k]].left);
                Soften(*control[k], tags[of[k]].racer, Shift(*control[k]));
            }
        }
        if (Counting() && now != mine.frame) Count(owner, now, s, tags, at, alpha, n);
    } else if (Counting() && now != mine.frame) {
        Count(owner, now, ScreenOf(owner, halfW, halfH, now), tags, at, alpha, 0);
    }
    mine.state = state;
    mine.frame = now;
    if (Counting()) {
        g_tally.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        LogCounts(now);
    }
}
} // namespace name_tags
} // namespace

// The HUD page made a tag (CtrlRaceNameBalloon::InitSelf): its panes, and the pane for the line's slanted part.
void NameTagBuilt(CpuContext* ctx, uint32_t balloon) {
    using namespace name_tags;
    static uint32_t s_section = 0;
    const uint32_t section = mkw::SectionMgr::Get().Section().Address();
    if (section != s_section || g_placed || Of(balloon) != nullptr) g_placed = false, g_controls.clear(), g_tags = {}, g_boxPage = 0, g_tally = {}, g_grid = Grid(), g_on = WantOn(), g_flat = g_on ? Flat() : 0.0f; // (a new race's page)
    s_section = section;
    if (!On() && !Counting()) return;
    Control c;
    c.ctrl = balloon;
    c.foot = Memory::Read32(balloon + kFootPane);
    if (!IsGuestPointer(c.foot)) return;
    c.line = FindChildPane(c.foot, "line");
    if (c.line == 0 || KindOf(c.line) != PaneKind::Picture) return;
    for (const char* name : {"chara_name", "chara", "level_icon", "handle_text"}) {
        const uint32_t p = FindChildPane(c.foot, name);
        if (p != 0) c.child[c.children++] = {p, Pane(p).TransX().Get(), Pane(p).TransY().Get(), Pane(p).ScaleX().Get(), KindOf(p) == PaneKind::Text};
    }
    const Pane line(c.line);
    c.lineX = line.TransX().Get(), c.lineY = line.TransY().Get(), c.lineW = line.Width().Get(), c.lineH = line.Height().Get();
    const float left = c.lineX - 0.5f * c.lineW, top = c.lineY + 0.5f * c.lineH, texel = c.lineW / kTexels;
    c.levelY = top - 2.5f * c.lineH / 26.0f;
    c.stem = {left + kFootTexel * texel, left + kCutTexel * texel, top - c.lineH, c.levelY + 2.0f};
    c.scale = Pane(c.foot).ScaleX().Get();
    c.rootFlags = Pane(UIControl(balloon).RootPanePointer().Get()).Flags().Get();
    if (On()) {
        const uint32_t mat = Memory::Read32(c.line + 0x28), gx = IsGuestPointer(mat) ? Memory::Read32(mat + twist_coins::kMatGxMem) : 0u;
        if (!IsGuestPointer(gx)) return;
        if (g_flat > 0) {
            c.level = FindChildPane(c.foot, kLevelName); // (the page can set a tag up twice)
            if (c.level == 0) c.level = twist_coins::MakePicture(ctx, balloon, c.foot, c.line, Memory::Read32(gx), Memory::Read16(gx + 8), Memory::Read16(gx + 10), Memory::Read32(gx + 0x18) >> 28,
                                               kLevelName, true);
            c.bend = FindChildPane(c.foot, kBendName);
            if (c.bend == 0) c.bend = twist_coins::MakePicture(ctx, balloon, c.foot, c.line, Memory::Read32(gx), Memory::Read16(gx + 8), Memory::Read16(gx + 10), Memory::Read32(gx + 0x18) >> 28,
                                              kBendName, true);
            if (c.level == 0 || c.bend == 0) return;
            small_hud::Show(c.level, false), small_hud::Show(c.bend, false);
            const float aside = kLowerTexels * texel;
            const uint32_t face = FindChildPane(c.foot, "chara");
            const float fx = face != 0 ? Pane(face).TransX().Get() - 0.5f * Pane(face).Width().Get() : 0.0f, fy = face != 0 ? Pane(face).TransY().Get() - 0.5f * Pane(face).Height().Get() : 0.0f;
            for (uint32_t i = 0; i < c.children; ++i) { // the portrait, and a mark by it: smaller, from its lower left corner
                Child& p = c.child[i];
                if (p.pane != c.child[0].pane) p.x = fx + kPortrait * (p.x - fx), p.y = fy + kPortrait * (p.y - fy), p.scale *= kPortrait;
                p.x -= aside, p.y -= kLower;
            }
            c.levelY -= kLower, c.start = kStart - aside, c.stem.x1 -= aside, c.stem.y1 -= kLower;
        }
        c.face = FindChildPane(c.foot, "chara");
        const uint32_t faceMat = c.face != 0 && KindOf(c.face) == PaneKind::Picture ? Memory::Read32(c.face + 0x28) : 0u;
        if (const uint32_t faceGx = IsGuestPointer(faceMat) ? Memory::Read32(faceMat + twist_coins::kMatGxMem) : 0u; IsGuestPointer(faceGx)) {
            c.faceW = Pane(c.face).Width().Get();
            for (uint32_t i = 0; i < c.children; ++i)
                if (c.child[i].pane == c.face) c.faceX = c.child[i].x;
            c.edge = FindChildPane(c.foot, kEdgeName);
            if (c.edge == 0) c.edge = twist_coins::MakePicture(ctx, balloon, c.foot, c.face, Memory::Read32(faceGx), Memory::Read16(faceGx + 8), Memory::Read16(faceGx + 10),
                                              Memory::Read32(faceGx + 0x18) >> 28, kEdgeName, true);
            if (c.edge != 0) small_hud::Show(c.edge, false);
        }
        if (c.edge == 0) c.face = 0;
    }
    g_controls.push_back(c);
    if (g_controls.size() == 1)
        RT_LOGF("eight-view", "name tags: on the side of the kart where they fit: %s (scale %.2f, line %.0f x %.0f, %u parts)%c", On() ? "on" : "off", c.scale, c.lineW, c.lineH,
                c.children, 10);
}
// The size a tag has in this race's grid, 0 for one that isn't shown (UpdatePosition).
void NameTagScaled(uint32_t balloon, float scale) {
    if (name_tags::Control* c = name_tags::Of(balloon); c != nullptr) c->scale = scale;
}
// After a control drew.
void NameTagAfterDraw(uint32_t ctrl) {
    using namespace name_tags;
    if (!Counting() || !g_inRaceScene) return;
    if (const Control* c = g_drawing == ctrl ? Of(ctrl) : nullptr; c != nullptr && UIControl(ctrl).Hidden().Get() == 0) NoteDrawn(*c, g_pass - 2);
    g_drawing = 0;
}
// Before any control draws.
void NameTagBeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    using namespace name_tags;
    if (g_controls.empty() || !g_inRaceScene) return;
    const uint32_t pass = ctx->gpr[4];
    if (pass != g_pass) g_pass = pass, g_due = true;
    g_drawing = 0;
    if (Control* c = Of(ctrl); c != nullptr) {
        if (pass < 2 || pass >= 2 + kMaxScreens || UIControl(ctrl).Pass().Get() != pass) return;
        if (g_due || c->drawn) PlaceScreen(pass - 2, pass), g_due = false; // (a tag that has just come up may be the first to draw)
        c->drawn = true;
        g_drawing = ctrl;
        return;
    }
    NoteBox(ctx, ctrl);
}
