// Records every finished race so it can be run again later (docs/8-player/125-race-recorder.md). It only watches: nothing
// here writes to the game. Game thread only, except WriteFile (race_stats.cpp's writer thread).
#pragma once

#include "race_file.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace race_recorder {

// What race_determinism.cpp's hooks report.
void RandomSeeded(uint32_t random, uint32_t caller, bool constructed); // seeded from the clock: built, or reset
void TimerSeeded(uint32_t random);                                     // the race timer's own generator
void InputUpdated(uint32_t inputManager);                              // every controller holder has its new input
void StepBegins();                                                     // one race step (not while paused)
void StepEnded();
void DriverFar(uint32_t racer, uint8_t away); // asked every step for every driver
bool WatchesDrivers();                        // whether DriverFar wants to know (a one-screen race)
void CoinGroup(uint32_t group, bool hidden);  // as the coin manager's update begins
std::string Pack(const std::string& data); // zstd, for race_file::Build and Parse
std::string Unpack(const uint8_t* data, size_t packed, size_t size);
bool Watching();                              // a race is being recorded
uint32_t StateHashNow();                      // the race's state in 32 bits; the file keeps the low 16

// The race that just finished, or null when it wasn't recorded (off, dropped, never seen from its start).
struct Recording {
    race_file::Race race;
    race_file::Stream stream;
};
std::shared_ptr<Recording> Take();

// The build, its race version, the game's region and the mods: two games with the same text run the same races.
std::string GameName();
bool HasVersion(); // not a playtest build, which only its program file tells from others
// The same for a linked game on another PC (`program`: race_link_files.h): the file may have another time there.
std::string GameNameFor(uint64_t program);
// What StateHashNow takes in, for finding where two games part: the generator's two words, then each racer's.
struct StateWords {
    std::vector<uint32_t> words;
    std::array<uint32_t, 13> from{}; // where each racer's begin; the last: the end
};
void StateWordsNow(StateWords& out);

// `details` are the header's fields about the race, as JSON members. Any error leaves no file.
void WriteFile(const Recording& recording, const std::filesystem::path& file, const std::string& details);

} // namespace race_recorder
