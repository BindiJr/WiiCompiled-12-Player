// Part of eight_view_menu.cpp: the cup twist's balloon texts (cup_twist_hud.part.h). Included once from
// eight_view_menu.cpp, after menu_texts.part.h (it uses the custom text slots). Not a standalone header.

// The text over racer `racer`'s kart in a cup twist race: its player's name tag (doc 112) if it has one, else its
// character's name (in English; a Mii's reads "Medium Mii" and so on), then the Coin Runners coin (U+F068) and the
// count. `player` 0 is player 1, -1 for a CPU. Its own entry per racer, replaced in place.
uint32_t EightViewTwistNameMessage(uint32_t racer, int32_t player, uint32_t character, uint32_t coins, uint32_t styleMessage) {
    static constexpr std::array<const char*, 36> kNames{{
        "Mario", "Baby Peach", "Waluigi", "Bowser", "Baby Daisy", "Dry Bones", "Baby Mario", "Luigi", "Toad",
        "Donkey Kong", "Yoshi", "Wario", "Baby Luigi", "Toadette", "Koopa Troopa", "Daisy", "Peach", "Birdo",
        "Diddy Kong", "King Boo", "Bowser Jr.", "Dry Bowser", "Funky Kong", "Rosalina", "Small Mii", "Small Mii",
        "Small Mii", "Small Mii", "Medium Mii", "Medium Mii", "Medium Mii", "Medium Mii", "Large Mii", "Large Mii",
        "Large Mii", "Large Mii"}};
    static std::array<int32_t, 12> s_entry = [] {
        std::array<int32_t, 12> none{};
        none.fill(-1);
        return none;
    }();
    if (racer >= s_entry.size()) return 0;
    std::string name = player >= 0 && FrontEndOn() ? front_end::TagOf(static_cast<uint32_t>(player)) : std::string();
    if (name.empty()) name = character < kNames.size() ? kNames[character] : "";
    std::array<uint16_t, 120> t{};
    size_t n = 0;
    for (size_t i = 0; i < name.size() && n + 4 < t.size(); ++i) t[n++] = static_cast<uint8_t>(name[i]);
    t[n++] = ' ';
    t[n++] = 0xF068; // the coin (tt_kart_extension_font)
    t[n++] = static_cast<uint16_t>('0' + std::min<uint32_t>(coins, 9));
    if (s_entry[racer] < 0) {
        if (g_customCount >= kCustomSlots) return 0;
        s_entry[racer] = static_cast<int32_t>(g_customCount++);
    }
    g_customTexts[static_cast<size_t>(s_entry[racer])] = {styleMessage, t};
    return kCustomMessageBase + static_cast<uint32_t>(s_entry[racer]) + kPositiveIdFlag;
}

// The Coin Runners coin alone (U+F068): the coin stack's discs (cup_twist_hud.part.h), drawn with the count's message
// style `styleMessage`. One entry, made once.
uint32_t EightViewTwistCoinMessage(uint32_t styleMessage) {
    static int32_t s_entry = -1;
    if (s_entry < 0) {
        if (g_customCount >= kCustomSlots) return 0;
        s_entry = static_cast<int32_t>(g_customCount++);
    }
    std::array<uint16_t, 120> t{};
    t[0] = 0xF068;
    g_customTexts[static_cast<size_t>(s_entry)] = {styleMessage, t};
    return kCustomMessageBase + static_cast<uint32_t>(s_entry) + kPositiveIdFlag;
}

// A text of the results page's VR fields (results_music.part.h): entry `key` (0 the place's points, 1 the total, 2 its "pts", 3 the coins), set to `text`
// (ASCII; '*' is the font's coin, U+F068) in the style of message `styleMessage`. Its own entry per key, replaced in place.
uint32_t EightViewVrMessage(uint32_t key, const char* text, uint32_t styleMessage) {
    static std::array<int32_t, 4> s_entry = [] {
        std::array<int32_t, 4> none{};
        none.fill(-1);
        return none;
    }();
    if (key >= s_entry.size()) return 0;
    if (s_entry[key] < 0) {
        if (g_customCount >= kCustomSlots) return 0;
        s_entry[key] = static_cast<int32_t>(g_customCount++);
    }
    std::array<uint16_t, 120> t{};
    for (size_t i = 0; text[i] != 0 && i + 1 < t.size(); ++i) t[i] = text[i] == '*' ? 0xF068 : static_cast<uint8_t>(text[i]);
    g_customTexts[static_cast<size_t>(s_entry[key])] = {styleMessage, t};
    return kCustomMessageBase + static_cast<uint32_t>(s_entry[key]) + kPositiveIdFlag;
}

// A short text on the cup twist's own HUD count or pop-up (cup_twist_hud.part.h), in the style of message
// `styleMessage`. One entry, shared: the text is copied into the pane when it is set.
uint32_t EightViewTwistHudMessage(const char* text, uint32_t styleMessage) {
    static int32_t s_entry = -1;
    if (s_entry < 0) {
        if (g_customCount >= kCustomSlots) return 0;
        s_entry = static_cast<int32_t>(g_customCount++);
    }
    std::array<uint16_t, 120> t{};
    for (size_t i = 0; text[i] != 0 && i + 1 < t.size(); ++i) t[i] = static_cast<uint8_t>(text[i]);
    g_customTexts[static_cast<size_t>(s_entry)] = {styleMessage, t};
    return kCustomMessageBase + static_cast<uint32_t>(s_entry) + kPositiveIdFlag;
}
