// Part of eight_view_menu.cpp, included from menu_front_end.part.h before the pointers: the players' name tags on Join
// (doc 112). Not a standalone header; inside its unnamed namespace.
// Naming is part of joining (the user, Dec 22: people won't name themselves if it feels like work): a controller that
// has played before gets its last tag back; any other's list opens on its own box as it joins, on New tag, and Go waits
// until everyone has picked a name or No tag. Everyone has their own panel, so all 12 can do it at once.
//   - Y (or A on your box) opens the list, at your tag: the pointer or up / down picks a row, left / right jumps a
//     letter, pushing past an end scrolls; A takes it, B closes it. The last row is New tag.
//     (Left / right on the closed box moves the pointer, never the name: the user, Dec 22.)
//   - The letters: one big keyboard for everyone naming (front_end::KeyRect), each with their own pointer, the name in
//     the plate on their own box. The pointer's A or the D-pad's focus presses keys, Y or Shift turns capitals on or
//     off for everyone at once (the user, Dec 22: "everyone on screen would be fighting over" it), a real keyboard types too (into the last panel opened); Start is OK, B takes a letter back,
//     then goes back to the list.
// A tag remembers its player's last character, vehicle, drift and Mii (that also after races as someone else): Characters & Vehicles starts on them, one A from done.
constexpr int kListRows = front_end::kListRows;
struct TagState {
    std::string name;      // the tag ("" none)
    bool list = false;     // the list is open
    int row = 0, top = 0;  // its row (0 No tag, then the tags, then New tag) and first shown row
    uint32_t push = 0;     // frames the pointer has pushed past an end
    uint32_t openedAt = 0; // the page frame the panel opened (a join's A pressed twice isn't a pick)
    bool letters = false;  // the letters are open
    std::string text;
    uint32_t refused = 0;  // frames left of "there already"
};
std::array<TagState, PAD_MAX_CONTROLLERS> g_tags;
int g_typer = -1;           // whose letters a real keyboard types into
uint32_t g_namingRefused = 0; // frames left of Go's "waiting for"
bool g_tagsLoaded = false;

