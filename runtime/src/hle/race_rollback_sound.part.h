// Rollback and sound (docs/8-player/130-rollback.md section 5), part of race_determinism.cpp.
//
// What was heard can't be unheard, and the music must not jump back. So the sound library's memory (its heap, its
// player, the system's own data) is never taken back; the race's objects are, and they point at sounds through handles
// and lists. After going back:
// - a sound that played then and still does gets the handles and the list it had then; one that has ended since is let go,
//   and if it ended by itself the rerun can't start it over (it finds the handle empty earlier than the first run did);
// - a sound started in the undone steps waits. When the rerun starts the same one for the same actor, it gets that one,
//   already playing; what nobody asked for again fades out in 3 frames;
// - a sound started between steps (nothing reruns that) gets its links back once the rerun is over: its actor may be
//   something the undone steps had only just made.
// nw4r BasicSound: +8 and +12 the handles that hold it, +20 its actor, +24 the list of its actor's sounds, +136 frames
// played, +144 its id, +232 its node in the player's list, +248 its node in the actor's. A list: +0 how many, +4 its end
// node (next, prev). A handle: +0 its sound. The same in every region.
namespace {

template <typename F>
void EachSound(F&& f) {
    const uint32_t archive = music_log::ArchivePlayer();
    if (!mkw::IsGuestPointer(archive)) {
        return;
    }
    const uint32_t players = std::min<uint32_t>(Memory::Read32(archive + 48), 64), first = Memory::Read32(archive + 52);
    for (uint32_t p = 0; p < players; ++p) {
        const uint32_t end = first + p * 92 + 4;
        uint32_t left = 256;
        for (uint32_t node = Memory::Read32(end); node != end && mkw::IsGuestPointer(node) && left-- != 0; node = Memory::Read32(node)) {
            f(node - 232);
        }
    }
}

struct SoundStart {
    uint32_t step = 0;
    bool inStep = false;
    uint32_t id = 0, actor = 0, sound = 0, serial = 0, result = 0, list = 0; // sound 0: refused
};

struct SoundLink {
    uint32_t sound = 0, serial = 0, handle = 0, tempHandle = 0, actor = 0, list = 0, id = 0;
};

struct SoundSide {
    bool on = false;     // a probe that goes back is running
    bool inStep = false; // the race step runs now
    bool rerun = false;
    uint32_t step = 0;
    uint32_t heapStart = 0, heapEnd = 0;
    std::vector<std::pair<uint32_t, uint32_t>> present; // the memory that is never taken back, sorted
    bool InPresent(uint32_t address) const {
        const auto r = std::partition_point(present.begin(), present.end(), [address](const auto& e) { return e.second <= address; });
        return r != present.end() && r->first <= address;
    }
    uint32_t lastSerial = 0;
    std::unordered_map<uint32_t, uint32_t> serials; // a sound object is used again and again: which start is it now
    std::vector<SoundStart> log, undone;
    std::vector<SoundLink> ended;   // played at the moment gone back to, over by now, and not because a step stopped them
    std::vector<uint32_t> stopped;  // the starts a step has stopped
    std::vector<std::pair<uint32_t, uint32_t>> before; // sound, start: what played before the step
    bool say = false;               // log every sound a rerun starts or fades
    std::vector<SoundLink> waiting; // started between steps: their links, for after the rerun
    // counts
    uint32_t starts = 0, between = 0, asked = 0, adopted = 0, refusedAgain = 0, endedAlready = 0, fresh = 0, faded = 0, letGo = 0,
             keptBetween = 0, broken = 0, wentBack = 0;
};
SoundSide& Sounds() {
    static SoundSide& s = *new SoundSide;
    return s;
}

// Our own writes go past the write tracking: a page we change first has to be known to the saves.
void WriteLink(uint32_t address, uint32_t value) {
    if (Memory::Read32(address) != value) {
        GuestFlat::NoteWrite(address);
        Memory::Write32(address, value);
    }
}

// Whether memory holds a list in order: how many it says, linked both ways.
bool IsList(uint32_t list) {
    if (!mkw::IsGuestPointer(list) || Memory::Read32(list) > 64) {
        return false;
    }
    uint32_t n = 0, prev = list + 4;
    for (uint32_t node = Memory::Read32(prev);; prev = node, node = Memory::Read32(node), ++n) {
        if (!mkw::IsGuestPointer(node) || (node & 3u) != 0 || n > 64 || Memory::Read32(node + 4) != prev) {
            return false;
        }
        if (node == list + 4) {
            return n == Memory::Read32(list);
        }
    }
}

void AppendToList(uint32_t list, uint32_t sound) {
    const uint32_t end = list + 4, node = sound + 248, last = Memory::Read32(end + 4);
    WriteLink(node, end);
    WriteLink(node + 4, last);
    WriteLink(last, node);
    WriteLink(end + 4, node);
    WriteLink(list, Memory::Read32(list) + 1);
}

void EmptyList(uint32_t list) {
    WriteLink(list, 0);
    WriteLink(list + 4, list + 4);
    WriteLink(list + 8, list + 4);
}

void LetGo(uint32_t handle, uint32_t sound) { // (as SoundHandle::DetachSound, from the handle's side)
    if (handle != 0 && Memory::Read32(handle) == sound) {
        WriteLink(handle, 0);
    }
}

// The links of every sound at one moment. Taken with each save.
struct SoundLinks {
    std::vector<SoundLink> links; // a list's sounds in the list's order
    static SoundLink Of(uint32_t s, uint32_t list) {
        const auto it = Sounds().serials.find(s);
        return {s, it == Sounds().serials.end() ? 0 : it->second, Memory::Read32(s + 8), Memory::Read32(s + 12), Memory::Read32(s + 20), list, Memory::Read32(s + 144)};
    }
    static SoundLinks Now() {
        SoundLinks out;
        std::vector<uint32_t> lists;
        const auto add = [&](uint32_t s, uint32_t list) { out.links.push_back(Of(s, list)); };
        EachSound([&](uint32_t s) {
            const uint32_t list = Memory::Read32(s + 24);
            if (list == 0) {
                add(s, 0);
            } else if (std::find(lists.begin(), lists.end(), list) == lists.end()) {
                lists.push_back(list);
                uint32_t left = 64;
                for (uint32_t n = Memory::Read32(list + 4); n != list + 4 && mkw::IsGuestPointer(n) && left-- != 0; n = Memory::Read32(n)) {
                    add(n - 248, list);
                }
            }
        });
        return out;
    }

