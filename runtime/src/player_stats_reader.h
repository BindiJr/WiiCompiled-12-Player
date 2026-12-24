// The Players screen's numbers, read on a thread of their own (player_stats.h adds them up).
#pragma once

#include "player_stats.h"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace player_stats {
// Reads what is new in <root>/races and <root>/vr.txt since the last time. Returns at once.
void Refresh(const std::filesystem::path& root);
bool Ready(); // the last Refresh has read everything
std::optional<Stats> Of(const std::string& id);
std::optional<int32_t> VrOf(const std::string& id); // the race rating; none: no counted race yet
uint32_t Version(); // goes up when there is something new to show
std::string Now();  // this moment, as the files' stamps
} // namespace player_stats
