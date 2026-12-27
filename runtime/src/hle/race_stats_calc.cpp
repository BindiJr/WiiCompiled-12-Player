// The race stats calculator (race_stats_calc.h).
#include "race_stats_calc.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>

namespace race_stats_calc {
namespace {

constexpr int kPlaceHold = 60; // steps a place must hold to count (race_stats.cpp)
constexpr std::array<const char*, kCauses> kCauseNames{{"green", "red", "banana", "fake", "bomb", "blue", "lightning", "pow",
                                                        "star", "mega", "bullet", "other"}};
constexpr int kSpin = 0; // damage types: a banana spin gives way to a worse hit; the three a kart deals
constexpr int kStarHit = 3, kBulletHit = 6, kMegaHit = 13;

// A field's text in one of our own flat lines, its first place; a string's without the quotes. "" none.
std::string Field(std::string_view line, std::string_view key) {
    const std::string want = "\"" + std::string(key) + "\":";
    size_t at = line.find(want);
    if (at == std::string_view::npos) return {};
    at += want.size();
    std::string out;
    if (at < line.size() && line[at] == '"') {
        for (++at; at < line.size() && line[at] != '"'; ++at) {
            if (line[at] == '\\' && at + 1 < line.size()) ++at;
            out += line[at];
        }
        return out;
    }
    while (at < line.size() && line[at] != ',' && line[at] != '}') out += line[at++];
    return out;
}
int Number(std::string_view line, std::string_view key, int none = 0) {
    const std::string text = Field(line, key);
    int value = none;
    return std::from_chars(text.data(), text.data() + text.size(), value).ec == std::errc() ? value : none;
}
Cause CauseOf(const std::string& item) {
    for (size_t i = 0; i < kCauses; ++i) if (item == kCauseNames[i]) return static_cast<Cause>(i);
    return Cause::Other;
}
Cause ContactOf(int type) {
    return type == kStarHit ? Cause::Star : type == kBulletHit ? Cause::Bullet : type == kMegaHit ? Cause::Mega : Cause::Other;
}
bool KartItem(Cause c) { return c == Cause::Star || c == Cause::Mega || c == Cause::Bullet; }

struct Change { int step, place; };
struct Use { int step, racer; Cause item; };
struct RawPlace { int step, p, n; };

// From step 1 on: the place held from each step.
std::vector<Change> Timeline(const std::vector<RawPlace>& raw, int finishPlace) {
    std::vector<Change> line{{1, raw.empty() ? finishPlace : raw.front().n}};
    for (size_t i = 0; i < raw.size(); ++i) {
        const int now = raw[i].p != raw[i].n ? raw[i].p : i + 1 < raw.size() ? raw[i + 1].n : finishPlace;
        line.push_back({raw[i].step, now});
    }
    return line;
}
int PlaceAt(const std::vector<Change>& line, int step) {
    int place = line.front().place;
    for (const Change& c : line) {
        if (c.step > step) break;
        place = c.place;
    }
    return place;
}

void Places(Racer& r, const std::vector<Change>& line, int raceSteps, int allSteps) {
    const int last = std::min(raceSteps + 1, std::max(allSteps, raceSteps)); // the step they finished in still counts for a held place
    int held = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        const int from = line[i].step, place = line[i].place;
        const int next = i + 1 < line.size() ? line[i + 1].step : last + 1;
        if (place < 1 || place > kPlaces) continue;
        r.stepsIn[static_cast<size_t>(place - 1)] += std::max(0, std::min(next, raceSteps + 1) - from);
        if (std::min(next, last + 1) - from < kPlaceHold || place == held) continue;
        if (held != 0) (place < held ? r.placesGained : r.placesLost) += std::abs(place - held);
        held = place;
        r.bestPlace = r.bestPlace == 0 ? place : std::min(r.bestPlace, place);
        r.worstPlace = std::max(r.worstPlace, place);
    }
}

// Files without "x": who ran into them, and whether the game took the hit.
void Guess(Hit& h, const std::vector<Use>& uses, const Hit* before) {
    if (h.attacker == 0 && ContactOf(h.type) != Cause::Other) {
        int by = 0;
        bool one = true;
        for (const Use& u : uses) {
            if (u.item != ContactOf(h.type) || u.racer == h.victim || u.step > h.step || h.step - u.step > kRules.oldContactSteps) continue;
            if (by != 0 && by != u.racer) one = false;
            by = u.racer;
        }
        if (by != 0 && one) {
            h.attacker = by;
            h.cause = ContactOf(h.type);
            h.guessed = true;
        }
    }
    bool refused = false;
    for (const Use& u : uses) refused |= u.racer == h.victim && u.step <= h.step && h.step - u.step <= kRules.oldStarSteps;
    if (before != nullptr && h.step - before->step < kRules.oldSpinSteps) refused |= before->type != kSpin || h.type == kSpin;
    if (refused) {
        h.landed = false;
        h.guessed = true;
    }
}

int64_t Seconds(const std::string& stamp) { // "2026-12-27_20-15-00", by the civil calendar; -1: not one
    if (stamp.size() < 19) return -1;
    for (size_t i = 0; i < 19; ++i) {
        const bool mark = i == 4 || i == 7 || i == 10 || i == 13 || i == 16;
        if (mark ? stamp[i] != (i == 10 ? '_' : '-') : stamp[i] < '0' || stamp[i] > '9') return -1;
    }
    const auto part = [&](size_t at, size_t n) { int v = 0; std::from_chars(stamp.data() + at, stamp.data() + at + n, v); return v; };
    const int m = part(5, 2), y = part(0, 4) - (m <= 2);
    const int era = y / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + part(8, 2) - 1;
    const int64_t days = static_cast<int64_t>(era) * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return ((days * 24 + part(11, 2)) * 60 + part(14, 2)) * 60 + part(17, 2);
}

} // namespace

