// Part of eight_view_menu.cpp: players 5-8's 3D models.
// Included once from eight_view_menu.cpp, in order, so it is compiled in that file (one translation
// unit, as before the split on Dec 3, 2026). Not a standalone header: don't include it anywhere else.
// Shared state and helpers are in eight_view_menu.cpp above the includes.

// ---- Players 5-8's 3D models: a second bank of model slots -----------------------------------------
// The menu's models live in MenuModelMgr (64 bytes, its pointer at USA 0x809BD378). The 24 character
// models are loaded once and shared; each player has a slot pointing at one (MenuDriverModelMgr, an
// inline array of 4 slots of 12 bytes at +16: character, shown, model), a block in the ModelRenderer
// page (an inline array of 4 of 12 bytes at +84) and a 256x256 texture (TextureHolder*, array at
// MenuModelMgr +36). RendererMenu::DrawModels draws model i (MenuModelMgr::Draw(mgr, i): every model
// off, then slot i's on) into the middle of the frame buffer for each i < +33 and copies it into
// texture i; each player's model control shows its texture. The inline arrays can't grow (live fields
// follow them), so players 5-8 get a second "bank" of those slots and blocks, kept here and swapped in
// while their model controls (slots 0-3 in bank 1) request and update, and while their models are
// drawn (indexes 4-7, with 4 more textures). Players 5-8 can't be Miis, so Mii state isn't banked.
namespace {
const uint32_t kMenuModelMgrPtr = MKW_GADDR(809C1988);
constexpr uint32_t kDriverSlots = 16;    // MenuDriverModelMgr: 4 slots x 12
constexpr uint32_t kRendererBlocks = 84; // ModelRenderer page: 4 blocks x 12
constexpr uint32_t kBankBytes = 48;
constexpr uint32_t kModelRendererPage = 127;
// Kart models (study_kart_drift.md section 2): MenuKartModelMgr (MenuModelMgr +24) has 4 inline records
// of 16 bytes at +8 (+0 its 12 MenuKartModels, +4 the selected one, +8 requested, +9 loaded, +10 hidden,
// +12 type); ArchiveMgr has 4 inline AllkartArchivesLoaders of 24 at +1452 (+4 own heap, +8 load-buffer
// heap, +12 state (4 loaded), +16 character, +20 type) for its kart holders 0-3 (28 bytes each at +8).
// Players 5-8's archives go into holders 4-7 (the race's racers 5-8, free in the menus), from heaps of
// their own made while the scene is set up (its heaps refuse allocations after that).
const uint32_t kArchiveMgrPtr = MKW_GADDR(809BD738);
constexpr uint32_t kKartRecords = 8, kKartRecordBytes = 64;
constexpr uint32_t kKartLoaders = 1452, kKartLoaderBytes = 96;
constexpr uint32_t kKartHolders = 8, kKartHolderSize = 28;
constexpr uint32_t kKartHeapSize = 0xE1000, kKartBufferHeapSize = 0xC8000; // as InitAllkartArchivesLoaders
constexpr uint32_t kKartHeapMargin = 0x100000; // left in the scene heap for whatever comes later

struct ModelBank {
    uint32_t mgr = 0;          // the menu's MenuModelMgr
    uint32_t textures = 0;     // a guest array of 8 TextureHolder*: the game's 4, then players 5-8's
    uint32_t gameTextures = 0; // the game's own array (+36)
    std::array<uint8_t, kBankBytes> driver{};
    std::array<uint8_t, kBankBytes> renderer{};
    bool rendererCopied = false;
    bool in = false;
    uint32_t inRenderer = 0; // the renderer page swapped while in
    // Players 5-8's karts: their 4 kart records and 4 archive loaders (bank 1), their heaps.
    bool karts = false;
    std::array<uint8_t, kKartRecordBytes> kart{};
    std::array<uint8_t, kKartLoaderBytes> loader{};
    std::array<uint32_t, kExtraLocals> kartHeap{};
    uint32_t kartBuffer = 0;
    std::array<int32_t, kExtraLocals> kartCharacter = FilledArray<int32_t, kExtraLocals>(-1); // in holder 4+i
    std::array<uint32_t, kExtraLocals> kartType{};
    bool loadingKarts = false; // bank 1's MenuKartModelMgr::Update: kart holder p is 4+p
    bool picksPut = false;     // players 5-8's earlier picks put in this bank (PutEarlierPicks)
};
static_assert(kMenuExtraLocals <= kNativeLocals, "a bank copies the game's 4 model slots");
// Bank 1: players 5-8; bank 2: players 9-12 in a 9-12 player game (their pictures on the cup and course selects,
// after their pick round; doc 66 section 10 "(b)"). Code runs on the current bank (Bank()); BankScope picks one for
// a call. Every caller outside the course page is bank 1's (the default). Bank b's karts load in ArchiveMgr kart
// holders 4+4b .. 7+4b and draw as models 4+4b .. 7+4b with textures of their own.
std::array<ModelBank, kExtraPlayerBanks> g_banks;
uint32_t g_curBank = 0;
ModelBank& Bank() { return g_banks[g_curBank]; }
struct BankScope {
    uint32_t previous;
    explicit BankScope(uint32_t bank) : previous(g_curBank) { g_curBank = bank < kExtraPlayerBanks ? bank : 0u; }
    ~BankScope() { g_curBank = previous; }
    BankScope(const BankScope&) = delete;
    BankScope& operator=(const BankScope&) = delete;
};
uint32_t SelectModelBank(uint32_t bank) {
    const uint32_t previous = g_curBank;
    g_curBank = bank < kExtraPlayerBanks ? bank : 0u;
    return previous;
}
// The first extra player of the current bank (0 or 4: player 5 or 9) and how many it has.
uint32_t BankFirst() { return g_curBank * kNativeLocals; }
uint32_t BankPlayers() {
    if (g_curBank == 0) {
        return std::min<uint32_t>(ExtraPlayers(), kNativeLocals);
    }
    const uint32_t twelve = EightViewMenuTwelvePlayers();
    return twelve > kEightLocals ? std::min<uint32_t>(twelve - kEightLocals, kNativeLocals) : 0u;
}
bool LoadExtraKart(CpuContext* ctx, uint32_t i, uint32_t character); // Part 3: player 5+i's kart archive

uint32_t ModelRendererPage() {
    const uint32_t page = mkw::SectionMgr::Get().Section().Page(kModelRendererPage);
    return IsPage(page, kModelRendererPage) ? page : 0;
}
uint32_t DriverModels() { return Bank().mgr != 0 ? Memory::Read32(Bank().mgr + 20) : 0; }

template <std::size_t N>
void SwapBytes(uint32_t guest, std::array<uint8_t, N>& native) {
    for (uint32_t k = 0; k < N; ++k) {
        const uint8_t g = Memory::Read8(guest + k);
        Memory::Write8(guest + k, native[k]);
        native[k] = g;
    }
}
void SwapDriverSlots() {
    const uint32_t drivers = DriverModels();
    if (IsGuestPointer(drivers)) {
        SwapBytes(drivers + kDriverSlots, Bank().driver);
    }
}
bool BankReady() {
    return Bank().mgr != 0 && IsGuestPointer(Bank().textures) && Memory::Read32(kMenuModelMgrPtr) == Bank().mgr &&
           IsGuestPointer(DriverModels());
}

// Bank 1's kart records where players 1-4's are (and back): with the driver slots (EightViewMenuModelsB)
// and around each use while the bank is out (Draw, a reload, the end).
void SwapKartRecords() {
    const uint32_t karts = Bank().karts && Bank().mgr != 0 ? Memory::Read32(Bank().mgr + 24) : 0;
    if (IsGuestPointer(karts)) {
        SwapBytes(karts + kKartRecords, Bank().kart);
    }
}
// Bank 1's archive loaders where players 1-4's are: only around bank 1's MenuKartModelMgr::Update (the
// only reader of the loaders besides the game's own async loads for players 1-4, which never run inside
// that call).
void SwapKartLoaders() {
    const uint32_t archives = Memory::Read32(kArchiveMgrPtr);
    if (Bank().karts && IsGuestPointer(archives)) {
        SwapBytes(archives + kKartLoaders, Bank().loader);
    }
}
void PutBE32(uint8_t* at, uint32_t v) {
    at[0] = static_cast<uint8_t>(v >> 24);
    at[1] = static_cast<uint8_t>(v >> 16);
    at[2] = static_cast<uint8_t>(v >> 8);
    at[3] = static_cast<uint8_t>(v);
}
uint32_t GetBE32(const uint8_t* at) {
    return (uint32_t{at[0]} << 24) | (uint32_t{at[1]} << 16) | (uint32_t{at[2]} << 8) | at[3];
}
// The character player p's (0-based) menu model shows: MenuDriverModelMgr slot p's for players 1-4; players 5-12's
// slot in their bank (kept here while the bank is out, in the game's slots while it is in). -1: not known.
int32_t PlayerShownCharacter(uint32_t p) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0;
    if (!IsGuestPointer(drivers)) {
        return -1;
    }
    if (p < kNativeLocals) {
        // (While a bank is in, the game's slots hold that bank's players: players 1-4's are then in the bank's copy.)
        for (const ModelBank& bank : g_banks) {
            if (bank.in) {
                return static_cast<int32_t>(GetBE32(bank.driver.data() + p * 12));
            }
        }
        return static_cast<int32_t>(Memory::Read32(drivers + kDriverSlots + p * 12));
    }
    const uint32_t i = p - kNativeLocals, b = i / kNativeLocals, slot = i % kNativeLocals;
    if (b >= kExtraPlayerBanks) {
        return -1;
    }
    return g_banks[b].in ? static_cast<int32_t>(Memory::Read32(drivers + kDriverSlots + slot * 12))
                         : static_cast<int32_t>(GetBE32(g_banks[b].driver.data() + slot * 12));
}
uint32_t CallHeapVirtual(CpuContext* ctx, uint32_t heap, uint32_t offset, uint32_t arg) {
    const uint32_t fn = Memory::Read32(Memory::Read32(heap) + offset);
    if (!IsGuestPointer(fn)) {
        return 0;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = heap;
    ctx->gpr[4] = arg;
    ctx->gpr[12] = fn;
    ctx->ctr = fn;
    InvokeIndirectCpu(fn, ctx);
    const uint32_t r = ctx->gpr[3];
    *ctx = saved;
    return r;
}

// From MenuModelMgr::Init (the scene still being set up, so its MEM2 heap +3224 still gives memory, as
// for the game's own kart loaders just before; GameScene::FinalizeEnter locks it after): players 5-8's
// kart heaps (0xE1000 each, as ArchiveMgr::InitAllkartArchivesLoaders makes players 1-4's) and their own
// 0xC8000 load buffer (the game's +1552 is emptied by players 1-4's async loads, which may run while ours
// waits on the disc). Bank 1's kart records start as the fresh ones Init just made, its loaders as the
// game's with these heaps.
void InitExtraKarts(CpuContext* ctx, uint32_t mgr, uint32_t extras) {
    const uint32_t karts = Memory::Read32(mgr + 24);
    const uint32_t archives = Memory::Read32(kArchiveMgrPtr);
    if (!IsGuestPointer(karts) || !IsGuestPointer(archives) || extras == 0) {
        return;
    }
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(8051BED0)(ctx); // GameScene::GetCurrent
    const uint32_t scene = ctx->gpr[3];
    *ctx = saved;
    const uint32_t parent = IsGuestPointer(scene) ? Memory::Read32(scene + 3224) : 0;
    if (!IsGuestPointer(parent) || (Memory::Read16(parent + 28) & 1u) != 0) {
        RT_LOGF("eight-view", "menu: no kart heaps for players 5-8 (scene heap %08x locked or missing)%c", parent, 10);
        return;
    }
    const uint32_t free = CallHeapVirtual(ctx, parent, 36, 4); // getAllocatableSize(4)
    const uint32_t needed = extras * kKartHeapSize + kKartBufferHeapSize;
    RT_LOGF("eight-view", "menu: scene MEM2 heap has %u KB free; players 5-8's karts need %u KB%c", free >> 10,
            needed >> 10, 10);
    if (free < needed + kKartHeapMargin) {
        return; // (players 5-8's pictures then show their driver standing)
    }
    const auto create = [&](uint32_t size) {
        ctx->gpr[3] = size;
        ctx->gpr[4] = parent;
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(80226AC8)(ctx); // EGG::ExpHeap::Create(size, parent, 0)
        const uint32_t heap = ctx->gpr[3];
        *ctx = saved;
        return IsGuestPointer(heap) ? heap : 0u;
    };
    Bank().kartBuffer = create(kKartBufferHeapSize);
    bool ok = Bank().kartBuffer != 0;
    for (uint32_t i = 0; ok && i < extras && i < kExtraLocals; ++i) {
        Bank().kartHeap[i] = create(kKartHeapSize);
        ok = Bank().kartHeap[i] != 0;
    }
    if (!ok) {
        RT_LOGF("eight-view", "menu: players 5-8's kart heaps not made%c", 10);
        for (uint32_t heap : Bank().kartHeap) {
            if (heap != 0) {
                CallHeapVirtual(ctx, heap, 28, 0); // destroy
            }
        }
        if (Bank().kartBuffer != 0) {
            CallHeapVirtual(ctx, Bank().kartBuffer, 28, 0);
        }
        Bank().kartHeap = {};
        Bank().kartBuffer = 0;
        return;
    }
    for (uint32_t k = 0; k < kKartRecordBytes; ++k) {
        Bank().kart[k] = Memory::Read8(karts + kKartRecords + k);
    }
    for (uint32_t k = 0; k < kKartLoaderBytes; ++k) {
        Bank().loader[k] = Memory::Read8(archives + kKartLoaders + k); // (+0, the vtable, kept)
    }
    for (uint32_t i = 0; i < kNativeLocals; ++i) {
        uint8_t* l = Bank().loader.data() + i * 24;
        PutBE32(l + 4, Bank().kartHeap[i]);
        PutBE32(l + 8, Bank().kartHeap[i] != 0 ? Bank().kartBuffer : 0);
        PutBE32(l + 12, 0); // nothing loaded
        PutBE32(l + 16, 0xFFFFFFFFu);
        PutBE32(l + 20, 0);
    }
    Bank().karts = true;
    RT_LOGF("eight-view", "menu: kart heaps for players 5-%u%c", kNativeLocals + extras, 10);
}

// Bank 1's MenuKartModelMgr::Update, after the game's (MenuModelMgr::Update): Load builds a record's 12
// karts once its loader says loaded (holder 4+p through the GetKartArchiveFile hook), then each loaded
// record's karts update and its selected one shows. Its turntable counter (+80) moves once a frame.
void OffKartsBeforeLoad(CpuContext* ctx, uint32_t mgr); // below
void UpdateExtraKarts(CpuContext* ctx) {
    const uint32_t karts = Bank().karts ? Memory::Read32(Bank().mgr + 24) : 0;
    if (!IsGuestPointer(karts) || Bank().in) {
        return;
    }
    const uint16_t turn = Memory::Read16(karts + 80);
    EightViewMenuModelsB(true);
    if (!Bank().in || Bank().inRenderer == 0) {
        // (without the renderer page in, ModelRenderer::PrepareParams would mark players 1-4's blocks)
        static std::array<bool, kExtraPlayerBanks> s_logged{};
        if (!s_logged[g_curBank]) {
            s_logged[g_curBank] = true;
            RT_LOGF("eight-view", "menu: bank %u's karts wait for the model renderer page (in %d, page %08X)%c", g_curBank + 1,
                    Bank().in ? 1 : 0, ModelRendererPage(), 10);
        }
        EightViewMenuModelsB(false);
        return;
    }
    SwapKartLoaders();
    Bank().loadingKarts = true;
    OffKartsBeforeLoad(ctx, Bank().mgr);
    const CpuContext saved = *ctx;
    ctx->gpr[3] = karts;
    MKW_GUEST_FUNC(8083300C)(ctx); // MenuKartModelMgr::Update
    *ctx = saved;
    Bank().loadingKarts = false;
    SwapKartLoaders();
    EightViewMenuModelsB(false);
    Memory::Write16(karts + 80, turn);
}

// With the scene's models (MenuModelMgr::DestroyInstance): players 5-8's karts out of the scene
// (MenuKartModelMgr::Reset, as the game does before reloading a player's), their archives unmounted from
// holders 4-7 (the race loads its racers 5-8 there), their heaps destroyed.
void FreeExtraKarts(CpuContext* ctx) {
    // Only kart holders 4-7 are let go of (the race loads racers 5-8's karts there). The kart models and
    // their heaps are the scene's (children of its MEM2 heap) and go with it; resetting the records
    // here (MenuKartModelMgr::Reset) touched models the menu's own teardown still walks.
    if (!Bank().karts) {
        return;
    }
    const uint32_t archives = Memory::Read32(kArchiveMgrPtr);
    const CpuContext saved = *ctx;
    for (uint32_t i = 0; i < kNativeLocals && IsGuestPointer(archives); ++i) {
        const uint32_t holder = archives + kKartHolders + kKartHolderSize * (kNativeLocals + BankFirst() + i);
        ctx->gpr[3] = holder;
        MKW_GUEST_FUNC(8052A800)(ctx); // ArchivesHolder::HasArchives
        const bool has = (ctx->gpr[3] & 0xFF) != 0;
        *ctx = saved;
        if (has) {
            ctx->gpr[3] = holder;
            MKW_GUEST_FUNC(8052AA88)(ctx); // ArchivesHolder::UnmountArchives
            *ctx = saved;
        }
    }
    Bank().karts = false;
    RT_LOGF("eight-view", "menu: players %u-%u's kart holders let go of%c", 5 + BankFirst(), 8 + BankFirst(), 10);
}

// Every menu scene makes a new MenuModelMgr, so a new bank 1 with empty driver slots and nothing in kart
// holders 4-7. Players 1-4's slots are filled from their picks by the game; players 5-8's were filled by
// the character and vehicle selects (SetModel, LoadExtraKart), which the menus after a race ("Next race":
// straight to the cup and course selects) don't have, so their pictures there stayed empty. Their picks
// from earlier go into the new bank the same way, once it has started: the driver slot (the game's
// MenuDriverModel::SetPlayerCharacter, what RequestDriverModel ends in) and the kart archive.
// A slot that already shows someone (our front end's seats closed up): its driver off the kart's animations first. Loading
// the new character's karts takes off whoever is in the slot by then, and the one before kept playing the freed archive's
// (a crash as the race started: 10 players, one left between cups, Dec 24, 2026).
void DetachExtraDriverAnims(CpuContext* ctx, uint32_t i); // menu_kart_select.part.h
bool FrontEndLeaving();                                   // menu_front_end_models.part.h
void PutEarlierPicks(CpuContext* ctx) {
    // Bank 2 (players 9-12) fills once their pick round has given them picks (it runs after players 1-8's pages).
    if (g_curBank > 0 && EightViewPicksPlayers() <= kEightLocals) {
        return;
    }
    Bank().picksPut = true;
    std::array<uint32_t, kExtraLocals> characters{};
    if (!EightViewPicksForRace(&characters, nullptr)) {
        return; // (none picked yet: the character select fills the slots)
    }
    const uint32_t drivers = DriverModels();
    for (uint32_t i = 0; i < BankPlayers(); ++i) {
        const uint32_t character = characters[BankFirst() + i];
        if (character >= kFirstMiiCharacter || !IsGuestPointer(drivers)) {
            continue;
        }
        if (GetBE32(Bank().driver.data() + i * 12) != character) {
            DetachExtraDriverAnims(ctx, i);
            const CpuContext saved = *ctx;
            SwapDriverSlots(); // bank 1's slots in
            ctx->gpr[3] = drivers;
            ctx->gpr[4] = i;
            ctx->gpr[5] = character;
            MKW_GUEST_FUNC(80830D00)(ctx); // MenuDriverModel::SetPlayerCharacter
            *ctx = saved;
            SwapDriverSlots();
        }
        LoadExtraKart(ctx, i, character); // (nothing when this character's are already in)
        RT_LOGF("eight-view", "menu: player %u's earlier pick (character %u) in model bank %u%c", 5 + BankFirst() + i, character,
                g_curBank + 1, 10);
    }
}

// ---- A driver model of a player's own (our front end's page) -----------------------------------------
// MenuDriverModelMgr keeps one MenuDriverModel per character (+4: 40 bytes each, 0-23 the characters, then two per
// player for Miis), so two players on one character share a model and its pose. A player whose character another
// player already shows gets a copy built as the game builds a player's Mii models (USA 0x8084DDD8): in a heap of the
// player's own (made at MenuModelMgr::Init while the scene heap still gives memory), model heap holder 0's heap, its
// g3d allocator (+24) and the allocator global pointed at it for the build, a new ModelDirector, the character's
// BRRES bound and loaded into it (MenuModelBRRESHandle), then +12 its own transformator and the game's two
// SwitchStates. The player's driver slot (+8) then points at the copy. MenuDriverModelMgr::Update and Draw walk only
// their own array: the copy's per-frame update (vtable +16) is ours (MenuModelMgr::Update's hook), and it is hidden
// before each model is drawn (MenuModelMgr::Draw's hook), as Draw hides the array's. To build another: its director
// out of the scene (ModelDirector's remove, USA 0x8055B3D4, as the Mii rebuild does), then ExpHeap::FreeAll.
// MenuKartModelMgr::Load prepares a slot's on-kart animations through the slot's model, so a copy gets its own.
// (A Mii's body and head take about 13 KB of it: Mark, Dec 21, 2026.)
constexpr uint32_t kCopyHeapSize = 0x30000;
constexpr uint32_t kCopyHeapMargin = 0x100000; // left in the scene heap after the kart heaps and these
constexpr uint32_t kDriverModelBytes = 40;
// Toadette's hair is a model of its own on her body (ToadetteHair): +76 on the array's Toadette, +80 on any other (the game
// has one, for a second Toadette of its own). A copy has its own, in +80 while that copy is drawn.
constexpr uint32_t kToadette = 13;
struct ModelCopy {
    uint32_t heap = 0;
    uint32_t model = 0; // the MenuDriverModel, 0 none
    int32_t character = -1;
    uint32_t head = 0;  // a Mii's: its MiiHeadsModel (doc 104 section 4); Toadette's: her ToadetteHair; 0 none
};
std::array<ModelCopy, kMaxLocals> g_copies{};
uint32_t g_copiesMgr = 0;

uint32_t CallGuest1(CpuContext* ctx, void (*fn)(CpuContext*), uint32_t a, uint32_t b = 0, uint32_t c = 0) {
    const CpuContext saved = *ctx;
    ctx->gpr[3] = a;
    ctx->gpr[4] = b;
    ctx->gpr[5] = c;
    fn(ctx);
    const uint32_t r = ctx->gpr[3];
    *ctx = saved;
    return r;
}
void CallModelVirtual(CpuContext* ctx, uint32_t model, uint32_t offset, uint32_t arg) {
    const uint32_t fn = Memory::Read32(Memory::Read32(model) + offset);
    if (!IsGuestPointer(fn)) {
        return;
    }
    const CpuContext saved = *ctx;
    ctx->gpr[3] = model;
    ctx->gpr[4] = arg;
    ctx->gpr[12] = fn;
    ctx->ctr = fn;
    InvokeIndirectCpu(fn, ctx);
    *ctx = saved;
}

// A driver model (MenuDriverModel) off its kart's animations, before the kart archive they are files of goes: standing
// on its own transformator (+12) and the on-kart one (+16) forgotten, until MenuKartModelMgr::Load prepares another.
// Through SwitchState, whose ModelDirector::ChangeTransformator(director, own, 1) stops the five kinds of animation the
// old transformator plays, taking them off the drawn model. With 0 there (what we passed until Dec 22, 2026) only
// the director's pointer changes: the model keeps playing the freed archive's animation in ScnRoot::CalcWorld (the bad
// reads as a 12-player battle started). State -1 first: SwitchState does nothing when asked for the state it is in; slot
// -1: no kart shown or hidden.
void DriverOffKartAnims(CpuContext* ctx, uint32_t model) {
    const uint32_t director = Memory::Read32(model + 4);
    const uint32_t own = Memory::Read32(model + 12);
    if (IsGuestPointer(director) && IsGuestPointer(own) && Memory::Read32(director + 40) != own) {
        Memory::Write32(model + 8, 0xFFFFFFFFu);
        CallGuest1(ctx, MKW_GUEST_FUNC(8082FB78), model, 0xFFFFFFFFu, 0); // MenuDriverModel::SwitchState
    }
    Memory::Write32(model + 16, 0);
}

// A slot's kart archive is in and MenuKartModelMgr::Load is about to build from it (called just before; a bank's with its
// slots, records and loaders in): the slot's driver off any kart first. MenuDriverModelMgr::PrepareDriverOnKartAnms (USA
// 0x8084D93C) takes the transformator in use for the driver's own (+12 = director +40) before it makes the on-kart one. A
// driver still riding, for a player whose seat they have left (sudden death begun from Cup is over trades the seats with the
// page up) or for another player on the same character, then had riding animations for standing ones, and standing them up
// read null in SwitchState (AnmObjChrRes::SetUpdateRate; Dec 29, 2026: carry on without a player on Sudden death).
void FrontEndPoseLost(uint32_t model); // menu_front_end_models.part.h: whoever shows it is posed again
bool FrontEndModelsWanted();
void OffKartsBeforeLoad(CpuContext* ctx, uint32_t mgr) {
    if (!IsGuestPointer(mgr) || mgr != Memory::Read32(kMenuModelMgrPtr) || !FrontEndModelsWanted()) return;
    const uint32_t drivers = Memory::Read32(mgr + 20), karts = Memory::Read32(mgr + 24), archives = Memory::Read32(kArchiveMgrPtr);
    if (!IsGuestPointer(drivers) || !IsGuestPointer(karts) || !IsGuestPointer(archives)) return;
    for (uint32_t s = 0; s < kNativeLocals; ++s) {
        const uint32_t record = karts + kKartRecords + 16 * s, loader = archives + kKartLoaders + 24 * s;
        // (Load's own conditions: asked for, not built yet, the archive loaded.)
        if (Memory::Read8(record + 8) == 0 || Memory::Read8(record + 9) != 0 || Memory::Read32(loader + 4) == 0 || Memory::Read32(loader + 12) != 4) continue;
        const uint32_t model = Memory::Read32(drivers + kDriverSlots + 12 * s + 8);
        const uint32_t director = IsGuestPointer(model) ? Memory::Read32(model + 4) : 0u;
        const uint32_t riding = IsGuestPointer(model) ? Memory::Read32(model + 16) : 0u;
        if (riding == 0 || !IsGuestPointer(director) || Memory::Read32(director + 40) != riding) continue;
        DriverOffKartAnims(ctx, model);
        FrontEndPoseLost(model);
        RT_LOGF("eight-view", "front end: driver model %08x off the kart it rode before kart slot %u's are built%c", model, s, 10);
    }
}

// From MenuModelMgr::Init, on our front end's section (after the kart heaps): a heap for each player's copy.
bool FrontEndModelCopiesWanted(); // menu_front_end_models.part.h
uint32_t FrontEndModelCopyPlayers();
void InitModelCopies(CpuContext* ctx, uint32_t mgr) {
    g_copies = {};
    g_copiesMgr = 0;
    if (!FrontEndModelCopiesWanted() || mgr != Memory::Read32(kMenuModelMgrPtr)) {
        return;
    }
    const uint32_t players = std::min<uint32_t>(FrontEndModelCopyPlayers(), kMaxLocals);
    const CpuContext saved = *ctx;
    MKW_GUEST_FUNC(8051BED0)(ctx); // GameScene::GetCurrent
    const uint32_t scene = ctx->gpr[3];
    *ctx = saved;
    const uint32_t parent = IsGuestPointer(scene) ? Memory::Read32(scene + 3224) : 0;
    if (!IsGuestPointer(parent) || (Memory::Read16(parent + 28) & 1u) != 0) {
        RT_LOGF("eight-view", "front end: no heaps for own driver models (scene heap %08x locked or missing)%c", parent, 10);
        return;
    }
    const uint32_t free = CallHeapVirtual(ctx, parent, 36, 4); // getAllocatableSize(4)
    const uint32_t needed = players * kCopyHeapSize;
    RT_LOGF("eight-view", "front end: scene MEM2 heap has %u KB free; own driver models need %u KB%c", free >> 10, needed >> 10, 10);
    if (free < needed + kCopyHeapMargin) {
        return; // (players on one character then share its model: PoseFits shows the picture)
    }
    for (uint32_t p = 0; p < players; ++p) {
        ctx->gpr[3] = kCopyHeapSize;
        ctx->gpr[4] = parent;
        ctx->gpr[5] = 0;
        MKW_GUEST_FUNC(80226AC8)(ctx); // EGG::ExpHeap::Create(size, parent, 0)
        const uint32_t heap = ctx->gpr[3];
        *ctx = saved;
        g_copies[p].heap = IsGuestPointer(heap) ? heap : 0u;
    }
    g_copiesMgr = mgr;
}

bool CopiesLive(uint32_t mgr) { return g_copiesMgr != 0 && g_copiesMgr == mgr && mgr == Memory::Read32(kMenuModelMgrPtr); }
bool HasModelCopy(uint32_t p) { return p < kMaxLocals && g_copies[p].model != 0; }

// Player p's copy out of the scene and (free) its heap emptied for another.
void DropModelCopy(CpuContext* ctx, uint32_t p, bool free) {
    ModelCopy& copy = g_copies[p];
    if (copy.model != 0) {
        const uint32_t director = Memory::Read32(copy.model + 4);
        if (IsGuestPointer(director)) {
            CallGuest1(ctx, MKW_GUEST_FUNC(8055F754), director); // ModelDirector: out of the scene (ScnMgr)
        }
        copy.model = 0;
        copy.character = -1;
    }
    if (copy.head != 0) {
        CallGuest1(ctx, MKW_GUEST_FUNC(8055F754), copy.head); // (a ModelDirector too: out of the scene)
        copy.head = 0;
    }
    if (free && copy.heap != 0) {
        CallGuest1(ctx, MKW_GUEST_FUNC(80226EBC), copy.heap); // EGG::ExpHeap::FreeAll
    }
}

// Player p's own model of `character`, built in their heap: the MenuDriverModel (0 if it can't be). A Mii character
// (24 on) with its Mii (`mii`, a Mii*): its body as the game's Mii builder makes it (MenuDriverModelMgr, USA
// 0x8084DDD8: the same BRRES handle calls with the Mii's character), the array's entry 24 the model's template, and
// its head (MiiHeadsModel, as MenuDriverModelMgr::__ct makes players 1-4's) on that body.
constexpr uint32_t kMiiCharacters = 42; // 24-41: three sizes x outfits A-C x male, female
uint32_t BuildModelCopy(CpuContext* ctx, uint32_t p, uint32_t character, uint32_t mii = 0) {
    const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
    const uint32_t drivers = IsGuestPointer(mgr) ? Memory::Read32(mgr + 20) : 0u;
    const uint32_t array = IsGuestPointer(drivers) ? Memory::Read32(drivers + 4) : 0u;
    const uint32_t holder = Memory::Read32(MKW_GADDR(809C1850)); // model heap holder 0 (MenuDriverModelMgr's)
    const bool isMii = character >= 24;
    if (p >= kMaxLocals || !CopiesLive(mgr) || g_copies[p].heap == 0 || character >= kMiiCharacters || (isMii && !IsGuestPointer(mii)) ||
        !IsGuestPointer(array) || !IsGuestPointer(holder)) {
        return 0;
    }
    DropModelCopy(ctx, p, true);
    const uint32_t heap = g_copies[p].heap;
    const uint32_t entry = array + (isMii ? 24u : character) * kDriverModelBytes;
    const uint32_t shared = Memory::Read32(entry + 4);
    if (!IsGuestPointer(Memory::Read32(entry)) || !IsGuestPointer(shared)) {
        return 0;
    }
    const auto alloc = [&](uint32_t size) {
        const uint32_t block = CallGuest1(ctx, MKW_GUEST_FUNC(80229DE0), size, heap, 4); // operator new(size, heap, 4)
        return IsGuestPointer(block) ? block : 0u;
    };
    const uint32_t allocator = alloc(28);
    const uint32_t model = alloc(kDriverModelBytes);
    const uint32_t director = alloc(76);
    if (allocator == 0 || model == 0 || director == 0) {
        CallGuest1(ctx, MKW_GUEST_FUNC(80226EBC), heap);
        return 0;
    }
    CallGuest1(ctx, MKW_GUEST_FUNC(8020F62C), allocator, heap, 32); // EGG::Allocator::__ct(allocator, heap, 32)
    for (uint32_t k = 0; k < kDriverModelBytes; k += 4) {
        Memory::Write32(model + k, Memory::Read32(entry + k)); // (vtable, character +24, vehicle +20 ...)
    }
    CallGuest1(ctx, MKW_GUEST_FUNC(8055B50C), director, 2, 0); // ModelDirector::__ct(director, 2, 0)
    Memory::Write32(model + 4, director);
    Memory::Write32(model + 12, 0);
    Memory::Write32(model + 16, 0);
    // The build: model heap holder 0's heap and allocator, the allocator global and the current heap all this
    // player's (as the Mii builder; the current heap as the Lakitu banks found ModelDirector needs).
    const uint32_t allocatorGlobal = MKW_GADDR(80386E64);
    const uint32_t oldHeap = Memory::Read32(holder + 16), oldAllocator = Memory::Read32(holder + 24);
    const uint32_t oldGlobal = Memory::Read32(allocatorGlobal);
    Memory::Write32(holder + 16, heap);
    Memory::Write32(holder + 24, allocator);
    Memory::Write32(allocatorGlobal, allocator);
    const uint32_t previous = CallGuest1(ctx, MKW_GUEST_FUNC(80229D74), heap); // EGG::Heap::BecomeCurrentHeap
    // MenuModelBRRESHandle on the guest stack (8 bytes: vtable, file).
    const CpuContext saved = *ctx;
    ctx->gpr[1] = ((ctx->gpr[1] - 0x100u) & ~0xFu) - 0x40u;
    const uint32_t handle = ctx->gpr[1] + 16;
    CallGuest1(ctx, MKW_GUEST_FUNC(8081E284), handle); // MenuModelBRRESHandle::__ct
    bool ok = (CallGuest1(ctx, MKW_GUEST_FUNC(8081E358), handle, character) & 0xFF) != 0; // BindDriverBRRES
    ok = ok && (CallGuest1(ctx, MKW_GUEST_FUNC(8081E78C), handle, director, character) & 0xFF) != 0; // LoadDriverModel
    uint32_t head = 0;
    if (ok && character == kToadette) {
        head = alloc(88);
        if (head != 0) {
            const uint32_t file = ctx->gpr[1] + 8;
            Memory::Write32(file, Memory::Read32(handle + 4));
            const CpuContext saved2 = *ctx;
            ctx->gpr[3] = head;
            ctx->gpr[4] = file;
            ctx->gpr[5] = director;
            ctx->gpr[6] = 1; // (it swings, as the array's)
            MKW_GUEST_FUNC(807DA5C0)(ctx); // ToadetteHair::__ct(ResFile, ModelDirector)
            *ctx = saved2;
        }
        ok = head != 0;
    }
    CallGuest1(ctx, MKW_GUEST_FUNC(8081E29C), handle, 0xFFFFFFFFu); // MenuModelBRRESHandle::__dt
    *ctx = saved;
    // A Mii's head, on this heap too: MiiHeadsModel::__ct(head, 5 (the menu's), body director, character - 24, Mii, 0),
    // with MiiManager +613 set while it is made, as the game sets it around its own (USA 0x8084D9D8).
    if (ok && isMii) {
        head = alloc(112);
        const uint32_t miiMgr = Memory::Read32(MKW_GADDR(809BD710));
        const uint8_t flag = IsGuestPointer(miiMgr) ? Memory::Read8(miiMgr + 613) : 0;
        if (IsGuestPointer(miiMgr)) Memory::Write8(miiMgr + 613, 1);
        if (head != 0) {
            const CpuContext saved2 = *ctx;
            ctx->gpr[3] = head;
            ctx->gpr[4] = 5;
            ctx->gpr[5] = director;
            ctx->gpr[6] = character - 24;
            ctx->gpr[7] = mii;
            ctx->gpr[8] = 0;
            MKW_GUEST_FUNC(807DBD80)(ctx); // MiiHeadsModel::__ct(Mii)
            *ctx = saved2;
        }
        if (IsGuestPointer(miiMgr)) Memory::Write8(miiMgr + 613, flag);
        ok = head != 0;
    }
    CallGuest1(ctx, MKW_GUEST_FUNC(80229D74), previous);
    Memory::Write32(holder + 16, oldHeap);
    Memory::Write32(holder + 24, oldAllocator);
    Memory::Write32(allocatorGlobal, oldGlobal);
    const uint32_t own = ok ? Memory::Read32(director + 40) : 0u;
    if (!IsGuestPointer(own)) {
        RT_LOGF("eight-view", "front end: model %u: own model of character %u not built (load %d)%c", p + 1, character, ok ? 1 : 0, 10);
        g_copies[p].model = model; // (out of the scene if it got in, then freed)
        g_copies[p].head = head;
        DropModelCopy(ctx, p, true);
        return 0;
    }
    Memory::Write32(model + 12, own);
    if (isMii) Memory::Write32(model + 24, character); // (as SetPlayerCharacter sets a slot's model: its on-kart animations')
    Memory::Write32(model + 8, 0xFFFFFFFFu);
    CallGuest1(ctx, MKW_GUEST_FUNC(8082FB78), model, 0xFFFFFFFFu, 1); // MenuDriverModel::SwitchState (as the game's ctor)
    CallGuest1(ctx, MKW_GUEST_FUNC(8082FB78), model, 0xFFFFFFFFu, 0);
    g_copies[p].model = model;
    g_copies[p].character = static_cast<int32_t>(character);
    g_copies[p].head = head;
    RT_LOGF("eight-view", "front end: model %u: own model of character %u%s (model %08x, director %08x flags %08x, heap %u KB free)%c", p + 1,
            character, isMii ? " with its Mii head" : head != 0 ? " with her hair" : "", model, director, Memory::Read32(director + 4),
            CallHeapVirtual(ctx, heap, 36, 4) >> 10, 10);
    return model;
}

// Each frame (MenuModelMgr::Update's hook): the copies' animations, as Update does its array's (vtable +16).
void UpdateModelCopies(CpuContext* ctx, uint32_t mgr) {
    if (!CopiesLive(mgr)) {
        return;
    }
    for (const ModelCopy& copy : g_copies) {
        if (copy.model != 0) {
            CallModelVirtual(ctx, copy.model, 16, 0);
        }
        if (copy.head != 0) {
            CallModelVirtual(ctx, copy.head, 12, 1); // (as MenuDriverModel::Update does a shown Mii's head)
        }
    }
}
// Before each model is drawn (MenuModelMgr::Draw's hook): every copy hidden, as MenuDriverModel::Draw hides its array's
// (vtable +24 with 0); the slot drawn shows its own.
void HideModelCopies(CpuContext* ctx, uint32_t mgr) {
    if (!CopiesLive(mgr)) {
        return;
    }
    for (const ModelCopy& copy : g_copies) {
        if (copy.model != 0) {
            CallModelVirtual(ctx, copy.model, 24, 0);
        }
        if (copy.head != 0) {
            CallGuest1(ctx, MKW_GUEST_FUNC(8055F34C), copy.head, 0); // ModelDirector::ToggleTransparent (as Draw hides heads)
        }
    }
}
// While MenuDriverModel::Draw(drivers, s) draws model p (slot s on p's own Mii model): p's head in the game's head
// array (+72) at s, so Draw shows it with its body, as it shows players 1-4's Mii heads (and not the game's own head
// for slot s, made for the slot's default Mii).
struct HeadSwap {
    uint32_t at = 0, old = 0;
    HeadSwap(uint32_t p, uint32_t drivers, uint32_t s) {
        if (p >= kMaxLocals || g_copies[p].head == 0 || !IsGuestPointer(drivers) || s >= kNativeLocals) return;
        if (g_copies[p].character == static_cast<int32_t>(kToadette)) {
            if (Memory::Read32(drivers + kDriverSlots + s * 12 + 8) != g_copies[p].model) return;
            at = drivers + 80;
            old = Memory::Read32(at);
            Memory::Write32(at, g_copies[p].head);
            return;
        }
        const uint32_t heads = Memory::Read32(drivers + 72);
        if (!IsGuestPointer(heads) || Memory::Read32(drivers + kDriverSlots + s * 12 + 8) != g_copies[p].model) return;
        at = heads + s * 4;
        old = Memory::Read32(at);
        Memory::Write32(at, g_copies[p].head);
    }
    ~HeadSwap() {
        if (at != 0) Memory::Write32(at, old);
    }
    HeadSwap(const HeadSwap&) = delete;
    HeadSwap& operator=(const HeadSwap&) = delete;
};
} // namespace

