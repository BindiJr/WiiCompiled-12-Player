#pragma once
// Who guides the group on our menu pages (docs/8-player/119, section 7): one player changes the rules and takes everyone on
// or back, the others only act on their own picks. Apart from the game, for the unit tests; the pages' side of it is
// menu_front_end_lead.part.h, which every press for the group asks.
//   - The player with the lowest number leads. They keep it wherever they sit: someone new who takes a free seat with a
//     lower number doesn't.
//   - They leave: whoever has the lowest number now leads. Back on the same controller, they lead again.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace group_lead {
constexpr uint32_t kSeats = 12;

class Lead {
public:
    // Once a frame and after anyone comes or goes. `in`: a bit a seat; `key(seat)`: the controller there ("" gone).
    template <class Key>
    void Update(uint32_t in, Key&& key) {
        for (uint32_t s = 0; s < kSeats; ++s) {
            const bool here = (in >> s & 1u) != 0;
            if (!here && who_[s] != 0) { // (left)
                left_.push_back({pad_[s], who_[s]});
                if (left_.size() > 32) left_.erase(left_.begin());
                who_[s] = 0;
                pad_[s].clear();
            }
        }
        for (uint32_t s = 0; s < kSeats; ++s) {
            if ((in >> s & 1u) == 0) continue;
            if (std::string now = key(s); !now.empty()) pad_[s] = std::move(now); // (a spare controller may have taken over)
            if (who_[s] != 0) continue;
            const auto back = std::find_if(left_.rbegin(), left_.rend(), [&](const auto& l) { return !pad_[s].empty() && l.first == pad_[s]; });
            if (back != left_.rend()) {
                who_[s] = back->second;
                left_.erase(std::next(back).base());
            } else {
                who_[s] = ++last_;
            }
        }
        if (const int s = Seat(in); s >= 0 && std::find(led_.begin(), led_.end(), who_[static_cast<size_t>(s)]) == led_.end()) led_.push_back(who_[static_cast<size_t>(s)]);
    }
    // Who leads among these seats: whoever led first, else the lowest number; -1 nobody.
    int Seat(uint32_t in) const {
        for (const uint32_t w : led_) {
            for (uint32_t s = 0; s < kSeats; ++s) {
                if ((in >> s & 1u) != 0 && who_[s] == w) return static_cast<int>(s);
            }
        }
        in &= (1u << kSeats) - 1u;
        return in != 0 ? std::countr_zero(in) : -1;
    }
    void Swap(uint32_t a, uint32_t b) { // two seats traded
        std::swap(who_[a], who_[b]);
        std::swap(pad_[a], pad_[b]);
    }
    void Reset() { *this = Lead{}; }

private:
    std::array<uint32_t, kSeats> who_{};  // the person on each seat (0 nobody)
    std::array<std::string, kSeats> pad_; // and their controller
    std::vector<uint32_t> led_;           // who has led, the first first
    std::vector<std::pair<std::string, uint32_t>> left_;
    uint32_t last_ = 0;
};
} // namespace group_lead
