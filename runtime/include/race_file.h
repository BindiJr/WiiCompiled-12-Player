// The race file (docs/8-player/125-race-recorder.md): what it takes to run a finished race again. Written by
// race_recorder.cpp, one per race, beside its race log. Pure: no game, no disk; tested by tests/race_file_tests.cpp.
//
// The file, little-endian: "MKWRPLY1", u8 keep (1: no clean-up may delete it; set in place), u32 length and a JSON header
// (what race it was, for lists: nothing else needs unpacking), then u8 how the rest is packed (Packing), u32 its size, u32
// its size packed, u32 its checksum, and the rest: the race in columns, each kind of data together (ToColumns).
//
// While the race runs it is a stream of records instead, in the order things happened, and only changes (Stream).
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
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
    kHash,      // u16: the state hash as the step began
    kHeld,      // u8 racer, u8 0 or 1, 20 bytes: as the race started, its CPU holder's input (0) or the one before (1). A
                // player's kart reads it for one step as they finish, and it is left over from the race before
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
    void Held(uint32_t racer, uint32_t last, const Input& input) {
        Begin(kHeld);
        Raw(racer, 1), Raw(last, 1);
        for (const uint8_t b : input) {
            Raw(b, 1);
        }
    }
    void Second(uint64_t state) { Begin(kSecond), Raw(state, 8); }
    void Far(uint32_t racer, uint8_t away) { Begin(kFar), Raw(racer, 1), Raw(away, 1); }
    void Coins(uint32_t group, uint8_t hidden) { Begin(kCoins), Raw(group, 1), Raw(hidden, 1); }
    void Hash(uint32_t hash) { Begin(kHash), Raw(hash & 0xFFFF, 2); }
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

// A whole race, from a stream or from a file.
struct Parsed {
    struct SeedOf {
        uint32_t caller, ordinal;
        uint64_t state, seed;
        bool operator==(const SeedOf& o) const { return caller == o.caller && ordinal == o.ordinal && state == o.state && seed == o.seed; }
    };
    struct InputAt {
        uint32_t step;
        uint8_t racer;
        Input input; // whole, not only what changed
        bool operator==(const InputAt& o) const { return step == o.step && racer == o.racer && input == o.input; }
    };
    struct FlagAt {
        uint32_t step;
        uint8_t which, value;
        bool operator==(const FlagAt& o) const { return step == o.step && which == o.which && value == o.value; }
    };
    std::string header;
    bool keep = false;
    Race race;
    std::vector<SeedOf> seeds;
    std::vector<std::pair<uint32_t, uint32_t>> humans; // (step, mask)
    std::vector<InputAt> inputs, before;
    std::vector<InputAt> held; // as the race started; step: 0 a CPU holder's input, 1 the one before
    std::vector<std::pair<uint32_t, uint64_t>> second; // (step, state)
    std::vector<FlagAt> fars, coins; // (not "far": windows.h defines it)
    std::vector<std::pair<uint32_t, uint32_t>> hashes; // (step, the hash's low 16 bits)
    uint32_t endStep = 0;                              // 0: never let go

    bool SameRace(const Parsed& o) const {
        return race.steps == o.race.steps && race.soloTesting == o.race.soloTesting && race.soloPlayer == o.race.soloPlayer &&
               race.scenario == o.race.scenario && seeds == o.seeds && humans == o.humans && inputs == o.inputs && before == o.before && held == o.held &&
               second == o.second && fars == o.fars && coins == o.coins && hashes == o.hashes && endStep == o.endStep;
    }
};

