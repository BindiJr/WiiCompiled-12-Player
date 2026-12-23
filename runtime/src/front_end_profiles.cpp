// Our own front end: the name tags' file (doc 112, front_end_profiles.h). Text, a line each, tabs between:
//   tags 1
//   tag <name> <card> <vehicle slot> <drift> <mii>   (card -1: no picks yet)
//   pad <controller> <name>                          (who it last played as)
// A line that doesn't read is skipped; a missing file is no tags.
#include "front_end_profiles.h"

#include "runtime_log.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <sstream>
#include <system_error>
#include <utility>

namespace front_end_profiles {
namespace {
std::filesystem::path g_file;
std::vector<Tag> g_tags;
std::vector<std::pair<std::string, std::string>> g_pads; // controller, tag
int Compare(std::string_view a, std::string_view b);
std::vector<std::string> Fields(const std::string& line);
struct IdLine {
    std::string id, name;
    bool gone = false; // a tag that was made again after this one: its id stays retired
};
std::vector<IdLine> g_ids; // every id ever given, live or not (never dropped)
bool g_loading = false;
// The ids file exists but didn't read cleanly (couldn't be opened, a bad line, cut short): it is copied aside and never
// written over this session; ids that did read are used, nothing new is given (a tag without one records no history).
bool g_idsBroken = false;

std::filesystem::path IdsFile() {
    if (g_file.empty()) return {};
    return g_file.parent_path() / (g_file.stem().string() + "-ids.txt");
}
std::string NewId() {
    static std::mt19937_64 s_random{[] {
        std::random_device device;
        return (static_cast<uint64_t>(device()) << 32) ^ device() ^
               static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    }()};
    for (;;) {
        char text[20];
        std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(s_random()));
        if (std::none_of(g_ids.begin(), g_ids.end(), [&](const IdLine& l) { return l.id == text; })) return text;
    }
}
bool IsId(const std::string& text) {
    return text.size() == 16 && std::all_of(text.begin(), text.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
}
void LoadIds() {
    g_ids.clear();
    g_idsBroken = false;
    const std::filesystem::path file = IdsFile();
    std::error_code ec;
    if (file.empty() || !std::filesystem::exists(file, ec)) return; // no file yet: a first run
    std::string text;
    bool clean = false;
    {
        std::ifstream in(file, std::ios::binary);
        if (in) {
            text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            clean = !in.bad();
        }
    }
    // Written whole by SaveIds: a header, then lines that all end in a newline.
    clean = clean && text.rfind("ids\t1\n", 0) == 0 && text.back() == '\n';
    size_t start = 0;
    for (size_t end; clean && (end = text.find('\n', start)) != std::string::npos; start = end + 1) {
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (start == 0 || line.empty()) continue;
        const std::vector<std::string> f = Fields(line);
        if (f.size() >= 3 && (f[0] == "id" || f[0] == "gone") && IsId(f[1])) g_ids.push_back({f[1], f[2], f[0] == "gone"});
        else clean = false;
    }
    if (clean) return;
    // Keep what did read, keep the file, copy it aside for whoever repairs it.
    g_idsBroken = true;
    g_ids.clear();
    start = text.find('\n');
    for (size_t end; start != std::string::npos && (end = text.find('\n', start + 1)) != std::string::npos; start = end) {
        std::string line = text.substr(start + 1, end - start - 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::vector<std::string> f = Fields(line);
        if (f.size() >= 3 && (f[0] == "id" || f[0] == "gone") && IsId(f[1])) g_ids.push_back({f[1], f[2], f[0] == "gone"});
    }
    std::filesystem::path aside = file;
    aside += ".unreadable-" + std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
                                  std::chrono::system_clock::now().time_since_epoch()).count());
    std::filesystem::copy_file(file, aside, std::filesystem::copy_options::overwrite_existing, ec);
    RT_LOGF("front-end", "front end: name tag ids file %s did not read cleanly (%zu bytes, %zu ids kept): not written over this session; %s%c",
            file.string().c_str(), text.size(), g_ids.size(), ec ? "could NOT copy it aside" : ("copied to " + aside.string()).c_str(), 10);
}
// The live id line of a name, or null.
IdLine* LiveId(std::string_view name) {
    for (IdLine& l : g_ids) {
        if (!l.gone && Compare(l.name, name) == 0) return &l;
    }
    return nullptr;
}
bool SaveIds() {
    const std::filesystem::path file = IdsFile();
    if (file.empty() || g_idsBroken) return false;
    std::error_code ec;
    std::filesystem::path part = file;
    part += ".new";
    {
        std::ofstream out(part, std::ios::trunc | std::ios::binary);
        out << "ids\t1\n";
        for (const IdLine& l : g_ids) out << (l.gone ? "gone\t" : "id\t") << l.id << '\t' << l.name << '\n';
        out.flush();
        if (!out) ec = std::make_error_code(std::errc::io_error);
    }
    if (!ec) std::filesystem::rename(part, file, ec);
    return !ec;
}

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
    LoadIds();
    g_loading = true;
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
    g_loading = false;
    size_t given = 0;
    for (Tag& t : g_tags) { // a tag from before ids: one now, saved with the next save
        if (const IdLine* l = LiveId(t.name)) {
            t.id = l->id;
        } else if (!g_idsBroken) {
            t.id = NewId();
            g_ids.push_back({t.id, t.name, false});
            ++given;
        }
    }
    // New ids are kept at once (only the ids file is written; the tags file stays as it was), or they would change at every
    // start until something saved.
    const bool kept = given == 0 || SaveIds();
    RT_LOGF("front-end", "front end: name tags: %zu loaded (%zu new ids%s)%c", g_tags.size(), given, kept ? "" : ", NOT saved", 10);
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
    if (!ec && !g_idsBroken && !SaveIds()) ec = std::make_error_code(std::errc::io_error); // (a broken ids file stays as it is)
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
    // A tag made now (not read from the file): a live id of that name is its own (only a delete, not built yet, marks an id
    // gone; a name missing from a lost or unreadable tags file keeps its id). A name made again after a delete starts fresh.
    std::string id;
    if (!g_loading) {
        if (const IdLine* live = LiveId(clean)) {
            id = live->id;
        } else if (!g_idsBroken) {
            id = NewId();
            g_ids.push_back({id, clean, false});
        }
    }
    g_tags.insert(at, Tag{clean, {}, id});
    return true;
}
std::string IdOf(std::string_view name) {
    const int i = IndexOf(name);
    return i >= 0 ? g_tags[static_cast<size_t>(i)].id : std::string();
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
