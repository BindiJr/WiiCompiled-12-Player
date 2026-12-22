// Our own front end: the players' name tags (doc 112, profiles v1). A tag is a name with its player's last picks; all of
// them are in one small file in the user data folder (front_end_profiles.cpp). No page or game code here.
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace front_end_profiles {
constexpr size_t kNameMax = 10;
constexpr size_t kTagsMax = 500;

struct Picks {
    bool any = false;     // it has raced: the rest is its last picks
    uint32_t card = 0;    // the character card (menu_front_end.part.h kCards)
    uint32_t slot = 0;    // the vehicle's slot (0-11)
    uint32_t drift = 1;   // 0 Modern, 1 Classic
    int32_t mii = -1;     // on a Mii card: the Mii's place in the list
};
struct Tag {
    std::string name;
    Picks picks;
};
// A character a name can have (the game's font has it, and it is plain in the page's markup).
bool Allowed(char c);
// The name as it is kept: only allowed characters, no spaces at the ends, no two together, at most kNameMax.
std::string Clean(std::string_view name);
void Load(const std::filesystem::path& file); // (replaces what was loaded)
bool Save();                                  // written beside and moved over; false when it couldn't be
const std::vector<Tag>& All();                // A to Z, whatever the case
int IndexOf(std::string_view name);           // whatever the case; -1 none
bool Add(std::string_view name);              // false: empty, there already, or full
void SetPicks(std::string_view name, const Picks& picks);
// The tag a controller last played with (by its serial number or port), or empty.
std::string LastOf(std::string_view pad);
void SetLast(std::string_view pad, std::string_view name); // (empty: it played with no tag)
} // namespace front_end_profiles
