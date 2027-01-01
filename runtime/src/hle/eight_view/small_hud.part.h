// Part of eight_view_mode.cpp: the race HUD at every player count (docs/8-player/128-small-screen-hud.md).
// Included once from cup_twist_hud.part.h (after cup_twist_digits.part.h, whose pane helpers it uses), so it is compiled
// in eight_view_mode.cpp. Not a standalone header.
//
// The place, the lap counter, the cup twist's count and "+1" / "-1", the item window's frame and the one-player timer in
// one look and one layout on every screen (user, Dec 29: "one ui across all screen sizes", "plain metal"):
//   - The shapes are worked out from the game's own split-screen place pictures (race_hud_letters.part.h), read from the
//     player's disc at run time: the numbers as polygons with every corner they have, the suffixes and the word LAP as curves.
//     Nothing of the game's is in the repo. The finish is painted by race_hud_paint.part.h at the size each has on this
//     window, as the HUD is built, on several threads.
//   - Each piece is one pane, its shadow in it; the place's shadow is another. One picture
//     serves every player: its material mixes it from the player's or team's three colours (kTones). They hang on the game's
//     panes, so they slide in, fade and pause with them; the game's own pictures are hidden.
//   - A place won or lost turns the number over like a thick metal plate (kFlip...): drawn after the control, with a
//     perspective of its own, on the race's clock.
//   - Which number to show is read from the picture the game has set (its texels compared once with the disc's), so it
//     changes when the game's does, in the language the game shows.
//   - Where: the control's root pane is moved for its own draw and put back after it.
// F10 > Players > "Race HUD": New or Original, from the next race. MKW_SMALL_HUD=0 or 1 wins for a run.
#include "hud_typeface.h" // our own letters
bool EightPlayerSettingNewRaceHud(); // split_screen_experiment.cpp: [eight_player] new_race_hud
extern "C" void GX__SetProjection_8017301c(uint32_t matrix, uint32_t type);
extern "C" void GX__SetProjectionv_80173080(uint32_t vector);
extern "C" void GX__SetZMode_80172824(uint32_t test, uint32_t how, uint32_t write);
namespace {
namespace small_hud {
using twist_coins::Bytes;
#include "race_hud_letters.part.h"
#include "race_hud_type.part.h"
#include "race_hud_paint.part.h"

bool Wanted() {
    static const char* const s_env = EnvSwitches::Get("MKW_SMALL_HUD");
    return s_env != nullptr && *s_env != 0 ? *s_env != '0' : EightPlayerSettingNewRaceHud();
}

// ---- the art ----
// The archives' language letters, and how each names its place numbers: one player's, and the split screens'.
struct Language {
    char letter;
    const char* one;
    const char* split;
};
constexpr const char* kTt = "game_image/timg/tt_position_no_st_64x64_%02u.tpl";
constexpr const char* kTtSplit = "game_image/timg/tt_multi_position_no_st_64x64_%02u.tpl";
constexpr const char* kDigitArt = "game_image/timg/tt_d_number_3d_%02u.tpl";
constexpr Language kLanguages[] = {
    {'U', kTt, kTtSplit}, {'E', kTt, kTtSplit}, {'J', kTt, kTtSplit}, {'G', kTt, kTtSplit}, {'I', kTt, kTtSplit},
    {'Q', "game_image/timg/fm_position_no_st_64x64_f_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_f_%02u.tpl"},
    {'F', "game_image/timg/fm_position_no_st_64x64_f_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_f_%02u.tpl"},
    {'M', "game_image/timg/fm_position_no_st_64x64_s_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_s_%02u.tpl"},
    {'S', "game_image/timg/fm_position_no_st_64x64_s_%02u.tpl", "game_image/timg/tt_multi_position_no_st_64x64_s_%02u.tpl"},
};
Bytes ReadArt(char letter, const char* pattern, uint32_t n) {
    char path[96];
    std::snprintf(path, sizeof(path), pattern, n);
    const std::string archive = letter == 0 ? std::string("/Scene/UI/Race.szs") : std::string("/Scene/UI/Race_") + letter + ".szs";
    return front_end_art::ReadFile(archive, path);
}

struct Tpl {
    uint32_t w = 0, h = 0, format = 0, data = 0, bytes = 0;
};
std::optional<Tpl> Header(const Bytes& d) {
    if (d.size() < 0x40 || twist_coins::Be32(d, 0) != 0x0020AF30u) return std::nullopt;
    const uint32_t header = twist_coins::Be32(d, twist_coins::Be32(d, 8));
    Tpl t;
    t.h = twist_coins::Be16(d, header), t.w = twist_coins::Be16(d, header + 2);
    t.format = twist_coins::Be32(d, header + 4), t.data = twist_coins::Be32(d, header + 8);
    if (t.w == 0 || t.h == 0 || t.w > 512 || t.h > 512) return std::nullopt;
    const bool byte = t.format == 1 || t.format == 2, word = t.format == 3 || t.format == 5;
    if (!byte && !word) return std::nullopt;
    t.bytes = byte ? ((t.w + 7) & ~7u) * ((t.h + 3) & ~3u) : ((t.w + 3) & ~3u) * ((t.h + 3) & ~3u) * 2;
    if (size_t(t.data) + t.bytes > d.size()) return std::nullopt;
    return t;
}
// The picture's texels as brightness and alpha (RGB5A3, IA8 or IA4: the languages' places aren't all in one).
std::optional<Picture> Decode(const Bytes& d) {
    const std::optional<Tpl> t = Header(d);
    if (!t || (t->format != 5 && t->format != 3 && t->format != 2)) return std::nullopt;
    Picture p;
    Art& out = p.art;
    std::vector<float>& alpha = p.alpha;
    out.Size(static_cast<int>(t->w), static_cast<int>(t->h));
    alpha.assign(out.l.size(), 0.0f);
    const uint32_t bw = (t->w + 3) / 4;
    for (uint32_t y = 0; y < t->h; ++y)
        for (uint32_t x = 0; x < t->w; ++x) {
            float r, g, b, a = 1.0f;
            const bool byte = t->format == 2;
            const size_t at = t->data + (byte ? (size_t(y / 4) * ((t->w + 7) / 8) + x / 8) * 32 + (y % 4) * 8 + x % 8 : (size_t(y / 4) * bw + x / 4) * 32 + ((y % 4) * 4 + x % 4) * 2);
            const uint32_t v = byte ? d[at] : twist_coins::Be16(d, at);
            if (byte) {
                a = static_cast<float>(v >> 4) / 15.0f, r = g = b = static_cast<float>(v & 15) / 15.0f;
            } else if (t->format == 3) {
                a = static_cast<float>(v >> 8) / 255.0f, r = g = b = static_cast<float>(v & 255) / 255.0f;
            } else if (v & 0x8000u) {
                r = static_cast<float>((v >> 10) & 31) / 31.0f, g = static_cast<float>((v >> 5) & 31) / 31.0f, b = static_cast<float>(v & 31) / 31.0f;
            } else {
                a = static_cast<float>((v >> 12) & 7) / 7.0f;
                r = static_cast<float>((v >> 8) & 15) / 15.0f, g = static_cast<float>((v >> 4) & 15) / 15.0f, b = static_cast<float>(v & 15) / 15.0f;
            }
            const size_t k = size_t(y) * t->w + x;
            alpha[k] = a;
            out.l[k] = a > 0.02f ? 0.35f * r + 0.5f * g + 0.15f * b : 0.0f;
        }
    return p;
}
constexpr uint32_t kPlaces = 12;
std::array<PlaceArt, kPlaces> g_place;    // 1st-12th
std::array<Letters, kGlyphs> g_glyph;     // 0-9, '/', '+', '-', ':', '.'
Clock g_clock;                            // the clock's upright digits, ':' and '.' (not Good: none on this disc)
std::optional<Solid> g_word;              // the word LAP (or TOUR, VUELTA)
bool g_wordRead = false;                  // looked for in the language shown
struct Keys {                                         // pictures' texels, to know which one the game shows
    std::array<uint64_t, kPlaces> key{};
    uint32_t bytes = 0;
};
std::array<Keys, 2> g_placeKeys{};                    // the split screens' places and one player's
std::array<Keys, 2> g_digitKeys{};                    // the lap's and timer's digits (two archives have them)
std::array<Keys, 2> g_teamKeys{};                     // a battle's team scores' digits: red and blue
char g_letter = 0;

uint64_t Mix(uint64_t h, uint8_t b) { return (h ^ b) * 1099511628211ull; }
constexpr uint64_t kSeed = 1469598103934665603ull;
uint64_t KeyOf(const Bytes& d, const Tpl& t) {
    uint64_t h = kSeed;
    for (uint32_t i = 0; i < t.bytes; ++i) h = Mix(h, d[t.data + i]);
    return h;
}
uint64_t KeyOfGuest(uint32_t at, uint32_t bytes) {
    uint64_t h = kSeed;
    for (uint32_t i = 0; i < bytes; ++i) h = Mix(h, Memory::Read8(at + i));
    return h;
}
// The texels a picture pane shows now.
uint32_t ImageOf(uint32_t pane) {
    const uint32_t mat = Memory::Read32(pane + 0x28);
    const uint32_t gx = IsGuestPointer(mat) ? Memory::Read32(mat + twist_coins::kMatGxMem) : 0u;
    const uint32_t image = IsGuestPointer(gx) ? Memory::Read32(gx) : 0u;
    return IsGuestPointer(image) ? image : 0u;
}

// Runs `job` for 0 to `count` - 1 on several threads.
template <typename Job>
void InParallel(size_t count, Job&& job) {
    std::atomic<size_t> next{0};
    const auto work = [&] {
        for (size_t i = next++; i < count; i = next++) job(i);
    };
    const size_t most = std::min<size_t>(count, std::clamp(std::thread::hardware_concurrency(), 2u, 10u) - 1);
    std::vector<std::thread> threads;
    for (size_t i = 1; i < most; ++i) threads.emplace_back(work);
    work();
    for (std::thread& t : threads) t.join();
}
// The numbers of the twelve places, and the digits and signs with them. Once a game. Whatever language is played they come
// from the Spanish places ("2.o"), where nothing lies over a number, or else the French ("2e"); the 8 from the French, as the
// Spanish one's light edge is broken at the top.
bool LoadNumbers() {
    static int s_state = 0;
    if (s_state != 0) return s_state > 0;
    s_state = -1;
    const auto archive = [](std::initializer_list<char> letters) -> const Language* {
        for (const Language& lang : kLanguages)
            for (const char c : letters)
                if (lang.letter == c && !ReadArt(c, lang.split, 1).empty()) return &lang;
        return nullptr;
    };
    const Language *spanish = archive({'M', 'S'}), *french = archive({'Q', 'F'});
    std::array<std::optional<Picture>, kPlaces> picture;
    for (uint32_t n = 1; n <= kPlaces; ++n) {
        const Language* lang = spanish == nullptr || (n == 8 && french != nullptr) ? french : spanish;
        if (lang == nullptr || !(picture[n - 1] = Decode(ReadArt(lang->letter, lang->split, n)))) {
            RT_LOGF("eight-view", "race hud: no French or Spanish places on this disc: the game's own HUD%c", 10);
            return false;
        }
    }
    constexpr size_t kHoles[kPlaces] = {0, 0, 0, 1, 0, 1, 0, 2, 1, 1, 0, 0};
    InParallel(kPlaces, [&](size_t i) { g_place[i].number = FitNumber(Trace(*picture[i], i == 0 ? Lettering::kEdged : Lettering::kOutlined), kHoles[i]); });
    for (size_t i = 0; i < kPlaces; ++i) {
        if (g_place[i].number.out.empty()) return false;
        if (!g_place[i].number.sharp) RT_LOGF("eight-view", "race hud: place %zu isn't as expected: its picture's own border%c", i + 1, 10);
    }
    for (int n = 0; n < 10; ++n) g_glyph[static_cast<size_t>(n)] = DigitOf(g_place[n == 0 ? 9u : static_cast<size_t>(n) - 1].number, n);
    for (int n = 10; n < static_cast<int>(kGlyphs); ++n) g_glyph[static_cast<size_t>(n)] = SignOf(n, g_glyph[3].high);
    // The clock's, the same in every language.
    const char letter = (spanish != nullptr ? spanish : french)->letter;
    std::array<std::optional<Picture>, 12> shown;
    bool all = true;
    for (uint32_t i = 0; i < shown.size(); ++i) {
        const char* pattern = i == kColon ? "game_image/timg/tt_d_number_3d_coron_00.tpl" : i == kPoint ? "game_image/timg/tt_d_number_3d_coron.tpl" : kDigitArt;
        all = (shown[i] = Decode(ReadArt(letter, pattern, i))).has_value() && all;
    }
    std::array<Traced, 12> clock;
    if (all) InParallel(clock.size(), [&](size_t i) { clock[i] = Trace(*shown[i], Lettering::kClock); });
    if (all) g_clock = ClockOf(clock);
    for (size_t i = 0; i < clock.size() && g_clock.Good(); ++i)
        if (!g_clock.glyph[i].sharp) RT_LOGF("eight-view", "race hud: clock digit %zu isn't as expected: its picture's own border%c", i, 10);
    if (!g_clock.Good()) RT_LOGF("eight-view", "race hud: no clock digits on this disc: the game's own times%c", 10);
    s_state = 1;
    return true;
}
// The places' suffixes in the language the game shows: the one whose pictures hold what `position` shows.
bool LoadPlaces(uint32_t position) {
    const uint32_t image = ImageOf(position);
    if (image == 0) return false;
    for (const Language& lang : kLanguages) {
        std::array<Keys, 2> keys{};
        bool match = false;
        for (size_t i = 0; i < 2; ++i) {
            for (uint32_t n = 1; n <= kPlaces; ++n) {
                const Bytes d = ReadArt(lang.letter, i == 0 ? lang.split : lang.one, n);
                const std::optional<Tpl> t = Header(d);
                if (!t) break;
                keys[i].bytes = t->bytes, keys[i].key[n - 1] = KeyOf(d, *t);
            }
            const uint64_t shown = keys[i].bytes != 0 ? KeyOfGuest(image, keys[i].bytes) : 0;
            for (const uint64_t k : keys[i].key) match |= k != 0 && k == shown;
        }
        if (!match) continue;
        std::array<std::optional<Picture>, kPlaces> picture;
        for (uint32_t n = 1; n <= kPlaces; ++n)
            if (!(picture[n - 1] = Decode(ReadArt(lang.letter, lang.split, n)))) return false; // (their light edge is white all round)
        std::array<float, kPlaces> like{}; // (our own letters over the picture's)
        InParallel(kPlaces, [&](size_t i) {
            // ("st" is as dark as its 1's side; the French "er" has a hole that only the outline tells from its shading.)
            g_place[i].tail = FitTail(Trace(*picture[i], i == 0 && lang.one == kTt ? Lettering::kEdged : Lettering::kOutlined), g_place[i].number.high);
            g_place[i].tail = SuffixOver(g_place[i].tail, SuffixText(static_cast<int>(i) + 1, lang.letter == 'Q' || lang.letter == 'F'), like[i]);
        });
        RT_LOGF("eight-view", "race hud: suffixes %.2f %.2f %.2f %.2f like the pictures'%c", like[0], like[1], like[2], like[3], 10);
        for (const PlaceArt& p : g_place)
            if (p.tail.out.empty()) return false;
        g_placeKeys = keys, g_letter = lang.letter;
        return true;
    }
    return false;
}

// Where no place is shown (battle, time trials): the language by the picture of its word LAP (`word`, 0: none), else any
// whose digits are the ones shown.
constexpr const char* kWordArt[] = {"game_image/timg/tt_lap_E.tpl", "game_image/timg/tt_lap_F.tpl", "game_image/timg/tt_lap_S.tpl",
                                    "game_image/timg/tt_lap_G.tpl", "game_image/timg/tt_lap_I.tpl", "game_image/timg/tt_lap_J.tpl"};
bool Shows(uint32_t image, const Bytes& d) {
    const std::optional<Tpl> t = Header(d);
    return t && image != 0 && KeyOfGuest(image, t->bytes) == KeyOf(d, *t);
}
bool LoadLetter(uint32_t digit, uint32_t word) {
    if (word != 0)
        for (const Language& lang : kLanguages)
            for (const char* name : kWordArt)
                if (Shows(ImageOf(word), ReadArt(lang.letter, name, 0))) return g_letter = lang.letter, true;
    for (const Language& lang : kLanguages)
        for (uint32_t n = 0; n < 10; ++n)
            for (const char letter : {lang.letter, '\0'})
                if (Shows(ImageOf(digit), ReadArt(letter, kDigitArt, n)) && !ReadArt(lang.letter, kDigitArt, n).empty()) return g_letter = lang.letter, true;
    return false;
}

// ---- the painted pieces ----
constexpr uint32_t kPiecePlace = 1, kPieceCount = 2, kPieceFrame = 3, kPieceDigit = 4, kPieceClock = 5, kPieceFace = 6, kPieceFill = 7, kPieceLap = 16; // + laps, + 128 with the word
constexpr uint32_t kPlusOneTile = 6, kMinusOneTile = 7; // of kPieceCount, after 0-5
// One piece at one size: an RGBA8 texture of how each pixel is mixed (race_hud_paint.part.h's Tile). The place's is two, one
// above the other: its shadow, and the number without it. The others have theirs in it.
constexpr int kShadow = 0, kInk = 1, kTail = 2; // the place's layers (kTail: its suffix's face alone)
struct Piece {
    uint32_t kind = 0, n = 0;
    int px = 0;                          // its height on screen
    int w = 0, h = 0, layers = 1;        // a layer's size, and how many
    int inkX = 0, inkY = 0, inkW = 0, inkH = 0; // the piece in it, to its outline
    uint32_t texW = 0, texH = 0, image = 0;     // guest texels (0 until put there this race)
    bool used = false;                   // this race
    std::vector<uint8_t> texels;         // kept from race to race
};
std::vector<Piece> g_pieces;

// The pieces' guest memory: one block of the race scene's MEM2 heap (150 MB free there at 12 players; the system heap has
// under 1), taken as the HUD is built, while the heap is open. It goes with the scene.
bool TakeArena(CpuContext* ctx, uint32_t bytes, uint32_t& arena) {
    arena = 0;
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(8051BED0)(ctx); // GameScene::GetCurrent
    const uint32_t scene = ctx->gpr[3];
    *ctx = saved;
    const uint32_t heap = IsGuestPointer(scene) ? Memory::Read32(scene + 3224) : 0u; // (as lakitu.part.h's SceneMem2Heap)
    const bool open = IsGuestPointer(heap) && (Memory::Read16(heap + 28) & 1u) == 0;
    const uint32_t room = open ? twist_coins::HeapCall(ctx, heap, 36, 4) : 0u;
    if (room > bytes * 3) arena = twist_coins::HeapAlloc(ctx, heap, bytes, 32);
    if (IsGuestPointer(arena)) {
        RollbackKeep(arena, bytes);
        return true;
    }
    RT_LOGF("eight-view", "race hud: no memory for its pictures (heap %08X %s, %u free, %u wanted): the game's own HUD%c", heap, open ? "open" : "locked", room, bytes, 10);
    return false;
}
void Encode(const Tile& t, Piece& p) {
    p.w = t.w, p.h = t.h, p.inkX = t.inkX, p.inkY = t.inkY, p.inkW = t.inkW, p.inkH = t.inkH, p.layers = p.kind == kPiecePlace ? 3 : 1;
    p.texW = (static_cast<uint32_t>(t.w) + 3u) & ~3u, p.texH = (static_cast<uint32_t>(p.layers * t.h) + 3u) & ~3u;
    p.texels.assign(size_t(p.texW) * p.texH * 4, 0);
    const auto b = [](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f)); };
    for (uint32_t layer = 0; layer < static_cast<uint32_t>(p.layers); ++layer)
        for (uint32_t y = 0; y < static_cast<uint32_t>(t.h); ++y)
            for (uint32_t x = 0; x < static_cast<uint32_t>(t.w); ++x) {
                const size_t o = size_t(y) * size_t(t.w) + x;
                const float under = p.layers == 1 || layer == kShadow ? t.shadow[o] : 0.0f, ink = p.layers == 1 || layer == kInk ? t.cover[o] : layer == kTail ? t.tail[o] : 0.0f;
                const float alpha = ink + under * (1.0f - ink);
                const uint32_t Y = y + layer * static_cast<uint32_t>(t.h);
                const size_t tile = (size_t(Y / 4) * (p.texW / 4) + x / 4) * 64, in = ((Y % 4) * 4 + x % 4) * 2;
                p.texels[tile + in] = b(alpha), p.texels[tile + in + 1] = b(t.lit[o]);
                p.texels[tile + 32 + in] = b(t.rim[o]), p.texels[tile + 32 + in + 1] = b(layer == kTail ? 1.0f : alpha > 0.0f ? t.level[o] * ink / alpha : 0.0f);
            }
}
// The sizes go in steps, as the game's do: the place 1, the coins' count 1/2, the lap 0.46 in the clock's upright digits, its
// total and the word 0.32, the total a little lower than the lap.
constexpr float kTotalTall = 0.70f, kTotalDown = 0.36f, kTotalIn = 0.02f; // of the lap digit's height
constexpr float kWordGap = 0.16f;
void PaintOrderFace(Piece& p); // order_strip.part.h
void PaintPieces(const std::vector<Piece*>& todo) {
    // (By shape: the same one at other sizes is worked out once.)
    std::vector<std::vector<Piece*>> groups;
    for (Piece* p : todo) {
        auto g = std::find_if(groups.begin(), groups.end(), [&](const auto& v) { return v[0]->kind == p->kind && v[0]->n == p->n; });
        if (g == groups.end()) groups.push_back({p});
        else g->push_back(p);
    }
    InParallel(groups.size(), [&](size_t i) {
        const uint32_t kind = groups[i][0]->kind;
        const int n = static_cast<int>(groups[i][0]->n);
        Shape shape, word, small, slash;
        if (kind == kPiecePlace) {
            shape = ShapeOf(SolidPlace(g_place[size_t(n) - 1]));
        } else if (kind == kPieceCount) {
            shape = ShapeOf(n < 6 ? Compose(g_glyph, {n}) : Compose(g_glyph, {n == static_cast<int>(kPlusOneTile) ? 11 : 12, 1}));
        } else if (kind == kPieceDigit) {
            shape = ShapeOf(Compose(g_glyph, {n}));
        } else if (kind == kPieceClock) {
            shape = ShapeOf(SolidClock(g_clock, n));
        } else if (kind >= kPieceLap) {
            const int total = static_cast<int>((kind & 127u) - kPieceLap);
            const bool upright = g_clock.Good(); // (the lap in the clock's digits, as the game's)
            shape = ShapeOf(upright ? SolidLap(g_clock, n) : Compose(g_glyph, {n}));
            if (upright) slash = ShapeOf(SolidLap(g_clock, kSlash)), small = ShapeOf(SolidLap(g_clock, total));
            else small = ShapeOf(Compose(g_glyph, {10, total}));
            if ((kind & 128u) != 0) word = ShapeOf(*g_word);
        }
        for (Piece* p : groups[i]) {
            if (kind == kPieceFace) {
                PaintOrderFace(*p);
            } else if (kind == kPieceFill) { // (one colour: black, or the strip's light line)
                p->w = p->h = p->inkW = p->inkH = 4, p->texW = p->texH = 4;
                p->texels.assign(64, 0);
                constexpr uint8_t kLine[4] = {255, 225, 228, 235};
                for (size_t k = 0; k < 64; ++k) p->texels[k] = (k < 32 && k % 2 == 0) ? 255 : n == 0 ? 0 : kLine[(k < 32 ? 0 : 2) + k % 2];
            } else if (kind == kPieceFrame) {
                Encode(PaintFrame(p->px), *p);
            } else if (small.h > 0) {
                // (The piece's height is the total's foot: the digit is 1 / (kTotalTall + kTotalDown) of it.)
                const float h = static_cast<float>(p->px) / (kTotalTall + kTotalDown);
                const int low = static_cast<int>(std::lround(kTotalTall * h));
                const Tile digit = Paint(shape, static_cast<int>(std::lround(h)));
                Tile rest = Paint(small, low);
                if (slash.h > 0) {
                    const Tile first = Paint(slash, low);
                    rest = Beside(first, rest, first.inkW, 0);
                }
                Tile all = Beside(digit, rest, digit.inkW + static_cast<int>(std::lround(kTotalIn * h)), p->px - rest.inkH);
                if (word.h > 0) {
                    const Tile w = Paint(word, static_cast<int>(std::lround(kTotalTall * h)));
                    const int over = w.inkW + static_cast<int>(std::lround(kWordGap * h)), wide = all.inkW + over;
                    all = Beside(all, w, -over, static_cast<int>(std::lround((1.0f - kTotalTall) * h)));
                    all.inkX -= over, all.inkW = wide;
                }
                Encode(all, *p);
            } else {
                Encode(Paint(shape, p->px), *p);
            }
        }
    });
}
// The piece at `px`, or the nearest size there is (the HUD size changed during a race).
const Piece* Find(uint32_t kind, uint32_t n, int px) {
    const Piece* best = nullptr;
    for (const Piece& p : g_pieces)
        if (p.kind == kind && p.n == n && p.image != 0 && (best == nullptr || std::abs(p.px - px) < std::abs(best->px - px))) best = &p;
    return best;
}