// Reading: past the end, or once something was wrong, everything reads 0 and Ok() is false.
class Reader {
public:
    Reader(const uint8_t* data, size_t size) : at_(data), end_(data + size) {}
    bool Ok() const { return ok_; }
    bool AtEnd() const { return at_ == end_; }
    size_t Left() const { return static_cast<size_t>(end_ - at_); }
    void Fail() { ok_ = false; }
    uint64_t Raw(uint32_t bytes) {
        const uint8_t* const from = Bytes(bytes);
        uint64_t value = 0;
        for (uint32_t b = 0; from != nullptr && b < bytes; ++b) {
            value |= static_cast<uint64_t>(from[b]) << (8 * b);
        }
        return value;
    }
    uint8_t Byte() { return static_cast<uint8_t>(Raw(1)); }
    uint64_t Varint() {
        uint64_t value = 0;
        for (uint32_t shift = 0; shift < 64; shift += 7) {
            const uint64_t b = Raw(1);
            value |= (b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                break;
            }
        }
        return value;
    }
    uint32_t Varint32() { return static_cast<uint32_t>(Varint()); }
    const uint8_t* Bytes(size_t size) {
        if (!ok_ || Left() < size) {
            ok_ = false;
            return nullptr;
        }
        const uint8_t* const from = at_;
        at_ += size;
        return from;
    }

private:
    const uint8_t* at_;
    const uint8_t* end_;
    bool ok_ = true;
};

// The stream's records, as a race. False: it isn't whole.
inline bool ReadStream(const uint8_t* data, uint32_t size, Parsed& out) {
    Reader in(data, size);
    uint32_t step = 0;
    std::array<Input, kRacers> now{};
    while (in.Ok() && !in.AtEnd()) {
        const uint8_t kind = in.Byte();
        if (kind == kStep) {
            step += in.Varint32();
        } else if (kind == kSeed || kind == kSeedWhole) {
            Parsed::SeedOf s{};
            s.caller = static_cast<uint32_t>(in.Raw(4));
            s.ordinal = in.Varint32();
            s.state = in.Raw(kind == kSeed ? 4 : 8);
            s.seed = kind == kSeed ? s.state : in.Raw(8);
            out.seeds.push_back(s);
        } else if (kind == kHumans) {
            out.humans.emplace_back(step, in.Varint32());
        } else if (kind == kInput || kind == kBefore) {
            const uint8_t racer = in.Byte();
            if (racer >= kRacers) {
                return false;
            }
            const uint32_t mask = kind == kInput ? static_cast<uint32_t>(in.Raw(3)) : (1u << kInputBytes) - 1u;
            Input input = now[racer];
            for (uint32_t b = 0; b < kInputBytes; ++b) {
                if ((mask >> b & 1u) != 0) {
                    input[b] = in.Byte();
                }
            }
            if (kind == kInput) {
                now[racer] = input;
            }
            (kind == kInput ? out.inputs : out.before).push_back({step, racer, input});
        } else if (kind == kHeld) {
            Parsed::InputAt h{};
            h.racer = in.Byte();
            h.step = in.Byte();
            for (uint8_t& b : h.input) b = in.Byte();
            if (h.racer >= kRacers || h.step > 1) {
                return false;
            }
            out.held.push_back(h);
        } else if (kind == kSecond) {
            out.second.emplace_back(step, in.Raw(8));
        } else if (kind == kFar || kind == kCoins) {
            const uint8_t which = in.Byte(), value = in.Byte();
            if (which >= (kind == kFar ? kRacers : kCoinGroups) || value > 1) {
                return false;
            }
            (kind == kFar ? out.fars : out.coins).push_back({step, which, value});
        } else if (kind == kHash) {
            out.hashes.emplace_back(step, static_cast<uint32_t>(in.Raw(2)));
        } else if (kind == kEnd) {
            out.endStep = in.Varint32();
        } else {
            return false;
        }
    }
    return in.Ok();
}

// ---- the columns ----

// An input state has the stick twice, as raw steps (0-14, 7 the middle) and as floats made from them, and the trick button
// twice. What follows from the raw one is taken out (it becomes 0) and put back by the same step again. Where a value
// doesn't follow (another control scheme), the difference stays in and nothing is lost.
inline Input WithoutCopies(Input s) {
    for (uint32_t axis = 0; axis < 2; ++axis) {
        const float value = (static_cast<float>(s[12 + axis]) - 7.0f) / 7.0f;
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (uint32_t b = 0; b < 4; ++b) { // (the game's floats: big-endian)
            s[4 + 4 * axis + b] ^= static_cast<uint8_t>(bits >> (24 - 8 * b));
        }
    }
    s[14] ^= s[15];
    return s;
}

