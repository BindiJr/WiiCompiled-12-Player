// The lock of a data folder (src/single_instance.h): its name, and that it comes free.
#include "single_instance.cpp"

#include <cstdio>

#if !defined(_WIN32)
#include <csignal>
#include <sys/wait.h>
#endif

int main() {
    int failures = 0;
    const auto expect = [&](bool ok, const char* what) {
        if (!ok) ++failures, std::printf("FAIL %s\n", what);
    };
    namespace fs = std::filesystem;
    using SingleInstance::LockName;
    const fs::path here = fs::temp_directory_path() / "wiicompiled-one-copy" / "UserData";
    fs::create_directories(here);
    expect(LockName(here) == LockName(here / ".." / "UserData" / ""), "one folder, two spellings");
    expect(LockName(here) != LockName(here.parent_path() / "UserData2"), "two folders: two test games side by side");
#if defined(_WIN32)
    std::wstring upper = here.wstring();
    for (wchar_t& c : upper) c = static_cast<wchar_t>(towupper(c));
    expect(LockName(here) == LockName(fs::path(upper)), "capitals don't matter");
    DWORD pid = 1;
    expect(SingleInstance::Claim(here), "the first copy");
    HANDLE mine = SingleInstance::g_lock;
    expect(!SingleInstance::TryLock(LockName(here), pid) && pid == GetCurrentProcessId() && SingleInstance::g_lock == mine, "the second sees the first");
    expect(!SingleInstance::BringForward(pid), "(no window here)");
    SingleInstance::Release();
    expect(SingleInstance::Claim(here), "free after a release");
    SingleInstance::Release();
#else
    const fs::path file = here / ".one-copy.lock";
    long pid = 0;
    expect(SingleInstance::Claim(here), "the first copy");
    const int mine = SingleInstance::g_lock;
    expect(mine >= 0 && (::fcntl(mine, F_GETFD) & FD_CLOEXEC) != 0, "the lock is there, and not for programs we start");
    expect(!SingleInstance::TryLock(file, pid) && pid == ::getpid() && SingleInstance::g_lock == mine, "the second sees the first");
    SingleInstance::Release();
    expect(SingleInstance::Claim(here), "free after a release");
    SingleInstance::Release();
    // A copy that is killed leaves the folder free.
    int ready[2] = {-1, -1};
    if (::pipe(ready) == 0) {
        const pid_t child = ::fork();
        if (child == 0) {
            const char ok = SingleInstance::Claim(here) ? 1 : 0;
            if (::write(ready[1], &ok, 1) != 1) ::_exit(1);
            for (;;) ::pause();
        }
        char ok = 0;
        expect(child > 0 && ::read(ready[0], &ok, 1) == 1 && ok == 1, "another process has it");
        expect(!SingleInstance::TryLock(file, pid) && pid == child, "and is seen");
        if (child > 0) {
            ::kill(child, SIGKILL);
            ::waitpid(child, nullptr, 0);
        }
        expect(SingleInstance::TryLock(file, pid) && SingleInstance::g_lock >= 0, "free once it is killed");
        SingleInstance::Release();
        ::close(ready[0]);
        ::close(ready[1]);
    }
#endif
    if (failures == 0) std::printf("single instance: all pass\n");
    return failures == 0 ? 0 : 1;
}
