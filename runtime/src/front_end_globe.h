// Our own front end: the game's online globe and the space behind it, behind Online's waiting and players pages
// (front_end_globe.cpp, doc 130 section 10).
#pragma once

#include <string>

namespace front_end_globe {
void Register();       // the globe:// textures (once)
void Ahead();          // read the globe's model on its thread, for a page about to come
void Want(bool shown); // it turns while shown
void Pump();           // on the RmlUi thread, each frame: the newest picture to its texture
// The space, `width` dp wide and kSpaceH high from kSpaceY, cut out along the game's two bands, whose curves begin at `top` and
// `bottom` dp from its left edge, each of their pictures' columns `column` thousandths of a dp wide.
constexpr int kSpaceY = 80, kSpaceH = 912;
std::string Space(int width, int top, int bottom, int column);
constexpr int kEarth = 720;     // its texture's side
constexpr float kRadius = 0.47f; // the globe's in it, of that side (the rest is its blue rim)
} // namespace front_end_globe
