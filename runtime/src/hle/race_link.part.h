// Two games playing one race (docs/8-player/130-rollback.md section 8), part of race_determinism.cpp. Off unless
// MKW_ROLLBACK_LINK is set: side=<0|1>,port=<ours>,peer=<theirs>[,own=1][,delay=<steps>][,guess=<steps>][,lag=<ms>]
// [,jitter=<ms>][,loss=<percent>][,slow=0][,agree=1][,back=1][,trace=<file>] (both games on this PC). agree=1: each game has its own six
// players in the menus, and the race begins from what both agreed on (race_link_plan.h).
//
// Both games run the whole race; each drives half of the racers and sends their inputs. An input counts <delay> steps
// after it was pressed, so with a fast enough connection it is there in time. Where it is not, the step runs with a guess
// (that racer goes on holding what it held), at most <guess> steps past what is known; past that the game waits. When the
// true input comes and is another, the race goes back to that step and runs again (race_rollback.part.h).
// Every step whose inputs are all known is settled: both games' checksums of it must be the same, and they tell each other.
// <lag>, <jitter> and <loss> hold back or drop what we send, as a real connection would.
namespace {

using RacerInput = std::array<uint8_t, kStateBytes>;
using StepInputs = std::array<RacerInput, mkw::kRacerCount>;

// Before a race (agree=1): where this game stands (race_link_meeting.h), with its people and rules.
struct LinkOffer {
    static constexpr uint32_t kMagic = 0x4F524B4Du;
    uint32_t magic = kMagic, size = 0;
    RaceLinkWord word;
    uint32_t seed1 = 0, seed2 = 0, count = 0; // game 1's count
    std::array<char, 256> game{};             // GameName()
    RaceLinkOffer offer;
};

struct RaceLink {
    bool on = false;
    uint32_t side = 0, delay = 3, guess = 7, lag = 0, jitter = 0, loss = 0;
    bool slow = true;
    bool own = false; // each game shows its own players only (EightViewLinkedHalf)
    std::FILE* trace = nullptr;

    // before a race (agree=1)
    bool agree = false, refused = false, testBack = false;
    RaceLinkMeeting meeting;                      // about the race to come
    LinkOffer offer, theirOffer, last;            // ours and theirs for it; our last word about the race before
    bool lastNeeded = false;                      // the other game isn't in that race yet
    uint32_t offerWait = 0, talk = 0;
    RollClock::time_point heardAt{};              // when the other game last said anything

    // this race
    int32_t lastStage = -1;
    uint32_t race = 0;
    bool met = false, over = false, tracking = false;
    uint32_t startHash = 0;
    uint32_t step = 0;                     // steps run
    uint32_t ours = 0, theirs = 0;         // how many steps' inputs are known, from the first
    uint32_t theyHave = 0;                 // how many of ours the other game says it has
    uint32_t settled = 0;
    std::vector<StepInputs> inputs, used;  // what was pressed, what the step ran with
    std::vector<uint32_t> hashes, statHashes, theirHashes;
    std::vector<uint8_t> stages;
    std::array<std::string, 64> lines;
    std::array<StepSave, 64> saves;
    std::array<PadState, 64> pads;
    RacerInput none{};
    std::array<uint8_t, mkw::kRacerCount> trick{}; // pressed while the game waited
    float ahead = 0;                       // steps we are ahead of the other game, averaged
    bool standing = false;                 // no race step in this frame (LinkHolds)
    bool holdOne = false;                  // stand still for a frame: the other game is behind
    uint32_t sinceSlow = 0, desyncs = 0, theirSettled = 0;

    // the line
    struct Held { RollClock::time_point due; std::vector<uint8_t> bytes; };
    std::vector<Held> sending;
    uint32_t random = 0x6D2B79F5u;
    uint32_t sent = 0, lost = 0, got = 0;
    uint64_t sentBytes = 0;

