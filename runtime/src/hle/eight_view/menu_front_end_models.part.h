// Part of eight_view_menu.cpp: our own front end's 3D models (docs/8-player/102-own-front-end-study.md section 8.8).
// Included once from eight_view_menu.cpp, after menu_front_end.part.h. Not a standalone header.
//
// MKW_FRONT_END_MODELS (with MKW_FRONT_END; on by default, 0 off): every player's driver on our Characters & Vehicles
// page, as the game's own pick pages show theirs. The game draws each menu model into a 256x256 texture of its own
// (RendererMenu::DrawModels: model i into the middle of the frame, copied into texture i); our page shows those
// copies (front_end_page.cpp, aurora's register_copy_texture). Players 1-4's are the game's 4 model slots, players
// 5-12's the fork's two model banks (menu_models.part.h), which make 8 more textures and draw models 4-11.
//
// Section 0x54's model renderer makes one model slot per local player the menus know of (Pages::ModelRenderer::
// OnInit: the count at SectionParams +292, kept at page +132 and given to MenuModelMgr::Init), and the banks are made
// only for a count of 4 with players 5-N registered (MenuModelMgr::Init's hook, InFiveToEightMenus). The menu scene
// loads the drivers' archives for the count it starts with, so the count is 4 from the move into our section on
// (SetNextSection, before the scene is made: a count raised later had MenuDriverModelMgr wait for archives never
// asked for), as it is after a race of 4 locals; while the renderer is made the players are the front end's (as the
// race start sets them, SetMenuState).
void* GuestToHostPtr(uint32_t addr, size_t len); // hle/gx (the EFB copies' destinations, as GXCopyTex gets them)
namespace front_end {
uint32_t ModelBuffer(uint32_t port, uint32_t* width, uint32_t* height); // below, as
bool PoseFits(uint32_t port, bool riding);
}

#include <optional>

namespace {
bool FrontEndModels() {
    static const bool s_on = [] {
        // On by default since Dec 20, 2026 (the user: "Merge, models on"); MKW_FRONT_END_MODELS=0 the faces only.
        const char* v = EnvSwitches::Get("MKW_FRONT_END_MODELS");
        return v == nullptr || *v == 0 || std::strcmp(v, "0") != 0;
    }();
    return s_on && FrontEndOn();
}

bool FrontEndModelsWanted() { return FrontEndModels() && CurrentSection() == kSectionMultiMenus; }

// MKW_FRONT_END_MODEL_COPIES (on by default, 0 off): a player whose character another player already shows gets a driver
// model of their own (menu_models.part.h, BuildModelCopy), so each spot shows its own pose.
bool FrontEndModelCopiesWanted() {
    static const bool s_on = EnvU("MKW_FRONT_END_MODEL_COPIES", 1) != 0;
    return s_on && FrontEndModels() && CurrentSection() == kSectionMultiMenus;
}
// How many players our section's models are made for: every seat, whoever raced last. The scene's heaps only take them as it
// starts, and people join later (Join between cups) or come back (after sudden death): made for the last race's players
// alone, whoever joined past them had flat pictures till the next race. The race's own count is set at its start (SetMenuState).
uint32_t FrontEndModelCopyPlayers() { return kMaxLocals; }
// The race is starting from our page (StartRace) and the page's scene still draws: its models stay as they are. Their seats
// may just have closed up, and the race loads its own karts from the menu racers.
bool FrontEndLeaving() { return FrontEndModels() && g_fe.leaving && CurrentSection() == kSectionMultiMenus; }

// The character asked for in each player's model (port p: model p), -1 none yet.
std::array<int32_t, kMaxLocals> g_feModel = FilledArray<int32_t, kMaxLocals>(-1);
// A Mii player's Mii in their model (g_mii's index), -1 none.
std::array<int32_t, kMaxLocals> g_feModelMii = FilledArray<int32_t, kMaxLocals>(-1);

// MKW_TEST_FRONT_END_MII_GAME=1 (a comparison, doc 104 section 9): player 1's Mii on the game's own Mii models for
// slot 0 (the game's rebuild after its Mii page, then SetPlayerCharacter), the others' on their own.
bool GameMiiModel(uint32_t p) {
    static const bool s_on = EnvU("MKW_TEST_FRONT_END_MII_GAME", 0) != 0;
    return s_on && p == 0;
}

// Player p's model's character: their card's, or on the Mii card their Mii's (size, sex, outfit) once it is in its slot
// and the chooser closed (-1 till then: the face shows). -1 for none.
int32_t ModelCharacter(uint32_t p) {
    if (p >= kMaxLocals || (g_fe.joined >> p & 1u) == 0) return -1;
    if (OnMiiCard(p)) {
        const MiiPick& m = g_mii[p];
        if (m.choosing || m.load || m.slot < 0 || m.index < 0 || MiiInSlot(static_cast<uint32_t>(m.slot)) == 0) return -1;
        return static_cast<int32_t>(PortCharacter(p));
    }
    const uint32_t character = kCards[g_fe.card[p] % kCards.size()].character;
    return character < kFirstMiiCharacter ? static_cast<int32_t>(character) : -1;
}

// The guest TextureHolder* of model i (the game's 4, then the banks' 8), or 0.
uint32_t FrontEndModelHolder(uint32_t i) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    if (!IsGuestPointer(mgr) || i >= kMaxLocals) return 0;
    const uint32_t textures = g_banks[0].mgr == mgr && IsGuestPointer(g_banks[0].textures) ? g_banks[0].textures
                              : i < kNativeLocals                                       ? Memory::Read32(mgr + 36)
                                                                                         : 0u;
    if (!IsGuestPointer(textures)) return 0;
    const uint32_t holder = Memory::Read32(textures + i * 4);
    return IsGuestPointer(holder) ? holder : 0u;
}

// MKW_TEST_FRONT_END_MODELS=2: every 300 frames on our page, each model's state (its slot shown, its texture, the
// EFB copies made into it since the last line: TextureHolder::CopyFromEFB's hook below).
std::array<uint32_t, kMaxLocals> g_feCopies{};
uint32_t g_feCopiesOther = 0;
void LogFrontEndModels(uint32_t mgr, uint32_t drivers) {
    static uint32_t s_frame = 0;
    if (EnvU("MKW_TEST_FRONT_END_MODELS", 0) != 2 || ++s_frame % 300 != 0) return;
    char line[600];
    int n = std::snprintf(line, sizeof(line), "front end: models: count %u flag %u, other copies %u;", Memory::Read8(mgr + 33),
                          Memory::Read8(mgr + 32), g_feCopiesOther);
    for (uint32_t p = 0; p < kMaxLocals && n > 0 && n < static_cast<int>(sizeof(line)) - 40; ++p) {
        const uint32_t holder = FrontEndModelHolder(p);
        const uint32_t shown = p < kNativeLocals ? Memory::Read8(drivers + 20 + 12 * p) : 0xFFu;
        n += std::snprintf(line + n, sizeof(line) - n, " %u:%02X/%08X/%u", p + 1, shown,
                           front_end::ModelBuffer(p, nullptr, nullptr), g_feCopies[p]);
    }
    RT_LOGF("eight-view", "%s%c", line, 10);
    g_feCopies.fill(0);
    g_feCopiesOther = 0;
}

// MenuDriverModelMgr::TogglePlayerModel(drivers, slot, true): the slot is drawn (and copied to its texture), as the
// game's DriverModelControl asks through Pages::ModelRenderer each frame.
void ShowDriverModel(CpuContext* ctx, uint32_t drivers, uint32_t slot) {
    ctx->gpr[3] = drivers;
    ctx->gpr[4] = slot;
    ctx->gpr[5] = 1;
    MKW_GUEST_FUNC(80830C3C)(ctx);
}

// Each player's kart, under their model from the vehicle step on (the game's vehicle select shows its model so):
// the character's 12 kart models loaded (players 1-4: Pages::ModelRenderer::LoadKartModelsByCharacter, once a slot
// until its latch +93 is cleared; players 5-12: LoadExtraKart into their bank's kart holder), the vehicle asked for once
// they are (MenuModelMgr::RequestKartModel, record +9 loaded), and the kart shown or hidden (MenuModelMgr's kart
// toggle, 0x8059E5BC, what Pages::ModelRenderer::RequestDriverModel calls with its last argument). Players 5-12's
// with their bank in (EightViewMenuModelsB), as menu_models.part.h asks for their picks' vehicles.
std::array<int32_t, kMaxLocals> g_feKartCharacter = FilledArray<int32_t, kMaxLocals>(-1);
std::array<int32_t, kMaxLocals> g_feKartVehicle = FilledArray<int32_t, kMaxLocals>(-1);
std::array<int8_t, kMaxLocals> g_feKartShown = FilledArray<int8_t, kMaxLocals>(-1);