// ---- the panes ----
constexpr const char* kName = "small_hud";
constexpr uint8_t kPassesAlpha = 0x02; // nw4r::lyt::Pane's flag: its alpha is its children's too
// How a pane is drawn off its place: about the piece's middle, in the parent's units.
struct Motion {
    float sx = 1.0f, sy = 1.0f, dx = 0.0f, dy = 0.0f, alpha = 1.0f;
};
enum Element : uint32_t { kPlace, kLap, kFrameNext, kFrameCurr, kCount, kPop, kTime, kElements = kTime + 9 };
struct Change { // a number and when it last changed, in race frames
    int32_t now = -1, before = -1;
    uint32_t at = 0;
    bool moving = false;
};
struct Turn { // the place turning over
    int32_t from = 0, to = 0, next = 0;  // the numbers on its two sides, and one that came while it turned (0: none)
    uint32_t at = 0;                     // when it began
    float scale = 0, glow = 0, dip = 0;  // what was left of the turn before it, over its first frames
    bool on = false, up = false;
    int32_t ghost = 0;                   // the number flying out of the hit (0: none), and since when
    uint32_t ghostAt = 0;
};
struct Screen {
    bool on = false;                     // the new HUD is this screen's
    uint32_t place = 0, lap = 0, item = 0, time = 0; // the controls (0: not in this kind of race)
    uint32_t point = 0, pop = 0;         // a battle's: the player's own count, and its "+1" / "-1"
    uint32_t source = 0;                 // a picture pane of the game's, to make ours from
    std::array<uint32_t, 3> number{};    // the count's digits, from the right
    std::array<uint32_t, 4> popNumber{}; // the pop's, its sign last
    std::array<uint32_t, 2> stack{};     // two TVs: the count's coin stack, five coins a picture
    std::array<uint32_t, kElements> panes{};
    uint32_t coins = 0;                  // the stack's own pane, over the coins' (their shadow)
    Change placeWas, lapWas, countWas;
    Turn turn;
    uint32_t placeDrawn = 0, lapDrawn = 0; // which of the HUD's draws they last were: the place goes over the lap
    uint32_t block = 0;                  // guest memory for the turn's drawing: a DrawInfo and two projections
};
std::array<Screen, kMaxScreens> g_screens{};
// What a battle shows once a display: its clock and the teams' scores.
struct Shared {
    uint32_t time = 0, total = 0;        // the controls
    std::array<uint32_t, 9> clock{};     // the panes
    std::array<uint32_t, 3> red{}, blue{};
    uint32_t dash = 0;
};
Shared g_shared;
bool g_battle = false, g_coins = false;  // this race is a battle; Coin Runners
uint32_t g_page = 0;      // the HUD page the controls belong to (0: off)
struct Seen {             // the game's textures met this race, and the number each shows
    uint32_t image = 0;
    int32_t number = -1;
};
std::array<Seen, 96> g_seen{};
uint32_t g_seenCount = 0;

int32_t NumberOf(uint32_t pane, const std::array<Keys, 2>& sets) {
    const bool place = &sets == &g_placeKeys;
    const uint32_t image = ImageOf(pane);
    if (image == 0) return -1;
    for (uint32_t i = 0; i < g_seenCount; ++i)
        if (g_seen[i].image == image) return g_seen[i].number;
    int32_t number = -1;
    for (const Keys& keys : sets) {
        if (keys.bytes == 0 || number >= 0) continue;
        const uint64_t key = KeyOfGuest(image, keys.bytes);
        for (uint32_t n = 0; n < kPlaces; ++n)
            if (keys.key[n] != 0 && keys.key[n] == key) number = static_cast<int32_t>(n) + (place ? 1 : 0);
    }
    if (number < 0) RT_LOGF("eight-view", "race hud: %s picture %08X not known: the game's own%c", place ? "place" : "digit", image, 10);
    if (g_seenCount < g_seen.size()) g_seen[g_seenCount++] = {image, number};
    return number;
}
int32_t NumberOf(uint32_t pane, bool place) { return NumberOf(pane, place ? g_placeKeys : g_digitKeys); }
// Notes what a number shows; true when it has just changed (not on its first).
bool Note(Change& c, int32_t n) {
    if (n < 0 || n == c.now) return false;
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    c.before = c.now, c.now = n;
    c.moving = c.before >= 0 && race.Valid();
    c.at = race.Valid() ? race.FrameCounter().Get() : 0u;
    return c.moving;
}
// A small landing bounce over 7 frames (60ths of a second) after a change; 1 at rest.
float Bounce(Change& c) {
    if (!c.moving) return 1.0f;
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    const uint32_t now = race.Valid() ? race.FrameCounter().Get() : 0u;
    if (now < c.at || now - c.at >= 7) return c.moving = false, 1.0f;
    constexpr float kTo[] = {1.08f, 1.042f, 1.003f, 0.965f, 0.99f, 1.015f, 1.0075f};
    return kTo[now - c.at];
}

