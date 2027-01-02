// Two games playing one race (docs/8-player/130-rollback.md section 8), part of race_determinism.cpp. Off unless
// MKW_ROLLBACK_LINK is set: side=<0|1>,port=<ours>,peer=<theirs>[,own=1][,delay=<steps>][,guess=<steps>][,lag=<ms>]
// (delay=auto: delay and guess by the connection as measured, in the race too, race_link_line.h; later=<step>:<ms>: our messages take
// so long for 15 seconds from that step on; seeds=<hex>:<hex>:<hex>: game 1's first race has these seeds and counter, to run a race again; deep=1: the trace also has what the first 4 cameras see and the statistics; ease=0: no easing of the others' karts; ease=test: they are drawn above the ground)
// [,host=<the other PC's address; none: on this PC; any: this game waits to be called, peer= isn't needed>][,jitter=<ms>][,loss=<percent>][,slow=0][,extra=0][,drag=<ms>][,agree=1][,back=1]
// [,part=<step>][,bend=1][,drop=1][,trace=<file>]. drop: two of this game's people leave before the first race. part: from that step on this game's first race is another one (the test of LinkPart); drag: each of this game's frames takes so long;
// bend: this game's camera angles are off by the last bit, as another processor's could be. agree=1: each game has its own
// players in the menus, and the race begins from what both agreed on (race_link_plan.h).
//
// Both games run the whole race; each drives its own players' racers and sends their inputs (CPUs drive the same in both). An input counts <delay> steps
// after it was pressed, so with a fast enough connection it is there in time. Where it is not, the step runs with a guess
// (that racer goes on holding what it held), at most <guess> steps past what is known; past that the game waits. When the
// true input comes and is another, the race goes back to that step and runs again (race_rollback.part.h).
// Every step whose inputs are all known is settled: both games' checksums of it must be the same, and they tell each other.
// <lag>, <jitter> and <loss> hold back or drop what we send, as a real connection would.
namespace {

// Everything the link says goes to the console log and, with the time, to online-report.txt beside it: the one file to send when an
// online session went wrong. No addresses and no names of people in either.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 1, 2)))
#endif
void LinkSay(const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    RT_LOGF("race-link", "%s", text);
    static std::FILE* const file = [] {
        std::FILE* const f = std::fopen(RuntimeConfigFile::PathToUtf8(RuntimeCrash::RunLogDirectory() / "online-report.txt").c_str(), "wb");
        if (f != nullptr) {
            std::fputs("An online session of WiiCompiled 12-Player, as this PC saw it. Times are this PC's.\n", f);
        }
        return f;
    }();
    static std::string s_last; // (waiting says the same every few seconds: once is enough in the report)
    if (file != nullptr && s_last != text) {
        s_last = text;
        const std::time_t now = std::time(nullptr);
        char at[16] = "";
        if (const std::tm* const local = std::localtime(&now); local != nullptr) std::strftime(at, sizeof(at), "%H:%M:%S ", local);
        std::fputs(at, file);
        std::fputs(text, file);
        std::fflush(file);
    }
}

using RacerInput = std::array<uint8_t, kStateBytes>;
using StepInputs = std::array<RacerInput, mkw::kRacerCount>;

constexpr int kGoneSeconds = 10;      // nothing heard for so long: the other game has gone
constexpr int kGoneStartSeconds = 30; // the same before it is in the race (it loads the course)

// Every few frames, whatever the game does (paused too): this game is there.
struct LinkNote {
    uint32_t magic = 0x4E524B4Du;
    uint32_t session = 0;
    uint32_t leftRace = 0; // the last race it left before the end, from 1; 0 none
    uint32_t doneRace = 0; // the last race it finished, from 1
    uint32_t bye = 0;      // it is being closed
    uint32_t clock = 0;    // when it was sent, by the sender's clock in ms, never 0
    uint32_t number = 0;   // from 1, each the next: which ones got lost
    uint32_t echo = 0, held = 0; // the newest `clock` of the receiver's, and how many ms ago it came: how long the way is
};

// Before a race (agree=1): where this game stands (race_link_meeting.h), with its people and rules.
struct LinkOffer {
    static constexpr uint32_t kMagic = 0x4F524B4Du;
    uint32_t magic = kMagic, size = 0, session = 0;
    RaceLinkWord word;
    uint32_t seed1 = 0, seed2 = 0, count = 0; // game 1's count
    std::array<char, 256> game{};             // GameNameFor()
    uint64_t files = 0;                       // race_link_files.h
    RaceLinkOffer offer;
};
static_assert(sizeof(LinkOffer) <= race_link_line::kMostBytes);

// On the pages both share, and after (race_link_plan.h): the newest counts.
struct LinkTable {
    static constexpr uint32_t kMagic = 0x54524B4Du;
    uint32_t magic = kMagic, session = 0;
    uint32_t race = 0, number = 0;
    RaceLinkVotes votes;
    RaceLinkEnd end;
};
static_assert(sizeof(LinkTable) <= race_link_line::kMostBytes);

// In the menus: where this game's night stands, and a piece of it when it is the one to hand over (race_link_night.h).
struct LinkNight {
    static constexpr uint32_t kMagic = 0x45524B4Du, kPiece = 1000;
    uint32_t magic = kMagic, session = 0;
    race_link_night::Standing standing;
    uint32_t size = 0, from = 0;
    std::array<uint8_t, kPiece> bytes{};
};
static_assert(sizeof(LinkNight) <= race_link_line::kMostBytes);

// Two races that have parted: the checksums of the first step that differs, by part (StateWords: the generator, each racer),
// so both games can say where. Sent a few times.
struct LinkParts {
    static constexpr uint32_t kMagic = 0x50524B4Du;
    uint32_t magic = kMagic, session = 0, race = 0, step = 0;
    std::array<uint32_t, 13> sums{};
    uint32_t coins = 0, stats = 0;
};

struct RaceLink {
    bool on = false;
    uint32_t side = 0, delay = 3, guess = 7, lag = 0, jitter = 0, loss = 0;
    bool slow = true, autoSteps = false;
    uint32_t laterAt = 0, laterLag = 0;    // the test: another lag for a while
    race_link_line::Pace pace;             // delay and guess, with autoSteps
    bool own = false; // each game shows its own players only (EightViewLinkedHalf)
    std::FILE* trace = nullptr;

