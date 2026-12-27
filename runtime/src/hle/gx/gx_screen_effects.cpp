// gx_screen_effects.cpp - keeps full-screen race overlays covering the dynamic aspect canvas
#include <array>
#include <bit>
#include "gx_dynamic_aspect.h"
#include "gx_internal.h"
#include "guest_function_imports.h"

namespace {

// overlay quads start at (0, 0) and draw through position matrix 0
void StretchOverlayCanvas(bool matrixIsIdentity) {
    const auto mtx = MkwDynamicAspect::OverlayCanvasMatrix(g_projectionVector);
    if (matrixIsIdentity && mtx == std::array<float, 12>{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}) {
        return; // the projection already matches the canvas
    }
    GxWorker::Run([mtx] {
        GXLoadPosMtxImm(mtx.data(), GX_PNMTX0);
    });
}

// A race runs the filter setup for every screen of every frame, but draws only the filters with an opacity above 0.
bool AnyFilterDraws(uint32_t manager) {
    const uint32_t list = Memory::Read32(manager + 4);
    const auto count = static_cast<int32_t>(Memory::Read32(manager + 8));
    for (int32_t i = 0; i < count; ++i) {
        const uint32_t filter = Memory::Read32(list + 4u * static_cast<uint32_t>(i));
        if (std::bit_cast<float>(Memory::Read32(filter + 32)) > 0.0f) {
            return true;
        }
    }
    return false;
}

} // namespace

// course tint and credits bars draw right after this setup
extern "C" void FilterEffectMgr_SetupGX_8054daa4(CpuContext* ctx) {
    // The other caller, the credits, also draws its bars here, with or without a filter.
    const bool draws = ctx->lr != MKW_GADDR(8054D940) || AnyFilterDraws(ctx->gpr[3]);
    MKW_GUEST_NEXT(8054DAA4)(ctx);
    if (draws) {
        StretchOverlayCanvas(true); // the setup has just loaded identity
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8054DAA4, FilterEffectMgr_SetupGX_8054daa4, "FilterEffectMgr_SetupGX_8054daa4");

// only the lightning flash asks for the top-left canvas (mode 1)
extern "C" void GameScreen_SetOrtho_80565cb8(CpuContext* ctx) {
    const bool topLeftCanvas = ctx->gpr[4] == 1;
    MKW_GUEST_NEXT(80565CB8)(ctx);
    if (topLeftCanvas) {
        StretchOverlayCanvas(false);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80565CB8, GameScreen_SetOrtho_80565cb8, "GameScreen_SetOrtho_80565cb8");
