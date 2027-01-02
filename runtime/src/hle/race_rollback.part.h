// Rollback probe (docs/8-player/130-rollback.md), part of race_determinism.cpp. Off unless MKW_ROLLBACK_TEST is set.
//
// Online rollback goes back a few steps when a guessed input was wrong and runs them again before the next picture.
// MKW_ROLLBACK_TEST=<steps>[,<every>[,stay]] tries exactly that inside a real race, once every <every> steps (60):
// save, let <steps> steps run as usual, go back, run them with wrong inputs (a wrong guess), go back again, run them with
// the right inputs and no drawing, and compare every byte with what really happened. Then the real memory is put back, or with "stay" the race carries on
// from the rerun. With "fast" it saves and goes back the way a real rollback would, and times that.
uint32_t EightViewFinishedPads(); // eight_view/race_input.part.h
void EightViewSetFinishedPads(uint32_t mask);
uint64_t EightViewDriverRandom();
void EightViewSetDriverRandom(uint64_t state);
void RaceStatsState(std::vector<uint8_t>& bytes, bool load); // race_stats.cpp
uint32_t RaceStatsHash();
uint32_t RaceStatsCount();
std::string RaceStatsText(uint32_t from);
uint32_t MkwScreenShapes(); // dynamic_aspect.cpp
void LayOutMkwScreensAgain();

