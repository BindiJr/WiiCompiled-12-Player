// The Players screen's numbers off the disk (player_stats_reader.h). A race's file never changes once it is there, so each
// is read once a run, and only its first lines: a night's files are megabytes of events after them. Read only.
#include "player_stats_reader.h"

#include "runtime_log.h"
#include "vr_file.h"

#include <atomic>
#include <chrono>
#include <ctime>
#include <fstream>
#include <iterator>
#include <mutex>
#include <set>
#include <system_error>
#include <thread>

namespace player_stats {
namespace {
struct Shared {
    std::mutex lock;
    Table table;
    vr_file::Table vr;
    std::filesystem::path root;
    std::set<std::string> seen; // (the reading thread's)
    bool reading = false, again = false;
    std::atomic<uint32_t> version{0};
};
Shared& S() {
    static Shared* const s = new Shared; // (never taken down: the thread may still be reading as the game closes)
    return *s;
}

std::string Head(const std::filesystem::path& file) { // its header and racer lines
    constexpr size_t kPart = 24 * 1024, kMost = 256 * 1024;
    std::string text;
    std::ifstream in(file, std::ios::binary);
    while (in && text.size() < kMost && RacersEnd(text) == std::string::npos) {
        const size_t had = text.size();
        text.resize(had + kPart);
        in.read(text.data() + had, static_cast<std::streamsize>(kPart));
        text.resize(had + static_cast<size_t>(in.gcount()));
    }
    return text;
}
void Read(const std::filesystem::path& root) {
    const auto start = std::chrono::steady_clock::now();
    std::error_code ec;
    vr_file::Table vr;
    {
        std::ifstream in(root / "vr.txt", std::ios::binary);
        if (in) vr = vr_file::Parse({std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}).table;
    }
    Shared& s = S();
    {
        const std::lock_guard<std::mutex> lock(s.lock);
        s.vr = std::move(vr);
    }
    ++s.version;
    Table table;
    {
        const std::lock_guard<std::mutex> lock(s.lock);
        table = s.table;
    }
    size_t files = 0;
    for (std::filesystem::recursive_directory_iterator it(root / "races", ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".jsonl") continue;
        const std::string name = it->path().filename().string();
        if (name.size() < 20 || !s.seen.insert(name).second) continue;
        AddRace(table, name.substr(0, 19), Head(it->path()));
        ++files;
        if (files % 32 == 0) std::this_thread::yield();
    }
    const size_t tags = table.size();
    {
        const std::lock_guard<std::mutex> lock(s.lock);
        s.table = std::move(table);
    }
    ++s.version;
    RT_LOGF("front-end", "front end: players: read %zu new race files, %zu names have stats, in %lld ms (not on the game's thread)%c", files, tags,
            static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count()), 10);
}
void Run() {
    Shared& s = S();
    for (;;) {
        std::filesystem::path root;
        {
            const std::lock_guard<std::mutex> lock(s.lock);
            root = s.root;
            s.again = false;
        }
        Read(root);
        const std::lock_guard<std::mutex> lock(s.lock);
        if (s.again) continue;
        s.reading = false;
        ++s.version;
        return;
    }
}
} // namespace

void Refresh(const std::filesystem::path& root) {
    Shared& s = S();
    {
        const std::lock_guard<std::mutex> lock(s.lock);
        s.root = root;
        s.again = true;
        if (s.reading || root.empty()) return;
        s.reading = true;
    }
    std::thread(Run).detach();
}
bool Ready() {
    const std::lock_guard<std::mutex> lock(S().lock);
    return !S().reading;
}
std::optional<Stats> Of(const std::string& id) {
    const std::lock_guard<std::mutex> lock(S().lock);
    const auto it = S().table.find(id);
    return it == S().table.end() ? std::nullopt : std::optional<Stats>(it->second);
}
std::optional<int32_t> VrOf(const std::string& id) {
    const std::lock_guard<std::mutex> lock(S().lock);
    const auto it = S().vr.find(id);
    return it == S().vr.end() ? std::nullopt : std::optional<int32_t>(it->second.race);
}
uint32_t Version() { return S().version; }
std::string Now() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[40];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d_%H-%M-%S", &local);
    return stamp;
}
} // namespace player_stats