// MKW_TEST_FRONT_END_TAGS=<file>: a test's own tag file; without it tests neither read nor write any.
std::filesystem::path TagsFile() {
    const char* test = EnvSwitches::Get("MKW_TEST_FRONT_END_TAGS");
    if (test != nullptr && *test != 0) return std::filesystem::path(test);
    return RulesFileUsed() ? RulesFile().parent_path() / "name-tags.txt" : std::filesystem::path();
}
void TagsLoad() {
    if (g_tagsLoaded) return;
    g_tagsLoaded = true;
    if (const std::filesystem::path file = TagsFile(); !file.empty()) front_end_profiles::Load(file);
}
// The controller on a port, the same after a restart: its serial number, else the USB port it is in, else the player.
std::string PadKey(uint32_t port) {
    if (!PAD_HLE_TestPadsActive()) {
        const int32_t index = PortPadIndex(port);
        SDL_Gamepad* pad = index >= 0 ? PADGetSDLGamepadForIndex(static_cast<uint32_t>(index)) : nullptr;
        if (pad != nullptr) {
            const char* serial = SDL_GetGamepadSerial(pad);
            if (serial != nullptr && *serial != 0) return std::string("serial ") + serial;
            const char* path = SDL_GetGamepadPath(pad);
            if (path != nullptr && *path != 0) return std::string("path ") + path;
        }
    }
    return "player " + std::to_string(port + 1);
}
bool TagTaken(const std::string& name, uint32_t port) { // (by another player)
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if (p != port && (g_fe.joined >> p & 1u) != 0 && !name.empty() && g_tags[p].name == name) return true;
    }
    return false;
}
// The tag put on a port, with its last picks ("" none: the picks stay as they are).
void TagSet(uint32_t port, const std::string& name) {
    g_tags[port].name = name;
    const int i = name.empty() ? -1 : front_end_profiles::IndexOf(name);
    if (i >= 0) {
        const front_end_profiles::Picks& k = front_end_profiles::All()[static_cast<size_t>(i)].picks;
        if (k.any && k.card < CardCount()) {
            g_fe.card[port] = k.card;
            g_fe.slot[port] = k.slot;
            g_fe.drift[port] = k.drift;
            // (Their Mii too, whoever they raced as last: it is where the chooser opens.)
            g_mii[port] = {};
            if (k.mii >= 0 && static_cast<uint32_t>(k.mii) < MiiListSize()) g_mii[port].index = k.mii;
            if (OnMiiCard(port)) {
                g_mii[port].index = std::max(g_mii[port].index, 0);
                g_mii[port].load = true;
            }
        }
    }
    RT_LOGF("eight-view", "front end: player %u's tag: %s%c", port + 1, name.empty() ? "none" : name.c_str(), 10);
}
// Characters & Vehicles opens: a player whose tag has picks starts on their drift, so one A is all.
void TagsStartPicks() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        const int i = (g_fe.joined >> p & 1u) != 0 && !g_tags[p].name.empty() ? front_end_profiles::IndexOf(g_tags[p].name) : -1;
        if (i < 0 || !front_end_profiles::All()[static_cast<size_t>(i)].picks.any) continue;
        if (OnMiiCard(p) && MiisTaken(p) >= kMaxGameMiis) continue;
        g_fe.stage[p] = kStageDrift;
        RT_LOGF("eight-view", "front end: player %u starts on %s's last picks%c", p + 1, g_tags[p].name.c_str(), 10);
    }
}
// The race starts: each tag keeps what its player picked, each controller its player's tag.
void TagsKeepPicks() {
    if (TagsFile().empty()) return;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0 || LinkedSeatElsewhere(p)) continue; // (another PC's players: not this one's names)
        front_end_profiles::SetLast(PadKey(p), g_tags[p].name);
        if (!g_tags[p].name.empty()) {
            // (Racing as someone else, the Mii they were last seen on; none this time: the one their name has.)
            const int i = front_end_profiles::IndexOf(g_tags[p].name);
            const int32_t had = i >= 0 ? front_end_profiles::All()[static_cast<size_t>(i)].picks.mii : -1;
            const int32_t mii = g_mii[p].index >= 0 ? g_mii[p].index : had;
            front_end_profiles::SetPicks(g_tags[p].name, {true, g_fe.card[p], g_fe.slot[p], g_fe.drift[p], mii});
            if (mii != had) RT_LOGF("eight-view", "front end: player %u's name keeps Mii %d%c", p + 1, mii, 10);
        }
    }
    front_end_profiles::Save();
}
void ListOpen(uint32_t port);
void ListHop(uint32_t port);
void PointerPlace(uint32_t port, int target);
void TagJoined(uint32_t port) {
    TagsLoad();
    g_tags[port] = {};
    const std::string last = front_end_profiles::LastOf(PadKey(port));
    const int i = last.empty() ? -1 : front_end_profiles::IndexOf(last);
    if (i >= 0 && !TagTaken(front_end_profiles::All()[static_cast<size_t>(i)].name, port)) {
        TagSet(port, front_end_profiles::All()[static_cast<size_t>(i)].name);
    } else if (!TagsFile().empty()) { // (a new controller: name yourself; tests without tags don't)
        PointerPlace(port, front_end::kPointBox);
        ListOpen(port);
        g_tags[port].row = static_cast<int>(front_end_profiles::All().size()) + 1;
        ListHop(port);
    }
}

// ---- The list ----
int ListCount() { return static_cast<int>(front_end_profiles::All().size()) + 2; } // No tag, the tags, New tag
int RowOf(uint32_t port) {
    return g_tags[port].name.empty() ? 0 : front_end_profiles::IndexOf(g_tags[port].name) + 1;
}
// Another player's: not to be taken.
bool RowTaken(uint32_t port, int row) {
    return row > 0 && row < ListCount() - 1 && TagTaken(front_end_profiles::All()[static_cast<size_t>(row - 1)].name, port);
}
// Row k of the list as drawn (its last drawn row is always New tag); -1 none.
int ListRowAt(uint32_t port, int k) {
    if (k == kListRows - 1) return ListCount() - 1;
    const int row = g_tags[port].top + k;
    return row < ListCount() - 1 ? row : -1;
}
void ListShowRow(uint32_t port) {
    TagState& t = g_tags[port];
    const int most = std::max(ListCount() - 1 - (kListRows - 1), 0);
    if (t.row < ListCount() - 1) t.top = std::clamp(t.top, t.row - (kListRows - 2), t.row);
    t.top = std::clamp(t.top, 0, most);
}
void ListOpen(uint32_t port) {
    TagState& t = g_tags[port];
    t.list = true;
    t.push = 0;
    t.openedAt = g_fe.pageFrames;
    t.row = RowOf(port);
    t.top = t.row - 1; // (your tag near the middle)
    ListShowRow(port);
    Sfx(kSndOk, port);
    RT_LOGF("eight-view", "front end: player %u's tag list open (%d tags)%c", port + 1, ListCount() - 2, 10);
}