bool HasName(uint32_t p) {
    for (uint32_t i = 0; kName[i] != 0; ++i)
        if (Memory::Read8(p + 0xBC + i) != static_cast<uint8_t>(kName[i])) return false;
    return true;
}
void Show(uint32_t pane, bool shown) {
    Pane p(pane);
    p.Flags().Set(static_cast<uint8_t>(shown ? p.Flags().Get() | Pane::kFlagVisible : p.Flags().Get() & ~Pane::kFlagVisible));
}
void Hide(uint32_t pane) {
    if (pane != 0 && HasName(pane)) Show(pane, false);
}

// ---- the colours ----
struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
};
// What a piece's pixels are mixed from. `add` is laid over all of it: with the others black, one flat colour in its shape.
struct Tone {
    Rgb deep, lit, rim, add;
};
constexpr Rgb kWhite{255, 255, 255};
constexpr Tone Flat(Rgb c) { return {{}, {}, {}, c}; }
// Each player's (and each team's) shaded and lit colour and its light end. The lit one is as bright as the game's own solid
// numbers and words, and each has a shade that stays its own hue: one colour times grey made yellow olive and every one
// darker than the game's. The rim is the light end, most of half way on to white.
constexpr Rgb RimOf(Rgb light) {
    const auto up = [](uint8_t v) { return static_cast<uint8_t>(v + (255 - v) * 45 / 100); };
    return {up(light.r), up(light.g), up(light.b)};
}
constexpr Tone Toned(Rgb deep, Rgb lit, Rgb light) { return {deep, lit, RimOf(light), {}}; }
constexpr Tone kTones[] = {
    Toned({209, 154, 30}, {255, 235, 61}, {255, 250, 120}),   // 1 yellow
    Toned({41, 144, 219}, {55, 185, 252}, {150, 230, 255}),   // 2 blue
    Toned({207, 57, 116}, {253, 78, 141}, {255, 175, 195}),   // 3 pink
    Toned({40, 176, 69}, {57, 214, 84}, {160, 250, 165}),     // 4 green
    Toned({133, 84, 215}, {170, 112, 255}, {212, 178, 255}),  // 5 purple
    Toned({213, 120, 44}, {255, 170, 66}, {255, 208, 130}),   // 6 orange
    Toned({24, 162, 150}, {34, 204, 178}, {140, 240, 222}),   // 7 teal
    Toned({209, 106, 169}, {255, 143, 202}, {255, 190, 226}), // 8 light pink
    Toned({156, 92, 47}, {184, 118, 63}, {224, 180, 132}),    // 9 brown
    Toned({128, 188, 47}, {181, 234, 63}, {222, 255, 150}),   // 10 lime
    Toned({174, 174, 182}, {212, 212, 218}, {255, 255, 255}), // 11 white
    Toned({101, 103, 119}, {123, 125, 141}, {190, 192, 208}), // 12 black
    Toned({197, 40, 39}, {240, 57, 55}, {255, 160, 150}),     // the red team
    Toned({41, 109, 214}, {56, 142, 251}, {150, 205, 255}),   // the blue team
};
static_assert(std::size(kTones) == kColouredPlayers + 2);
// By who it is, not by what the game's panes hold: a team's colour, or the player's own number's (in sudden death too).
const Tone& ToneOf(uint32_t owner) {
    const mkw::Racedata racedata = mkw::Racedata::Get();
    const int32_t racer = ScreenRacerAt(owner);
    if (racedata.Valid() && racer >= 0 && racer < static_cast<int32_t>(mkw::kRacerCount)) {
        if (const uint32_t team = racedata.Race().Player(static_cast<uint32_t>(racer)).Team().Get(); team < 2) return kTones[kColouredPlayers + team];
    }
    return kTones[front_end::OwnNumber(owner) % kColouredPlayers];
}
// The material: three stages in place of the layout's own two colours. The texture's red goes from the shaded colour to the
// lit one, its green from there to the rim's, its blue is the level, its alpha the cover.
constexpr uint32_t kMatTevColours = 0x10, kMatTevK = 0x28, kMatCounts = 0x38; // nw4r::lyt::Material (SetupGX 80081210)
bool SetStages(CpuContext* ctx, uint32_t mat) {
    const uint32_t gx = Memory::Read32(mat + twist_coins::kMatGxMem);
    constexpr uint32_t kMap = 28, kGen = 4, kStages = 3; // bytes: the texture's (kept), its coordinates', 16 a stage
    const uint32_t to = twist_coins::LytAlloc(ctx, kMap + kGen + kStages * 16);
    if (to == 0) return false;
    twist_coins::Copy(to, gx, kMap);
    Memory::Write32(to + kMap, 0x01043C00u); // GX_TG_MTX2x4 from the vertex's, as they are
    // a, b, c, d: (1 - c) a + c b + d. Colours: C0 2, C1 4, C2 6, the last stage 0, the texture 8, K 14, none 15. Alphas: the
    // last stage 0, the texture 4, the vertex 5, none 7.
    struct Stage {
        uint8_t swap, a, b, c, d, aa, ab, ac, ad;
    };
    constexpr Stage kStage[kStages] = {
        {1, 2, 4, 8, 15, 7, 4, 5, 7}, // shaded to lit by red
        {2, 0, 6, 8, 15, 7, 7, 7, 0}, // to the rim by green
        {3, 15, 0, 8, 14, 7, 7, 7, 0} // times blue, and `add`
    };
    for (uint32_t i = 0; i < kStages; ++i) {
        const Stage& s = kStage[i];
        const uint8_t bytes[16] = {0, 4 /*GX_COLOR0A0*/, 0, static_cast<uint8_t>(s.swap << 3), static_cast<uint8_t>(s.a | s.b << 4), static_cast<uint8_t>(s.c | s.d << 4), 0,
                                   1 | 12 << 3 /*clamped; K0*/, static_cast<uint8_t>(s.aa | s.ab << 4), static_cast<uint8_t>(s.ac | s.ad << 4), 0, 1 | 28 << 3 /*K0's alpha*/, 0, 0, 0, 0};
        for (uint32_t b = 0; b < 16; ++b) Memory::Write8(to + kMap + kGen + i * 16 + b, bytes[b]);
    }
    Memory::Write32(mat + twist_coins::kMatGxMem, to);
    for (const uint32_t at : {kMatCounts, kMatCounts + 4}) Memory::Write32(mat + at, 1u << 28 | 1u << 20 | kStages << 9); // textures, coordinates, stages
    return true;
}
void SetTone(uint32_t pane, const Tone& tone) {
    const uint32_t mat = Memory::Read32(pane + 0x28);
    const Rgb regs[3] = {tone.deep, tone.lit, tone.rim};
    for (uint32_t i = 0; i < 3; ++i) {
        const uint16_t c[4] = {regs[i].r, regs[i].g, regs[i].b, 255};
        for (uint32_t k = 0; k < 4; ++k) Memory::Write16(mat + kMatTevColours + i * 8 + k * 2, c[k]);
    }
    Memory::Write32(mat + kMatTevK, uint32_t(tone.add.r) << 24 | uint32_t(tone.add.g) << 16 | uint32_t(tone.add.b) << 8 | 255u);
}
// A pane of ours on `parent`, made from `source`; 0 when it can't be.
uint32_t MakeOurs(CpuContext* ctx, uint32_t ctrl, uint32_t parent, uint32_t source, const Piece& piece) {
    const uint32_t p = twist_coins::MakePicture(ctx, ctrl, parent, source, piece.image, piece.texW, piece.texH, 6 /*RGBA8*/, kName, false);
    return p != 0 && SetStages(ctx, Memory::Read32(p + 0x28)) ? p : 0u;
}
// Which picture `pane` shows, and which of its layers.
void SetPicture(uint32_t pane, const Piece& piece, int layer) {
    const uint32_t gx = Memory::Read32(Memory::Read32(pane + 0x28) + twist_coins::kMatGxMem);
    if (Memory::Read32(gx) != piece.image) {
        Memory::Write32(gx + 0x00, piece.image);
        Memory::Write16(gx + 0x08, static_cast<uint16_t>(piece.texW));
        Memory::Write16(gx + 0x0A, static_cast<uint16_t>(piece.texH));
    }
    const float u1 = static_cast<float>(piece.w) / static_cast<float>(piece.texW), v = static_cast<float>(piece.h) / static_cast<float>(piece.texH);
    const float v0 = static_cast<float>(layer) * v, v1 = v0 + v;
    const float uv[8] = {0.0f, v0, u1, v0, 0.0f, v1, u1, v1};
    const uint32_t tc = Memory::Read32(pane + twist_coins::kPicTexCoords + 4);
    for (uint32_t i = 0; i < 8; ++i) Memory::WriteFloat32(tc + i * 4, uv[i]);
}
constexpr uint32_t kCorner = 0xFFFFFEFFu; // (just off white, so the layout always sends the corners' alpha to the material)

// Shows `piece` (`layer` of it) on a pane hung on `parent` (made from `source`), its top left corner (without the shadow) at
// (x, y) in the parent's units, `ux` by `uy` of them a pixel.
bool Put(CpuContext* ctx, uint32_t ctrl, uint32_t parent, uint32_t source, uint32_t& pane, const Piece& piece, int layer, float x, float y, float ux, float uy,
         const Tone& tone, uint8_t alpha, bool shown, const Motion& m = {}) {
    if (pane != 0 && (Memory::Read32(pane + 0x0C) != parent || !HasName(pane))) pane = 0; // (its layout gone)
    if (pane == 0) pane = MakeOurs(ctx, ctrl, parent, source, piece);
    if (pane == 0) return false;
    shown = shown && m.alpha > 0.0f;
    Show(pane, shown);
    if (!shown) return true;
    const float inkX = x + 0.5f * static_cast<float>(piece.inkW) * ux, inkY = y - 0.5f * static_cast<float>(piece.inkH) * uy; // the piece's middle
    const float offX = 0.5f * static_cast<float>(piece.w) - static_cast<float>(piece.inkX) - 0.5f * static_cast<float>(piece.inkW);
    const float offY = 0.5f * static_cast<float>(piece.h) - static_cast<float>(piece.inkY) - 0.5f * static_cast<float>(piece.inkH);
    // (The layout works the drawn alpha out again after this: a parent that doesn't pass its own on has it copied.)
    const float own = (Pane(parent).Flags().Get() & kPassesAlpha) != 0 ? 255.0f : static_cast<float>(Pane(parent).Alpha().Get());
    SetPicture(pane, piece, layer);
    SetTone(pane, tone);
    for (uint32_t i = 0; i < 4; ++i) Memory::Write32(pane + twist_coins::kPicVtxColours + i * 4, kCorner);
    Pane p(pane);
    p.Width().Set(static_cast<float>(piece.w) * ux);
    p.Height().Set(static_cast<float>(piece.h) * uy);
    p.TransX().Set(inkX + m.dx + offX * ux * m.sx);
    p.TransY().Set(inkY + m.dy - offY * uy * m.sy);
    p.ScaleX().Set(m.sx);
    p.ScaleY().Set(m.sy);
    p.Alpha().Set(static_cast<uint8_t>(std::lround(std::clamp(own * m.alpha, 0.0f, 255.0f))));
    Memory::Write8(pane + twist_digits::kGlbAlpha, static_cast<uint8_t>(std::lround(static_cast<float>(alpha) * std::clamp(m.alpha, 0.0f, 1.0f))));
    return true;
}
Motion Scaled(float k) { return {k, k}; }
// The game's own picture `pane`, not drawn while ours is: by its corners' alpha when ours hang on it, else by no width for
// this draw (drawn clear, the lap's slash and total still filled the depth ours are tested against; hidden by its flag,
// the timer's digits stopped changing; and by the pane's size, not its scale: a battle's scores
// animate theirs as they draw).
std::vector<std::pair<uint32_t, float>> g_flat; // put back by AfterDraw
void SetClear(uint32_t pane, bool clear, bool holdsOurs) {
    if (holdsOurs) {
        for (uint32_t i = 0; i < 4; ++i) Memory::Write8(pane + twist_coins::kPicVtxColours + i * 4 + 3, clear ? 0 : 255);
    } else if (clear) {
        g_flat.push_back({pane, Pane(pane).Width().Get()});
        Pane(pane).Width().Set(0.0f);
    }
}
// ---- where they go ----
// Pixels of the window (both displays' halves side by side when a race has two), y down. The same on every screen: the item
// box top left, the place bottom left over the lap, the coins and their count bottom right, one margin all round.
struct Canvas {
    float w = 1920, h = 1080;            // the whole
    float tv = 1920;                     // one display's width
};
Canvas CanvasNow() {
    float w = 0, h = 0;
    PictureSize(w, h);
    Canvas c;
    if (w <= 0 || h <= 0) return c;
    const bool dual = DualDisplay() && g_state.active;
    c.h = h;
    c.tv = w * (dual && w > 2.6f * h ? 0.5f : 1.0f);
    c.w = dual ? 2.0f * c.tv : c.tv;
    return c;
}
struct Spots {
    float x = 0, y = 0, w = 0, h = 0;    // the part of the player's screen its numbers keep to
    float cellX = 0, cellY = 0, cellW = 0, cellH = 0; // the whole screen's
    int place = 0, lap = 0, count = 0, item = 0, stack = 0, margin = 0, time = 0;
    bool word = false;                   // "LAP" before the lap
    bool right = false;                  // its numbers are on the right: away from the TV's middle, where the shared map, clock and scores are
    int across = 1, down = 1;            // screens side by side, and above each other, on the display
    float PlaceTop() const { return y + h - static_cast<float>(margin + lap + place) - std::round(0.10f * static_cast<float>(place)); }
};
Rect CellShare(uint32_t owner) { // of a layer from -1 to 1 both ways
    if (g_state.active) return CellInLayer(owner, 1.0f, 1.0f);
    const uint32_t scenario = RaceScenario();
    const uint32_t screens = scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get() : 1u;
    if (screens == 2 && TwoPlayerVertical()) return {owner == 0 ? -1.0f : 0.0f, 1.0f, 1.0f, 2.0f};
    return Hud14Region(owner, screens, 1.0f, 1.0f);
}
int OrderStripHalf(int display, int down, int place); // order_strip.part.h: half the height of the faces between the rows, 0 without
Spots SpotsOf(uint32_t owner, const Canvas& c) {
    Spots s;
    const Rect r = CellShare(owner);
    s.x = std::round(0.5f * (r.x + 1.0f) * c.w), s.y = std::round(0.5f * (1.0f - r.top) * c.h);
    s.w = std::round(0.5f * (r.x + r.w + 1.0f) * c.w) - s.x, s.h = std::round(0.5f * (1.0f - r.top + r.h) * c.h) - s.y;
    // The place's height at 1080 lines, by how many screens lie side by side and above each other on the display.
    const int across = static_cast<int>(std::lround(c.tv / s.w)), down = static_cast<int>(std::lround(c.h / s.h));
    const float at1080 = across * down <= 1 ? 190.0f : across * down == 2 ? 150.0f : across * down <= 4 ? 136.0f
                         : down <= 2 ? (across <= 3 ? 126.0f : 112.0f) : (across <= 3 ? 108.0f : 98.0f);
    const float p = std::min({at1080 * c.h / 1080.0f * HudSizeFactor(), s.h / 3.05f, s.w / 3.2f});
    const auto px = [&](float k) { return std::max(4, static_cast<int>(std::lround(k * p))); };
    s.place = px(1.0f), s.lap = px(0.46f * (kTotalTall + kTotalDown)), s.count = px(0.50f), s.item = px(0.98f), s.stack = px(0.56f), s.margin = px(0.24f), s.time = px(64.0f / 190.0f);
    s.across = across, s.down = down;
    if (g_battle) s.count = px(0.85f), s.right = std::fmod(s.x, c.tv) + 0.5f * s.w > 0.55f * c.tv;
    else if (g_screens[owner].place == 0) s.lap = px(0.62f); // (a time trial: it stands alone)
    // (A race too: the shared map lies over the middle screens. Also without a map, so a place is where it always is.)
    if (!g_battle && across >= 2) s.right = std::fmod(s.x, c.tv) + 0.5f * s.w > 0.55f * c.tv;
    s.word = across <= 3 && g_word.has_value();
    // No further out than on a 16:9 TV: on an ultrawide window the corners of a wide screen are out of sight of the kart. A
    // screen that is itself no wider than 16:9 keeps its corners.
    s.cellX = s.x, s.cellW = s.w, s.cellY = s.y, s.cellH = s.h;
    constexpr float kWide = 16.0f / 9.0f;
    const float most = std::round(kWide * std::max(s.h, c.h / static_cast<float>(std::max(1, across))));
    if (s.w > most + 1.0f) s.x += std::round(0.5f * (s.w - most)), s.w = most;
    // Clear of the race order on the line above or under it.
    if (const int half = OrderStripHalf(static_cast<int>((s.cellX + 1.0f) / c.tv), down, s.place); half > 0) {
        const float in = static_cast<float>(std::max(0, half + px(0.07f) - s.margin));
        if (s.cellY > 1.0f) s.y += in, s.h -= in;
        if (s.cellY + s.cellH < c.h - 1.0f) s.h -= in;
    }
    return s;
}
struct Layer { // the layer being drawn: its units a pixel, and where the window's corner is
    float ux = 1, uy = 1, x0 = 0, y0 = 0;
};
Layer LayerNow(const Canvas& c) {
    const float halfW = g_projectionVector[1] != 0.0f ? 1.0f / std::fabs(g_projectionVector[1]) : 416.0f;
    const float halfH = g_projectionVector[3] != 0.0f ? 1.0f / std::fabs(g_projectionVector[3]) : 228.0f;
    return {2.0f * halfW / c.w, 2.0f * halfH / c.h, -halfW, halfH};
}
// A control's root pane, moved for one draw (put back by AfterDraw).
struct Moved {
    uint32_t ctrl = 0, pane = 0;
    float x = 0, y = 0, sx = 1, sy = 1;
} g_moved;
void Move(uint32_t ctrl, float x, float y, float sx, float sy) {
    const uint32_t root = UIControl(ctrl).RootPanePointer().Get();
    Pane p(root);
    if (g_moved.ctrl == 0) g_moved = {ctrl, root, p.TransX().Get(), p.TransY().Get(), p.ScaleX().Get(), p.ScaleY().Get()};
    p.TransX().Set(x), p.TransY().Set(y), p.ScaleX().Set(sx), p.ScaleY().Set(sy);
}
void DrawNumbers(CpuContext* ctx, uint32_t ctrl);
uint32_t g_drawing = 0; // the control of ours being drawn
void AfterDraw(CpuContext* ctx, uint32_t ctrl) {
    if (g_drawing == ctrl) DrawNumbers(ctx, ctrl), g_drawing = 0;
    if (g_moved.ctrl != ctrl) return;
    for (const auto& [pane, width] : g_flat) Pane(pane).Width().Set(width);
    g_flat.clear();
    Pane p(g_moved.pane);
    p.TransX().Set(g_moved.x), p.TransY().Set(g_moved.y), p.ScaleX().Set(g_moved.sx), p.ScaleY().Set(g_moved.sy);
    g_moved = {};
}
// Moves `ctrl` so its root's origin is at pixel (x, y) with `k` pixels to one of its units, and what the game slides it by
// (its "race_null", in and out at the start and the finish) as far as in the game's own layout.
void MoveTo(uint32_t ctrl, uint32_t null, const Canvas& c, float x, float y, float k) {
    const Layer l = LayerNow(c);
    const Pane root(UIControl(ctrl).RootPanePointer().Get()), n(null);
    const float sx = k * l.ux, sy = k * l.uy;
    Move(ctrl, l.x0 + x * l.ux + n.TransX().Get() * (root.ScaleX().Get() - sx), l.y0 - y * l.uy + n.TransY().Get() * (root.ScaleY().Get() - sy), sx, sy);
}