namespace {

constexpr size_t kRollPage = 4096;

// Race state that our own code keeps outside the game's memory: a rollback has to take it back too.
struct OutsideState {
    uint32_t seedCount = 0; // the next time-seeded generator's seed (MKW_RACE_DETERMINISTIC)
    std::vector<TracedRandom> randoms;
    uint32_t finishedPads = 0; // players 5-12 past the line: the CPU drives them
    uint64_t driverRandom = 0; // the drivers' idle looks
    std::vector<uint8_t> stats, twist; // the race's statistics and the cup twist's coins: an undone hit never happened
    static OutsideState Now() {
        OutsideState o{s_seedCount, TracedRandoms(), EightViewFinishedPads(), EightViewDriverRandom(), {}, {}};
        RaceStatsState(o.stats, false);
        cup_twist::RollbackState(o.twist, false);
        return o;
    }
    void PutBack() const {
        s_seedCount = seedCount;
        TracedRandoms() = randoms;
        EightViewSetFinishedPads(finishedPads);
        EightViewSetDriverRandom(driverRandom);
        std::vector<uint8_t> bytes = stats;
        RaceStatsState(bytes, true);
        bytes = twist;
        cup_twist::RollbackState(bytes, true);
    }
};

// The race's state and what our own code has counted, in 32 bits.
uint32_t WholeHash() { return race_recorder::StateHashNow() * 31u + RaceStatsHash(); }

// What the game runs between two race steps that the next step reads (USA addresses): GameScene::calc's
// CameraLink::UpdateAllCameras, then ClipInfoMgr::Update (ScnMgrRace::CalcSelf, at the start of the next frame): what each
// screen shows, by which Coin Runners decides which coins may move.
void BetweenSteps(CpuContext* ctx, const CpuContext& before) {
    *ctx = before;
    ctx->gpr[12] = ctx->ctr = 0x80596AB8u;
    InvokeIndirectCpu(0x80596AB8u, ctx);
    *ctx = before;
    if (const uint32_t clips = Memory::Read32(0x809BE738u); mkw::IsGuestPointer(clips)) {
        ctx->gpr[3] = clips;
        ctx->gpr[12] = ctx->ctr = 0x80783344u;
        InvokeIndirectCpu(0x80783344u, ctx);
    }
    *ctx = before;
}

// The menus' and the HUD's own memory: everything SectionMgr::LoadSection allocates (the section, its pages, their layouts),
// a stretch of each of the scene's heaps. Their update runs between race steps and no step writes there (section 6), so
// they stay in the present: a page that has added up the results or opened the pause menu doesn't do it again.
std::vector<std::pair<uint32_t, uint32_t>>& MenuMemory() {
    static auto& ranges = *new std::vector<std::pair<uint32_t, uint32_t>>;
    return ranges;
}

// Sorted, and neighbours (a block's head apart at most) made one.
void JoinRanges(std::vector<std::pair<uint32_t, uint32_t>>& ranges, uint32_t gap) {
    std::sort(ranges.begin(), ranges.end());
    std::vector<std::pair<uint32_t, uint32_t>> joined;
    for (const auto& r : ranges) {
        if (!joined.empty() && r.first <= joined.back().second + gap) {
            joined.back().second = std::max(joined.back().second, r.second);
        } else {
            joined.push_back(r);
        }
    }
    ranges = std::move(joined);
}

// What a rollback leaves in the present: OS low memory and the threads, and all of the sound library's memory (section 5).
std::vector<std::pair<uint32_t, uint32_t>> PresentRanges() {
    std::vector<std::pair<uint32_t, uint32_t>> out = ExcludedRanges(1);
    if (!Sounds().on) {
        return out;
    }
    // USA addresses (a probe). The main program's data and the memory the system set aside before the game's heaps: sound,
    // disc, Bluetooth, controllers, graphics. They hold on to each other (the music is read from the disc while it plays),
    // so they stay as one piece; a race step writes only the sound library's part of it.
    out.emplace_back(0x80280000u, 0x80390400u);
    // But for the CPU drivers' controls, which the input manager in there holds: a step writes them, and the CPU drives
    // everyone past the finish (left in the present, a finish guessed and taken back left its "gas on" for the real one).
    constexpr uint32_t kSystem = 0x90000000u, kSystemEnd = 0x90379000u;
    const uint32_t ai = mkw::input::Manager::Get().AiHolder(0), aiEnd = ai + mkw::kRacerCount * mkw::input::Manager::kAiHolderSize;
    if (ai > kSystem && ai < kSystemEnd) { // (it isn't in there every time)
        out.emplace_back(kSystem, ai);
        if (aiEnd < kSystemEnd) {
            out.emplace_back(aiEnd, kSystemEnd);
        }
    } else {
        out.emplace_back(kSystem, kSystemEnd);
    }
    out.insert(out.end(), MenuMemory().begin(), MenuMemory().end());
    const uint32_t archive = music_log::ArchivePlayer();
    if (!mkw::IsGuestPointer(archive)) {
        return out;
    }
    out.emplace_back(archive, archive + 0x250);
    static uint32_t s_for = 0;
    static std::pair<uint32_t, uint32_t> s_heap;
    if (const uint32_t players = Memory::Read32(archive + 52); s_for != players) { // the sound heap: the frame heap the players are in
        s_for = players;
        for (uint32_t h = players & ~3u, left = 0x400000; left != 0; h -= 4, left -= 4) { // MEMHeapHead: +0 "FRMH", +24 its first byte, +28 its end
            if (Memory::Read32(h) == 0x46524D48u && Memory::Read32(h + 24) <= players && Memory::Read32(h + 28) > players) {
                s_heap = {h, Memory::Read32(h + 28)};
                Sounds().heapStart = h;
                Sounds().heapEnd = s_heap.second;
                RT_LOGF("rollback", "sound heap %08X-%08X stays in the present%c", s_heap.first, s_heap.second, 10);
                break;
            }
        }
    }
    if (s_heap.second != 0) {
        out.push_back(s_heap);
    }
    return out;
}

// What the controller update leaves for a step: every player's holder and the controllers behind them. It runs between
// steps, so going back would forget which buttons were held (a held one would look newly pressed). A real rollback runs
// that update again; here each step gets what it had. The CPU drivers' holders are the step's own work: not touched.
struct PadState {
    std::vector<uint8_t> bytes;
    std::vector<std::pair<uint32_t, uint32_t>> parts; // address and size: a player who finishes drops out of the list
    template <typename F>
    static void Each(F&& f) {
        const mkw::input::Manager input = mkw::input::Manager::Get();
        const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
        if (!input || !raceinfo) {
            return;
        }
        constexpr uint32_t kAi = 948, kAiEnd = kAi + mkw::kRacerCount * mkw::input::Manager::kAiHolderSize, kEnd = 0x4158;
        f(input.Address(), kAi);
        f(input.Address() + kAiEnd, kEnd - kAiEnd);
        const uint32_t vtable = mkw::input::ControllerHolder(input.RealHolder(0).Address()).Vtable().Get();
        for (uint32_t i = 0, racers = RaceRacers(); i < racers && raceinfo.Player(i); ++i) {
            const mkw::input::ControllerHolder holder(raceinfo.Player(i).ControllerHolder().Get());
            if (holder && holder.Vtable().Get() == vtable) {
                f(holder.Address(), mkw::input::RealControllerHolder::kSize);
                // Players 5-12's controllers are our own, outside the manager.
                const uint32_t controller = mkw::input::RealControllerHolder(holder.Address()).Controller().Get();
                if (mkw::IsGuestPointer(controller) && (controller < input.Address() || controller >= input.Address() + kEnd)) {
                    f(controller, mkw::input::GcnController::kSize);
                }
            }
        }
    }
    void Take() {
        bytes.clear();
        parts.clear();
        Each([this](uint32_t a, uint32_t n) {
            const uint8_t* m = Memory::GetPointer(a, n);
            bytes.insert(bytes.end(), m, m + n);
            parts.emplace_back(a, n);
        });
    }
    void PutBack() const {
        size_t at = 0;
        for (const auto& [a, n] : parts) {
            std::memcpy(Memory::GetPointer(a, n), bytes.data() + at, n);
            at += n;
        }
    }
};

struct RollbackProbe {
    uint32_t steps = 0; // 0: off
    uint32_t every = 60;
    bool stay = false;
    bool fast = false;
    bool watch = false; // says which menu and HUD memory a step or going back changes (it should be none)
    bool cameras = true; // the cameras are rerun too ("nocam" leaves them out)
    bool late = false; // the wrong guess is really played (drawn, heard, seen by the HUD), and put right <steps> steps later
    bool rightOnly = false; // "same": no wrong guess: the rerun must then need no new sound at all
    bool oldSound = false; // the sounds go back too (what happened before they were handled)
    bool checkSounds = false; // "links": check every sound handle after each part
    std::string audit; // the file to write (nothing goes back then)
    uint32_t raceStep = 0;
    uint32_t at = 0;    // steps run since the save
    bool saved = false;
    std::vector<uint8_t> start1, start2, truth1, truth2;
    OutsideState outside;
    std::vector<uint8_t> known1, known2; // pages any window has changed so far (what a real save would copy)
    std::vector<uint8_t> pool;
    std::vector<PadState> pads; // before each real step
    std::vector<uint32_t> hashes; // after each real step
    uint32_t rounds = 0, same = 0, guessesSeen = 0;
    std::vector<int64_t> stepUs, rerunUs, saveUs, restoreUs;
};

// Its addresses are the USA disc's, so both switches do nothing on another.
bool RollbackDisc(const char* name) {
    const char* text = EnvSwitches::Get(name);
    if (text == nullptr || text[0] == 0) return false;
    if (GuestRegion::Current() == GuestRegion::Id::NtscU) return true;
    RT_LOGF("rollback", "%s needs the USA disc: off%c", name, 10);
    return false;
}

RollbackProbe& Probe() {
    static RollbackProbe& p = *[] {
        auto* x = new RollbackProbe;
        if (RollbackDisc("MKW_ROLLBACK_TEST")) {
            const char* text = EnvSwitches::Get("MKW_ROLLBACK_TEST");
            unsigned steps = 0, every = 60;
            std::sscanf(text, "%u,%u", &steps, &every);
            x->steps = std::min(steps, 60u);
            x->every = std::max(every, x->steps + 1);
            x->stay = std::strstr(text, "stay") != nullptr;
            x->fast = x->steps != 0 && std::strstr(text, "fast") != nullptr;
            x->watch = std::strstr(text, "watch") != nullptr;
            x->cameras = std::strstr(text, "nocam") == nullptr;
            x->late = std::strstr(text, "late") != nullptr;
            x->rightOnly = std::strstr(text, "same") != nullptr;
            x->checkSounds = std::strstr(text, "links") != nullptr;
            x->oldSound = std::strstr(text, "oldsound") != nullptr;
            if (const char* file = std::strstr(text, "audit="); file != nullptr) {
                x->audit = file + 6; // (the rest of the text)
                x->fast = true;
            }
        }
        if (RollbackDisc("MKW_ROLLBACK_LINK")) { // (race_link.part.h)
            x->steps = 1; // the menus' memory is kept track of
            x->fast = true;
        }
        return x;
    }();
    return p;
}

using RollClock = std::chrono::steady_clock;
int64_t UsSince(RollClock::time_point t) {
    return std::chrono::duration_cast<std::chrono::microseconds>(RollClock::now() - t).count();
}

uint32_t ReadBe(const uint8_t* b) {
    return uint32_t{b[0]} << 24 | uint32_t{b[1]} << 16 | uint32_t{b[2]} << 8 | b[3];
}

// Marks the pages that differ and returns how many of them were not known yet.
size_t LearnPages(const std::vector<uint8_t>& before, const uint8_t* now, std::vector<uint8_t>& known) {
    known.resize(before.size() / kRollPage);
    size_t fresh = 0;
    for (size_t p = 0; p < known.size(); ++p) {
        if (!known[p] && std::memcmp(before.data() + p * kRollPage, now + p * kRollPage, kRollPage) != 0) {
            known[p] = 1;
            ++fresh;
        }
    }
    return fresh;
}

// What a save (or a restore) of only the known pages costs.
int64_t TimeKnownCopy(RollbackProbe& p, uint8_t* m1, uint8_t* m2, size_t& pages) {
    pages = 0;
    for (const auto* known : {&p.known1, &p.known2}) {
        pages += static_cast<size_t>(std::count(known->begin(), known->end(), uint8_t{1}));
    }
    p.pool.resize(pages * kRollPage);
    const auto t = RollClock::now();
    size_t slot = 0;
    for (const auto& [known, mem] : {std::pair{&p.known1, m1}, std::pair{&p.known2, m2}}) {
        for (size_t i = 0; i < known->size(); ++i) {
            if ((*known)[i]) {
                std::memcpy(p.pool.data() + slot++ * kRollPage, mem + i * kRollPage, kRollPage);
            }
        }
    }
    return UsSince(t);
}

// Logs where the rerun's memory differs from the real run's, as ranges (gaps under 64 bytes joined).
size_t LogDifferences(const std::vector<uint8_t>& truth, const uint8_t* now, uint32_t base,
                      const std::vector<std::pair<uint32_t, uint32_t>>& excluded, uint32_t round, bool list) {
    size_t words = 0;
    uint32_t from = 0, to = 0;
    size_t inRange = 0;
    int logged = 0;
    const auto flush = [&] {
        if (inRange != 0 && list && from >= 0x80400000u && logged++ < 3000) {
            RT_LOGF("rollback", "round %u differs: 0x%08X-0x%08X, %zu words, first real %08X rerun %08X%c", round, from, to, inRange,
                    ReadBe(truth.data() + (from - base)), ReadBe(now + (from - base)), 10);
        }
        inRange = 0;
    };
    for (size_t page = 0; page < truth.size(); page += kRollPage) {
        if (std::memcmp(truth.data() + page, now + page, kRollPage) == 0) {
            continue;
        }
        for (size_t off = page; off < page + kRollPage; off += 4) {
            if (std::memcmp(truth.data() + off, now + off, 4) == 0) {
                continue;
            }
            const uint32_t a = base + static_cast<uint32_t>(off);
            if (std::any_of(excluded.begin(), excluded.end(), [a](const auto& r) { return a >= r.first && a < r.second; })) {
                continue;
            }
            ++words;
            if (inRange != 0 && a - to > 64) {
                flush();
            }
            if (inRange == 0) {
                from = a;
            }
            ++inRange;
            to = a + 4;
        }
    }
    flush();
    return words;
}

void LogTimes(const char* what, std::vector<int64_t> us) {
    if (us.empty()) {
        return;
    }
    std::sort(us.begin(), us.end());
    RT_LOGF("rollback", "%s: median %lld us, 95%% under %lld, longest %lld (%zu)%c", what, static_cast<long long>(us[us.size() / 2]),
            static_cast<long long>(us[us.size() * 95 / 100]), static_cast<long long>(us.back()), us.size(), 10);
}

template <typename F>
void EachHuman(F&& f) {
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const uint32_t vtable = mkw::input::ControllerHolder(mkw::input::Manager::Get().RealHolder(0).Address()).Vtable().Get();
    for (uint32_t i = 0, racers = RaceRacers(); i < racers && raceinfo.Player(i); ++i) {
        if (const mkw::input::RaceInputState state = HumanInput(raceinfo, i, vtable)) {
            f(i, state);
        }
    }
}

// "fast": the save and restore a real rollback would use. Every step is saved first: the pages the race has written so
// far (GuestFlat::TrackWrites finds them), our own state and the pads.
struct StepSave {
    size_t pages = 0;
    std::vector<uint8_t> data;
    OutsideState outside;
    SoundLinks sounds;
    uint32_t shapes = 0; // MkwScreenShapes() then
    void Take() {
        shapes = MkwScreenShapes();
        const GuestFlat::WrittenPages& w = GuestFlat::TrackedWrites();
        pages = w.pages.size();
        if (data.size() < pages * kRollPage) {
            data.resize((pages + 256) * kRollPage);
        }
        for (size_t i = 0; i < pages; ++i) {
            std::memcpy(data.data() + i * kRollPage, Memory::GetPointer(w.pages[i], kRollPage), kRollPage);
        }
        outside = OutsideState::Now();
        if (Sounds().on) {
            sounds = SoundLinks::Now();
        }
    }
    // Pages first written after this save go back to what they were before that write.
    void PutBack(uint32_t step) const {
        const GuestFlat::WrittenPages& w = GuestFlat::TrackedWrites();
        auto excluded = PresentRanges();
        JoinRanges(excluded, 0);
        for (size_t i = 0; i < w.pages.size(); ++i) {
            const uint8_t* from = i < pages ? data.data() + i * kRollPage : w.before.data() + i * kRollPage;
            const uint32_t a = w.pages[i], b = a + static_cast<uint32_t>(kRollPage);
            uint8_t* to = Memory::GetPointer(a, kRollPage);
            if (std::memcmp(to, from, kRollPage) == 0) {
                continue;
            }
            GxGuestWrite::NotifyWrite(a, kRollPage); // the drawing's caches: this changed
            uint32_t cur = a;
            while (cur < b) {
                // The first range that ends after `cur`: we are in it, or it is the next one.
                const auto r = std::partition_point(excluded.begin(), excluded.end(), [cur](const auto& e) { return e.second <= cur; });
                const bool skip = r != excluded.end() && r->first <= cur;
                const uint32_t stop = r == excluded.end() ? b : std::min(b, skip ? r->second : r->first);
                if (!skip) {
                    std::memcpy(to + (cur - a), from + (cur - a), stop - cur);
                }
                cur = stop;
            }
        }
        outside.PutBack();
        if (Sounds().on) {
            Sounds().present = std::move(excluded);
            sounds.PutBack(step);
        }
        if (shapes != MkwScreenShapes()) { // the window changed its shape since
            LayOutMkwScreensAgain();
            RT_LOGF("rollback", "went back past a change of the window's shape: the screens are laid out again%c", 10);
        }
    }
};

// "audit=<file>": which memory of the game's and of our own program's changes in race steps (1), in the menus' and HUD's
// update (2: the rest of RaceScene::OnCalc) and elsewhere (4: drawing, sound, controllers). Writes <file>: lines
// "<g|h> <kinds, added up> <address> <words>", for the game's memory (g) by address and our program's data section (h) by
// offset from its start; "p <id> <address> 0" lines are the section's pages.
void CheckMenuMemory();
template <typename F> void EachSceneBlock(F&& f);
uint32_t LastTaken();

struct Audit {
    std::string path;
    std::vector<uint32_t> pages;
    std::vector<uint8_t> last;      // the tracked pages at the last look
    std::vector<uint8_t> marks;     // per word of those pages: 1 step, 2 menus and HUD, 4 elsewhere
    uint8_t* own = nullptr;
    size_t ownSize = 0;
    std::vector<uint8_t> ownLast, ownMarks;
    uint32_t looks = 0, over = 0;

