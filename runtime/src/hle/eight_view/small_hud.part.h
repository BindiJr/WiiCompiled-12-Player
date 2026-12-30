// Part of eight_view_mode.cpp: the race HUD at every player count (docs/8-player/128-small-screen-hud.md).
// Included once from cup_twist_hud.part.h (after cup_twist_digits.part.h, whose pane helpers it uses), so it is compiled
// in eight_view_mode.cpp. Not a standalone header.
//
// The place, the lap counter, the cup twist's count and "+1" / "-1", the item window's frame and the one-player timer in
// one look and one layout on every screen (user, Dec 29: "one ui across all screen sizes", "plain metal"):
//   - The shapes are the game's own one-player place pictures (tt_position_no_st_64x64_01..12) and digits cut from them,
//     read from the player's disc at run time; nothing of the game's is in the repo. The finish is painted by
//     race_hud_paint.part.h at the size each has on this window, as the HUD is built, on several threads.
//   - Each piece is one pane, its shadow in it; the place's shadow is another, and a third its white ghost. One picture
//     serves every player: its material mixes it from the player's or team's three colours (kTones). They hang on the game's
//     panes, so they slide, spin, flash, fade and pause with them; the game's own pictures are hidden.
//   - Which number to show is read from the picture the game has set (its texels compared once with the disc's), so it
//     changes when the game's does, in the language the game shows.
//   - Where: the control's root pane is moved for its own draw and put back after it.
// F10 > Players > "Race HUD": New or Original, from the next race. MKW_SMALL_HUD=0 or 1 wins for a run.
bool EightPlayerSettingNewRaceHud(); // split_screen_experiment.cpp: [eight_player] new_race_hud
namespace {
namespace small_hud {
using twist_coins::Bytes;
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
// The picture's texels as brightness and alpha (RGB5A3 or IA8).
std::optional<Picture> Decode(const Bytes& d) {
    const std::optional<Tpl> t = Header(d);
    if (!t || (t->format != 5 && t->format != 3)) return std::nullopt;
    Picture p;
    Art& out = p.art;
    std::vector<float>& alpha = p.alpha;
    out.Size(static_cast<int>(t->w), static_cast<int>(t->h));
    alpha.assign(out.l.size(), 0.0f);
    const uint32_t bw = (t->w + 3) / 4;
    for (uint32_t y = 0; y < t->h; ++y)
        for (uint32_t x = 0; x < t->w; ++x) {
            const size_t at = t->data + (size_t(y / 4) * bw + x / 4) * 32 + ((y % 4) * 4 + x % 4) * 2;
            const uint32_t v = twist_coins::Be16(d, at);
            float r, g, b, a = 1.0f;
            if (t->format == 3) {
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
std::array<std::optional<Picture>, kPlaces> g_place;  // 1st-12th
std::array<Art, kGlyphs> g_glyph;                     // faces: 0-9, '/', '+', '-', ':', '.'
std::optional<Picture> g_word;                        // the word LAP (or TOUR, VUELTA)
struct Keys {                                         // pictures' texels, to know which one the game shows
    std::array<uint64_t, kPlaces> key{};
    uint32_t bytes = 0;
};
std::array<Keys, 2> g_placeKeys{};                    // the split screens' places and one player's
std::array<Keys, 2> g_digitKeys{};                    // the lap's and timer's digits (two archives have them)
char g_letter = 0;
bool g_english = false;                               // its places are the ones the digits are cut from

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

// The digits (from whichever language's archive has the English places) and the slash and signs. Once a game.
bool LoadGlyphs() {
    static int s_state = 0;
    if (s_state != 0) return s_state > 0;
    s_state = -1;
    for (const Language& lang : kLanguages) {
        if (lang.one != kTt || ReadArt(lang.letter, kTt, 12).empty()) continue;
        std::array<std::optional<Picture>, kPlaces> pic;
        bool ok = true;
        for (uint32_t n = 2; n <= kPlaces && ok; ++n) ok = n == 11 || (pic[n - 1] = Decode(ReadArt(lang.letter, kTt, n))).has_value();
        for (uint32_t n = 3; n <= 9 && ok; ++n) {
            const std::vector<Art> f = Faces(*pic[n - 1]);
            ok = f.size() == 1;
            if (ok) g_glyph[n] = f[0];
        }
        if (!ok) continue;
        const std::vector<Art> ten = Faces(*pic[9]);
        const std::optional<Art> two = Two(*pic[1], *pic[11]);
        if (ten.size() != 2 || !two) continue;
        g_glyph[1] = ten[0], g_glyph[0] = ten[1], g_glyph[2] = *two;
        // The corners under "rd" and "th" (3, 4 and 6).
        int x0, x1, y0, y1;
        for (const auto& [n, from, to] : {std::tuple{3, 60, 100}, std::tuple{4, 42, 80}, std::tuple{6, 55, 99}}) {
            Art& f = g_glyph[static_cast<size_t>(n)];
            Bounds(f, x0, x1, y0, y1);
            Mend(f, x0 + (x1 - x0) / 2, y0 + (y1 - y0) * from / 100, y0 + (y1 - y0) * to / 100);
        }
        for (size_t i = 0; i < 5; ++i) g_glyph[10 + i] = Drawn("/+-:."[i]);
        RT_LOGF("eight-view", "race hud: digits cut from Race_%c's one-player places%c", lang.letter, 10);
        s_state = 1;
        return true;
    }
    RT_LOGF("eight-view", "race hud: no one-player places on this disc as expected: the game's own numbers%c", 10);
    return false;
}
// The places in the language the game shows: the one whose pictures hold what `position` shows.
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
        for (uint32_t n = 1; n <= kPlaces; ++n)
            if (!(g_place[n - 1] = Decode(ReadArt(lang.letter, lang.one, n)))) return false;
        g_placeKeys = keys, g_letter = lang.letter, g_english = lang.one == kTt;
        return true;
    }
    return false;
}

// ---- the painted pieces ----
constexpr uint32_t kPiecePlace = 1, kPieceCount = 2, kPieceFrame = 3, kPieceDigit = 4, kPieceLap = 16; // + laps, + 128 with the word
constexpr uint32_t kPlusOneTile = 6, kMinusOneTile = 7; // of kPieceCount, after 0-5
// One piece at one size: an RGBA8 texture of how each pixel is mixed (race_hud_paint.part.h's Tile). The place's is two, one
// above the other: its shadow, and the number without it. The others have theirs in it.
constexpr int kShadow = 0, kInk = 1; // the place's layers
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
    if (IsGuestPointer(arena)) return true;
    RT_LOGF("eight-view", "race hud: no memory for its pictures (heap %08X %s, %u free, %u wanted): the game's own HUD%c", heap, open ? "open" : "locked", room, bytes, 10);
    return false;
}
void Encode(const Tile& t, Piece& p) {
    p.w = t.w, p.h = t.h, p.inkX = t.inkX, p.inkY = t.inkY, p.inkW = t.inkW, p.inkH = t.inkH, p.layers = p.kind == kPiecePlace ? 2 : 1;
    p.texW = (static_cast<uint32_t>(t.w) + 3u) & ~3u, p.texH = (static_cast<uint32_t>(p.layers * t.h) + 3u) & ~3u;
    p.texels.assign(size_t(p.texW) * p.texH * 4, 0);
    const auto b = [](float f) { return static_cast<uint8_t>(std::lround(std::clamp(f, 0.0f, 1.0f) * 255.0f)); };
    for (uint32_t layer = 0; layer < static_cast<uint32_t>(p.layers); ++layer)
        for (uint32_t y = 0; y < static_cast<uint32_t>(t.h); ++y)
            for (uint32_t x = 0; x < static_cast<uint32_t>(t.w); ++x) {
                const size_t o = size_t(y) * size_t(t.w) + x;
                const float under = p.layers == 1 || layer == kShadow ? t.shadow[o] : 0.0f, ink = p.layers == 1 || layer == kInk ? t.cover[o] : 0.0f;
                const float alpha = ink + under * (1.0f - ink);
                const uint32_t Y = y + layer * static_cast<uint32_t>(t.h);
                const size_t tile = (size_t(Y / 4) * (p.texW / 4) + x / 4) * 64, in = ((Y % 4) * 4 + x % 4) * 2;
                p.texels[tile + in] = b(alpha), p.texels[tile + in + 1] = b(t.lit[o]);
                p.texels[tile + 32 + in] = b(t.rim[o]), p.texels[tile + 32 + in + 1] = b(alpha > 0.0f ? t.level[o] * ink / alpha : 0.0f);
            }
}
// The lap counter: "1/3", with the word before it at 0.74 of its height, its top 0.22 down.
constexpr float kWordTall = 0.74f, kWordDown = 0.22f, kWordGap = 0.12f;
void PaintPieces(const std::vector<Piece*>& todo) {
    // (By shape: the same one at other sizes is worked out once.)
    std::vector<std::vector<Piece*>> groups;
    for (Piece* p : todo) {
        auto g = std::find_if(groups.begin(), groups.end(), [&](const auto& v) { return v[0]->kind == p->kind && v[0]->n == p->n; });
        if (g == groups.end()) groups.push_back({p});
        else g->push_back(p);
    }
    std::atomic<size_t> next{0};
    const auto work = [&] {
        for (size_t i = next++; i < groups.size(); i = next++) {
            const uint32_t kind = groups[i][0]->kind;
            const int n = static_cast<int>(groups[i][0]->n);
            Shape shape, word;
            if (kind == kPiecePlace) {
                shape = FromPicture(*g_place[size_t(n) - 1], g_english && n == 2 ? &g_glyph[2] : nullptr, n == 1);
            } else if (kind == kPieceCount) {
                shape = FromFaces(n < 6 ? Compose(g_glyph, {n}) : Compose(g_glyph, {n == static_cast<int>(kPlusOneTile) ? 11 : 12, 1}));
            } else if (kind == kPieceDigit) {
                shape = FromFaces(Compose(g_glyph, {n}));
            } else if (kind >= kPieceLap) {
                shape = FromFaces(Compose(g_glyph, {n, 10, static_cast<int>((kind & 127u) - kPieceLap)}));
                if ((kind & 128u) != 0) word = FromPicture(*g_word, nullptr, false);
            }
            for (Piece* p : groups[i]) {
                if (kind == kPieceFrame) {
                    Encode(PaintFrame(p->px), *p);
                } else if (kind == kPieceDigit && n >= 13) { // (the colon and the point, at the digits' scale)
                    Encode(Paint(shape, std::max(3, static_cast<int>(std::lround(static_cast<float>(p->px) * static_cast<float>(shape.h) / (kDigitRows * kUp))))), *p);
                } else if (word.h > 0) {
                    const float h = static_cast<float>(p->px);
                    const Tile digits = Paint(shape, p->px), w = Paint(word, static_cast<int>(std::lround(kWordTall * h)));
                    const int over = w.inkW + static_cast<int>(std::lround(kWordGap * h));
                    Tile both = Beside(digits, w, -over, static_cast<int>(std::lround(kWordDown * h)));
                    both.inkX -= over, both.inkW = digits.inkW + over;
                    Encode(both, *p);
                } else {
                    Encode(Paint(shape, p->px), *p);
                }
            }
        }
    };
    const size_t most = std::min<size_t>(groups.size(), std::clamp(std::thread::hardware_concurrency(), 2u, 10u) - 1);
    std::vector<std::thread> threads;
    for (size_t i = 1; i < most; ++i) threads.emplace_back(work);
    work();
    for (std::thread& t : threads) t.join();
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
enum Element : uint32_t { kPlace, kPlaceShadow, kGhost, kLap, kFrameNext, kFrameCurr, kCount, kPop, kTime, kElements = kTime + 9 };
struct Change { // a number and when it last changed, in race frames
    int32_t now = -1, before = -1;
    uint32_t at = 0;
    bool moving = false;
};
struct Screen {
    uint32_t place = 0, lap = 0, item = 0, time = 0; // the controls
    std::array<uint32_t, kElements> panes{};
    uint32_t coins = 0;                  // the stack's own pane, over the coins' (their shadow)
    Change placeWas, lapWas, countWas;
};
std::array<Screen, kMaxScreens> g_screens{};
uint32_t g_page = 0;      // the HUD page the controls belong to (0: off)
struct Seen {             // the game's textures met this race, and the number each shows
    uint32_t image = 0;
    int32_t number = -1;
};
std::array<Seen, 64> g_seen{};
uint32_t g_seenCount = 0;

int32_t NumberOf(uint32_t pane, bool place) {
    const uint32_t image = ImageOf(pane);
    if (image == 0) return -1;
    for (uint32_t i = 0; i < g_seenCount; ++i)
        if (g_seen[i].image == image) return g_seen[i].number;
    int32_t number = -1;
    for (const Keys& keys : place ? g_placeKeys : g_digitKeys) {
        if (keys.bytes == 0 || number >= 0) continue;
        const uint64_t key = KeyOfGuest(image, keys.bytes);
        for (uint32_t n = 0; n < kPlaces; ++n)
            if (keys.key[n] != 0 && keys.key[n] == key) number = static_cast<int32_t>(n) + (place ? 1 : 0);
    }
    if (number < 0) RT_LOGF("eight-view", "race hud: %s picture %08X not known: the game's own%c", place ? "place" : "digit", image, 10);
    if (g_seenCount < g_seen.size()) g_seen[g_seenCount++] = {image, number};
    return number;
}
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
// the timer's digits stopped changing).
std::vector<std::pair<uint32_t, float>> g_flat; // put back by AfterDraw
void SetClear(uint32_t pane, bool clear, bool holdsOurs) {
    if (holdsOurs) {
        for (uint32_t i = 0; i < 4; ++i) Memory::Write8(pane + twist_coins::kPicVtxColours + i * 4 + 3, clear ? 0 : 255);
    } else if (clear) {
        g_flat.push_back({pane, Pane(pane).ScaleX().Get()});
        Pane(pane).ScaleX().Set(0.0f);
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
    uint32_t w = 0, h = 0;
    AuroraGetSurfaceSize(&w, &h);
    Canvas c;
    if (w == 0 || h == 0) return c;
    const bool dual = DualDisplay() && g_state.active;
    c.h = static_cast<float>(h);
    c.tv = static_cast<float>(w) * (dual && static_cast<float>(w) > 2.6f * static_cast<float>(h) ? 0.5f : 1.0f);
    c.w = dual ? 2.0f * c.tv : c.tv;
    return c;
}
struct Spots {
    float x = 0, y = 0, w = 0, h = 0;    // the player's screen
    int place = 0, lap = 0, count = 0, item = 0, stack = 0, margin = 0, time = 0;
    bool word = false;                   // "LAP" before the lap
    float PlaceTop() const { return y + h - static_cast<float>(margin + lap + place) - std::round(0.05f * static_cast<float>(place)); }
};
Rect CellShare(uint32_t owner) { // of a layer from -1 to 1 both ways
    if (g_state.active) return CellInLayer(owner, 1.0f, 1.0f);
    const uint32_t scenario = RaceScenario();
    const uint32_t screens = scenario != 0 ? mkw::RaceScenario(scenario).ScreenCount().Get() : 1u;
    if (screens == 2 && TwoPlayerVertical()) return {owner == 0 ? -1.0f : 0.0f, 1.0f, 1.0f, 2.0f};
    return Hud14Region(owner, screens, 1.0f, 1.0f);
}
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
    s.place = px(1.0f), s.lap = px(0.42f), s.count = px(0.68f), s.item = px(0.98f), s.stack = px(0.56f), s.margin = px(0.24f), s.time = px(64.0f / 190.0f);
    s.word = across <= 3 && g_word.has_value();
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
void AfterDraw(uint32_t ctrl) {
    if (g_moved.ctrl != ctrl) return;
    for (const auto& [pane, scale] : g_flat) Pane(pane).ScaleX().Set(scale);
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
        if (s.place == 0) continue;
        if (ctrl == s.place) return what = kPlace, static_cast<int32_t>(o);
        if (ctrl == s.lap) return what = kLap, static_cast<int32_t>(o);
        if (ctrl == s.item) return what = kFrameNext, static_cast<int32_t>(o);
        if (ctrl == s.time) return what = kTime, static_cast<int32_t>(o);
    }
    return -1;
}
bool OnFor(uint32_t owner) { return g_page != 0 && g_inRaceScene && owner < kMaxScreens && g_screens[owner].place != 0; }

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
    return {(left - s.x) / s.w, (left + w - s.x) / s.w, 1.0f - (top + h - s.y) / s.h, 1.0f - (top - s.y) / s.h};
}
uint32_t LapDigit(uint32_t owner) { return FindChildPane(UIControl(g_screens[owner].lap).RootPanePointer().Get(), "race_null"); }
uint32_t Laps() {
    const uint32_t scenario = RaceScenario();
    return scenario != 0 ? mkw::RaceScenario(scenario).Settings().LapCount().Get() : 0u;
}

void DrawPlace(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t null = FindChildPane(UIControl(s.place).RootPanePointer().Get(), "race_null");
    const uint32_t position = null != 0 ? FindChildPane(null, "position") : 0u, digit = LapDigit(owner);
    if (position == 0 || KindOf(position) != PaneKind::Picture || digit == 0) return;
    const uint32_t shadow = FindChildPane(null, "position_sha"), flash = FindChildPane(null, "position_l_00");
    const int32_t n = NumberOf(position, true);
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const Piece* piece = n >= 1 ? Find(kPiecePlace, static_cast<uint32_t>(n), at.place) : nullptr;
    bool ok = false;
    if (piece != nullptr) {
        Note(s.placeWas, n);
        // (The root at the number's middle: the game turns and grows its panes about it.)
        const float k = static_cast<float>(at.place) / static_cast<float>(piece->px);
        const float w = static_cast<float>(piece->inkW) * k, h = static_cast<float>(piece->inkH) * k;
        const float left = at.x + static_cast<float>(at.margin), top = at.PlaceTop();
        MoveTo(s.place, null, canvas, left + 0.5f * w, top + 0.5f * h, 1.0f);
        const Tone& tone = ToneOf(owner);
        const uint8_t alpha = Memory::Read8(position + twist_digits::kGlbAlpha);
        const bool shown = twist_digits::ChainVisible(position);
        ok = Put(ctx, s.place, position, position, s.panes[kPlaceShadow], *piece, kShadow, -0.5f * w, 0.5f * h, k, k, tone, alpha, shown) &&
             Put(ctx, s.place, position, position, s.panes[kPlace], *piece, kInk, -0.5f * w, 0.5f * h, k, k, tone, alpha, shown);
        g_taken[owner].place = Share(at, left, top, w, h), g_taken[owner].on = true;
        // The game's flash when a place is won or lost: a white ghost of the number, growing and fading.
        if (ok && flash != 0) {
            Motion ghost;
            ghost.alpha = Pane(flash).Alpha().Get() != 0 ? 0.6f : 0.0f; // (the game's is see-through inside its edge)
            Put(ctx, s.place, flash, flash, s.panes[kGhost], *piece, kInk, -0.5f * w, 0.5f * h, k, k, Flat(kWhite), Memory::Read8(flash + twist_digits::kGlbAlpha),
                twist_digits::ChainVisible(flash), ghost);
        }
    }
    if (!ok) Hide(s.panes[kPlaceShadow]), Hide(s.panes[kPlace]), Hide(s.panes[kGhost]);
    for (const uint32_t p : {position, shadow, flash})
        if (p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, p != shadow);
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
            const float left = at.x + static_cast<float>(at.margin), top = at.y + at.h - static_cast<float>(at.margin + at.lap);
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
    const uint32_t null = FindChildPane(UIControl(s.item).RootPanePointer().Get(), "race_null"), digit = LapDigit(owner);
    if (null == 0 || digit == 0) return;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const Piece* piece = Find(kPieceFrame, 0, at.item);
    if (piece == nullptr) return;
    const float half = 0.5f * static_cast<float>(at.item), k = static_cast<float>(at.item) / kGlass, left = static_cast<float>(at.margin);
    MoveTo(s.item, null, canvas, at.x + left + half, at.y + left + half + kGlassY * k, k);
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
// One player's race timer, top right: "0:13.130", its first 0 left out.
void DrawTime(CpuContext* ctx, uint32_t owner) {
    Screen& s = g_screens[owner];
    const uint32_t null = FindChildPane(UIControl(s.time).RootPanePointer().Get(), "race_null"), digit = LapDigit(owner);
    if (null == 0 || KindOf(null) != PaneKind::Picture || digit == 0) return;
    const Canvas canvas = CanvasNow();
    const Spots at = SpotsOf(owner, canvas);
    const char* const kNames[] = {"time_06", "time_05", "time_04", "coron00", "time_03", "time_02", "coron01", "time_01", nullptr};
    static_assert(std::size(kNames) == kElements - kTime);
    std::array<const Piece*, std::size(kNames)> piece{};
    bool ok = true;
    for (size_t i = 0; i < std::size(kNames); ++i) {
        const uint32_t p = kNames[i] != nullptr ? FindChildPane(null, kNames[i]) : null;
        const int32_t n = i == 3 ? 14 : i == 6 ? 13 : p != 0 ? NumberOf(p, false) : -1;
        piece[i] = n >= 0 ? Find(kPieceDigit, static_cast<uint32_t>(n), at.time) : nullptr;
        ok = ok && piece[i] != nullptr;
    }
    if (ok) {
        const float h = static_cast<float>(at.time);
        float right = 0.0f;
        MoveTo(s.time, null, canvas, at.x + at.w - static_cast<float>(at.margin), at.y + static_cast<float>(at.margin), 1.0f);
        // From the right, so each number's side lies over the next one; every digit has the same room, so none of them moves
        // as others change. The last one's outline is at the margin.
        for (size_t i = 0; i < std::size(kNames); ++i) {
            const Piece& p = *piece[i];
            const bool sign = i == 3 || i == 6;
            const float room = std::round((sign ? 0.32f : 0.62f) * h), w = static_cast<float>(p.inkW);
            const float x = i == 0 ? -w : std::round(right - room + 0.5f * (room - w) + 0.04f * h);
            const float top = sign ? h - static_cast<float>(p.inkH) : 0.0f;
            const bool shown = twist_digits::ChainVisible(null) && !(i == 8 && p.n == 0);
            Put(ctx, s.time, null, digit, s.panes[kTime + i], p, 0, x, -top, 1.0f, 1.0f, ToneOf(owner), Memory::Read8(null + twist_digits::kGlbAlpha), shown);
            right -= i == 0 ? std::round(0.66f * h) : room;
        }
    } else {
        for (size_t i = 0; i < std::size(kNames); ++i) Hide(s.panes[kTime + i]);
    }
    for (const char* name : kNames)
        if (const uint32_t p = name != nullptr ? FindChildPane(null, name) : 0u; p != 0 && KindOf(p) == PaneKind::Picture) SetClear(p, ok, false);
    if (const uint32_t word = FindChildPane(null, "set_p"); word != 0 && KindOf(word) == PaneKind::Picture) SetClear(word, ok, false);
    SetClear(null, ok, true);
}
// Before a control draws (CupTwistBeforeControlDraw).
void BeforeDraw(CpuContext* ctx, uint32_t ctrl) {
    Element what = kElements;
    const int32_t owner = OwnerOf(ctrl, what);
    if (owner < 0 || !Drawing(ctx, ctrl)) return;
    if (what == kPlace) DrawPlace(ctx, static_cast<uint32_t>(owner));
    if (what == kLap) DrawLap(ctx, static_cast<uint32_t>(owner));
    if (what == kFrameNext) DrawFrame(ctx, static_cast<uint32_t>(owner));
    if (what == kTime) DrawTime(ctx, static_cast<uint32_t>(owner));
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
    const float margin = static_cast<float>(at.margin), right = at.x + at.w - margin, bottom = at.y + at.h - margin;
    const float column = right - std::round(0.5f * std::max(static_cast<float>(five->inkW), static_cast<float>(at.stack)));
    const float stackTop = bottom - static_cast<float>(at.count) - std::round(0.03f * static_cast<float>(at.place));
    const Tone& tone = ToneOf(owner);
    if (pop) {
        // Its middle a little over the highest stack. It grows and fades as the game's text does, but stays there: the
        // game's rises through the coins.
        const float w = static_cast<float>(piece->inkW), h = static_cast<float>(piece->inkH);
        const float x = std::min(column, right - 0.5f * w), y = stackTop - static_cast<float>(at.stack) - 0.55f * h - 0.06f * static_cast<float>(at.place);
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
        const float mid = tile == 0 ? right - 0.5f * static_cast<float>(piece->inkW) : column;
        Move(ctrl, l.x0 + mid * l.ux + slideX - n.TransX().Get() * k * l.ux, l.y0 - y * l.uy + slideY - n.TransY().Get() * k * l.uy, k * l.ux, k * l.uy);
        const float w = static_cast<float>(piece->inkW), u = static_cast<float>(at.count) / static_cast<float>(piece->px) / k;
        const uint8_t alpha = Memory::Read8(null + twist_digits::kGlbAlpha);
        if (!Put(ctx, ctrl, null, digit, s.panes[kCount], *piece, 0, -0.5f * w * u, 0.0f, u, u, tone, alpha, twist_digits::ChainVisible(text), Scaled(bounce))) return false;
        DrawCoins(ctx, ctrl, null, s, tile, k, stackTop - y, bounce);
        const float wide = 2.0f * (right - column), tall = tile == 0 ? static_cast<float>(at.count) : bottom - stackTop + static_cast<float>(at.stack);
        g_taken[owner].count = Share(at, right - wide, bottom - tall, wide, tall);
    }
    Memory::Write32(text + kTextBoxColorTop, Memory::Read32(text + kTextBoxColorTop) & 0xFFFFFF00u);
    Memory::Write32(text + kTextBoxColorBottom, Memory::Read32(text + kTextBoxColorBottom) & 0xFFFFFF00u);
    return true;
}
} // namespace small_hud
} // namespace

// The race HUD's controls are built (RaceHUD::InitCtrlRaceBase): the art read, the screens noted, and every piece this race
// can show painted at its size, while the race is still loading.
void SmallHudBuilt(CpuContext* ctx, uint32_t page) {
    using namespace small_hud;
    g_page = 0;
    g_screens = {};
    g_taken = {};
    g_moved = {};
    g_flat.clear();
    g_flat.reserve(16);
    g_seenCount = 0;
    const uint32_t scenario = RaceScenario();
    if (!Wanted() || scenario == 0) return;
    const auto t0 = std::chrono::steady_clock::now();
    const bool grid = g_state.active;
    uint32_t players = 0, time = 0;
    for (const HudControl& c : grid ? g_hudControls : g_hud14Controls) {
        if (c.name.rfind("CtrlRaceTime", 0) == 0) time = c.ctrl;
        if (c.owner < 0 || c.owner >= static_cast<int32_t>(kMaxScreens)) continue;
        Screen& s = g_screens[static_cast<size_t>(c.owner)];
        if (c.name.rfind("CtrlRaceRankNum", 0) == 0) s.place = c.ctrl;
        if (c.name.rfind("CtrlRaceLap", 0) == 0) s.lap = c.ctrl;
        if (c.name.rfind("CtrlRaceItemWindow", 0) == 0) s.item = c.ctrl;
    }
    uint32_t position = 0, digit = 0;
    for (size_t o = 0; o < g_screens.size(); ++o) {
        Screen& s = g_screens[o];
        if (s.place == 0 || s.lap == 0 || s.item == 0) { // (battle and time trials: the game's own)
            s = {};
            continue;
        }
        ++players;
        if (position == 0) position = FindPaneDeep(UIControl(s.place).RootPanePointer().Get(), "position");
        if (digit == 0) digit = FindChildPane(UIControl(s.lap).RootPanePointer().Get(), "race_null");
    }
    if (position == 0 || digit == 0) return;
    if (!grid && players == 1) g_screens[0].time = time;
    if (g_letter == 0 || NumberOf(position, true) < 0) {
        g_seenCount = 0;
        if (!LoadGlyphs() || !LoadPlaces(position)) {
            RT_LOGF("eight-view", "race hud: the place pictures aren't as expected: the game's own HUD%c", 10);
            return;
        }
        for (size_t i = 0; i < 2; ++i)
            for (uint32_t n = 0; n < 10; ++n) {
                const Bytes d = ReadArt(i == 0 ? 0 : g_letter, "game_image/timg/tt_d_number_3d_%02u.tpl", n);
                if (const auto t = Header(d); t) g_digitKeys[i].key[n] = KeyOf(d, *t), g_digitKeys[i].bytes = t->bytes;
            }
        // The word: the picture the game shows for it.
        const uint32_t word = FindChildPane(digit, "lap_text");
        const uint32_t image = word != 0 ? ImageOf(word) : 0u;
        g_word.reset();
        for (const char* name : {"game_image/timg/tt_lap_E.tpl", "game_image/timg/tt_lap_F.tpl", "game_image/timg/tt_lap_S.tpl", "game_image/timg/tt_lap_G.tpl",
                                 "game_image/timg/tt_lap_I.tpl", "game_image/timg/tt_lap_J.tpl"}) {
            const Bytes d = ReadArt(g_letter, name, 0);
            const auto t = Header(d);
            if (t && image != 0 && KeyOfGuest(image, t->bytes) == KeyOf(d, *t)) g_word = Decode(d);
        }
        g_pieces.clear();
        RT_LOGF("eight-view", "race hud: places from Race_%c, word %s%c", g_letter, g_word ? "found" : "not found", 10);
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
        if (g_screens[o].place == 0) continue;
        const Spots at = SpotsOf(o, canvas);
        for (uint32_t n = 1; n <= kPlaces; ++n) need(kPiecePlace, n, at.place);
        for (uint32_t n = 1; n <= laps && laps <= 9; ++n) need(kPieceLap + laps + (at.word ? 128u : 0u), n, at.lap);
        need(kPieceFrame, 0, at.item);
        for (uint32_t n = 0; TwistShown() && n <= 5; ++n) need(kPieceCount, n, at.count);
        if (TwistShown()) need(kPieceCount, kPlusOneTile, at.stack), need(kPieceCount, kMinusOneTile, at.stack);
        for (uint32_t n = 0; g_screens[o].time != 0 && n < kGlyphs; ++n)
            if (n < 10 || n > 12) need(kPieceDigit, n, at.time);
    }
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
        for (const auto& [b, inward] : {std::pair{d.place, true}, std::pair{d.lap, true}, std::pair{d.count, false}}) {
            if (b.x1 <= b.x0 || y + hh <= b.y0 || y - hh >= b.y1 || x + hw <= b.x0 - kGap || x - hw >= b.x1 + kGap) continue;
            x = inward ? b.x1 + kGap + hw : b.x0 - kGap - hw;
        }
}