// Which bytes of an input state change together: buttons, raw buttons, stick across, stick up, trick, then what is
// usually 0: the floats, the trick's copy, flags.
struct Field {
    uint8_t from, to;
};
constexpr Field kFields[] = {{0, 2}, {2, 4}, {12, 13}, {13, 14}, {15, 16}, {4, 12}, {14, 15}, {16, 20}};
constexpr uint32_t kFieldCount = sizeof(kFields) / sizeof(kFields[0]);

enum Column : uint32_t {
    kColRace, // steps, solo testing, solo player, end step, and how many of each kind follow
    kColScenario,
    kColSeedCaller,
    kColSeedOrdinal, // off from how many that caller had made
    kColSeed,        // off from the one before (they come from a clock)
    kColHumans,
    kColBefore,
    kColHeld,
    kColSecondStep,
    kColSecond,
    kColFarStep,
    kColFar,
    kColCoinsStep,
    kColCoins,
    kColHashStep,
    kColHash,
    kColChanges, // per racer and field: how many changes
    kColInputStep,                                // one per field, then
    kColInput = kColInputStep + kFieldCount,      // one per byte of the input state
    kColumnCount = kColInput + kInputBytes,
};

class Columns {
public:
    void Byte(uint32_t column, uint8_t value) { of_[column] += static_cast<char>(value); }
    void Raw(uint32_t column, uint64_t value, uint32_t bytes) {
        for (uint32_t b = 0; b < bytes; ++b) {
            Byte(column, static_cast<uint8_t>(value >> (8 * b)));
        }
    }
    void Varint(uint32_t column, uint64_t value) {
        for (; value >= 0x80; value >>= 7) {
            Byte(column, static_cast<uint8_t>((value & 0x7F) | 0x80));
        }
        Byte(column, static_cast<uint8_t>(value));
    }
    // A difference, either way, small numbers small.
    void Off(uint32_t column, uint64_t from, uint64_t to) {
        const uint64_t d = to - from;
        Varint(column, (d >> 63) != 0 ? ~(d << 1) : d << 1);
    }
    // Every column's length, then the columns.
    std::string Whole() {
        std::string body;
        for (const std::string& c : of_) body += c;
        Columns lengths;
        for (const std::string& c : of_) lengths.Varint(0, c.size());
        return lengths.of_[0] + body;
    }

private:
    std::array<std::string, kColumnCount> of_;
};
inline uint64_t UnOff(uint64_t from, uint64_t v) { return from + ((v & 1) != 0 ? ~(v >> 1) : v >> 1); }