    void FindOwn() {
#if defined(_WIN32)
        const auto* base = reinterpret_cast<const uint8_t*>(&__ImageBase);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew);
        const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (std::memcmp(section->Name, ".data", 6) == 0) {
                own = const_cast<uint8_t*>(base) + section->VirtualAddress;
                ownSize = section->Misc.VirtualSize & ~size_t{3};
                RT_LOGF("rollback", "our data section: at +0x%X, %zu bytes%c", static_cast<unsigned>(section->VirtualAddress), ownSize, 10);
            }
        }
#endif
    }
    static void Mark(uint8_t* last, const uint8_t* now, uint8_t* marks, size_t size, uint8_t kind) {
        if (std::memcmp(last, now, size) == 0) {
            return;
        }
        for (size_t w = 0; w < size / 4; ++w) {
            if (std::memcmp(last + w * 4, now + w * 4, 4) != 0) {
                marks[w] |= kind;
            }
        }
        std::memcpy(last, now, size);
    }
    void Look(uint8_t kind) {
        if (own == nullptr) {
            FindOwn();
            ownLast.assign(own, own + ownSize);
            ownMarks.assign(ownSize / 4, 0);
        }
        const GuestFlat::WrittenPages& w = GuestFlat::TrackedWrites();
        for (size_t i = pages.size(); i < w.pages.size(); ++i) { // new since the last look: compare with before the write
            pages.push_back(w.pages[i]);
            last.insert(last.end(), w.before.begin() + static_cast<ptrdiff_t>(i * kRollPage), w.before.begin() + static_cast<ptrdiff_t>((i + 1) * kRollPage));
            marks.resize(marks.size() + kRollPage / 4, 0);
        }
        for (size_t i = 0; i < pages.size(); ++i) {
            Mark(last.data() + i * kRollPage, Memory::GetPointer(pages[i], kRollPage), marks.data() + i * kRollPage / 4, kRollPage, kind);
        }
        for (size_t off = 0; off < ownSize; off += 4096) {
            Mark(ownLast.data() + off, own + off, ownMarks.data() + off / 4, std::min<size_t>(4096, ownSize - off), kind);
        }
        ++looks;
        const mkw::Raceinfo info = mkw::Raceinfo::Get();
        over += info && info.RaceStage().Get() == mkw::Raceinfo::kStageFinished;
        if (looks % 1800 == 0 || over == 180) {
            Write();
        }
    }
    void Write() const {
        std::FILE* f = std::fopen(path.c_str(), "w");
        if (f == nullptr) {
            return;
        }
        const auto runs = [f](char what, uint32_t base, const uint8_t* m, size_t words) {
            for (size_t i = 0; i < words;) {
                const uint8_t kind = m[i];
                const size_t from = i;
                while (i < words && m[i] == kind) ++i;
                if (kind != 0) {
                    std::fprintf(f, "%c %u %08X %zu%c", what, static_cast<unsigned>(kind), base + static_cast<uint32_t>(from * 4), i - from, 10);
                }
            }
        };
        for (size_t i = 0; i < pages.size(); ++i) {
            runs('g', pages[i], marks.data() + i * kRollPage / 4, kRollPage / 4);
        }
        runs('h', 0, ownMarks.data(), ownMarks.size());
        const mkw::SectionMgr menus = mkw::SectionMgr::Get();
        std::fprintf(f, "p 0 %08X 0%cp 0 %08X 0%c", menus.Address(), 10, menus.Section().Address(), 10);
        for (uint32_t id = 0; id < 211; ++id) {
            if (const uint32_t page = menus.Section().Page(id); page != 0) std::fprintf(f, "p %u %08X 0%c", id, page, 10);
        }
        std::fclose(f);
        RT_LOGF("rollback", "audit written%c", 10);
    }
};