    // counts
    uint32_t waits = 0, slowed = 0, backs = 0, guessed = 0, longestWait = 0, waitNow = 0;
    std::array<uint32_t, 33> depth{};
    std::vector<int64_t> wholeUs;

    bool Ours(uint32_t racer) const { return (racer >= mkw::kRacerCount / 2) == (side == 1); }
};

RaceLink& Link() {
    static RaceLink& link = *[] {
        auto* l = new RaceLink;
        const char* text = EnvSwitches::Get("MKW_ROLLBACK_LINK");
        if (text == nullptr || text[0] == 0) {
            return l;
        }
        const auto number = [text](const char* name, uint32_t otherwise) {
            const char* at = std::strstr(text, name);
            return at == nullptr ? otherwise : static_cast<uint32_t>(std::strtoul(at + std::strlen(name), nullptr, 10));
        };
        l->side = number("side=", 0) & 1u;
        l->delay = std::min(number("delay=", 3), 30u);
        l->guess = std::min(number("guess=", 7), 30u);
        l->lag = number("lag=", 0);
        l->jitter = number("jitter=", 0);
        l->loss = number("loss=", 0);
        l->slow = number("slow=", 1) != 0;
        l->own = number("own=", 0) != 0;
        l->agree = number("agree=", 0) != 0;
        l->testBack = number("back=", 0) != 0;
        l->random ^= l->side * 0x9E3779B9u;
        if (const char* file = std::strstr(text, "trace="); file != nullptr) { // (the rest of the text)
            l->trace = std::fopen(file + 6, "w");
        }
        l->on = race_link_socket::Open(static_cast<uint16_t>(number("port=", 0)), static_cast<uint16_t>(number("peer=", 0)));
        RT_LOGF("race-link", "%s: side %u, %u steps of delay, %u of guessing, our messages take %u+%u ms, %u%% lost%c",
                l->on ? "on" : "CANNOT OPEN THE PORT", l->side, l->delay, l->guess, l->lag, l->jitter, l->loss, 10);
        return l;
    }();
    return link;
}

// The message: a head, then our inputs from step `from` on, each as what changed since the step before (the first
// one: since nothing): 3 bytes saying which of the 20 bytes changed, then those.
struct LinkHead {
    uint32_t magic = 0x4C524B4Du;
    uint32_t race = 0, startHash = 0;
    uint32_t step = 0;    // where the sender is
    float ahead = 0;
    uint32_t have = 0;    // how many steps of the receiver's inputs it has
    uint32_t settled = 0; // the newest settled steps' checksums: settled - 8 .. settled - 1
    std::array<uint32_t, 8> hashes{};
    uint32_t from = 0, count = 0;
};
constexpr size_t kMessageRoom = 1200;

// Onto the line, late or lost as the switch says.
void LinkPost(RaceLink& l, std::vector<uint8_t> out) {
    const auto now = RollClock::now();
    ++l.sent;
    l.sentBytes += out.size();
    const auto draw = [&l] {
        l.random ^= l.random << 13;
        l.random ^= l.random >> 17;
        l.random ^= l.random << 5;
        return l.random;
    };
    if (draw() % 100 < l.loss) {
        ++l.lost;
    } else {
        l.sending.push_back({now + std::chrono::milliseconds(l.lag + (l.jitter != 0 ? draw() % (l.jitter + 1) : 0)), std::move(out)});
    }
}

void LinkSend(RaceLink& l) {
    LinkHead h;
    h.race = l.race;
    h.startHash = l.startHash;
    h.step = l.step;
    h.ahead = l.ahead;
    h.have = l.theirs;
    h.settled = l.settled;
    for (uint32_t i = 0; i < 8 && i < l.settled; ++i) {
        h.hashes[7 - i] = l.hashes[l.settled - 1 - i];
    }
    h.from = l.theyHave;
    std::vector<uint8_t> out(sizeof(h));
    StepInputs last{};
    for (uint32_t s = h.from; s < l.ours; ++s, ++h.count) {
        std::vector<uint8_t> one;
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            if (!l.Ours(i)) {
                continue;
            }
            uint32_t changed = 0;
            for (uint32_t b = 0; b < kStateBytes; ++b) {
                changed |= (l.inputs[s][i][b] != last[i][b] ? 1u : 0u) << b;
            }
            for (const uint32_t shift : {0u, 8u, 16u}) {
                one.push_back(static_cast<uint8_t>(changed >> shift));
            }
            for (uint32_t b = 0; b < kStateBytes; ++b) {
                if ((changed >> b & 1u) != 0) {
                    one.push_back(l.inputs[s][i][b]);
                }
            }
        }
        if (out.size() + one.size() > kMessageRoom) {
            break; // the rest goes once these have arrived
        }
        out.insert(out.end(), one.begin(), one.end());
        last = l.inputs[s];
    }
    std::memcpy(out.data(), &h, sizeof(h));
    LinkPost(l, std::move(out));
}

