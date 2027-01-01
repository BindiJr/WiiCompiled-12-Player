// Two linked games (docs/8-player/130-rollback.md section 8): one line over the race while it stands still for the other game,
// and as that one goes. In the menus the pages' own band says it (LinkSays).
#pragma once

void RaceLinkBye() noexcept; // as the game closes: tells the other one (hle/race_determinism.cpp)

namespace race_link_notice {
void Draw(); // once a frame, within the overlay's ImGui frame
}
