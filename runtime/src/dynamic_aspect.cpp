#include "hle_stubs.h"
#include "memory.h"

#include <algorithm>
#include <atomic>
#include "abi_bridge.h"
#include "aurora_events.h"
#include "guest_abi/guest_region.h"
#include "guest_function_imports.h"
#include "runtime_log.h"
#include "hle/gx/gx_dynamic_aspect.h"

#include <dolphin/vi.h>

// Advanced by GXCopyDisp (gx_copy.cpp), defined in gx_utils.cpp. Declared here
// rather than via gx_internal.h, which is private to the GX HLE sources.
extern "C" int g_gxFrameCount;

namespace {

bool g_widescreen = true;
// The scene up now is a menu loaded in a window narrower than 16:9: set up as the game's own 4:3 (doc 113). Its 4:3
// background fills the height; the 16:9 one, widened downwards, stops short of the top and bottom.
bool g_menuIn43 = false;
float g_surfaceAspect = 0.0f;
uint32_t g_surfaceWidth = 0, g_surfaceHeight = 0;
bool SceneWidescreen() { return g_widescreen && !g_menuIn43; }
bool g_forceAspect = false;
std::atomic_bool g_requestedForceAspect{false};
bool g_policyDirty = false;
uint32_t g_lastEggWidth43 = 0;
uint32_t g_lastEggWidth169 = 0;
uint32_t g_screenShapes = 0; // how often the screens were laid out again for another window shape

// EGG::Screen's static canvas records (PAL). See gx_dynamic_aspect.h for the
// record layout and the anamorphic presentation model.
const uint32_t kEggScreenRecord43 = MKW_GADDR(802A3EE8);
const uint32_t kEggScreenRecord169 = MKW_GADDR(802A3EF4);
const uint32_t kEggActiveScreenPtr = MKW_GADDR(80386F14);

const uint32_t kEggScreenProjScaleX = MKW_GADDR(80386F20);
const uint32_t kEggScreenProjScaleY = MKW_GADDR(80386F24);

const uint32_t kEggScreenAspectHandler = MKW_GADDR(8023E53C);

const uint32_t kMkwUpdateAllScreens = MKW_GADDR(805653D0);
const uint32_t kMkwGfxDrawList = MKW_GADDR(809C1830);
const uint32_t kSystemManagerInstance = MKW_GADDR(80386000);
constexpr uint32_t kSystemManagerWidescreen = 0x58; // (SystemManager's init: 1 when SCGetAspectRatio says 16:9)

// The draw list is an nw4r::ut::List: +0x00 head, +0x04 tail, +0x08 u16 count,
// +0x0A u16 link offset, with next = *(node + linkOffset + 4) (List_GetNext,
// 0x800AF180).
constexpr uint32_t kMkwGfxDrawListLinkOffset = 0x0Au;

const uint32_t kMkwGfxOffscreenList = MKW_GADDR(809C183C);
constexpr uint32_t kMkwGfxOffscreenNodeScreenSlot = 0x10u;
constexpr uint32_t kEggScreenVTableOffset = 0x38u;
const uint32_t kEggScreenVTable = MKW_GADDR(802A3F0C);
const uint32_t kMkwScreenVTable = MKW_GADDR(808B4C20);
constexpr uint32_t kEggScreenFlagsOffset = 0x34u;
constexpr uint16_t kEggScreenFlagFramebufferCanvas = 0x0008u;
constexpr uint16_t kEggScreenFlagKeepFrustumScale = 0x0040u;
constexpr uint32_t kMkwGfxNodeScreenSlots[] = {0x10u, 0x28u, 0x2Cu};

bool IsEggScreen(uint32_t address) {
    if (address == 0 || (address & 3u) != 0 || !Memory::Contains(address, 0x40u)) {
        return false;
    }
    const uint32_t vtable = Memory::Read32(address + kEggScreenVTableOffset);
    return vtable == kMkwScreenVTable || vtable == kEggScreenVTable;
}

void KeepFrustumScale(uint32_t screen) {
    if (!IsEggScreen(screen)) {
        return;
    }
    const uint16_t flags = Memory::Read16(screen + kEggScreenFlagsOffset);
    if ((flags & kEggScreenFlagKeepFrustumScale) != 0) {
        return;
    }
    Memory::Write16(screen + kEggScreenFlagsOffset,
                    static_cast<uint16_t>(flags | kEggScreenFlagKeepFrustumScale));
}

void KeepFrustumScaleOnFramebufferCanvasScreen(uint32_t screen) {
    if (!IsEggScreen(screen) ||
        (Memory::Read16(screen + kEggScreenFlagsOffset) &
         kEggScreenFlagFramebufferCanvas) == 0) {
        return;
    }
    KeepFrustumScale(screen);
}

// Walk one gfx-node list. On the on-screen list only screens that have already
// declared themselves framebuffer-canvas (bit 3) may be bypassed. On the
// offscreen list every screen is offscreen by construction, so no predicate is
// needed - and none would work anyway, because bit 3 is only set inside the
// bake itself.
void SweepGfxNodeList(uint32_t list, bool offscreenList) {
    if (!Memory::Contains(list, 0x0Cu)) {
        return;
    }
    const uint32_t linkOffset = Memory::Read16(list + kMkwGfxDrawListLinkOffset);
    // The on-screen walk also reads the menu node's parked-screen slots at
    // +0x28/+0x2C, which sit past the link words on small nodes.
    const uint32_t nodeSpan =
        std::max(linkOffset + 8u, offscreenList ? 0u : kMkwGfxNodeScreenSlots[2] + 4u);
    uint32_t node = Memory::Read32(list);
    for (int guard = 0; node != 0 && guard < 64; ++guard) {
        if (!Memory::Contains(node, nodeSpan)) {
            break;
        }
        if (offscreenList) {
            KeepFrustumScale(Memory::Read32(node + kMkwGfxOffscreenNodeScreenSlot));
        } else {
            for (const uint32_t slot : kMkwGfxNodeScreenSlots) {
                KeepFrustumScaleOnFramebufferCanvasScreen(Memory::Read32(node + slot));
            }
        }
        node = Memory::Read32(node + linkOffset + 4u);
    }
}

// Vertical expansion rides EGG::Screen's global scale, which any screen without bit 6 imports
// at projection-build time. MKW's offscreen passes only set bit 3 (fixed-size framebuffer canvas,
// record 2), so without this bypass they'd inherit the expansion and render vertically squashed.
// Re-arms every scene transition since the offscreen renderer is a per-scene singleton.
void AssertOffscreenScreenBypass() {
    SweepGfxNodeList(kMkwGfxDrawList, /*offscreenList=*/false);
    SweepGfxNodeList(kMkwGfxOffscreenList, /*offscreenList=*/true);
}

void WriteEggScreenRecord(uint32_t recordAddr, uint32_t width) {
    Memory::Write16(recordAddr, static_cast<uint16_t>(width));
    Memory::Write16(recordAddr + 0x02u,
                    static_cast<uint16_t>(MkwDynamicAspect::kEggScreenHeight));
    Memory::WriteFloat32(recordAddr + 0x04u, MkwDynamicAspect::EggHorizontalScale(width));
    Memory::WriteFloat32(recordAddr + 0x08u, 1.0f);
}

void ApplyEggScreenRecords(uint32_t surfaceWidth, uint32_t surfaceHeight) {
    using namespace MkwDynamicAspect;
    g_surfaceWidth = surfaceWidth;
    g_surfaceHeight = surfaceHeight;
    g_surfaceAspect = surfaceHeight > 0 ? static_cast<float>(surfaceWidth) / static_cast<float>(surfaceHeight) : 0.0f;
    if (g_forceAspect) {
        surfaceWidth = g_widescreen ? 16u : 4u;
        surfaceHeight = g_widescreen ? 9u : 3u;
    }
    const float referenceAspect = SceneWidescreen() ? kPresentationAspect169 : kPresentationAspect43;
    const uint32_t width43 =
        EggRecordWidth(kEggRecordWidth43, surfaceWidth, surfaceHeight, referenceAspect);
    const uint32_t width169 =
        EggRecordWidth(kEggRecordWidth169, surfaceWidth, surfaceHeight);
    WriteEggScreenRecord(kEggScreenRecord43, width43);
    WriteEggScreenRecord(kEggScreenRecord169, width169);
    Memory::WriteFloat32(kEggScreenProjScaleX, 1.0f);
    Memory::WriteFloat32(kEggScreenProjScaleY,
                         VerticalExpansion(surfaceWidth, surfaceHeight, referenceAspect));
    AssertOffscreenScreenBypass();
    if (width43 == g_lastEggWidth43 && width169 == g_lastEggWidth169) {
        return;
    }
    g_lastEggWidth43 = width43;
    g_lastEggWidth169 = width169;
    ++g_screenShapes;
    CpuContext callbackCpu = GetPersistentCpuContext();
    if (Memory::Read32(kSystemManagerInstance) != 0 && Memory::Read32(kMkwGfxDrawList) != 0) {
        InvokeIndirectCpu(kMkwUpdateAllScreens, &callbackCpu);
        return;
    }
    if (Memory::Read32(kEggActiveScreenPtr) != 0) {
        InvokeIndirectCpu(kEggScreenAspectHandler, &callbackCpu);
    }
}

} // namespace


