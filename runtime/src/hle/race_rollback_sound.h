// Rollback and sound (docs/8-player/130-rollback.md section 5): the sounds stay in the present when the race goes back.
#pragma once
#include <cstdint>

struct CpuContext;

namespace rollback_sound {
// Around the game's one sound start (SoundArchivePlayer::SetupSoundImpl; r4 the handle, r5 the sound, r7 its actor).
bool Answer(CpuContext* ctx); // true: the rerun asked for a sound it already has (r3 is set, don't start it)
void Started(uint32_t handle, uint32_t id, uint32_t actor, uint32_t result);
} // namespace rollback_sound

// A block of the HUD made after its section was loaded (our own pieces): it stays in the present like the rest of the HUD.
void RollbackKeep(uint32_t address, uint32_t size); // race_rollback.part.h (MKW_ROLLBACK_TEST)
