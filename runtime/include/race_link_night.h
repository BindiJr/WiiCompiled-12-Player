// Two linked games whose evenings aren't the same any more (docs/8-player/130-rollback.md section 8): one was closed and started
// again, or one raced on without the other. The one that got further hands the whole night over, and both go on from there: who
// that is, and the night as bytes. The rules alone, no game: tests/cup_score_tests.cpp.
#pragma once

#include "cup_score.h"

#include <cstdint>
#include <limits>
#include <string>
#include <tuple>
#include <type_traits>
#include <vector>

namespace race_link_night {

// Where a game stands while its people wait for the other's.
struct Standing {
    uint32_t plan = 0;   // the race to come (RaceLinkWord)
    uint32_t gate = 0;   // its people are ready
    uint32_t shared = 0; // its night has the other game's people in it
    uint32_t anew = 0;   // since the last race together one of the two raced alone or was started again
    uint32_t won = 0, race = 0; // cups of the night, races of the cup under way
    uint32_t number = 0; // its night as it would hand it over: another number each time that changes, 0 none
    uint32_t taken = 0;  // the other game's night it has taken over, by that one's number
};
enum class Step { kWait, kGoOn, kGive, kTake }; // (kGive: and wait until it has been taken)
// What this game does, `side` 0 or 1. Both games come to the same answer from the same two standings.
constexpr Step Next(const Standing& ours, const Standing& theirs, uint32_t side) {
    if (ours.plan != theirs.plan) return Step::kWait; // (a word about the race before)
    if (ours.anew + theirs.anew == 0 || ours.shared + theirs.shared == 0) return Step::kGoOn; // (the same night, or none yet)
    if (theirs.gate == 0) return Step::kWait;
    if (theirs.number != 0 && ours.taken == theirs.number) return Step::kGoOn;
    if (ours.number != 0 && theirs.taken == ours.number) return Step::kGoOn;
    const auto a = std::tuple(ours.shared, ours.won, ours.race), b = std::tuple(theirs.shared, theirs.won, theirs.race);
    return a > b || (a == b && side == 0) ? Step::kGive : Step::kTake;
}

// Writes values, or reads them back: whatever isn't within its bounds (it came from another PC) makes `ok` false.
class Pack {
public:
    Pack() = default;
    explicit Pack(const std::vector<uint8_t>& bytes) : bytes(bytes), m_reads(true) {}
    std::vector<uint8_t> bytes;
    bool ok = true;
    bool Reads() const { return m_reads; }
    bool Done() const { return ok && m_at == bytes.size(); }

    template <typename T>
    void Num(T& value, int64_t low, int64_t high) {
        if (!m_reads) {
            const auto v = static_cast<int64_t>(value);
            uint64_t u = static_cast<uint64_t>(v) << 1 ^ static_cast<uint64_t>(v >> 63);
            for (; u >= 0x80; u >>= 7) bytes.push_back(static_cast<uint8_t>(u | 0x80));
            bytes.push_back(static_cast<uint8_t>(u));
            return;
        }
        uint64_t u = 0;
        for (uint32_t shift = 0; ok; shift += 7) {
            if (m_at >= bytes.size() || shift > 42) {
                ok = false;
                break;
            }
            const uint8_t b = bytes[m_at++];
            u |= static_cast<uint64_t>(b & 0x7F) << shift;
            if (b < 0x80) break;
        }
        const int64_t v = static_cast<int64_t>(u >> 1) ^ -static_cast<int64_t>(u & 1);
        ok = ok && v >= low && v <= high;
        if (ok) value = static_cast<T>(v);
    }
    void Flag(bool& value) { Num(value, 0, 1); }
    void Id(uint32_t& value) { Num(value, 0, std::numeric_limits<uint32_t>::max()); }
    template <typename T, typename Each>
    void List(std::vector<T>& list, size_t most, Each each) {
        size_t n = list.size();
        Num(n, 0, static_cast<int64_t>(most));
        if (!ok) return;
        if (m_reads) list.assign(n, T{});
        for (size_t i = 0; i < n && ok; ++i) each(list[i]);
    }
    void Text(std::string& text, size_t most) {
        std::vector<uint8_t> letters(text.begin(), text.end());
        List(letters, most, [this](uint8_t& c) { Num(c, 1, 255); });
        if (m_reads) text.assign(letters.begin(), letters.end());
    }

private:
    bool m_reads = false;
    size_t m_at = 0;
};

constexpr int kMost = 1000000;       // (points, coins, VR: far past any night's)
constexpr uint32_t kCharacters = 24; // a CPU's, and the cards without a Mii (menu_front_end.part.h kMiiCard)

} // namespace race_link_night