void AssertMkwOffscreenScreenBypass() {
    static int lastSweptFrame = -1;
    if (lastSweptFrame == g_gxFrameCount) {
        return;
    }
    lastSweptFrame = g_gxFrameCount;
    AssertOffscreenScreenBypass();
}

void UpdateMkwDynamicAspectSurface(uint32_t surfaceWidth, uint32_t surfaceHeight) {
    const bool requestedForceAspect = g_requestedForceAspect.load(std::memory_order_acquire);
    if (g_forceAspect != requestedForceAspect) {
        g_forceAspect = requestedForceAspect;
        g_policyDirty = true;
    }
    if (surfaceWidth == 0 || surfaceHeight == 0) {
        return;
    }
    if (g_policyDirty) {
        if (g_forceAspect && !g_widescreen) {
            AuroraSetViewportPolicy(AURORA_VIEWPORT_FIT);
            VILockAspectRatio(4, 3);
        } else {
            AuroraSetViewportPolicy(g_forceAspect ? AURORA_VIEWPORT_16_9 : AURORA_VIEWPORT_STRETCH);
            VIUnlockAspectRatio();
        }
        g_policyDirty = false;
    }
    ApplyEggScreenRecords(surfaceWidth, surfaceHeight);
}

// Black bars round the picture: it is 16:9 (or 4:3) whatever the window's shape.
bool MkwForceAspectOn() { return g_forceAspect; }