inline std::string ToColumns(const Parsed& p) {
    Columns c;
    for (const size_t n : {static_cast<size_t>(p.race.steps), static_cast<size_t>(p.race.soloTesting), static_cast<size_t>(p.race.soloPlayer),
                           static_cast<size_t>(p.endStep), p.race.scenario.size(), p.seeds.size(), p.humans.size(), p.before.size(),
                           p.second.size(), p.fars.size(), p.coins.size(), p.hashes.size(), p.held.size()}) {
        c.Varint(kColRace, n);
    }
    for (const uint8_t b : p.race.scenario) c.Byte(kColScenario, b);
    std::map<uint32_t, uint32_t> made;
    uint64_t before = 0;
    for (const Parsed::SeedOf& s : p.seeds) {
        c.Raw(kColSeedCaller, s.caller, 4);
        c.Off(kColSeedOrdinal, made[s.caller]++, s.ordinal);
        c.Off(kColSeed, before, s.state);
        c.Off(kColSeed, s.state, s.seed);
        before = s.state;
    }
    uint32_t last = 0;
    const auto step = [&](uint32_t column, uint32_t at) {
        c.Varint(column, at - last);
        last = at;
    };
    for (const auto& h : p.humans) step(kColHumans, h.first), c.Varint(kColHumans, h.second);
    last = 0;
    for (const Parsed::InputAt& b : p.before) {
        step(kColBefore, b.step), c.Byte(kColBefore, b.racer);
        for (const uint8_t v : WithoutCopies(b.input)) c.Byte(kColBefore, v);
    }
    for (const Parsed::InputAt& h : p.held) {
        c.Byte(kColHeld, static_cast<uint8_t>(h.racer * 2 + h.step));
        for (const uint8_t v : WithoutCopies(h.input)) c.Byte(kColHeld, v);
    }
    last = 0;
    for (const auto& s : p.second) step(kColSecondStep, s.first), c.Raw(kColSecond, s.second, 8);
    last = 0;
    for (const Parsed::FlagAt& f : p.fars) step(kColFarStep, f.step), c.Byte(kColFar, static_cast<uint8_t>(f.which * 2 + f.value));
    last = 0;
    for (const Parsed::FlagAt& f : p.coins) step(kColCoinsStep, f.step), c.Byte(kColCoins, static_cast<uint8_t>(f.which * 2 + f.value));
    last = 0;
    for (const auto& h : p.hashes) step(kColHashStep, h.first), c.Raw(kColHash, h.second, 2);
    for (uint32_t racer = 0; racer < kRacers; ++racer) {
        for (uint32_t f = 0; f < kFieldCount; ++f) {
            Input now = WithoutCopies(Input{});
            uint32_t changes = 0;
            last = 0;
            for (const Parsed::InputAt& i : p.inputs) {
                if (i.racer != racer) {
                    continue;
                }
                const Input to = WithoutCopies(i.input);
                if (std::equal(to.begin() + kFields[f].from, to.begin() + kFields[f].to, now.begin() + kFields[f].from)) {
                    continue;
                }
                now = to;
                ++changes;
                step(kColInputStep + f, i.step);
                for (uint32_t b = kFields[f].from; b < kFields[f].to; ++b) c.Byte(kColInput + b, to[b]);
            }
            c.Varint(kColChanges, changes);
        }
    }
    return c.Whole();
}