// Each player's driver pose, as the game's pages set it (MenuDriverModel::SwitchState): 0 standing (the character step),
// 1 the character picked (standing still, its own animation), 2 on the kart choosing (MultiKartSelect's OnTextChange and OnBackPress, VehicleModelControl::
// OnUpdate once the kart is in), 3 on the kart picked (OnUpDownClick). On the kart (2 and 3) the driver rides its
// kart's animations and MenuKartModel::Update places the kart at the game's menu size and turns it (the turntable);
// standing, SwitchState hides the kart. 2 and 3 need the on-kart animations, which MenuKartModelMgr::Load prepares
// once the character's kart archive is in (driver model +16): until then the pose waits.
// (kPoseUnknown: the game may leave a driver riding, from its own pages or a race's way back, or put it so with a new
// character: set once whatever it is.)
constexpr uint8_t kPoseUnknown = 0xff;
// (Until Dec 29, 2026 1 was our standing too, so everyone looked picked from the start.)
constexpr uint8_t kStand = 0, kPicked = 1;
// A character just picked: how many frames they stay standing, in their picked pose, before the kart comes. Over at once
// when the player goes on (another vehicle, or theirs picked) or back.
constexpr uint32_t kPickedFrames = 40;
std::array<uint32_t, kMaxLocals> g_fePickedLeft{}, g_feStageWas{}, g_feSlotWas{};
void PickedStep() {
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        const uint32_t stage = g_fe.stage[p];
        if (g_fe.screen != 1 || stage != kStageVehicle) g_fePickedLeft[p] = 0;
        else if (g_feStageWas[p] == kStageCharacter) g_fePickedLeft[p] = kPickedFrames;
        else if (g_feSlotWas[p] != g_fe.slot[p]) g_fePickedLeft[p] = 0;
        else if (g_fePickedLeft[p] > 0 && g_feModel[p] >= 0) --g_fePickedLeft[p]; // (a Mii's from when its model is up)
        g_feStageWas[p] = stage;
        g_feSlotWas[p] = g_fe.slot[p];
    }
}
bool StandingNow(uint32_t p) { return g_fe.stage[p] == kStageCharacter || g_fePickedLeft[p] > 0; }
// How a driver sits on a vehicle (SwitchState, 2 and 3): 1 in a kart, 2 on a bike, 3 leaning on a sport bike. (The same number
// is the riding animation it plays.)
uint32_t RidingKind(uint32_t v) { return v < 18 ? 1u : v == 22 || v == 26 || v == 29 || v == 31 || v == 34 || v == 35 ? 3u : 2u; }
uint8_t StandingPose(uint32_t p) { return g_fe.stage[p] == kStageCharacter ? kStand : kPicked; }
// Each player's driver model as last posed (0 until then, or after a new character). The game keeps one driver model a
// character, not a player (MenuDriverModel::SetPlayerCharacter hands a slot the character's): two players on the same
// character share it, and its pose is whichever of them set it last. Our page shows the model for a player only while
// its real state (+8) fits their step (PoseFits), else their flat picture.
std::array<uint32_t, kMaxLocals> g_feModelPtr{};
std::array<uint8_t, kMaxLocals> g_fePose = FilledArray<uint8_t, kMaxLocals>(kPoseUnknown);
void FrontEndPoseLost(uint32_t model) { // (OffKartsBeforeLoad stood it up)
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        if (g_feModelPtr[p] == model) g_fePose[p] = kPoseUnknown;
    }
}
bool FrontEndPose(CpuContext* ctx, uint32_t p, uint32_t pose, uint32_t vehicle) {
    const bool extra = p >= kNativeLocals;
    const uint32_t s = extra ? (p - kNativeLocals) % kNativeLocals : p;
    std::optional<BankScope> bank;
    if (extra) {
        bank.emplace((p - kNativeLocals) / kNativeLocals);
        if (!BankReady() || Bank().in) return false;
        EightViewMenuModelsB(true); // (the bank's driver slots and kart records in: SwitchState toggles slot s's kart)
        if (!Bank().in) return false;
    }
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    const uint32_t model = IsGuestPointer(drivers) ? Memory::Read32(drivers + kDriverSlots + 12 * s + 8) : 0u;
    bool done = false;
    const uint32_t director = IsGuestPointer(model) ? Memory::Read32(model + 4) : 0u;
    if (IsGuestPointer(model)) g_feModelPtr[p] = model;
    if (IsGuestPointer(model) && (pose < 2 || Memory::Read32(model + 16) != 0)) {
        const CpuContext saved = *ctx;
        if (pose >= 2) Memory::Write32(model + 20, vehicle); // (as VehicleModelControl::OnUpdate does)
        // SwitchState does nothing when asked to stand in state 0, and a driver can be in it with its kart's riding
        // animations still on (the game's own pages leave them so): seated with no kart. From no state it stands.
        if (pose == kStand && Memory::Read32(model + 8) == kStand && IsGuestPointer(director) && Memory::Read32(director + 40) != Memory::Read32(model + 12)) {
            Memory::Write32(model + 8, 0xFFFFFFFFu);
        }
        ctx->gpr[3] = model;
        ctx->gpr[4] = s;
        ctx->gpr[5] = pose;
        MKW_GUEST_FUNC(8082FB78)(ctx); // MenuDriverModel::SwitchState
        *ctx = saved;
        done = Memory::Read32(model + 8) == pose;
    }
    if (extra) EightViewMenuModelsB(false);
    if (done) {
        RT_LOGF("eight-view", "front end: model %u: pose %u (model %08x, director %08x, anims %08x %08x)%c", p + 1, pose, model, director,
                IsGuestPointer(model) ? Memory::Read32(model + 12) : 0u, IsGuestPointer(model) ? Memory::Read32(model + 16) : 0u, 10);
    }
    return done;
}

