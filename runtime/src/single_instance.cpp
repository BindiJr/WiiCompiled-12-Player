// See single_instance.h.
// The lock is a named block of shared memory with the first copy's process id in it. Windows removes it with the last
// handle to it, so a crash or a killed process leaves nothing behind. A second copy never keeps a handle.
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

namespace SingleInstance {
bool Claim(const std::filesystem::path&) { return true; }
void Release() {}
} // namespace SingleInstance

#endif