// Players 5-8's bank in (their slots, renderer blocks and textures where players 1-4's are) or out.
void EightViewMenuModelsB(bool on) {
    if (on == Bank().in || (on && !BankReady())) {
        return;
    }
    if (on) {
        const uint32_t renderer = ModelRendererPage();
        if (renderer != 0 && !Bank().rendererCopied) {
            for (uint32_t k = 0; k < kBankBytes; ++k) {
                Bank().renderer[k] = Memory::Read8(renderer + kRendererBlocks + k);
            }
            Bank().rendererCopied = true;
        }
        Bank().inRenderer = Bank().rendererCopied ? renderer : 0;
        Memory::Write32(Bank().mgr + 36, Bank().textures + 16 * (g_curBank + 1)); // texture [slot] = this bank's players'
    } else {
        Memory::Write32(Bank().mgr + 36, Bank().gameTextures);
    }
    SwapDriverSlots();
    SwapKartRecords();
    if (Bank().inRenderer != 0) {
        SwapBytes(Bank().inRenderer + kRendererBlocks, Bank().renderer);
        if (on) {
            // Players 5-8's characters in their renderer blocks (+0 of each), whenever the blocks were
            // first copied (from players 1-4's, if the renderer page came later than their picks): later
            // pages' pictures (NoteModelControl) ask the block which character to show.
            for (uint32_t s = 0; s < BankPlayers() && BankFirst() + s < kExtraLocals; ++s) {
                const int32_t character = g_names.modelCharacter[BankFirst() + s];
                if (character >= 0) {
                    Memory::Write32(Bank().inRenderer + kRendererBlocks + s * 12, static_cast<uint32_t>(character));
                }
            }
        }
    }
    if (!on) {
        Bank().inRenderer = 0;
    }
    Bank().in = on;
}

