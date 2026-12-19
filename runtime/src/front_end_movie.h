// Our own front end: the game's course movies as RmlUi textures (front_end_movie.cpp, doc 102 section 8.3).
#pragma once

#include <cstdint>
#include <string_view>

namespace front_end_movie {
constexpr uint32_t kCupCount = 8;   // the cups in the course page's order (Mushroom ... Lightning)
constexpr uint32_t kBandHeight = 144; // each course's band in its cup's 400x576 movie
void Register();          // the movie:// textures and the decoding thread (once)
void Want(uint32_t cups); // the cups (bits) whose movies play; the others keep their last frame
void Pump();              // on the RmlUi thread, each frame: the newest frames to their textures
int CupOf(std::string_view source);
void SelfTest(const char* dump); // MKW_TEST_FRONT_END_MOVIE: decode 60 frames, log the time; a path: write the last (RGBA)
} // namespace front_end_movie
