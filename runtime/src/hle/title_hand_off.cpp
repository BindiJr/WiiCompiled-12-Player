// The title screen as our front end's front door (doc 40 row 4r; user, Dec 22, 2026: "the title screen before you
// press A ... where it plays movies from the game and the opening song", "no title screen like the part after you
// press A", and no license select either: "just treat it as an everything unlocked one").
//
// With our front end on (MKW_FRONT_END, the default) the boot runs the game's own title section, 0x3F: the opening
// movie, the "Press A" title (page 0x57, Mario or Luigi, the opening music) and, left alone, the attract demos
// (section 0x44 and back). An A during the opening movie (page 0x59) starts 0x3F again on the title. The game's A on
// the title opens the license select, then the main menu, all in 0x3F. Here,
// the moment the title page stops being on top in 0x3F (A or Start was pressed: the license select is coming), the
// section changes to our page (0x54) instead, and the game's pages are hidden under the fade. No license is picked:
// the front end, the races and the save's records then run as from a boot straight into 0x54 (FE12, FE8); unlocks are
// everything-unlocked while the front end is on (unlock_all.cpp). The controller that pressed A is already on port 1
// (EightViewRouteRead, doc 39 rule 3) and comes onto our page joined as player 1.
// MKW_FRONT_END=0: never called; the game's title, license select and main menu as before.
#include "abi_bridge.h"
#include "memory.h"
#include "mkw/guest_types.h"
#include "runtime_log.h"

#include <cstdint>

namespace front_end {
void ChangeSectionTo(CpuContext* ctx, uint32_t section); // menu_front_end.part.h
void HideGamePagesNow();                                  // menu_front_end.part.h
void JoinOnArrival(uint32_t port);                        // menu_front_end.part.h
} // namespace front_end

namespace title_hand_off {
namespace {
constexpr uint32_t kSectionTitle = 0x3F;      // the title section from boot (opening, title, license select, main menu)
constexpr uint32_t kSectionFrontEnd = 0x54;   // the multiplayer menus' section: our page
constexpr uint32_t kPageTitle = 0x57;         // Pages::Title ("Press A"; also on top while the opening movie plays)
constexpr uint32_t kPageOpeningSkip = 0x59;   // A during the opening movie: the section starts again on the title
constexpr uint32_t kNativeLocals = 4;
bool g_wasTitle = false; // the title page was on top at the last read
bool g_sent = false;     // the change to our page is asked for; the game's pages stay hidden till the section goes
uint32_t g_lastPage = 0xFFFFFFFFu;
} // namespace

// Each pad read with the front end on (EightViewFrontEndRead), with the current section.
void Step(CpuContext* ctx, uint32_t section) {
    if (section != kSectionTitle) {
        g_wasTitle = false;
        g_sent = false;
        g_lastPage = 0xFFFFFFFFu;
        return;
    }
    const uint32_t top = mkw::SectionMgr::Get().Section().TopPage();
    const uint32_t page = mkw::IsGuestPointer(top) ? Memory::Read32(top + 4) : 0xFFFFFFFFu;
    if (page != g_lastPage) {
        RT_LOGF("title", "title hand-off: page 0x%02X on top%c", page, 10);
        g_lastPage = page;
    }
    if (g_sent) {
        front_end::HideGamePagesNow();
        return;
    }
    if (g_wasTitle && page != kPageTitle && page != kPageOpeningSkip && page != 0xFFFFFFFFu && ctx != nullptr) {
        RT_LOGF("title", "title hand-off: A on the title (page 0x%02X next); our page (section 0x%02X) instead of the "
                         "license select and main menu%c", page, kSectionFrontEnd, 10);
        // The menus' player count, as the main menu's 2-4 Players buttons leave it: section 0x54's pages load the
        // multiplayer layouts by it (with the title's count, 0x54's character select found no CharacterSelect4_3
        // layout and panicked). Our page sets the real count when the race starts.
        const mkw::SectionParams params = mkw::SectionMgr::Get().Params();
        if (params.Valid()) {
            params.MenuPlayerCount().Set(kNativeLocals);
        }
        front_end::ChangeSectionTo(ctx, kSectionFrontEnd);
        front_end::JoinOnArrival(0); // the controller that pressed A: port 1 (EightViewRouteRead), player 1
        front_end::HideGamePagesNow();
        g_sent = true;
    }
    g_wasTitle = page == kPageTitle;
}
} // namespace title_hand_off
