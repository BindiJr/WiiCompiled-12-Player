// Part of our front end (menu_front_end.part.h includes it): the main menu's Online (main_menu_ours.part.h; doc 130 section 10).
// Host goes straight to Join, which shows this PC's code (LinkHint; race_link_address.h). Join comes here first: those reached
// before, a pad, Call. Typed with the D-pad, the mouse or a keyboard (Ctrl+V pastes). B takes a digit back, then leaves for the
// main menu, as B on Join does when nobody else is in.
void FrontEndModelsBeforeSection(uint32_t section); // menu_front_end_models.part.h
void FlushSounds(CpuContext* ctx);
struct AddressPage {
    bool wanted = false;  // our page opens here
    std::string text, says;
    uint32_t focus = 0;   // 0-35 the keys (kAddressKeys, six a row), 36 Call, 40+ the ones reached before
    std::string called;   // whom this game called
    bool reached = false; // and it was there
    double calledAt = 0;
    bool loaded = false;
    std::vector<race_link_address::Known> known;
};
AddressPage g_address;
bool g_toMainMenu = false; // (taken where the page has the game's context)
constexpr char kAddressKeys[] = "ABCDEFGHJKLMNPQRSTUVWXYZ2345678901.<";
constexpr uint32_t kAddressCall = 36, kAddressKnown = 40, kAddressColumns = 6, kAddressRows = 6;
constexpr double kNoAnswerSeconds = 6, kNoAnswerAgain = 8; // (then the next thing to look at, every so many seconds)