    // before a race (agree=1)
    uint32_t first = 6, humans = 12; // game 1's players are racers 1 to `first`, game 2's from there to `humans`
    bool agree = false, tooMany = false, refused = false, otherFiles = false, testBack = false, testLeave = false, testDrop = false;
    RaceLinkMeeting meeting;                      // about the race to come
    LinkOffer offer, theirOffer, last;            // ours and theirs for it; our last word about the race before
    bool lastNeeded = false;                      // the other game isn't in that race yet
    uint32_t offerWait = 0, talk = 0;
    RollClock::time_point heardAt{};              // when the other game last said anything
    LinkTable table, theirTable;                  // theirTable.number 0: nothing yet
    race_link_night::Standing ourStanding, theirStanding; // (race_link_night.h)
    bool standingHeard = false;
    std::vector<uint8_t> night, theirNight;       // as bytes; theirs as far as it has come
    std::vector<bool> theirPieces;
    uint32_t theirNightNumber = 0, nightFrom = 0, nightIn = 0;
    // is it there?
    uint32_t session = 0, theirSession = 0, goneSession = 0; // a number per start of the game; the one that said goodbye or was replaced
    uint32_t leftRace = 0, theirLeft = 0;         // LinkNote::leftRace, ours and theirs
    uint32_t noteIn = 0, tableIn = 0;
    race_link_line::Ping ping;
    race_link_line::Lost missing;                 // of their notes
    uint32_t notes = 0;
    bool otherMods = false;                       // (refused: the same build, other mods)
    uint32_t theirClock = 0, lastEcho = 0;
    RollClock::time_point theirClockAt{}, hereAt{}; // (hereAt: when it came, for RaceLinkHereNotice)
    bool gone = false;                            // the game we are (or were) in this race with was closed
    bool absent = false, apart = false;           // in the menus: it has gone; one of us raced alone since
    bool together = false;                        // the race to come or being run is with the other game
    bool alone = false;                           // this race goes on without it
    RollClock::time_point absentAt{}, aloneAt{};
    uint32_t standFrames = 0;                     // frames the race has stood still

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
    float theirAhead = 0;                  // LinkHead::ahead, as last heard
    bool catchUp = true;                   // extra=0: a game that is behind only waits to be waited for
    uint32_t sinceExtra = 0;
    uint32_t drag = 0;                     // the test: a frame of this game takes at least so many ms
    RollClock::time_point lastFrame{};
    race_link_line::Troubles troubles;
    race_link_line::Trouble trouble = race_link_line::Trouble::None;
    RollClock::time_point troubleAt{}, partedAt{};
    uint32_t doneRace = 0, theirDone = 0;  // LinkNote::doneRace, ours and theirs
    // Both see the other late by the same time on the way: half the difference is who is really behind.
    float Behind() const { return (theirAhead - ahead) * 0.5f; }
    std::array<race_recorder::StateWords, 128> words; // what each step's checksum is made of
    std::array<uint32_t, 128> coins{};
    uint32_t partAt = 0;                   // the test: this game's race is made another from here on
    bool bend = false, compared = false;
    LinkParts parts, theirParts;
    uint32_t partsSent = 0;
    uint32_t sinceSlow = 0, desyncs = 0, theirSettled = 0;

    // the line
    struct Held { RollClock::time_point due; std::vector<uint8_t> bytes; };
    std::vector<Held> sending;
    uint32_t random = 0x6D2B79F5u;
    uint32_t sent = 0, lost = 0, got = 0;
    uint64_t sentBytes = 0;

    // counts
    uint32_t extra = 0;                    // steps run on top of a frame's own, to catch up
    uint32_t waits = 0, slowed = 0, backs = 0, guessed = 0, longestWait = 0, waitNow = 0;
    std::array<uint32_t, 33> depth{};
    std::vector<int64_t> wholeUs;
    std::vector<float> jumps, turns;       // LinkJumps
    std::array<race_link_ease::Ease, mkw::kRacerCount> ease{};
    std::array<uint32_t, 3> seeds{};       // seeds=: game 1's first race has these (seed 1, seed 2, counter), to run a race again
    bool deep = false;                     // deep=1: the trace has the cameras, the coin groups and the statistics too
    bool smooth = true, easeTest = false;  // ease=0: karts jump as they are put right; ease=test: they are drawn 150 above the ground
    std::array<uint32_t, 3> seen{};        // jumps of more than 10, 30 and 100 that nothing eased