// Which control, on which screen; -1 when it isn't one of ours or the new HUD is off.
int32_t OwnerOf(uint32_t ctrl, Element& what) {
    if (g_page == 0 || !g_inRaceScene || (g_page != g_hudPage && g_page != g_hud14Page)) return -1;
    for (uint32_t o = 0; o < kMaxScreens; ++o) {
        const Screen& s = g_screens[o];
        if (!s.on) continue;
        if (ctrl == s.place) return what = kPlace, static_cast<int32_t>(o);
        if (ctrl == s.lap) return what = kLap, static_cast<int32_t>(o);
        if (ctrl == s.item) return what = kFrameNext, static_cast<int32_t>(o);
        if (ctrl == s.time) return what = kTime, static_cast<int32_t>(o);
        if (ctrl == s.point) return what = kCount, static_cast<int32_t>(o);
        if (ctrl == s.pop) return what = kPop, static_cast<int32_t>(o);
    }
    return -1;
}
bool OnFor(uint32_t owner) { return g_page != 0 && g_inRaceScene && owner < kMaxScreens && g_screens[owner].on; }

// The page asks every control to draw in every layer and every cell's turn: true when `ctrl` really draws in this one.
bool Drawing(CpuContext* ctx, uint32_t ctrl) { return UIControl(ctrl).Pass().Get() == ctx->gpr[4] && UIControl(ctrl).Hidden().Get() == 0; }

// Where the place, the lap and the twist's count with its coins are on each screen, as shares of it (from the left, from the
// bottom): the incoming-item badge keeps clear of them (SmallHudClearOfNumbers).
struct Box {
    float x0 = 0, x1 = 0, y0 = 0, y1 = 0;
};
struct Taken {
    bool on = false;
    Box place, lap, count;
};
std::array<Taken, kMaxScreens> g_taken{};
Box Share(const Spots& s, float left, float top, float w, float h) {
    return {(left - s.cellX) / s.cellW, (left + w - s.cellX) / s.cellW, 1.0f - (top + h - s.cellY) / s.cellH, 1.0f - (top - s.cellY) / s.cellH};
}
uint32_t LapDigit(uint32_t owner) { return FindChildPane(UIControl(g_screens[owner].lap).RootPanePointer().Get(), "race_null"); }
uint32_t Laps() {
    const uint32_t scenario = RaceScenario();
    return scenario != 0 ? mkw::RaceScenario(scenario).Settings().LapCount().Get() : 0u;
}

// ---- the place's turn ----
// THE NUMBERS TO TUNE BY FEEL (the user's pick, Dec 30: mockup place-change-6). When is in 60ths of a second from the change.
struct Key {
    float at, to;
};
constexpr Key kFlipAngle[] = {{0, 0}, {2, -7}, {3, 18}, {4, 56}, {5, 124}, {6, 152}, {7, 168}, {8, 176}, {10, 180}}; // degrees, up for a place won, down for one lost
constexpr Key kFlipLift[] = {{0, 0}, {2, 0}, {6, 1}, {10, 0.25f}, {13, 0}};                                          // off the screen, towards you
constexpr Key kFlipScale[] = {{0, 1}, {2, 0.95f}, {6, 1.14f}, {9, 1.30f}, {12, 0.82f}, {15, 1.07f}, {17, 1}};
constexpr Key kFlipGlow[] = {{2, 0}, {5, 0.10f}, {9, 0.18f}, {12, 0.50f}, {14, 0.22f}, {20, 0}};                      // the face's way to white
constexpr Key kFlipDip[] = {{9, 0}, {12, 0.10f}, {15, -0.02f}, {18, 0}};                                             // down on landing, of the height: a place lost only
constexpr Key kFlipShine[] = {{13, -0.1f}, {26, 1.2f}};                                                              // the white line across the face: a place won only
constexpr float kFlipHit = 11, kGhostFrames = 12;                                                                    // the hit, and the white ghost that flies out of it
constexpr float kGhostFrom = 1.12f, kGhostGrows = 1.48f, kGhostEase = 2.2f, kGhostAlpha = 0.85f, kGhostFade = 1.15f;
constexpr float kFlipThick = 0.115f, kFlipSideLight = 0.62f, kFlipSideDark = 0.46f; // the plate, of the height; its sides, of the shaded colour
constexpr float kFlipFar = 4.2f;                                                    // the eye's distance, of the height
constexpr float kFlipRise = 0.12f, kFlipShadowOut = 0.17f, kFlipShadowFade = 0.4f;  // what a whole lift does: up, the shadow away, and lighter
constexpr float kFlipEdgeFrom = 70, kFlipEdgeTo = 110;                              // degrees never drawn: it would be a dark sliver
constexpr float kFlipShows = 5;                                                     // from here the new number is the one in front
constexpr float kFlipCarry = 6;                                                     // frames in which what was left of the last turn goes
template <size_t N>
float Along(const Key (&k)[N], float t) {
    if (t <= k[0].at) return k[0].to;
    for (size_t i = 1; i < N; ++i)
        if (t <= k[i].at) return k[i - 1].to + (k[i].to - k[i - 1].to) * (t - k[i - 1].at) / (k[i].at - k[i - 1].at);
    return k[N - 1].to;
}
struct Pose {
    float angle = 0, lift = 0, scale = 1, glow = 0, dip = 0, shine = -1;
    bool over = false;
};
Pose PoseAt(const Turn& turn, float t) {
    Pose p;
    p.angle = Along(kFlipAngle, t);
    if (p.angle > kFlipEdgeFrom && p.angle < kFlipEdgeTo) p.angle = p.angle < 90.0f ? kFlipEdgeFrom : kFlipEdgeTo;
    const float left = std::max(0.0f, 1.0f - t / kFlipCarry);
    p.lift = Along(kFlipLift, t), p.scale = Along(kFlipScale, t) + turn.scale * left, p.glow = std::max(Along(kFlipGlow, t), turn.glow * left);
    p.dip = (turn.up ? 0.0f : Along(kFlipDip, t)) + turn.dip * left;
    if (turn.up && t >= kFlipShine[0].at) p.shine = Along(kFlipShine, t);
    p.over = t >= (turn.up ? kFlipShine[1].at : kFlipGlow[std::size(kFlipGlow) - 1].at);
    return p;
}
// The turn's state at the race's clock, after the place `Note`d a change (`changed`) from `before` to `n`. A change while it
// turns: before the old number has gone, the turn ends on the new one instead; later the turn first lands, its number whole
// on screen, and the next begins from there with what is left of its swing. Only the newest waits, so it can't go on for ever.
void Follow(Turn& turn, bool changed, int32_t before, int32_t n, uint32_t now) {
    if (now < turn.at || now < turn.ghostAt) turn = {}; // (the race began again)
    const auto begin = [&](int32_t from, int32_t to, const Pose& was) {
        const int32_t ghost = turn.ghost;
        const uint32_t ghostAt = turn.ghostAt;
        turn = {};
        turn.from = from, turn.to = to, turn.at = now, turn.on = true, turn.up = to < from;
        turn.scale = was.scale - 1.0f, turn.glow = was.glow, turn.dip = was.dip, turn.ghost = ghost, turn.ghostAt = ghostAt;
    };
    if (changed) {
        const float t = static_cast<float>(now - turn.at);
        if (!turn.on) begin(before, n, {});
        else if (t < kFlipShows) turn.to = n;
        else turn.next = n;
    }
    if (turn.on) {
        const float t = static_cast<float>(now - turn.at);
        const Pose p = PoseAt(turn, t);
        if (t >= kFlipHit && t < kFlipHit + kGhostFrames && turn.ghostAt < turn.at + static_cast<uint32_t>(kFlipHit)) turn.ghost = turn.to, turn.ghostAt = turn.at + static_cast<uint32_t>(kFlipHit);
        if (turn.next != 0 && t >= kFlipHit) {
            if (turn.next != turn.to) begin(turn.to, turn.next, p);
            turn.next = 0;
        } else if (p.over) {
            turn.on = false;
        }
    }
    if (turn.ghost != 0 && static_cast<float>(now - turn.ghostAt) >= kGhostFrames) turn.ghost = 0;
}

// What DrawPlace leaves for the draw after the control's own: the game spins and shrinks the whole place at a change, so ours
// isn't one of its panes. It takes only where the control is and how clear.
struct NumberDraw {
    uint32_t after = 0;                  // the control it is drawn after: the place's, or the lap's when that comes later
    uint32_t owner = 0, now = 0, null = 0;
    int wide = 0;                        // of the number the control is placed for
    const Piece* old = nullptr;
    const Piece* shown = nullptr;
    const Piece* ghost = nullptr;
    Spots at;
    Canvas canvas;
};
std::array<NumberDraw, kMaxScreens> g_numberDraws{};