void FrontEndKartsStep(CpuContext* ctx, uint32_t mgr) {
    const uint32_t karts = Memory::Read32(mgr + 24);
    const uint32_t page = ModelRendererPage();
    if (!IsGuestPointer(karts) || page == 0) return;
    const CpuContext saved = *ctx;
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        const int32_t modelCharacter = ModelCharacter(p);
        if (modelCharacter < 0 || g_feModel[p] != modelCharacter ||
            (modelCharacter >= static_cast<int32_t>(kFirstMiiCharacter) && !HasModelCopy(p) && !GameMiiModel(p))) {
            continue;
        }
        const uint32_t character = static_cast<uint32_t>(modelCharacter);
        const uint32_t vehicle = PortVehicle(p);
        const bool want = !StandingNow(p);
        const uint8_t stand = StandingPose(p);
        const bool extra = p >= kNativeLocals;
        const uint32_t s = extra ? (p - kNativeLocals) % kNativeLocals : p;
        std::optional<BankScope> bank;
        if (extra) {
            bank.emplace((p - kNativeLocals) / kNativeLocals);
            if (!BankReady() || Bank().in || !Bank().karts || s >= BankPlayers()) continue;
        } else if (p >= Memory::Read8(mgr + 33)) {
            continue;
        }
        if (g_feKartCharacter[p] != static_cast<int32_t>(character)) {
            bool asked = false;
            if (extra) {
                asked = LoadExtraKart(ctx, s, character);
                asked = asked || Bank().kartCharacter[s] == static_cast<int32_t>(character);
            } else {
                Memory::Write8(page + 88 + 12 * s + 93, 0); // (the slot's latch: a new character's karts)
                ctx->gpr[3] = page;
                ctx->gpr[4] = s;
                ctx->gpr[5] = character;
                MKW_GUEST_FUNC(805F570C)(ctx); // Pages::ModelRenderer::LoadKartModelsByCharacter
                asked = true;
            }
            *ctx = saved;
            if (!asked) continue;
            g_feKartCharacter[p] = static_cast<int32_t>(character);
            g_feKartVehicle[p] = -1;
            g_feKartShown[p] = -1;
            RT_LOGF("eight-view", "front end: kart %u: character %u's karts asked for%c", p + 1, character, 10);
        }
        const uint8_t loaded = extra ? Bank().kart[s * 16 + 9] : Memory::Read8(karts + 8 + 16 * s + 9);
        if (loaded == 0) {
            // (No kart yet: a player still on the character step stands all the same.)
            if (!want && g_fePose[p] != stand) {
                bank.reset();
                if (FrontEndPose(ctx, p, stand, 0)) g_fePose[p] = stand;
            }
            continue;
        }
        const bool ask = g_feKartVehicle[p] != static_cast<int32_t>(vehicle);
        const bool show = g_feKartShown[p] != (want ? 1 : 0);
        // (Picked: 3 from 2 only, as the game's page goes; from standing, 2 first.)
        const uint8_t pose = !want ? stand : g_fe.stage[p] >= 2 && (g_fePose[p] == 2 || g_fePose[p] == 3) ? 3u : 2u;
        if (!ask && !show) {
            bank.reset();
            if (g_fePose[p] != pose && FrontEndPose(ctx, p, pose, vehicle)) g_fePose[p] = pose;
            continue;
        }
        if (extra) EightViewMenuModelsB(true);
        if (ask) {
            ctx->gpr[3] = mgr;
            ctx->gpr[4] = s;
            ctx->gpr[5] = vehicle;
            MKW_GUEST_FUNC(8059E580)(ctx); // MenuModelMgr::RequestKartModel
            *ctx = saved;
            g_feKartVehicle[p] = static_cast<int32_t>(vehicle);
        }
        ctx->gpr[3] = mgr;
        ctx->gpr[4] = s;
        ctx->gpr[5] = want ? 1u : 0u;
        MKW_GUEST_FUNC(8059E5BC)(ctx); // MenuModelMgr's kart toggle
        *ctx = saved;
        if (extra) EightViewMenuModelsB(false);
        if (show) {
            RT_LOGF("eight-view", "front end: kart %u: vehicle %u %s%c", p + 1, vehicle, want ? "shown" : "hidden", 10);
        }
        g_feKartShown[p] = want ? 1 : 0;
        bank.reset();
        // (Another vehicle: posed again, as VehicleModelControl::OnUpdate does. From a kart on to a bike the driver kept the
        // kart's riding animation, sitting through the bike, until Dec 29, 2026. The same kind: SwitchState changes nothing.)
        const bool again = ask && want;
        if (g_fePose[p] != pose || again) {
            if (FrontEndPose(ctx, p, pose, vehicle)) g_fePose[p] = pose;
            else if (again) g_fePose[p] = kPoseUnknown;
        }
    }
}

// Player p's driver slot (players 5-12's in their bank, kept here while it is out) on `model`.
void SetSlotModel(uint32_t p, uint32_t model) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    if (!IsGuestPointer(drivers)) return;
    if (p < kNativeLocals) {
        Memory::Write32(drivers + kDriverSlots + 12 * p + 8, model);
        return;
    }
    const BankScope bank((p - kNativeLocals) / kNativeLocals);
    const uint32_t s = (p - kNativeLocals) % kNativeLocals;
    if (Bank().in) {
        Memory::Write32(drivers + kDriverSlots + 12 * s + 8, model);
    } else {
        PutBE32(Bank().driver.data() + 12 * s + 8, model);
    }
}

// The model player p's driver slot points at (0 none).
uint32_t SlotModel(uint32_t p) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    if (!IsGuestPointer(drivers)) return 0;
    if (p < kNativeLocals) return Memory::Read32(drivers + kDriverSlots + 12 * p + 8);
    const BankScope bank((p - kNativeLocals) / kNativeLocals);
    const uint32_t s = (p - kNativeLocals) % kNativeLocals;
    return Bank().in ? Memory::Read32(drivers + kDriverSlots + 12 * s + 8) : GetBE32(Bank().driver.data() + 12 * s + 8);
}

// Player p's kart archive asked for again: MenuKartModelMgr::Load then prepares the on-kart animations through the
// slot's (new) model.
void ReloadPlayerKarts(uint32_t p) {
    g_feKartCharacter[p] = -1;
    g_fePose[p] = kPoseUnknown;
    if (p >= kNativeLocals) {
        const BankScope bank((p - kNativeLocals) / kNativeLocals);
        Bank().kartCharacter[(p - kNativeLocals) % kNativeLocals] = -1;
    }
}

// Player p now on `character` (the slot on the character's model, SetPlayerCharacter): a model of their own when another
// player shows that model already; else theirs, if they had one, goes. A Mii (`mii`): always their own.
void FrontEndModelCopy(CpuContext* ctx, uint32_t p, uint32_t character, uint32_t mii = 0) {
    if (mii != 0) {
        const uint32_t model = BuildModelCopy(ctx, p, character, mii);
        if (model == 0) return;
        SetSlotModel(p, model);
        ReloadPlayerKarts(p);
        return;
    }
    bool others = false;
    for (uint32_t q = 0; q < kMaxLocals; ++q) {
        others = others || (q != p && (g_fe.joined >> q & 1u) != 0 && g_feModel[q] == static_cast<int32_t>(character) && !HasModelCopy(q));
    }
    if (!others) {
        if (HasModelCopy(p)) {
            DropModelCopy(ctx, p, true);
            RT_LOGF("eight-view", "front end: model %u: own model let go of (character %u on its own)%c", p + 1, character, 10);
        }
        return;
    }
    const uint32_t model = BuildModelCopy(ctx, p, character); // (the old one freed first)
    if (model == 0) return;
    SetSlotModel(p, model);
    ReloadPlayerKarts(p);
}

// Player p off a character another player is on too: the model they shared (one a character) may ride on animations
// from p's kart archive (MenuKartModelMgr::Load prepares +16 from whichever slot loaded that character last), which p's
// next character's archive replaces. So, as DetachExtraDriverAnims does for a slot's own driver: the model back on its
// own transformator, +16 cleared (SwitchState skips a 0), and each other player's kart archive loaded again, whose Load
// prepares +16 from their own; their pose set again once it is (till then their picture: PoseFits).
void LeaveSharedModel(CpuContext* ctx, uint32_t p) {
    const int32_t character = g_feModel[p];
    if (character < 0 || HasModelCopy(p)) return; // (p's own model: no one else rides it)
    bool shared = false;
    for (uint32_t q = 0; q < kMaxLocals; ++q) {
        if (q == p || (g_fe.joined >> q & 1u) == 0 || g_feModel[q] != character || HasModelCopy(q)) continue;
        shared = true;
        g_feKartCharacter[q] = -1;
        g_fePose[q] = kPoseUnknown;
        if (q >= kNativeLocals) {
            const BankScope bank((q - kNativeLocals) / kNativeLocals);
            Bank().kartCharacter[(q - kNativeLocals) % kNativeLocals] = -1;
        }
    }
    const uint32_t model = g_feModelPtr[p];
    if (!shared || !IsGuestPointer(model) || Memory::Read32(model + 16) == 0) return;
    DriverOffKartAnims(ctx, model);
    RT_LOGF("eight-view", "front end: model %u: off character %d, shared: its kart animations cleared%c", p + 1, character, 10);
}

// Player p's driver slot's character (players 5-12's in their bank), as SetSlotModel its model.
void SetSlotCharacter(uint32_t p, uint32_t character) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    if (!IsGuestPointer(drivers)) return;
    if (p < kNativeLocals) {
        Memory::Write32(drivers + kDriverSlots + 12 * p, character);
        return;
    }
    const BankScope bank((p - kNativeLocals) / kNativeLocals);
    const uint32_t s = (p - kNativeLocals) % kNativeLocals;
    if (Bank().in) {
        Memory::Write32(drivers + kDriverSlots + 12 * s, character);
    } else {
        PutBE32(Bank().driver.data() + 12 * s, character);
    }
}
// Player p's slot drawn (TogglePlayerModel), players 5-12's with their bank's slots in.
void ShowPlayerSlot(CpuContext* ctx, uint32_t p) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    if (!IsGuestPointer(drivers)) return;
    if (p < kNativeLocals) {
        ShowDriverModel(ctx, drivers, p);
        return;
    }
    const BankScope bank((p - kNativeLocals) / kNativeLocals);
    if (!BankReady() || Bank().in) return;
    SwapDriverSlots();
    ShowDriverModel(ctx, drivers, (p - kNativeLocals) % kNativeLocals);
    SwapDriverSlots();
}
// A Mii player's own model gone (choosing another, or a new Mii): their slot back on a character model of the game's
// (Mario's, entry 0, standing in till their next build: the page shows their face meanwhile), the model freed.
// Nothing of theirs is left to stand up: their pose is kStand from here. (Unknown, the next character's "off the kart
// first" stood up the stand-in, the model whoever is Mario rides: that player fell back to the flat picture, the face on
// the vehicle's, till their next step. Doc 40 row 4z++, part 3.)
void DropMiiModel(CpuContext* ctx, uint32_t p) {
    const bool own = HasModelCopy(p);
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    const uint32_t array = IsGuestPointer(drivers) ? Memory::Read32(drivers + 4) : 0u;
    if (HasModelCopy(p) && IsGuestPointer(array)) {
        SetSlotModel(p, array);
        SetSlotCharacter(p, 0);
    }
    if (HasModelCopy(p)) DropModelCopy(ctx, p, true);
    if (g_feModelMii[p] >= 0) RT_LOGF("eight-view", "front end: model %u: Mii model let go of%c", p + 1, 10);
    g_feModel[p] = -1;
    g_feModelMii[p] = -1;
    g_fePose[p] = kPoseUnknown;
    g_feModelPtr[p] = 0;
    ReloadPlayerKarts(p);
    if (own) g_fePose[p] = kStand;
}