void SetMkwForceAspect(bool enabled) {
    g_requestedForceAspect.store(enabled, std::memory_order_release);
}

namespace {
// 16:9 / 4:3 chosen in the settings menu during play (-1 = no change). The game asks SCGetAspectRatio
// when it sets up a scene's screens, so the change is taken there, at the next menu or race load,
// never in the middle of a scene.
std::atomic_int g_requestedWidescreen{-1};
}

void SetMkwWidescreen(bool widescreen) {
    g_requestedWidescreen.store(widescreen ? 1 : 0, std::memory_order_release);
}

bool MkwWidescreenInUse() { return g_widescreen; }

// For a rollback (doc 130): the game lays its screens out once when the window's shape changes, so going back past that
// moment needs it done again. Changes with every such moment.
uint32_t MkwScreenShapes() { return g_screenShapes; }
void LayOutMkwScreensAgain() {
    if (Memory::Read32(kSystemManagerInstance) != 0 && Memory::Read32(kMkwGfxDrawList) != 0) {
        CpuContext callbackCpu = GetPersistentCpuContext();
        InvokeIndirectCpu(kMkwUpdateAllScreens, &callbackCpu);
    }
}

bool MkwWidescreenForSceneLoad() {
    const int requested = g_requestedWidescreen.exchange(-1, std::memory_order_acq_rel);
    if (requested >= 0 && (requested != 0) != g_widescreen) {
        g_widescreen = requested != 0;
        g_policyDirty = true;
        RT_LOG(RT_TAG_RUNTIME) << "aspect ratio " << (g_widescreen ? "16:9" : "4:3") << " from this load on (frame "
                               << g_gxFrameCount << ")" << std::endl;
    }
    return SceneWidescreen();
}

void RollbackSectionLoad(bool done); // race_rollback.part.h (MKW_ROLLBACK_TEST)
// SectionMgr::LoadSection: a menu's or a race's scene is about to be made (the old one gone). Menus in a window narrower
// than 16:9 take the 4:3 layout before their pages are built; anything else (every race) the layout it always had.
// (0x3F-0x43 the title and main menu, 0x45-0x5F the pages after them; 0x44 is the attract demo.) Kept for the whole
// scene: a window resized during it widens or narrows the shape it loaded with.
extern "C" void SectionMgr_LoadSection_80634fbc(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    const uint32_t next = Memory::Read32(mgr + 0x0Cu); // (the section being loaded; +4 is the one booted into)
    const bool menu = next >= 0x3Fu && next <= 0x5Fu && next != 0x44u;
    const bool in43 = menu && g_widescreen && !g_forceAspect && g_surfaceAspect > 0.0f && g_surfaceAspect < 1.76f;
    if (in43 != g_menuIn43) {
        g_menuIn43 = in43;
        g_lastEggWidth43 = 0; // (so the game sets its screens up again)
        // (The game's own flag, asked for once at boot: a menu's panes are 0.73 as wide with it, for a 16:9 picture.)
        if (const uint32_t system = Memory::Read32(kSystemManagerInstance); system != 0) {
            Memory::Write32(system + kSystemManagerWidescreen, in43 ? 0u : 1u);
        }
        ApplyEggScreenRecords(g_surfaceWidth, g_surfaceHeight);
        RT_LOG(RT_TAG_RUNTIME) << "section 0x" << std::hex << next << std::dec << (in43 ? ": the 4:3 menu layout" : ": the 16:9 layout")
                               << " (window " << g_surfaceAspect << ")" << std::endl;
    }
    RollbackSectionLoad(false);
    MKW_GUEST_NEXT(80634FBC)(ctx);
    RollbackSectionLoad(true);
}
REGISTER_NATIVE_WRAPPER_AS(0x80634FBC, SectionMgr_LoadSection_80634fbc, "SectionMgr_LoadSection_80634fbc");

void ConfigureMkwDynamicAspect(bool widescreen, bool forceAspect, uint32_t surfaceWidth, uint32_t surfaceHeight) {
    g_widescreen = widescreen;
    g_forceAspect = forceAspect;
    g_requestedForceAspect.store(forceAspect, std::memory_order_relaxed);
    g_policyDirty = true;
    g_dynamicAspectRatioEnabled = true;
    g_lastEggWidth43 = 0;
    g_lastEggWidth169 = 0;
    ApplyEggScreenRecords(surfaceWidth, surfaceHeight);
}