// ---- The letters ----
void PointerHop(uint32_t port, int target);
// Each player's first key, all different: 12 opening it at once don't start in a pile.
constexpr char kFirstKeys[] = "GHUKRLTBYDNS";
int FirstKey(uint32_t port) {
    const std::string_view keys(front_end::kKeyChars);
    return static_cast<int>(keys.find(kFirstKeys[port % 12]));
}
std::array<uint32_t, front_end::kKeys> g_keyPresses{};
std::array<bool, PAD_MAX_CONTROLLERS> g_capitals{}; // each player's own Shift: on as their letters open, then as they leave it
// The Players screen's rename (menu_front_end_players.part.h): this keyboard, for its one player.
int PlayersRenaming(); // the port, -1 nobody
void PlayersKeyPressed(uint32_t port);
void RenameOk(uint32_t port);
void RenameBack(uint32_t port);
bool KeyboardUp() {
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) != 0 && g_tags[p].letters) return true;
    }
    return false;
}
void PointersOffKeyboard();
void ShiftPress(uint32_t port) {
    g_capitals[port] = !g_capitals[port];
    ++g_keyPresses[front_end::kKeyShift];
    Sfx(kSndMove, port);
    RT_LOGF("eight-view", "front end: player %u turned capitals %s for their own letters%c", port + 1, g_capitals[port] ? "on" : "off", 10);
}
void LettersOpen(uint32_t port) {
    TagState& t = g_tags[port];
    g_capitals[port] = true;
    t.list = false;
    t.letters = true;
    t.text.clear();
    t.refused = 0;
    g_typer = static_cast<int>(port);
    PointerHop(port, front_end::kPointKey + FirstKey(port));
    PointersOffKeyboard();
    Sfx(kSndOk, port);
    RT_LOGF("eight-view", "front end: player %u's letters open%c", port + 1, 10);
}
void LettersClose(uint32_t port) {
    g_tags[port].letters = false;
    g_tags[port].text.clear();
    if (g_typer != static_cast<int>(port)) return;
    g_typer = -1;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if (g_tags[p].letters) g_typer = static_cast<int>(p);
    }
}
void LettersType(char c, uint32_t port) {
    TagState& t = g_tags[port];
    if (!front_end_profiles::Allowed(c) || !front_end_profiles::Fits(t.text + c) || (c == ' ' && (t.text.empty() || t.text.back() == ' '))) {
        Sfx(kSndCant, port);
        return;
    }
    t.text += c;
    t.refused = 0;
    PlayersKeyPressed(port);
    Sfx(kSndOk, port);
}
void LettersToList(uint32_t port) {
    if (PlayersRenaming() == static_cast<int>(port)) return RenameBack(port); // (no list there)
    LettersClose(port);
    ListOpen(port);
    ListHop(port);
}
void LettersDelete(uint32_t port) {
    TagState& t = g_tags[port];
    if (t.text.empty()) { // (nothing left: back to the list)
        LettersToList(port);
        return;
    }
    t.text.pop_back();
    t.refused = 0;
    PlayersKeyPressed(port);
    Sfx(kSndBack, port);
}
void LettersOk(uint32_t port) {
    if (PlayersRenaming() == static_cast<int>(port)) return RenameOk(port); // (menu_front_end_players.part.h)
    TagState& t = g_tags[port];
    const std::string name = front_end_profiles::Clean(t.text);
    if (!front_end_profiles::Add(name)) {
        t.refused = name.empty() ? 0 : 150;
        Sfx(kSndCant, port);
        RT_LOGF("eight-view", "front end: player %u's new tag \"%s\" refused%c", port + 1, name.c_str(), 10);
        return;
    }
    RT_LOGF("eight-view", "front end: player %u made the tag \"%s\"%c", port + 1, name.c_str(), 10);
    LettersClose(port);
    TagSet(port, name);
    front_end_profiles::SetLast(PadKey(port), name);
    front_end_profiles::Save();
    Sfx(kSndJoin, port);
    PointerHop(port, front_end::kPointBox);
}
void LettersKey(int key, uint32_t port) {
    if (key != front_end::kKeyShift) ++g_keyPresses[static_cast<size_t>(key)];
    if (key < front_end::kKeyLetters) {
        const char c = front_end::kKeyChars[key];
        LettersType(!g_capitals[port] && c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c, port);
    } else if (key == front_end::kKeyShift) {
        ShiftPress(port);
    } else if (key == front_end::kKeyBack) {
        LettersToList(port);
    } else if (key == front_end::kKeySpace) {
        LettersType(' ', port);
    } else if (key == front_end::kKeyDelete) {
        if (!g_tags[port].text.empty()) LettersDelete(port);
        else Sfx(kSndCant, port);
    } else {
        LettersOk(port);
    }
}
// A real keyboard types into the last letters opened. True while one of its keys is down: a player playing on the
// keyboard has buttons on those keys, so no pad press counts then.
bool KeyboardTyping() {
    static std::array<bool, SDL_SCANCODE_COUNT> s_was{};
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    if (g_typer < 0 || keys == nullptr) return false;
    const uint32_t port = static_cast<uint32_t>(g_typer);
    const SDL_Keymod mod = SDL_GetModState();
    bool down = false;
    for (int sc = SDL_SCANCODE_A; sc < std::min<int>(count, SDL_SCANCODE_COUNT); ++sc) {
        const bool pressed = keys[sc] && !s_was[static_cast<size_t>(sc)];
        s_was[static_cast<size_t>(sc)] = keys[sc];
        if (!keys[sc]) continue;
        const SDL_Keycode key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(sc), mod, false);
        const bool text = key >= 32 && key < 127 && front_end_profiles::Allowed(static_cast<char>(key));
        const bool enter = sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER, back = sc == SDL_SCANCODE_BACKSPACE;
        if (!text && !enter && !back) continue;
        down = true;
        if (!pressed || g_typer != static_cast<int>(port)) continue;
        if (text) LettersType(static_cast<char>(key), port);
        else if (enter) LettersOk(port);
        else if (!g_tags[port].text.empty()) LettersDelete(port);
    }
    return down;
}
// The D-pad on the keyboard: left / right along the row and round; up / down to the key nearest over or under, and round.
int KeyBeside(uint32_t port, int key, uint16_t now) {
    if (key < 0) return FirstKey(port);
    const front_end::PointerRect from = front_end::KeyRect(key);
    const float x = from.x + from.w / 2, top = front_end::KeyRect(0).y;
    const bool along = (now & (PAD_BUTTON_UP | PAD_BUTTON_DOWN)) == 0;
    const auto rowOf = [&](const front_end::PointerRect& r) { return static_cast<int>((r.y - top) / static_cast<float>(front_end::g_join.keyH) + 0.5f); };
    const int row = along ? rowOf(from) : (rowOf(from) + ((now & PAD_BUTTON_DOWN) != 0 ? 1 : 4)) % 5;
    int best = key;
    float least = 1e9f;
    for (int k = 0; k < front_end::kKeys; ++k) {
        const front_end::PointerRect r = front_end::KeyRect(k);
        if (rowOf(r) != row || k == key) continue;
        float d = r.x + r.w / 2 - x;
        if (along) {
            if ((now & PAD_BUTTON_RIGHT) == 0) d = -d;
            if (d < 0) d += 10000; // (behind: only when none is ahead, the furthest first)
        } else {
            d = x >= r.x && x < r.x + r.w ? 0 : std::fabs(d);
        }
        if (d < least) least = d, best = k;
    }
    return best;
}

