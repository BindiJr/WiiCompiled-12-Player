// The lock of a data folder (src/single_instance.h): its name, and that it comes free.
#include "single_instance.cpp"

#include <cstdio>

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
#endif
    if (failures == 0) std::printf("single instance: all pass\n");
    return failures == 0 ? 0 : 1;
}