// "watch": the menus' and HUD's memory must be the same before and after a step, and before and after going back.
struct MenuWatch {
    std::vector<uint8_t> before;
    uint32_t said = 0;
    template <typename F> static void Each(F&& f) {
        for (const auto& [from, to] : MenuMemory()) {
            f(from, Memory::GetPointer(from, to - from), static_cast<size_t>(to - from));
        }
    }
    void Start() {
        before.clear();
        Each([&](uint32_t, const uint8_t* now, size_t size) { before.insert(before.end(), now, now + size); });
    }
    void Compare(const char* what, uint32_t step) {
        size_t at = 0;
        Each([&](uint32_t from, const uint8_t* now, size_t size) {
            for (size_t w = 0; said < 400 && w + 4 <= size && std::memcmp(before.data() + at, now, size) != 0; w += 4) {
                if (std::memcmp(before.data() + at + w, now + w, 4) != 0) {
                    uint32_t was = 0;
                    std::memcpy(&was, before.data() + at + w, 4);
                    RT_LOGF("rollback", "watch: %s of step %u changed %08X: %08X to %08X%c", what, step, from + static_cast<uint32_t>(w),
                            __builtin_bswap32(was), Memory::Read32(from + static_cast<uint32_t>(w)), 10);
                    ++said;
                }
            }
            at += size;
        });
    }
};

Audit& TheAudit() {
    static Audit& audit = *new Audit;
    return audit;
}

struct FastProbe {
    int32_t lastStage = -1;
    bool over = false; // the race has ended for everyone: no more going back
    std::array<std::array<uint8_t, kStateBytes>, mkw::kRacerCount> held{}; // what each player pressed last, as far as a guess knows
    bool tracking = false;
    uint32_t steps = 0, sinceBack = 0, rounds = 0, same = 0, guessesSeen = 0;
    std::array<StepSave, 64> saves; // by step number
    std::array<PadState, 64> pads;
    std::array<uint32_t, 64> hashes{};
    std::vector<int64_t> saveUs, backUs, wholeUs, startUs;
    std::vector<uint8_t> full1, full2;
    uint32_t checkFrom = 0, endedAt = 0;
};