const char* CauseName(Cause cause) { return cause < Cause::Count ? kCauseNames[static_cast<size_t>(cause)] : "other"; }

int Pair::Hits() const {
    int n = 0;
    for (const int h : hits) n += h;
    return n;
}
void Pair::Add(const Pair& o) {
    for (size_t i = 0; i < kCauses; ++i) hits[i] += o.hits[i];
    costly += o.costly, placesLost += o.placesLost, revenge += o.revenge, refused += o.refused;
    close += o.close, latePass += o.latePass;
}

const Racer* Race::Find(int racer) const {
    for (const Racer& r : racers) if (r.racer == racer) return &r;
    return nullptr;
}
bool Race::Mates(int a, int b) const {
    const Racer *x = Find(a), *y = Find(b);
    return a != b && x != nullptr && y != nullptr && !x->team.empty() && x->team == y->team;
}

std::optional<Race> Calculate(std::string_view text) {
    Race race;
    bool header = false;
    std::map<int, size_t> at; // racer, index
    std::map<int, std::vector<RawPlace>> places;
    std::map<int, std::vector<int>> falls;
    std::vector<Use> uses; // stars, megas, bullets
    std::vector<bool> exact; // a hit with "x"
    for (size_t start = 0; start < text.size();) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty() || line.front() != '{' || line.back() != '}') continue;
        const std::string kind = Field(line, "k");
        if (kind.empty()) {
            if (Field(line, "type") == "race") {
                header = true;
                race.mode = Field(line, "mode");
                race.course = Field(line, "course");
                race.set = Field(line, "set");
                race.laps = Number(line, "laps");
                race.steps = Number(line, "steps");
                race.suddenDeath = Field(line, "suddenDeath") == "true";
                race.battle = race.mode == "balloon" || race.mode == "coin";
                race.complete = Number(line, "eventsDropped") == 0;
                continue;
            }
            Racer r;
            r.racer = Number(line, "racer");
            if (r.racer < 1 || r.racer > kPlaces || at.count(r.racer) != 0) continue;
            r.player = Number(line, "player");
            r.cpu = Field(line, "cpu") == "true";
            r.guest = Field(line, "guest");
            if (const size_t tag = line.find("\"tag\":{"); tag != std::string_view::npos) {
                r.id = Field(line.substr(tag), "id");
                if (r.id.size() != 16) r.id.clear(); // (null: the ids file couldn't be read)
                r.name = Field(line.substr(tag), "name");
            }
            r.character = Field(line, "character");
            r.vehicle = Field(line, "vehicle");
            r.team = Field(line, "team");
            r.finished = Field(line, "finished") == "true";
            r.estimated = Field(line, "finishEstimated") == "true";
            r.place = Number(line, "place");
            r.points = Number(line, "points");
            r.total = Number(line, "total");
            r.timeMs = Number(line, "timeMs", -1);
            const std::string sec = Field(line, "raceSec");
            r.raceSteps = !sec.empty() ? static_cast<int>(std::lround(std::strtod(sec.c_str(), nullptr) * 60.0)) // (hundredths: exact)
                          : r.timeMs >= 0 ? static_cast<int>(r.timeMs * int64_t{60} / 1000) : race.steps;
            at[r.racer] = race.racers.size();
            race.racers.push_back(std::move(r));
            continue;
        }
        const auto found = at.find(Number(line, "r"));
        if (found == at.end()) continue;
        Racer& r = race.racers[found->second];
        const int step = Number(line, "t"), n = Number(line, "n");
        int other = Number(line, "o");
        if (at.count(other) == 0) other = 0;
        if (kind == "place") {
            places[r.racer].push_back({step, Number(line, "p"), n});
        } else if (kind == "got") {
            ++r.itemsGot;
        } else if (kind == "used") {
            const std::string item = Field(line, "item");
            r.itemsUsed += n;
            r.used[item] += n;
            if (item == "blue") r.blueShellsSent += n;
            if (KartItem(CauseOf(item))) uses.push_back({step, r.racer, CauseOf(item)});
        } else if (kind == "lost") {
            r.itemsLost += n;
        } else if (kind == "fall") {
            ++r.falls;
            falls[r.racer].push_back(step);
        } else if (kind == "mt") {
            ++r.miniTurbos;
        } else if (kind == "trick") {
            ++r.tricks;
        } else if (kind == "wall") {
            ++r.walls;
        } else if (kind == "battle-item" && other != 0) {
            ++r.battleHitsTaken;
            if (other != r.racer) ++race.racers[at[other]].battleHitsDealt;
        } else if (kind == "hit") {
            Hit h;
            h.step = step;
            h.victim = r.racer;
            h.attacker = other;
            h.cause = CauseOf(Field(line, "item"));
            h.type = n;
            ++r.hitsWritten;
            if (other == r.racer) ++r.selfWritten;
            else if (other != 0) ++race.racers[at[other]].dealtWritten;
            const int x = Number(line, "x");
            if ((x & 0x10000) != 0) {
                h.landed = (x >> 8 & 0xFF) != 0;
                const int by = (x & 0xFF) + 1;
                if (at.count(by) != 0) { // a kart ran into them (nobody: 12)
                    h.attacker = by;
                    h.cause = ContactOf(n);
                }
            }
            exact.push_back((x & 0x10000) != 0);
            race.hits.push_back(h);
        }
    }
    if (!header || race.racers.empty()) return std::nullopt;

    std::map<int, std::vector<Change>> lines;
    for (Racer& r : race.racers) {
        lines[r.racer] = Timeline(places[r.racer], r.place);
        Places(r, lines[r.racer], r.raceSteps, race.steps);
    }

    std::map<int, size_t> lastHit; // victim, their last hit that landed
    std::set<std::pair<int, int>> owed; // who, whom they owe one
    for (size_t i = 0; i < race.hits.size(); ++i) {
        Hit& h = race.hits[i];
        const auto before = lastHit.find(h.victim);
        if (!exact[i]) Guess(h, uses, before == lastHit.end() ? nullptr : &race.hits[before->second]);
        h.victimPlace = PlaceAt(lines[h.victim], h.step);
        h.attackerPlace = h.attacker != 0 ? PlaceAt(lines[h.attacker], h.step) : 0;
        if (!h.landed) continue;
        lastHit[h.victim] = i;
        if (h.attacker == 0 || h.Self() || race.Mates(h.attacker, h.victim)) continue;
        h.revenge = owed.erase({h.attacker, h.victim}) != 0;
        owed.insert({h.victim, h.attacker});
    }
    std::map<int, int> nextHit; // victim, step of the next one that landed
    for (size_t i = race.hits.size(); i-- > 0;) {
        Hit& h = race.hits[i];
        Racer& victim = race.racers[at[h.victim]];
        if (!h.landed) {
            ++victim.hitsRefused;
        } else {
            const auto next = nextHit.find(h.victim);
            const int stop = std::min(next == nextHit.end() ? victim.raceSteps + 1 : next->second, victim.raceSteps + 1); // not included
            for (const Change& c : lines[h.victim])
                if (c.step > h.step && c.step <= h.step + kRules.costlySteps && c.step < stop) h.placesLost = std::max(h.placesLost, c.place - h.victimPlace);
            for (const int fall : falls[h.victim]) h.fell |= fall >= h.step && fall <= h.step + kRules.fallSteps && fall < stop;
            nextHit[h.victim] = h.step;
            ++victim.hitsTaken;
            ++victim.hitBy[static_cast<size_t>(h.cause)];
            victim.placesLostToHits += h.placesLost;
        }
        if (h.attacker == 0) continue;
        if (h.Self()) {
            victim.selfHits += h.landed;
            continue;
        }
        Pair& pair = race.pairs[{h.attacker, h.victim}];
        if (!h.landed) {
            ++pair.refused;
            continue;
        }
        Racer& attacker = race.racers[at[h.attacker]];
        ++attacker.hitsDealt;
        attacker.revenges += h.revenge;
        ++pair.hits[static_cast<size_t>(h.cause)];
        pair.costly += h.Costly();
        pair.placesLost += h.placesLost;
        pair.revenge += h.revenge;
    }

    for (const Racer& b : race.racers) { // finished right ahead
        if (race.battle || !b.finished || b.timeMs < 0) continue;
        for (const Racer& a : race.racers) {
            if (!a.finished || a.timeMs < 0 || a.place != b.place - 1 || race.Mates(a.racer, b.racer)) continue;
            const int back = std::max(1, b.raceSteps + 1 - kRules.latePassSteps);
            const bool close = b.timeMs - a.timeMs < kRules.closeMs, late = PlaceAt(lines[a.racer], back) > PlaceAt(lines[b.racer], back);
            if (!close && !late) continue;
            Pair& pair = race.pairs[{a.racer, b.racer}];
            pair.close += close;
            pair.latePass += late;
        }
    }
    return race;
}