std::filesystem::path AddressFile() {
    return RulesFileUsed() || EnvSwitches::Get("MKW_TEST_ONLINE") != nullptr ? RulesFile().parent_path() / "online.txt" : std::filesystem::path();
}
void AddressLoad() {
    if (std::exchange(g_address.loaded, true)) return;
    std::ifstream in(AddressFile());
    for (std::string line; std::getline(in, line) && g_address.known.size() < race_link_address::kKnownMost;) {
        const size_t bar = line.find('|');
        const std::string address = race_link_address::Clean(std::string_view(line).substr(0, bar));
        if (!address.empty()) g_address.known.push_back({address, bar == std::string::npos ? std::string() : line.substr(bar + 1)});
    }
}
void AddressReached(const std::string& names) {
    if (g_address.called.empty() || !RaceLinkOn() || RaceLinkSide() != 1) return;
    AddressLoad();
    race_link_address::Reached(g_address.known, g_address.called, names);
    if (AddressFile().empty()) return;
    std::ofstream out(AddressFile(), std::ios::trunc);
    for (const auto& k : g_address.known) out << k.address << '|' << k.names << '\n';
}
void AddressSays(const char* text, uint32_t port) {
    g_address.says = text;
    Sfx(kSndCant, port);
}
void AddressCall(uint32_t port) {
    const std::string address = race_link_address::Called(g_address.text);
    if (address.empty()) {
        return AddressSays(!race_link_address::Numbers(g_address.text) ? g_address.text.size() < race_link_address::kCodeLength ? "A code has five letters and numbers." : "No one has that code. Check it again."
                           : race_link_address::Parse(g_address.text) == 0 ? "An address is four numbers, like 10.0.0.7." : "Only home and private networks can be called.", port);
    }
    if (!RaceLinkOpen(1, address.c_str())) return AddressSays("Another game on this PC is online already.", port);
    g_address.called = address;
    g_address.reached = false;
    g_address.calledAt = NowSeconds();
    g_address.says.clear();
    Sfx(kSndOk, port);
    ++page_change::g_pressed;
    g_fe.screen = kScreenLobby;
    if (g_tags[port].name.empty()) TagJoined(port); // (the list of names, as for anyone who joins)
}
void AddressType(char c, uint32_t port) {
    g_address.says.clear();
    if (c == '<') {
        if (!g_address.text.empty()) g_address.text.pop_back();
        Sfx(kSndBack, port);
    } else {
        Sfx(race_link_address::Type(g_address.text, c) ? kSndMove : kSndCant, port);
    }
}
void AddressPick(uint32_t at, uint32_t port) { // (A, or a click)
    if (at < kAddressCall) {
        g_address.focus = at;
        AddressType(kAddressKeys[at], port);
    } else if (at == kAddressCall) {
        g_address.focus = at;
        AddressCall(port);
    } else if (at - kAddressKnown < g_address.known.size()) {
        g_address.focus = at;
        g_address.text = g_address.known[at - kAddressKnown].address;
        AddressCall(port);
    }
}
void ToMainMenu(uint32_t port) {
    Sfx(kSndBack, port);
    g_toMainMenu = true;
}
void AddressBack(uint32_t port) {
    if (g_address.text.empty()) ToMainMenu(port);
    else AddressType('<', port);
}
void AddressPress(uint32_t port, uint16_t now) {
    if ((now & PAD_BUTTON_B) != 0) return AddressBack(port);
    if ((now & PAD_BUTTON_START) != 0) return AddressCall(port);
    if ((now & PAD_BUTTON_A) != 0) return AddressPick(g_address.focus, port);
    const uint32_t was = g_address.focus, known = static_cast<uint32_t>(g_address.known.size());
    uint32_t& f = g_address.focus;
    const bool up = (now & PAD_BUTTON_UP) != 0, down = (now & PAD_BUTTON_DOWN) != 0, left = (now & PAD_BUTTON_LEFT) != 0, right = (now & PAD_BUTTON_RIGHT) != 0;
    if (f >= kAddressKnown) {
        const uint32_t row = f - kAddressKnown;
        if (up || down) f = kAddressKnown + (row + (down ? 1 : known - 1)) % known;
        else if (left || right) f = row < 4 ? row * kAddressRows / 4 * kAddressColumns + (left ? kAddressColumns - 1 : 0) : kAddressCall;
    } else if (f == kAddressCall) {
        if (up) f = (kAddressRows - 1) * kAddressColumns + 2;
        else if (down) f = 2;
        else if ((left || right) && known != 0) f = kAddressKnown + std::min(4u, known - 1);
    } else {
        const uint32_t row = f / kAddressColumns, column = f % kAddressColumns;
        if (up) f = row == 0 ? kAddressCall : f - kAddressColumns;
        else if (down) f = row + 1 == kAddressRows ? kAddressCall : f + kAddressColumns;
        else if ((left && column == 0) || (right && column + 1 == kAddressColumns)) f = known != 0 ? kAddressKnown + std::min(row * 4 / kAddressRows, known - 1) : row * kAddressColumns + (left ? kAddressColumns - 1 : 0);
        else if (left) --f;
        else if (right) ++f;
    }
    if (f != was) Sfx(kSndMove, port);
}
// A real keyboard (menu_front_end_tags.part.h KeyboardTyping). True while one of its keys is down: no pad press counts then.
bool AddressTyping() {
    static std::array<bool, SDL_SCANCODE_COUNT> s_was{};
    int count = 0;
    const bool* keys = SDL_GetKeyboardState(&count);
    if (g_fe.screen != kScreenAddress || PageChanging() || keys == nullptr) return false;
    const SDL_Keymod mod = SDL_GetModState();
    const uint32_t port = std::min<uint32_t>(Picker(), PAD_MAX_CONTROLLERS - 1);
    bool down = false;
    for (int sc = SDL_SCANCODE_A; sc < std::min<int>(count, SDL_SCANCODE_COUNT); ++sc) {
        const bool pressed = keys[sc] && !s_was[static_cast<size_t>(sc)];
        s_was[static_cast<size_t>(sc)] = keys[sc];
        if (!keys[sc]) continue;
        const SDL_Keycode key = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(sc), static_cast<SDL_Keymod>(mod & ~(SDL_KMOD_SHIFT | SDL_KMOD_CAPS)), false);
        const bool paste = sc == SDL_SCANCODE_V && (mod & SDL_KMOD_CTRL) != 0, enter = sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER,
                   back = sc == SDL_SCANCODE_BACKSPACE;
        const bool letter = key >= 'a' && key <= 'z' && (mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) == 0;
        char c = letter || (key >= '0' && key <= '9') ? static_cast<char>(key) : key == '.' || sc == SDL_SCANCODE_KP_PERIOD ? '.' : '\0';
        if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_0) c = sc == SDL_SCANCODE_KP_0 ? '0' : static_cast<char>('1' + (sc - SDL_SCANCODE_KP_1));
        if (c == 0 && !paste && !enter && !back) continue;
        down = true;
        if (!pressed || g_fe.screen != kScreenAddress) continue;
        if (paste) {
            char* const text = SDL_GetClipboardText();
            const std::string pasted = text != nullptr ? text : "", code = race_link_address::CleanCode(pasted), address = code.empty() ? race_link_address::Clean(pasted) : code;
            SDL_free(text);
            if (address.empty()) AddressSays("There is no code to paste.", port);
            else g_address.text = address, g_address.says.clear(), g_address.focus = kAddressCall, Sfx(kSndOk, port);
        } else if (enter) {
            AddressCall(port);
        } else if (back) {
            if (!g_address.text.empty()) AddressType('<', port);
        } else {
            AddressType(c, port);
        }
    }
    return down;
}
void AddressStep() { // each frame on our page
    if (RaceLinkThere() && !g_address.reached) {
        g_address.reached = true;
        AddressReached("");
    }
}
// Why there will be no race with the game that is there.
std::string LinkRefusal() {
    return RaceLinkOtherFiles() ? "The other game has other course files." : RaceLinkOtherMods() ? "The other game has other mods." : "The other game is another version.";
}
// What a race with it will be like (race_link_line.h LineOf).
std::string LineSays() {
    const std::string ms = std::to_string(std::max(1, static_cast<int>(RaceLinkWay() * 2.0f + 0.5f))) + " ms";
    switch (RaceLinkLine()) {
        case race_link_line::Line::Good: return "Good connection: " + ms + ".";
        case race_link_line::Line::Ok: return "OK connection: " + ms + ".";
        case race_link_line::Line::Slow: return "Slow connection: " + ms + ". Karts will jump around.";
        case race_link_line::Line::Uneven: return "Uneven connection. Try a cable.";
        case race_link_line::Line::Losing: return "Losing " + std::to_string(RaceLinkLost()) + "% of messages. Try a cable.";
        case race_link_line::Line::Unknown: break;
    }
    return "The other game is here.";
}
// Nobody answers: what is known to be wrong, else what it may be, one after the other.
std::string CallSays(uint32_t own) {
    const uint32_t to = race_link_address::Parse(g_address.called);
    if (to == 0) return "Calling the other game."; // (MKW_ROLLBACK_LINK)
    const std::string whom = race_link_address::Told(to);
    const bool remote = race_link_address::FarAddress(to);
    if (own == 0) return "This PC is on no network.";
    if (remote && !race_link_address::FarAddress(own)) return "Tailscale is off on this PC.";
    if (RaceLinkRefusedCall()) return "That PC is there. Its game must pick Host.";
    const double waited = NowSeconds() - g_address.calledAt - kNoAnswerSeconds;
    if (waited < 0) return "Calling " + whom + ".";
    if (!remote && !RaceLinkOnHomeNetworkOf(to)) return "No answer. " + whom + " only works in its own home.";
    switch (static_cast<int>(waited / kNoAnswerAgain) % 3) {
        case 0: return "No answer from " + whom + ". Is it on Host?";
        case 1: return remote ? "No answer. Is Tailscale on over there?" : "No answer. Are both PCs in the same home?";
        default: return "No answer. Does its firewall allow the game?";
    }
}
// Join's band, after "A: join.": what the other PC needs, or whether it answers.
std::string LinkHint() {
    if (!RaceLinkOn()) return {};
    if (RaceLinkRefused()) return LinkRefusal();
    if (RaceLinkThere()) return LineSays();
    static uint32_t s_own = 0;
    static double s_at = -100;
    if (NowSeconds() - s_at > 2) { // (a network can come or go)
        s_at = NowSeconds();
        s_own = RaceLinkOwnAddress();
    }
    if (RaceLinkSide() == 1) return CallSays(s_own);
    if (s_own == 0) return "This PC is on no network.";
    const std::string told = race_link_address::Told(s_own);
    return (told.size() == race_link_address::kCodeLength ? "Your code: " : "Your address: ") + told + (race_link_address::FarAddress(s_own) ? "" : " (this home only)");
}
void OpenAddress() { // (our page comes up)
    if (!std::exchange(g_address.wanted, false)) return;
    AddressLoad();
    g_address.text.clear(), g_address.says.clear();
    g_address.focus = g_address.known.empty() ? 0u : kAddressKnown;
    g_fe.screen = kScreenAddress;
}
void MainMenuStep(CpuContext* ctx) {
    if (!g_toMainMenu || ctx == nullptr) return;
    g_toMainMenu = false;
    RaceLinkClose();
    g_linkPeople.clear();
    g_linkIds = {}, g_linkOwn = {}, g_linkCount = {};
    g_linkOffered = 0;
    g_linkFollowed = g_linkAnew = g_linkBack = g_linkCourse = false;
    RT_LOGF("eight-view", "front end: back to the main menu%c", 10);
    FlushSounds(ctx);
    g_fe.leaving = true;
    g_fe.onPage = false;
    FrontEndModelsBeforeSection(kSectionMainMenu);
    ChangeSection(ctx, kSectionMainMenu);
}