// One race step that may be undone or is a rerun: `step` runs the game's own, the sounds know which it is.
template <typename Step>
void RunRollbackStep(uint32_t number, bool rerun, Step&& step) {
    const RollbackProbe& p = Probe();
    SoundSide& sound = Sounds();
    sound.step = number;
    sound.rerun = rerun;
    sound.inStep = true;
    if (sound.on) SoundsBeforeStep();
    static MenuWatch& watch = *new MenuWatch;
    if (p.watch) watch.Start();
    const uint32_t taken = LastTaken();
    step();
    if (static uint32_t s_said = 0; taken != LastTaken() && ++s_said <= 10) {
        RT_LOGF("rollback", "A STEP TOOK MEMORY from the scene's heaps (step %u): going back leaks it%c", number, 10);
    }
    if (p.watch) watch.Compare(rerun ? "a rerun" : "the real run", number);
    if (sound.on) SoundsAfterStep();
    sound.inStep = sound.rerun = false;
    if (p.checkSounds) CheckHandles(rerun ? "a rerun" : "the real run");
}

template <typename Step>
void FastRollbackStep(CpuContext* ctx, Step&& step) {
    static FastProbe& f = *new FastProbe;
    const RollbackProbe& p = Probe();
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    const int32_t stage = raceinfo ? static_cast<int32_t>(raceinfo.RaceStage().Get()) : -1;
    if (stage < f.lastStage || stage < 0) { // another race: start over
        if (f.tracking) {
            GuestFlat::StopTrackingWrites();
            f.tracking = false;
        }
        f.steps = f.sinceBack = 0;
        f.over = false;
    }
    f.lastStage = stage;
    // From the countdown on: the flyover's end (a button, or its test switch) comes from outside the race steps, and nobody
    // drives yet. Until every step that could be undone is one after the race's end: the results may be added up now.
    if (!f.over && stage == static_cast<int32_t>(mkw::Raceinfo::kStageFinished) && f.endedAt != 0 && f.steps >= f.endedAt + p.steps) {
        f.over = true;
        RT_LOGF("rollback", "the race is over: no more going back (%u of %u rounds the same)%c", f.same, f.rounds, 10);
        GuestFlat::StopTrackingWrites();
        f.tracking = false;
    }
    if (stage < 0 || ((stage == 0 || f.over) && p.audit.empty())) {
        step();
        return;
    }
    if (stage != static_cast<int32_t>(mkw::Raceinfo::kStageFinished)) {
        f.endedAt = 0;
    } else if (f.endedAt == 0) {
        f.endedAt = f.steps + 1;
    }
    uint8_t* const m1 = Memory::GetPointer(Memory::kMem1CachedBase, Memory::kMem1Size);
    uint8_t* const m2 = Memory::GetPointer(Memory::kMem2CachedBase, Memory::kMem2Size);
    if (!f.tracking) {
        const auto t = RollClock::now();
        GuestFlat::TrackWrites(Memory::kMem1CachedBase, Memory::kMem1Size);
        GuestFlat::TrackWrites(Memory::kMem2CachedBase, Memory::kMem2Size);
        f.tracking = true;
        CheckMenuMemory();
        RT_LOGF("rollback", "write tracking on in %lld us%c", static_cast<long long>(UsSince(t)), 10);
    }
    // Now and then (it costs far more than the rollback): did anything change that the tracking did not see?
    if (f.full1.empty() && f.steps % 300 == 299) {
        f.full1.assign(m1, m1 + Memory::kMem1Size);
        f.full2.assign(m2, m2 + Memory::kMem2Size);
        f.checkFrom = f.steps;
    } else if (!f.full1.empty() && f.steps == f.checkFrom + 60) {
        std::vector<uint8_t> known(1u << 20, 0);
        for (const uint32_t page : GuestFlat::TrackedWrites().pages) {
            known[page >> 12] = 1;
        }
        uint32_t missed = 0;
        for (const auto& [full, now, base] : {std::tuple{&f.full1, m1, Memory::kMem1CachedBase}, std::tuple{&f.full2, m2, Memory::kMem2CachedBase}}) {
            for (size_t off = 0; off < full->size(); off += kRollPage) {
                const uint32_t a = base + static_cast<uint32_t>(off);
                if (known[a >> 12] == 0 && std::memcmp(full->data() + off, now + off, kRollPage) != 0) {
                    GuestFlat::NoteWrite(a);
                    if (++missed <= 40) {
                        RT_LOGF("rollback", "the tracking missed page 0x%08X%c", a, 10);
                    }
                }
            }
        }
        RT_LOGF("rollback", "step %u: %zu pages tracked, %u missed%c", f.steps, GuestFlat::TrackedWrites().pages.size(), missed, 10);
        f.full1 = {};
        f.full2 = {};
    }
    if (!p.audit.empty()) {
        Audit& audit = TheAudit();
        audit.path = p.audit;
        audit.Look(4);
        step();
        audit.Look(1);
        ++f.steps;
        return;
    }
    SoundSide& sound = Sounds();
    sound.on = !p.oldSound;
    sound.say = p.checkSounds;
    const CpuContext before = *ctx;
    const uint32_t at = f.steps % 64;
    if (p.checkSounds) CheckHandles("the time before");
    // No sound may ever be further back than it was.
    static std::map<uint32_t, std::pair<uint32_t, uint32_t>> s_played; // sound -> its start, frames
    EachSound([&](uint32_t s) {
        auto& [serial, frames] = s_played[s];
        const uint32_t now = Memory::Read32(s + 136), id = Memory::Read32(s + 144) ^ (sound.on ? sound.serials[s] << 16 : 0u);
        sound.wentBack += serial == id && now < frames;
        serial = id;
        frames = now;
    });
    auto t = RollClock::now();
    f.saves[at].Take();
    f.pads[at].Take();
    f.saveUs.push_back(UsSince(t));
    const bool guessed = p.late && f.steps >= p.steps && f.sinceBack + p.steps >= p.every;
    std::array<std::array<uint8_t, kStateBytes>, mkw::kRacerCount> pressed{};
    EachHuman([&](uint32_t i, const mkw::input::RaceInputState& s) {
        pressed[i] = ReadInput(s);
        if (guessed) {
            WriteInput(s, f.held[i]);
        } else {
            f.held[i] = pressed[i];
        }
    });
    const auto run = [&](uint32_t number, bool rerun) { RunRollbackStep(number, rerun, step); };
    run(f.steps, false);
    f.hashes[at] = WholeHash();
    if (guessed) { // the next controller update compares with what was really pressed (which button is newly down)
        EachHuman([&](uint32_t i, const mkw::input::RaceInputState& s) { WriteInput(s, pressed[i]); });
    }
    ++f.steps;
    if (++f.sinceBack < p.every || f.steps < p.steps) {
        return;
    }
    f.sinceBack = 0;
    ++f.rounds;
    const CpuContext after = *ctx;
    PadState padsTruth;
    padsTruth.Take();
    const uint32_t first = f.steps - p.steps;
    uint32_t firstWrong = 0;
    for (const bool wrongGuess : {true, false}) {
        if (wrongGuess && (p.rightOnly || p.late)) {
            continue;
        }
        firstWrong = 0;
        const auto whole = RollClock::now();
        f.saves[first % 64].PutBack(first);
        if (p.checkSounds) CheckHandles("going back");
        f.backUs.push_back(UsSince(whole));
        std::array<uint32_t, 64> hashes{};
        for (uint32_t k = 0; k < p.steps; ++k) {
            const uint32_t slot = (first + k) % 64;
            if (k != 0) {
                f.saves[slot].Take();
            }
            f.pads[slot].PutBack();
            if (wrongGuess) {
                EachHuman([](uint32_t, const mkw::input::RaceInputState& s) { WriteInput(s, {}); });
            }
            *ctx = before;
            run(first + k, true);
            hashes[slot] = WholeHash();
            if (p.cameras && k + 1 < p.steps) { // (the game itself does it after the last one)
                BetweenSteps(ctx, before);
            }
        }
        if (sound.on) {
            *ctx = after;
            EndSoundRerun(ctx);
            if (p.checkSounds) CheckHandles("the end of the rerun");
        }
        f.wholeUs.push_back(UsSince(whole));
        for (uint32_t k = p.steps; k-- > 0;) {
            const uint32_t slot = (first + k) % 64;
            firstWrong = hashes[slot] != f.hashes[slot] ? k + 1 : firstWrong;
        }
        f.guessesSeen += (wrongGuess || p.late) && firstWrong != 0 ? 1 : 0;
    }
    if (p.late) {
        firstWrong = 0; // (what ran first was the guess: only the race without rollbacks can say whether this is right)
    } else {
        padsTruth.PutBack();
    }
    f.same += firstWrong == 0 ? 1 : 0;
    *ctx = after;
    if (firstWrong != 0) {
        RT_LOGF("rollback", "round %u at step %u: race DIFFERS from step %u%c", f.rounds, f.steps, firstWrong, 10);
    }
    if (f.rounds % 10 == 0) {
        RT_LOGF("rollback", "%u of %u rounds the same; %u wrong guesses noticed; %zu pages%c", f.same, f.rounds, f.guessesSeen,
                GuestFlat::TrackedWrites().pages.size(), 10);
        uint32_t blocks = 0, bytes = 0;
        EachSceneBlock([&](uint32_t, uint32_t size) { ++blocks, bytes += size; });
        RT_LOGF("rollback", "the scene's heaps: %u blocks, %u bytes used%c", blocks, bytes, 10);
        LogSounds();
        LogTimes("saving a step", f.saveUs);
        LogTimes("going back", f.backUs);
        LogTimes("a whole rollback (back, then every step saved and rerun)", f.wholeUs);
    }
}