    bool Of(uint32_t game, uint32_t racer) const { return racer < humans && (racer >= first) == (game == 1); }
    bool Ours(uint32_t racer) const { return Of(side, racer); }
    bool Theirs(uint32_t racer) const { return Of(1 - side, racer); }
};

bool s_linkOpen = false;
RaceLink& Link() {
    static RaceLink& link = *[] {
        auto* l = new RaceLink;
        const char* text = EnvSwitches::Get("MKW_ROLLBACK_LINK");
        if (!RollbackDisc("MKW_ROLLBACK_LINK")) {
            return l;
        }
        const auto number = [text](const char* name, uint32_t otherwise) {
            const char* at = std::strstr(text, name);
            return at == nullptr ? otherwise : static_cast<uint32_t>(std::strtoul(at + std::strlen(name), nullptr, 10));
        };
        l->side = number("side=", 0) & 1u;
        l->autoSteps = std::strstr(text, "delay=auto") != nullptr;
        l->delay = l->autoSteps ? 3u : std::min(number("delay=", 3), 30u);
        l->guess = std::min(number("guess=", 7), 30u);
        l->lag = number("lag=", 0);
        l->smooth = number("ease=", 1) != 0 || std::strstr(text, "ease=test") != nullptr;
        l->deep = number("deep=", 0) != 0;
        l->easeTest = std::strstr(text, "ease=test") != nullptr;
        if (const char* at = std::strstr(text, "seeds="); at != nullptr) {
            char* end = const_cast<char*>(at) + 6;
            for (uint32_t& seed : l->seeds) {
                seed = static_cast<uint32_t>(std::strtoul(end, &end, 16));
                end += *end == ':' ? 1 : 0;
            }
        }
        l->laterAt = number("later=", 0);
        if (const char* at = std::strstr(text, "later="); at != nullptr && (at = std::strchr(at, ':')) != nullptr) {
            l->laterLag = static_cast<uint32_t>(std::strtoul(at + 1, nullptr, 10));
        }
        l->jitter = number("jitter=", 0);
        l->loss = number("loss=", 0);
        l->slow = number("slow=", 1) != 0;
        l->catchUp = number("extra=", 1) != 0;
        l->drag = number("drag=", 0);
        l->own = number("own=", 0) != 0;
        l->agree = number("agree=", 0) != 0;
        l->testBack = number("back=", 0) != 0;
        l->testDrop = number("drop=", 0) != 0;
        l->partAt = number("part=", 0);
        l->bend = number("bend=", 0) != 0;
        l->random ^= l->side * 0x9E3779B9u;
        l->session = std::random_device{}() | 1u;
        if (const char* file = std::strstr(text, "trace="); file != nullptr) { // (the rest of the text)
            l->trace = std::fopen(file + 6, "w");
        }
        std::string host;
        if (const char* at = std::strstr(text, "host="); at != nullptr) {
            host.assign(at + 5, std::strcspn(at + 5, ","));
        }
        l->on = race_link_socket::Open(static_cast<uint16_t>(number("port=", 0)), static_cast<uint16_t>(number("peer=", 0)), host.c_str());
        if (l->on && l->agree) {
            s_linkOpen = true;
            std::atexit(RaceLinkBye); // (a closed window skips these: PrepareForAuroraWindowClose)
        }
        LinkSay("%s (the other game: %s): side %u, %u steps of delay, %u of guessing, our messages take %u+%u ms, %u%% lost%c",
                l->on ? "on" : "CANNOT OPEN THE PORT, or not a home or private network's address", host.empty() ? "on this PC" : host.compare(0, 3, "any") == 0 ? "whoever calls" : "another PC", l->side, l->delay, l->guess, l->lag, l->jitter, l->loss, 10);
        return l;
    }();
    return link;
}

// The message: a head, then our inputs from step `from` on, each as what changed since the step before (the first
// one: since nothing): 3 bytes saying which of the 20 bytes changed, then those.
struct LinkHead {
    uint32_t magic = 0x4C524B4Du;
    uint32_t session = 0;
    uint32_t race = 0, startHash = 0;
    uint32_t step = 0;    // where the sender is
    float ahead = 0;
    uint32_t have = 0;    // how many steps of the receiver's inputs it has
    uint32_t settled = 0; // the newest settled steps' checksums: settled - 8 .. settled - 1
    std::array<uint32_t, 8> hashes{};
    uint32_t from = 0, count = 0;
};
constexpr size_t kMessageRoom = 1200;
static_assert(kMessageRoom <= race_link_line::kMostBytes);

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
        l.sending.push_back({now + std::chrono::milliseconds((l.laterAt != 0 && l.step >= l.laterAt && l.step < l.laterAt + 900 ? l.laterLag : l.lag) + (l.jitter != 0 ? draw() % (l.jitter + 1) : 0)), std::move(out)});
    }
}