void LinkRead(RaceLink& l, const uint8_t* bytes, size_t size) {
    if (LinkOffer o; size == sizeof(o) && std::memcmp(bytes, &o.magic, sizeof(o.magic)) == 0) {
        std::memcpy(&o, bytes, sizeof(o));
        if (o.size == sizeof(o)) {
            l.heardAt = RollClock::now();
            if (l.meeting.Hear(o.word)) {
                l.theirOffer = o;
                l.theirOffer.game.back() = 0;
            }
        }
        return;
    }
    LinkHead h;
    if (size < sizeof(h)) {
        return;
    }
    std::memcpy(&h, bytes, sizeof(h));
    if (h.magic != LinkHead{}.magic || h.race != l.race || l.lastStage <= 0) { // (not in our race yet: it is sent again)
        return;
    }
    ++l.got;
    if (!l.met) {
        l.met = true;
        l.lastNeeded = false; // they are in the race: they had it
        RT_LOGF("race-link", "race %u: the other game is here; the start is %s (%08X, %08X)%c", l.race,
                h.startHash == l.startHash ? "the same" : "DIFFERENT", l.startHash, h.startHash, 10);
    }
    l.theyHave = std::max(l.theyHave, std::min(h.have, l.ours));
    if (std::isfinite(h.ahead) && h.step <= l.step + 1000 && l.step <= h.step + 1000) {
        // Both see the other late by the same time on the way: half the difference is who is really ahead.
        l.ahead += (static_cast<float>(static_cast<int32_t>(l.step - h.step)) - l.ahead) * 0.1f;
        l.sinceSlow += 1;
        if (l.slow && l.sinceSlow > 30 && (l.ahead - h.ahead) * 0.5f > 0.75f) {
            l.sinceSlow = 0;
            l.ahead -= 1.0f;
            ++l.slowed;
            l.holdOne = true;
        }
    }
    if (h.settled <= l.step + 1000) {
        if (l.theirHashes.size() < h.settled) {
            l.theirHashes.resize(h.settled, 0);
        }
        for (uint32_t i = 0; i < 8 && i < h.settled; ++i) {
            l.theirHashes[h.settled - 1 - i] = h.hashes[7 - i];
        }
        l.theirSettled = std::max(l.theirSettled, h.settled);
    }
    if (h.from > l.theirs || h.count > 1000) {
        return; // a hole: an older message is still missing (they are sent again until we have them)
    }
    size_t at = sizeof(h);
    StepInputs last{};
    for (uint32_t s = h.from; s < h.from + h.count; ++s) {
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            if (l.Ours(i)) {
                continue;
            }
            if (at + 3 > size) {
                return;
            }
            const uint32_t changed = bytes[at] | bytes[at + 1] << 8 | bytes[at + 2] << 16;
            at += 3;
            for (uint32_t b = 0; b < kStateBytes; ++b) {
                if ((changed >> b & 1u) != 0) {
                    if (at >= size) {
                        return;
                    }
                    last[i][b] = bytes[at++];
                }
            }
        }
        if (s == l.theirs) {
            if (l.inputs.size() <= s) {
                l.inputs.resize(s + 1);
            }
            for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
                if (!l.Ours(i)) {
                    l.inputs[s][i] = last[i];
                }
            }
            ++l.theirs;
        }
    }
}

