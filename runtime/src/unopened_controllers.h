#pragma once
// HID gamepads and joysticks Windows lists that SDL has no joystick for (F10 > Controls and the startup
// screen name them). Moved out of settings_overlay.cpp (doc 79 C4); Windows only, empty elsewhere.
#include <cstdint>
#include <string>
#include <vector>

namespace settings_overlay {
struct UnopenedController {
    uint16_t vendor = 0;
    uint16_t product = 0;
    std::string name;
};

std::vector<UnopenedController> FindUnopenedControllers();
} // namespace settings_overlay