// One race step under the probe; `step` runs the game's own.
template <typename Step>
void RollbackStep(CpuContext* ctx, Step&& step) {
    RollbackProbe& p = Probe();
    if (p.fast) {
        FastRollbackStep(ctx, step);
        return;
    }
    const mkw::Raceinfo raceinfo = mkw::Raceinfo::Get();
    if (p.steps == 0 || !raceinfo || static_cast<int32_t>(raceinfo.RaceStage().Get()) != 2) {
        p.raceStep = 0;
        p.saved = false;
        step();
        return;
    }
    uint8_t* const m1 = Memory::GetPointer(Memory::kMem1CachedBase, Memory::kMem1Size);
    uint8_t* const m2 = Memory::GetPointer(Memory::kMem2CachedBase, Memory::kMem2Size);
    if (!p.saved && ++p.raceStep % p.every == 0) {
        p.start1.assign(m1, m1 + Memory::kMem1Size);
        p.start2.assign(m2, m2 + Memory::kMem2Size);
        p.outside = OutsideState::Now();
        p.pads.assign(p.steps, {});
        p.hashes.clear();
        p.at = 0;
        p.saved = true;
    }
    if (!p.saved) {
        step();
        return;
    }
    p.pads[p.at].Take();
    const CpuContext before = *ctx;
    auto t = RollClock::now();
    step();
    p.stepUs.push_back(UsSince(t));
    p.hashes.push_back(race_recorder::StateHashNow());
    if (++p.at < p.steps) {
        return;
    }
    p.saved = false;
    ++p.rounds;
    const CpuContext after = *ctx;
    p.truth1.assign(m1, m1 + Memory::kMem1Size);
    p.truth2.assign(m2, m2 + Memory::kMem2Size);
    const size_t fresh = LearnPages(p.start1, m1, p.known1) + LearnPages(p.start2, m2, p.known2);
    size_t pages = 0;
    p.saveUs.push_back(TimeKnownCopy(p, m1, m2, pages));
    const auto excluded = ExcludedRanges(1);
    const OutsideState outsideTruth = OutsideState::Now();
    PadState padsTruth;
    padsTruth.Take();
    const auto goBack = [&] {
        RestoreRegion(p.start1, Memory::kMem1CachedBase, Memory::kMem1Size, excluded);
        RestoreRegion(p.start2, Memory::kMem2CachedBase, Memory::kMem2Size, excluded);
        p.outside.PutBack();
    };
    goBack();
    int64_t total = 0;
    // Runs the window again; returns the first step whose race state is not the real one's (0: all the same).
    const auto rerun = [&](bool wrongGuess) {
        uint32_t firstWrong = 0;
        for (uint32_t k = 0; k < p.steps; ++k) {
            p.pads[k].PutBack();
            if (wrongGuess) { // everyone let go of everything
                EachHuman([](uint32_t, const mkw::input::RaceInputState& s) { WriteInput(s, {}); });
            }
            *ctx = before;
            const auto begin = RollClock::now();
            step();
            const int64_t us = UsSince(begin);
            p.rerunUs.push_back(us);
            total += us;
            if (firstWrong == 0 && race_recorder::StateHashNow() != p.hashes[k]) {
                firstWrong = k + 1;
            }
        }
        return firstWrong;
    };
    // First with wrong inputs, as after a wrong guess: this must NOT match (or the comparison sees nothing), and
    // nothing of it may be left after going back again.
    const uint32_t guess = rerun(true);
    p.guessesSeen += guess != 0 ? 1 : 0;
    goBack();
    total = 0;
    const uint32_t firstWrong = rerun(false);
    padsTruth.PutBack();
    p.same += firstWrong == 0 ? 1 : 0;
    const bool list = p.rounds == 4 || p.rounds == 12 || (firstWrong != 0 && p.rounds - p.same <= 3);
    const size_t words = LogDifferences(p.truth1, m1, Memory::kMem1CachedBase, excluded, p.rounds, list) +
                         LogDifferences(p.truth2, m2, Memory::kMem2CachedBase, excluded, p.rounds, list);
    RT_LOGF("rollback", "round %u: %u steps rerun in %lld us; race %s (step %u); %zu words of memory differ; %zu pages known, %zu new%c",
            p.rounds, p.steps, static_cast<long long>(total), firstWrong == 0 ? "THE SAME" : "DIFFERS", firstWrong, words, pages,
            fresh, 10);
    if (!p.stay) {
        RestoreRegion(p.truth1, Memory::kMem1CachedBase, Memory::kMem1Size, excluded);
        RestoreRegion(p.truth2, Memory::kMem2CachedBase, Memory::kMem2Size, excluded);
        outsideTruth.PutBack();
    }
    *ctx = after;
    if (p.rounds % 10 == 0) {
        RT_LOGF("rollback", "%u of %u rounds the same; %u wrong guesses noticed%c", p.same, p.rounds, p.guessesSeen, 10);
        LogTimes("a real step", p.stepUs);
        LogTimes("a rerun step", p.rerunUs);
        LogTimes("copying the known pages", p.saveUs);
    }
}