double Points(const Race& race, int attacker, int victim) {
    if (attacker == victim || race.Mates(attacker, victim)) return 0.0;
    double points = 0.0;
    if (const auto it = race.pairs.find({attacker, victim}); it != race.pairs.end()) {
        const Pair& p = it->second;
        for (size_t i = 0; i < kCauses; ++i) {
            const Cause c = static_cast<Cause>(i);
            points += p.hits[i] * (c == Cause::Blue ? kRules.bluePoints : c == Cause::Lightning || c == Cause::Pow ? kRules.areaPoints : kRules.hitPoints);
        }
        points += p.costly * kRules.costlyPoints;
        if (p.close + p.latePass > 0) points += kRules.closePoints;
    }
    const Racer* a = race.Find(attacker);
    if (race.suddenDeath && a != nullptr && a->place == 1 && race.Find(victim) != nullptr) points += kRules.suddenDeathPoints;
    return std::min(points, kRules.raceCap);
}

void Rivals::Joins(const std::string& id) { // their first race of the night: what was done to them fades
    players_.insert(id);
    if (!tonight_.insert(id).second) return;
    const double fade = std::pow(0.5, 1.0 / kRules.halfNights);
    for (const std::string& a : players_) {
        const auto row = rows_.find({a, id});
        if (row == rows_.end()) continue;
        row->second.points *= fade;
        row->second.races *= fade;
    }
}

