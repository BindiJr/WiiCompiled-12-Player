// Part of eight_view_mode.cpp: the letters of the race's name tags, sharp at any size (docs/8-player/129).
// Included once from name_tags.part.h. Not a standalone header: don't include it anywhere else.
//
// The game's text font has capitals 27 dots tall, and a name is drawn at anything from half to several times that. With the
// new race HUD every tag's name is drawn from a sheet of our own typeface (race_hud_type.part.h) made for this window as the
// tags are built. A text's letters are 24-byte records (its handler +4, how many +0x14): left and right on the line (+4), the
// GXTexObj of the font's sheet (+0xC) and the letter's box in it (+0x10 u, +0x14 v, 32768 the whole). Those last three are
// pointed at our sheet for the letters we have: where each stands, its colour, fades and squeezing stay the game's, and so do
// letters we don't have. No other text uses our sheet. MKW_NAME_LETTERS=0: the game's letters.
extern "C" void GX__InitTexObj_801707f8(uint32_t oa, uint32_t da, uint32_t w, uint32_t h, uint32_t f, uint32_t ws, uint32_t wt, uint32_t m);
namespace {
namespace name_letters {
constexpr uint32_t kFont = 0xE4, kFontFile = 0x10, kFontSheets = 0x1C; // nw4r::lyt::TextBox; its ResFont
constexpr uint32_t kHandlers = 0x6C, kHandlerCount = 0x70, kHandlerSize = 28; // a layout's texts (results_music.part.h)
constexpr uint32_t kRecord = 24, kSheetSize = 1024, kColumns = 23, kCellW = 43, kCellH = 52; // (the font's sheet)
constexpr uint32_t kPlaces = kColumns * 19;      // letters on its first sheet, where all of ours are
constexpr uint32_t kPages = 2;                   // our sheets: plain letters, and those with accents
struct Cell {
    uint32_t u = 0, v = 0, page = 0; // both ends, as a record has them (u 0: not ours)
};
struct Letter {
    char16_t code = 0;
    uint32_t place = 0, wide = 0; // in the font
};
struct Sheet { // kept from race to race
    float scale = 0;
    uint32_t w = kSheetSize, h = 0;
    std::vector<uint8_t> texels; // IA8, as the GX reads it
};
std::array<Sheet, kPages> g_sheet;
std::array<Cell, kPlaces> g_cell{}; // by place in the font
uint32_t g_object = 0;     // ours, this race, one after the other (0: none)
uint32_t g_gameObject = 0; // the game's, for the sheet with these letters
bool g_tried = false, g_drawn = false; // made, or not to be; drawn since
uint32_t g_section = 0;
std::unordered_map<uint32_t, uint32_t> g_handler; // by control: its name's

bool Wanted() {
    static const char* const s_env = EnvSwitches::Get("MKW_NAME_LETTERS");
    return !(s_env != nullptr && *s_env == '0') && small_hud::Wanted();
}
void Reset() { g_object = g_gameObject = 0, g_tried = g_drawn = false, g_handler.clear(); }

// Where `code` is in the font (its file's CMAP blocks); kPlaces when it isn't on the first sheet.
uint32_t PlaceOf(uint32_t file, char16_t code) {
    uint32_t map = Memory::Read32(file + 0x28);
    for (int i = 0; i < 64 && IsGuestPointer(map); ++i, map = Memory::Read32(map + 8)) {
        const uint32_t first = Memory::Read16(map), last = Memory::Read16(map + 2), kind = Memory::Read16(map + 4), at = map + 12;
        if (code < first || code > last) continue;
        uint32_t place = 0xFFFF;
        if (kind == 0) place = Memory::Read16(at) + code - first;
        if (kind == 1) place = Memory::Read16(at + (code - first) * 2);
        for (uint32_t k = 0; kind == 2 && k < Memory::Read16(at) && place == 0xFFFF; ++k)
            if (Memory::Read16(at + 2 + k * 4) == code) place = Memory::Read16(at + 4 + k * 4);
        if (place != 0xFFFF) return std::min(place, kPlaces);
    }
    return kPlaces;
}
// Our letters that the font has, by page; false when this isn't the font as we know it.
bool Find(uint32_t file, std::array<std::vector<Letter>, kPages>& letters) {
    if (!IsGuestPointer(file) || Memory::Read32(file) != 0x52464E55u /*RFNU, relocated*/ || Memory::Read32(file + 0x30) != 0x54474C50u /*TGLP*/) return false;
    const uint32_t block = Memory::Read32(file + 0x24);
    if (Memory::Read16(file + 0x38) != 0x2A33u || Memory::Read16(file + 0x44) != kColumns || Memory::Read16(file + 0x48) != kSheetSize || Memory::Read16(file + 0x4A) != kSheetSize) return false;
    if (!IsGuestPointer(block) || Memory::Read16(block) != 0) return false;
    const uint32_t last = Memory::Read16(block + 2);
    for (const hud_typeface::Glyph& g : hud_typeface::glyphs) {
        const uint32_t place = PlaceOf(file, g.code);
        if (g.count != 0 && place < kPlaces && place <= last) letters[g.code < 0x80 ? 0 : 1].push_back({g.code, place, Memory::Read8(block + 8 + place * 3 + 1)});
    }
    return !letters[0].empty();
}
// Every letter side by side in rows, `scale` texels to one of the font's; false when they don't fit.
bool Fits(Sheet& s, const std::vector<Letter>& letters, std::vector<std::pair<uint32_t, uint32_t>>& at) {
    const uint32_t tall = static_cast<uint32_t>(std::ceil(small_hud::kCellTall * s.scale)) + 3;
    uint32_t x = 1, y = 1;
    at.clear();
    for (const Letter& l : letters) {
        const uint32_t w = static_cast<uint32_t>(std::ceil(static_cast<float>(l.wide) * s.scale)) + 3;
        if (x + w > s.w) x = 1, y += tall;
        at.push_back({x, y}), x += w;
    }
    s.h = (y + tall + 3) & ~3u;
    return s.h <= kSheetSize;
}
void Paint(uint32_t page, const std::vector<Letter>& letters) {
    Sheet& s = g_sheet[page];
    std::vector<std::pair<uint32_t, uint32_t>> at;
    while (!Fits(s, letters, at)) s.scale *= 0.94f;
    s.texels.assign(size_t(s.w) * s.h * 2, 0);
    small_hud::InParallel(letters.size(), [&](size_t i) {
        const small_hud::CellArt a = small_hud::CellOf(letters[i].code, static_cast<float>(letters[i].wide), s.scale);
        for (int y = 0; y < a.h; ++y)
            for (int x = 0; x < a.w; ++x) {
                const uint32_t tx = at[i].first + static_cast<uint32_t>(x), ty = at[i].second + static_cast<uint32_t>(y);
                const size_t to = (size_t(ty / 4) * (s.w / 4) + tx / 4) * 32 + ((ty % 4) * 4 + tx % 4) * 2, from = size_t(y) * size_t(a.w) + size_t(x);
                s.texels[to] = a.cover[from], s.texels[to + 1] = a.light[from];
            }
        const auto ends = [](uint32_t from, float size, uint32_t whole) {
            const float one = 32768.0f / static_cast<float>(whole), first = static_cast<float>(from) * one;
            return static_cast<uint32_t>(std::lround(first)) << 16 | static_cast<uint32_t>(std::lround(first + size * one));
        };
        g_cell[letters[i].place] = {ends(at[i].first, static_cast<float>(letters[i].wide) * s.scale, s.w), ends(at[i].second, small_hud::kCellTall * s.scale, s.h), page};
    });
}
// The race's sheets, made with its first tag while the heap is open.
void Make(CpuContext* ctx, uint32_t text) {
    g_tried = true;
    const uint32_t font = Memory::Read32(text + kFont);
    if (!IsGuestPointer(font)) return;
    std::array<std::vector<Letter>, kPages> letters;
    if (!Find(Memory::Read32(font + kFontFile), letters)) {
        RT_LOGF("eight-view", "name letters: the text font isn't as expected: the game's own letters%c", 10);
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    // A capital's height on a 1080-line screen by how many there are, and some finer: a tag is at any part of a pixel.
    const uint32_t scenario = RaceScenario(), screens = g_state.active ? g_state.screens : scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get() : 1u;
    const float cap = screens <= 1 ? 36.0f : screens == 2 ? 30.0f : screens <= 4 ? 23.0f : 20.0f;
    const float scale = std::clamp(1.5f * cap / small_hud::kCellCap * small_hud::CanvasNow().h / 1080.0f, 0.6f, 6.0f);
    static float s_asked = 0;
    if (scale != s_asked) {
        s_asked = scale, g_cell = {};
        for (uint32_t p = 0; p < kPages; ++p) g_sheet[p].scale = scale, Paint(p, letters[p]);
    }
    uint32_t arena = 0, at = 32 * kPages;
    for (const Sheet& s : g_sheet) at += static_cast<uint32_t>(s.texels.size());
    if (!small_hud::TakeArena(ctx, at, arena)) return;
    at = arena + 32 * kPages;
    for (uint32_t p = 0; p < kPages; ++p) {
        const Sheet& s = g_sheet[p];
        for (uint32_t i = 0; i + 3 < s.texels.size(); i += 4)
            Memory::Write32(at + i, uint32_t(s.texels[i]) << 24 | uint32_t(s.texels[i + 1]) << 16 | uint32_t(s.texels[i + 2]) << 8 | s.texels[i + 3]);
        GX__InitTexObj_801707f8(arena + 32 * p, at, s.w, s.h, 3 /*IA8*/, 0, 0, 0);
        at += static_cast<uint32_t>(s.texels.size());
    }
    g_object = arena, g_gameObject = Memory::Read32(font + kFontSheets);
    RT_LOGF("eight-view", "name letters: %zu and %zu with accents, %u and %u rows, %.2f and %.2f to the font's dot, %.0f ms%c", letters[0].size(), letters[1].size(), g_sheet[0].h, g_sheet[1].h, g_sheet[0].scale, g_sheet[1].scale,
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), 10);
}
// The HUD page made a tag; `text` its name.
void Built(CpuContext* ctx, uint32_t ctrl, uint32_t text, uint32_t section) {
    if (g_drawn || section != g_section) Reset(), g_section = section; // (a new race's page: the last one's memory is gone)
    if (!Wanted() || text == 0 || KindOf(text) != PaneKind::Text) return;
    if (!g_tried) Make(ctx, text);
    if (g_object == 0) return;
    const uint32_t layout = ctrl + twist_coins::kCtrlMainLayout, all = Memory::Read32(layout + kHandlers), count = Memory::Read32(layout + kHandlerCount);
    for (uint32_t i = 0; IsGuestPointer(all) && i < count && i < 16; ++i)
        if (Memory::Read32(all + i * kHandlerSize) == text) g_handler[ctrl] = all + i * kHandlerSize;
}
// Before a tag draws: any letters set since are pointed at our sheet.
void BeforeDraw(uint32_t ctrl) {
    if (g_object == 0) return;
    const auto it = g_handler.find(ctrl);
    if (it == g_handler.end()) return;
    g_drawn = true;
    const uint32_t records = Memory::Read32(it->second + 4), count = std::min(Memory::Read32(it->second + 0x14), Memory::Read32(it->second + 8));
    for (uint32_t i = 0; IsGuestPointer(records) && i < count; ++i) {
        const uint32_t r = records + i * kRecord;
        if (Memory::Read32(r + 0x0C) != g_gameObject) continue;
        const uint32_t column = (Memory::Read16(r + 0x10) * kSheetSize / 32768u) / kCellW, row = (Memory::Read16(r + 0x14) * kSheetSize / 32768u) / kCellH;
        const uint32_t letter = row * kColumns + column;
        if (letter >= kPlaces || g_cell[letter].u == 0) continue;
        const Cell& c = g_cell[letter];
        Memory::Write32(r + 0x0C, g_object + 32 * c.page), Memory::Write32(r + 0x10, c.u), Memory::Write32(r + 0x14, c.v);
    }
}
} // namespace name_letters
} // namespace