#include "menu_front_end_night_test.part.h"

// Test switch MKW_TEST_FRONT_END_SETS=<n> (with MKW_TEST_FRONT_END and MKW_TEST_FRONT_END_BACK=end): the test plays on
// after its first race, through the page's own presses: everyone votes on Courses / Arenas, and at a cup's end player 1
// goes on: with more than two cups B after the first (to Join, Go, everyone picks: TVs, character, vehicle, drift, teams),
// else Next cup; after the n-th End the night, its question answered. With MKW_CAPTURE_DIR a
// picture of each return (fe-return-NN).
// Test switch MKW_TEST_LEAVE=<player> (with the sets test, two sets or more): that player leaves at Join before the second;
// two of them as 100 * one + the other (307: players 3 and 7; with MKW_TEST_NIGHT_LEVEL=68 and three sets a tied night).
// 20 + N there: people join until N are in (28: up to 8; 3203: player 3 leaves, then up to 12), with a picture of
// Characters & Vehicles before anyone picks (fe-late-join-NN).
// hop,...: between two races (menu_front_end_hop.part.h HopTest).
// Test switch MKW_TEST_CUP_RULES=1 (with the sets test, two races a cup): after the first race Join instead of the standings,
// as after a Quit; there Races, the twist and Mode are changed and put back by player 1's presses, a picture of each
// (fe-cup-rules-N), then Go: the cup must go on. Returns true while it runs.
bool CupRulesTest() {
    static const bool s_on = EnvU("MKW_TEST_CUP_RULES", 0) != 0;
    static uint32_t s_from = 0;
    static bool s_done = false;
    const uint32_t f = g_fe.pageFrames, me = Picker();
    if (!s_on || s_done || g_fe.testStart == 0 || g_fe.visits != 2 || f < 60) return false;
    if (s_from == 0) s_from = f;
    const uint32_t at = f - s_from, step = at / 60;
    const auto press = [&](uint32_t row, uint16_t button) {
        g_fe.focus = row;
        (void)LobbyPress(me, button);
    };
    if (at % 60 == 0) {
        if (step == 0) BackFromRace(false), g_fe.screen = kScreenLobby, PointerPlace(me, front_end::kPointGo);
        else if (step == 1) OpenRules(me), press(kRowRaces, PAD_BUTTON_RIGHT);
        else if (step == 2) (void)LobbyPress(me, PAD_BUTTON_B);
        else if (step == 3) OpenRules(me), press(kRowRaces, PAD_BUTTON_LEFT), press(kRowTwist, PAD_BUTTON_RIGHT);
        else if (step == 4) press(kRowMode, PAD_BUTTON_RIGHT);
        else if (step == 5) press(kRowMode, PAD_BUTTON_LEFT), (void)LobbyPress(me, PAD_BUTTON_B), PointerPlace(me, front_end::kPointGo);
        else s_done = true;
    } else if (at % 60 == 45) {
        static constexpr const char* kSays[3] = {"goes on", "starts over", "goes on, the twist from the next"};
        RT_LOGF("eight-view", "front end: test: rules step %u: the cup %s%c", step, kSays[RulesChange()], 10);
        const std::string name = "fe-cup-rules-" + std::to_string(step);
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(name.c_str());
    }
    return !s_done;
}
// Test switch MKW_TEST_CARD_PAGES=1 (2: a guest among them; 3: up to 12, the table's; 4: players 1, 10, 11 and 12): with everyone's picks in, the cards of 2 to 4 players in one state after
// another from made-up results, no races run, a picture of each (cards-1 ...): the standings early and late in a cup, a long
// cup, level, Cup is over, the night's end.
bool CardPagesTest() {
    static const uint32_t s_on = EnvU("MKW_TEST_CARD_PAGES", 0);
    static uint32_t s_frame = 0;
    if (s_on == 0 || g_fe.testStart == 0 || g_fe.visits != 1 || (s_frame == 0 && g_fe.screen != kScreenCourses)) return false;
    struct State {
        int length, races, cups; // (cups: won before this one)
        bool level, over, end;
        bool sudden = false; // (its leaders have raced in sudden death)
    };
    static constexpr State kStates[] = {{4, 1, 0, false, false, false}, {4, 3, 0, false, false, false}, {8, 7, 0, false, false, false}, {2, 1, 0, true, false, false},
                                        {4, 4, 0, false, true, false},  {8, 8, 0, false, true, false},  {16, 12, 0, false, false, false}, {2, 2, 1, true, true, true},
                                        {4, 4, 0, false, true, true},   {4, 4, 2, false, true, true},   {4, 4, 3, false, true, true},     {4, 4, 4, false, true, true},
                                        {4, 4, 7, false, true, true},   {4, 4, 8, false, true, true},   {4, 4, 11, false, true, true},   {4, 4, 19, false, true, true},    {4, 4, 4, false, true, true, true}};
    constexpr uint32_t kStay = 220;
    const uint32_t at = s_frame / kStay, in = s_frame % kStay;
    if (at >= std::size(kStates)) return true;
    ++s_frame;
    if (in == 0) {
        static constexpr const char* kNames[12] = {"Alex", "Morgan", "WWWWWWWWWW", "Sam", "Robin", "Charlie", "Jamie", "Taylor", "Casey", "Riley", "Quinn", "Drew"};
        static constexpr int kPoints[12] = {15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1, 0}, kShift[12] = {0, 1, 0, 2, 1, 0, 3, 0, 2, 1, 0, 0}, kLight[4] = {0, 9, 10, 11}, kCourses[8] = {8, 0x12, 0, 0x1D, 9, 0x0D, 0x12, 0x19};
        const State& s = kStates[at];
        const uint32_t n = std::min(JoinedCount(), s_on == 3 ? 12u : 4u);
        {
            const std::lock_guard<std::mutex> lock(g_nightMutex);
            g_night = {};
            const auto port = [&](uint32_t p) { return s_on == 4 ? static_cast<uint32_t>(kLight[p]) : p; };
            std::array<uint32_t, 12> id{};
            for (uint32_t p = 0; p < n; ++p) id[p] = g_night.Enter(0, s_on == 2 && p == n - 1 ? "" : kNames[p], port(p), g_fe.card[port(p)]);
            for (int c = 0; c <= s.cups; ++c) {
                g_night.Start(s.length, false, false, true);
                for (int r = 0; r < (c == s.cups ? s.races : s.length); ++r) {
                    std::vector<cup_score::Result> results;
                    for (uint32_t p = 0; p < n; ++p) {
                        const uint32_t from = (p + static_cast<uint32_t>(kShift[c % 12])) % n, place = r % 4 == 1 ? n - 1 - from : r % 4 == 3 && n > 2 ? (from + 1) % n : from;
                        cup_score::Result x{id[p], static_cast<int>(place) + 1, s.level ? 12 : kPoints[place], s.level ? 2 : static_cast<int>((from + static_cast<uint32_t>(r) * 2) % 6)};
                        if (s_on != 2 || p != n - 1) x.vr = 5130 - static_cast<int>(place) * 97, x.vrChange = 130 - static_cast<int>(place) * 97, x.vrMoved = true;
                        results.push_back(x);
                    }
                    g_night.Record(results, kCourses[r % 8]);
                }
            }
            if (s.end) {
                g_night.EndNightNow({id.begin(), id.begin() + n});
                if (const std::vector<uint32_t> raced = g_night.SuddenDeath(); s.sudden && !raced.empty()) {
                    std::vector<cup_score::Result> results;
                    for (const uint32_t r : raced) results.push_back({r, static_cast<int>(results.size()) + 1, 0, 0, 0});
                    g_night.RecordSudden(results);
                } else g_night.EndAsTie();
            }
        }
        ToCupScreen(s.over ? kScreenCupOver : kScreenStandings);
        if (g_cup.night >= 0) g_cup.night = -cup_night::kDone; // (its first half: MKW_TEST_CUP_NIGHT has the second)
    } else if (in == kStay - 20) {
        const std::string name = "cards-" + std::to_string(at + 1);
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(name.c_str());
        if (at + 1 == std::size(kStates)) RT_LOGF("eight-view", "front end: test: the card pages are done%c", 10);
    }
    return true;
}
// Test switch MKW_TEST_CUP_NIGHT=1: Cup is over's second half (cup_night.h) from made-up results, no races run, in one case
// after another, a picture at each of its steps (night-<case>-<step>), the last with player 1's A in the middle of it. 2: every
// frame that moves of the cases in MKW_TEST_CUP_NIGHT_CASES (bits; all by default) as a picture (night-<case>-f<frame>), for a recording.
bool CupNightTest() {
    static const uint32_t s_on = EnvU("MKW_TEST_CUP_NIGHT", 0), s_cases = EnvU("MKW_TEST_CUP_NIGHT_CASES", ~0u);
    static uint32_t s_frame = 0, s_case = 0;
    static bool s_begun = false;
    if (s_on == 0 || g_fe.testStart == 0 || g_fe.visits != 1 || (!s_begun && g_fe.screen != kScreenCourses)) return false;
    s_begun = true;
    struct Case {
        const char* name;
        const char* winners; // (each cup's: a letter a player, r and b the teams, = both)
    };
    // (the winner far down the night's rows; the first cup; a team's; both teams'; the tally; 2nd of the night; the red team's; A)
    static constexpr Case kCases[] = {{"low", "AABCH"}, {"first", "C"}, {"team", "Ab"}, {"level", "A="}, {"tally", "ABACDAEABC"}, {"mid", "AABCC"}, {"red", "Br"}, {"press", "ABA"}};
    while (s_case < std::size(kCases) && (s_cases >> s_case & 1u) == 0) ++s_case;
    if (s_case >= std::size(kCases) || g_fe.waitPort >= 0) return true; // (the reconnect window: the page's time stands still)
    const Case& c = kCases[s_case];
    const uint32_t f = s_frame++, n = std::min(JoinedCount(), 12u);
    if (f == 0) {
        static constexpr const char* kNames[12] = {"Alex", "Morgan", "Jo", "Sam", "Robin", "Charlie", "Jamie", "Taylor", "Casey", "Riley", "Quinn", "Drew"};
        static constexpr int kPoints[12] = {15, 12, 10, 8, 7, 6, 5, 4, 3, 2, 1, 0};
        {
            const std::lock_guard<std::mutex> lock(g_nightMutex);
            g_night = {};
            std::array<uint32_t, 12> id{};
            for (uint32_t p = 0; p < n; ++p) id[p] = g_night.Enter(0, kNames[p], p, g_fe.card[p]);
            for (const char* w = c.winners; *w != 0; ++w) {
                const bool teams = *w == 'r' || *w == 'b' || *w == '=';
                g_night.Start(4, teams, false, !teams);
                for (int r = 0; r < 4; ++r) {
                    std::vector<cup_score::Result> results;
                    for (uint32_t p = 0; p < n; ++p) {
                        const uint32_t first = teams ? 0u : static_cast<uint32_t>(*w - 'A') % n, place = p == first ? 0u : p < first ? p + 1 : p;
                        cup_score::Result x{id[p], static_cast<int>(place) + 1, *w == '=' ? 5 : teams ? ((p % 2 == 1) == (*w == 'b') ? 12 : 4) : kPoints[place], 0};
                        x.team = static_cast<int>(p % 2);
                        results.push_back(x);
                    }
                    g_night.Record(results, 8 + r);
                }
            }
        }
        g_cup.pick = 0;
        ToCupScreen(kScreenCupOver);
    }
    const cup_night::Reveal reveal = cup_night::RevealOf(g_night);
    const int at = g_cup.night, landed = reveal.Landed();
    const auto picture = [&](const std::string& what) {
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(("night-" + std::string(c.name) + "-" + what).c_str());
    };
    const bool press = s_case + 1 == std::size(kCases);
    if (s_on == 2) {
        char name[16];
        std::snprintf(name, sizeof(name), "f%04u", f);
        if (at > cup_night::kStill - 60 && at < cup_night::kDone && f < 440) picture(name);
    } else {
        const std::pair<int, const char*> kSteps[] = {{100, "1-cup"}, {cup_night::kStill + 8, "2-out"}, {cup_night::kIn + 12, "3-in"}, {cup_night::kFirst - 5, "4-still"},
                                                      {cup_night::kFirst + 1, "5-first"}, {landed - 3, "6-last"}, {landed + 2, "7-lands"}, {landed + 8, "8-light"}, {reveal.Last() + 2, "8-top"}};
        for (const auto& [when, what] : kSteps) {
            if (at == when && f > 1) picture(what);
        }
        if (f == 440) picture("9-done");
    }
    if (press && at == cup_night::kFirst + 1) {
        CupPagePress(Picker(), PAD_BUTTON_A);
        const bool stays = g_cup.night == cup_night::kDone && g_fe.screen == kScreenCupOver && !PageChanging() && !CupNightRuns();
        RT_LOGF("eight-view", "front end: test: A in the middle of it: %s%c", stays ? "finished, the page stays" : "WRONG", 10);
    }
    if (f >= 450) {
        if (press) {
            CupPagePress(Picker(), PAD_BUTTON_A);
            RT_LOGF("eight-view", "front end: test: the next A: %s%c", PageChanging() ? "on to the next cup" : "WRONG", 10);
        }
        ++s_case;
        while (s_case < std::size(kCases) && (s_cases >> s_case & 1u) == 0) ++s_case;
        if (s_case >= std::size(kCases)) RT_LOGF("eight-view", "front end: test: the cups' nights are done%c", 10);
        s_frame = 0;
    }
    return true;
}
// Test switch MKW_TEST_FRONT_END_MODELS=7 (with MKW_TEST_FRONT_END and MKW_TEST_FRONT_END_HOLD=900; check FEMODELS12): everyone through
// Characters & Vehicles together: on a card, A, on a kart, B, A again, six vehicles on to a bike, back to the kart, done. At each
// (=7CC: three on each of the four cards from CC.) At each
// step every shown model's animation is compared with what its step and vehicle need, and with MKW_CAPTURE_DIR a picture (poses-*).
bool PosesTest() {
    static const uint32_t s_mode = EnvU("MKW_TEST_FRONT_END_MODELS", 0);
    static const bool s_on = s_mode == 7 || (s_mode >= 700 && s_mode < 724);
    static uint32_t s_frame = 0;
    if (!s_on || g_fe.testStart == 0 || g_fe.visits != 1 || g_fe.screen != 1 || g_fe.testCharsAt == 0) return false;
    // (The wide ones, a few small ones, two on one character, three on Toadette, whose hair is a model of its own.)
    static constexpr std::array<uint32_t, 12> kWho = {3, 6, 19, 16, 9, 22, 13, 21, 11, 3, 13, 13};
    static constexpr const char* kSteps[] = {"1-hover", "2-picked", "3-kart", "4-back", "5-bike", "6-kart", "7-done"};
    static constexpr uint32_t kAt[] = {150, 170, 280, 330, 480, 560, 620};
    const uint32_t f = s_frame++;
    const auto each = [&](const auto& what) {
        for (uint32_t p = 0; p < kMaxLocals; ++p) {
            if ((g_fe.joined >> p & 1u) != 0) what(p);
        }
    };
    const auto press = [&](uint16_t button) { each([&](uint32_t p) { CharsStep(p, button); }); };
    if (f == 0) {
        each([&](uint32_t p) {
            for (uint32_t c = 0; c < 24; ++c) {
                if (kCards[c].character == kWho[p]) g_fe.card[p] = c;
            }
            if (s_mode >= 700) g_fe.card[p] = (s_mode - 700 + p / 3) % 24;
            g_fe.stage[p] = kStageCharacter;
            g_fe.slot[p] = p % 6;
        });
    }
    if (f == 160 || f == 350 || f == 580 || f == 590) press(PAD_BUTTON_A);
    if (f == 300) press(PAD_BUTTON_B);
    if (f >= 400 && f < 424 && f % 4 == 0) each([](uint32_t p) { StepVehicle(p, 1); });
    if (f >= 500 && f < 524 && f % 4 == 0) each([](uint32_t p) { StepVehicle(p, -1); });
    for (size_t k = 0; k < std::size(kAt); ++k) {
        if (f != kAt[k]) continue;
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed((std::string("poses-") + kSteps[k]).c_str());
        std::string line;
        uint32_t wrong = 0;
        each([&](uint32_t p) {
            const uint32_t model = g_feModelPtr[p], director = IsGuestPointer(model) ? Memory::Read32(model + 4) : 0u;
            const uint32_t playing = IsGuestPointer(director) ? Memory::Read32(director + 40) : 0u;
            const uint32_t parts = IsGuestPointer(playing) ? Memory::Read32(playing + 36) : 0u, first = IsGuestPointer(parts) ? Memory::Read32(parts) : 0u;
            const bool riding = k != 0 && k != 1 && k != 3;
            const uint32_t v = PortVehicle(p);
            // (Standing 0, picked 3; on a kart 1, a bike 2, a sport bike 3: MenuDriverModel::SwitchState.)
            const uint32_t want = k == 1 ? 3u : !riding ? 0u : RidingKind(v);
            const uint32_t now = IsGuestPointer(first) ? Memory::Read16(first + 8) : 99u;
            const bool fits = front_end::PoseFits(p, riding);
            const bool ok = fits && now == want;
            wrong += ok ? 0u : 1u;
            line += " P" + std::to_string(p + 1) + (fits ? ":" : ":flat ") + std::to_string(now) + (ok ? "" : " WRONG (needs " + std::to_string(want) + ")");
        });
        RT_LOGF("eight-view", "front end: test: poses %s:%s; %u wrong%c", kSteps[k], line.c_str(), wrong, 10);
    }
    if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr && f > 160 && f < 220 && f % 8 == 0) FrameCaptureNamed(("poses-a" + std::to_string(f - 160)).c_str());
    return true;
}
void FrontEndSetsTest() {
    // N sets as the rules have them, or NRR: N sets of 1 << RR races (201: two sets of 2; 103: one of 8).
    static const uint32_t s_value = EnvU("MKW_TEST_FRONT_END_SETS", 0), s_sets = s_value >= 100 ? s_value / 100 : s_value;
    if (CupRulesTest()) return;
    if (s_value >= 100 && g_fe.testStart > 0) g_fe.races = s_value % 100 % static_cast<uint32_t>(kRaceCounts.size());
    if (s_sets == 0 || g_fe.testStart == 0 || g_fe.visits <= 1) return;
    static uint32_t s_visit = 0, s_set = 1;
    if (g_fe.screen != 0) g_fe.rulesOpen = false; // (as Go does: the test's first set starts without it, off the Rules page)
    const uint32_t f = g_fe.pageFrames;
    if (f == 60 && s_visit != g_fe.visits) {
        s_visit = g_fe.visits;
        char name[24];
        std::snprintf(name, sizeof(name), "fe-return-%02u", g_fe.visits);
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed(name);
        RT_LOGF("eight-view", "front end: test: return %u: set %u, %u of %u races, page %u, %u joined%c", g_fe.visits, s_set, g_fe.seriesRaces,
                SeriesLength(), g_fe.screen, JoinedCount(), 10);
        // (Battle: the teams' wins so far; a finished set leaves 2 to 1 behind, which the next set must clear.)
        if (const mkw::SectionParams params = mkw::SectionParams::Get(); Battle() && params.Valid()) {
            RT_LOGF("eight-view", "front end: test: battle wins: red %u, blue %u, of %u%c", params.BattleWins(0).Get(), params.BattleWins(1).Get(),
                    params.RaceLimit().Get(), 10);
            if (g_fe.screen == kScreenCupOver) params.BattleWins(0).Set(2), params.BattleWins(1).Set(1);
        }
    }
    static uint32_t s_over = 0; // (counted here: the page's own count stands still under the reconnect window)
    s_over = g_fe.screen == kScreenCupOver && g_night.over ? s_over + 1 : 0;
    if (static bool s_done = false; !s_done && s_over >= 120) { // (the night's end)
        s_done = true;
        if (EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-night-over");
        RT_LOGF("eight-view", "front end: test: all %u sets done%c", s_sets, 10);
    }
    static const bool s_joins = EnvU("MKW_TEST_LEAVE", 0) > 20;
    static uint32_t s_chars = 0; // (frames there: screenFrames goes on from the page before)
    s_chars = g_fe.screen == 1 ? s_chars + 1 : 0;
    // (Everyone waits 240 frames on that page, so the picture has them standing, before their picks.)
    if ((s_joins || HopOn()) && g_fe.screen == 1 && s_chars < 240) {
        static uint32_t s_shot = 0;
        if (s_chars >= 220 && s_shot != g_fe.visits && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
            s_shot = g_fe.visits;
            FrameCaptureNamed(("fe-late-join-" + std::to_string(g_fe.visits)).c_str());
        }
        return;
    }
    if (f < 90 || f % 30 != 0 || PageChanging() || LinkWaiting() || HopTest()) return;
    if (g_fe.screen == 0) {
        static uint32_t s_leave = EnvU("MKW_TEST_LEAVE", 0);
        if (const uint32_t port = s_leave % 100; port > 1 && port <= PAD_MAX_CONTROLLERS) {
            s_leave /= 100;
            return (void)LobbyLeave(port - 1);
        } else if (port > 20 && port <= 20 + PAD_MAX_CONTROLLERS) {
            if (JoinedCount() < port - 20) {
                const uint32_t seat = static_cast<uint32_t>(std::countr_one(g_fe.joined));
                RT_LOGF("eight-view", "front end: test: player %u joins, %u in before%c", seat + 1, JoinedCount(), 10);
                return (void)LobbyPress(seat, PAD_BUTTON_A);
            }
            s_leave /= 100;
        }
        RT_LOGF("eight-view", "front end: test: set %u: player 1's A on Go%c", s_set, 10);
        (void)LobbyPress(Picker(), PAD_BUTTON_A);
        return;
    }
    if (g_fe.screen == kScreenCupOver) {
        if (g_night.over) return;
        if (AskOpen()) { // (End the night's question: a picture, then End the night; level: sudden death if the case is about that, else a tie)
            static uint32_t s_ask = 0;
            if (++s_ask == 1 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) FrameCaptureNamed("fe-end-night");
            if (s_ask == 2) {
                AskPress(Picker(), PAD_BUTTON_DOWN);
                if (g_ask.sudden && EnvU("MKW_TEST_NIGHT_LEVEL", 0) == 0 && EnvU("MKW_TEST_CUP_COINS", 0) < 2) AskPress(Picker(), PAD_BUTTON_DOWN);
                AskPress(Picker(), PAD_BUTTON_A);
            }
            return;
        }
        if (s_set >= s_sets) {
            RT_LOGF("eight-view", "front end: test: after set %u: End the night%c", s_set, 10);
            CupPagePress(Picker(), PAD_BUTTON_DOWN);
            CupNightFinish();
            CupPagePress(Picker(), PAD_BUTTON_A);
            return;
        }
        ++s_set;
        const uint16_t press = s_set == 2 && s_sets > 2 ? PAD_BUTTON_B : PAD_BUTTON_A;
        RT_LOGF("eight-view", "front end: test: set %u: %s%c", s_set, press == PAD_BUTTON_B ? "B, Join first" : "Next cup", 10);
        CupNightFinish();
        CupPagePress(Picker(), press);
        return;
    }
    for (uint32_t p = 0; p < PAD_MAX_CONTROLLERS; ++p) {
        if ((g_fe.joined >> p & 1u) == 0 || LinkSeated()) continue; // (two linked games: LinkTestVotes)
        if (g_fe.screen == 1 && g_fe.stage[p] != kStageDone) CharsStep(p, PAD_BUTTON_A);
        else if (g_fe.screen == 2 && g_fe.seriesRaces > 0) CoursesStep(p, PAD_BUTTON_A);
        else if (PanelScreen() && (g_fe.ready >> p & 1u) == 0) PanelStep(p, PAD_BUTTON_A);
    }
}

// Each frame on our page: each joined player's model is their card's character (MenuDriverModel::SetPlayerCharacter,
// what MenuModelMgr::RequestDriverModel ends in; players 5-12's in their bank's slots, as PutEarlierPicks does).
void FrontEndModelsStep(CpuContext* ctx) {
    if (!PosesTest() && !CardPagesTest() && !CupNightTest() && !NightTestStep(ctx)) FrontEndSetsTest();
    if (!FrontEndModels() || ctx == nullptr) return;
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    if (!IsGuestPointer(drivers) || Memory::Read8(mgr + 33) == 0) return;
    LogFrontEndModels(mgr, drivers);
    // MKW_TEST_FRONT_END_MODELS=6: every player on player 1's card on Characters & Vehicles (every player past the first
    // on their own model at once: their memory and cost).
    static const bool s_one = EnvU("MKW_TEST_FRONT_END_MODELS", 0) == 6;
    if (s_one && g_fe.screen == 1) {
        for (uint32_t p = 1; p < kMaxLocals; ++p) g_fe.card[p] = g_fe.card[0];
    }
    // MKW_TEST_FRONT_END_MODELS=1VVSCC: everyone at step S (0 standing, 1 vehicle, 3 done) on vehicle VV of their 12, player
    // p on card CC + p: a sheet of every character's size, for a picture.
    static const uint32_t s_sheet = EnvU("MKW_TEST_FRONT_END_MODELS", 0);
    if (s_sheet >= 100000 && g_fe.screen == 1) {
        for (uint32_t p = 0; p < kMaxLocals; ++p) {
            g_fe.card[p] = (s_sheet % 100 + p) % 24;
            g_fe.stage[p] = s_sheet / 100 % 10;
            g_fe.slot[p] = s_sheet / 1000 % 100 % 12;
        }
    }
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        const int32_t want = ModelCharacter(p);
        const bool onMii = (g_fe.joined >> p & 1u) != 0 && OnMiiCard(p);
        if (want < 0) {
            // A Mii player choosing (their slot's Mii about to change under its head): their Mii model goes, the face shows.
            if (onMii && g_feModelMii[p] >= 0) DropMiiModel(ctx, p);
            continue;
        }
        const uint32_t character = static_cast<uint32_t>(want);
        const int32_t miiIndex = onMii ? g_mii[p].index : -1;
        if (g_feModel[p] == want && g_feModelMii[p] != miiIndex) DropMiiModel(ctx, p); // (another Mii, same build)
        if (g_feModel[p] == want) {
            // (Their own model kept in their slot, whatever else sets the slot's character.)
            if (HasModelCopy(p) && SlotModel(p) != g_copies[p].model) {
                RT_LOGF("eight-view", "front end: model %u: slot back on its own model (was %08x)%c", p + 1, SlotModel(p), 10);
                SetSlotModel(p, g_copies[p].model);
            }
            continue;
        }
        // Off the kart first: a riding driver uses its kart archive's animations, which the new character's archive
        // replaces (menu_kart_select.part.h, DetachExtraDriverAnims).
        // (Not a new seat's slot: it starts on Mario's model, and someone who stayed may be riding as him.)
        if (g_feModel[p] < 0 && g_fePose[p] != kStand) {
            const uint32_t model = SlotModel(p);
            for (uint32_t q = 0; q < kMaxLocals; ++q) {
                if (q != p && (g_fe.joined >> q & 1u) != 0 && g_feModel[q] >= 0 && model != 0 && g_feModelPtr[q] == model) g_fePose[p] = kStand;
            }
        }
        if (g_fePose[p] != kStand && FrontEndPose(ctx, p, kStand, 0)) g_fePose[p] = kStand;
        if (g_fePose[p] != kStand) {
            static std::array<uint32_t, kMaxLocals> s_waits{};
            if (++s_waits[p] == 120) {
                RT_LOGF("eight-view", "front end: model %u: character %d waits 2 s to stand (pose %u, was character %d, own copy %d)%c", p + 1,
                        want, g_fePose[p], g_feModel[p], HasModelCopy(p) ? 1 : 0, 10);
            }
            continue;
        }
        LeaveSharedModel(ctx, p);
        if (onMii && GameMiiModel(p) && p < Memory::Read8(mgr + 33)) {
            // (The comparison: the game's own rebuild of slot 0's Mii models for this Mii, then the slot on them.)
            const CpuContext saved = *ctx;
            ctx->gpr[3] = drivers;
            ctx->gpr[4] = p;
            ctx->gpr[5] = MiiInSlot(static_cast<uint32_t>(g_mii[p].slot));
            MKW_GUEST_FUNC(80831534)(ctx); // MenuDriverModelMgr's Mii rebuild (USA 0x8084E20C)
            *ctx = saved;
            ctx->gpr[3] = drivers;
            ctx->gpr[4] = p;
            ctx->gpr[5] = character;
            MKW_GUEST_FUNC(80830D00)(ctx); // MenuDriverModel::SetPlayerCharacter
            ShowDriverModel(ctx, drivers, p);
            *ctx = saved;
            g_feModel[p] = want;
            g_feModelMii[p] = miiIndex;
            g_fePose[p] = kPoseUnknown;
            g_feModelPtr[p] = 0;
            ReloadPlayerKarts(p);
            RT_LOGF("eight-view", "front end: model %u: Mii %d, character %u on the game's own Mii models (test)%c", p + 1, miiIndex,
                    character, 10);
            continue;
        }
        if (onMii) {
            // A Mii: their own model of it (body and head), the slot on it with the Mii's character, as SetPlayerCharacter
            // would leave a Mii slot (not called for one: it would point the slot at the game's Mii models for slot s,
            // made for its default Mii, and remake that head).
            if (g_feModelMii[p] >= 0 || HasModelCopy(p)) DropMiiModel(ctx, p);
            FrontEndModelCopy(ctx, p, character, MiiInSlot(static_cast<uint32_t>(g_mii[p].slot)));
            if (HasModelCopy(p)) {
                SetSlotCharacter(p, character);
                const CpuContext saved = *ctx;
                ShowPlayerSlot(ctx, p);
                *ctx = saved;
            }
            g_feModel[p] = want;
            g_feModelMii[p] = miiIndex;
            g_fePose[p] = kPoseUnknown;
            g_feModelPtr[p] = 0;
            RT_LOGF("eight-view", "front end: model %u: Mii %d, character %u%s%c", p + 1, miiIndex, character,
                    HasModelCopy(p) ? " (own model)" : " (no model: the face)", 10);
            continue;
        }
        const CpuContext saved = *ctx;
        if (p < kNativeLocals) {
            if (p >= Memory::Read8(mgr + 33)) continue;
            ctx->gpr[3] = drivers;
            ctx->gpr[4] = p;
            ctx->gpr[5] = character;
            MKW_GUEST_FUNC(80830D00)(ctx); // MenuDriverModel::SetPlayerCharacter
            ShowDriverModel(ctx, drivers, p);
            *ctx = saved;
        } else {
            const BankScope bank((p - kNativeLocals) / kNativeLocals);
            const uint32_t s = (p - kNativeLocals) % kNativeLocals;
            if (!BankReady() || Bank().in || s >= BankPlayers()) continue;
            SwapDriverSlots(); // (the bank's slots in)
            ctx->gpr[3] = drivers;
            ctx->gpr[4] = s;
            ctx->gpr[5] = character;
            MKW_GUEST_FUNC(80830D00)(ctx); // MenuDriverModel::SetPlayerCharacter
            ShowDriverModel(ctx, drivers, s);
            *ctx = saved;
            SwapDriverSlots();
        }
        FrontEndModelCopy(ctx, p, character);
        g_feModel[p] = static_cast<int32_t>(character);
        g_feModelMii[p] = -1; // (off the Mii card: kept, the next frame took the new model for another Mii's and rebuilt it)
        g_fePose[p] = kPoseUnknown;
        g_feModelPtr[p] = 0;
        RT_LOGF("eight-view", "front end: model %u: character %u%s%c", p + 1, character, HasModelCopy(p) ? " (own model)" : "", 10);
    }
    // Each player's kart from the vehicle step on, the driver riding it (MKW_TEST_FRONT_END_MODELS=5: drivers only, to
    // time the karts).
    static const bool s_karts = EnvU("MKW_TEST_FRONT_END_MODELS", 0) != 5;
    PickedStep();
    if (s_karts) FrontEndKartsStep(ctx, mgr);
    // Sudden death and the night's end: when everyone's model is up, since the page came (they must be there as it opens).
    // In a test on Characters & Vehicles too.
    static bool s_posed = false;
    bool posed = g_fe.screen == kScreenSudden || (g_fe.screen == 1 && g_fe.testStart > 0) || CupPageModels();
    for (uint32_t p = 0; p < kMaxLocals; ++p) {
        posed = posed && ((g_fe.joined >> p & 1u) == 0 || (g_feModel[p] >= 0 && front_end::PoseFits(p, !StandingNow(p))));
    }
    if (posed && !s_posed) RT_LOGF("eight-view", "front end: page %u: %u models up after %u frames%c", g_fe.screen, JoinedCount(), g_fe.pageFrames, 10);
    s_posed = posed;
    // (MKW_TEST_FRONT_END_MII_GAME with MKW_CAPTURE_DIR: pictures of players 1 and 2 standing, then riding, each once
    // they have held that pose 30 frames: fe-mii-cmp-stand, fe-mii-cmp-ride.)
    if (EnvU("MKW_TEST_FRONT_END_MII_GAME", 0) != 0 && EnvSwitches::Get("MKW_CAPTURE_DIR") != nullptr) {
        static uint32_t s_held[2] = {0, 0};
        static bool s_done[2] = {false, false};
        for (uint32_t k = 0; k < 2; ++k) {
            const uint8_t pose = k == 0 ? kStand : 3;
            const bool held = g_fePose[0] == pose && g_fePose[1] == pose && g_feModelMii[0] >= 0 && g_feModelMii[1] >= 0;
            s_held[k] = held ? s_held[k] + 1 : 0;
            if (!s_done[k] && s_held[k] == 30) {
                s_done[k] = true;
                FrameCaptureNamed(k == 0 ? "fe-mii-cmp-stand" : "fe-mii-cmp-ride");
                RT_LOGF("eight-view", "front end: comparison picture %s%c", k == 0 ? "stand" : "ride", 10);
            }
        }
    }
}

