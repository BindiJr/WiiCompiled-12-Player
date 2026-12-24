// The VR file (Stats/vr.txt, hle/vr.cpp): its text, read and written. Header-only, so the unit test
// (tests/vr_file_tests.cpp) checks the same code the game runs.
//
//   vr\t1
//   <tag id> <race VR> <battle VR>
//   ...
//
// Every line ends in a newline, the last included: a file cut short is told from a whole one. A file written before
// the header existed (lines only) still reads as clean when every line does.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>

namespace vr_file {
constexpr int32_t kStart = 5000;
constexpr int32_t kMin = 1;
constexpr int32_t kMax = 9999;
constexpr const char* kHeader = "vr\t1";

struct Rating {
    int32_t race = kStart;
    int32_t battle = kStart;
    bool operator==(const Rating& o) const { return race == o.race && battle == o.battle; }
};
using Table = std::map<std::string, Rating>; // by tag id

struct Parsed {
    Table table;        // every line that read (values clamped to 1-9999)
    bool clean = true;  // false: a bad line, a line cut short, or a later version
    bool later = false; // a later version's file: never written over
};

inline bool ReadLine(const std::string& line, std::string& id, Rating& r) {
    std::istringstream row(line);
    std::string extra;
    if (!(row >> id >> r.race >> r.battle) || (row >> extra)) return false;
    r.race = std::clamp(r.race, kMin, kMax);
    r.battle = std::clamp(r.battle, kMin, kMax);
    return true;
}

inline Parsed Parse(const std::string& text) {
    Parsed p;
    if (text.empty()) return p; // (an empty file: nothing yet)
    if (text.back() != '\n') p.clean = false;
    size_t start = 0;
    bool first = true;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (first) {
            first = false;
            if (line == kHeader) continue;
            if (line.rfind("vr\t", 0) == 0) { // (a later version: keep it, don't write over it)
                p.clean = false;
                p.later = true;
                continue;
            }
        }
        if (line.empty()) continue;
        std::string id;
        Rating r;
        if (ReadLine(line, id, r)) p.table[id] = r;
        else p.clean = false;
    }
    return p;
}

// The last VR of a tag from its race history (Stats/tags/<id>.jsonl, a summary line per race: race_stats.cpp writes
// "vr":N in the lines of races that counted): the race VR from the last "vs" line, the battle VR from the last "battle"
// line. `found` says which were there.
struct FromHistory {
    Rating rating;
    bool race = false, battle = false;
};
inline FromHistory LastFromHistory(const std::string& jsonl) {
    FromHistory h;
    size_t start = 0;
    while (start < jsonl.size()) {
        size_t end = jsonl.find('\n', start);
        if (end == std::string::npos) end = jsonl.size();
        const std::string line = jsonl.substr(start, end - start);
        start = end + 1;
        const size_t at = line.find("\"vr\":");
        if (at == std::string::npos) continue;
        const long value = std::strtol(line.c_str() + at + 5, nullptr, 10);
        if (value < kMin || value > kMax) continue;
        if (line.find("\"mode\":\"battle\"") != std::string::npos) h.rating.battle = static_cast<int32_t>(value), h.battle = true;
        else if (line.find("\"mode\":\"vs\"") != std::string::npos) h.rating.race = static_cast<int32_t>(value), h.race = true;
    }
    return h;
}

inline std::string Format(const Table& table) {
    std::string text = std::string(kHeader) + "\n";
    for (const auto& [id, r] : table) text += id + ' ' + std::to_string(r.race) + ' ' + std::to_string(r.battle) + '\n';
    return text;
}
} // namespace vr_file
