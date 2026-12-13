// ev_util.h: small helpers shared by the 8/12-player mod's units (eight_view_mode.cpp and its fragments,
// eight_view_menu.cpp and its fragments). Module M1 of docs/8-player/79-consolidation-audit/a-eight-view.md
// section 2.1, step C3 of doc 79: pure moves, the same code as before, now defined once.
// Each user brings the names it needs into its own scope with `using ev::Name;`.
#pragma once

#include "memory.h"
#include "../mkw/guest_types.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

namespace ev {

// Guest registers around a guest call made from a hook (was lakitu.part.h).
struct SavedRegs {
    std::array<uint32_t, 32> gpr;
    uint32_t lr;
    uint32_t cr;
};

inline SavedRegs SaveRegisters(const CpuContext* ctx) {
    SavedRegs s;
    std::memcpy(s.gpr.data(), ctx->gpr, sizeof(uint32_t) * 32);
    s.lr = ctx->lr;
    s.cr = ctx->cr;
    return s;
}

inline void RestoreRegisters(CpuContext* ctx, const SavedRegs& s) {
    std::memcpy(ctx->gpr, s.gpr.data(), sizeof(uint32_t) * 32);
    ctx->lr = s.lr;
    ctx->cr = s.cr;
}

// A NUL-terminated guest string, at most max characters (was hud.part.h).
inline std::string ReadGuestString(uint32_t address, uint32_t max = 48) {
    std::string out;
    for (uint32_t i = 0; i < max; ++i) {
        const char c = static_cast<char>(Memory::Read8(address + i));
        if (c == '\0') {
            break;
        }
        out.push_back(c);
    }
    return out;
}

// Writes text and its NUL to guest memory (was eight_view_menu.cpp PutGuestString and
// menu_kart_select.part.h PutString, the same code).
inline void PutGuestString(uint32_t at, const char* text) {
    for (uint32_t k = 0; k <= std::strlen(text); ++k) {
        Memory::Write8(at + k, static_cast<uint8_t>(text[k]));
    }
}

// A direct child of a pane by name (Pane: child list, name); 0 if none (was hud.part.h).
inline uint32_t FindChildPane(uint32_t pane, const char* name) {
    using mkw::ui::Pane;
    const uint32_t count = Pane(pane).ChildCount().Get();
    const uint32_t head = Pane(pane).ChildListHead();
    uint32_t node = Memory::Read32(head); // ut::LinkList node: +0 next
    for (uint32_t i = 0; i < count && i < 64 && node != head && node >= 0x80000000u; ++i) {
        const uint32_t child = node - Pane::kLinkOffset;
        bool match = true;
        for (uint32_t k = 0;; ++k) {
            const char want = name[k];
            if (static_cast<char>(Memory::Read8(Pane(child).NameAddress() + k)) != want) {
                match = false;
                break;
            }
            if (want == '\0') {
                break;
            }
        }
        if (match) {
            return child;
        }
        node = Memory::Read32(node);
    }
    return 0;
}

// RGB (0-1) to hue (0-6), saturation and value (was wipe.part.h).
inline void RgbToHsv(float r, float g, float b, float& h, float& sat, float& v) {
    const float mx = std::max({r, g, b});
    const float mn = std::min({r, g, b});
    v = mx;
    const float d = mx - mn;
    sat = mx > 0.0f ? d / mx : 0.0f;
    if (d <= 0.0f) {
        h = 0.0f;
    } else if (mx == r) {
        h = std::fmod((g - b) / d, 6.0f);
    } else if (mx == g) {
        h = (b - r) / d + 2.0f;
    } else {
        h = (r - g) / d + 4.0f;
    }
    if (h < 0.0f) {
        h += 6.0f;
    }
}

} // namespace ev