// The model bank of one of the character or team select's extra model controls (players 9-12's: bank 2), else 0.
uint32_t TeamExtraModelBank(uint32_t control); // Part 4b
uint32_t ExtraModelBank(uint32_t control) {
    for (uint32_t i = 0; i < g_names.model.size(); ++i) {
        if (g_names.model[i] != 0 && g_names.model[i] == control) {
            return i / kNativeLocals;
        }
    }
    return TeamExtraModelBank(control);
}
bool IsTeamExtraModel(uint32_t control); // Part 4b: players 5-8's models on the team select
bool IsExtraModelControl(uint32_t control) {
    if (IsTeamExtraModel(control)) {
        return true;
    }
    for (uint32_t c : g_names.model) {
        if (c != 0 && c == control) {
            return true;
        }
    }
    return false;
}

// MenuModelMgr::Init(mgr, count, ...) (USA 0x805B3238): bank 1 starts as a copy of the game's slots,
// and 4 more textures are made the way Init makes its own (TextureHolder(256, 256, RGB5A3)).
void InitModelBanks(CpuContext* ctx, uint32_t mgr);
extern "C" void MenuModelMgr_Init_8059e250(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    MKW_GUEST_NEXT(8059E250)(ctx);
    g_banks = {};
    InitModelBanks(ctx, mgr);
    InitModelCopies(ctx, mgr); // (after the kart heaps: they come first)
}
REGISTER_NATIVE_WRAPPER_AS(0x8059E250, MenuModelMgr_Init_8059e250, "MenuModelMgr_Init_8059e250");

