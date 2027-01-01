// The title screen as our front end's front door (doc 40 row 4r; user, Dec 22, 2026: "the title screen before you
// press A ... where it plays movies from the game and the opening song", "no title screen like the part after you
// press A", and no license select either: "just treat it as an everything unlocked one").
//
// With our front end on (MKW_FRONT_END, the default) the boot runs the game's own title section, 0x3F: the opening
// movie, the "Press A" title (page 0x57, Mario or Luigi, the opening music) and, left alone, the attract demos
// (section 0x44 and back). An A during the opening movie (page 0x59) starts 0x3F again on the title. The game's A on
// the title opens the license select, then the main menu. Here, the moment the title page stops being on top in 0x3F (A or
// Start was pressed: the license select is coming), the section changes to 0x41 instead: the main menu alone, as the game
// opens it when one comes back from its menus (the user, Jan 1, 2027: "bring back the base game main menu"). The license in
// use is the save's (the first one at the start: TakeLicense); License Settings on the main menu is for the others, B goes back
// to the title. What the main menu's
// buttons do: eight_view/main_menu_ours.part.h. The controller that pressed A is already on port 1 (EightViewRouteRead, doc
// 39 rule 3).
// MKW_FRONT_END=0: never called; the game's title, license select and main menu as before.
#include "abi_bridge.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "memory.h"
#include "mkw/guest_addresses.h"
#include "mkw/guest_types.h"
#include "runtime_log.h"

#include <cstdint>

namespace front_end {
void ChangeSectionTo(CpuContext* ctx, uint32_t section); // menu_front_end.part.h
void HideGamePagesNow();                                  // menu_front_end.part.h
} // namespace front_end

namespace title_hand_off {
namespace {
constexpr uint32_t kSectionTitle = 0x3F;      // the title section from boot (opening, title, license select, main menu)
constexpr uint32_t kSectionMainMenu = 0x41;   // the main menu alone
constexpr uint32_t kPageTitle = 0x57;         // Pages::Title ("Press A"; also on top while the opening movie plays)
constexpr uint32_t kPageOpeningSkip = 0x59;   // A during the opening movie: the section starts again on the title
bool g_wasTitle = false; // the title page was on top at the last read
bool g_sent = false;     // the change to the main menu is asked for; the game's pages stay hidden till the section goes
uint32_t g_lastPage = 0xFFFFFFFFu;

// What the license select's button does to the section's settings (LicenseSelect::OnLicenseButtonClick), for the license in use:
// without the license's Mii there, Single Player's pick pages have none to make a model of.
constexpr uint32_t kPageLicenses = 0x65, kPageLicenseMiis = 4720;                     // Pages::LicenseSelect, its MiiGroup: one a license
constexpr uint32_t kParamsLicense = 1256, kParamsLicenseMii = 568, kMiiGroupMiis = 4; // SectionParams; MiiGroup's Mii pointers
void TakeLicense(CpuContext* ctx, uint32_t page) {
    const uint32_t save = Memory::Read32(MKW_ADDR(kSaveManagerInstance)), params = mkw::SectionParams::Get().Address();
    const int32_t license = mkw::IsGuestPointer(save) ? static_cast<int16_t>(Memory::Read16(save + 54)) : -1;
    const uint32_t miis = Memory::Read32(page + kPageLicenseMiis + kMiiGroupMiis);
    if (license < 0 || license > 3 || !mkw::IsGuestPointer(params) || !mkw::IsGuestPointer(miis) ||
        !mkw::IsGuestPointer(Memory::Read32(miis + static_cast<uint32_t>(license) * 4))) return; // (a new save: none yet)
    const CpuContext saved = *ctx;
    ctx->gpr[3] = params;
    MKW_GUEST_FUNC(805E40A8)(ctx); // SectionParams::ResetLicenseParams
    Memory::Write8(params + kParamsLicense, static_cast<uint8_t>(license));
    ctx->gpr[3] = params + kParamsLicenseMii, ctx->gpr[4] = page + kPageLicenseMiis, ctx->gpr[5] = static_cast<uint32_t>(license), ctx->gpr[6] = 0;
    MKW_GUEST_FUNC(805FAF34)(ctx); // MiiGroup::CopyMiiToOtherGroup
    *ctx = saved;
    RT_LOGF("title", "title hand-off: license %d%c", license + 1, 10);
}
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
        RT_LOGF("title", "title hand-off: A on the title (page 0x%02X next); the main menu (section 0x%02X) without the "
                         "license select%c", page, kSectionMainMenu, 10);
        if (page == kPageLicenses) TakeLicense(ctx, top);
        front_end::ChangeSectionTo(ctx, kSectionMainMenu);
        front_end::HideGamePagesNow();
        g_sent = true;
    }
    g_wasTitle = page == kPageTitle;
}
} // namespace title_hand_off
