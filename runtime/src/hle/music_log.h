// The music log (music_log.cpp): which music plays, with the clock time, at every page, race, mode and TV change.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

namespace music_log {
struct Menus {
    const char* page = "none"; // our page ("rules"), or the game's own scene
    uint32_t tvs = 0, mode = 0;
    bool operator==(const Menus& o) const { return tvs == o.tvs && mode == o.mode && std::strcmp(page, o.page) == 0; }
};
void SetArchivePlayer(uint32_t archivePlayer); // the game's nw4r::snd::SoundArchivePlayer, from its sound starts
uint32_t ArchivePlayer(); // 0 until a sound has been started
void Step(uint32_t section, const Menus& menus); // each pad read
std::string Now();                               // "85 playing, 86 prepared, silent" (for tests)
} // namespace music_log