void InitModelBanks(CpuContext* ctx, uint32_t mgr) {
    const uint32_t extras = ExtraPlayers();
    if (extras == 0 || !InFiveToEightMenus() || mgr != Memory::Read32(kMenuModelMgrPtr) ||
        Memory::Read8(mgr + 33) != kNativeLocals) {
        return;
    }
    const uint32_t drivers = Memory::Read32(mgr + 20);
    const uint32_t game = Memory::Read32(mgr + 36);
    if (!IsGuestPointer(drivers) || !IsGuestPointer(game)) {
        return;
    }
    // Bank 2 (players 9-12) too in a 9-12 player game: 4 more textures, models 8-11.
    const uint32_t banks = [] {
        const BankScope second(1);
        return BankPlayers() > 0 ? 2u : 1u;
    }();
    const CpuContext saved = *ctx;
    ctx->gpr[1] = ((ctx->gpr[1] - 0x100u) & ~0xFu) - 0x100u;
    ctx->gpr[3] = kMaxLocals * 4;
    MKW_GUEST_FUNC(80229DF0)(ctx); // new[]
    const uint32_t textures = ctx->gpr[3];
    bool ok = IsGuestPointer(textures);
    for (uint32_t i = 0; ok && i < kNativeLocals; ++i) {
        Memory::Write32(textures + i * 4, Memory::Read32(game + i * 4));
    }
    for (uint32_t i = 0; ok && i < kNativeLocals * banks; ++i) {
        ctx->gpr[3] = 40;
        MKW_GUEST_FUNC(80229DCC)(ctx); // new
        const uint32_t holder = ctx->gpr[3];
        if (!IsGuestPointer(holder)) {
            ok = false;
            break;
        }
        ctx->gpr[4] = 256;
        ctx->gpr[5] = 256;
        ctx->gpr[6] = 5;
        ctx->gpr[7] = 0;
        MKW_GUEST_FUNC(80563CE4)(ctx); // TextureHolder::__ct
        Memory::Write32(textures + (kNativeLocals + i) * 4, holder);
    }
    *ctx = saved;
    if (!ok) {
        RT_LOGF("eight-view", "menu: no textures for players 5-%u's models%c", kNativeLocals * (banks + 1), 10);
        return;
    }
    for (uint32_t b = 0; b < banks; ++b) {
        const BankScope bank(b);
        Bank().mgr = mgr;
        Bank().textures = textures;
        Bank().gameTextures = game;
        for (uint32_t k = 0; k < kBankBytes; ++k) {
            Bank().driver[k] = Memory::Read8(drivers + kDriverSlots + k);
        }
        RT_LOGF("eight-view", "menu: models for players %u-%u in model bank %u%c", 5 + BankFirst(), 4 + BankFirst() + BankPlayers(),
                b + 1, 10);
        InitExtraKarts(ctx, mgr, BankPlayers());
    }
}