void LinkSend(RaceLink& l) {
    LinkHead h;
    h.session = l.session;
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

void LinkForgetNight(RaceLink& l) {
    l.ourStanding = l.theirStanding = {};
    l.standingHeard = false;
    l.night.clear(), l.theirNight.clear(), l.theirPieces.clear();
    l.theirNightNumber = l.nightFrom = 0;
}
void LinkSayNight(RaceLink& l) {
    const auto& theirs = l.theirStanding;
    const bool wanted = l.ourStanding.gate != 0 && l.ourStanding.number != 0 && !l.night.empty() && theirs.gate != 0 && theirs.taken != l.ourStanding.number;
    if (++l.nightIn % (wanted ? 2 : 8) != 0) return;
    LinkNight n;
    n.session = l.session;
    n.standing = l.ourStanding;
    n.standing.plan = l.meeting.Plan();
    if (wanted) { // (round and round, until it says it has all of it)
        n.size = static_cast<uint32_t>(l.night.size());
        n.from = l.nightFrom < n.size ? l.nightFrom : 0;
        l.nightFrom = n.from + LinkNight::kPiece;
        std::copy_n(l.night.begin() + n.from, std::min(LinkNight::kPiece, n.size - n.from), n.bytes.begin());
    }
    std::vector<uint8_t> bytes(sizeof(n));
    std::memcpy(bytes.data(), &n, sizeof(n));
    LinkPost(l, std::move(bytes));
}
void LinkHearNight(RaceLink& l, const LinkNight& n) {
    if (n.standing.plan != l.meeting.Plan()) return; // (about the race before, or this game doesn't know yet which one is next)
    l.theirStanding = n.standing;
    l.standingHeard = true;
    if (n.size == 0 || n.size > 64 * LinkNight::kPiece || n.from >= n.size || n.from % LinkNight::kPiece != 0) return;
    if (l.theirNightNumber != n.standing.number || l.theirNight.size() != n.size) {
        l.theirNightNumber = n.standing.number;
        l.theirNight.assign(n.size, 0);
        l.theirPieces.assign((n.size + LinkNight::kPiece - 1) / LinkNight::kPiece, false);
    }
    std::copy_n(n.bytes.begin(), std::min(LinkNight::kPiece, n.size - n.from), l.theirNight.begin() + n.from);
    l.theirPieces[n.from / LinkNight::kPiece] = true;
}

// Every CPU driver keeps its last input from race to race, and whoever crosses the line drives on with that for one step
// before the CPU gives its own. A game that was closed in between has none, and the race would part there.
void LinkForgetCpuInputs() {
    const mkw::input::Manager input = mkw::input::Manager::Get();
    for (uint32_t racer = 0; racer < mkw::kRacerCount && input.Valid(); ++racer) {
        for (const uint32_t state : {0x28u, 0x40u, 0xDCu, 0x168u}) { // this step's input, the last one's, and where they come from
            const uint32_t at = input.AiHolder(racer) + state;
            for (const uint32_t word : {0x4u, 0x8u, 0xCu, 0x14u}) { // buttons, the stick, and a CPU's own marks
                Memory::Write32(at + word, 0);
            }
            Memory::Write32(at + 0x10, 0x07070000); // (the stick in the middle, as in a recording)
        }
    }
}

// Something from the other game. False: from one that has gone (late on the way).
bool LinkHeard(RaceLink& l, uint32_t session) {
    if (!l.agree) return true;
    if (session == l.goneSession) return false;
    if (session != l.theirSession) { // (the first word, or it was started again)
        if (l.theirSession != 0) {
            l.goneSession = l.theirSession;
            l.gone = true;
        }
        l.theirSession = session;
        l.theirLeft = l.theirDone = 0;
        l.theirTable = {};
        LinkForgetNight(l);
        l.meeting.Forget();
        l.ping.Forget();
        l.missing.Forget();
        l.refused = l.otherFiles = l.otherMods = false; // (it may be another copy now: LinkCompare)
        l.theirClock = l.lastEcho = 0;
        l.hereAt = RollClock::now();
        LinkSay("the other game is here (%08X)%c", session, 10);
    }
    l.heardAt = RollClock::now();
    return true;
}
uint32_t LinkClock() { // ms, never 0
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(RollClock::now().time_since_epoch()).count()) | 1u;
}
// Whether both games could race at all: as soon as each knows its own files, long before anyone is ready.
void LinkCompare(RaceLink& l, const LinkOffer& theirs) {
    if (l.refused || l.offer.game[0] == 0 || theirs.game[0] == 0) {
        return;
    }
    const std::string_view here = l.offer.game.data(), there = theirs.game.data();
    if (here != there) {
        l.refused = true;
        l.otherMods = here.substr(0, here.find(", mods [")) == there.substr(0, there.find(", mods ["));
        LinkSay("NO RACE: the games aren't the same. Here: %s. There: %s%c", l.offer.game.data(), theirs.game.data(), 10);
    } else if (theirs.files != l.offer.files) {
        l.refused = l.otherFiles = true;
        LinkSay("NO RACE: the course files aren't the same (%016llX here, %016llX there)%c", static_cast<unsigned long long>(l.offer.files),
                static_cast<unsigned long long>(theirs.files), 10);
        race_link_files::LogEach();
    }
}
bool LinkSilent(const RaceLink& l, int seconds) { return RollClock::now() - l.heardAt > std::chrono::seconds(seconds); }