    // The race's memory is this moment's again, the sounds are the present's: make them fit. `first`: the first undone step.
    void PutBack(uint32_t first) const {
        SoundSide& side = Sounds();
        SoundLinks present; // from the sounds alone: the lists in the race's memory are the old ones already
        EachSound([&](uint32_t s) { present.links.push_back(Of(s, Memory::Read32(s + 24))); });
        for (auto it = side.log.begin(); it != side.log.end();) {
            if (it->inStep && it->step >= first) {
                side.undone.push_back(*it);
                it = side.log.erase(it);
            } else {
                ++it;
            }
        }
        const auto playsStill = [&](const SoundLink& was) {
            const auto it = std::find_if(present.links.begin(), present.links.end(),
                                         [&](const SoundLink& l) { return l.sound == was.sound && l.serial == was.serial; });
            return it == present.links.end() ? nullptr : &*it;
        };
        // A handle that stays in the present (the music's) knows better than the save.
        const auto handleOf = [&side](uint32_t was, uint32_t is) { return side.InPresent(was) || side.InPresent(is) ? is : was; };
        for (const SoundLink& l : links) {
            if (l.list != 0) {
                EmptyList(l.list);
            }
        }
        for (const SoundLink& l : links) {
            const SoundLink* now = playsStill(l);
            if (now == nullptr) {
                LetGo(l.handle, l.sound);
                LetGo(l.tempHandle, l.sound);
                ++side.letGo;
                if (std::find(side.stopped.begin(), side.stopped.end(), l.serial) == side.stopped.end()) {
                    side.ended.push_back(l);
                }
                continue;
            }
            WriteLink(l.sound + 8, handleOf(l.handle, now->handle));
            WriteLink(l.sound + 12, handleOf(l.tempHandle, now->tempHandle));
            WriteLink(l.sound + 20, l.actor);
            WriteLink(l.sound + 24, l.list);
            if (l.list != 0) {
                AppendToList(l.list, l.sound);
            }
        }
        for (const SoundLink& l : present.links) {
            if (std::any_of(links.begin(), links.end(), [&](const SoundLink& was) { return was.sound == l.sound && was.serial == l.serial; })) {
                continue;
            }
            const bool undoneStart = std::any_of(side.undone.begin(), side.undone.end(), [&](const SoundStart& s) { return s.sound == l.sound && s.serial == l.serial; });
            if (!undoneStart && l.handle != 0) {
                side.waiting.push_back(l);
            }
            for (const uint32_t at : {8u, 12u, 20u, 24u}) {
                WriteLink(l.sound + at, 0);
            }
        }
    }
};

bool PlaysNow(uint32_t sound, uint32_t serial) {
    bool found = false;
    EachSound([&](uint32_t s) { found = found || s == sound; });
    const auto it = Sounds().serials.find(sound);
    return found && it != Sounds().serials.end() && it->second == serial;
}

// Around every step: which sounds does the game itself stop? (+123: told to stop, fading out)
void SoundsBeforeStep() {
    auto& before = Sounds().before;
    before.clear();
    EachSound([&](uint32_t s) {
        if (Memory::Read8(s + 123) == 0) before.emplace_back(s, Sounds().serials[s]);
    });
}
void SoundsAfterStep() {
    SoundSide& side = Sounds();
    std::vector<uint32_t> now;
    EachSound([&](uint32_t s) { now.push_back(s); });
    for (const auto& [s, serial] : side.before) {
        if (std::find(now.begin(), now.end(), s) == now.end() || side.serials[s] != serial || Memory::Read8(s + 123) != 0) {
            side.stopped.push_back(serial);
        }
    }
    if (side.stopped.size() > 1024) side.stopped.erase(side.stopped.begin(), side.stopped.begin() + 512);
}

// The rerun is over: what the undone steps started and nobody asked for again never happened.
void EndSoundRerun(CpuContext* ctx) {
    SoundSide& side = Sounds();
    const CpuContext saved = *ctx;
    const auto fade = [&](uint32_t sound) {
        ctx->gpr[3] = sound;
        ctx->gpr[4] = 3;
        MKW_GUEST_FUNC(8008E330)(ctx); // nw4r BasicSound: stop, fading out over so many frames
        ++side.faded;
    };
    for (const SoundLink& l : side.waiting) {
        if (!PlaysNow(l.sound, l.serial)) {
            continue;
        }
        if (const uint32_t held = Memory::Read32(l.handle); (held != 0 && held != l.sound) || (l.list != 0 && !IsList(l.list))) {
            fade(l.sound); // the rerun put something else there
            continue;
        }
        WriteLink(l.handle, l.sound);
        WriteLink(l.sound + 8, l.handle);
        WriteLink(l.sound + 20, l.actor);
        WriteLink(l.sound + 24, l.list);
        if (l.list != 0) {
            AppendToList(l.list, l.sound);
        }
        ++side.keptBetween;
    }
    side.waiting.clear();
    for (const SoundStart& s : side.undone) {
        if (s.sound != 0 && PlaysNow(s.sound, s.serial)) {
            if (side.say) RT_LOGF("rollback", "faded: sound %u of actor %08X, started at step %u, %u frames ago%c", s.id, s.actor, s.step, Memory::Read32(s.sound + 136), 10);
            fade(s.sound);
        }
    }
    *ctx = saved;
    side.undone.clear();
    side.ended.clear();
    // Every link must hold from both ends, or the library walks into memory that isn't its own.
    EachSound([&](uint32_t s) {
        for (const uint32_t at : {8u, 12u}) {
            const uint32_t handle = Memory::Read32(s + at);
            side.broken += handle != 0 && Memory::Read32(handle) != s;
        }
        const uint32_t list = Memory::Read32(s + 24);
        side.broken += list != 0 && !IsList(list);
    });
}

// Every handle ever seen: does it point at a sound that plays and points back?
void CheckHandles(const char* when) {
    static std::unordered_map<uint32_t, uint32_t> s_handles; // handle -> times seen
    static uint32_t s_said = 0;
    std::vector<uint32_t> playing;
    EachSound([&](uint32_t s) {
        playing.push_back(s);
        for (const uint32_t at : {8u, 12u}) {
            if (const uint32_t h = Memory::Read32(s + at); h != 0) ++s_handles[h];
        }
    });
    for (const auto& [h, n] : s_handles) {
        const uint32_t s = Memory::Read32(h);
        if (s < Sounds().heapStart || s >= Sounds().heapEnd) continue; // empty, or other data now
        const bool plays = std::find(playing.begin(), playing.end(), s) != playing.end();
        if ((!plays || (Memory::Read32(s + 8) != h && Memory::Read32(s + 12) != h)) && s_said++ < 12) {
            RT_LOGF("rollback", "handle %08X -> sound %08X (%s; its handles %08X %08X, start %u) after %s of step %u%c", h, s, plays ? "plays" : "GONE",
                    Memory::Read32(s + 8), Memory::Read32(s + 12), Sounds().serials[s], when, Sounds().step, 10);
        }
    }
}

void LogSounds() {
    const SoundSide& s = Sounds();
    RT_LOGF("rollback", "sounds: %u started in steps, %u between; reruns asked for %u: %u had it already, %u were refused again, %u had ended, "
            "%u were new; %u faded out; %u let go, %u kept from between; %u broken links; %u went back in time%c",
            s.starts, s.between, s.asked, s.adopted, s.refusedAgain, s.endedAlready, s.fresh, s.faded, s.letGo, s.keptBetween, s.broken, s.wentBack, 10);
}

} // namespace