// The scene's heaps (USA addresses, a probe). "EXPH": +0x3C the first free block, +0x40 the last, +0x44 the first used
// one, +0x48 the last. A block's head: +0 "UD" or "FR", +4 its size, +8 the one before, +12 the next; its data at +16.
template <typename F>
void EachSceneHeap(F&& f) {
    const uint32_t system = Memory::Read32(0x80381C48u);
    const uint32_t scenes = mkw::IsGuestPointer(system) ? Memory::Read32(system + 84) : 0;
    const uint32_t scene = mkw::IsGuestPointer(scenes) ? Memory::Read32(scenes + 12) : 0;
    for (uint32_t i = 0; i < 3 && mkw::IsGuestPointer(scene); ++i) {
        const uint32_t egg = Memory::Read32(scene + 3216 + i * 4);
        const uint32_t heap = mkw::IsGuestPointer(egg) ? Memory::Read32(egg + 16) : 0;
        if (!mkw::IsGuestPointer(heap) || Memory::Read32(heap) != 0x45585048u) { // "EXPH": +0x44 its first used block
            continue;
        }
        f(heap);
    }
}

// Their used blocks: f(the block's head, its data's size).
template <typename F>
void EachSceneBlock(F&& f) {
    EachSceneHeap([&](uint32_t heap) {
        for (uint32_t b = Memory::Read32(heap + 0x44); mkw::IsGuestPointer(b) && Memory::Read16(b) == 0x5544u; b = Memory::Read32(b + 12)) {
            f(b, Memory::Read32(b + 4));
        }
    });
}

// What the heaps know of who has what. A piece the HUD takes in the middle of a race stays, so the heap must not forget
// it either: undone, it would give the same memory to the next one. (No race step takes memory from these heaps.)
void KeepHeapBooks(std::vector<std::pair<uint32_t, uint32_t>>& out) {
    EachSceneHeap([&](uint32_t heap) {
        out.emplace_back(heap, heap + 0x54);
        for (uint32_t b = Memory::Read32(heap + 0x3C); mkw::IsGuestPointer(b) && Memory::Read16(b) == 0x4652u; b = Memory::Read32(b + 12)) {
            out.emplace_back(b, b + 16);
        }
    });
}
uint32_t LastTaken() { // changes with every block taken or given back
    uint32_t sum = 0;
    EachSceneHeap([&](uint32_t heap) {
        for (uint32_t at = 0x3C; at <= 0x48; at += 4) {
            sum = sum * 31 + Memory::Read32(heap + at);
        }
    });
    return sum;
}

// The sound library's list of who to tell when sound memory goes (nw4r DisposeCallbackManager, USA 0x802D1524: how many, next,
// previous; a probe). It goes through the kept memory and one holder of a loaded bank among the game's own variables: that
// one's links undone alone broke the list, and the game crashed as the race's scene closed (the second race of a cup).
// f(the link's address); false: it doesn't come back to its head.
template <typename F>
bool EachDisposeLink(F&& f) {
    constexpr uint32_t kList = 0x802D1524u, kEnd = kList + 4;
    const uint32_t count = Memory::Read32(kList);
    uint32_t n = 0, a = Memory::Read32(kEnd);
    if (count == 0 && a == 0) return true; // (not used yet)
    for (; a != kEnd && mkw::IsGuestPointer(a) && n < 4096; a = Memory::Read32(a), ++n) f(a);
    return a == kEnd && n == count;
}
void CheckDisposeList(const char* when) {
    if (!EachDisposeLink([](uint32_t) {})) {
        RT_LOGF("rollback", "NOT KEPT: the sound library's list is broken %s%c", when, 10);
    }
}

// What the sound code notes between the steps, outside the sound heap (USA addresses, a probe; no step writes it):
// - the music player (with the two objects after it): two handles, and which one is in use. Half undone it found none free
//   when the last lap's music was due, and crashed;
// - each kart's sounds: which lap they have announced (+216 to +219). Undone, they would announce it again.
void KeepSoundBooks(std::vector<std::pair<uint32_t, uint32_t>>& out) {
    const uint32_t music = Memory::Read32(0x809BDB60u), last = Memory::Read32(0x809BDB68u), race = Memory::Read32(0x809BDBB8u);
    if (mkw::IsGuestPointer(music) && last > music && last - music < 0x1000) {
        out.emplace_back(music, last + 936);
    } else {
        RT_LOGF("rollback", "NOT KEPT: the music player, %08X to %08X%c", music, last, 10);
    }
    uint32_t karts = 0;
    if (mkw::IsGuestPointer(race)) { // +120: the list of what makes sounds (first, last, u16 how many, u16 where the links are)
        const uint32_t link = Memory::Read16(race + 130);
        uint32_t left = Memory::Read16(race + 128);
        for (uint32_t a = Memory::Read32(race + 120); mkw::IsGuestPointer(a) && left-- != 0; a = Memory::Read32(a + link + 4)) {
            const uint32_t update = Memory::Read32(Memory::Read32(a) + 16);
            if (update == 0x80700D2Cu || update == 0x807060D0u) { // a kart's (the second calls the first)
                out.emplace_back(a + 216, a + 220);
                ++karts;
            }
        }
    }
    RT_LOGF("rollback", "sound notes: the music player %08X-%08X, %u karts%c", music, last + 936, karts, 10);
}

