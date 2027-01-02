// Whom the Online page calls (docs/8-player/130-rollback.md section 10): a join code, five letters and digits that are the other
// PC's address written shorter (nobody is asked what it means), or the address itself: four numbers, the dots by themselves where
// only a dot can follow. Every address we call begins with a 1, which no code has. And those reached before. The rules alone:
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
constexpr size_t kCodeLength = 5;
constexpr std::string_view kCodeKeys = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"; // (no I, O, 0, 1: they look alike)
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
// 100.64.0.0/10 (Tailscale's) and 192.168.0.0/16 (most homes') have a code; any other home's address is told as it is. Times 7, so
// that most slips of the finger are no code at all (six of seven).
constexpr uint32_t kCodeCheck = 7, kFar = 100u << 24 | 64u << 16, kFarMany = 1u << 22, kHome = 192u << 24 | 168u << 16, kHomeMany = 1u << 16;
static_assert((kFarMany + kHomeMany) * kCodeCheck <= 1u << 25);
constexpr bool FarAddress(uint32_t a) { return a - kFar < kFarMany; }
inline std::string Code(uint32_t address) {
    const uint32_t which = FarAddress(address) ? address - kFar : address - kHome < kHomeMany ? address - kHome + kFarMany : ~0u;
    if (which == ~0u) return {};
    std::string out(kCodeLength, 'A');
    uint32_t n = which * kCodeCheck;
    for (size_t k = kCodeLength; k-- > 0; n /= 32) out[k] = kCodeKeys[n % 32];
    return out;
}
inline char CodeKey(char c) { // as a code has it, or 0
    c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    return kCodeKeys.find(c) != std::string_view::npos ? c : '\0';
}
inline uint32_t FromCode(std::string_view text) { // 0: no code
    if (text.size() != kCodeLength) return 0;
    uint32_t n = 0;
    for (const char c : text) {
        const char key = CodeKey(c);
        if (key == 0) return 0;
        n = n * 32 + static_cast<uint32_t>(kCodeKeys.find(key));
    }
    const uint32_t which = n / kCodeCheck;
    if (n % kCodeCheck != 0 || which >= kFarMany + kHomeMany) return 0;
    return which < kFarMany ? kFar + which : kHome + which - kFarMany;
}
// An address being typed, not a code.
inline bool Numbers(std::string_view text) { return !text.empty() && text[0] == '1'; }
inline std::string Dotted(uint32_t a) {
    return std::to_string(a >> 24) + "." + std::to_string(a >> 16 & 255u) + "." + std::to_string(a >> 8 & 255u) + "." + std::to_string(a & 255u);
}
// How people tell it each other.
inline std::string Told(uint32_t a) {
    const std::string code = Code(a);
    return code.empty() ? Dotted(a) : code;
}
inline bool CanCall(std::string_view text) {
    const uint32_t a = Parse(text);
    return a != 0 && race_link_line::PrivateAddress(a);
}
// One key: false, and nothing changes, when it can't come here.
inline bool Type(std::string& text, char c) {
    if (!Numbers(text) && !(text.empty() && c == '1')) {
        if (CodeKey(c) == 0 || text.size() >= kCodeLength) return false;
        text += CodeKey(c);
        return true;
    }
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
// What was typed, as an address to call: "" when it is neither a code nor one of ours.
inline std::string Called(std::string_view text) {
    if (const uint32_t a = FromCode(text); a != 0) return Dotted(a);
    return CanCall(text) ? std::string(text) : std::string();
}
// Pasted: the code in it, "" when there is none.
inline std::string CleanCode(std::string_view text) {
    const auto word = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
    for (size_t at = 0; at < text.size();) {
        size_t to = at;
        while (to < text.size() && word(text[to])) ++to;
        const std::string_view one = text.substr(at, to - at); // (among other words only in capitals, as it is shown: "there" is one too)
        const bool alone = text.find_first_not_of(" \r\n\t", to) == std::string_view::npos && text.find_first_not_of(" \r\n\t") == at;
        if (FromCode(one) != 0 && (alone || one.find_first_of("abcdefghijklmnopqrstuvwxyz") == std::string_view::npos)) {
            std::string code(one);
            for (char& c : code) c = CodeKey(c);
            return code;
        }
        at = to + 1;
    }
    return {};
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
