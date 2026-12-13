#pragma once
// Pads that need telling apart by USB vendor and product id (doc 79 b-input.md, section 2.9 and table-driven
// candidate 1). One row per device instead of hand-written id checks in each file. Doc 79 step C4 starts it
// with the checks of the F10 menu's files (settings_overlay.cpp, unopened_controllers_win.cpp); aurora's,
// pad.cpp's and trigger_feel.cpp's copies are for later steps (C5 onward).
#include <cstdint>

namespace pad_quirks {

// Stick dead zones by pad type (docs/8-player/45-dead-zones.md; settings_overlay.cpp explains the figures).
inline constexpr uint16_t kWideStickDeadZone = 5900;        // ~18%: Xbox, GameCube, Joy-Cons, unknown
inline constexpr uint16_t kPreciseStickDeadZone = 2000;     // ~6%: Switch Pro, 8BitDo in Switch mode
inline constexpr uint16_t kPlayStationStickDeadZone = 2600; // ~8%: DualShock 4 / DualSense
// Zones that count as "not chosen by the user": aurora's 8000, an earlier test build's 3900, and the three above.
inline constexpr uint16_t kDefaultStickDeadZones[] = {8000, 3900, kWideStickDeadZone, kPreciseStickDeadZone,
                                                      kPlayStationStickDeadZone};

inline constexpr uint16_t kNintendo = 0x057E;
inline constexpr uint16_t kValve = 0x28DE;
inline constexpr uint16_t kAnyProduct = 0;

struct PadQuirks {
    uint16_t vendor;
    uint16_t product;    // kAnyProduct: every product of the vendor without a row of its own
    bool gameCube;       // GameCube adapter / NSO GameCube pad; reports as a Switch Pro
    bool sdlLeavesAlone; // SDL opens no joystick for it on purpose; not a "controller not opened"
    bool valveDesktop;   // Steam's desktop layout maps B to Escape on it
    uint16_t stickZone;  // stick dead zone by device; 0: by SDL pad type
};

inline constexpr PadQuirks kPadQuirks[] = {
    // vendor     product       gameCube sdlLeavesAlone valveDesktop stickZone
    {kNintendo, 0x0337, true, false, false, kWideStickDeadZone},      // GameCube adapter
    {kNintendo, 0x2073, true, false, false, kWideStickDeadZone},      // NSO GameCube pad
    {kNintendo, 0x0306, false, true, false, 0},                       // Wii Remote: the game's Bluetooth stack
    {kNintendo, 0x0330, false, true, false, 0},                       // Wii Remote Plus: likewise
    {kValve, 0x11FF, false, true, false, 0},                          // Steam Input's virtual pad
    {kValve, kAnyProduct, false, true, true, 0},                      // Valve's own (Steam Input's)
};

// The row for a device: its own, else its vendor's kAnyProduct row, else nullptr.
inline constexpr const PadQuirks* Find(uint16_t vendor, uint16_t product) {
    const PadQuirks* any = nullptr;
    for (const PadQuirks& q : kPadQuirks) {
        if (q.vendor != vendor) continue;
        if (q.product == product) return &q;
        if (q.product == kAnyProduct) any = &q;
    }
    return any;
}

inline constexpr bool IsGameCube(uint16_t vendor, uint16_t product) {
    const PadQuirks* q = Find(vendor, product);
    return q != nullptr && q->gameCube;
}
inline constexpr bool SdlLeavesAlone(uint16_t vendor, uint16_t product) {
    const PadQuirks* q = Find(vendor, product);
    return q != nullptr && q->sdlLeavesAlone;
}
inline constexpr bool ValveDesktopLayout(uint16_t vendor, uint16_t product) {
    const PadQuirks* q = Find(vendor, product);
    return q != nullptr && q->valveDesktop;
}
inline constexpr uint16_t DeviceStickZone(uint16_t vendor, uint16_t product) {
    const PadQuirks* q = Find(vendor, product);
    return q != nullptr ? q->stickZone : 0;
}
inline constexpr bool IsDefaultStickDeadZone(uint16_t zone) {
    for (const uint16_t z : kDefaultStickDeadZones) {
        if (z == zone) return true;
    }
    return false;
}

// The rows give the same answers as the checks they replaced (settings_overlay.cpp before doc 79 C4).
static_assert(IsGameCube(kNintendo, 0x0337) && IsGameCube(kNintendo, 0x2073) && !IsGameCube(kNintendo, 0x2009));
static_assert(SdlLeavesAlone(kValve, 0x1102) && SdlLeavesAlone(kNintendo, 0x0306) &&
              SdlLeavesAlone(kNintendo, 0x0330) && !SdlLeavesAlone(kNintendo, 0x0337));
static_assert(ValveDesktopLayout(kValve, 0x1102) && !ValveDesktopLayout(kValve, 0x11FF) &&
              !ValveDesktopLayout(kNintendo, 0x0306));
static_assert(IsDefaultStickDeadZone(8000) && IsDefaultStickDeadZone(3900) && !IsDefaultStickDeadZone(4000));

} // namespace pad_quirks