inline bool FromColumns(const uint8_t* data, size_t size, Parsed& out) {
    Reader whole(data, size);
    std::array<size_t, kColumnCount> lengths{};
    for (size_t& length : lengths) length = static_cast<size_t>(whole.Varint());
    std::vector<Reader> c;
    for (const size_t length : lengths) {
        const uint8_t* const from = whole.Bytes(length);
        c.emplace_back(from != nullptr ? from : data, from != nullptr ? length : 0);
    }
    if (!whole.Ok() || !whole.AtEnd()) {
        return false;
    }
    Reader& race = c[kColRace];
    out.race.steps = race.Varint32();
    out.race.soloTesting = static_cast<uint8_t>(race.Varint());
    out.race.soloPlayer = static_cast<uint8_t>(race.Varint());
    out.endStep = race.Varint32();
    std::array<size_t, 9> counts{};
    for (size_t& n : counts) {
        n = static_cast<size_t>(race.Varint());
        if (n > size) { // (each takes a byte at least)
            return false;
        }
    }
    const uint8_t* const scenario = c[kColScenario].Bytes(counts[0]);
    if (scenario == nullptr) {
        return false;
    }
    out.race.scenario.assign(scenario, scenario + counts[0]);
    std::map<uint32_t, uint32_t> made;
    uint64_t before = 0;
    for (size_t i = 0; i < counts[1]; ++i) {
        Parsed::SeedOf s{};
        s.caller = static_cast<uint32_t>(c[kColSeedCaller].Raw(4));
        s.ordinal = static_cast<uint32_t>(UnOff(made[s.caller]++, c[kColSeedOrdinal].Varint()));
        s.state = UnOff(before, c[kColSeed].Varint());
        s.seed = UnOff(s.state, c[kColSeed].Varint());
        before = s.state;
        out.seeds.push_back(s);
    }
    uint32_t last = 0;
    const auto step = [&](uint32_t column) { return last += c[column].Varint32(); };
    for (size_t i = 0; i < counts[2]; ++i) {
        const uint32_t at = step(kColHumans);
        out.humans.emplace_back(at, c[kColHumans].Varint32());
    }
    last = 0;
    for (size_t i = 0; i < counts[3]; ++i) {
        Parsed::InputAt b{};
        b.step = step(kColBefore);
        b.racer = c[kColBefore].Byte();
        for (uint8_t& v : b.input) v = c[kColBefore].Byte();
        b.input = WithoutCopies(b.input);
        if (b.racer >= kRacers) {
            return false;
        }
        out.before.push_back(b);
    }
    for (size_t i = 0; i < counts[8]; ++i) {
        Parsed::InputAt h{};
        const uint8_t which = c[kColHeld].Byte();
        h.racer = which / 2, h.step = which % 2;
        for (uint8_t& v : h.input) v = c[kColHeld].Byte();
        h.input = WithoutCopies(h.input);
        if (h.racer >= kRacers) {
            return false;
        }
        out.held.push_back(h);
    }
    last = 0;
    for (size_t i = 0; i < counts[4]; ++i) {
        const uint32_t at = step(kColSecondStep);
        out.second.emplace_back(at, c[kColSecond].Raw(8));
    }
    const auto flags = [&](size_t count, uint32_t steps, uint32_t values, uint32_t limit, std::vector<Parsed::FlagAt>& to) {
        last = 0;
        for (size_t i = 0; i < count; ++i) {
            const uint32_t at = step(steps);
            const uint8_t v = c[values].Byte();
            if (v / 2u >= limit) {
                return false;
            }
            to.push_back({at, static_cast<uint8_t>(v / 2), static_cast<uint8_t>(v % 2)});
        }
        return true;
    };
    if (!flags(counts[5], kColFarStep, kColFar, kRacers, out.fars) || !flags(counts[6], kColCoinsStep, kColCoins, kCoinGroups, out.coins)) {
        return false;
    }
    last = 0;
    for (size_t i = 0; i < counts[7]; ++i) {
        const uint32_t at = step(kColHashStep);
        out.hashes.emplace_back(at, static_cast<uint32_t>(c[kColHash].Raw(2)));
    }
    // Back in order: by step, then by racer; at each, the fields that changed.
    struct Change {
        uint64_t when; // step, racer
        uint8_t field;
        std::array<uint8_t, 8> bytes;
    };
    std::vector<Change> changes;
    for (uint32_t racer = 0; racer < kRacers; ++racer) {
        for (uint32_t f = 0; f < kFieldCount; ++f) {
            const size_t count = static_cast<size_t>(c[kColChanges].Varint());
            last = 0;
            for (size_t i = 0; i < count && c[kColInputStep + f].Ok(); ++i) {
                Change change{static_cast<uint64_t>(step(kColInputStep + f)) << 8 | racer, static_cast<uint8_t>(f), {}};
                for (uint32_t b = kFields[f].from; b < kFields[f].to; ++b) change.bytes[b - kFields[f].from] = c[kColInput + b].Byte();
                changes.push_back(change);
            }
        }
    }
    for (const Reader& r : c) {
        if (!r.Ok() || !r.AtEnd()) {
            return false;
        }
    }
    std::stable_sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) { return a.when < b.when; });
    std::array<Input, kRacers> now;
    now.fill(WithoutCopies(Input{}));
    for (size_t i = 0; i < changes.size(); ++i) {
        const uint8_t racer = static_cast<uint8_t>(changes[i].when & 0xFF);
        const Field& f = kFields[changes[i].field];
        std::copy_n(changes[i].bytes.begin(), f.to - f.from, now[racer].begin() + f.from);
        if (i + 1 == changes.size() || changes[i + 1].when != changes[i].when) {
            out.inputs.push_back({static_cast<uint32_t>(changes[i].when >> 8), racer, WithoutCopies(now[racer])});
        }
    }
    return true;
}

// ---- the file ----

