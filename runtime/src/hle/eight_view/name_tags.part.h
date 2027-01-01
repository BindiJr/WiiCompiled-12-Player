// Part of eight_view_mode.cpp: where each name tag goes on its screen (docs/8-player/129).
// Included once, at the end of name_balloons.part.h. Not a standalone header: don't include it anywhere else.
//
// The game puts a tag's root on its kart every frame (CtrlRaceNameBalloon::UpdatePosition), the name always up and to the
// right of it, and shows it until its racer is behind the camera, far away or off the sides. That stays the game's. For more
// than four screens a tag is flatter and smaller, a screen shows one, and one that comes up with most of its name past the
// right edge is mirrored (name_tag_fit.h). With up to four screens the tags are the game's own, whichever race HUD is on.
// MKW_NAME_TAG_FIT=0: the game's own tags on every screen.
#include "name_tag_fit.h"
#include "name_letters.part.h" // the names' letters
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
    return !off && Grid();
}
bool g_on = false;   // for this race's tags
bool g_grid = false;
// The flatter tag, for the small cells of 3 or more columns: its size there, 0 for the game's own shape and size.
float g_flat = 0;
float Flat() { return !Grid() || HudColumns() <= 2 ? 0.0f : HudGrid().balloon > 0.72f ? 0.65f : 0.55f; } // (3x2; the rest)
bool On() { return g_on; }
// MKW_TEST_NAME_TAG_COUNT=1: every 10 s, how much tags showed and how many had most of their name off the screen (also with the game's).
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
    name_tag::Box own, letters;   // the name, coins, portrait and level part where the layout has them, this frame; the name alone
    name_tag::Box body;           // the tag on the game's side: `own`, on a small screen moved up to the bend
    float levelY = 0;             // the level part's middle
    float start = 0;              // where the flatter tag's name starts
    float scale = 1;              // the size it has at this many players
    uint8_t rootFlags = 0;
    bool drawn = true;
};
std::vector<Control> g_controls;
struct ScreenTags {
    name_tag::Screen shown;
    uint32_t frame = 0;
};
std::array<ScreenTags, kMaxScreens> g_tags{};
bool g_placed = false; // these controls have drawn
uint32_t g_pass = 0;   // the pass drawing now
bool g_due = true;     // its tags haven't been placed yet

Control* Of(uint32_t ctrl) {
    for (Control& c : g_controls)
        if (c.ctrl == ctrl) return &c;
    return nullptr;
}