bool Rivals::AddRace(const std::string& stamp, const Race& race) {
    const int64_t when = Seconds(stamp);
    if (when < 0 || when < last_) return false;
    if (last_ >= 0 && when - last_ > int64_t{kRules.nightGapHours} * 3600) {
        Settle();
        tonight_.clear();
    }
    last_ = when;
    for (const Racer& r : race.racers) if (!r.id.empty()) Joins(r.id);
    for (const Racer& a : race.racers) {
        for (const Racer& b : race.racers) {
            if (a.id.empty() || b.id.empty() || a.id == b.id || race.Mates(a.racer, b.racer)) continue;
            Row& row = rows_[{a.id, b.id}];
            const double points = Points(race, a.racer, b.racer);
            row.points += points;
            row.allPoints += points;
            row.races += 1.0;
            ++row.allRaces;
            if (const auto it = race.pairs.find({a.racer, b.racer}); it != race.pairs.end()) row.all.Add(it->second);
        }
    }
    return true;
}
void Rivals::AddCup(const std::string& winner, const std::string& second) {
    const auto row = rows_.find({winner, second});
    if (row == rows_.end()) return; // (never raced each other)
    row->second.points += kRules.cupPoints;
    row->second.allPoints += kRules.cupPoints;
}

void Rivals::Settle() {
    struct Sum { double points = 0.0, races = 0.0; };
    Sum all;
    std::map<std::string, Sum> on, by; // on a victim, by an attacker
    for (const auto& [who, row] : rows_) {
        for (Sum* s : {&all, &on[who.second], &by[who.first]}) s->points += row.points, s->races += row.races;
    }
    std::map<std::pair<std::string, std::string>, Rival> scores; // Personal, of those who qualify
    const double group = all.races > 0.0 ? all.points / all.races : 0.0, extra = kRules.averageRaces;
    for (const auto& [who, row] : rows_) {
        if (tonight_.count(who.first) + tonight_.count(who.second) == 0) continue;
        if (row.allRaces < kRules.minRaces || row.allPoints < kRules.minPoints) continue;
        const double average = on[who.second].points / on[who.second].races;
        if (average <= 0.0) continue;
        const double rate = (row.points + extra * average) / (row.races + extra);
        const double onOthers = (by[who.first].points - row.points + extra * group) / (by[who.first].races - row.races + extra);
        const double personal = rate / average / std::sqrt(onOthers / group);
        if (rate >= average && personal >= kRules.minPersonal) scores[who] = Rival{who.first, personal, row.points / row.races};
    }
    for (const std::string& id : tonight_) {
        std::optional<Rival> worst, best;
        for (const auto& [who, s] : scores) { // (level: the first id, so it doesn't change from look to look)
            if (who.second == id && (!worst || s.personal > worst->personal)) worst = s;
            if (who.first == id && (!best || s.personal > best->personal)) best = Rival{who.second, s.personal, s.rate};
        }
        if (const auto old = nemesis_.find(id); worst && old != nemesis_.end()) {
            const auto still = scores.find({old->second.id, id});
            if (still != scores.end() && worst->personal < still->second.personal * kRules.keepLead) worst = still->second;
        }
        if (worst) nemesis_[id] = *worst;
        else nemesis_.erase(id);
        if (best) victim_[id] = *best;
        else victim_.erase(id);
    }
}
std::optional<Rival> Rivals::NemesisOf(const std::string& id) const {
    const auto it = nemesis_.find(id);
    return it == nemesis_.end() ? std::nullopt : std::optional<Rival>(it->second);
}
std::optional<Rival> Rivals::VictimOf(const std::string& id) const {
    const auto it = victim_.find(id);
    return it == victim_.end() ? std::nullopt : std::optional<Rival>(it->second);
}
bool Rivals::Mutual(const std::string& a, const std::string& b) const {
    const auto x = NemesisOf(a), y = NemesisOf(b);
    return x && y && x->id == b && y->id == a;
}
Pair Rivals::Between(const std::string& attacker, const std::string& victim) const {
    const auto it = rows_.find({attacker, victim});
    return it == rows_.end() ? Pair{} : it->second.all;
}
int Rivals::SharedRaces(const std::string& a, const std::string& b) const {
    const auto it = rows_.find({a, b});
    return it == rows_.end() ? 0 : it->second.allRaces;
}

} // namespace race_stats_calc