namespace rollback_sound {
bool Answer(CpuContext* ctx) {
    SoundSide& side = Sounds();
    if (!side.on || !side.inStep || !side.rerun) {
        return false;
    }
    ++side.asked;
    const uint32_t handle = ctx->gpr[4], id = ctx->gpr[5], actor = ctx->gpr[7];
    const auto it = std::find_if(side.undone.begin(), side.undone.end(), [&](const SoundStart& s) { return s.id == id && s.actor == actor; });
    if (it == side.undone.end()) {
        const auto over = std::find_if(side.ended.begin(), side.ended.end(), [&](const SoundLink& l) { return l.id == id && l.actor == actor; });
        if (over != side.ended.end()) {
            ++side.endedAlready;
            ctx->gpr[3] = 1; // refused, as for a full player: a sound that is held is asked for again next step
            return true;
        }
        if (side.say) RT_LOGF("rollback", "new: sound %u of actor %08X handle %08X at step %u%c", id, actor, handle, side.step, 10);
        return false; // new in this run of the step (Started counts it)
    }
    SoundStart s = *it;
    side.undone.erase(it);
    s.step = side.step;
    if (const uint32_t old = Memory::Read32(handle); old != 0) { // the start lets go of what the handle held
        for (const uint32_t at : {8u, 12u}) {
            if (Memory::Read32(old + at) == handle) {
                WriteLink(old + at, 0);
            }
        }
        WriteLink(handle, 0);
    }
    if (s.sound != 0 && PlaysNow(s.sound, s.serial)) {
        WriteLink(handle, s.sound);
        WriteLink(s.sound + 8, handle);
        WriteLink(s.sound + 20, actor);
        if (const uint32_t list = s.list; list != 0 && IsList(list)) {
            WriteLink(s.sound + 24, list);
            AppendToList(list, s.sound);
        }
        ++side.adopted;
        ctx->gpr[3] = 0;
    } else {
        ++(s.sound == 0 ? side.refusedAgain : side.endedAlready);
        ctx->gpr[3] = s.sound == 0 ? s.result : 1; // 1: refused, as for a full player
        s.sound = 0;
        s.result = ctx->gpr[3];
    }
    side.log.push_back(s);
    return true;
}

void Started(uint32_t handle, uint32_t id, uint32_t actor, uint32_t result) {
    SoundSide& side = Sounds();
    if (!side.on) {
        return;
    }
    SoundStart s{side.step, side.inStep, id, actor, result == 0 ? Memory::Read32(handle) : 0u, ++side.lastSerial, result};
    if (s.sound != 0) {
        side.serials[s.sound] = s.serial;
        s.list = Memory::Read32(s.sound + 24);
    }
    if (!side.rerun || result == 0) { // (a held sound the player has no room for is asked for every step)
        ++(!side.inStep ? side.between : side.rerun ? side.fresh : side.starts);
    }
    if (side.log.size() > 4096) {
        side.log.erase(side.log.begin(), side.log.begin() + 2048);
    }
    side.log.push_back(s);
}
} // namespace rollback_sound
