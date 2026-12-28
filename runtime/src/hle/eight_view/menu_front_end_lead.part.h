// Part of our front end (menu_front_end.part.h includes it): who may press what (doc 119 section 7; the user, Dec 27: "one
// person guiding"). The one place for it: a press that moves the whole group asks GroupPress, everything else is a player's
// own. The leader (group_lead.h) is player 1, unless they left.
//   The leader's: the rules (change, close, start), Go, Players, End; B a page back for everyone (Standings, Courses, the
//   first step of Characters & Vehicles, Teams, Screens); closing the Players screen; carrying on without a lost controller
//   (theirs lost: the next one's). The mouse is the host's: what it does to the group counts as the leader's.
//   Everyone's: their name, character, vehicle, drift, team, TV and vote, taking those back, and leaving on Join with B. The
//   leader's B on Join is held for a second, so that a slip doesn't hand the group over; with their pointer on someone
//   else's box the same hold takes that player out (they walked off with their controller on).
uint32_t SeatsIn(); // menu_front_end_cups.part.h: with sudden death's, also who sits out
bool SuddenOn();
bool CupUnderWay();
std::string PadKey(uint32_t port); // menu_front_end_tags.part.h
bool LobbyLeave(uint32_t port);
bool PointersUp();
int LeadersPointerOn(); // menu_front_end_pointer.part.h: the player whose box it is on, not their own; -1 none

group_lead::Lead g_lead;
constexpr uint32_t kLeaveHold = 60; // frames of B
uint32_t g_leaveHeld = 0;           // (0: not holding)
uint32_t g_leaveWho = 31;           // who leaves at its end

// The leader's seat, 31 with nobody in.
uint32_t Picker() {
    const int seat = g_lead.Seat(SeatsIn());
    return seat >= 0 ? static_cast<uint32_t>(seat) : 31u;
}
bool Leads(uint32_t port) { return port == Picker(); }
// Who would lead of these seats (one of them has to press, with the leader's controller gone).
uint32_t LeadAmong(uint32_t seats) {
    const int seat = g_lead.Seat(seats);
    return seat >= 0 ? static_cast<uint32_t>(seat) : 31u;
}
// A press for the whole group: the leader's counts; anyone else's makes the dull sound (`quiet`: nothing) and does nothing.
bool GroupPress(uint32_t port, const char* what, bool quiet = false) {
    if (Leads(port)) return true;
    if (!quiet) Sfx(kSndCant, port);
    RT_LOGF("eight-view", "front end: player %u's %s: only player %u's counts%c", port + 1, what, Picker() + 1, 10);
    return false;
}
void LeadUpdate(bool now = true) { // (now: someone has come or gone; else each half second, for a controller that changed)
    static uint32_t s_seat = 31, s_in = 0, s_frames = 0;
    const uint32_t in = SeatsIn();
    if (!now && in == s_in && ++s_frames < 30) return;
    s_in = in;
    s_frames = 0;
    if (in == 0 && !CupUnderWay()) g_lead.Reset();
    g_lead.Update(in, [](uint32_t seat) { return g_fe.goneFor[seat] != 0 ? std::string() : PadKey(seat); });
    if (const uint32_t now = Picker(); now != s_seat) {
        s_seat = now;
        if (now < PAD_MAX_CONTROLLERS) RT_LOGF("eight-view", "front end: player %u leads%c", now + 1, 10);
    }
}
void SwapLead(uint32_t a, uint32_t b) { g_lead.Swap(a, b); }
// The leader's B on Join went down (LobbyPress): it counts once held.
void LeaveHoldStart() {
    const int other = LeadersPointerOn();
    g_leaveWho = other >= 0 ? static_cast<uint32_t>(other) : Picker();
    g_leaveHeld = 1;
}
void LeaveHoldStep(const PADStatus* statuses, bool waiting) {
    if (g_leaveHeld == 0) return;
    const uint32_t port = Picker();
    const int other = LeadersPointerOn(); // (moved off the box it began on: called off)
    if ((other >= 0 ? static_cast<uint32_t>(other) : port) != g_leaveWho || waiting || !PointersUp() || port >= PAD_MAX_CONTROLLERS || statuses[port].err != PAD_ERR_NONE || (statuses[port].button & PAD_BUTTON_B) == 0) {
        g_leaveHeld = 0;
        return;
    }
    if (++g_leaveHeld < kLeaveHold) return;
    g_leaveHeld = 0;
    if (g_leaveWho != port) RT_LOGF("eight-view", "front end: player %u takes player %u out%c", port + 1, g_leaveWho + 1, 10);
    (void)LobbyLeave(g_leaveWho);
}