uint32_t RaceFrame() {
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    return race.Valid() ? race.FrameCounter().Get() : 0u;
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
// Its line's picture is 150 texels wide: the bend at the 16th, and it has faded out by the 125th, where
// the portrait ends.
constexpr float kTexels = 150.0f, kCutTexel = 18.0f, kEndTexel = 125.0f;
// The widest names start this far from the kart, a little over the slanted part.
constexpr float kStart = 8.0f;
// The flatter tag. A tag needs more height over its kart than a small cell has there, so its slanted part is 12 units lower,
// at the same slope: 12 rows of the picture less, and by them 8 texels. The portrait is a little taller than the letters. Every
// name starts where the widest do, and the level part ends with what is on it.
constexpr float kLower = 12.0f, kLowerTexels = 8.0f, kKeepRows = 7.0f, kRows = 26.0f, kPortrait = 29.0f / 40.0f;
void Apply(const Control& c, bool left) {
    const float side = left ? -1.0f : 1.0f;
    // The whole box is on the other side; what is in it isn't turned round.
    const float dx = c.body.x0 - c.own.x0 + (left ? name_tag::MirrorShift(c.body) : 0.0f);
    for (uint32_t i = 0; i < c.children; ++i) {
        const Pane p(c.child[i].pane);
        p.TransX().Set(c.child[i].x + dx);
        if (g_flat > 0) p.TransY().Set(c.child[i].y), p.ScaleX().Set(c.child[i].scale), p.ScaleY().Set(c.child[i].scale);
    }
    if (g_flat > 0) Pane(c.foot).ScaleX().Set(g_flat), Pane(c.foot).ScaleY().Set(g_flat);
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
// Without the last `less` of them.
bool LettersOf(const Control& c, uint32_t pane, float& x0, float& x1, uint32_t less = 0) {
    const uint32_t layout = c.ctrl + twist_coins::kCtrlMainLayout, all = Memory::Read32(layout + 0x6C), count = Memory::Read32(layout + 0x70);
    for (uint32_t i = 0; IsGuestPointer(all) && i < count && i < 8; ++i) {
        const uint32_t h = all + i * 28, glyphs = Memory::Read32(h + 4), n = Memory::Read32(h + 0x14);
        if (Memory::Read32(h) != pane) continue;
        if (!IsGuestPointer(glyphs) || n == 0 || n > Memory::Read32(h + 8) || Memory::Read32(h + 0x18) != 0) return false;
        x0 = 1e9f, x1 = -1e9f;
        for (uint32_t k = 0; k + less < n; ++k) {
            x0 = std::min(x0, static_cast<float>(static_cast<int16_t>(Memory::Read16(glyphs + 24 * k + 4))) / 64.0f);
            x1 = std::max(x1, static_cast<float>(static_cast<int16_t>(Memory::Read16(glyphs + 24 * k + 6))) / 64.0f);
        }
        return x1 > x0;
    }
    return false;
}
// The name with its coins and the portrait, as they are now, over the line.
constexpr float kLetters = 11.5f; // (half a name's height with its outline: its box is 32 tall)
name_tag::Box BodyOf(const Control& c, name_tag::Box& name) {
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
        if (i == 0) { // (the name; the cup twist puts "<coin>N" after it)
            const uint32_t text = Memory::Read32(c.child[0].pane + kTextBoxBuffer), n = Memory::Read16(c.child[0].pane + kTextBoxLength);
            uint32_t coins = 0;
            for (uint32_t m = 1; m < 5 && m < n && coins == 0; ++m)
                if (Memory::Read16(text + 2 * (n - m)) == 0xF068) coins = m;
            float n0 = x0, n1 = x1;
            if (coins > 0) LettersOf(c, c.child[0].pane, n0, n1, coins);
            name = {c.child[0].x + n0 * k, c.child[0].x + n1 * k, c.child[0].y - h, c.child[0].y + h};
        }
        b.x0 = std::min(b.x0, c.child[i].x + x0 * k), b.x1 = std::max(b.x1, c.child[i].x + x1 * k), b.y1 = std::max(b.y1, c.child[i].y + h);
    }
    return b;
}

// What each screen shows, race frame by race frame. A tag is there from a quarter of its full strength.
struct Tally {
    uint32_t could = 0, shown = 0, tags = 0, half = 0, left = 0, gone = 0, frames = 0; // could: a kart a tag could be on; half: more than half the name off the screen
    std::array<uint32_t, kMaxScreens> screens{};
    std::array<std::array<int32_t, name_tag::kMostTags>, kMaxScreens> now{}; // the racers named (1 on; 0 none)
    double ms = 0;
} g_tally;
void Count(uint32_t owner, const name_tag::Box& cell, const name_tag::Tag* tags, const uint8_t* alpha, uint32_t n, bool left) {
    Tally& t = g_tally;
    bool could = false;
    uint32_t shown = 0;
    std::array<int32_t, name_tag::kMostTags> now{};
    for (uint32_t i = 0; i < n; ++i) {
        could = could || (std::fabs(tags[i].x) <= cell.x1 && std::fabs(tags[i].y) <= cell.y1);
        if (alpha[i] < 64) continue;
        now[shown++] = tags[i].racer + 1;
        t.half += name_tag::NameShown(cell, tags[i], left) < 0.5f, t.left += left;
    }
    for (const int32_t was : t.now[owner]) t.gone += was != 0 && std::find(now.begin(), now.end(), was) == now.end();
    t.now[owner] = now, t.screens[owner] = 1;
    t.could += could, t.shown += could && shown > 0, t.tags += shown;
}
void LogCounts(uint32_t now) {
    static uint32_t s_last = 0;
    if (now < s_last) s_last = 0, g_tally = {};
    if (now == s_last) return;
    Tally& t = g_tally;
    ++t.frames;
    if (now / 600 != s_last / 600) {
        uint32_t screens = 0;
        for (const uint32_t on : t.screens) screens += on;
        const float minutes = static_cast<float>(t.frames) / 3600.0f * static_cast<float>(std::max(1u, screens)), drawn = 0.01f * static_cast<float>(std::max(1u, t.tags));
        RT_LOGF("eight-view", "name tags: ours %s, frame %u, %u screens: with a kart to name %u screen frames, a tag shown %.1f%%; of %u tag frames, more than half the name off the screen %.1f%%, "
                "mirrored %.1f%%; %.1f tags gone a screen a minute; %.4f ms a frame%c",
                On() ? "on" : "off", now, screens, t.could, 100.0f * t.shown / std::max(1u, t.could), t.tags, t.half / drawn, t.left / drawn, t.gone / minutes, t.ms / t.frames, 10);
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
    const name_tag::Box cell{-halfW, halfW, -halfH, halfH};
    std::array<name_tag::Tag, name_tag::kMostTags> tags{}; // one a racer: as one tag fades out, another may name the same kart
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
        if (live) c.own = BodyOf(c, c.letters);
        if (!live || c.own.x1 < c.own.x0) {
            // (The game's fade moves on as the tag draws: one that was clear until now is there, faintly, before it has a
            // spot. It starts a frame later.)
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
        tags[n] = {racer, foot.TransX().Get(), foot.TransY().Get(), std::fabs(Memory::ReadFloat32(view + 8)), g_flat > 0 ? g_flat : c.scale};
        alpha[n++] = foot.Alpha().Get();
    }
    for (uint32_t k = 0; k < controls; ++k) { // (both shows of one tag in the one box)
        Control& c = *control[k];
        const Control& whole = *control[first[of[k]]];
        c.body = whole.own;
        if (g_flat > 0) c.body.x1 += c.start - whole.own.x0, c.body.x0 = c.start;
        const float dx = c.body.x0 - whole.own.x0;
        tags[of[k]].body = c.body, tags[of[k]].name = {whole.letters.x0 + dx, whole.letters.x1 + dx, whole.letters.y0, whole.letters.y1};
    }
    const bool left = [&] {
        if (!On()) return false;
        const int32_t shown = mine.shown.Pick(cell, tags.data(), n, mine.frame != 0 ? now - mine.frame : 1u);
        for (uint32_t k0 = 0; k0 < controls; ++k0) {
            const Control& c = *control[k0];
            const bool it = static_cast<int32_t>(of[k0]) == shown;
            SetAlpha(c, it ? 255.0f * mine.shown.alpha / static_cast<float>(Pane(c.foot).Alpha().Get()) : 0.0f);
            if (!it) continue;
            Apply(c, mine.shown.left);
            // (Under the race order on the line over this screen: the whole tag as far down as that takes.)
            const Pane foot(c.foot);
            const float kx = foot.TransX().Get(), k = tags[of[k0]].scale, dx = mine.shown.left ? name_tag::MirrorShift(c.body) : 0.0f;
            float top = 0.0f, bottom = 0.0f;
            OrderStripOver(owner, (kx + k * (c.body.x0 + dx) + halfW) / (2.0f * halfW), (kx + k * (c.body.x1 + dx) + halfW) / (2.0f * halfW), top, bottom);
            if (top > 0.0f) foot.TransY().Set(std::min(foot.TransY().Get(), halfH * (1.0f - 2.0f * top) - k * c.body.y1));
            Soften(c, mine.shown.racer, Shift(c));
        }
        for (uint32_t i = 0; i < n; ++i) alpha[i] = static_cast<int32_t>(i) == shown ? std::min(alpha[i], static_cast<uint8_t>(mine.shown.alpha)) : uint8_t{0};
        return mine.shown.left;
    }();
    if (Counting()) {
        if (now != mine.frame) Count(owner, cell, tags.data(), alpha.data(), n, left);
        g_tally.ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        LogCounts(now);
    }
    mine.frame = now;
}
} // namespace name_tags
} // namespace

