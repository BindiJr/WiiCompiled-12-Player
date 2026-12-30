// Part of eight_view_mode.cpp: where each name tag goes on its screen (docs/8-player/129).
// Included once, at the end of name_balloons.part.h. Not a standalone header: don't include it anywhere else.
//
// The game puts a tag's root on its kart every frame (CtrlRaceNameBalloon::UpdatePosition) and looks at nothing else. That
// root stays the game's. Just before a screen's tags are drawn the rule in name_tag_fit.h says how far each name goes from
// there, and its name, portrait and line are moved by that much inside the layout. The line's slanted part is a pane of its
// own then, from the kart to wherever the level part is. A tag at home is drawn exactly as the game draws it.
// MKW_NAME_TAG_FIT=0: the game's own placing.
#include "name_tag_fit.h"
namespace {
namespace name_tags {
constexpr uint32_t kFootPane = 0x180, kRacer = 376, kViews = 380; // CtrlRaceNameBalloon; kViews: its screen's RaceBalloons
constexpr const char* kEdgeName = "tag_face_edge";
constexpr const char* kStickName = "tag_line";

bool On() {
    static const bool on = [] {
        const char* v = EnvSwitches::Get("MKW_NAME_TAG_FIT");
        return v == nullptr || *v != '0';
    }();
    return on;
}
// MKW_TEST_NAME_TAG_COUNT=1: every 10 s, how many tags were cut off, on the HUD or on each other (with the old placing too).
bool Counting() {
    static const bool on = EnvSwitches::Get("MKW_TEST_NAME_TAG_COUNT") != nullptr;
    return on;
}

struct Child {
    uint32_t pane = 0;
    float x = 0, y = 0; // where the layout has it
    bool text = false;
};
struct Control {
    uint32_t ctrl = 0, foot = 0, line = 0, stick = 0;
    uint32_t face = 0, edge = 0;  // the portrait, and the pane for its softened side (Soften)
    float faceX = 0, faceW = 0;
    std::array<Child, 4> child{}; // the name, the portrait, and a level or a wheel by it
    uint32_t children = 0;
    float lineX = 0, lineY = 0, lineW = 0, lineH = 0;
    name_tag::Shape shape;        // (its line's ends; the body as it is this frame)
    float lineFrom = 0;           // where the level part starts
    float scale = 1;              // the size it has at this many players
    uint8_t rootFlags = 0;
    bool moved = false, drawn = true;
};
std::vector<Control> g_controls;
struct ScreenTags {
    std::array<name_tag::State, name_tag::kMostTags> state{}; // one a racer: as one tag fades out, another may name the same kart
    uint32_t frame = 0, moves = 0;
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
// Everything on `owner`'s screen a tag keeps clear of; the cell is the layer.
name_tag::Screen ScreenOf(uint32_t owner, float halfW, float halfH, uint32_t now) {
    name_tag::Screen s;
    s.cell = {-halfW, halfW, -halfH, halfH};
    const small_hud::Canvas canvas = small_hud::CanvasNow();
    const small_hud::Spots at = small_hud::SpotsOf(owner, canvas);
    const float margin = static_cast<float>(at.margin);
    s.marginX = margin * 2 * halfW / at.w, s.marginY = margin * 2 * halfH / at.h;
    s.ahead = {-0.26f * halfW, 0.26f * halfW, -halfH, 0.3f * halfH};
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
// The line's slanted part, from the kart to where the level part is, `(dx, dy)` from home in the layout's units: the same
// strip of the game's picture, turned and stretched along its length only.
void ShowStick(const Control& c, float dx, float dy) {
    const name_tag::Shape& s = c.shape;
    const name_tag::Joint to = name_tag::JointOf(s, dx, dy);
    constexpr float kHalf = 3.6f, kPast = 1.0f; // half its width with the dark side; and how far past its ends
    const float tx = s.bendX - s.footX, ty = s.bendY - s.footY, tl = std::hypot(tx, ty);
    const float x = to.x - s.footX, y = to.y - s.footY + (to.y < s.footY ? 1.5f : 0.0f); // (from above it ends on the level part, not past it)
    const float l = std::hypot(x, y);
    if (l < 0.5f) return small_hud::Show(c.stick, false);
    const float side = x < 0 ? -1.0f : 1.0f; // (the dark side stays below)
    const float ux = tx / tl, uy = ty / tl, nx = -uy * kHalf * side, ny = ux * kHalf * side;
    const float ax = s.footX - ux * kPast, ay = s.footY - uy * kPast, bx = s.bendX + ux * kPast, by = s.bendY + uy * kPast;
    const float left = c.lineX - 0.5f * c.lineW, top = c.lineY + 0.5f * c.lineH;
    const auto u = [&](float px) { return (px - left) / c.lineW; };
    const auto v = [&](float py) { return (top - py) / c.lineH; };
    SetCorners(c.stick, {u(ax + nx), v(ay + ny), u(bx + nx), v(by + ny), u(ax - nx), v(ay - ny), u(bx - nx), v(by - ny)});
    Pane p(c.stick);
    p.Width().Set(l + 2 * kPast), p.Height().Set(2 * kHalf);
    p.TransX().Set(s.footX + 0.5f * x), p.TransY().Set(s.footY + 0.5f * y);
    Memory::WriteFloat32(c.stick + kPaneRotate + 8, std::atan2(y, x) * 57.29578f);
    const uint32_t from = Memory::Read32(c.line + 0x28), mat = Memory::Read32(c.stick + 0x28); // (the racer's colour)
    twist_coins::Copy(mat + 0x10, from + 0x10, 0x30);
    twist_coins::Copy(c.stick + twist_coins::kPicVtxColours, c.line + twist_coins::kPicVtxColours, 16);
    small_hud::Show(c.stick, true);
}
void SetAlpha(const Control& c, float alpha) {
    const Pane root(UIControl(c.ctrl).RootPanePointer().Get());
    // (A pane passes its alpha on only with this flag; without a fade of ours the root is as the game has it.)
    const bool faded = alpha < 254.5f;
    root.Flags().Set(static_cast<uint8_t>(faded ? c.rootFlags | small_hud::kPassesAlpha : c.rootFlags));
    root.Alpha().Set(static_cast<uint8_t>(faded ? std::lround(std::max(0.0f, alpha)) : 255));
}
void Apply(Control& c, const name_tag::Tag& tag, const name_tag::Spot& at, const name_tag::Box& inside) {
    const float s = c.scale * at.size;
    c.shape.lo = (inside.x0 - tag.x) / s, c.shape.hi = (inside.x1 - tag.x) / s;
    // (At home the game's whole line is drawn, unless its level part would go past the margin.)
    const bool cutShort = c.shape.bendX < c.shape.lo || c.lineX + 0.5f * c.lineW > c.shape.hi;
    const bool home = std::fabs(at.dx) + std::fabs(at.dy) < 0.05f && at.size > 0.999f && !cutShort;
    const Pane foot(c.foot);
    SetAlpha(c, at.alpha);
    if (home && !c.moved) return;
    foot.ScaleX().Set(s), foot.ScaleY().Set(s);
    const float dx = home ? 0.0f : at.dx / s, dy = home ? 0.0f : at.dy / s;
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        p.TransX().Set(c.child[i].x + dx), p.TransY().Set(c.child[i].y + dy);
    }
    const bool split = cutShort || std::fabs(dx) + std::fabs(dy) > 0.05f;
    const float cut = split ? c.lineFrom - (c.lineX - 0.5f * c.lineW) : 0.0f, u = cut / c.lineW, full = c.lineW - cut;
    const Pane line(c.line);
    // Its level part from `from` to `to`, no further than the margins: shorter, with the same fade.
    const auto level = [&](float from, float to) {
        if (split) from = std::max(from, c.shape.lo), to = std::min(to, c.shape.hi);
        const float w = std::max(0.0f, to - from);
        line.Width().Set(w), line.TransX().Set(from + 0.5f * w);
    };
    line.TransY().Set(c.lineY + dy);
    // (The level part fades out at its far end: at the left one when the slanted part meets it in its right half.)
    const float joint = split ? name_tag::JointOf(c.shape, dx, dy).x - dx : c.shape.bendX;
    if (joint > 0.5f * (c.shape.bendX + c.shape.body.x1)) {
        level(c.shape.body.x1 + dx - full, c.shape.body.x1 + dx);
        SetCorners(c.line, {1, 0, u, 0, 1, 1, u, 1});
    } else {
        const float from = c.lineX - 0.5f * c.lineW + cut + dx + std::min(0.0f, joint - c.shape.bendX);
        level(from, from + full);
        SetCorners(c.line, {u, 0, 1, 0, u, 1, 1, 1});
    }
    if (split) ShowStick(c, dx, dy);
    else small_hud::Show(c.stick, false);
    c.moved = !home;
}
// These portraits' pictures stop in a straight line at the shoulder, on the right: beside the screen's edge that looks like a
// tag cut off by it. The last of it fades out instead: the portrait ends sooner, and a pane with the rest of the same picture
// goes from there to clear. The picture itself isn't touched.
bool HasCutSide(int32_t racer) {
    const uint32_t scenario = RaceScenario();
    if (scenario == 0 || racer < 0) return false;
    const uint32_t character = mkw::RaceScenario(scenario).Player(static_cast<uint32_t>(racer)).CharacterId().Get();
    return character == 3 || character == 9 || character == 22; // Bowser, Donkey Kong, Funky Kong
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
    name_tag::Box b{1e9f, -1e9f, c.shape.bendY - 3.0f, -1e9f};
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        if ((p.Flags().Get() & Pane::kFlagVisible) == 0 || p.Alpha().Get() == 0) continue;
        if (c.child[i].text) { // (the wheel's mark keeps the layout's own circle, which its font doesn't have, unless the game sets it)
            const uint32_t text = Memory::Read32(c.child[i].pane + kTextBoxBuffer);
            if (Memory::Read16(c.child[i].pane + kTextBoxLength) == 0 || !IsGuestPointer(text) || Memory::Read16(text) == 0x25CB) continue;
        }
        const float h = (c.child[i].text ? kLetters : 0.5f * p.Height().Get()) * p.ScaleY().Get();
        float x1 = 0.5f * (c.child[i].pane == c.face ? c.faceW : p.Width().Get()), x0 = -x1;
        if (c.child[i].text) LettersOf(c, c.child[i].pane, x0, x1);
        b.x0 = std::min(b.x0, c.child[i].x + x0 * p.ScaleX().Get()), b.x1 = std::max(b.x1, c.child[i].x + x1 * p.ScaleX().Get()), b.y1 = std::max(b.y1, c.child[i].y + h);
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
    const auto add = [&](uint32_t pane, float x0, float x1, float h, float above = 0.0f) {
        const Pane p(pane);
        if ((p.Flags().Get() & Pane::kFlagVisible) == 0 || x1 - x0 < 0.01f || Memory::Read8(pane + twist_digits::kGlbAlpha) == 0) return;
        const auto m = [&](uint32_t i) { return Memory::ReadFloat32(pane + 0x84 + 4 * i); };
        const float ax = kx * (m(3) + m(0) * x0) + 0.5f * at.w, bx = kx * (m(3) + m(0) * x1) + 0.5f * at.w, y = ky * (m(7) + m(5) * above) + 0.5f * at.h, up = ky * m(5) * h;
        past = std::max({past, -ax, bx - at.w, up - y, y + up - at.h});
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
    if (c.moved) add(c.line, -0.5f * Pane(c.line).Width().Get(), 0.5f * Pane(c.line).Width().Get(), 3.0f, c.shape.bendY - c.lineY); // (it is near the top of its picture)
    ++g_asDrawn.tags;
    past += static_cast<float>(at.margin);
    g_asDrawn.past += past > 0.5f, g_asDrawn.cut += past > static_cast<float>(at.margin) + 0.5f;
    if (past > 0.5f) {
        static uint32_t s_told = 0;
        if (s_told++ < 40) RT_LOGF("eight-view", "name tags: frame %u screen %u: %.1f px past the margin%c", RaceFrame(), owner + 1, past, 10);
    }
    g_asDrawn.worst = std::max(g_asDrawn.worst, past);
}

struct Counts {
    uint32_t frames = 0, tags = 0, outside = 0, onHud = 0, onTag = 0, small = 0, hidden = 0, out = 0, still = 0, stillBad = 0, going = 0, screens = 0;
    double ms = 0;
} g_counts;
void Count(const name_tag::Screen& s, const std::array<name_tag::Tag, name_tag::kMostTags>& tags, const std::array<name_tag::Spot, name_tag::kMostTags>& at,
           const std::array<uint8_t, name_tag::kMostTags>& alpha, const std::array<name_tag::State, name_tag::kMostTags>& state, uint32_t n) {
    std::array<name_tag::Box, name_tag::kMostTags> shown{};
    uint32_t count = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const bool out = std::fabs(tags[i].x) > s.cell.x1 || std::fabs(tags[i].y) > s.cell.y1;
        g_counts.hidden += at[i].alpha < 1 && !out, g_counts.out += out;
        if (at[i].alpha * static_cast<float>(alpha[i]) < 0.25f * 255 * 255) continue; // (a quarter there: to be read)
        const name_tag::Box b = name_tag::BodyAt(tags[i], at[i].size, at[i].dx, at[i].dy);
        ++g_counts.tags;
        g_counts.outside += !name_tag::Within(b, s.Inside(), 0.5f);
        g_counts.small += at[i].size < 0.99f;
        bool hud = false, tag = false;
        for (uint32_t k = 0; k < s.count; ++k) hud = hud || name_tag::Hits(b, s.taken[k], -0.5f);
        for (uint32_t k = 0; k < count; ++k) tag = tag || name_tag::Hits(b, shown[k], -0.5f);
        g_counts.onHud += hud, g_counts.onTag += tag;
        const bool moving = std::fabs(state[i].restX) + std::fabs(state[i].restY) > 0.0f || at[i].alpha < 254.0f;
        g_counts.going += moving, g_counts.still += !moving, g_counts.stillBad += !moving && (hud || tag);
        shown[count++] = b;
    }
}
void LogCounts(uint32_t now) {
    static uint32_t s_last = 0;
    if (now < s_last) s_last = 0, g_counts = {}, g_asDrawn = {};
    if (now == s_last) return;
    ++g_counts.frames;
    if (now / 600 != s_last / 600) {
        uint32_t moves = 0;
        for (const ScreenTags& t : g_tags) moves += t.moves;
        RT_LOGF("eight-view", "name tags: placing %s, frame %u: %u tag frames over %u frames, past the margin %u (as drawn, every frame: %u of %u, at most %.1f px; past the edge %u), on the HUD %u, on another tag %u; smaller %u, no room %u, kart out of view %u, "
                "changes of spot %u; in place %u of which over something %u; %.4f ms a frame%c", On() ? "on" : "off", now, g_counts.tags, g_counts.frames, g_counts.outside, g_asDrawn.past, g_asDrawn.tags, g_asDrawn.worst, g_asDrawn.cut, g_counts.onHud, g_counts.onTag,
                g_counts.small, g_counts.hidden, g_counts.out, moves, g_counts.still, g_counts.stillBad, g_counts.ms / std::max(1u, g_counts.frames), 10);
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
    std::array<uint32_t, name_tag::kMostTags> of{}; // which of `tags` each control shows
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
        c.shape.body = BodyOf(c);
        if (c.shape.body.x1 < c.shape.body.x0) {
            if (On()) SetAlpha(c, 0);
            continue;
        }
        control[controls] = &c;
        uint32_t same = 0;
        while (same < n && tags[same].racer != racer) ++same;
        of[controls++] = same;
        if (same < n) { // (one tag's body: both shows of it stay inside)
            name_tag::Box& all = tags[same].shape.body;
            const name_tag::Box& b = c.shape.body;
            all = {std::min(all.x0, b.x0), std::max(all.x1, b.x1), std::min(all.y0, b.y0), std::max(all.y1, b.y1)};
            alpha[same] = std::max(alpha[same], foot.Alpha().Get());
            continue;
        }
        const uint32_t view = views + 32 + static_cast<uint32_t>(racer) * 12;
        tags[n] = {racer, foot.TransX().Get(), foot.TransY().Get(), std::fabs(Memory::ReadFloat32(view + 8)), c.scale, c.shape};
        alpha[n] = foot.Alpha().Get();
        for (const name_tag::State& was : mine.state)
            if (was.racer == racer) state[n] = was;
        ++n;
    }
    if (n > 0) {
        const name_tag::Screen s = ScreenOf(owner, halfW, halfH, now);
        const name_tag::Box inside = s.Inside();
        for (uint32_t k = 0; k < n; ++k)
            tags[k].shape.lo = (inside.x0 - tags[k].x) / tags[k].scale, tags[k].shape.hi = (inside.x1 - tags[k].x) / tags[k].scale;
        for (uint32_t k = 0; k < controls; ++k) control[k]->shape.body = tags[of[k]].shape.body;
        if (On()) {
            name_tag::Placer::Place(s, tags.data(), state.data(), at.data(), n, mine.frame != 0 ? now - mine.frame : 1u);
            for (uint32_t k = 0; k < n; ++k) mine.moves += state[k].moves, state[k].moves = 0;
            for (uint32_t k = 0; k < controls; ++k) {
                Apply(*control[k], tags[of[k]], at[of[k]], inside);
                Soften(*control[k], tags[of[k]].racer, control[k]->moved ? at[of[k]].dx / (control[k]->scale * at[of[k]].size) : 0.0f);
            }
        }
        if (Counting() && now != mine.frame) Count(s, tags, at, alpha, state, n);
    }
    mine.state = state;
    mine.frame = now;
    if (Counting()) {
        g_counts.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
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
    if (section != s_section || g_placed || Of(balloon) != nullptr) g_placed = false, g_controls.clear(), g_tags = {}, g_boxPage = 0, g_counts = {}; // (a new race's page)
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
        if (p != 0) c.child[c.children++] = {p, Pane(p).TransX().Get(), Pane(p).TransY().Get(), KindOf(p) == PaneKind::Text};
    }
    const Pane line(c.line);
    c.lineX = line.TransX().Get(), c.lineY = line.TransY().Get(), c.lineW = line.Width().Get(), c.lineH = line.Height().Get();
    // Its slanted part's ends, where its picture has them: the players' (150 texels over 196 units), or the one with a level.
    const float left = c.lineX - 0.5f * c.lineW, top = c.lineY + 0.5f * c.lineH, k = c.lineW / 150.0f, r = c.lineH / 26.0f;
    const float from = c.lineW > 170.0f ? 5.9f : 2.9f;
    c.shape.footX = left + from * k, c.shape.footY = top - 21.5f * r;
    c.shape.bendX = left + (from + 12.0f) * k, c.shape.bendY = top - 3.5f * r;
    c.lineFrom = left + (from + 12.6f) * k;
    c.scale = Pane(c.foot).ScaleX().Get();
    c.rootFlags = Pane(UIControl(balloon).RootPanePointer().Get()).Flags().Get();
    if (On()) {
        const uint32_t mat = Memory::Read32(c.line + 0x28), gx = IsGuestPointer(mat) ? Memory::Read32(mat + twist_coins::kMatGxMem) : 0u;
        if (!IsGuestPointer(gx)) return;
        c.stick = FindChildPane(c.foot, kStickName); // (the page can set a tag up twice)
        if (c.stick == 0) c.stick = twist_coins::MakePicture(ctx, balloon, c.foot, c.line, Memory::Read32(gx), Memory::Read16(gx + 8), Memory::Read16(gx + 10), Memory::Read32(gx + 0x18) >> 28,
                                           kStickName, true);
        if (c.stick == 0) return;
        small_hud::Show(c.stick, false);
        c.face = FindChildPane(c.foot, "chara");
        const uint32_t faceMat = c.face != 0 && KindOf(c.face) == PaneKind::Picture ? Memory::Read32(c.face + 0x28) : 0u;
        if (const uint32_t faceGx = IsGuestPointer(faceMat) ? Memory::Read32(faceMat + twist_coins::kMatGxMem) : 0u; IsGuestPointer(faceGx)) {
            c.faceX = Pane(c.face).TransX().Get(), c.faceW = Pane(c.face).Width().Get();
            c.edge = FindChildPane(c.foot, kEdgeName);
            if (c.edge == 0) c.edge = twist_coins::MakePicture(ctx, balloon, c.foot, c.face, Memory::Read32(faceGx), Memory::Read16(faceGx + 8), Memory::Read16(faceGx + 10),
                                              Memory::Read32(faceGx + 0x18) >> 28, kEdgeName, true);
            if (c.edge != 0) small_hud::Show(c.edge, false);
        }
        if (c.edge == 0) c.face = 0;
    }
    g_controls.push_back(c);
    if (g_controls.size() == 1)
        RT_LOGF("eight-view", "name tags: placed clear of the HUD and each other: %s (scale %.2f, line %.0f x %.0f, %u parts)%c", On() ? "on" : "off", c.scale, c.lineW, c.lineH,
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