// MenuModelMgr::Update(mgr) (USA 0x805B3490): MenuDriverModel::Update turns every character model's
// animation off and then each slot's model on (vtable +20); players 5-8's models are turned on too
// (and Toadette's hair, as the game does for her), then bank 1's kart records update (UpdateExtraKarts).
void UpdateBankModels(CpuContext* ctx, uint32_t mgr);
extern "C" void MenuModelMgr_Update_8059e4a8(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    OffKartsBeforeLoad(ctx, mgr); // (players 1-4's)
    MKW_GUEST_NEXT(8059E4A8)(ctx);
    TwoScreenCanvasUpdate(); // (menu_extra_players.part.h: the per-TV pick pages' canvas)
    UpdateModelCopies(ctx, mgr);
    for (uint32_t b = 0; b < kExtraPlayerBanks; ++b) {
        const BankScope bank(b);
        UpdateBankModels(ctx, mgr);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x8059E4A8, MenuModelMgr_Update_8059e4a8, "MenuModelMgr_Update_8059e4a8");

// The current bank's part of MenuModelMgr::Update.
void UpdateBankModels(CpuContext* ctx, uint32_t mgr) {
    if (mgr != Bank().mgr || Bank().in || !BankReady() || Memory::Read8(mgr + 32) == 0) {
        return;
    }
    if (!Bank().picksPut && !FrontEndLeaving()) { // (the picks just stored are the race's: this menu is on its way out)
        PutEarlierPicks(ctx);
    }
    const uint32_t drivers = DriverModels();
    const CpuContext saved = *ctx;
    SwapDriverSlots();
    for (uint32_t s = 0; s < BankPlayers(); ++s) {
        const uint32_t slot = drivers + kDriverSlots + s * 12;
        const uint32_t character = Memory::Read32(slot);
        const uint32_t model = Memory::Read32(slot + 8);
        const uint32_t player = kNativeLocals + BankFirst() + s;
        const bool ownMii = character >= kFirstMiiCharacter && player < kMaxLocals && g_copies[player].head != 0 &&
                            g_copies[player].model == model;
        if ((character >= kFirstMiiCharacter && !ownMii) || !IsGuestPointer(model) || Memory::Read32(model + 4) == 0) {
            continue;
        }
        const uint32_t fn = Memory::Read32(Memory::Read32(model) + 20);
        if (IsGuestPointer(fn)) {
            ctx->gpr[3] = model;
            ctx->gpr[4] = 1;
            ctx->gpr[12] = fn;
            ctx->ctr = fn;
            InvokeIndirectCpu(fn, ctx);
        }
        const uint32_t hair = character == 13 ? Memory::Read32(drivers + 76) : 0;
        if (IsGuestPointer(hair)) {
            const uint32_t hairFn = Memory::Read32(Memory::Read32(hair) + 12);
            if (IsGuestPointer(hairFn)) {
                ctx->gpr[3] = hair;
                ctx->gpr[4] = 1;
                ctx->gpr[12] = hairFn;
                ctx->ctr = hairFn;
                InvokeIndirectCpu(hairFn, ctx);
            }
        }
    }
    SwapDriverSlots();
    *ctx = saved;
    UpdateExtraKarts(ctx);
    // A slot whose kart models are built but none is chosen (players 9-12: they picked their vehicles on their round's
    // pages, never this bank's; players 5-8 after "Next race") gets its pick's vehicle, as the vehicle select would
    // ask: MenuModelMgr::RequestKartModel(mgr, slot, vehicle) -> MenuKartModelMgr::SetKartModel, with this bank in.
    std::array<uint32_t, kExtraLocals> vehicles{};
    if (Bank().karts && EightViewPicksForRace(nullptr, &vehicles)) {
        for (uint32_t s = 0; s < BankPlayers(); ++s) {
            const uint8_t* record = Bank().kart.data() + s * 16;
            if (record[4] == 0xFF && record[9] != 0) {
                EightViewMenuModelsB(true);
                ctx->gpr[3] = mgr;
                ctx->gpr[4] = s;
                ctx->gpr[5] = vehicles[BankFirst() + s];
                MKW_GUEST_FUNC(8059E580)(ctx); // MenuModelMgr::RequestKartModel
                *ctx = saved;
                EightViewMenuModelsB(false);
            }
        }
    }
}

// MenuModelMgr::Draw(mgr, i) (USA 0x805B34E4): for i 4-7, players 5-8's slot i-4 with their kart
// (bank 1's record i-4; players 1-4's karts hidden). MenuKartModelMgr::Draw only shows or hides its own
// records, and the last kart shown stays visible, so for i 0-3 players 5-8's karts are hidden first.
extern "C" void MenuModelMgr_Draw_8059e4fc(CpuContext* ctx) {
    const uint32_t mgr = ctx->gpr[3];
    const uint32_t index = ctx->gpr[4];
    HideModelCopies(ctx, mgr); // (players' own models: shown only in their own slot's draw)
    const auto gameDraw = [&] { // (players 1-4's slot `index`, its own Mii model's head with it)
        const HeadSwap swap(index, Memory::Read32(mgr + 20), index);
        MKW_GUEST_NEXT(8059E4FC)(ctx);
    };
    // Index 4-7: bank 1's slot index-4 (players 5-8); 8-11: bank 2's (players 9-12).
    const uint32_t bankOfIndex = index >= kNativeLocals ? (index - kNativeLocals) / kNativeLocals : 0u;
    bool any = false;
    for (uint32_t b = 0; b < kExtraPlayerBanks; ++b) {
        const BankScope bank(b);
        any = any || (mgr == Bank().mgr && !Bank().in && BankReady());
    }
    if (index >= kMaxLocals || !any || Memory::Read8(mgr + 32) == 0 ||
        (index >= kNativeLocals && [&] { const BankScope bank(bankOfIndex); return mgr != Bank().mgr || Bank().in || !BankReady(); }())) {
        gameDraw();
        return;
    }
    const uint32_t karts = Memory::Read32(mgr + 24);
    const auto drawKarts = [&](uint32_t which) {
        ctx->gpr[3] = karts;
        ctx->gpr[4] = which;
        MKW_GUEST_FUNC(808331C4)(ctx); // MenuKartModelMgr::Draw (0xFF: none)
    };
    const CpuContext saved = *ctx;
    // Every bank's karts but the one drawn now hidden first (the last kart shown stays visible).
    const auto hideBank = [&](uint32_t b) {
        const BankScope bank(b);
        if (Bank().karts && Bank().mgr == mgr && IsGuestPointer(karts)) {
            SwapKartRecords();
            drawKarts(0xFF);
            SwapKartRecords();
            *ctx = saved;
        }
    };
    if (index < kNativeLocals) {
        for (uint32_t b = 0; b < kExtraPlayerBanks; ++b) {
            hideBank(b);
        }
        gameDraw();
        return;
    }
    for (uint32_t b = 0; b < kExtraPlayerBanks; ++b) {
        if (b != bankOfIndex) {
            hideBank(b);
        }
    }
    const BankScope bank(bankOfIndex);
    const uint32_t drivers = DriverModels();
    SwapDriverSlots();
    const uint32_t s = (index - kNativeLocals) % kNativeLocals;
    if (IsGuestPointer(Memory::Read32(drivers + kDriverSlots + s * 12 + 8))) {
        ctx->gpr[3] = drivers;
        ctx->gpr[4] = s;
        const HeadSwap swap(index, drivers, s);
        MKW_GUEST_FUNC(80830A80)(ctx); // MenuDriverModel::Draw
    }
    SwapDriverSlots();
    if (IsGuestPointer(karts)) {
        drawKarts(0xFF); // players 1-4's
        if (Bank().karts) {
            SwapKartRecords();
            drawKarts(s); // this bank's player s
            SwapKartRecords();
        }
    }
    *ctx = saved;
}
REGISTER_NATIVE_WRAPPER_AS(0x8059E4FC, MenuModelMgr_Draw_8059e4fc, "MenuModelMgr_Draw_8059e4fc");

// RendererMenu::DrawModels(renderer) (USA 0x80595044): 4 more models into the 4 more textures.
bool FrontEndModelsIdle(); // menu_front_end_models.part.h (included after this part)
extern "C" void RendererMenu_DrawModels_8059ed68(CpuContext* ctx) {
    if (FrontEndModelsIdle()) { // the front end off its Characters page: no driver models drawn (or copied)
        const uint32_t mgr = Memory::Read32(kMenuModelMgrPtr);
        const uint8_t count = Memory::Read8(mgr + 33);
        Memory::Write8(mgr + 33, 0);
        MKW_GUEST_NEXT(8059ED68)(ctx);
        Memory::Write8(mgr + 33, count);
        return;
    }
    if (Bank().in || !BankReady()) {
        MKW_GUEST_NEXT(8059ED68)(ctx);
        return;
    }
    const uint32_t mgr = Bank().mgr;
    const uint8_t count = Memory::Read8(mgr + 33);
    // Models 4-7 (bank 1), and 8-11 when bank 2 is there (a 9-12 player game).
    const bool second = [&] { const BankScope bank(1); return Bank().mgr == mgr && !Bank().in && BankReady(); }();
    Memory::Write32(mgr + 36, Bank().textures);
    Memory::Write8(mgr + 33, static_cast<uint8_t>(second ? kMaxLocals : kNativeLocals + std::min<uint32_t>(ExtraPlayers(), kExtraLocals)));
    MKW_GUEST_NEXT(8059ED68)(ctx);
    Memory::Write8(mgr + 33, count);
    Memory::Write32(mgr + 36, Bank().gameTextures);
}
REGISTER_NATIVE_WRAPPER_AS(0x8059ED68, RendererMenu_DrawModels_8059ed68, "RendererMenu_DrawModels_8059ed68");

// MenuModelMgr::DestroyInstance (USA 0x805B3034): the bank goes with the scene's models (the textures'
// memory is the scene's). The game's texture array goes back first, for its destructor; players 5-8's
// karts go out of the scene and out of kart holders 4-7 (FreeExtraKarts).
extern "C" void MenuModelMgr_DestroyInstance_8059e04c(CpuContext* ctx) {
    // Players' own models forgotten: they go with the scene and its heaps, as the Mii models do. (Taking their
    // directors out of the scene here touched a scene already being torn down: MenuScene::OnExit, a NULL ScnMdl.)
    g_copies = {};
    g_copiesMgr = 0;
    for (uint32_t b = 0; b < kExtraPlayerBanks; ++b) {
        const BankScope bank(b);
        EightViewMenuModelsB(false);
        FreeExtraKarts(ctx);
    }
    g_banks = {};
    MKW_GUEST_NEXT(8059E04C)(ctx);
}
REGISTER_NATIVE_WRAPPER_AS(0x8059E04C, MenuModelMgr_DestroyInstance_8059e04c, "MenuModelMgr_DestroyInstance_8059e04c");

// DriverModelControl::OnUpdate(control) (USA 0x80636688): players 5-8's with their bank in.
extern "C" void DriverModelControl_OnUpdate_805f356c(CpuContext* ctx) {
    const bool extra = IsExtraModelControl(ctx->gpr[3]);
    const BankScope bank(ExtraModelBank(ctx->gpr[3]));
    if (extra) {
        EightViewMenuModelsB(true);
    }
    MKW_GUEST_NEXT(805F356C)(ctx);
    if (extra) {
        EightViewMenuModelsB(false);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x805F356C, DriverModelControl_OnUpdate_805f356c, "DriverModelControl_OnUpdate_805f356c");