// Draws one pane again and again wherever it is asked, a layer of a piece each time, turned about its level middle line and
// seen from kFlipFar heights away. All in pixels of the piece's own size, y down, from the plate's middle; z away from you.
class Brush {
public:
    Brush(CpuContext* ctx, uint32_t pane, uint32_t block, uint8_t alpha, float high, uint32_t frame)
        : ctx_(ctx), saved_(*ctx), pane_(pane), block_(block), alpha_(alpha), eye_(kFlipFar * high), high_(high), far_((frame & 1u) != 0 ? 64.0f : 1.0f) {
        for (uint32_t i = 0; i < 7; ++i) was_[i] = g_projectionVector[i];
        for (uint32_t i = 0; i < 4; ++i) Memory::Write32(pane + twist_coins::kPicVtxColours + i * 4, kCorner);
        GX__SetZMode_80172824(1, 3 /*GX_LEQUAL*/, 0); // (or what is drawn next, a badge or a name, had holes where the ghost is)
    }
    ~Brush() {
        *ctx_ = saved_;
        GX__SetZMode_80172824(1, 3, 1); // (as Section::Draw sets it for the HUD)
        Flatten();
    }
    // The same without a perspective, for what lies flat on the screen.
    void LookFlat(float x, float y, float ux, float uy, float front) {
        Flatten();
        x_ = x, y_ = y, ux_ = ux, uy_ = uy, front_ = front;
    }
    // The plate's middle at (x, y) in the layer's units, `ux` by `uy` of them a pixel; `front`: how far before the panes, in
    // their own depth, so each part lies over the ones before it.
    void Look(float x, float y, float ux, float uy, float front) {
        const float near = was_[5] * front + was_[6], slope = 2.0f * std::fabs(was_[5]) / high_; // (a height deep: two of the panes' units)
        // (Every other frame from 64 times as far: the picture is the same, but the frame interpolation for fast displays
        // sees that these are not the last frame's, and leaves them: half way between two frames is the edge.)
        const float m[16] = {was_[1] * ux * eye_, 0, -(was_[1] * x + was_[2]), 0, 0, was_[3] * uy * eye_, -(was_[3] * y + was_[4]), 0,
                             0, 0, -near - slope * eye_, -slope * eye_ * eye_ * far_, 0, 0, -1, 0};
        deep_ = true;
        for (uint32_t i = 0; i < 16; ++i) Memory::WriteFloat32(block_ + kMatrix + i * 4, m[i]);
        GX__SetProjection_8017301c(block_ + kMatrix, 0 /*GX_PERSPECTIVE*/);
    }
    void Picture(const Piece& piece, int layer, const Tone& tone) {
        piece_ = &piece, layer_ = layer;
        SetPicture(pane_, piece, layer);
        SetTone(pane_, tone);
        Pane(pane_).Width().Set(static_cast<float>(piece.w)), Pane(pane_).Height().Set(static_cast<float>(piece.h));
        u0_ = 0.5f * static_cast<float>(piece.w) - static_cast<float>(piece.inkX) - 0.5f * static_cast<float>(piece.inkW);
        v0_ = 0.5f * static_cast<float>(piece.h) - static_cast<float>(piece.inkY) - 0.5f * static_cast<float>(piece.inkH);
        lean_ = 0.0f;
    }
    // Only a leaning band of the picture: `mid` and `half` in shares of the way across it (as the mockup's shine).
    void Band(float mid, float half) {
        constexpr float kLean = 0.45f, kPad = 0.16f;
        const float w = static_cast<float>(piece_->inkW), h = static_cast<float>(piece_->inkH), pad = kPad * h, across = w + 2.0f * pad + kLean * (h + 2.0f * pad);
        const float x = mid * across - kLean * (0.5f * h + pad) - pad, wide = 2.0f * half * across; // (the band's middle, half way down)
        Pane(pane_).Width().Set(wide), Pane(pane_).Height().Set(h);
        u0_ = x - 0.5f * w, v0_ = 0.0f, lean_ = kLean;
        const uint32_t tc = Memory::Read32(pane_ + twist_coins::kPicTexCoords + 4);
        const float top = static_cast<float>(piece_->inkY + layer_ * piece_->h);
        for (uint32_t i = 0; i < 4; ++i) {
            const float side = (i & 1u) != 0 ? 0.5f : -0.5f, down = (i & 2u) != 0 ? 0.5f : -0.5f;
            Memory::WriteFloat32(tc + i * 8, (static_cast<float>(piece_->inkX) + x + side * wide - kLean * down * h) / static_cast<float>(piece_->texW));
            Memory::WriteFloat32(tc + i * 8 + 4, (top + (down + 0.5f) * h) / static_cast<float>(piece_->texH));
        }
    }
    // `turn` radians, `z` behind the plate's face, (sx, sy) about its middle, moved (dx, dy).
    void Draw(float turn, float z, float sx, float sy, float alpha, float dx = 0.0f, float dy = 0.0f) {
        const float c = std::cos(turn), s = std::sin(turn);
        const float deep[12] = {sx, sx * lean_, 0, sx * u0_ + dx,
                                0, sy * c, 0, -(sy * (v0_ * c - z * s) + dy),
                                0, s, 1, -(eye_ + v0_ * s + z * c)};
        const float flat[12] = {sx * ux_, sx * lean_ * ux_, 0, x_ + (sx * u0_ + dx) * ux_,
                                0, sy * uy_, 0, y_ - (sy * v0_ + dy) * uy_,
                                0, 0, 1, front_};
        for (uint32_t i = 0; i < 12; ++i) Memory::WriteFloat32(pane_ + twist_digits::kGlbMtx + i * 4, deep_ ? deep[i] * far_ : flat[i]);
        Memory::Write8(pane_ + twist_digits::kGlbAlpha, static_cast<uint8_t>(std::lround(static_cast<float>(alpha_) * std::clamp(alpha, 0.0f, 1.0f))));
        ctx_->gpr[3] = pane_, ctx_->gpr[4] = block_;
        MKW_GUEST_FUNC(8007B220)(ctx_); // nw4r::lyt::Picture::DrawSelf(DrawInfo)
    }
    static constexpr uint32_t kMatrix = 0x60, kVector = 0xA0, kSize = 0xC0; // after the DrawInfo (0x54 bytes, all 0: no view matrix)

private:
    void Flatten() {
        if (!deep_) return;
        deep_ = false;
        for (uint32_t i = 0; i < 7; ++i) Memory::WriteFloat32(block_ + kVector + i * 4, was_[i]);
        GX__SetProjectionv_80173080(block_ + kVector);
    }
    CpuContext* ctx_;
    CpuContext saved_;
    uint32_t pane_, block_;
    uint8_t alpha_;
    float eye_, high_, far_, was_[7]{};
    const Piece* piece_ = nullptr;
    int layer_ = 0;
    float u0_ = 0, v0_ = 0, lean_ = 0;
    bool deep_ = false;
    float x_ = 0, y_ = 0, ux_ = 1, uy_ = 1, front_ = 0;
};
constexpr Rgb Mix(Rgb a, Rgb b, float k) {
    const auto f = [k](uint8_t x, uint8_t y) { return static_cast<uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * k + 0.5f); };
    return {f(a.r, b.r), f(a.g, b.g), f(a.b, b.b)};
}
void DrawNumber(CpuContext* ctx, const NumberDraw& d) {
    Screen& s = g_screens[d.owner];
    const Turn& turn = s.turn;
    const Layer l = LayerNow(d.canvas);
    const float cx = Memory::ReadFloat32(d.null + twist_digits::kGlbMtx + 12), cy = Memory::ReadFloat32(d.null + twist_digits::kGlbMtx + 28); // where the number's middle is
    const float k = static_cast<float>(d.at.place) / static_cast<float>(d.shown->px), ux = k * l.ux, uy = k * l.uy;
    const float high = static_cast<float>(d.shown->inkH);
    const auto shift = [&](const Piece& p) { return 0.5f * static_cast<float>(p.inkW - d.wide) * (d.at.right ? -ux : ux); }; // (they share their left edge, not their middle)
    const Tone& tone = ToneOf(d.owner);
    // Nothing of it outside the player's own screen.
    const int32_t sl = g_scissorLeft, st = g_scissorTop, sw = g_scissorWidth, sh = g_scissorHeight;
    const float ex = g_viewportState[2] / d.canvas.w, ey = g_viewportState[3] / d.canvas.h;
    const float x0 = std::round(g_viewportState[0] + d.at.cellX * ex), y0 = std::round(g_viewportState[1] + d.at.cellY * ey);
    const float x1 = std::round(g_viewportState[0] + (d.at.cellX + d.at.cellW) * ex), y1 = std::round(g_viewportState[1] + (d.at.cellY + d.at.cellH) * ey);
    GX__SetScissor_80173430(static_cast<uint32_t>(std::max(0.0f, x0)), static_cast<uint32_t>(std::max(0.0f, y0)), static_cast<uint32_t>(x1 - std::max(0.0f, x0)),
                            static_cast<uint32_t>(y1 - std::max(0.0f, y0)));
    {
        Brush brush(ctx, s.panes[kPlace], s.block, Memory::Read8(d.null + twist_digits::kGlbAlpha), high, d.now);
        const auto ghost = [&] {
            if (turn.ghost == 0 || d.ghost == nullptr) return;
            const float q = std::clamp(static_cast<float>(d.now - turn.ghostAt) / kGhostFrames, 0.0f, 1.0f);
            const float grown = kGhostFrom + kGhostGrows * (1.0f - std::pow(1.0f - q, kGhostEase));
            brush.LookFlat(cx + shift(*d.ghost), cy, ux, uy, 2.0f);
            brush.Picture(*d.ghost, kInk, Flat(kWhite));
            brush.Draw(0.0f, 0.0f, grown, grown, kGhostAlpha * std::pow(1.0f - q, kGhostFade));
        };
        const Pose p = turn.on ? PoseAt(turn, static_cast<float>(d.now - turn.at)) : Pose{};
        const float turned = p.angle * 3.14159265f / 180.0f * (turn.up ? 1.0f : -1.0f);
        const bool front = p.angle < 90.0f;               // the old number is the one in front
        const Piece& face = turn.on && front ? *d.old : *d.shown;
        const Piece& back = turn.on && front ? *d.shown : *d.old;
        const float t = front ? turned : turned - std::copysign(3.14159265f, turned), steep = std::fabs(std::sin(t));
        const float thick = high * kFlipThick * std::pow(std::min(1.0f, steep * 1.35f), 1.3f);
        const float x = cx + shift(face), y = cy - (p.dip - p.lift * kFlipRise) * high * uy;
        // Its shadow, flat on the screen: as tall as the plate looks, further off and lighter while it is up.
        brush.LookFlat(x, cy - p.dip * high * uy, ux, uy, 1.0f);
        brush.Picture(face, kShadow, tone);
        const float tall = std::max(std::cos(t), 0.9f * kFlipThick * steep), offX = -kShadowX * high, offY = kShadowY * high;
        brush.Draw(0.0f, 0.0f, p.scale, p.scale * tall, 1.0f - kFlipShadowFade * std::min(1.0f, p.lift), offX * (1.0f - p.scale) - kFlipShadowOut * p.lift * high,
                   offY * (1.0f - p.scale * tall) + kFlipShadowOut * p.lift * high);
        ghost();
        // The plate's sides: the number's outline over and over from its back to its front, a pixel or so apart, the back one
        // black and a little larger.
        if (steep > 0.03f) {
            const float apart = std::max(1.2f, high / 160.0f);
            const int layers = std::max(3, static_cast<int>(thick * steep / apart));
            const auto rows = [&](int step, const auto& draw) {
                for (const bool behind : {true, false}) { // (the half nearer the back has the other number's outline while it stands steep)
                    const Piece& shape = behind && steep >= 0.75f ? back : face;
                    bool set = false;
                    for (int i = layers; i >= 0; i -= step) {
                        const float q = static_cast<float>(i) / static_cast<float>(layers);
                        if ((q >= 0.5f) != behind) continue;
                        draw(shape, i, q, set);
                        set = true;
                    }
                }
            };
            constexpr Rgb kBlack{8, 8, 9};
            brush.Look(x, y, ux, uy, 4.0f);
            rows(2, [&](const Piece& shape, int, float q, bool set) {
                if (!set) brush.Picture(shape, kInk, Flat(kBlack));
                brush.Draw(t, thick * q, p.scale * 1.035f, p.scale * 1.035f, 1.0f);
            });
            const Rgb side = Mix({}, tone.deep, (t > 0.0f) == front ? kFlipSideLight : kFlipSideDark);
            brush.Look(x, y, ux, uy, 7.0f);
            rows(1, [&](const Piece& shape, int i, float q, bool set) {
                if (!set || i == layers - 1) brush.Picture(shape, kInk, Flat(i == layers ? kBlack : side));
                brush.Draw(t, thick * q, p.scale, p.scale, 1.0f);
            });
        }
        if (turn.on) brush.Look(x, y, ux, uy, 10.0f);
        else brush.LookFlat(x, y, ux, uy, 3.0f);
        brush.Picture(face, kInk, {Mix(tone.deep, kWhite, p.glow), Mix(tone.lit, kWhite, p.glow), Mix(tone.rim, kWhite, p.glow), {}});
        brush.Draw(t, 0.0f, p.scale, p.scale, 1.0f);
        // (The suffix is white.)
        if (turn.on) brush.Look(x, y, ux, uy, 10.5f);
        else brush.LookFlat(x, y, ux, uy, 3.5f);
        brush.Picture(face, kTail, {{214, 217, 224}, {250, 250, 252}, kWhite, {}});
        brush.Draw(t, 0.0f, p.scale, p.scale, 1.0f);
        if (p.shine > -1.0f) {
            brush.Look(x, y, ux, uy, 11.0f);
            brush.Picture(face, kInk, {kWhite, kWhite, kWhite, {}});
            brush.Band(p.shine, 0.052f);
            brush.Draw(t, 0.0f, p.scale, p.scale, 0.85f);
            brush.Band(p.shine - 0.10f, 0.016f);
            brush.Draw(t, 0.0f, p.scale, p.scale, 0.6f);
        }
    }
    GX__SetScissor_80173430(static_cast<uint32_t>(sl), static_cast<uint32_t>(st), static_cast<uint32_t>(sw), static_cast<uint32_t>(sh));
}
void DrawNumbers(CpuContext* ctx, uint32_t ctrl) {
    for (NumberDraw& d : g_numberDraws) {
        if (d.after != ctrl) continue;
        const NumberDraw now = d;
        d = {};
        DrawNumber(ctx, now);
        return;
    }
}
// MKW_TEST_HUD_PLACE=1 (testing, for pictures): every 3 seconds the place goes from 8th to 7th and back, then up twice
// within 6 frames.
int32_t PlaceForTest(int32_t n, uint32_t now) {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_TEST_HUD_PLACE");
        return v != nullptr && *v == '1';
    }();
    if (!s_on) return n;
    const uint32_t at = now % 180u;
    return at < 45 ? 8 : at < 90 ? 7 : at < 135 ? 8 : at < 141 ? 7 : 6; // won at 45, lost at 90, won twice at 135 and 141
}
// The racer's place now. The game's own picture changes only when its spin has ended, a quarter of a second later: too late for
// a turn that begins as the place changes. `shows`, that picture's, when the race can't say.
int32_t LivePlace(const mkw::Raceinfo& race, uint32_t owner, int32_t shows) {
    const int32_t racer = ScreenRacerAt(owner);
    if (!race.Valid() || race.PlayersArray() == 0 || racer < 0 || racer >= static_cast<int32_t>(mkw::kRacerCount)) return shows;
    const mkw::RaceinfoPlayer player = race.Player(static_cast<uint32_t>(racer));
    const int32_t place = player.Valid() ? static_cast<int32_t>(player.Position().Get()) : 0;
    return place >= 1 && place <= static_cast<int32_t>(kPlaces) ? place : shows;
}

