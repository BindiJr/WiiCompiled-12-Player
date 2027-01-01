// Part of eight_view_mode.cpp, included from main_menu.part.h: the main menu with our front end on (the user, Jan 1, 2027:
// "bring back the base game main menu", one Multiplayer button and one Online button). The game's own page and boxes:
//   Single Player        the game's own menus;
//   Multiplayer          one button, 2-12 Players: our Join page (section 0x54);
//   Online (Nintendo WFC) one button. It turns the bottom boxes into Host and Join (the top two go away); B turns them back.
//                        Host opens the link and goes to our Join page; Join asks for the other PC's address first
//                        (menu_front_end_address.part.h), doc 130 section 10;
//   Mario Kart Channel   the game's own.
// The big button is the game's: Single Player's for Multiplayer (it has words), the Channel's for Online (it has none), each
// with its box's part of the menu's movie (thp/title/top_menu.thp). The box's other buttons are built as ever, and then
// hidden and out of the cursor's way, so the page finds all it expects. MKW_FRONT_END=0: the page as before.
namespace front_end {
void ChangeSectionTo(CpuContext* ctx, uint32_t section); // menu_front_end.part.h, as the next
bool On();                                     // menu_front_end.part.h
void JoinOnArrival(uint32_t port);             // menu_front_end.part.h
void AskAddressOnArrival();                    // menu_front_end_address.part.h
} // namespace front_end
uint32_t EightViewCustomMessage(uint32_t styleMessage, const char* text); // menu_texts.part.h
void EightViewTitleWords(CpuContext* ctx, const char* text); // menu_extra_players.part.h
bool RaceLinkOpen(uint32_t side, const char* host); // race_link_plan.h
bool RaceLinkPossible();