void LinkPump(RaceLink& l) {
    const auto now = RollClock::now();
    for (auto it = l.sending.begin(); it != l.sending.end();) {
        if (it->due <= now) {
            race_link_socket::Send(it->bytes.data(), it->bytes.size());
            it = l.sending.erase(it);
        } else {
            ++it;
        }
    }
    std::array<uint8_t, 2048> bytes;
    while (const size_t size = race_link_socket::Receive(bytes.data(), bytes.size())) {
        LinkRead(l, bytes.data(), size);
    }
}

void LinkReport(const RaceLink& l) {
    std::string depths;
    for (size_t d = 1; d < l.depth.size(); ++d) {
        if (l.depth[d] != 0) {
            depths += " " + std::to_string(d) + ":" + std::to_string(l.depth[d]);
        }
    }
    RT_LOGF("race-link", "step %u: %u settled; %u steps guessed, %u times back (steps back:%s); waited %u frames (longest %u), %u to let the other catch up; "
            "%u messages of %u bytes, %u lost, %u received; %u DIFFERENT%c",
            l.step, l.settled, l.guessed, l.backs, depths.c_str(), l.waits, l.longestWait, l.slowed, l.sent,
            static_cast<uint32_t>(l.sentBytes / std::max(l.sent, 1u)), l.lost, l.got, l.desyncs, 10);
    LogTimes("a whole rollback between the two games", l.wholeUs);
}

// Whether the race stands still this frame. Called before every race step.
bool LinkHolds() {
    RaceLink& l = Link();
    if (!l.on) {
        return false;
    }
    // (The cup's ceremony runs as a race too, game mode 11: each game's own. The race before it is still `over`, so LinkStep
    // lets its steps be.)
    if (const mkw::RaceScenario scenario = mkw::Racedata::Get().Race(); scenario.Valid() && scenario.Settings().GameMode().Get() == 11) {
        return false;
    }
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const int32_t stage = raceinfo ? static_cast<int32_t>(raceinfo.RaceStage().Get()) : -1;
    if (stage <= 0) { // the flyover is every game's own
        if (l.lastStage > 0) { // another race
            if (l.tracking) {
                GuestFlat::StopTrackingWrites();
            }
            l.met = l.over = l.tracking = false;
            l.step = l.ours = l.theirs = l.theyHave = l.settled = l.theirSettled = 0;
            l.ahead = 0;
            l.inputs.clear(), l.used.clear(), l.hashes.clear(), l.statHashes.clear(), l.theirHashes.clear(), l.stages.clear();
            ++l.race;
        }
        l.lastStage = stage;
        return false;
    }
    if (l.lastStage <= 0) {
        l.startHash = race_recorder::StateHashNow();
    }
    l.lastStage = stage;
    LinkPump(l);
    if (l.over) { // the other game may still need our last inputs
        if (l.theyHave < l.ours) {
            LinkSend(l);
        }
        return false;
    }
    StepInputs now{};
    EachHuman([&](uint32_t i, const mkw::input::RaceInputState& s) {
        now[i] = ReadInput(s);
        uint8_t& trick = now[i][s.Trick().Address() - s.Data()]; // one frame only: a wait must not lose it
        trick = trick != 0 ? trick : l.trick[i];
        l.trick[i] = trick;
    });
    if (l.inputs.size() <= l.step + l.delay) {
        l.inputs.resize(l.step + l.delay + 1);
    }
    // Ours go out before we may have to wait: the other game waits for them too. What is pressed in a wait counts next time.
    if (l.ours <= l.step + l.delay) {
        for (; l.ours <= l.step + l.delay; ++l.ours) { // (the first <delay> steps: what is held at the start)
            for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
                if (l.Ours(i)) {
                    l.inputs[l.ours][i] = now[i];
                }
            }
        }
        l.trick.fill(0);
    }
    LinkSend(l);
    const bool early = l.step + 1 > l.theirs + l.guess;
    if (l.met && !early && !l.holdOne) {
        l.waitNow = 0;
        return false;
    }
    l.holdOne = false;
    if (l.met) {
        ++l.waits;
        l.longestWait = std::max(l.longestWait, ++l.waitNow);
        if (l.waitNow % 300 == 0) {
            RT_LOGF("race-link", "step %u: waiting for the other game for %u frames%c", l.step, l.waitNow, 10);
        }
    }
    return true;
}

