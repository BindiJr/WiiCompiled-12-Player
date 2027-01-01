#include "race_link_files.h"

#include "hle/race_recorder.h"
#include "runtime_log.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

std::vector<std::pair<std::string, std::filesystem::path>> DvdRaceFiles(); // hle/storage/dvd.cpp

namespace race_link_files {
namespace {
Sums s_sums;
std::atomic<bool> s_ready{false};
std::vector<std::pair<std::string, uint64_t>> s_each;

constexpr uint64_t kStart = 14695981039346656037ull;
uint64_t Add(uint64_t sum, uint64_t word) {
    sum = (sum ^ word) * 1099511628211ull;
    return sum ^ sum >> 29;
}
uint64_t SumOf(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return 0;
    }
    uint64_t sum = kStart, size = 0;
    std::vector<char> bytes(1 << 20);
    while (in.read(bytes.data(), static_cast<std::streamsize>(bytes.size())), in.gcount() > 0) {
        const auto got = static_cast<size_t>(in.gcount());
        std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(got), bytes.end(), char{0});
        for (size_t at = 0; at < got; at += 8) {
            uint64_t word;
            std::memcpy(&word, bytes.data() + at, 8);
            sum = Add(sum, word);
        }
        size += got;
    }
    return Add(sum, size);
}
void Read(const std::vector<std::pair<std::string, std::filesystem::path>>& files) {
    const auto began = std::chrono::steady_clock::now();
#if defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    wchar_t program[1024] = L"";
    if (!race_recorder::HasVersion() && GetModuleFileNameW(nullptr, program, 1023) != 0) {
        s_sums.program = SumOf(program);
    }
#endif
    uint64_t all = kStart;
    for (const auto& [name, file] : files) {
        const uint64_t sum = SumOf(file);
        for (const char c : name) all = Add(all, static_cast<unsigned char>(c));
        all = Add(all, sum);
        s_each.emplace_back(name, sum);
    }
    s_sums.race = all;
    s_sums.count = static_cast<uint32_t>(files.size());
    RT_LOGF("race-link", "our %u race files: %016llX, the program %016llX (%lld ms)%c", s_sums.count, static_cast<unsigned long long>(all),
            static_cast<unsigned long long>(s_sums.program),
            static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count()), 10);
    s_ready.store(true, std::memory_order_release);
}
} // namespace

void Start() {
    static bool started = false;
    if (!std::exchange(started, true)) {
        std::thread(Read, DvdRaceFiles()).detach();
    }
}
const Sums* Ready() { return s_ready.load(std::memory_order_acquire) ? &s_sums : nullptr; }
void LogEach() {
    for (const auto& [name, sum] : s_each) {
        RT_LOGF("race-link", "race file %s %016llX%c", name.c_str(), static_cast<unsigned long long>(sum), 10);
    }
}
} // namespace race_link_files