void DrawPlace(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t null = FindChildPane(UIControl(s.place).RootPanePointer().Get(), "race_null");
    const uint32_t position = null != 0 ? FindChildPane(null, "position") : 0u, digit = LapDigit(owner);
    if (position == 0 || KindOf(position) != PaneKind::Picture || digit == 0) return;
    const uint32_t shadow = FindChildPane(null, "position_sha"), flash = FindChildPane(null, "position_l_00");
    const mkw::Raceinfo race = mkw::Raceinfo::Get();
    const uint32_t now = race.Valid() ? race.FrameCounter().Get() : 0u;
    const int32_t shows = NumberOf(position, true), n = shows > 0 ? PlaceForTest(LivePlace(race, owner, shows), now) : shows;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const Piece* piece = n >= 1 ? Find(kPiecePlace, static_cast<uint32_t>(n), at.place) : nullptr;
    bool ok = false;
    if (piece != nullptr) {
        const bool changed = Note(s.placeWas, n) && race.Valid() && race.RaceStage().Get() >= mkw::Raceinfo::kStageRace; // (before the start it is just set)
        Follow(s.turn, changed, s.placeWas.before, n, now);
        // (The root at the number's middle.)
        const float k = static_cast<float>(at.place) / static_cast<float>(piece->px);
        const float w = static_cast<float>(piece->inkW) * k, h = static_cast<float>(piece->inkH) * k;
        const float left = at.right ? at.x + at.w - static_cast<float>(at.margin) - w : at.x + static_cast<float>(at.margin), top = at.PlaceTop();
        MoveTo(s.place, null, canvas, left + 0.5f * w, top + 0.5f * h, 1.0f);
        const auto find = [&](int32_t number) { return number > 0 ? Find(kPiecePlace, static_cast<uint32_t>(number), at.place) : nullptr; };
        // (One pane, never shown by the layout itself: DrawNumber draws with it.)
        ok = Put(ctx, s.place, null, position, s.panes[kPlace], *piece, kInk, 0.0f, 0.0f, 1.0f, 1.0f, kTones[0], 255, false);
        if (ok && s.block == 0) {
            s.block = twist_coins::LytAlloc(ctx, Brush::kSize);
            for (uint32_t i = 0; s.block != 0 && i < Brush::kSize; i += 4) Memory::Write32(s.block + i, 0);
        }
        ok = ok && s.block != 0;
        if (s.turn.on && (find(s.turn.from) == nullptr || find(s.turn.to) == nullptr)) s.turn = {};
        const Piece* to = s.turn.on ? find(s.turn.to) : piece;
        if (ok && twist_digits::ChainVisible(position)) {
            const bool lapLater = s.lapDrawn > s.placeDrawn && UIControl(s.lap).Hidden().Get() == 0; // (the last time round)
            g_numberDraws[owner] = {lapLater ? s.lap : s.place, owner, now, null, piece->inkW, s.turn.on ? find(s.turn.from) : to, to, find(s.turn.ghost), at, canvas};
        }
        g_taken[owner].place = Share(at, left, top, w, h), g_taken[owner].on = true;
    }
    for (const uint32_t p : {position, shadow, flash})
        if (p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, false);
}
void DrawLap(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t digit = LapDigit(owner);
    if (digit == 0 || KindOf(digit) != PaneKind::Picture) return;
    const int32_t n = NumberOf(digit, false);
    const uint32_t laps = Laps();
    bool ok = false;
    if (n >= 1 && laps >= 1 && laps <= 9 && static_cast<uint32_t>(n) <= laps) {
        const Canvas canvas = CanvasNow();
        const Spots at = SpotsOf(owner, canvas);
        if (const Piece* piece = Find(kPieceLap + laps + (at.word ? 128u : 0u), static_cast<uint32_t>(n), at.lap); piece != nullptr) {
            Note(s.lapWas, n);
            const float k = static_cast<float>(at.lap) / static_cast<float>(piece->px);
            const float left = at.right ? at.x + at.w - static_cast<float>(at.margin) - static_cast<float>(piece->inkW) * k : at.x + static_cast<float>(at.margin);
            const float top = at.y + at.h - static_cast<float>(at.margin + at.lap);
            MoveTo(s.lap, digit, canvas, left, top, 1.0f);
            ok = Put(ctx, s.lap, digit, digit, s.panes[kLap], *piece, 0, 0.0f, 0.0f, k, k, ToneOf(owner), Memory::Read8(digit + twist_digits::kGlbAlpha),
                     twist_digits::ChainVisible(digit), Scaled(Bounce(s.lapWas)));
            g_taken[owner].lap = Share(at, left, top, static_cast<float>(piece->inkW) * k, static_cast<float>(piece->inkH) * k);
        }
    }
    if (!ok) Hide(s.panes[kLap]);
    for (const char* name : {"slash", "lap_riight", "lap_text"})
        if (const uint32_t p = FindChildPane(digit, name); p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, false);
    SetClear(digit, ok, true);
}
constexpr float kGlass = 45.2f, kGlassY = 0.75f; // the item window's frame, in its units: round the game's glass, its middle
void DrawFrame(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t null = FindChildPane(UIControl(s.item).RootPanePointer().Get(), "race_null"), digit = s.source;
    if (null == 0 || digit == 0) return;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const Piece* piece = Find(kPieceFrame, 0, at.item);
    if (piece == nullptr) return;
    const float half = 0.5f * static_cast<float>(at.item), k = static_cast<float>(at.item) / kGlass, in = static_cast<float>(at.margin) + half;
    MoveTo(s.item, null, canvas, at.right ? at.x + at.w - in : at.x + in, at.y + in + kGlassY * k, k);
    const std::tuple<Element, const char*, const char*> kBoxes[] = {{kFrameNext, "item_next_null", "hilight_next"}, {kFrameCurr, "item_curr_null", "hilight_curr"}};
    for (const auto& [element, group, glass] : kBoxes) {
        const uint32_t g = FindChildPane(null, group);
        const uint32_t box = g != 0 ? FindChildPane(g, glass) : 0u;
        if (box == 0 || KindOf(box) != PaneKind::Picture) continue;
        const float u = kGlass / static_cast<float>(piece->inkH);
        Put(ctx, s.item, box, digit, s.panes[element], *piece, 0, -0.5f * kGlass, kGlassY + 0.5f * kGlass, u, u, ToneOf(owner), Memory::Read8(box + twist_digits::kGlbAlpha),
            twist_digits::ChainVisible(box));
        // (In front of the glass, or the two flicker into each other as the window rolls to the next item.)
        if (s.panes[element] != 0) Memory::WriteFloat32(s.panes[element] + kPaneZ, 3.0f);
    }
}
// A time in the clock's digits, "2:41.859" (its first 0 left out, its room at the left): every digit has the same room, so
// none moves as others change. Its right end is at `right`; `middle`: its middle instead. True when it is ours.
float ClockWide(int px) {
    const Piece *digit = Find(kPieceClock, 0, px), *sign = Find(kPieceClock, kColon, px);
    return digit != nullptr && sign != nullptr ? static_cast<float>(6 * digit->inkW + 2 * sign->inkW) : 0.0f;
}
bool DrawClock(CpuContext* ctx, uint32_t ctrl, uint32_t* panes, const Canvas& canvas, int px, float right, bool middle, float top, const Tone& tone) {
    const uint32_t null = FindChildPane(UIControl(ctrl).RootPanePointer().Get(), "race_null");
    if (null == 0 || KindOf(null) != PaneKind::Picture) return false;
    // From the right, so each one's shadow is under the next: made first, drawn first.
    const char* const kNames[] = {"time_06", "time_05", "time_04", "coron00", "time_03", "time_02", "coron01", "time_01", nullptr};
    static_assert(std::size(kNames) == kElements - kTime);
    std::array<const Piece*, std::size(kNames)> piece{};
    bool ok = true;
    for (size_t i = 0; i < std::size(kNames); ++i) {
        const uint32_t p = kNames[i] != nullptr ? FindChildPane(null, kNames[i]) : null;
        const int32_t n = i == 3 ? kPoint : i == 6 ? kColon : p != 0 ? NumberOf(p, false) : -1;
        piece[i] = n >= 0 ? Find(kPieceClock, static_cast<uint32_t>(n), px) : nullptr;
        ok = ok && piece[i] != nullptr;
    }
    if (ok) {
        if (middle) right = std::round(right + 0.5f * ClockWide(px));
        MoveTo(ctrl, null, canvas, right, top, 1.0f);
        float x = 0.0f;
        for (size_t i = 0; i < std::size(kNames); ++i) {
            x -= static_cast<float>(piece[i]->inkW);
            const bool shown = twist_digits::ChainVisible(null) && !(i == 8 && piece[i]->n == 0);
            Put(ctx, ctrl, null, null, panes[i], *piece[i], 0, x, 0.0f, 1.0f, 1.0f, tone, Memory::Read8(null + twist_digits::kGlbAlpha), shown);
        }
    } else {
        for (size_t i = 0; i < std::size(kNames); ++i) Hide(panes[i]);
    }
    for (const char* name : kNames)
        if (const uint32_t p = name != nullptr ? FindChildPane(null, name) : 0u; p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, false);
    if (const uint32_t word = FindChildPane(null, "set_p"); word != 0 && KindOf(word) == PaneKind::Picture) SetClear(word, ok, false);
    SetClear(null, ok, true);
    return ok;
}
// One player's race timer, top right.
void DrawTime(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    DrawClock(ctx, s.time, &s.panes[kTime], canvas, at.time, at.x + at.w - static_cast<float>(at.margin), false, at.y + static_cast<float>(at.margin), ToneOf(owner));
}

