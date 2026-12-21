// Mii voices for every Mii racer (doc 104, option C part 1; doc 40 row 4i).
//
// The voice manager (its pointer at USA 0x809BFF90, PAL 0x809C4740) keeps one 16-byte Mii-voice entry per local
// player at +16992 (4 entries: +0 voice type 0-3 or -1 for "none", +4 and +8 the voice's pitch and variant, +12 a
// float) and right after them, at +17056, a count of the local Mii racers linked so far. The game's Mii select page
// sets entry[player] (USA 0x80864694); our own front end never does, so every entry is -1.
//
// CharacterActor::Link (USA 0x8085F66C), for a local Mii racer (actor +1786 local, +1787 Mii):
//     entry = mgr + 16992 + 16 * count++;                    (the inlined leaf USA 0x80864678)
//     if (entry->type == -1) { MiiVoice(mgr, racer's Mii, actor + 288, local); entry = actor + 288; }
//     CopyVoice(actor, entry);                                (USA 0x80861D68, PAL 0x80866198)
// A non-local Mii racer takes MiiVoice(...) into actor + 288 directly, without the table.
//
// So the fifth local Mii reads "entry 4" = the count itself (+17056: a small number, not -1), and the sixth on
// read the voice manager's next fields (the sound pools at +17064): a garbage voice, or none. Here CopyVoice given
// an address past the four entries (entries 4-11: 12 racers at most) gets the racer's own Mii's voice instead, as
// Link does for an entry of -1 (MiiVoice, USA 0x808648C0, PAL 0x80869344, into actor + 288). Entries 0-3 are the
// game's as before. Each Mii racer's voice is logged ("mii voices: racer N ...").

#include "abi_bridge.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "mkw/guest_types.h"
#include "runtime_log.h"

#include <cstdint>

namespace {

constexpr uint32_t kEntries = 16992;  // 4 entries of 16 bytes
constexpr uint32_t kEntrySize = 16;
constexpr uint32_t kGameEntries = 4;
constexpr uint32_t kMaxEntries = 12;  // a local Mii per racer at most
constexpr uint32_t kActorRacer = 1772; // u8 racer index
constexpr uint32_t kActorLocal = 1786; // u8: a local player
constexpr uint32_t kActorMii = 1787;   // u8: a Mii
constexpr uint32_t kActorVoice = 288;  // the actor's own voice entry
constexpr uint32_t kActorLink = 1728;  // the racer's link: +256, then +76 is its Mii (the leaf USA 0x807C4694)

uint32_t Manager() {
    const uint32_t mgr = Memory::Read32(MKW_GADDR(809C4740));
    return mkw::IsGuestPointer(mgr) ? mgr : 0u;
}

} // namespace

// CopyVoice(actor, entry) (USA 0x80861D68): copies a Mii-voice entry into the actor.
extern "C" void MiiVoices_CopyToActor_80866198(CpuContext* ctx) {
    const uint32_t actor = ctx->gpr[3];
    const uint32_t from = ctx->gpr[4];
    const uint32_t mgr = Manager();
    const uint32_t table = mgr + kEntries;
    const bool inTable = mgr != 0 && from >= table && from < table + kMaxEntries * kEntrySize && (from - table) % kEntrySize == 0;
    if (!inTable || !mkw::IsGuestPointer(actor) || Memory::Read8(actor + kActorMii) == 0) {
        MKW_GUEST_NEXT(80866198)(ctx);
        return;
    }
    const uint32_t k = (from - table) / kEntrySize; // the k-th local Mii linked
    const uint32_t racer = Memory::Read8(actor + kActorRacer) + 1u;
    if (k >= kGameEntries) {
        const uint32_t link = Memory::Read32(actor + kActorLink);
        const uint32_t holder = mkw::IsGuestPointer(link) ? Memory::Read32(link + 256) : 0u;
        const uint32_t mii = mkw::IsGuestPointer(holder) ? Memory::Read32(holder + 76) : 0u;
        if (!mkw::IsGuestPointer(mii)) {
            // (No Mii to take a voice from: the actor keeps the "none" Link set, as the game's own -1 path would.)
            RT_LOGF("eight-view", "mii voices: racer %u (local Mii %u): no Mii to take a voice from%c", racer, k + 1, 10);
            return;
        }
        const CpuContext saved = *ctx;
        ctx->gpr[3] = mgr;
        ctx->gpr[4] = mii;
        ctx->gpr[5] = actor + kActorVoice;
        ctx->gpr[6] = Memory::Read8(actor + kActorLocal);
        MKW_GUEST_FUNC(80869344)(ctx); // MiiVoice(mgr, mii, out, local)
        *ctx = saved;
        ctx->gpr[4] = actor + kActorVoice;
    }
    MKW_GUEST_NEXT(80866198)(ctx);
    RT_LOGF("eight-view", "mii voices: racer %u (local Mii %u): voice %d (%s)%c", racer, k + 1,
            static_cast<int32_t>(Memory::Read32(actor + kActorVoice)), k >= kGameEntries ? "its own Mii's, past the game's 4 entries" : "the game's entry", 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x80866198, MiiVoices_CopyToActor_80866198, "MiiVoices_CopyToActor_80866198");
