#pragma once
// One copy of the game for each UserData folder. On the first game night (Dec 27, 2026) the icon started two copies
// 130 ms apart: both played, both read every controller, both had sound and both wrote the same name tags.

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace SingleInstance {

// The lock's name for a data folder: the same for every spelling of one folder's path, another for another folder.
inline std::wstring LockName(const std::filesystem::path& folder) {
    std::error_code ec;
    std::filesystem::path full = std::filesystem::weakly_canonical(folder, ec);
    if (ec) full = std::filesystem::absolute(folder, ec);
    std::wstring text = full.lexically_normal().generic_wstring();
    while (text.size() > 1 && text.back() == L'/') text.pop_back();
    uint64_t hash = 14695981039346656037ull; // (FNV-1a)
    for (wchar_t c : text) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c + 32);
        hash = (hash ^ static_cast<uint16_t>(c)) * 1099511628211ull;
    }
    std::wstring name = L"Local\\WiiCompiled-one-copy-";
    for (int shift = 60; shift >= 0; shift -= 4) name += L"0123456789abcdef"[hash >> shift & 15u];
    return name;
}

// True: this is the only copy on this folder, go on. False: another one plays; its window is in front now, exit.
// A copy that is closing is waited for. (Mac and Linux: the other window is left where it is.)
bool Claim(const std::filesystem::path& folder);
// Before the game starts itself again: the new copy may have the folder.
void Release();

} // namespace SingleInstance
