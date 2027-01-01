// The other PC's address as it is typed on the Online page (docs/8-player/130-rollback.md section 10): four numbers, the dots
// by themselves where only a dot can follow. And the list of those reached before. The rules alone:
// tests/race_link_address_tests.cpp.
#pragma once

#include "race_link_line.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace race_link_address {
constexpr size_t kLongest = 15;
// The number, or 0 when the text isn't a whole address.
inline uint32_t Parse(std::string_view text) {
    uint32_t all = 0, part = 0, digits = 0, dots = 0;
    for (const char c : text) {
        if (c == '.') {
            if (digits == 0 || ++dots > 3) return 0;
            all = all << 8 | part;
            part = digits = 0;
        } else if (c < '0' || c > '9' || ++digits > 3 || (part = part * 10 + static_cast<uint32_t>(c - '0')) > 255) {
            return 0;
        }
    }
    return dots == 3 && digits != 0 ? all << 8 | part : 0;
}
inline bool CanCall(std::string_view text) {
    const uint32_t a = Parse(text);
    return a != 0 && race_link_line::PrivateAddress(a);
}
// One key: false, and nothing changes, when it can't come here.
inline bool Type(std::string& text, char c) {
    const size_t dot = text.rfind('.');
    const std::string part = dot == std::string::npos ? text : text.substr(dot + 1);
    const auto dots = std::count(text.begin(), text.end(), '.');
    if (c == '.') {
        if (part.empty() || dots == 3) return false;
        text += c;
        return true;
    }
    if (c < '0' || c > '9') return false;
    const int with = part.empty() ? c - '0' : std::stoi(part) * 10 + (c - '0');
    if (part.size() == 3 || with > 255 || part == "0") { // (this number is full: the next one)
        if (dots == 3) return false;
        text += '.';
    }
    text += c;
    return true;
}
// Pasted or from the file: the address in it, "" when there is none.
inline std::string Clean(std::string_view text) {
    const size_t from = text.find_first_of("0123456789");
    if (from == std::string_view::npos) return {};
    const size_t to = text.find_first_not_of("0123456789.", from);
    const std::string_view one = text.substr(from, to == std::string_view::npos ? to : to - from);
    return CanCall(one) ? std::string(one) : std::string();
}

struct Known {
    std::string address, names; // who was there
};
constexpr size_t kKnownMost = 5;
// It was reached: first in the list. (names "": as before)
inline void Reached(std::vector<Known>& list, const std::string& address, const std::string& names) {
    Known k{address, names};
    for (const Known& o : list) {
        if (o.address == address && names.empty()) k.names = o.names;
    }
    std::erase_if(list, [&](const Known& o) { return o.address == address; });
    list.insert(list.begin(), k);
    if (list.size() > kKnownMost) list.resize(kKnownMost);
}
} // namespace race_link_address
