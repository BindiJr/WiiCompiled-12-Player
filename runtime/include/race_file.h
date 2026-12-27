// The race file (docs/8-player/125-race-recorder.md): what it takes to run a finished race again. Written by
// race_recorder.cpp, one per race, beside its race log. Pure: no game, no disk; tested by tests/race_file_tests.cpp.
//
// Little-endian. "MKWRPLY1", u32 length and a JSON header (what made it, what race it was, the results: for people and
// lists), then the body: u32 steps, u8 solo testing, u8 solo player, u32 length and the race scenario, u32 length and the
// stream, and last a u32 checksum of everything from the steps on.
//
// The stream is a list of records in the order they happened. Only changes are in it, so held buttons cost nothing.
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace race_file {

// The version of the race itself, apart from the build's: goes up only when a change makes the same inputs drive another
// race (karts, items, CPUs, random draws), never for menus, graphics or speed.
constexpr uint32_t kRaceVersion = 1;
constexpr uint32_t kFormat = 1;
constexpr char kMagic[8] = {'M', 'K', 'W', 'R', 'P', 'L', 'Y', '1'};

constexpr uint32_t kRacers = 12;
constexpr uint32_t kInputBytes = 20;  // a race input state after its vtable
constexpr uint32_t kCoinGroups = 100; // the coin manager's list has room for this many
constexpr uint32_t kHashSteps = 60;   // a state hash every this many steps
using Input = std::array<uint8_t, kInputBytes>;

enum Kind : uint8_t {
    kStep = 1,  // varint: this many steps on; what follows is of that step
    kSeed,      // a clock-seeded generator made or reset for the race: u32 caller, varint ordinal, u32 (state and seed are that)
    kSeedWhole, // the same with any state: u32 caller, varint ordinal, u64 state, u64 seed
    kHumans,    // varint mask: the racers a controller drives from this step on
    kInput,     // u8 racer, 3 bytes: which of the 20 changed, then those bytes
    kBefore,    // u8 racer, 20 bytes: its input state of the update before, after a pause (the step before had another)
    kSecond,    // u64: where Raceinfo's second generator stood as the step began, when drawing had moved it
    kFar,       // u8 racer, u8: a CPU's driver went far from every camera (1) or came near (0); one-screen races
    kCoins,     // u8 group, u8: a coin group hidden on every screen (1) or not (0); Coin Runners
    kHash,      // u32: the state hash as the step began
    kEnd,       // varint step: the race was let go on this step
};

inline uint32_t Fnv(uint32_t hash, const uint8_t* data, size_t size) {
    for (size_t i = 0; i < size; ++i) {
        hash = (hash ^ data[i]) * 16777619u;
    }
    return hash;
}
constexpr uint32_t kFnvStart = 2166136261u;

// The stream while the race runs: a fixed buffer, taken once before the race. Once something doesn't fit, or the memory
// wasn't there, Ok() is false for good and nothing more is written.
class Stream {
public:
    bool Reserve(uint32_t capacity) {
        data_.reset(new (std::nothrow) uint8_t[capacity]); // (not cleared: untouched pages cost nothing)
        capacity_ = data_ ? capacity : 0;
        Restart();
        return ok_;
    }
    void Restart() {
        size_ = step_ = written_ = 0;
        ok_ = data_ != nullptr;
    }
    bool Ok() const { return ok_; }
    void Fail() { ok_ = false; }
    uint32_t Size() const { return size_; }
    const uint8_t* Data() const { return data_.get(); }
    void At(uint32_t step) { step_ = step; }

    void Seed(uint32_t caller, uint32_t ordinal, uint64_t state, uint64_t seed) {
        const bool simple = state == seed && (state >> 32) == 0;
        Begin(simple ? kSeed : kSeedWhole);
        Raw(caller, 4);
        Varint(ordinal);
        Raw(state, simple ? 4 : 8);
        if (!simple) {
            Raw(seed, 8);
        }
    }
    void Humans(uint32_t mask) { Begin(kHumans), Varint(mask); }
    void InputChange(uint32_t racer, const Input& from, const Input& to) {
        uint32_t mask = 0;
        for (uint32_t b = 0; b < kInputBytes; ++b) {
            mask |= from[b] != to[b] ? 1u << b : 0u;
        }
        if (mask == 0) {
            return;
        }
        Begin(kInput);
        Raw(racer, 1);
        Raw(mask, 3);
        for (uint32_t b = 0; b < kInputBytes; ++b) {
            if ((mask >> b & 1u) != 0) {
                Raw(to[b], 1);
            }
        }
    }
    void Before(uint32_t racer, const Input& input) {
        Begin(kBefore);
        Raw(racer, 1);
        for (const uint8_t b : input) {
            Raw(b, 1);
        }
    }
    void Second(uint64_t state) { Begin(kSecond), Raw(state, 8); }
    void Far(uint32_t racer, uint8_t away) { Begin(kFar), Raw(racer, 1), Raw(away, 1); }
    void Coins(uint32_t group, uint8_t hidden) { Begin(kCoins), Raw(group, 1), Raw(hidden, 1); }
    void Hash(uint32_t hash) { Begin(kHash), Raw(hash, 4); }
    void End(uint32_t step) { Begin(kEnd), Varint(step); }

private:
    void Begin(Kind kind) {
        if (step_ != written_) {
            Raw(kStep, 1);
            Varint(step_ - written_);
            written_ = step_;
        }
        Raw(kind, 1);
    }
    void Raw(uint64_t value, uint32_t bytes) {
        if (!ok_ || capacity_ - size_ < bytes) {
            ok_ = false;
            return;
        }
        for (uint32_t b = 0; b < bytes; ++b) {
            data_[size_++] = static_cast<uint8_t>(value >> (8 * b));
        }
    }
    void Varint(uint32_t value) {
        for (; value >= 0x80; value >>= 7) {
            Raw((value & 0x7F) | 0x80, 1);
        }
        Raw(value, 1);
    }

    std::unique_ptr<uint8_t[]> data_;
    uint32_t capacity_ = 0, size_ = 0;
    uint32_t step_ = 0, written_ = 0;
    bool ok_ = false;
};

// What isn't in the stream.
struct Race {
    uint32_t steps = 0;
    uint8_t soloTesting = 0, soloPlayer = 0;
    std::vector<uint8_t> scenario; // Racedata's race scenario as the race started
};

inline void Append32(std::string& out, uint32_t value) {
    for (uint32_t b = 0; b < 4; ++b) {
        out += static_cast<char>(value >> (8 * b) & 0xFF);
    }
}

// The whole file.
inline std::string Build(const std::string& header, const Race& race, const uint8_t* stream, uint32_t size) {
    std::string out(kMagic, sizeof(kMagic));
    out.reserve(out.size() + header.size() + race.scenario.size() + size + 32);
    Append32(out, static_cast<uint32_t>(header.size()));
    out += header;
    const size_t body = out.size();
    Append32(out, race.steps);
    out += static_cast<char>(race.soloTesting);
    out += static_cast<char>(race.soloPlayer);
    Append32(out, static_cast<uint32_t>(race.scenario.size()));
    out.append(reinterpret_cast<const char*>(race.scenario.data()), race.scenario.size());
    Append32(out, size);
    out.append(reinterpret_cast<const char*>(stream), size);
    Append32(out, Fnv(kFnvStart, reinterpret_cast<const uint8_t*>(out.data()) + body, out.size() - body));
    return out;
}

// A file read back.
struct Parsed {
    struct SeedOf {
        uint32_t caller, ordinal;
        uint64_t state, seed;
    };
    struct InputAt {
        uint32_t step;
        uint8_t racer;
        Input input; // whole, not only what changed
    };
    struct FlagAt {
        uint32_t step;
        uint8_t which, value;
    };
    std::string header;
    Race race;
    std::vector<SeedOf> seeds;
    std::vector<std::pair<uint32_t, uint32_t>> humans; // (step, mask)
    std::vector<InputAt> inputs, before;
    std::vector<std::pair<uint32_t, uint64_t>> second; // (step, state)
    std::vector<FlagAt> fars, coins; // (not "far": windows.h defines it)
    std::vector<std::pair<uint32_t, uint32_t>> hashes; // (step, hash)
    uint32_t endStep = 0;                              // 0: never let go
};

// Empty when the file is whole; otherwise what is wrong with it.
inline std::string Parse(const std::string& file, Parsed& out) {
    out = Parsed{};
    size_t at = sizeof(kMagic), end = file.size();
    bool ok = true;
    const auto raw = [&](uint32_t bytes) {
        uint64_t value = 0;
        if (!ok || end - at < bytes) {
            ok = false;
            return value;
        }
        for (uint32_t b = 0; b < bytes; ++b) {
            value |= static_cast<uint64_t>(static_cast<uint8_t>(file[at++])) << (8 * b);
        }
        return value;
    };
    const auto varint = [&] {
        uint32_t value = 0;
        for (uint32_t shift = 0; ok && shift < 35; shift += 7) {
            const uint32_t b = static_cast<uint32_t>(raw(1));
            value |= (b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                break;
            }
        }
        return value;
    };
    if (file.size() < sizeof(kMagic) || std::memcmp(file.data(), kMagic, sizeof(kMagic)) != 0) {
        return "not a race file";
    }
    const uint32_t headerSize = static_cast<uint32_t>(raw(4));
    if (!ok || end - at < headerSize) {
        return "cut off in the header";
    }
    out.header = file.substr(at, headerSize);
    at += headerSize;
    if (end - at < 4) {
        return "cut off after the header";
    }
    const size_t body = at;
    end -= 4;
    at = end, end += 4;
    const uint32_t sum = static_cast<uint32_t>(raw(4));
    at = body, end -= 4;
    if (Fnv(kFnvStart, reinterpret_cast<const uint8_t*>(file.data()) + body, end - body) != sum) {
        return "damaged (checksum)";
    }
    out.race.steps = static_cast<uint32_t>(raw(4));
    out.race.soloTesting = static_cast<uint8_t>(raw(1));
    out.race.soloPlayer = static_cast<uint8_t>(raw(1));
    const uint32_t scenario = static_cast<uint32_t>(raw(4));
    if (!ok || end - at < scenario) {
        return "cut off in the scenario";
    }
    out.race.scenario.assign(file.begin() + static_cast<std::ptrdiff_t>(at), file.begin() + static_cast<std::ptrdiff_t>(at + scenario));
    at += scenario;
    if (const uint32_t stream = static_cast<uint32_t>(raw(4)); !ok || end - at != stream) {
        return "wrong stream length";
    }
    uint32_t step = 0;
    std::array<Input, kRacers> now{};
    while (ok && at < end) {
        const uint8_t kind = static_cast<uint8_t>(raw(1));
        if (kind == kStep) {
            step += varint();
        } else if (kind == kSeed || kind == kSeedWhole) {
            Parsed::SeedOf s{};
            s.caller = static_cast<uint32_t>(raw(4));
            s.ordinal = varint();
            s.state = raw(kind == kSeed ? 4 : 8);
            s.seed = kind == kSeed ? s.state : raw(8);
            out.seeds.push_back(s);
        } else if (kind == kHumans) {
            out.humans.emplace_back(step, varint());
        } else if (kind == kInput || kind == kBefore) {
            const uint32_t racer = static_cast<uint32_t>(raw(1));
            if (racer >= kRacers) {
                return "a racer that can't be";
            }
            const uint32_t mask = kind == kInput ? static_cast<uint32_t>(raw(3)) : (1u << kInputBytes) - 1u;
            Input input = now[racer];
            for (uint32_t b = 0; b < kInputBytes; ++b) {
                if ((mask >> b & 1u) != 0) {
                    input[b] = static_cast<uint8_t>(raw(1));
                }
            }
            if (kind == kInput) {
                now[racer] = input;
            }
            (kind == kInput ? out.inputs : out.before).push_back({step, static_cast<uint8_t>(racer), input});
        } else if (kind == kSecond) {
            out.second.emplace_back(step, raw(8));
        } else if (kind == kFar || kind == kCoins) {
            Parsed::FlagAt f{step, 0, 0};
            f.which = static_cast<uint8_t>(raw(1));
            f.value = static_cast<uint8_t>(raw(1));
            if (f.which >= (kind == kFar ? kRacers : kCoinGroups)) {
                return "a flag that can't be";
            }
            (kind == kFar ? out.fars : out.coins).push_back(f);
        } else if (kind == kHash) {
            out.hashes.emplace_back(step, static_cast<uint32_t>(raw(4)));
        } else if (kind == kEnd) {
            out.endStep = varint();
        } else {
            return "an unknown record";
        }
    }
    return ok ? std::string() : std::string("cut off in the stream");
}

} // namespace race_file