namespace cup_score {
struct NightFields {
    using Pack = race_link_night::Pack;
    static void OfRow(Pack& p, Row& r) {
        using race_link_night::kMost;
        p.Id(r.id);
        for (int* const v : {&r.points, &r.coins, &r.lastPoints, &r.lastCoins}) p.Num(*v, 0, kMost);
        p.Num(r.place, 0, 12), p.Num(r.team, 0, 1), p.Flag(r.here);
        p.List(r.races, 99, [&p](Past& x) { p.Flag(x.in), p.Num(x.place, 0, 12), p.Num(x.points, 0, kMost), p.Num(x.coins, 0, kMost); });
        p.Num(r.cpu, -1, race_link_night::kCharacters - 1), p.Num(r.vr, -1, kMost), p.Num(r.vrChange, -kMost, kMost), p.Flag(r.vrMoved);
    }
    static void OfCup(Pack& p, Cup& c) {
        using race_link_night::kMost;
        p.Num(c.number, 0, 9999), p.Num(c.length, 1, 99), p.Num(c.race, 0, 99);
        p.Flag(c.teams), p.Flag(c.battle), p.Flag(c.coins);
        p.List(c.rows, 64, [&p](Row& r) { OfRow(p, r); });
        p.List(c.cpus, 12, [&p](Row& r) { OfRow(p, r); });
        p.List(c.courses, 99, [&p](int& x) { p.Num(x, -1, 255); });
        for (auto* const two : {&c.teamPoints, &c.teamCoins, &c.teamLastPoints, &c.teamLastCoins}) {
            for (int& v : *two) p.Num(v, 0, kMost);
        }
        p.Num(c.leadTeam, 0, 1), p.Flag(c.teamsLevel);
        if (!p.Reads()) return;
        p.ok = p.ok && c.race <= c.length && c.courses.size() == static_cast<size_t>(c.race);
        for (const Row& r : c.rows) p.ok = p.ok && r.cpu < 0 && r.races.size() == static_cast<size_t>(c.race);
        for (const Row& r : c.cpus) p.ok = p.ok && r.cpu >= 0 && r.races.size() == static_cast<size_t>(c.race) && r.id >= CpuId(0) && r.id < CpuId(12);
    }
    // (Not its sudden death: linked games have none.)
    static void Of(Pack& p, Night& n) {
        p.Id(n.m_lastId);
        p.List(n.players, 64, [&p](Player& x) {
            p.Id(x.id), p.Text(x.tag, 31), p.Text(x.elsewhere, 31);
            p.Num(x.port, 0, 11), p.Num(x.card, 0, race_link_night::kCharacters - 1);
            p.Num(x.cups, 0, 9999), p.Num(x.points, 0, race_link_night::kMost), p.Flag(x.renamedOver);
        });
        p.List(n.won, 200, [&p](Won& w) {
            p.Num(w.number, 0, 9999), p.Num(w.team, -1, kBothTeams);
            p.List(w.winners, 64, [&p](uint32_t& id) { p.Id(id); });
            p.List(w.finishes, 64, [&p](Finish& f) { p.Id(f.id), p.Num(f.place, 0, 64), p.Num(f.points, 0, race_link_night::kMost); });
        });
        p.Flag(n.over), p.Flag(n.tie);
        OfCup(p, n.cup), OfCup(p, n.m_lastCup);
        if (!p.Reads()) return;
        for (const Player& x : n.players) p.ok = p.ok && x.id != 0 && x.id <= n.m_lastId;
        for (const Cup* const c : {&n.cup, &n.m_lastCup}) {
            for (const Row& r : c->rows) p.ok = p.ok && n.Find(r.id) != nullptr;
        }
    }
};
} // namespace cup_score

namespace race_link_night {
// The same night as the other game tells it: whoever has their name there has it from elsewhere here, and the other way round.
inline void OtherSide(cup_score::Night& night) {
    for (cup_score::Player& p : night.players) {
        std::swap(p.tag, p.elsewhere);
        p.renamedOver = false;
    }
}
} // namespace race_link_night
