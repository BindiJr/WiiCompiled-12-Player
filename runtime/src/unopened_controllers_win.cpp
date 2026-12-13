// The HID scan behind F10's "controller not opened" notice, moved out of settings_overlay.cpp (doc 79 C4).
#include "unopened_controllers.h"
#include "pad_quirks.h"

#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#endif

namespace settings_overlay {
namespace {
#if defined(_WIN32)
// The device's product string, or "" (hid.dll is loaded on first use; the runtime doesn't link it).
std::string HidProductName(HANDLE device) {
    using GetProductString = BOOLEAN(__stdcall*)(HANDLE, PVOID, ULONG);
    static const GetProductString getProduct = [] {
        HMODULE hid = LoadLibraryW(L"hid.dll");
        return hid != nullptr ? reinterpret_cast<GetProductString>(GetProcAddress(hid, "HidD_GetProductString"))
                              : nullptr;
    }();
    UINT length = 0;
    if (getProduct == nullptr || GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, nullptr, &length) != 0 || length == 0) {
        return {};
    }
    std::wstring path(length, L'\0');
    if (GetRawInputDeviceInfoW(device, RIDI_DEVICENAME, path.data(), &length) == static_cast<UINT>(-1)) {
        return {};
    }
    const HANDLE file = CreateFileW(path.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return {};
    }
    wchar_t text[128]{};
    const bool ok = getProduct(file, text, sizeof(text)) != 0;
    CloseHandle(file);
    if (!ok || text[0] == 0) {
        return {};
    }
    char utf8[256]{};
    WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
    return utf8;
}
#endif

} // namespace

// HID gamepads and joysticks Windows lists that SDL has no joystick for.
std::vector<UnopenedController> FindUnopenedControllers() {
    std::vector<UnopenedController> found;
#if defined(_WIN32)
    UINT count = 0;
    if (GetRawInputDeviceList(nullptr, &count, sizeof(RAWINPUTDEVICELIST)) != 0 || count == 0) {
        return found;
    }
    std::vector<RAWINPUTDEVICELIST> devices(count);
    count = GetRawInputDeviceList(devices.data(), &count, sizeof(RAWINPUTDEVICELIST));
    if (count == static_cast<UINT>(-1)) {
        return found;
    }
    std::vector<std::pair<uint16_t, uint16_t>> opened;
    int joysticks = 0;
    if (SDL_JoystickID* ids = SDL_GetJoysticks(&joysticks)) {
        for (int i = 0; i < joysticks; ++i) {
            opened.emplace_back(SDL_GetJoystickVendorForID(ids[i]), SDL_GetJoystickProductForID(ids[i]));
        }
        SDL_free(ids);
    }
    for (UINT i = 0; i < count; ++i) {
        if (devices[i].dwType != RIM_TYPEHID) {
            continue;
        }
        RID_DEVICE_INFO info{};
        info.cbSize = sizeof(info);
        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoW(devices[i].hDevice, RIDI_DEVICEINFO, &info, &size) == static_cast<UINT>(-1)) {
            continue;
        }
        // Generic desktop page: 0x04 joystick, 0x05 gamepad.
        if (info.hid.usUsagePage != 0x01 || (info.hid.usUsage != 0x04 && info.hid.usUsage != 0x05)) {
            continue;
        }
        const auto vendor = static_cast<uint16_t>(info.hid.dwVendorId);
        const auto product = static_cast<uint16_t>(info.hid.dwProductId);
        // Devices SDL leaves alone on purpose: Valve's (Steam Input's own), and Wii Remotes,
        // which belong to the game's Bluetooth stack.
        if (pad_quirks::SdlLeavesAlone(vendor, product)) {
            continue;
        }
        const auto same = [&](const auto& v) { return v.first == vendor && v.second == product; };
        if (std::any_of(opened.begin(), opened.end(), same) ||
            std::any_of(found.begin(), found.end(), [&](const UnopenedController& c) {
                return c.vendor == vendor && c.product == product;
            })) {
            continue;
        }
        UnopenedController controller{vendor, product, HidProductName(devices[i].hDevice)};
        if (controller.name.empty()) {
            char id[32];
            std::snprintf(id, sizeof(id), "controller %04X:%04X", vendor, product);
            controller.name = id;
        }
        found.push_back(std::move(controller));
    }
#endif
    return found;
}
} // namespace settings_overlay