// ---- battle ----
constexpr float kDigitsMeet = 0.11f; // of their height: how far a digit's side goes under the next one's outline
// Digits and signs side by side. `panes` from the right, so each one's shadow is
// under the one before it.
struct Row {
    std::array<const Piece*, 4> piece{}; // left to right
    size_t count = 0;
    float wide = 0.0f, high = 0.0f;
    bool Add(uint32_t glyph, int px) {
        const Piece* p = count < piece.size() ? Find(kPieceDigit, glyph, px) : nullptr;
        if (p == nullptr) return false;
        wide += static_cast<float>(p->inkW) - (count > 0 ? Meet(*p) : 0.0f);
        piece[count++] = p, high = static_cast<float>(p->inkH);
        return true;
    }
    static float Meet(const Piece& p) { return std::round(kDigitsMeet * static_cast<float>(p.px)); }
    bool Number(int32_t n, int px) { return (n < 10 || Add(static_cast<uint32_t>(n / 10 % 10), px)) && Add(static_cast<uint32_t>(n % 10), px); }
};
// `row` with its top left corner at (x, y), in pixels from `parent`, `scale` about its middle.
template <size_t N>
bool PutRow(CpuContext* ctx, uint32_t ctrl, uint32_t parent, uint32_t source, std::array<uint32_t, N>& panes, const Row& row, float x, float y, const Tone& tone,
            uint8_t alpha, bool shown, float scale = 1.0f, float clear = 1.0f) {
    const float middle = x + 0.5f * row.wide;
    float right = x + row.wide;
    for (size_t i = 0; i < N; ++i) {
        if (i >= row.count) {
            Hide(panes[i]);
            continue;
        }
        const Piece& p = *row.piece[row.count - 1 - i];
        const float w = static_cast<float>(p.inkW);
        right -= w;
        const Motion motion{scale, scale, (right + 0.5f * w - middle) * (scale - 1.0f), 0.0f, clear};
        if (!Put(ctx, ctrl, parent, source, panes[i], p, 0, right, y, 1.0f, 1.0f, tone, alpha, shown, motion)) return false;
        right += Row::Meet(p);
    }
    return true;
}
constexpr uint32_t kBattlePoint = 408; // CtrlRaceBattlePoint: the value it shows
int32_t CountOf(uint32_t ctrl) { return std::clamp(static_cast<int32_t>(Memory::Read32(ctrl + kBattlePoint)), 0, 99); }
// A screen's count and the stack over it: the narrower is centred on the wider, that one's outer side at the margin.
struct Column {
    Row row;
    float middle = 0, half = 0, top = 0; // the count's top
    float stackFoot = 0, stackRoom = 0;  // where the stack stands, and how tall it may be: up to under the item window
    bool stack = false;
};
std::optional<Column> ColumnOf(uint32_t owner, const Spots& at) {
    Column c;
    const int32_t n = CountOf(g_screens[owner].point);
    if (!c.row.Number(n, at.count)) return std::nullopt;
    c.stack = g_coins && n > 0;
    c.half = std::round(0.5f * (c.stack ? std::max(c.row.wide, 0.62f * static_cast<float>(at.place)) : c.row.wide));
    const float margin = static_cast<float>(at.margin);
    c.middle = at.right ? at.x + at.w - margin - c.half : at.x + margin + c.half;
    c.top = at.y + at.h - margin - c.row.high;
    c.stackFoot = c.top - std::round(0.03f * static_cast<float>(at.place));
    c.stackRoom = c.stackFoot - (at.y + margin + 1.10f * static_cast<float>(at.item));
    return c;
}
// Two TVs: the game draws its coin stacks in a layer that only the first TV shows, at that one's size. Here they are the
// pictures the cup twist's stacks are (the same coin, from the disc), at the same place and size.
bool PaintedStacks() { return g_coins && DualDisplay() && g_state.active; }
void DrawStack(CpuContext* ctx, uint32_t owner, uint32_t null, const Spots& at, const Column& c, uint8_t alpha, bool shown) {
    Screen& s = g_screens[owner];
    const twist_coins::Atlas& atlas = twist_coins::g_atlas;
    if (atlas.image == 0 || s.source == 0) return;
    const uint32_t kEach = twist_coins::kMaxCoins, n = c.stack && shown ? static_cast<uint32_t>(std::min(CountOf(s.point), 10)) : 0u; // (ten at most, as the game's)
    const float k = 0.62f * static_cast<float>(at.place) / static_cast<float>(atlas.slots[0].w);
    const float thick = static_cast<float>(atlas.slots[kEach - 1].h - atlas.slots[0].h) / static_cast<float>(kEach - 1);
    const float high = static_cast<float>(atlas.slots[0].h) + thick * static_cast<float>(n > 0 ? n - 1 : 0);
    const float ky = std::min(k, c.stackRoom / high);
    float foot = c.top - c.stackFoot; // (up from the count's top)
    for (uint32_t i = 0; i < s.stack.size(); ++i) { // the lower five first: the others stand on them
        uint32_t& pane = s.stack[i];
        const uint32_t here = std::min(kEach, n > i * kEach ? n - i * kEach : 0u);
        if (pane != 0 && (Memory::Read32(pane + 0x0C) != null || !HasName(pane))) pane = 0;
        if (pane == 0) pane = twist_coins::MakePicture(ctx, s.point, null, s.source, atlas.image, atlas.w, atlas.h, 6 /*RGBA8*/, kName, false);
        if (pane == 0) return;
        Show(pane, here > 0);
        if (here == 0) continue;
        const twist_coins::Atlas::Slot& slot = atlas.slots[here - 1];
        const float h = ky * static_cast<float>(slot.h);
        Pane p(pane);
        p.Width().Set(k * static_cast<float>(slot.w)), p.Height().Set(h);
        p.TransX().Set(0.0f), p.TransY().Set(foot + 0.5f * h), p.ScaleX().Set(1.0f), p.ScaleY().Set(1.0f);
        foot += ky * thick * static_cast<float>(kEach);
        const float u0 = static_cast<float>(slot.x) / static_cast<float>(atlas.w), u1 = static_cast<float>(slot.x + slot.w) / static_cast<float>(atlas.w);
        const float v0 = static_cast<float>(slot.y) / static_cast<float>(atlas.h), v1 = static_cast<float>(slot.y + slot.h) / static_cast<float>(atlas.h);
        const float uv[8] = {u0, v0, u1, v0, u0, v1, u1, v1};
        for (uint32_t j = 0; j < 8; ++j) Memory::WriteFloat32(Memory::Read32(pane + twist_coins::kPicTexCoords + 4) + j * 4, uv[j]);
        for (uint32_t j = 0; j < 4; ++j) Memory::Write32(pane + twist_coins::kPicVtxColours + j * 4, 0xFFFFFF00u | alpha);
    }
}
Layer g_layer;         // the HUD's layer as last drawn, and for which window
Canvas g_layerCanvas;
void DrawCount(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t null = FindChildPane(UIControl(s.point).RootPanePointer().Get(), "race_null");
    const uint32_t text = null != 0 ? FindChildPane(null, "mario_text_red") : 0u;
    if (text == 0) return;
    const Canvas canvas = CanvasNow();
    g_layer = LayerNow(canvas), g_layerCanvas = canvas;
    const Spots at = SpotsOf(owner, canvas);
    const std::optional<Column> c = ColumnOf(owner, at);
    if (!c) return;
    Note(s.countWas, CountOf(s.point));
    MoveTo(s.point, null, canvas, c->middle, c->top, 1.0f);
    if (PaintedStacks()) DrawStack(ctx, owner, null, at, *c, Memory::Read8(null + twist_digits::kGlbAlpha), twist_digits::ChainVisible(text));
    if (!PutRow(ctx, s.point, null, s.source, s.number, c->row, -0.5f * c->row.wide, 0.0f, ToneOf(owner), Memory::Read8(null + twist_digits::kGlbAlpha),
                twist_digits::ChainVisible(text), Bounce(s.countWas)))
        return;
    for (const uint32_t at32 : {kTextBoxColorTop, kTextBoxColorBottom}) Memory::Write32(text + at32, Memory::Read32(text + at32) & 0xFFFFFF00u);
    float tall = c->row.high;
    if (c->stack) { // (the stack's height over its width: the coin's depth and each one's thickness, SmallHudStack)
        const float coins = static_cast<float>(std::min(CountOf(s.point), 10));
        tall += c->top - c->stackFoot + std::min(c->stackRoom, 0.62f * static_cast<float>(at.place) * (0.303f + 0.132f * coins));
    }
    g_taken[owner].count = Share(at, c->middle - c->half, c->top + c->row.high - tall, 2.0f * c->half, tall), g_taken[owner].on = true;
}
// "+1" / "-1", beside the count on the side of the screen's middle. It grows and fades as the game's does.
void DrawPop(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t root = UIControl(s.pop).RootPanePointer().Get(), text = FindChildPane(root, "set_p");
    if (text == 0 || s.point == 0) return;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const std::optional<Column> c = ColumnOf(owner, at);
    // What the game's says.
    Row row;
    const uint32_t buffer = Memory::Read32(text + kTextBoxBuffer), length = Memory::Read16(text + kTextBoxLength);
    int32_t n = 0;
    bool lost = false;
    for (uint32_t i = 0; IsGuestPointer(buffer) && i < length && i < 32; ++i) {
        const uint16_t ch = Memory::Read16(buffer + 2 * i);
        if (ch == 0x1A) i += std::max(1, (Memory::Read16(buffer + 2 * i + 2) >> 8) / 2) - 1; // (a tag, its length in bytes)
        else if (ch == '-' || ch == 0xFF0D || ch == 0x2212) lost = true;
        else if (ch >= '0' && ch <= '9') n = n * 10 + (ch - '0');
    }
    if (!c || n < 1 || n > 99 || !row.Add(lost ? 12 : 11, at.stack) || !row.Number(n, at.stack)) return;
    const Layer l = LayerNow(canvas);
    const float gap = c->half + std::round(0.14f * static_cast<float>(at.place)) + 0.5f * row.wide;
    Move(s.pop, l.x0 + (at.right ? c->middle - gap : c->middle + gap) * l.ux, l.y0 - (c->top + 0.5f * c->row.high) * l.uy, l.ux, l.uy);
    if (!PutRow(ctx, s.pop, root, s.source, s.popNumber, row, -0.5f * row.wide, 0.5f * row.high, ToneOf(owner), 255, twist_digits::ChainVisible(text), Pane(text).ScaleY().Get(),
                static_cast<float>(Pane(text).Alpha().Get()) / 255.0f))
        return;
    for (const uint32_t at32 : {kTextBoxColorTop, kTextBoxColorBottom}) Memory::Write32(text + at32, Memory::Read32(text + at32) & 0xFFFFFF00u);
}
// Where a display's clock and team scores are: top middle, the scores under the clock; one player's top right.
struct SharedSpots {
    bool corner = false;
    float x = 0, clockTop = 0, scoreTop = 0; // `x`: their middle, in the corner the clock's right end
    int clock = 0, score = 0;
};
SharedSpots SharedOf(int display, const Canvas& canvas) {
    Spots at;
    for (uint32_t o = kMaxScreens; o-- > 0;) { // (a display of TV screens alone: the first player's sizes)
        if (!g_screens[o].on) continue;
        const Spots s = SpotsOf(o, canvas);
        if (at.place == 0 || o == 0 || static_cast<int>(s.x / canvas.tv) == display) at = s;
        if (static_cast<int>(s.x / canvas.tv) == display) break;
    }
    const float p = static_cast<float>(at.place);
    const auto px = [p](float k) { return std::max(4, static_cast<int>(std::lround(k * p))); };
    const int screens = at.across * at.down;
    SharedSpots s;
    s.corner = screens <= 1;
    s.clock = s.corner ? at.time : px(0.36f), s.score = px(s.corner ? 0.505f : screens == 2 ? 0.6f : screens <= 4 ? 0.676f : 0.55f);
    const float x0 = static_cast<float>(display) * canvas.tv;
    s.x = s.corner ? at.x + at.w - static_cast<float>(at.margin) : x0 + 0.5f * canvas.tv;
    s.clockTop = s.corner ? static_cast<float>(at.margin) : std::round((screens <= 4 ? 0.19f : 0.163f) * p);
    s.scoreTop = s.clockTop + static_cast<float>(s.clock) + std::round((s.corner ? 0.18f : screens <= 4 ? 0.19f : 0.12f) * p);
    return s;
}
int DisplayDrawn(const Canvas& canvas) { // (each has its own draw: DrawSharedHud's scissor)
    return canvas.w > 1.5f * canvas.tv && static_cast<float>(g_scissorLeft) + 0.5f * static_cast<float>(g_scissorWidth) > g_viewportState[0] + 0.5f * g_viewportState[2] ? 1 : 0;
}
void DrawBattleTime(CpuContext* ctx) {
    const Canvas canvas = CanvasNow();
    const SharedSpots at = SharedOf(DisplayDrawn(canvas), canvas);
    DrawClock(ctx, g_shared.time, g_shared.clock.data(), canvas, at.clock, at.x, !at.corner, at.clockTop, kTones[0]);
}
void DrawScores(CpuContext* ctx) {
    const uint32_t null = FindChildPane(UIControl(g_shared.total).RootPanePointer().Get(), "race_null");
    uint32_t source = 0;
    for (const Screen& s : g_screens)
        if (s.on) source = s.source;
    if (null == 0 || source == 0) return;
    const Canvas canvas = CanvasNow();
    const SharedSpots at = SharedOf(DisplayDrawn(canvas), canvas);
    const Piece* dash = Find(kPieceDigit, 12, at.score);
    // The digits the game shows of each, left to right.
    constexpr const char* kPanes[2][3] = {{"red_a", "red_b", "red_c"}, {"blue_a", "blue_b", "blue_c"}};
    Row row[2];
    bool ok = dash != nullptr;
    for (size_t team = 0; team < 2; ++team)
        for (const char* name : kPanes[team])
            if (const uint32_t p = FindChildPane(null, name); p != 0 && (Pane(p).Flags().Get() & Pane::kFlagVisible) != 0) {
                const int32_t n = NumberOf(p, g_teamKeys);
                ok = ok && n >= 0 && row[team].Add(static_cast<uint32_t>(n), at.score);
            }
    if (ok) {
        const float half = 0.5f * static_cast<float>(dash->inkW), gap = half + std::round(0.16f * static_cast<float>(at.score));
        const uint8_t alpha = Memory::Read8(null + twist_digits::kGlbAlpha);
        const bool shown = twist_digits::ChainVisible(null);
        MoveTo(g_shared.total, null, canvas, std::round(at.corner ? at.x - 0.5f * ClockWide(at.clock) : at.x), at.scoreTop, 1.0f);
        ok = PutRow(ctx, g_shared.total, null, source, g_shared.blue, row[1], gap, 0.0f, kTones[kColouredPlayers + 1], alpha, shown) &&
             Put(ctx, g_shared.total, null, source, g_shared.dash, *dash, 0, -half, 0.0f, 1.0f, 1.0f, kTones[10], alpha, shown) &&
             PutRow(ctx, g_shared.total, null, source, g_shared.red, row[0], -gap - row[0].wide, 0.0f, kTones[kColouredPlayers], alpha, shown);
    }
    for (const auto& names : kPanes)
        for (const char* name : names)
            if (const uint32_t p = FindChildPane(null, name); p != 0) SetClear(p, ok, false);
    if (const uint32_t p = FindChildPane(null, "hifun"); p != 0) SetClear(p, ok, false);
}
// Before a control draws (CupTwistBeforeControlDraw).
void BeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    Element what = kElements;
    if (g_battle && g_page != 0 && g_inRaceScene && (ctrl == g_shared.time || ctrl == g_shared.total) && ctrl != 0) {
        if (!Drawing(ctx, ctrl)) return;
        if (ctrl == g_shared.time) DrawBattleTime(ctx);
        else DrawScores(ctx);
        return;
    }
    const int32_t owner = OwnerOf(ctrl, what);
    if (owner < 0 || !Drawing(ctx, ctrl)) return;
    g_drawing = ctrl;
    static uint32_t s_draws = 0;
    Screen& s = g_screens[static_cast<size_t>(owner)];
    if (what == kPlace) DrawPlace(ctx, static_cast<uint32_t>(owner)), s.placeDrawn = ++s_draws;
    if (what == kLap) DrawLap(ctx, static_cast<uint32_t>(owner)), s.lapDrawn = ++s_draws;
    if (what == kFrameNext) DrawFrame(ctx, static_cast<uint32_t>(owner));
    if (what == kTime) DrawTime(ctx, static_cast<uint32_t>(owner));
    if (g_battle && what == kCount) DrawCount(ctx, static_cast<uint32_t>(owner));
    if (g_battle && what == kPop) DrawPop(ctx, static_cast<uint32_t>(owner));
}
// The coins over the count: the stack twist_coins::Show has just put on its pane, moved so it stands `up` pixels (y down, so
// negative) from the root; `k` pixels to one of its units. That pane is drawn first, so it is the shadow; ours over it is
// the stack.
void DrawCoins(CpuContext* ctx, uint32_t ctrl, uint32_t null, Screen& s, uint32_t coins, float k, float up, float bounce) {
    const uint32_t under = twist_coins::PaneOf(ctrl);
    if (s.coins != 0 && (Memory::Read32(s.coins + 0x0C) != null || !HasName(s.coins))) s.coins = 0;
    if (under == 0 || coins == 0 || twist_coins::g_atlas.image == 0) {
        if (s.coins != 0) Show(s.coins, false);
        return;
    }
    if (s.coins == 0) s.coins = twist_coins::MakePicture(ctx, ctrl, null, under, twist_coins::g_atlas.image, twist_coins::g_atlas.w, twist_coins::g_atlas.h, 6 /*RGBA8*/, kName, false);
    if (s.coins == 0) return;
    Pane a(under), b(s.coins);
    const float pad = 2.0f / twist_coins::g_atlas.k; // (clear round the picture)
    const float h = a.Height().Get(), y = -up / k - pad + 0.5f * h;
    b.Width().Set(a.Width().Get()), b.Height().Set(h);
    const uint32_t from = Memory::Read32(under + twist_coins::kPicTexCoords + 4), to = Memory::Read32(s.coins + twist_coins::kPicTexCoords + 4);
    twist_coins::Copy(to, from, 32);
    const float grown = 0.5f * h * (bounce - 1.0f); // (it stays on the count)
    const float cast = 0.055f * 28.0f;
    for (Pane* p : {&a, &b}) {
        const bool shadow = p == &a;
        p->TransX().Set(shadow ? -cast : 0.0f), p->TransY().Set(y + grown - (shadow ? cast : 0.0f));
        p->ScaleX().Set(bounce), p->ScaleY().Set(bounce);
    }
    Show(s.coins, true);
    for (uint32_t i = 0; i < 4; ++i) {
        Memory::Write32(s.coins + twist_coins::kPicVtxColours + i * 4, 0xFFFFFFFFu);
        Memory::Write32(under + twist_coins::kPicVtxColours + i * 4, 0x00000080u);
    }
}
// The cup twist's count with its coins, or its "+1" / "-1" over a full stack of them. False: not ours to draw.
bool ShowCount(CpuContext* ctx, uint32_t ctrl, uint32_t text, uint32_t tile, size_t screen, bool pop) {
    const uint32_t owner = static_cast<uint32_t>(screen);
    if (!OnFor(owner) || !IsGuestPointer(text)) return false;
    if (!Drawing(ctx, ctrl)) return true;
    Screen& s = g_screens[owner];
    const uint32_t root = UIControl(ctrl).RootPanePointer().Get(), digit = LapDigit(owner);
    const uint32_t null = FindChildPane(root, "race_null");
    if ((null == 0 && !pop) || digit == 0) return false;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const Layer l = LayerNow(canvas);
    const Piece *five = Find(kPieceCount, 5, at.count), *piece = Find(kPieceCount, tile, pop ? at.stack : at.count);
    if (five == nullptr || piece == nullptr) return false;
    const float margin = static_cast<float>(at.margin), bottom = at.y + at.h - margin;
    // (`edge`: the column's outer side, `in`: the way from there into the screen.)
    const float edge = at.right ? at.x + margin : at.x + at.w - margin, in = at.right ? 1.0f : -1.0f;
    const float column = edge + in * std::round(0.5f * std::max(static_cast<float>(five->inkW), static_cast<float>(at.stack)));
    const float stackTop = bottom - static_cast<float>(at.count) - std::round(0.05f * static_cast<float>(at.place));
    const Tone& tone = ToneOf(owner);
    if (pop) {
        // Its middle a little over the highest stack. It grows and fades as the game's text does, but stays there: the
        // game's rises through the coins.
        const float w = static_cast<float>(piece->inkW), h = static_cast<float>(piece->inkH);
        const float x = at.right ? std::max(column, edge + 0.5f * w) : std::min(column, edge - 0.5f * w), y = stackTop - static_cast<float>(at.stack) - 0.55f * h - 0.06f * static_cast<float>(at.place);
        Move(ctrl, l.x0 + x * l.ux, l.y0 - y * l.uy, l.ux, l.uy);
        Motion motion = Scaled(Pane(text).ScaleY().Get());
        motion.alpha = static_cast<float>(Pane(text).Alpha().Get()) / 255.0f;
        if (!Put(ctx, ctrl, root, digit, s.panes[kPop], *piece, 0, -0.5f * w, 0.5f * h, 1.0f, 1.0f, tone, 255, twist_digits::ChainVisible(text), motion)) return false;
    } else {
        Note(s.countWas, static_cast<int32_t>(tile));
        const float bounce = Bounce(s.countWas);
        // The root at the column's middle, on the count's top; it slides with the place.
        const float k = static_cast<float>(at.stack) / 28.0f, y = bottom - static_cast<float>(at.count);
        const uint32_t placeRoot = UIControl(s.place).RootPanePointer().Get(), placeNull = FindChildPane(placeRoot, "race_null");
        const float slideX = placeNull != 0 ? Pane(placeNull).TransX().Get() * Pane(placeRoot).ScaleX().Get() : 0.0f;
        const float slideY = placeNull != 0 ? Pane(placeNull).TransY().Get() * Pane(placeRoot).ScaleY().Get() : 0.0f;
        const Pane n(null);
        const float mid = tile == 0 ? edge + in * 0.5f * static_cast<float>(piece->inkW) : column;
        Move(ctrl, l.x0 + mid * l.ux + slideX - n.TransX().Get() * k * l.ux, l.y0 - y * l.uy + slideY - n.TransY().Get() * k * l.uy, k * l.ux, k * l.uy);
        const float w = static_cast<float>(piece->inkW), u = static_cast<float>(at.count) / static_cast<float>(piece->px) / k;
        const uint8_t alpha = Memory::Read8(null + twist_digits::kGlbAlpha);
        if (!Put(ctx, ctrl, null, digit, s.panes[kCount], *piece, 0, -0.5f * w * u, 0.0f, u, u, tone, alpha, twist_digits::ChainVisible(text), Scaled(bounce))) return false;
        DrawCoins(ctx, ctrl, null, s, tile, k, stackTop - y, bounce);
        const float wide = 2.0f * std::fabs(edge - column), tall = tile == 0 ? static_cast<float>(at.count) : bottom - stackTop + static_cast<float>(at.stack);
        g_taken[owner].count = Share(at, at.right ? edge : edge - wide, bottom - tall, wide, tall);
    }
    Memory::Write32(text + kTextBoxColorTop, Memory::Read32(text + kTextBoxColorTop) & 0xFFFFFF00u);
    Memory::Write32(text + kTextBoxColorBottom, Memory::Read32(text + kTextBoxColorBottom) & 0xFFFFFF00u);
    return true;
}
} // namespace small_hud