namespace {
constexpr uint32_t kAnyPlayers = 15; // (a made text, as 13 and 14: "2-12")
constexpr uint32_t kControlHidden = 0x80;
constexpr uint32_t kBoxMulti = 1, kBoxOnline = 2, kBoxChannel = 3;
constexpr uint32_t kIdMulti = 1, kIdOnline = 4, kIdChannel = 6;
constexpr uint32_t kLicenseButton = 3252; // the page's License Settings button
constexpr uint32_t kTitleOnline = 0x7DD, kTitleChannel = 0x7DE;

struct OurMainMenu {
    int box = -1;            // being built
    uint32_t loaded = 0;     // its buttons so far
    uint32_t cropped = 0;
    uint32_t dir = 0, singleControl = 0, singleVariant = 0; // the names Single Player's button was loaded with
    uint32_t page = 0;
    bool online = false;     // the boxes are Host and Join
    float up = 0;            // and so much higher than they were
    const char* line = "";   // the instruction line to be made (kAnyPlayers)
};
OurMainMenu g_ours;

bool GuestTextIs(uint32_t at, const char* text) {
    for (uint32_t i = 0;; ++i) {
        if (Memory::Read8(at + i) != static_cast<uint8_t>(text[i])) return false;
        if (text[i] == 0) return true;
    }
}
// One of the page's names, which lie close to each other in the game.
uint32_t NameNear(uint32_t near, const char* text) {
    for (uint32_t d = 0; d < 0x600; ++d) {
        for (const uint32_t at : {near + d, near - d}) {
            if (GuestTextIs(at, text)) return at;
        }
    }
    return 0;
}
void OursLoad(CpuContext* ctx) { // PushButton::Load(button, dir, control, variant, player flags, ...)
    if (g_ours.box == 0) {
        g_ours.singleControl = ctx->gpr[5];
        g_ours.singleVariant = ctx->gpr[6];
        return;
    }
    if (g_ours.box != static_cast<int>(kBoxMulti) && g_ours.box != static_cast<int>(kBoxOnline)) return;
    if (g_ours.loaded++ != 0) {
        ctx->gpr[7] = 0; // (nobody's: hidden below)
        return;
    }
    const bool multi = g_ours.box == static_cast<int>(kBoxMulti);
    const uint32_t control = multi ? g_ours.singleControl : NameNear(g_ours.singleControl, "TopMenuChannel");
    const uint32_t variant = multi ? g_ours.singleVariant : NameNear(g_ours.singleVariant, "ButtonChannel");
    if (control != 0 && variant != 0) {
        ctx->gpr[5] = control;
        ctx->gpr[6] = variant;
    } else {
        RT_LOGF("eight-view", "main menu: NO BIG BUTTON for box %d%c", g_ours.box, 10);
    }
}
void OursCrop(CpuContext* ctx) { // LayoutUIControl::CropMovie(button, pane, top, bottom, left, right)
    const bool multi = g_ours.box == static_cast<int>(kBoxMulti);
    if ((!multi && g_ours.box != static_cast<int>(kBoxOnline)) || g_ours.cropped++ != 0) return;
    const double whole[4] = {multi ? 0.0 : 0.5, multi ? 0.5 : 1.0, multi ? 0.5 : 0.0, multi ? 1.0 : 0.5};
    for (uint32_t i = 0; i < 4; ++i) ctx->fpr[1 + i].d = whole[i];
}
void OursSetMessage(CpuContext* ctx, uint32_t control, uint32_t message) {
    const CpuContext saved = *ctx;
    ctx->gpr[3] = control, ctx->gpr[4] = message, ctx->gpr[5] = 0;
    MKW_GUEST_FUNC(8063DDB4)(ctx); // LayoutUIControl::SetMessage
    *ctx = saved;
}
uint32_t OursBox(uint32_t box) { return g_ours.page + kMainMenuGroups + box * kMainMenuGroupSize; }
uint32_t OursButton(uint32_t id) { return Memory::Read32(g_ours.page + kMainMenuButtons + 4 * id); }
void OursShow(CpuContext* ctx, uint32_t button, bool on) {
    if (!IsGuestPointer(button)) return;
    Memory::Write8(button + kControlHidden, on ? 0 : 1);
    const CpuContext saved = *ctx;
    ctx->gpr[3] = button, ctx->gpr[4] = on ? 1u : 0u;
    MKW_GUEST_FUNC(805BDBD4)(ctx); // PushButton::SetPlayerBitfield
    *ctx = saved;
}
// Online: the top boxes and License Settings go away, the bottom ones are Host and Join; and back.
void OursOnline(CpuContext* ctx, bool on) {
    g_ours.online = on;
    for (const uint32_t box : {0u, kBoxMulti}) Memory::Write8(OursBox(box) + kControlHidden, on ? 1 : 0);
    OursShow(ctx, OursButton(0), !on);
    OursShow(ctx, OursButton(kIdMulti), !on);
    OursShow(ctx, Memory::Read32(g_ours.page + kLicenseButton), !on);
    // (Halfway up, where the four boxes' middle was.)
    const float up = on ? 0.5f * (Memory::ReadFloat32(OursBox(0) + kControlPos + 4) - Memory::ReadFloat32(OursBox(kBoxOnline) + kControlPos + 4)) : 0.0f;
    const auto lift = [&](uint32_t control, uint32_t from) { // (its copies: menu_screen_panels.part.h MovePlace)
        for (uint32_t at = control + from; at <= control + 0x50; at += at == control + 8 ? 0x18 : 0x30) Memory::WriteFloat32(at, Memory::ReadFloat32(at) + up - g_ours.up);
    };
    lift(OursBox(kBoxOnline), 8), lift(OursBox(kBoxChannel), 8);
    lift(OursButton(kIdOnline), 0x20), lift(OursButton(kIdChannel), 0x20);
    g_ours.up = up;
    EightViewTitleWords(ctx, on ? "Online" : nullptr);
    OursSetMessage(ctx, OursBox(kBoxOnline), EightViewCustomMessage(kTitleOnline, on ? "Host" : "Online"));
    OursSetMessage(ctx, OursBox(kBoxChannel), on ? EightViewCustomMessage(kTitleOnline, "Join") : kTitleChannel);
}
// The instruction line, by way of the 4P button's.
void OursLine(CpuContext* ctx, uint32_t page, uint32_t button, const char* line) {
    const uint32_t id = Memory::Read32(button + kPushButtonId);
    const CpuContext saved = *ctx;
    g_ours.line = line;
    g_instructionPlayers = kAnyPlayers;
    Memory::Write32(button + kPushButtonId, 3);
    ctx->gpr[3] = page, ctx->gpr[4] = button, ctx->gpr[5] = 0;
    MKW_GUEST_NEXT(8085151C)(ctx);
    Memory::Write32(button + kPushButtonId, id);
    g_instructionPlayers = 0;
    *ctx = saved;
}
// To our page (section 0x54), as the 4 Players button goes; `id`: the button the cursor comes back on.
void OursGo(CpuContext* ctx, uint32_t button, uint32_t id) {
    const uint32_t was = Memory::Read32(button + kPushButtonId);
    const CpuContext saved = *ctx;
    g_menuPlayers = 4, g_twelvePick = 0, g_lastExtraButton = -1;
    Memory::Write32(button + kPushButtonId, 3);
    MKW_GUEST_NEXT(8085110C)(ctx);
    Memory::Write32(button + kPushButtonId, was);
    const uint32_t mgr = Memory::Read32(MKW_ADDR(kSectionMgrInstance));
    const uint32_t params = IsGuestPointer(mgr) ? Memory::Read32(mgr + 0x98) : 0;
    if (IsGuestPointer(params)) Memory::Write32(params + 296, id);
    *ctx = saved;
    front_end::JoinOnArrival(0);
}
bool OursHasLicense() {
    const uint32_t save = Memory::Read32(MKW_ADDR(kSaveManagerInstance));
    const uint32_t raw = IsGuestPointer(save) ? Memory::Read32(save + 20) : 0;
    const int32_t n = IsGuestPointer(save) ? static_cast<int16_t>(Memory::Read16(save + 54)) : -1;
    return IsGuestPointer(raw) && n >= 0 && n < 4 && Memory::Read32(raw + static_cast<uint32_t>(n) * 0x8CC0 + 8) == 0x524B5044u; // "RKPD"
}

// The page's parts, as its hooks below call them. True: done here.
bool OursCreate(CpuContext* ctx) {
    if (!front_end::On()) return false;
    const uint32_t page = ctx->gpr[3], box = ctx->gpr[4];
    if (box == 0) g_ours = {};
    g_ours.page = page;
    g_ours.box = static_cast<int>(box);
    g_ours.loaded = g_ours.cropped = 0;
    MKW_GUEST_NEXT(80850580)(ctx);
    g_ours.box = -1;
    const CpuContext saved = *ctx;
    if (box == kBoxMulti || box == kBoxOnline) {
        const uint32_t first = box == kBoxMulti ? kIdMulti : kIdOnline, last = box == kBoxMulti ? 3u : 5u;
        for (uint32_t id = first + 1; id <= last; ++id) { // (the page looks a button up by the one last clicked)
            OursShow(ctx, OursButton(id), false);
            Memory::Write32(page + kMainMenuButtons + 4 * id, OursButton(first));
        }
        if (box == kBoxMulti) OursSetMessage(ctx, OursButton(first), kExtraMessageBase + kAnyPlayers);
        else {
            OursSetMessage(ctx, OursButton(first), EightViewCustomMessage(kTitleOnline, " ")); // (the layout's own words: the Channel's)
            OursSetMessage(ctx, OursBox(box), EightViewCustomMessage(kTitleOnline, "Online"));
        }
        RT_LOGF("eight-view", "main menu: one %s button%c", box == kBoxMulti ? "Multiplayer" : "Online", 10);
    }
    *ctx = saved;
    return true;
}
bool OursClick(CpuContext* ctx) {
    if (!front_end::On()) return false;
    const uint32_t page = ctx->gpr[3], button = ctx->gpr[4];
    const uint32_t id = IsGuestPointer(button) ? Memory::Read32(button + kPushButtonId) : 0;
    if (id == 0 && !OursHasLicense()) { // (a new save: the game needs one to keep the times and trophies in)
        RT_LOGF("eight-view", "main menu: no license yet: the game's license page first%c", 10);
        MKW_GUEST_NEXT(808516AC)(ctx);
        return true;
    }
    if (id == kIdMulti) {
        OursGo(ctx, button, kIdMulti);
        return true;
    }
    if (id == kIdOnline && !g_ours.online) {
        if (!RaceLinkPossible()) {
            OursLine(ctx, page, button, "Online needs the American disc.");
            return true;
        }
        OursOnline(ctx, true);
        OursLine(ctx, page, button, "Others call this PC.");
        RT_LOGF("eight-view", "main menu: Online: Host and Join%c", 10);
        return true;
    }
    if (g_ours.online && id == kIdOnline) {
        if (!RaceLinkOpen(0, nullptr)) {
            OursLine(ctx, page, button, "Another game on this PC is hosting already.");
            return true;
        }
        OursGo(ctx, button, kIdOnline);
        return true;
    }
    if (g_ours.online && id == kIdChannel) {
        front_end::AskAddressOnArrival();
        OursGo(ctx, button, kIdOnline);
        return true;
    }
    g_menuPlayers = 0, g_twelvePick = 0, g_lastExtraButton = -1;
    MKW_GUEST_NEXT(8085110C)(ctx);
    return true;
}
bool OursSelect(CpuContext* ctx) {
    if (!front_end::On()) return false;
    const uint32_t button = ctx->gpr[4];
    const uint32_t id = IsGuestPointer(button) ? Memory::Read32(button + kPushButtonId) : 0;
    const char* const line = id == kIdMulti                     ? "Race or battle with 2 to 12 players."
                             : id == kIdOnline && g_ours.online ? "Others call this PC."
                             : id == kIdOnline                  ? "Race with friends somewhere else."
                             : id == kIdChannel && g_ours.online ? "Call the PC that hosts."
                                                                : nullptr;
    if (line != nullptr) OursLine(ctx, ctx->gpr[3], button, line);
    else MKW_GUEST_NEXT(8085151C)(ctx);
    return true;
}
bool OursBack(CpuContext* ctx) {
    if (!front_end::On()) return false;
    if (!g_ours.online) {
        if (!OursHasLicense()) return false; // (the game's: its license select)
        front_end::ChangeSectionTo(ctx, 0x3F); // the title, without the license select on the way back either
        return true;
    }
    OursOnline(ctx, false);
    MoveCursorTo(ctx, OursButton(kIdOnline));
    OursLine(ctx, ctx->gpr[3], OursButton(kIdOnline), "Race with friends somewhere else.");
    return true;
}
} // namespace