// The move into a section (SectionMgr::SetNextSection's hook, menu_front_end.part.h): into ours, a count of 4.
void FrontEndModelsBeforeSection(uint32_t section) {
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!FrontEndModels() || section != kSectionMultiMenus || !params.Valid() || params.MenuPlayerCount().Get() == kNativeLocals) {
        return;
    }
    RT_LOGF("eight-view", "front end: models: menu player count %u -> 4%c", params.MenuPlayerCount().Get(), 10);
    params.MenuPlayerCount().Set(kNativeLocals);
}

} // namespace

// The front end's models on, our page up, and it shows none: only Characters & Vehicles, Sudden death and the night's
// winner do. RendererMenu::DrawModels' hook (menu_models.part.h) then draws none (about 1 ms a frame at 12). And the cards of 2 to
// 4 players between races and at a cup's end.
bool FrontEndModelsIdle() {
    if (!FrontEndModels() || CurrentSection() != kSectionMultiMenus || g_fe.screen == 1 || g_fe.screen == kScreenSudden || CupPageModels()) return false;
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    return IsGuestPointer(mgr);
}

// Pages::ModelRenderer::OnInit(page) (USA 0x8063834C): on our page, with the front end's players and a count of 4
// (see the top).
extern "C" void ModelRenderer_OnInit_805f5230(CpuContext* ctx) {
    const uint32_t section = CurrentSection();
    if (!FrontEndModels() || section != kSectionMultiMenus) {
        if (FrontEndModels()) RT_LOGF("eight-view", "front end: models: renderer made in section 0x%X%c", section, 10);
        MKW_GUEST_NEXT(805F5230)(ctx);
        return;
    }
    // MKW_TEST_FRONT_END_MODELS=4: players 1-4's models only (no banks), to tell their costs and troubles apart.
    static const bool s_four = EnvU("MKW_TEST_FRONT_END_MODELS", 0) == 4;
    if (!s_four) {
        const uint32_t players = FrontEndModelCopyPlayers();
        EightViewFrontEndSetPlayers(players);
        for (uint32_t i = 0; i < kExtraLocals; ++i) {
            g_extrasRegistered[i] = kNativeLocals + i < players;
        }
    }
    const mkw::SectionParams params = mkw::SectionParams::Get();
    if (!params.Valid()) {
        MKW_GUEST_NEXT(805F5230)(ctx);
        return;
    }
    {
        const mkw::ScopedGuestWrite<uint32_t> count(params.MenuPlayerCount(), kNativeLocals);
        MKW_GUEST_NEXT(805F5230)(ctx);
    }
    g_feModel.fill(-1);
    g_feModelMii.fill(-1);
    g_feKartCharacter.fill(-1);
    g_feKartVehicle.fill(-1);
    g_feKartShown.fill(-1);
    g_fePose.fill(kPoseUnknown);
    g_feModelPtr.fill(0);
    uint32_t holders = 0;
    for (uint32_t i = 0; i < kMaxLocals; ++i) holders += FrontEndModelHolder(i) != 0 ? 1u : 0u;
    RT_LOGF("eight-view", "front end: models: %u textures for %u players%c", holders, FrontEndModelCopyPlayers(), 10);
}
REGISTER_NATIVE_WRAPPER_AS(0x805F5230, ModelRenderer_OnInit_805f5230, "ModelRenderer_OnInit_805f5230");

