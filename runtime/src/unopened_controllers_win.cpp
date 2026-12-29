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
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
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
#elif defined(__APPLE__)
// A device's number or text from the system's registry; reading it opens nothing and asks for no permission.
// (Parent entries are looked at too: some drivers leave the ids to the USB or Bluetooth device above.)
CFTypeRef CopyRegistryValue(io_service_t device, CFStringRef key) {
    return IORegistryEntrySearchCFProperty(device, kIOServicePlane, key, kCFAllocatorDefault,
                                           kIORegistryIterateRecursively | kIORegistryIterateParents);
}
uint32_t RegistryNumber(io_service_t device, CFStringRef key) {
    int64_t number = 0;
    if (const CFTypeRef value = CopyRegistryValue(device, key)) {
        if (CFGetTypeID(value) == CFNumberGetTypeID()) {
            CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberSInt64Type, &number);
        }
        CFRelease(value);
    }
    return static_cast<uint32_t>(number);
}
std::string RegistryText(io_service_t device, CFStringRef key) {
    char utf8[256]{};
    if (const CFTypeRef value = CopyRegistryValue(device, key)) {
        if (CFGetTypeID(value) == CFStringGetTypeID() &&
            !CFStringGetCString(static_cast<CFStringRef>(value), utf8, sizeof(utf8), kCFStringEncodingUTF8)) {
            utf8[0] = 0;
        }
        CFRelease(value);
    }
    return utf8;
}
#endif

} // namespace

// HID gamepads and joysticks Windows or macOS lists that SDL has no joystick for.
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
#elif defined(__APPLE__)
    std::vector<std::pair<uint16_t, uint16_t>> opened;
    int joysticks = 0;
    if (SDL_JoystickID* ids = SDL_GetJoysticks(&joysticks)) {
        for (int i = 0; i < joysticks; ++i) {
            opened.emplace_back(SDL_GetJoystickVendorForID(ids[i]), SDL_GetJoystickProductForID(ids[i]));
        }
        SDL_free(ids);
    }
    // Pads SDL gets from Apple's controller framework come without their real numbers: the maker's with a likely
    // model, or Apple's own for a make it doesn't know. So a pad of the same make counts as opened, and with one
    // under Apple's number there is no telling: say nothing rather than something wrong.
    constexpr uint16_t kApple = 0x05AC;
    if (std::any_of(opened.begin(), opened.end(), [](const auto& v) { return v.first == kApple; })) {
        return found;
    }
    io_iterator_t devices = IO_OBJECT_NULL;
    // (0: the default port. The call takes over the matching dictionary.)
    if (IOServiceGetMatchingServices(0, IOServiceMatching("IOHIDDevice"), &devices) != KERN_SUCCESS) {
        return found;
    }
    while (const io_service_t device = IOIteratorNext(devices)) {
        const uint32_t page = RegistryNumber(device, CFSTR("PrimaryUsagePage"));
        const uint32_t usage = RegistryNumber(device, CFSTR("PrimaryUsage"));
        const auto vendor = static_cast<uint16_t>(RegistryNumber(device, CFSTR("VendorID")));
        const auto product = static_cast<uint16_t>(RegistryNumber(device, CFSTR("ProductID")));
        // Generic desktop page: 0x04 joystick, 0x05 gamepad. No number: a virtual device.
        const bool pad = page == 0x01 && (usage == 0x04 || usage == 0x05) && vendor != 0;
        const auto make = [&](const auto& v) { return v.first == vendor; };
        const auto same = [&](const UnopenedController& c) { return c.vendor == vendor && c.product == product; };
        if (pad && !pad_quirks::SdlLeavesAlone(vendor, product) &&
            std::none_of(opened.begin(), opened.end(), make) && std::none_of(found.begin(), found.end(), same)) {
            UnopenedController controller{vendor, product, RegistryText(device, CFSTR("Product"))};
            if (controller.name.empty()) {
                char id[32];
                std::snprintf(id, sizeof(id), "controller %04X:%04X", vendor, product);
                controller.name = id;
            }
            found.push_back(std::move(controller));
        }
        IOObjectRelease(device);
    }
    IOObjectRelease(devices);
#endif
    return found;
}
} // namespace settings_overlay