// EGG's work textures (the glow, blurs and light maps take and give them back while a screen is drawn): an array of pieces in
// two lists, taken (USA 0x80382BE0) and free (0x80382BE4), linked at +48 and +52. The heads stay in the present, so the
// pieces must too: half undone the links lose pieces, and the glow found none left (a crash within seconds). With all 12
// screens drawn the lists ended each frame in the order they began, which hid it.
void KeepWorkTextures(std::vector<std::pair<uint32_t, uint32_t>>& out) {
    std::vector<uint32_t> pieces;
    for (const uint32_t head : {0x80382BE0u, 0x80382BE4u}) {
        for (const uint32_t link : {48u, 52u}) {
            for (uint32_t a = Memory::Read32(head); mkw::IsGuestPointer(a) && pieces.size() < 2048; a = Memory::Read32(a + link)) {
                pieces.push_back(a);
            }
        }
    }
    std::sort(pieces.begin(), pieces.end());
    pieces.erase(std::unique(pieces.begin(), pieces.end()), pieces.end());
    uint32_t size = 0xFFFFFFFFu;
    for (size_t i = 1; i < pieces.size(); ++i) {
        size = std::min(size, pieces[i] - pieces[i - 1]);
    }
    if (pieces.size() < 2 || size < 56 || size > 256 || pieces.back() - pieces.front() != size * (pieces.size() - 1)) {
        RT_LOGF("rollback", "NOT KEPT: the work textures' list, %zu pieces, %u bytes%c", pieces.size(), size, 10);
        return;
    }
    out.emplace_back(pieces.front(), pieces.back() + size);
    RT_LOGF("rollback", "work textures: %zu pieces of %u bytes at %08X%c", pieces.size(), size, pieces.front(), 10);
}

// As the race starts: is a piece of the layouts (its first words are of nw4r::lyt's classes) outside what stays in the
// present? One that is would be half undone: its list of children or animations may then never end (a frozen game).
void CheckMenuMemory() {
    const auto piece = [](uint32_t v) { return v >= 0x8026F300u && v < 0x8026F600u; };
    auto& menu = MenuMemory(); // (the kept pieces came one by one: neighbours, a block's head apart, become one stretch)
    std::sort(menu.begin(), menu.end());
    JoinRanges(menu, 63);
    KeepHeapBooks(menu);
    KeepSoundBooks(menu);
    KeepWorkTextures(menu);
    constexpr uint32_t kBank = 0x809BDC78u, kBankEnd = 0x809BDC98u; // (the holder in EachDisposeLink's list: its link at +16)
    menu.emplace_back(kBank, kBankEnd);
    CheckDisposeList("as the race starts");
    const auto present = PresentRanges();
    EachDisposeLink([&](uint32_t a) {
        if (std::none_of(present.begin(), present.end(), [a](const auto& r) { return a >= r.first && a + 8 <= r.second; })) {
            RT_LOGF("rollback", "NOT KEPT: a link of the sound library's list at %08X%c", a, 10);
            menu.emplace_back(a, a + 8);
        }
    });
    const auto& kept = menu;
    uint32_t inside = 0, outside = 0;
    std::map<uint32_t, uint32_t> kinds;
    EachSceneBlock([&](uint32_t b, uint32_t size) {
        const uint32_t v = size >= 4 ? Memory::Read32(b + 16) : 0;
        if (!piece(v)) {
            return;
        }
        ++kinds[v];
        const bool in = std::any_of(kept.begin(), kept.end(), [&](const auto& r) { return b + 16 >= r.first && b + 16 + size <= r.second; });
        ++(in ? inside : outside);
        if (!in && outside <= 20) {
            RT_LOGF("rollback", "NOT KEPT: a layout piece at %08X, %u bytes, class %08X%c", b + 16, size, v, 10);
        }
    });
    RT_LOGF("rollback", "layout pieces: %u stay in the present, %u don't; %zu classes%c", inside, outside, kinds.size(), 10);
}

} // namespace

void RollbackKeep(uint32_t address, uint32_t size) {
    if (Probe().steps != 0 && mkw::IsGuestPointer(address)) {
        const mkw::Raceinfo info = mkw::Raceinfo::Get();
        const int32_t stage = info ? static_cast<int32_t>(info.RaceStage().Get()) : -1;
        for (const auto& [from, to] : MenuMemory()) {
            if (address < to && from < address + size) {
                RT_LOGF("rollback", "GIVEN TWICE: %08X, %u bytes, stage %d, is in %08X-%08X%c", address, size, stage, from, to, 10);
            }
        }
        if (stage >= 1) {
            RT_LOGF("rollback", "a HUD piece made in the race: %08X, %u bytes, %s a step%c", address, size, Sounds().inStep ? "in" : "between", 10);
        }
        MenuMemory().emplace_back(address, address + size);
        if (Memory::Read16(address - 16) == 0x5544u) { // its head, and the one before it, which now points at it
            MenuMemory().emplace_back(address - 16, address);
            if (const uint32_t last = Memory::Read32(address - 8); mkw::IsGuestPointer(last)) {
                MenuMemory().emplace_back(last, last + 16);
            }
        }
        KeepHeapBooks(MenuMemory());
        JoinRanges(MenuMemory(), 0);
    }
}

// Around SectionMgr::LoadSection (dynamic_aspect.cpp): the blocks it takes from the scene's heaps (USA addresses, a probe).
void RollbackSectionLoad(bool done) {
    if (Probe().steps == 0) {
        return;
    }
    static std::set<uint32_t> s_before;
    std::map<uint32_t, uint32_t> fresh; // first byte, last
    if (!done) {
        s_before.clear();
        MenuMemory().clear();
    }
    EachSceneBlock([&](uint32_t b, uint32_t size) {
        if (!done) {
            s_before.insert(b);
        } else if (s_before.count(b) == 0) {
            fresh[b] = b + 16 + size;
        }
    });
    for (const auto& [from, to] : fresh) {
        if (!MenuMemory().empty() && from >= MenuMemory().back().second && from - MenuMemory().back().second < 64) {
            MenuMemory().back().second = to;
        } else {
            MenuMemory().emplace_back(from, to);
        }
    }
    if (done) {
        RT_LOGF("rollback", "the section takes %zu blocks in %zu stretches%c", fresh.size(), MenuMemory().size(), 10);
        for (const auto& [from, to] : MenuMemory()) {
            if (to - from >= 0x1000) {
                RT_LOGF("rollback", "  menu memory %08X-%08X%c", from, to, 10);
            }
        }
    }
}

// After RaceScene::OnCalc (split_screen_experiment.cpp): the race step, if any, and the menus' and HUD's update are done.
void RollbackAfterCalc() {
    if (!Probe().audit.empty() && TheAudit().looks != 0) {
        TheAudit().Look(2);
    }
}
