// What must be the same in two linked games besides their names (docs/8-player/130-rollback.md section 8): the program and the
// files a race is made of (every course and what all races share), as the mods leave them. Read once, on its own thread.
#pragma once
#include <cstdint>

namespace race_link_files {
struct Sums {
    uint64_t program = 0; // 0: a release (its version says it: each PC builds its own program)
    uint64_t race = 0;
    uint32_t count = 0;
};
void Start();       // the disc's list of files must be there (the menus are)
const Sums* Ready(); // null while it reads
void LogEach();     // every file's checksum, to find the one that differs
} // namespace race_link_files