void LinkRead(RaceLink& l, const uint8_t* bytes, size_t size) {
    if (LinkNote n; size == sizeof(n) && std::memcmp(bytes, &n.magic, sizeof(n.magic)) == 0) {
        std::memcpy(&n, bytes, sizeof(n));
        if (LinkHeard(l, n.session)) {
            l.theirLeft = std::max(l.theirLeft, n.leftRace);
            l.theirDone = std::max(l.theirDone, n.doneRace);
            l.missing.Add(n.number);
            if (n.clock != 0 && static_cast<int32_t>(n.clock - l.theirClock) > 0) l.theirClock = n.clock, l.theirClockAt = RollClock::now();
            if (n.echo != 0 && n.echo != l.lastEcho) { // (the same one again: it only waited there)
                l.lastEcho = n.echo;
                l.ping.Add(static_cast<float>(static_cast<int32_t>(LinkClock() - n.echo - n.held)));
            }
            if (n.bye != 0) {
                LinkSay("the other game was closed%c", 10);
                l.goneSession = n.session;
                l.gone = true;
            }
        }
        return;
    }
    if (LinkParts p; size == sizeof(p) && std::memcmp(bytes, &p.magic, sizeof(p.magic)) == 0) {
        std::memcpy(&p, bytes, sizeof(p));
        if (LinkHeard(l, p.session) && p.race == l.race) {
            l.theirParts = p;
        }
        return;
    }
    if (size >= 4 && size != sizeof(LinkOffer) && std::memcmp(bytes, &LinkOffer::kMagic, 4) == 0) { // (another build's)
        l.heardAt = RollClock::now();
        if (!std::exchange(l.refused, true)) {
            LinkSay("NO RACE: the other game's messages are another build's%c", 10);
        }
        return;
    }
    if (LinkOffer o; size == sizeof(o) && std::memcmp(bytes, &o.magic, sizeof(o.magic)) == 0) {
        std::memcpy(&o, bytes, sizeof(o));
        if (o.size == sizeof(o) && LinkHeard(l, o.session)) {
            o.game.back() = 0;
            LinkCompare(l, o);
            if (l.meeting.Hear(o.word)) {
                l.theirOffer = o;
                l.theirOffer.game.back() = 0;
            }
        }
        return;
    }
    if (LinkNight n; size == sizeof(n) && std::memcmp(bytes, &n.magic, sizeof(n.magic)) == 0) {
        std::memcpy(&n, bytes, sizeof(n));
        if (LinkHeard(l, n.session)) LinkHearNight(l, n);
        return;
    }
    if (LinkTable t; size == sizeof(t) && std::memcmp(bytes, &t.magic, sizeof(t.magic)) == 0) {
        std::memcpy(&t, bytes, sizeof(t));
        if (LinkHeard(l, t.session) && t.number > l.theirTable.number) {
            l.theirTable = t;
        }
        return;
    }
    LinkHead h;
    if (size < sizeof(h)) {
        return;
    }
    std::memcpy(&h, bytes, sizeof(h));
    if (h.magic != LinkHead{}.magic || !LinkHeard(l, h.session) || h.race != l.race || l.lastStage <= 0) { // (not in our race yet: it is sent again)
        return;
    }
    ++l.got;
    if (!l.met) {
        l.met = true;
        l.lastNeeded = false; // they are in the race: they had it
        LinkSay("race %u: the other game is here; the start is %s (%08X, %08X)%c", l.race,
                h.startHash == l.startHash ? "the same" : "DIFFERENT", l.startHash, h.startHash, 10);
    }
    l.theyHave = std::max(l.theyHave, std::min(h.have, l.ours));
    if (std::isfinite(h.ahead) && h.step <= l.step + 1000 && l.step <= h.step + 1000) {
        l.theirAhead = h.ahead;
        l.ahead += (static_cast<float>(static_cast<int32_t>(l.step - h.step)) - l.ahead) * 0.1f;
        l.sinceSlow += 1;
        if (l.slow && l.sinceSlow > 30 && race_link_line::HoldsBack(l.Behind(), l.catchUp)) {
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
            if (!l.Theirs(i)) {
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
                if (l.Theirs(i)) {
                    l.inputs[s][i] = last[i];
                }
            }
            ++l.theirs;
        }
    }
}

void LinkFlush(RaceLink& l) {
    const auto now = RollClock::now();
    for (auto it = l.sending.begin(); it != l.sending.end();) {
        if (it->due <= now) {
            race_link_socket::Send(it->bytes.data(), it->bytes.size());
            it = l.sending.erase(it);
        } else {
            ++it;
        }
    }
}
void LinkPump(RaceLink& l) {
    LinkFlush(l);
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
    LinkSay("step %u: %u settled; %u steps guessed, %u times back (steps back:%s); waited %u frames (longest %u), %u to let the other catch up, %u steps extra to catch up; "
            "%u messages of %u bytes, %u lost, %u received; %u DIFFERENT%c",
            l.step, l.settled, l.guessed, l.backs, depths.c_str(), l.waits, l.longestWait, l.slowed, l.extra, l.sent,
            static_cast<uint32_t>(l.sentBytes / std::max(l.sent, 1u)), l.lost, l.got, l.desyncs, 10);
    LogTimes("a whole rollback between the two games", l.wholeUs);
    const auto parts = [](std::vector<float> v) {
        std::sort(v.begin(), v.end());
        const auto at = [&v](float part) { return v.empty() ? 0.0f : v[static_cast<size_t>(static_cast<float>(v.size() - 1) * part)]; };
        char text[96];
        std::snprintf(text, sizeof(text), "%.1f, %.1f at 90%%, %.1f at 99%%, most %.1f", at(0.5f), at(0.9f), at(0.99f), at(1));
        return std::string(text);
    };
    LinkSay("going back moved their karts by (median) %s; turned them by %s degrees (%u times)%c", parts(l.jumps).c_str(), parts(l.turns).c_str(),
            static_cast<uint32_t>(l.jumps.size()), 10);
    LinkSay("jumps left on the screen: %u of more than 10, %u of more than 30, %u of more than 100%c", l.seen[0], l.seen[1], l.seen[2], 10);
}