// What step s runs with, as far as anyone knows now.
StepInputs LinkInputs(const RaceLink& l, uint32_t s) {
    StepInputs in = l.inputs[s];
    if (s >= l.theirs) {
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            if (!l.Ours(i)) {
                in[i] = l.theirs != 0 ? l.inputs[l.theirs - 1][i] : RacerInput{};
                in[i][mkw::input::RaceInputState(0x80000000u).Trick().Address() - mkw::input::RaceInputState(0x80000000u).Data()] = 0;
            }
        }
    }
    return in;
}

// Which coin groups the first 4 screens show, as the coin manager's update in this step read it (it decides which may move).
uint32_t g_coinsInView = 0;

template <typename Step>
void LinkStep(CpuContext* ctx, Step&& step) {
    RaceLink& l = Link();
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    if (l.over || !raceinfo || static_cast<int32_t>(raceinfo.RaceStage().Get()) <= 0) {
        step();
        return;
    }
    if (!l.tracking) {
        GuestFlat::TrackWrites(Memory::kMem1CachedBase, Memory::kMem1Size);
        GuestFlat::TrackWrites(Memory::kMem2CachedBase, Memory::kMem2Size);
        l.tracking = true;
        Sounds().on = true; // (CheckMenuMemory asks what stays)
        CheckMenuMemory();
    }
    const CpuContext before = *ctx;
    PadState present;
    present.Take();
    const auto run = [&](uint32_t s, bool rerun) {
        const uint32_t slot = s % 64;
        l.used[s] = LinkInputs(l, s);
        StepInputs& in = l.used[s];
        EachHuman([&](uint32_t i, const mkw::input::RaceInputState& state) {
            WriteInput(state, in[i]);
            const mkw::input::ControllerHolder holder(raceinfo.Player(i).ControllerHolder().Get());
            WriteInput(holder.PreviousInput(), s != 0 ? l.used[s - 1][i] : in[i]);
        });
        *ctx = before;
        g_coinsInView = 0;
        RunRollbackStep(s, rerun, step);
        l.hashes[s] = race_recorder::StateHashNow() * 31u + g_coinsInView;
        l.statHashes[s] = RaceStatsHash();
        l.stages[s] = static_cast<uint8_t>(raceinfo.RaceStage().Get());
        if (l.trace != nullptr) {
            std::string& line = l.lines[slot];
            char text[64];
            std::snprintf(text, sizeof(text), "%u %u %08X %08X", s, static_cast<unsigned>(l.stages[s]), l.hashes[s], l.statHashes[s]);
            line = text;
            for (uint32_t i = 0, racers = RaceRacers(); i < racers; ++i) {
                line += ' ';
                for (const uint8_t b : in[i]) {
                    std::snprintf(text, sizeof(text), "%02X", b);
                    line += text;
                }
                const mkw::item::Player items = mkw::item::Manager::Get().PlayerFor(i);
                std::snprintf(text, sizeof(text), "/%08X/%u/%08X%08X%08X", Memory::Read32(raceinfo.Player(i).Completion().Address()),
                              static_cast<unsigned>(raceinfo.Player(i).Position().Get()), Memory::Read32(items.Address() + 36),
                              Memory::Read32(items.Address() + 40), Memory::Read32(items.Address() + 44));
                line += text;
            }
        }
    };
    const uint32_t known = std::min(l.theirs, l.step);
    uint32_t first = l.settled;
    while (first < known && l.used[first] == l.inputs[first]) {
        ++first;
    }
    if (first < known) { // a guess was wrong
        const auto whole = RollClock::now();
        l.saves[first % 64].PutBack(first);
        for (uint32_t s = first; s < l.step; ++s) {
            if (s != first) {
                l.saves[s % 64].Take();
            }
            l.pads[s % 64].PutBack();
            run(s, true);
            BetweenSteps(ctx, before);
        }
        *ctx = before;
        EndSoundRerun(ctx);
        *ctx = before;
        present.PutBack();
        ++l.backs;
        ++l.depth[std::min<size_t>(l.step - first, l.depth.size() - 1)];
        l.wholeUs.push_back(UsSince(whole));
    }
    for (; l.settled < known; ++l.settled) {
        if (l.trace != nullptr) {
            std::fputs(l.lines[l.settled % 64].c_str(), l.trace);
            std::fputc(10, l.trace);
        }
        if (l.stages[l.settled] == mkw::Raceinfo::kStageFinished) { // for everyone, and nobody can undo it any more
            ++l.settled;
            l.over = true;
            break;
        }
    }
    static uint32_t s_compared = 0;
    s_compared = l.step == 0 ? 0 : s_compared;
    for (; s_compared < std::min(l.settled, l.theirSettled); ++s_compared) {
        const uint32_t theirs = l.theirHashes[s_compared];
        if (theirs != 0 && theirs != l.hashes[s_compared] && ++l.desyncs <= 5) {
            RT_LOGF("race-link", "DIFFERENT RACES at step %u: %08X here, %08X there%c", s_compared, l.hashes[s_compared], theirs, 10);
        }
    }
    if (l.trace != nullptr && l.step % 60 == 0) {
        std::fflush(l.trace);
    }
    if (l.over) {
        if (l.trace != nullptr) {
            std::fprintf(l.trace, "over %u%c", l.settled, 10);
            std::fflush(l.trace);
        }
        CheckDisposeList("after the race");
        RT_LOGF("race-link", "the race is over at step %u%c", l.settled - 1, 10);
        LinkReport(l);
        GuestFlat::StopTrackingWrites();
        l.tracking = false;
        step();
        return;
    }
    const uint32_t at = l.step;
    l.used.resize(at + 1);
    l.hashes.resize(at + 1);
    l.statHashes.resize(at + 1);
    l.stages.resize(at + 1);
    l.saves[at % 64].Take();
    l.pads[at % 64] = present;
    l.guessed += at >= l.theirs ? 1 : 0;
    // The next controller update compares with what was really pressed here (which button is newly down).
    StepInputs pressed{}, previous{};
    const auto previousOf = [&raceinfo](uint32_t i) {
        return mkw::input::ControllerHolder(raceinfo.Player(i).ControllerHolder().Get()).PreviousInput();
    };
    EachHuman([&](uint32_t i, const mkw::input::RaceInputState& state) {
        pressed[i] = ReadInput(state);
        previous[i] = ReadInput(previousOf(i));
    });
    run(at, false);
    EachHuman([&](uint32_t i, const mkw::input::RaceInputState& state) {
        WriteInput(state, pressed[i]);
        WriteInput(previousOf(i), previous[i]);
    });
    ++l.step;
    if (l.step % 600 == 0) {
        LinkReport(l);
    }
}

} // namespace
