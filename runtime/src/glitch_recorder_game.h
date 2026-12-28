#pragma once

// What the glitch recorder (glitch_recorder.cpp) asks the game: which screens there are, where each one is, which are
// in the fall wipe, and what is being played. Answered in hle/eight_view/wipe.part.h; game thread only.

#include <cstdint>

struct GlitchGameNow {
    uint8_t screens = 0;    // player screens in this race (TV screens too); 0 outside a race
    uint16_t wiping = 0;    // bit n: screen n + 1 is closing or opening with the game's black blinds (a fall)
    uint8_t stage = 0;      // 0 intro, 1 countdown, 2 race, 4 finished
    uint32_t course = 0;    // the game's course id
    uint32_t section = 0;   // the game's section (menu or race kind)
    uint32_t stageFrames = 0;
};
GlitchGameNow GlitchGameState();

// A screen's place: `x0..y1` as shares of one display's picture (`half`: in a race split over two displays, `display`
// 0 or 1) or of the whole picture (`display` -1).
struct GlitchScreenPlace {
    int8_t display = -1;
    float x0 = 0.0f, y0 = 0.0f, x1 = 1.0f, y1 = 1.0f;
};
GlitchScreenPlace GlitchPlaceOfScreen(uint32_t screen, uint32_t screens);