// The other game has gone in the middle of the race: from this step on it is this game's alone, and the CPU drives the
// others to the end. What was guessed for them stays.
void LinkAlone(RaceLink& l, CpuContext* ctx, const char* why) {
    LinkSay("race %u, step %u: %s; the CPU drives its players from here%c", l.race, l.step, why, 10);
    l.ease = {};
    l.over = l.alone = l.apart = true;
    l.aloneAt = RollClock::now();
    l.leftRace = l.race + 1; // (it may only have been quiet: then it must go on alone too)
    l.lastNeeded = false;
    l.meeting.Forget();
    if (l.tracking) {
        CheckDisposeList("as the other game went");
        LinkReport(l);
        GuestFlat::StopTrackingWrites();
        l.tracking = false;
    }
    if (l.trace != nullptr) {
        std::fprintf(l.trace, "alone %u%c", l.step, 10);
        std::fflush(l.trace);
    }
    uint32_t theirs = 0;
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
        theirs |= l.Theirs(i) ? 1u << i : 0u;
    }
    EightViewCpuTakes(ctx, theirs);
}

size_t TrickByte() { return mkw::input::RaceInputState(0x80000000u).Trick().Address() - mkw::input::RaceInputState(0x80000000u).Data(); }

// Where a racer's kart is, as the game draws it (Kart::Link::GetMtx, USA 0x80589A40: body +8, physics +144, Mtx34 +156).
bool KartPlace(uint32_t racer, std::array<float, 12>& m) {
    const uint32_t link = mkw::KartObjectManager::Get().Valid() ? mkw::KartObjectManager::Get().Kart(racer).Pointers().Address() : 0;
    const uint32_t body = mkw::IsGuestPointer(link) ? Memory::Read32(link + 8) : 0;
    const uint32_t physics = mkw::IsGuestPointer(body) ? Memory::Read32(body + 144) : 0;
    if (!mkw::IsGuestPointer(physics)) return false;
    for (uint32_t i = 0; i < 12; ++i) m[i] = Memory::ReadFloat32(physics + 156 + i * 4);
    return true;
}
using KartPlaces = std::array<std::array<float, 12>, mkw::kRacerCount>;
KartPlaces KartPlacesNow() {
    KartPlaces all{};
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) KartPlace(i, all[i]);
    return all;
}
// How far going back moved each of the other game's karts on the screen, and how far it turned it.
void LinkJumps(RaceLink& l, const KartPlaces& before, const KartPlaces& after) {
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
        if (!l.Theirs(i)) continue;
        const auto &a = before[i], &b = after[i];
        const float moved = std::hypot(a[3] - b[3], a[7] - b[7], a[11] - b[11]);
        float trace = 0;
        for (const size_t k : {0, 1, 2, 4, 5, 6, 8, 9, 10}) trace += a[k] * b[k];
        l.jumps.push_back(moved);
        if (l.smooth) l.ease[i].Correct(a, b);
        const float jump = l.smooth && l.ease[i].On() ? 0.0f : moved;
        l.seen[0] += jump > 10, l.seen[1] += jump > 30, l.seen[2] += jump > 100;
        l.turns.push_back(std::acos(std::clamp((trace - 1) * 0.5f, -1.0f, 1.0f)) * 57.29578f);
    }
}

