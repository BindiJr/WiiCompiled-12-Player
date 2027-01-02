// Part of eight_view_mode.cpp: a linked race's karts of the other game on their way to where they really are
// (race_link_ease.h, docs/8-player/130-rollback.md section 11). While a screen's view of the models is worked out
// (ScnRoot::CalcView; ShadowModelsMgr::Draw for screens 5 and up) the world matrices of such a kart's models, its body,
// wheels, driver and shadows, are moved, and put back right after: nothing else ever reads them moved.

namespace {
constexpr uint32_t kScnMdlWorldArray = 236; // nw4r::g3d::ScnMdlSimple: Mtx34*, one a bone
constexpr uint32_t kScnMdlMatrices = 258;   // u16, how many

struct EaseModel {
    uint32_t scn = 0, racer = 0;
};
std::vector<EaseModel> g_easeModels; // every model of every racer, this step
uint32_t g_easeStep = 0xFFFFFFFFu;
uint32_t g_easeShadows = 0;          // ShadowModelsMgr
std::vector<std::pair<uint32_t, uint32_t>> g_easeUndo;

void FindEaseModels() {
    g_easeModels.clear();
    const auto add = [](uint32_t director, uint32_t scn) {
        const uint32_t clip = mkw::ModelDirector(director).ClipPointer().Get();
        if (g_clipPool == 0 || clip < g_clipPool || (clip - g_clipPool) % mkw::ClipInfo::kSize != 0) return;
        const uint32_t racer = (clip - g_clipPool) / mkw::ClipInfo::kSize;
        if (racer < mkw::kRacerCount && ViewRingSize(scn) != 0) g_easeModels.push_back({scn, racer});
    };
    ForEachViewModel([&](uint32_t md, uint32_t, uint32_t scn) { add(md, scn); });
    for (const uint32_t at : {0x14u, 0x2Cu}) {
        if (!IsGuestPointer(g_easeShadows)) break;
        const uint32_t link = Memory::Read16(g_easeShadows + at + 10);
        uint32_t obj = Memory::Read32(g_easeShadows + at);
        for (uint32_t k = 0; IsGuestPointer(obj) && k < 512; ++k, obj = Memory::Read32(obj + link + 4)) {
            const uint32_t egg = Memory::Read32(obj + 0x10);
            const uint32_t scn = IsGuestPointer(egg) ? Memory::Read32(egg) : 0;
            if (IsGuestPointer(scn)) add(obj, scn);
        }
    }
    std::sort(g_easeModels.begin(), g_easeModels.end(), [](const EaseModel& a, const EaseModel& b) { return a.scn < b.scn; });
    g_easeModels.erase(std::unique(g_easeModels.begin(), g_easeModels.end(), [](const EaseModel& a, const EaseModel& b) { return a.scn == b.scn; }), g_easeModels.end());
}

void LinkEaseUndo() {
    for (auto it = g_easeUndo.rbegin(); it != g_easeUndo.rend(); ++it) Memory::Write32(it->first, it->second);
    g_easeUndo.clear();
}
// all: also models whose view this screen skips (the shadows, drawn by hand).
void LinkEaseApply(bool all) {
    std::array<race_link_ease::Place, mkw::kRacerCount> shifts;
    const uint32_t racers = g_state.active ? RaceLinkEased(shifts) : 0;
    if (racers == 0) return;
    const auto began = std::chrono::steady_clock::now();
    if (g_easeStep != RaceLinkEaseStep()) {
        g_easeStep = RaceLinkEaseStep();
        FindEaseModels();
    }
    for (const EaseModel& m : g_easeModels) {
        if ((racers >> m.racer & 1u) == 0 || (!all && (Memory::Read32(m.scn + kScnObjFlags) & kScnObjCalcViewOff) != 0)) continue;
        const auto move = [&](uint32_t at) {
            race_link_ease::Place p;
            for (uint32_t i = 0; i < 12; ++i) {
                g_easeUndo.emplace_back(at + i * 4, Memory::Read32(at + i * 4));
                p[i] = Memory::ReadFloat32(at + i * 4);
            }
            p = race_link_ease::Ease::Apply(shifts[m.racer], p);
            for (uint32_t i = 0; i < 12; ++i) Memory::WriteFloat32(at + i * 4, p[i]);
        };
        move(m.scn + kScnObjWorldMtx);
        const uint32_t array = Memory::Read32(m.scn + kScnMdlWorldArray), count = Memory::Read16(m.scn + kScnMdlMatrices);
        for (uint32_t k = 0; IsGuestPointer(array) && k < count; ++k) move(array + k * 48);
    }
    static uint64_t s_ns = 0, s_screens = 0, s_moved = 0;
    s_ns += static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - began).count());
    s_moved += g_easeUndo.size() / 12;
    if (++s_screens % 20000 == 1) {
        RT_LOGF("race-link", "easing: %zu models, %.1f matrices a screen, %.1f us a screen (%llu screens)%c", g_easeModels.size(), static_cast<double>(s_moved) / static_cast<double>(s_screens),
                static_cast<double>(s_ns) / 1000.0 / static_cast<double>(s_screens), static_cast<unsigned long long>(s_screens), 10);
    }
}
} // namespace