// TextureHolder::CopyFromEFB(holder, ...): counted per model for MKW_TEST_FRONT_END_MODELS=2's line.
extern "C" void TextureHolder_CopyFromEFB_80563db0(CpuContext* ctx) {
    if (FrontEndModels()) {
        const uint32_t holder = ctx->gpr[3];
        bool mine = false;
        for (uint32_t p = 0; p < kMaxLocals; ++p) {
            if (FrontEndModelHolder(p) == holder) {
                ++g_feCopies[p];
                mine = true;
            }
        }
        g_feCopiesOther += mine ? 0u : 1u;
    }
    MKW_GUEST_NEXT(80563DB0)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x80563DB0, TextureHolder_CopyFromEFB_80563db0, "TextureHolder_CopyFromEFB_80563db0");

namespace front_end {
bool ModelsOn() { return FrontEndModels(); }
// Model p's texture: the guest address the game copies it into (TextureHolder +4), 0 none.
// The model's texture: TextureHolder +4 is an EGG::CapTexture (u16 width +0, height +2, image +12, what
// EGG::CapTexture::copyFromEFB gives GXCopyTex).
uint32_t ModelBuffer(uint32_t port, uint32_t* width, uint32_t* height) {
    const uint32_t holder = FrontEndModels() ? FrontEndModelHolder(port) : 0u;
    const uint32_t texture = holder != 0 ? Memory::Read32(holder + 4) : 0u;
    if (!IsGuestPointer(texture)) return 0u;
    const uint32_t buffer = Memory::Read32(texture + 12);
    if (width != nullptr) *width = Memory::Read16(texture);
    if (height != nullptr) *height = Memory::Read16(texture + 2);
    return IsGuestPointer(buffer) ? buffer : 0u;
}
bool Standing(uint32_t port) { return port < kMaxLocals && StandingNow(port); }
bool ModelShown(uint32_t port) { return port < kMaxLocals && g_feModel[port] >= 0; }
// The driver on their kart (the kart shown, the driver posed on it): until then the row shows the flat pictures.
// (The model's real state: a model shared with another player on the same character is in theirs as often as not.)
bool PoseFits(uint32_t port, bool riding) {
    if (port >= kMaxLocals || !IsGuestPointer(g_feModelPtr[port])) return false;
    if (OnMiiCard(port) && (g_feModelMii[port] < 0 || (!HasModelCopy(port) && !GameMiiModel(port)))) return false; // (no Mii model: the face)
    const uint32_t state = Memory::Read32(g_feModelPtr[port] + 8);
    if (!riding) return state <= 1;
    // (A shared one sits on the first of its players' vehicle, at that seat's height: on another, sunk into it, the flat picture.)
    for (uint32_t q = 0; q < port; ++q) {
        if ((g_fe.joined >> q & 1u) != 0 && g_feModelPtr[q] == g_feModelPtr[port] && PortVehicle(q) != PortVehicle(port)) return false;
    }
    return g_feKartShown[port] == 1 && (state == 2 || state == 3) && RidingKind(Memory::Read32(g_feModelPtr[port] + 20)) == RidingKind(PortVehicle(port));
}
} // namespace front_end