// Whether the race stands still this frame. Called before every race step.
bool LinkHolds(CpuContext* ctx) {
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
            l.met = l.over = l.alone = l.tracking = false;
            l.step = l.ours = l.theirs = l.theyHave = l.settled = l.theirSettled = 0;
            l.ahead = 0;
            l.ease = {};
            l.theirAhead = 0, l.troubles.Start(), l.trouble = race_link_line::Trouble::None, l.partedAt = {};
            l.desyncs = 0, l.compared = false, l.parts = {}, l.theirParts = {};
            l.inputs.clear(), l.used.clear(), l.hashes.clear(), l.statHashes.clear(), l.theirHashes.clear(), l.stages.clear();
            l.race += l.agree ? 0 : 1; // (else RaceLinkAgree's)
        }
        l.lastStage = stage;
        return false;
    }
    if (l.lastStage <= 0) {
        LinkForgetCpuInputs();
        l.startHash = race_recorder::StateHashNow();
        if (l.autoSteps) { // (each game's own)
            l.pace.Start(l.ping);
            l.delay = l.pace.Now().delay, l.guess = l.pace.Now().guess;
            LinkSay("%.0f ms one way (the slowest %.0f): %u steps of delay, %u of guessing%c", l.ping.OneWay(), l.ping.OneWay(0.95f), l.delay, l.guess, 10);
        }
    }
    l.lastStage = stage;
    if (l.agree && !l.together) { // this game's people on their own
        l.over = true;
        return false;
    }
    if (l.drag != 0 && !l.over) { // (the test: a PC that draws slowly)
        std::this_thread::sleep_until(l.lastFrame + std::chrono::milliseconds(l.drag));
        l.lastFrame = RollClock::now();
    }
    LinkPump(l);
    if (l.agree && !l.over) {
        const char* const why = l.gone ? "the other game was closed" : l.theirLeft == l.race + 1 ? "the other game left the race"
                              : LinkSilent(l, l.met ? kGoneSeconds : kGoneStartSeconds) ? "nothing heard from the other game"
                              // (Steered for another race, their karts would hit walls and never finish. Two seconds: LinkParted first.)
                              : l.desyncs > 120 ? "the two races are no longer the same"
                              : l.theirDone == l.race + 1 && l.waitNow > 120 ? "the other game has finished, and its race was another" : nullptr;
        if (why != nullptr) {
            LinkAlone(l, ctx, why);
        }
    }
    if (l.over) { // the other game may still need our last inputs
        if (!l.alone && l.theyHave < l.ours) {
            LinkSend(l);
        }
        return false;
    }
    if (l.met) {
        if (const auto trouble = l.troubles.Next(race_link_line::LineOf(l.ping, l.missing), l.Behind()); trouble != race_link_line::Trouble::None) {
            l.trouble = trouble, l.troubleAt = RollClock::now();
            LinkSay("step %u: %s%c", l.step, trouble == race_link_line::Trouble::Line ? "the connection is slow" : trouble == race_link_line::Trouble::TheirPc ? "the other PC is running slowly" : "this PC is running slowly", 10);
        }
    }
    StepInputs now{};
    EachHuman([&](uint32_t i, const mkw::input::RaceInputState& s) {
        now[i] = ReadInput(s);
        uint8_t& trick = now[i][s.Trick().Address() - s.Data()]; // one frame only: a wait must not lose it
        trick = trick != 0 ? trick : l.trick[i];
        l.trick[i] = trick;
    });
    if (l.autoSteps && l.met && l.ours != 0) {
        bool same = true;
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            same = same && (!l.Ours(i) || now[i] == l.inputs[l.ours - 1][i]);
        }
        const bool changed = l.pace.Next(l.ping, same);
        l.delay = l.pace.Now().delay, l.guess = l.pace.Now().guess;
        if (changed) {
            LinkSay("step %u: %.0f ms one way (the slowest %.0f): now %u steps of delay, %u of guessing%c", l.step, l.ping.OneWay(), l.ping.OneWay(0.95f), l.delay, l.guess, 10);
        }
    }
    if (l.inputs.size() <= l.step + l.delay) {
        l.inputs.resize(l.step + l.delay + 1);
    }
    // Ours go out before we may have to wait: the other game waits for them too. What is pressed in a wait counts next time.
    if (l.ours <= l.step + l.delay) {
        for (; l.ours <= l.step + l.delay; ++l.ours) { // (the first <delay> steps: what is held at the start)
            for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
                if (l.Ours(i)) {
                    l.inputs[l.ours][i] = now[i];
                    now[i][TrickByte()] = 0; // (once, where the delay has just grown)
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
            LinkSay("step %u: waiting for the other game for %u frames%c", l.step, l.waitNow, 10);
        }
    }
    return true;
}

// What step s runs with, as far as anyone knows now.
StepInputs LinkInputs(const RaceLink& l, uint32_t s) {
    StepInputs in = l.inputs[s];
    if (s >= l.theirs) {
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            if (l.Theirs(i)) {
                in[i] = l.theirs != 0 ? l.inputs[l.theirs - 1][i] : RacerInput{};
                in[i][TrickByte()] = 0;
            }
        }
    }
    return in;
}

// The two races are no longer the same: writes down what this game's last steps were made of ("parted-race<n>-step<n>.txt"
// beside the log; Test-Link -Compare reads both) and tells the other game, so both can say which racers differ first.
void LinkPart(RaceLink& l, uint32_t step) {
    const auto& at = l.words[step % l.words.size()];
    l.parts = {};
    l.parts.session = l.session, l.parts.race = l.race, l.parts.step = step;
    const auto sum = [&at](uint32_t from, uint32_t to) {
        uint32_t s = race_file::kFnvStart;
        for (uint32_t w = from; w < to && w < at.words.size(); ++w) s = (s ^ at.words[w]) * 16777619u;
        return s;
    };
    l.parts.sums[0] = sum(0, at.from[0]);
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) l.parts.sums[i + 1] = sum(at.from[i], at.from[i + 1]);
    l.parts.coins = l.coins[step % l.coins.size()];
    l.parts.stats = l.statHashes[step];
    l.partsSent = 0;
    const std::filesystem::path file =
        RuntimeCrash::RunLogDirectory() / ("parted-race" + std::to_string(l.race) + "-step" + std::to_string(step) + ".txt");
    std::ofstream out(file);
    for (uint32_t s = step - std::min(step, 20u); s < l.hashes.size() && s <= step + 5; ++s) {
        const auto& w = l.words[s % l.words.size()];
        uint32_t racer = 0;
        out << s << " coins " << l.coins[s % l.coins.size()] << " stats " << l.statHashes[s] << '\n' << s << " generator";
        for (uint32_t k = 0; k < w.words.size(); ++k) {
            while (racer < mkw::kRacerCount && w.from[racer] == k) out << '\n' << s << " racer " << ++racer;
            char text[12];
            std::snprintf(text, sizeof(text), " %08X", w.words[k]);
            out << text;
        }
        out << '\n';
    }
    LinkSay("what our race was made of: %s%c", RuntimeConfigFile::PathToUtf8(file.filename()).c_str(), 10);
}
// Once both have said their parts of it. (The games may first notice at different steps: the earlier one counts for both.)
void LinkParted(RaceLink& l) {
    if (l.desyncs == 0) return;
    if (l.partsSent < 120 && ++l.partsSent % 8 == 1) {
        std::vector<uint8_t> bytes(sizeof(l.parts));
        std::memcpy(bytes.data(), &l.parts, sizeof(l.parts));
        LinkPost(l, std::move(bytes));
    }
    if (l.compared || l.theirParts.race != l.race || l.theirParts.magic != LinkParts::kMagic || l.theirParts.session == 0) return;
    if (l.theirParts.step != l.parts.step) {
        if (l.theirParts.step < l.parts.step && l.step < l.theirParts.step + l.words.size()) LinkPart(l, l.theirParts.step);
        return;
    }
    l.compared = true;
    std::string what = l.parts.sums[0] != l.theirParts.sums[0] ? " the random generator," : "";
    for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
        if (l.parts.sums[i + 1] != l.theirParts.sums[i + 1]) what += " racer " + std::to_string(i + 1) + ",";
    }
    if (l.parts.coins != l.theirParts.coins) what += " which coins the screens show,";
    if (l.parts.stats != l.theirParts.stats) what += " the statistics,";
    LinkSay("the races part at step %u by:%s%c", l.parts.step, what.empty() ? " nothing looked at" : what.c_str(), 10);
}