// ---- Your box ----
void TagTake(uint32_t port, int row) { // (a list's row)
    if (row == ListCount() - 1) {
        LettersOpen(port);
    } else if (RowTaken(port, row)) {
        Sfx(kSndCant, port);
    } else {
        TagSet(port, row == 0 ? std::string() : front_end_profiles::All()[static_cast<size_t>(row - 1)].name);
        g_tags[port].list = false;
        Sfx(kSndOk, port);
        PointerHop(port, front_end::kPointBox);
    }
}
void ListMove(uint32_t port, uint16_t now) {
    TagState& t = g_tags[port];
    const int n = ListCount();
    if ((now & PAD_BUTTON_UP) != 0) t.row = (t.row + n - 1) % n;
    else if ((now & PAD_BUTTON_DOWN) != 0) t.row = (t.row + 1) % n;
    else {
        // The next letter's first tag that way (before the first: No tag; after the last: New tag).
        const bool right = (now & PAD_BUTTON_RIGHT) != 0;
        const auto letter = [&](int row) {
            return row <= 0 || row >= n - 1 ? 0 : std::toupper(static_cast<unsigned char>(front_end_profiles::All()[static_cast<size_t>(row - 1)].name[0]));
        };
        int row = t.row;
        if (right) {
            const int was = letter(row);
            do ++row; while (row < n - 1 && letter(row) == was);
        } else {
            --row;
            while (row > 0 && letter(row - 1) == letter(row)) --row;
        }
        t.row = std::clamp(row, 0, n - 1);
    }
    ListShowRow(port);
    Sfx(kSndMove, port);
}
// B on Join: the player's own letters (one back, then the list) or list first. False: they leave.
bool TagBack(uint32_t port) {
    TagState& t = g_tags[port];
    if (t.letters) {
        LettersDelete(port);
        return true;
    }
    if (t.list) {
        t.list = false;
        PointerHop(port, front_end::kPointBox);
        Sfx(kSndBack, port);
        return true;
    }
    return false;
}
void SwapTags(uint32_t a, uint32_t b) { std::swap(g_tags[a], g_tags[b]); }
uint32_t NamingPorts() {
    uint32_t bits = 0;
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) bits |= (g_fe.joined >> p & 1u) != 0 && (g_tags[p].list || g_tags[p].letters) ? 1u << p : 0u;
    return bits;
}
