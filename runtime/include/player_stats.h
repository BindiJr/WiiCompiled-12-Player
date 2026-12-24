// The Players screen's numbers (doc 115 section 7): each name tag's races, wins and rivals, added up from the race files
// (doc 114: Stats/races/<YYYY-MM>/<stamp>_<mode>_<course>.jsonl; a header line, a line a racer, then the events, which
// aren't needed). Reading and adding up only, so the unit test (tests/player_stats_tests.cpp) runs the game's code; the
// files are read in player_stats.cpp, away from the game's thread.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace player_stats {
// One tag's, by its permanent id. Races, wins and top 3s: VS and Team VS, without sudden death (a race of the few who were
// level). The last race and who hits them: battles too.
struct Stats {
    int races = 0, wins = 0, top3 = 0;
    int best = 0;       // the highest race VR after any race; 0 none counted
    std::string last;   // the last race's stamp, "2026-12-24_21-03-55"
    std::string name;   // what the tag was called then
    std::map<std::string, int> characters; // name, races
    std::map<std::string, int> beats;      // another tag's id, races finished ahead of them
    std::map<std::string, int> hitBy;      // another tag's id, hits (the races' "nemesis": the one who hit them most)
};
using Table = std::map<std::string, Stats>;

// A field's value in one of our own lines (its first place: the racer lines' order is fixed), quotes off; "" none.
inline std::string_view Field(std::string_view line, std::string_view key) {
    const std::string want = "\"" + std::string(key) + "\":";
    size_t at = line.find(want);
    if (at == std::string_view::npos) return {};
    at += want.size();
    if (at < line.size() && line[at] == '"') {
        const size_t end = line.find('"', at + 1);
        return end == std::string_view::npos ? std::string_view() : line.substr(at + 1, end - at - 1);
    }
    const size_t end = line.find_first_of(",}", at);
    return end == std::string_view::npos ? std::string_view() : line.substr(at, end - at);
}
inline int Number(std::string_view line, std::string_view key) { return std::atoi(std::string(Field(line, key)).c_str()); }

// Where the racers' lines end in a file's text so far (npos: not reached yet; read more).
inline size_t RacersEnd(std::string_view text) { return text.find("\n{\"t\":"); }

// Adds a race's file: `stamp` from its name, `text` its header and racer lines (more may follow).
inline void AddRace(Table& table, const std::string& stamp, std::string_view text) {
    struct Racer {
        std::string id, name, character, nemesis;
        int racer = 0, place = 0, vr = 0, hits = 0;
    };
    std::vector<Racer> racers;
    bool race = false;
    text = text.substr(0, RacersEnd(text));
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        const std::string_view line = text.substr(start, end - start);
        start = end + 1;
        if (line.empty() || line.back() != '}') continue; // (cut short)
        if (Field(line, "type") == "race") {
            const std::string_view mode = Field(line, "mode");
            race = (mode == "vs" || mode == "teamvs") && Field(line, "suddenDeath") != "true";
            continue;
        }
        Racer r;
        r.racer = Number(line, "racer");
        if (r.racer < 1) continue;
        if (const size_t tag = line.find("\"tag\":{"); tag != std::string_view::npos) {
            const std::string_view id = Field(line.substr(tag), "id");
            if (id.size() == 16) r.id = id;
            r.name = Field(line.substr(tag), "name");
        }
        r.character = Field(line, "character");
        r.place = Number(line, "place");
        r.vr = Number(line, "vr");
        if (const size_t by = line.find("\"nemesis\":{"); by != std::string_view::npos) {
            r.nemesis = Field(line.substr(by), "racer");
            r.hits = Number(line.substr(by), "hits");
        }
        racers.push_back(std::move(r));
    }
    for (const Racer& r : racers) {
        if (r.id.empty()) continue;
        Stats& s = table[r.id];
        if (stamp > s.last) s.last = stamp, s.name = r.name;
        for (const Racer& o : racers) {
            if (&o == &r || o.id.empty() || o.id == r.id) continue;
            if (std::to_string(o.racer) == r.nemesis) s.hitBy[o.id] += r.hits;
            if (race && r.place > 0 && o.place > r.place) ++s.beats[o.id];
        }
        if (!race) continue;
        ++s.races;
        s.wins += r.place == 1;
        s.top3 += r.place >= 1 && r.place <= 3;
        s.best = std::max(s.best, r.vr);
        if (!r.character.empty()) ++s.characters[r.character];
    }
}
// The one with the most ("" none); level ones: the first in the map's order, so it doesn't change from look to look.
inline std::string Most(const std::map<std::string, int>& counts) {
    const std::pair<const std::string, int>* best = nullptr;
    for (const auto& c : counts) if (c.second > 0 && (best == nullptr || c.second > best->second)) best = &c;
    return best == nullptr ? std::string() : best->first;
}
// "Tonight" (the last 12 hours), "Dec 12", or with another year "Dec 2025"; `now`: this moment as a stamp.
inline std::string When(const std::string& stamp, const std::string& now) {
    static constexpr const char* kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (stamp.size() < 13 || now.size() < 13) return {};
    const auto part = [](const std::string& s, size_t at, size_t n) { return std::atoi(s.substr(at, n).c_str()); };
    const auto hours = [&](const std::string& s) { // (days by the civil calendar)
        int y = part(s, 0, 4);
        const int m = part(s, 5, 2), d = part(s, 8, 2);
        y -= m <= 2;
        const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        return static_cast<int64_t>(era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy) * 24 + part(s, 11, 2);
    };
    const int64_t ago = hours(now) - hours(stamp);
    if (ago >= 0 && ago <= 12) return "Tonight";
    const int month = std::clamp(part(stamp, 5, 2), 1, 12);
    if (stamp.compare(0, 4, now, 0, 4) == 0) return std::string(kMonths[month - 1]) + " " + std::to_string(part(stamp, 8, 2));
    return std::string(kMonths[month - 1]) + " " + stamp.substr(0, 4);
}
} // namespace player_stats