// Which coin groups the first 4 screens show, as the coin manager's update in this step read it (it decides which may move).
uint32_t g_coinsInView = 0;
std::array<uint32_t, race_file::kCoinGroups> g_coinsHidden{}; // the same for each group
std::string g_coinsDeep; // deep=1: the coin manager's own memory, in checksums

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
        std::string deep;
        const uint32_t events = RaceStatsCount();
        if (l.deep && l.trace != nullptr) {
            const uint32_t clips = Memory::Read32(0x809BE738u), frustums = mkw::IsGuestPointer(clips) ? Memory::Read32(clips + 0x1C) : 0;
            for (uint32_t c = 0; c < 4 && mkw::IsGuestPointer(frustums); ++c) { // (96 bytes a screen, the eye first)
                uint32_t h = 2166136261u;
                for (uint32_t w = 0; w < 24; ++w) h = (h ^ Memory::Read32(frustums + c * 96 + w * 4)) * 16777619u;
                char text[96];
                std::snprintf(text, sizeof(text), " cam%u=%08X:%.3f:%.3f:%.3f", c + 1, h, Memory::ReadFloat32(frustums + c * 96), Memory::ReadFloat32(frustums + c * 96 + 4), Memory::ReadFloat32(frustums + c * 96 + 8));
                deep += text;
            }
            g_coinsHidden.fill(0);
            g_coinsDeep.clear();
        }
        RunRollbackStep(s, rerun, step);
        if (l.partAt != 0 && s == l.partAt && l.race == 0) { // (the test)
            if (const uint32_t random = Memory::Read32(raceinfo.Address() + 4); mkw::IsGuestPointer(random)) {
                const mkw::Random r(random);
                r.StateLow().Set(r.StateLow().Get() ^ 1u);
            }
        }
        l.hashes[s] = race_recorder::StateHashNow() * 31u + g_coinsInView;
        race_recorder::StateWordsNow(l.words[s % l.words.size()]);
        l.coins[s % l.coins.size()] = g_coinsInView;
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
            if (l.deep) {
                line += deep + " coins=";
                for (const uint32_t h : g_coinsHidden) line += "0123456789ABCDEF"[(h >> 24 & 1) << 3 | (h >> 16 & 1) << 2 | (h >> 8 & 1) << 1 | (h & 1)];
                line += g_coinsDeep + RaceStatsText(events);
            }
        }
    };
    const uint32_t known = std::min(l.theirs, l.step);
    uint32_t first = l.settled;
    while (first < known && l.used[first] == l.inputs[first]) {
        ++first;
    }
    if (first < known) { // a guess was wrong
        const KartPlaces drawn = KartPlacesNow();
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
        LinkJumps(l, drawn, KartPlacesNow());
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
            LinkSay("DIFFERENT RACES at step %u: %08X here, %08X there%c", s_compared, l.hashes[s_compared], theirs, 10);
            if (l.desyncs == 1) { // (the next meeting makes one night of the two again: LinkNightStep)
                l.apart = true;
                l.partedAt = RollClock::now();
                LinkPart(l, s_compared);
            }
        }
    }
    LinkParted(l);
    if (l.trace != nullptr && l.step % 60 == 0) {
        std::fflush(l.trace);
    }
    if (l.over) {
        l.doneRace = l.race + 1;
        if (l.trace != nullptr) {
            std::fprintf(l.trace, "over %u%c", l.settled, 10);
            std::fflush(l.trace);
        }
        CheckDisposeList("after the race");
        LinkSay("the race is over at step %u%c", l.settled - 1, 10);
        LinkReport(l);
        GuestFlat::StopTrackingWrites();
        l.tracking = false;
        step();
        return;
    }
    const auto forward = [&] {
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
        for (uint32_t i = 0; i < mkw::kRacerCount; ++i) {
            l.ease[i].Fade();
            if (l.easeTest && l.Theirs(i)) l.ease[i].Set({0, 150, 0}, {});
        }
    };
    forward();
    const uint32_t every = l.catchUp && l.met ? race_link_line::ExtraEvery(l.Behind()) : 0;
    if (every != 0 && ++l.sinceExtra >= every && l.step < l.ours && l.step + 1 <= l.theirs + l.guess) {
        l.sinceExtra = 0;
        l.ahead += 1.0f;
        ++l.extra;
        BetweenSteps(ctx, before);
        forward();
    }
    if (l.step % 600 == 0) {
        LinkReport(l);
    }
}

} // namespace
