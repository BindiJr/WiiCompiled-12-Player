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
constexpr int kWidthMax = 265; // in the game's name font (kart_kanji_font): past 268 its results row squashes the name
constexpr size_t kTagsMax = 500;

struct Picks {
    bool any = false;     // it has raced: the rest is its last picks
    uint32_t card = 0;    // the character card (menu_front_end.part.h kCards)
    uint32_t slot = 0;    // the vehicle's slot (0-11)
    uint32_t drift = 1;   // 0 Modern, 1 Classic
    int32_t mii = -1;     // their last Mii's place in the list, whatever the card; -1 none yet
};
struct Tag {
    std::string name;
    Picks picks;
    std::string id; // permanent: 16 hex digits, never shown, never reused (race stats, doc 114)
};
// A character a name can have (the game's font has it, and it is plain in the page's markup).
bool Allowed(char c);
// The name as it is kept: only allowed characters, no spaces at the ends, no two together, at most kNameMax and kWidthMax.
std::string Clean(std::string_view name);
int Width(std::string_view name); // in kWidthMax's units
bool Fits(std::string_view name); // no longer and no wider than a tag can be
void Load(const std::filesystem::path& file); // (replaces what was loaded)
bool Save();                                  // written beside and moved over; false when it couldn't be
const std::vector<Tag>& All();                // A to Z, whatever the case
int IndexOf(std::string_view name);           // whatever the case; -1 none
bool Add(std::string_view name);              // false: empty, there already, or full
void SetPicks(std::string_view name, const Picks& picks);
// A tag's permanent id (16 hex digits), or empty for no such tag. The ids are in their own file beside the tags'
// (<tags file stem>-ids.txt, "id <hex> <name>" or "gone <hex> <name>"), so a build that doesn't know them keeps the tags
// file as it was and they survive it.
std::string IdOf(std::string_view name);
// The tag a controller last played with (by its serial number or port), or empty.
std::string LastOf(std::string_view pad);
void SetLast(std::string_view pad, std::string_view name); // (empty: it played with no tag)
// The Players screen's changes (doc 115 section 7). Each is saved before it returns: Ok means it is on disk. A name's id,
// and with it its VR and history, stays through all three; a crash at any moment leaves the name as it was or as it was
// meant to be, never neither (front_end_profiles.cpp's note on the ids file).
enum class Change { Ok, Empty, Taken, None, NotSaved };
Change Rename(std::string_view name, std::string_view to); // keeps the picks and the controllers that played as it
Change Delete(std::string_view name);                      // its id is retired: a new tag of that name starts fresh
struct Deleted {
    std::string id, name;
};
std::vector<Deleted> AllDeleted();      // A to Z; two of one name can be there
Change Restore(std::string_view id);    // Taken: another tag has the name now
} // namespace front_end_profiles
