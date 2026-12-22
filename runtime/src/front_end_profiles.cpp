// Our own front end: the name tags' file (doc 112, front_end_profiles.h). Text, a line each, tabs between:
//   tags 1
//   tag <name> <card> <vehicle slot> <drift> <mii>   (card -1: no picks yet)
//   pad <controller> <name>                          (who it last played as)
// A line that doesn't read is skipped; a missing file is no tags.
#include "front_end_profiles.h"

#include "runtime_log.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>
#include <utility>

namespace front_end_profiles {
namespace {
std::filesystem::path g_file;
std::vector<Tag> g_tags;
std::vector<std::pair<std::string, std::string>> g_pads; // controller, tag

int Compare(std::string_view a, std::string_view b) {
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const int x = std::tolower(static_cast<unsigned char>(a[i])), y = std::tolower(static_cast<unsigned char>(b[i]));
        if (x != y) return x - y;
    }
    return static_cast<int>(a.size()) - static_cast<int>(b.size());
}
std::vector<std::string> Fields(const std::string& line) {
    std::vector<std::string> out;
    std::stringstream in(line);
    for (std::string field; std::getline(in, field, '\t');) out.push_back(field);
    return out;
}
int Number(const std::string& text, int low, int high, int fallback) {
    char* end = nullptr;
    const long v = std::strtol(text.c_str(), &end, 10);
    return end == text.c_str() || v < low || v > high ? fallback : static_cast<int>(v);
}
} // namespace

bool Allowed(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' || c == '!' || c == '?';
}
int Width(std::string_view name) {
    // Each letter's advance in kart_kanji_font.brfnt (CWDH).
    static constexpr uint8_t kUpper[26] = {28, 23, 25, 25, 21, 20, 26, 24, 10, 17, 26, 20, 29, 25, 27, 22, 27, 24, 23, 23, 24, 26, 33, 24, 25, 22};
    static constexpr uint8_t kLower[26] = {23, 21, 22, 23, 21, 15, 22, 22, 12, 15, 20, 12, 29, 23, 24, 21, 22, 15, 19, 15, 21, 23, 32, 21, 21, 18};
    int width = 0;
    for (const char c : name) {
        width += c >= 'A' && c <= 'Z' ? kUpper[c - 'A'] : c >= 'a' && c <= 'z' ? kLower[c - 'a'] : c == ' ' || c == '.' ? 12 : c == '-' ? 17 : c == '!' ? 14 : 24;
    }
    return width;
}
bool Fits(std::string_view name) { return name.size() <= kNameMax && Width(name) <= kWidthMax; }
std::string Clean(std::string_view name) {
    std::string out;
    for (const char c : name) {
        if (!Allowed(c) || (c == ' ' && (out.empty() || out.back() == ' '))) continue;
        if (!Fits(out + c)) break;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}
void Load(const std::filesystem::path& file) {
    g_file = file;
    g_tags.clear();
    g_pads.clear();
    std::ifstream in(file, std::ios::binary);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::vector<std::string> f = Fields(line);
        const std::string name = f.size() >= 6 && f[0] == "tag" ? Clean(f[1]) : std::string();
        if (Add(name)) {
            const int card = Number(f[2], 0, 25, -1);
            SetPicks(name, {card >= 0, static_cast<uint32_t>(std::max(card, 0)), static_cast<uint32_t>(Number(f[3], 0, 11, 0)),
                            static_cast<uint32_t>(Number(f[4], 0, 1, 1)), Number(f[5], 0, 999, -1)});
        } else if (f.size() >= 3 && f[0] == "pad" && !f[1].empty()) {
            SetLast(f[1], Clean(f[2]));
        }
    }
    RT_LOGF("front-end", "front end: name tags: %zu loaded%c", g_tags.size(), 10);
}
bool Save() {
    if (g_file.empty()) return false;
    std::error_code ec;
    std::filesystem::create_directories(g_file.parent_path(), ec);
    std::filesystem::path part = g_file;
    part += ".new";
    {
        std::ofstream out(part, std::ios::trunc | std::ios::binary);
        out << "tags\t1\n";
        for (const Tag& t : g_tags) {
            out << "tag\t" << t.name << '\t' << (t.picks.any ? static_cast<int>(t.picks.card) : -1) << '\t' << t.picks.slot << '\t' << t.picks.drift << '\t'
                << t.picks.mii << '\n';
        }
        for (const auto& [pad, name] : g_pads) out << "pad\t" << pad << '\t' << name << '\n';
        out.flush();
        if (!out) ec = std::make_error_code(std::errc::io_error);
    }
    if (!ec) std::filesystem::rename(part, g_file, ec);
    RT_LOGF("front-end", "front end: name tags: %zu %s%c", g_tags.size(), ec ? "NOT saved" : "saved", 10);
    return !ec;
}
const std::vector<Tag>& All() { return g_tags; }
int IndexOf(std::string_view name) {
    for (size_t i = 0; i < g_tags.size(); ++i) {
        if (Compare(g_tags[i].name, name) == 0) return static_cast<int>(i);
    }
    return -1;
}
bool Add(std::string_view name) {
    const std::string clean = Clean(name);
    if (clean.empty() || IndexOf(clean) >= 0 || g_tags.size() >= kTagsMax) return false;
    const auto at = std::find_if(g_tags.begin(), g_tags.end(), [&](const Tag& t) { return Compare(clean, t.name) < 0; });
    g_tags.insert(at, Tag{clean, {}});
    return true;
}
void SetPicks(std::string_view name, const Picks& picks) {
    if (const int i = IndexOf(name); i >= 0) g_tags[static_cast<size_t>(i)].picks = picks;
}
std::string LastOf(std::string_view pad) {
    for (const auto& [key, name] : g_pads) {
        if (key == pad) return name;
    }
    return {};
}
void SetLast(std::string_view pad, std::string_view name) {
    std::string key(pad);
    std::replace_if(key.begin(), key.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
    std::erase_if(g_pads, [&](const auto& p) { return p.first == key; });
    if (name.empty() || key.empty()) return;
    g_pads.insert(g_pads.begin(), {key, std::string(name)});
    if (g_pads.size() > 100) g_pads.resize(100); // (the oldest go)
}
} // namespace front_end_profiles
