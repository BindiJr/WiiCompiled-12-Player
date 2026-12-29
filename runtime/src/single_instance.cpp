// See single_instance.h.
// The lock is a named block of shared memory with the first copy's process id in it. Windows removes it with the last
// handle to it, so a crash or a killed process leaves nothing behind. A second copy never keeps a handle.
// Mac and Linux: a lock on a small file in the data folder, which ends with the process in the same way.
#include "single_instance.h"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <vector>

namespace SingleInstance {
namespace {

HANDLE g_lock = nullptr;

constexpr DWORD kLook = 100;             // ms between two looks
constexpr DWORD kClosing = 2500;         // ms the other copy gets to be gone after its window came to the front
constexpr DWORD kNoWindow = 30000;       // ms it gets to have a window (starting, or closing without one)

// Creates the lock. False: it exists, and `pid` is the copy that has it (0: not known yet).
bool TryLock(const std::wstring& name, DWORD& pid) {
    pid = 0;
    HANDLE lock = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(DWORD), name.c_str());
    const DWORD error = GetLastError();
    if (lock == nullptr) return true; // (no lock to be had, e.g. the other copy runs as administrator: play on)
    auto* view = static_cast<volatile DWORD*>(MapViewOfFile(lock, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(DWORD)));
    const bool first = error != ERROR_ALREADY_EXISTS;
    if (view != nullptr) {
        if (first) *view = GetCurrentProcessId();
        else pid = *view;
        UnmapViewOfFile(const_cast<DWORD*>(view));
    }
    if (first) g_lock = lock;
    else CloseHandle(lock);
    return first;
}

struct Windows {
    DWORD pid = 0;
    std::vector<HWND> all; // front to back
};
BOOL CALLBACK AddWindow(HWND window, LPARAM out) {
    auto& windows = *reinterpret_cast<Windows*>(out);
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == windows.pid && IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr) windows.all.push_back(window);
    return TRUE;
}
// The other copy's windows (two with a second TV) to the front, the front one last.
bool BringForward(DWORD pid) {
    Windows windows{pid, {}};
    if (pid != 0) EnumWindows(AddWindow, reinterpret_cast<LPARAM>(&windows));
    for (auto w = windows.all.rbegin(); w != windows.all.rend(); ++w) {
        if (IsIconic(*w)) ShowWindowAsync(*w, SW_RESTORE);
        SetForegroundWindow(*w); // (allowed: this process was just started by the user)
    }
    return !windows.all.empty();
}

} // namespace

bool Claim(const std::filesystem::path& folder) {
    if (g_lock != nullptr) return true;
    const std::wstring name = LockName(folder);
    const ULONGLONG start = GetTickCount64();
    ULONGLONG shown = 0;
    for (;;) {
        DWORD pid = 0;
        if (TryLock(name, pid)) return true;
        const ULONGLONG now = GetTickCount64();
        if (shown == 0 && BringForward(pid)) shown = now;
        if (shown != 0 && now - shown >= kClosing) return false;
        if (shown == 0 && now - start >= kNoWindow) {
            MessageBoxW(nullptr, L"The game is already running, but it has no window.\n\nEnd WiiCompiled in Task Manager, then start it again.",
                        L"WiiCompiled 12-Player", MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
            return false;
        }
        Sleep(kLook);
    }
}

void Release() {
    if (g_lock != nullptr) CloseHandle(g_lock);
    g_lock = nullptr;
}

} // namespace SingleInstance

#else

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace SingleInstance {
namespace {

int g_lock = -1;

constexpr auto kLook = std::chrono::milliseconds(100); // between two looks
constexpr auto kClosing = std::chrono::seconds(5);     // what a copy that is closing gets to be gone

// Takes the lock. False: another copy has it, and `pid` is that copy (0: not known yet).
bool TryLock(const std::filesystem::path& file, long& pid) {
    pid = 0;
    // (O_CLOEXEC: a program the game starts must not keep the lock.)
    const int lock = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (lock < 0) return true; // (no lock to be had, e.g. a folder that can't be written: play on)
    int result = 0;
    do {
        result = ::flock(lock, LOCK_EX | LOCK_NB);
    } while (result != 0 && errno == EINTR);
    if (result != 0) {
        const bool taken = errno == EWOULDBLOCK;
        char text[32] = {};
        if (taken && ::pread(lock, text, sizeof(text) - 1, 0) > 0) pid = std::strtol(text, nullptr, 10);
        ::close(lock);
        return !taken; // (a file system without locks: play on)
    }
    const std::string mine = std::to_string(static_cast<long>(::getpid())) + "\n";
    if (::ftruncate(lock, 0) != 0 || ::pwrite(lock, mine.data(), mine.size(), 0) < 0) {
        // (the number is only for the message below)
    }
    g_lock = lock;
    return true;
}

} // namespace

// The other copy's window isn't brought forward here. A Mac does that by itself when the app is opened twice.
bool Claim(const std::filesystem::path& folder) {
    if (g_lock >= 0) return true;
    std::error_code ec;
    std::filesystem::create_directories(folder, ec); // (a first start: nothing has made it yet)
    const std::filesystem::path file = folder / ".one-copy.lock";
    const auto start = std::chrono::steady_clock::now();
    for (;;) {
        long pid = 0;
        if (TryLock(file, pid)) return true;
        if (std::chrono::steady_clock::now() - start >= kClosing) {
            std::fprintf(stderr, "WiiCompiled 12-Player is already running (process %ld).\n", pid);
            return false;
        }
        std::this_thread::sleep_for(kLook);
    }
}

void Release() {
    if (g_lock < 0) return;
    ::flock(g_lock, LOCK_UN); // (now, also if a copy of the handle lives on in a program being started)
    ::close(g_lock);
    g_lock = -1;
}

} // namespace SingleInstance

#endif