enum class Packing : uint8_t { None = 0, Zstd = 1 };
// Packs `data`, or unpacks it to `size` bytes; empty: couldn't. (race_recorder.cpp gives zstd's; this header links nothing.)
using PackFunction = std::string (*)(const std::string& data);
using UnpackFunction = std::string (*)(const uint8_t* data, size_t packed, size_t size);

constexpr size_t kKeepOffset = sizeof(kMagic);     // u8: the keep mark, for setting it in place
constexpr size_t kHeaderOffset = kKeepOffset + 1;  // u32 length, then the JSON
constexpr uint32_t kMaxUnpacked = 64u << 20;       // (a damaged size mustn't ask for all the memory)

inline void Append(std::string& out, uint64_t value, uint32_t bytes) {
    for (uint32_t b = 0; b < bytes; ++b) {
        out += static_cast<char>(value >> (8 * b) & 0xFF);
    }
}
inline uint32_t Checksum(const std::string& data) {
    return Fnv(kFnvStart, reinterpret_cast<const uint8_t*>(data.data()), data.size());
}

inline std::string Build(const std::string& header, const Parsed& race, PackFunction pack) {
    const std::string whole = ToColumns(race);
    std::string packed = pack != nullptr ? pack(whole) : std::string();
    const bool smaller = !packed.empty() && packed.size() < whole.size();
    std::string out(kMagic, sizeof(kMagic));
    Append(out, race.keep ? 1 : 0, 1);
    Append(out, header.size(), 4);
    out += header;
    Append(out, static_cast<uint8_t>(smaller ? Packing::Zstd : Packing::None), 1);
    Append(out, whole.size(), 4);
    Append(out, smaller ? packed.size() : whole.size(), 4);
    Append(out, Checksum(whole), 4);
    out += smaller ? packed : whole;
    return out;
}

// Only the keep mark and the JSON header, from a file's first bytes. False: not a race file, or `file` ends too early.
inline bool ReadHeader(const std::string& file, Parsed& out) {
    if (file.size() < kHeaderOffset || std::memcmp(file.data(), kMagic, sizeof(kMagic)) != 0) {
        return false;
    }
    Reader in(reinterpret_cast<const uint8_t*>(file.data()) + kKeepOffset, file.size() - kKeepOffset);
    out.keep = in.Byte() != 0;
    const uint32_t size = static_cast<uint32_t>(in.Raw(4));
    const uint8_t* const text = in.Bytes(size);
    if (text == nullptr) {
        return false;
    }
    out.header.assign(reinterpret_cast<const char*>(text), size);
    return true;
}

// Empty when the file is whole; otherwise what is wrong with it.
inline std::string Parse(const std::string& file, Parsed& out, UnpackFunction unpack) {
    out = Parsed{};
    if (!ReadHeader(file, out)) {
        return "not a race file, or cut off in the header";
    }
    const size_t at = kHeaderOffset + 4 + out.header.size();
    Reader in(reinterpret_cast<const uint8_t*>(file.data()) + at, file.size() - at);
    const uint8_t packing = in.Byte();
    const uint32_t size = static_cast<uint32_t>(in.Raw(4)), packed = static_cast<uint32_t>(in.Raw(4)), sum = static_cast<uint32_t>(in.Raw(4));
    if (!in.Ok() || in.Left() != packed || size > kMaxUnpacked || packing > static_cast<uint8_t>(Packing::Zstd)) {
        return "cut off, or of another kind";
    }
    const uint8_t* const data = in.Bytes(packed);
    std::string whole;
    if (packing == static_cast<uint8_t>(Packing::None)) {
        whole.assign(reinterpret_cast<const char*>(data), packed);
    } else if (unpack != nullptr) {
        whole = unpack(data, packed, size);
    }
    if (whole.size() != size || Checksum(whole) != sum) {
        return "damaged";
    }
    return FromColumns(reinterpret_cast<const uint8_t*>(whole.data()), whole.size(), out) ? std::string() : std::string("damaged inside");
}

} // namespace race_file