// Where a slot's coin stack stands (the HUD layout's units), and its model's scale: across, and up.
bool SmallHudStack(uint32_t slot, float out[2], float scale[2]) {
    using namespace small_hud;
    if (!g_battle || !g_coins || g_page == 0 || !OnFor(slot) || g_layer.x0 >= 0.0f) return false; // (no count drawn yet)
    if (PaintedStacks() && twist_coins::g_atlas.image != 0) { // (DrawStack's instead: this one is far outside the picture)
        out[0] = out[1] = 20000.0f, scale[0] = scale[1] = 0.01f;
        return true;
    }
    const std::optional<Column> c = ColumnOf(slot, SpotsOf(slot, g_layerCanvas));
    if (!c) return false;
    // The coin at scale 1, in the layout's units: across, from its back edge to its front one, and thick (the game's own
    // 4-player stack is .25 across and .32 up).
    constexpr float kWide = 144.0f, kDeep = 43.6f, kThick = 14.8f, kUp = 1.28f;
    const float wide = 0.62f * static_cast<float>(SpotsOf(slot, g_layerCanvas).place) * g_layer.ux, n = static_cast<float>(std::clamp(CountOf(g_screens[slot].point), 1, 10)); // (the game stacks ten at most)
    scale[0] = wide / kWide;
    scale[1] = std::min(kUp * scale[0], std::max(0.0f, c->stackRoom * g_layer.uy - kDeep * scale[0]) / (kThick * n)); // (a high one: thinner coins)
    out[0] = g_layer.x0 + c->middle * g_layer.ux;
    out[1] = g_layer.y0 - c->stackFoot * g_layer.uy + 0.34f * kDeep * scale[0]; // (its point: a little behind its front edge)
    return true;
}
} // namespace

#include "order_strip.part.h" // every racer's face between the rows, in race order
namespace {
void small_hud::PaintOrderFace(Piece& p) { order_strip::Paint(p); }
} // namespace

// The race HUD's controls are built (RaceHUD::InitCtrlRaceBase): the art read, the screens noted, and every piece this race
// can show painted at its size, while the race is still loading.
void SmallHudBuilt(CpuContext* ctx, uint32_t page) {
    using namespace small_hud;
    g_page = 0;
    g_screens = {};
    g_taken = {};
    g_moved = {};
    order_strip::g_strips = {};
    g_numberDraws = {};
    g_flat.clear();
    g_flat.reserve(16);
    g_seenCount = 0;
    g_shared = {};
    g_battle = g_coins = false;
    const uint32_t scenario = RaceScenario();
    if (!Wanted() || scenario == 0) return;
    const auto t0 = std::chrono::steady_clock::now();
    const bool grid = g_state.active;
    uint32_t players = 0, time = 0, total = 0;
    for (const HudControl& c : grid ? g_hudControls : g_hud14Controls) {
        if (c.name.rfind("CtrlRaceTime", 0) == 0) time = c.ctrl;
        if (c.name.rfind("total_point", 0) == 0) total = c.ctrl;
        if (c.owner < 0 || c.owner >= static_cast<int32_t>(kMaxScreens)) continue;
        Screen& s = g_screens[static_cast<size_t>(c.owner)];
        if (c.name.rfind("CtrlRaceRankNum", 0) == 0) s.place = c.ctrl;
        if (c.name.rfind("CtrlRaceLap", 0) == 0) s.lap = c.ctrl;
        if (c.name.rfind("CtrlRaceItemWindow", 0) == 0) s.item = c.ctrl;
        if (c.name.rfind("CtrlRacePoint", 0) == 0) s.point = c.ctrl;
        if (c.name.rfind("BattleAddPoint", 0) == 0) s.pop = c.ctrl;
    }
    // A picture of a battle's clock, whose first digit's texels also tell which archive its digits are from.
    const uint32_t clock = time != 0 ? FindPaneDeep(UIControl(time).RootPanePointer().Get(), "time_01") : 0u;
    uint32_t position = 0, digit = 0, word = 0;
    for (size_t o = 0; o < g_screens.size(); ++o) {
        Screen& s = g_screens[o];
        const bool battle = s.place == 0 && s.lap == 0 && s.point != 0 && clock != 0; // (without a lap: battle; a lap and no place: a time trial)
        if (s.item == 0 || (s.lap == 0 && !battle)) {
            s = {};
            continue;
        }
        if (!battle) s.point = s.pop = 0; // (the cup twist's: ShowCount)
        s.on = true;
        s.source = battle ? clock : LapDigit(static_cast<uint32_t>(o));
        if (s.source == 0) return void(g_screens = {});
        g_battle = g_battle || battle;
        ++players;
        if (position == 0 && s.place != 0) position = FindPaneDeep(UIControl(s.place).RootPanePointer().Get(), "position");
        if (digit == 0) digit = s.source;
        if (word == 0 && !battle) word = FindChildPane(digit, "lap_text");
    }
    if (digit == 0) return;
    if (g_battle) g_shared.time = time, g_shared.total = total, g_coins = mkw::RaceScenario(scenario).Settings().BattleType().Get() == 1;
    else if (!grid && players == 1) g_screens[0].time = time;
    if (g_letter == 0 || (position != 0 ? NumberOf(position, true) < 0 : NumberOf(digit, false) < 0 || (word != 0 && !g_wordRead))) {
        g_seenCount = 0;
        if (!LoadNumbers() || !(position != 0 ? LoadPlaces(position) : LoadLetter(digit, word))) {
            RT_LOGF("eight-view", "race hud: the place pictures aren't as expected: the game's own HUD%c", 10);
            return;
        }
        for (size_t i = 0; i < 2; ++i)
            for (uint32_t n = 0; n < 10; ++n) {
                const Bytes d = ReadArt(i == 0 ? 0 : g_letter, kDigitArt, n);
                if (const auto t = Header(d); t) g_digitKeys[i].key[n] = KeyOf(d, *t), g_digitKeys[i].bytes = t->bytes;
            }
        for (size_t i = 0; i < 2; ++i)
            for (uint32_t n = 0; n < 10; ++n) {
                const Bytes d = ReadArt(0, i == 0 ? "game_image/timg/tt_mario_battle_font_red_%02u.tpl" : "game_image/timg/tt_mario_battle_font_blue_%02u.tpl", n);
                if (const auto t = Header(d); t) g_teamKeys[i].key[n] = KeyOf(d, *t), g_teamKeys[i].bytes = t->bytes;
            }
        // The word: the picture the game shows for it.
        g_wordRead = word != 0;
        const uint32_t image = word != 0 ? ImageOf(word) : 0u;
        g_word.reset();
        for (const char* name : kWordArt) {
            const Bytes d = ReadArt(g_letter, name, 0);
            if (Shows(image, d))
                if (const std::optional<Picture> picture = Decode(d)) g_word = SolidWord(Trace(*picture, Lettering::kWord));
        }
        if (g_word && g_word->h == 0) g_word.reset();
        g_pieces.clear();
        RT_LOGF("eight-view", "race hud: places from Race_%c, word %s, letters fitted in %.0f ms%c", g_letter, g_word ? "found" : "not found",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(), 10);
    }
    // What this race needs, from this window's size and its screens.
    const auto t1 = std::chrono::steady_clock::now();
    if (g_pieces.size() > 160) g_pieces.clear();
    g_pieces.reserve(400);
    for (Piece& p : g_pieces) p.image = 0, p.used = false;
    std::vector<Piece*> todo;
    const auto need = [&](uint32_t kind, uint32_t n, int px) {
        for (Piece& p : g_pieces)
            if (p.kind == kind && p.n == n && p.px == px) return void(p.used = true);
        if (g_pieces.size() == g_pieces.capacity()) return;
        Piece p;
        p.kind = kind, p.n = n, p.px = px, p.used = true;
        g_pieces.push_back(std::move(p));
        todo.push_back(&g_pieces.back());
    };
    const Canvas canvas = CanvasNow();
    const uint32_t laps = Laps();
    for (uint32_t o = 0; o < kMaxScreens; ++o) {
        if (!g_screens[o].on) continue;
        const Spots at = SpotsOf(o, canvas);
        for (uint32_t n = 1; n <= kPlaces && g_screens[o].place != 0; ++n) need(kPiecePlace, n, at.place);
        for (uint32_t n = 1; n <= laps && laps <= 9 && !g_battle; ++n) need(kPieceLap + laps + (at.word ? 128u : 0u), n, at.lap);
        need(kPieceFrame, 0, at.item);
        for (uint32_t n = 0; TwistShown() && n <= 5; ++n) need(kPieceCount, n, at.count);
        if (TwistShown()) need(kPieceCount, kPlusOneTile, at.stack), need(kPieceCount, kMinusOneTile, at.stack);
        for (uint32_t n = 0; g_screens[o].time != 0 && g_clock.Good() && n < 12; ++n) need(kPieceClock, n, at.time);
        for (uint32_t n = 0; g_battle && n < 13; ++n) {
            if (n < 10) need(kPieceDigit, n, at.count);
            if (n != 10) need(kPieceDigit, n, at.stack);
        }
    }
    if (g_battle && PaintedStacks()) twist_coins::MakeAtlas(ctx);
    for (int d = 0; g_battle && d < (canvas.w > 1.5f * canvas.tv ? 2 : 1); ++d) {
        const SharedSpots at = SharedOf(d, canvas);
        for (uint32_t n = 0; n < 13; ++n) {
            if (n < 12 && g_clock.Good()) need(kPieceClock, n, at.clock);
            if (n < 10 || n == 12) need(kPieceDigit, n, at.score);
        }
    }
    OrderStripNeeds(canvas, need);
    PaintPieces(todo);
    const auto t2 = std::chrono::steady_clock::now();
    uint32_t bytes = 0, arena = 0, count = 0;
    for (const Piece& p : g_pieces)
        if (p.used) bytes += (static_cast<uint32_t>(p.texels.size()) + 31u) & ~31u, ++count;
    if (!TakeArena(ctx, bytes, arena)) return;
    for (Piece& p : g_pieces) {
        if (!p.used) continue;
        p.image = arena;
        for (size_t i = 0; i + 3 < p.texels.size(); i += 4)
            Memory::Write32(arena + static_cast<uint32_t>(i), uint32_t(p.texels[i]) << 24 | uint32_t(p.texels[i + 1]) << 16 | uint32_t(p.texels[i + 2]) << 8 | p.texels[i + 3]);
        arena += (static_cast<uint32_t>(p.texels.size()) + 31u) & ~31u;
    }
    g_page = page;
    const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    RT_LOGF("eight-view", "race hud: %u screens, place %d px, %u pieces, %.1f MB; art %.0f ms, %zu painted in %.0f ms, put in memory %.0f ms%c", players,
            SpotsOf(0, canvas).place, count, static_cast<double>(bytes) / 1048576.0, ms(t0, t1), todo.size(), ms(t1, t2), ms(t2, std::chrono::steady_clock::now()), 10);
}
// The incoming-item badge of a screen, its centre at share (x, y) of the cell and (hw, hh) half its size: moved sideways,
// towards the middle, by the least that clears the place and the lap, or the count on the other side. Its height and when
// it shows stay the game's.
void SmallHudClearOfNumbers(uint32_t owner, float& x, float y, float hw, float hh) {
    if (!small_hud::OnFor(owner) || !small_hud::g_taken[owner].on) return;
    const small_hud::Taken& d = small_hud::g_taken[owner];
    constexpr float kGap = 0.012f;
    for (int n = 0; n < 2; ++n)
        for (const auto& b : {d.place, d.lap, d.count}) {
            const bool inward = b.x0 + b.x1 < 1.0f; // (it is on the left)
            if (b.x1 <= b.x0 || y + hh <= b.y0 || y - hh >= b.y1 || x + hw <= b.x0 - kGap || x - hw >= b.x1 + kGap) continue;
            x = inward ? b.x1 + kGap + hw : b.x0 - kGap - hw;
        }
}