// The HUD page made a tag (CtrlRaceNameBalloon::InitSelf): its panes, and those for the line's other parts and the portrait's softened side.
void NameTagBuilt(CpuContext* ctx, uint32_t balloon) {
    using namespace name_tags;
    static uint32_t s_section = 0;
    const uint32_t section = mkw::SectionMgr::Get().Section().Address();
    if (section != s_section || g_placed || Of(balloon) != nullptr) g_placed = false, g_controls.clear(), g_tags = {}, g_tally = {}, g_grid = Grid(), g_on = WantOn(), g_flat = g_on ? Flat() : 0.0f; // (a new race's page)
    s_section = section;
    if (const uint32_t foot = Memory::Read32(balloon + kFootPane); IsGuestPointer(foot)) name_letters::Built(ctx, balloon, FindChildPane(foot, "chara_name"), section);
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
    c.levelY = c.lineY + 0.5f * c.lineH - 2.5f * c.lineH / kRows;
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
            const float aside = kLowerTexels * c.lineW / kTexels;
            const uint32_t face = FindChildPane(c.foot, "chara");
            const float fx = face != 0 ? Pane(face).TransX().Get() - 0.5f * Pane(face).Width().Get() : 0.0f, fy = face != 0 ? Pane(face).TransY().Get() - 0.5f * Pane(face).Height().Get() : 0.0f;
            for (uint32_t i = 0; i < c.children; ++i) { // the portrait, and a mark by it: smaller, from its lower left corner
                Child& p = c.child[i];
                if (p.pane != c.child[0].pane) p.x = fx + kPortrait * (p.x - fx), p.y = fy + kPortrait * (p.y - fy), p.scale *= kPortrait;
                p.x -= aside, p.y -= kLower;
            }
            c.levelY -= kLower, c.start = kStart - aside;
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
        RT_LOGF("eight-view", "name tags: one a screen, flatter: %s (scale %.2f, line %.0f x %.0f, %u parts)%c", On() ? "on" : "off", c.scale, c.lineW, c.lineH,
                c.children, 10);
}
// The size a tag has in this race's grid, 0 for one that isn't shown (UpdatePosition).
void NameTagScaled(uint32_t balloon, float scale) {
    if (name_tags::Control* c = name_tags::Of(balloon); c != nullptr) c->scale = scale;
}
// Before any control draws.
void NameTagBeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    using namespace name_tags;
    name_letters::BeforeDraw(ctrl);
    if (g_controls.empty() || !g_inRaceScene) return;
    const uint32_t pass = ctx->gpr[4];
    if (pass != g_pass) g_pass = pass, g_due = true;
    Control* c = Of(ctrl);
    if (c == nullptr || pass < 2 || pass >= 2 + kMaxScreens || UIControl(ctrl).Pass().Get() != pass) return;
    if (g_due || c->drawn) PlaceScreen(pass - 2, pass), g_due = false; // (a tag that has just come up may be the first to draw)
    c->drawn = true;
}
