// The Players screen (doc 115 section 7.3): everyone looks round the name tags at once, each with their own cursor, on one
// TV or two. Its rules only: no page, no game and no files here, so the unit test (tests/players_page_tests.cpp) runs the
// code the game does. hle/eight_view/menu_front_end_players.part.h feeds it the presses and does what it asks.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace players_page {
constexpr uint32_t kPlayers = 12;
constexpr int kRows = 6;               // rows of cards a page
constexpr int kListRows = 8;           // deleted names a page, in the panel
constexpr uint32_t kFlipHold = 20;     // frames after a page flips with no A and no other flip
constexpr uint32_t kPanelStay = 120;   // the panel stays this long on one player
constexpr uint32_t kButtonsIdle = 600; // on the panel's buttons with no press: back to the names
constexpr uint32_t kKeysIdle = 1800;   // a rename with no press: called off
constexpr uint32_t kDeleteHold = 120;  // A held on Delete
constexpr uint32_t kSayFor = 210;

struct Name {
    std::string id, name;
    int seat = -1; // who is using it tonight (a port), -1 nobody
};
enum class Zone : uint8_t {
    Off,     // no cursor: A puts it back
    Names,   // on a card
    Buttons, // on the panel's Rename and Delete
    Confirm, // "Delete Riley?"
    Keys,    // the name keyboard
    Deleted, // the panel's list of deleted names
};
enum class Dir : uint8_t { Up, Down, Left, Right };
// What a press did, for its sound, or asks the caller to do.
enum class Do : uint8_t {
    None, Move, Flip, Ok, Back, Cant,
    OpenKeys, // the keyboard, with NameAt(p) in it; then Renamed, KeysBack or Drop
    Delete,   // take NameAt(p) away; then Gone or Failed
    Restore,  // bring deleted[cursors[p].focus] back; then Restored or Failed
    TimedOut, // a rename left alone: the keyboard closes
    Close,    // the page
};
struct Cursor {
    Zone zone = Zone::Off;
    int item = 0;          // its card: a name, or names.size() the Deleted card
    uint32_t tv = 0;
    int focus = 0;         // Buttons: 0 Rename, 1 Delete; Confirm: 0 Keep, 1 Delete; Deleted: the row
    uint32_t pressedAt = 0;
    uint32_t held = 0;     // frames A has been held on Delete
};
struct Tv {
    int page = 0;
    int panel = -1, want = -1; // whose card the panel shows; who moved last
    uint32_t panelAt = 0, flipAt = 0;
    std::string say;           // why a press did nothing
    uint32_t sayUntil = 0;
};

class Page {
public:
    std::vector<Name> names; // tonight's in player order, then A to Z; the same till the page is opened again
    std::vector<std::pair<std::string, std::string>> deleted; // id, name
    std::array<Cursor, kPlayers> cursors{};
    std::array<Tv, 2> tvs{};
    uint32_t joined = 0, now = 10000;
    int lead = -1;
    int columns = 3;
    bool twoTvs = false;

    // `all`: A to Z. `seats[p]`: the name player p uses tonight ("" none).
    void Open(const std::vector<Name>& all, std::vector<std::pair<std::string, std::string>> gone, const std::array<std::string, kPlayers>& seats,
              uint32_t in, const std::array<uint32_t, kPlayers>& tvOf, bool two, int cols) {
        names.clear();
        deleted = std::move(gone);
        joined = in;
        twoTvs = two;
        columns = std::max(cols, 1);
        cursors = {};
        tvs = {};
        now += 10000;
        for (uint32_t p = 0; p < kPlayers; ++p) {
            if (!In(p)) continue;
            Cursor& c = cursors[p];
            c.zone = Zone::Names;
            c.tv = two ? tvOf[p] % 2 : 0;
            c.pressedAt = now;
            const auto own = std::find_if(all.begin(), all.end(), [&](const Name& n) { return !seats[p].empty() && n.name == seats[p]; });
            if (own == all.end()) continue;
            c.item = static_cast<int>(names.size());
            names.push_back({own->id, own->name, static_cast<int>(p)});
        }
        for (const Name& n : all) {
            if (std::none_of(names.begin(), names.end(), [&](const Name& x) { return x.id == n.id && x.name == n.name; })) names.push_back({n.id, n.name, -1});
        }
        for (uint32_t p = 0; p < kPlayers; ++p) Settle(cursors[p]);
        for (uint32_t t = 0; t < 2; ++t) PanelStep(t);
    }

    bool In(uint32_t p) const { return p < kPlayers && (joined >> p & 1u) != 0; }
    int Host() const { // who leads the group (group_lead.h), else the first here
        if (lead >= 0 && In(static_cast<uint32_t>(lead))) return lead;
        for (uint32_t p = 0; p < kPlayers; ++p) if (In(p)) return static_cast<int>(p);
        return -1;
    }
    int PerPage() const { return columns * kRows; }
    int Items() const { return static_cast<int>(names.size()) + (deleted.empty() ? 0 : 1); }
    int Pages() const { return std::max(1, (Items() + PerPage() - 1) / PerPage()); }
    bool OnDeletedCard(int item) const { return !deleted.empty() && item == static_cast<int>(names.size()); }
    const Name* NameAt(uint32_t p) const {
        const int i = cursors[p].item;
        return i >= 0 && i < static_cast<int>(names.size()) ? &names[static_cast<size_t>(i)] : nullptr;
    }
    // Who is changing a name (or about to): one at a time for the whole game. -1 nobody.
    int Changing() const {
        for (uint32_t p = 0; p < kPlayers; ++p) {
            const Zone z = cursors[p].zone;
            if (z == Zone::Confirm || z == Zone::Keys || z == Zone::Deleted) return static_cast<int>(p);
        }
        return -1;
    }
    bool OthersChange(uint32_t p) const { return Changing() >= 0 && Changing() != static_cast<int>(p); }
    // A name in use is its player's; the rest are player 1's.
    bool MayRename(uint32_t p, const Name& n) const { return n.seat >= 0 ? n.seat == static_cast<int>(p) : static_cast<int>(p) == Host(); }
    bool MayDelete(uint32_t p, const Name& n) const { return n.seat < 0 && static_cast<int>(p) == Host(); }

    Do Move(uint32_t p, Dir d) {
        if (!In(p) || cursors[p].zone == Zone::Off) return Do::None;
        Cursor& c = cursors[p];
        c.pressedAt = now;
        const bool along = d == Dir::Left || d == Dir::Right;
        switch (c.zone) {
        case Zone::Names: return GridMove(p, d);
        case Zone::Buttons:
        case Zone::Confirm: {
            const int to = d == Dir::Right ? 1 : d == Dir::Left ? 0 : c.focus;
            if (!along || to == c.focus) return Do::None;
            c.focus = to;
            c.held = 0;
            return Do::Move;
        }
        case Zone::Deleted: {
            const int n = static_cast<int>(deleted.size());
            const int to = std::clamp(c.focus + (d == Dir::Up ? -1 : d == Dir::Down ? 1 : d == Dir::Left ? -kListRows : kListRows), 0, std::max(n - 1, 0));
            if (to == c.focus) return Do::None;
            c.focus = to;
            return Do::Move;
        }
        default: return Do::None;
        }
    }
    Do A(uint32_t p) {
        if (!In(p)) return Do::None;
        Cursor& c = cursors[p];
        Tv& tv = tvs[c.tv];
        c.pressedAt = now;
        switch (c.zone) {
        case Zone::Off:
            c.zone = Zone::Names;
            Settle(c);
            tv.want = static_cast<int>(p);
            return Do::Ok;
        case Zone::Names: {
            if (now - tv.flipAt < kFlipHold || Items() == 0) return Do::None;
            if (tv.panel >= 0 && tv.panel != static_cast<int>(p) && InPanel(cursors[static_cast<uint32_t>(tv.panel)].zone)) {
                return Refuse(p, Tag(tv.panel) + " is on the buttons.  Wait a moment.");
            }
            TakePanel(p);
            if (OthersChange(p)) return Refuse(p, ChangeLine());
            if (OnDeletedCard(c.item)) {
                if (static_cast<int>(p) != Host()) return Refuse(p, "Only " + Tag(Host()) + " can bring a name back.");
                c.zone = Zone::Deleted;
                c.focus = 0;
                return Do::Ok;
            }
            if (!MayRename(p, *NameAt(p))) return Refuse(p, Why(p));
            c.zone = Zone::Buttons;
            c.focus = 0;
            return Do::Ok;
        }
        case Zone::Buttons:
            if (OthersChange(p)) return Refuse(p, ChangeLine());
            if (c.focus == 0) {
                if (!MayRename(p, *NameAt(p))) return Refuse(p, Why(p));
                c.zone = Zone::Keys;
                return Do::OpenKeys;
            }
            if (!MayDelete(p, *NameAt(p))) return Refuse(p, Why(p));
            c.zone = Zone::Confirm;
            c.focus = 0;
            c.held = 0;
            return Do::Ok;
        case Zone::Confirm:
            if (c.focus == 0) {
                c.zone = Zone::Buttons;
                c.focus = 1;
                return Do::Back;
            }
            c.held = 1; // (Step counts it while it stays down)
            return Do::Move;
        case Zone::Deleted: return deleted.empty() ? Do::None : Do::Restore;
        default: return Do::None;
        }
    }
    Do B(uint32_t p) {
        if (!In(p)) return Do::None;
        Cursor& c = cursors[p];
        c.pressedAt = now;
        switch (c.zone) {
        case Zone::Names:
            if (static_cast<int>(p) == Host()) return OthersChange(p) ? Refuse(p, ChangeLine()) : Do::Close;
            c.zone = Zone::Off; // (only the leader closes the page)
            return Do::Back;
        case Zone::Buttons:
        case Zone::Deleted: ToNames(p); return Do::Back;
        case Zone::Confirm:
            c.zone = Zone::Buttons;
            c.focus = 1;
            c.held = 0;
            return Do::Back;
        default: return Do::None; // (off already; the keyboard's B is the keyboard's)
        }
    }
    Do Y(uint32_t p) { // to the other TV
        if (!In(p) || !twoTvs || cursors[p].zone != Zone::Names) return Do::None;
        Cursor& c = cursors[p];
        c.pressedAt = now;
        c.tv ^= 1u;
        Settle(c);
        tvs[c.tv].want = static_cast<int>(p);
        return Do::Flip;
    }
    // A click on a card or an arrow.
    Do Point(uint32_t p, int item) {
        if (!In(p) || item < 0 || item >= Items() || (cursors[p].zone != Zone::Names && cursors[p].zone != Zone::Off)) return Do::None;
        cursors[p].zone = Zone::Names;
        cursors[p].item = item;
        Settle(cursors[p]);
        return A(p);
    }
    Do Flip(uint32_t p, bool right) {
        if (!In(p) || cursors[p].zone != Zone::Names) return Do::None;
        const Cursor& c = cursors[p];
        return FlipTo(p, tvs[c.tv].page + (right ? 1 : -1), c.item % PerPage());
    }

    // Once a frame; `aHeld`: whose A is down. What came of it, by player.
    std::vector<std::pair<uint32_t, Do>> Step(uint32_t aHeld) {
        std::vector<std::pair<uint32_t, Do>> out;
        ++now;
        for (uint32_t p = 0; p < kPlayers; ++p) {
            Cursor& c = cursors[p];
            if (!In(p)) continue;
            const uint32_t idle = now - c.pressedAt;
            if (c.zone == Zone::Confirm && c.focus == 1 && c.held > 0) {
                if ((aHeld >> p & 1u) == 0) {
                    c.held = 0;
                } else {
                    c.pressedAt = now;
                    if (++c.held >= kDeleteHold) {
                        c.held = 0;
                        out.push_back({p, Do::Delete});
                    }
                }
            } else if (c.zone == Zone::Keys ? idle >= kKeysIdle : InPanel(c.zone) && idle >= kButtonsIdle) {
                const bool keys = c.zone == Zone::Keys;
                ToNames(p);
                if (keys) Say(c.tv, "Nobody typed for 30 seconds: the name stays.");
                out.push_back({p, keys ? Do::TimedOut : Do::Back});
            }
        }
        for (uint32_t t = 0; t < 2; ++t) PanelStep(t);
        return out;
    }

    void KeyPressed(uint32_t p) { cursors[p].pressedAt = now; }
    void KeysBack(uint32_t p) { // (called off: on Rename again)
        cursors[p].zone = Zone::Buttons;
        cursors[p].focus = 0;
        cursors[p].pressedAt = now;
    }
    void Renamed(uint32_t p, const std::string& to) {
        const int i = cursors[p].item;
        if (i >= 0 && i < static_cast<int>(names.size())) names[static_cast<size_t>(i)].name = to; // (it keeps its card)
        ToNames(p);
    }
    // The name on p's card is deleted: whoever was on it goes to the next, or the one before if it was the last.
    void Gone(uint32_t p, std::vector<std::pair<std::string, std::string>> gone) {
        const int i = cursors[p].item;
        if (i < 0 || i >= static_cast<int>(names.size())) return;
        names.erase(names.begin() + i);
        deleted = std::move(gone);
        const int last = static_cast<int>(names.size()) - 1;
        for (Cursor& c : cursors) {
            if (c.item > i) --c.item;
            else if (c.item == i && c.item > last && last >= 0) c.item = last;
        }
        ToNames(p);
        ClampPages();
    }
    void Restored(uint32_t p, const Name& name, std::vector<std::pair<std::string, std::string>> gone) {
        const int card = static_cast<int>(names.size());
        names.push_back(name); // (where the Deleted card was, which moves on one)
        deleted = std::move(gone);
        for (uint32_t k = 0; k < kPlayers; ++k) {
            if (k != p && cursors[k].item == card && !deleted.empty()) ++cursors[k].item;
        }
        cursors[p].item = card;
        ToNames(p);
        ClampPages();
    }
    void Failed(uint32_t p, const std::string& why) { // (it couldn't be done: back to the names)
        if (cursors[p].zone != Zone::Deleted) ToNames(p);
        Say(cursors[p].tv, why);
    }
    // Their controller went: what they were changing is called off. True: there was something.
    bool Drop(uint32_t p) {
        if (!In(p) || !InPanel(cursors[p].zone)) return false;
        ToNames(p);
        return true;
    }
    // They left for good (carried on without). True: nobody is left on the page.
    bool Leave(uint32_t p) {
        joined &= ~(1u << p);
        cursors[p] = {};
        for (Name& n : names) if (n.seat == static_cast<int>(p)) n.seat = -1;
        return !AnyOn();
    }
    void Swap(uint32_t a, uint32_t b) { // (two players' places traded)
        std::swap(cursors[a], cursors[b]);
        if (((joined >> a ^ joined >> b) & 1u) != 0) joined ^= 1u << a | 1u << b;
        const auto to = [&](int& p) { p = p == static_cast<int>(a) ? static_cast<int>(b) : p == static_cast<int>(b) ? static_cast<int>(a) : p; };
        for (Name& n : names) to(n.seat);
        for (Tv& t : tvs) to(t.panel), to(t.want);
    }
    void SetColumns(int cols) { // (the window reshaped)
        if (cols == columns || cols < 1) return;
        columns = cols;
        for (uint32_t t = 0; t < 2; ++t) tvs[t].page = tvs[t].panel >= 0 ? cursors[static_cast<uint32_t>(tvs[t].panel)].item / PerPage() : 0;
        ClampPages();
    }

    bool AnyOn() const { return std::any_of(cursors.begin(), cursors.end(), [](const Cursor& c) { return c.zone != Zone::Off; }); }
    // The bottom line's news on a TV: why a press did nothing, else who is changing what ("" neither).
    std::string News(uint32_t t) const { return now < tvs[t].sayUntil ? tvs[t].say : Changing() >= 0 ? ChangeLine() + "  Everyone else can look around." : std::string(); }
    void Say(uint32_t t, const std::string& text) {
        tvs[t].say = text;
        tvs[t].sayUntil = now + kSayFor;
    }
    static std::string Tag(int p) { return "P" + std::to_string(p + 1); }

private:
    static bool InPanel(Zone z) { return z == Zone::Buttons || z == Zone::Confirm || z == Zone::Keys || z == Zone::Deleted; }
    Do Refuse(uint32_t p, const std::string& why) {
        Say(cursors[p].tv, why);
        return Do::Cant;
    }
    std::string ChangeLine() const {
        const int p = Changing();
        if (p < 0) return {};
        const Name* n = NameAt(static_cast<uint32_t>(p));
        const Zone z = cursors[static_cast<size_t>(p)].zone;
        if (z == Zone::Deleted || n == nullptr) return Tag(p) + " is bringing a name back.";
        return Tag(p) + (z == Zone::Keys ? " is renaming " : " is deleting ") + n->name + (n->name.back() == '.' || n->name.back() == '!' || n->name.back() == '?' ? "" : ".");
    }
    // Why p can't change the name they are on, or can't delete it.
    std::string Why(uint32_t p) const {
        const Name& n = *NameAt(p);
        if (n.seat == static_cast<int>(p)) return "You're using " + n.name + " tonight, so it can't be deleted.";
        if (n.seat >= 0) return Tag(n.seat) + " is using " + n.name + " tonight: only " + Tag(n.seat) + " can change it.";
        return "Nobody's using " + n.name + " tonight: only " + Tag(Host()) + " can change it.";
    }
    void ToNames(uint32_t p) {
        Cursor& c = cursors[p];
        if (c.zone == Zone::Off) return;
        c.zone = Zone::Names;
        c.focus = 0;
        c.held = 0;
        c.pressedAt = now;
        Settle(c);
    }
    void TakePanel(uint32_t p) {
        Tv& tv = tvs[cursors[p].tv];
        if (tv.panel != static_cast<int>(p)) tv.panelAt = now;
        tv.panel = tv.want = static_cast<int>(p);
    }
    // A cursor among the names is on its TV's page: on its own card if that is there, else the card nearest its place.
    void Settle(Cursor& c) {
        if (c.zone != Zone::Names) return;
        const int page = tvs[c.tv].page;
        if (c.item >= 0 && c.item < Items() && c.item / PerPage() == page) return;
        c.item = CardNear(page, std::max(c.item, 0) % PerPage());
    }
    int CardNear(int page, int slot) const {
        const int first = page * PerPage(), n = std::min(Items() - first, PerPage());
        if (slot < n || n <= 0) return first + std::max(std::min(slot, n - 1), 0);
        int best = 0, least = 1 << 30;
        for (int k = 0; k < n; ++k) {
            const int d = std::abs(k / columns - slot / columns) * 8 + std::abs(k % columns - slot % columns) * 9;
            if (d <= least) least = d, best = k;
        }
        return first + best;
    }
    void ClampPages() {
        for (Tv& t : tvs) t.page = std::clamp(t.page, 0, Pages() - 1);
        for (Cursor& c : cursors) {
            c.item = std::clamp(c.item, 0, std::max(Items() - 1, 0));
            Settle(c);
        }
    }
    Do FlipTo(uint32_t p, int page, int slot) {
        Cursor& c = cursors[p];
        Tv& tv = tvs[c.tv];
        if (page < 0 || page >= Pages() || now - tv.flipAt < kFlipHold) return Do::None;
        tv.page = page;
        tv.flipAt = now;
        for (Cursor& x : cursors) {
            if (&x != &c && x.zone == Zone::Names && x.tv == c.tv) x.item = CardNear(page, x.item % PerPage());
        }
        c.item = CardNear(page, slot);
        tv.want = static_cast<int>(p);
        return Do::Flip;
    }
    Do GridMove(uint32_t p, Dir d) {
        Cursor& c = cursors[p];
        const int first = tvs[c.tv].page * PerPage(), n = std::min(Items() - first, PerPage()), slot = c.item - first;
        const int column = slot % columns, row = slot / columns;
        int to = slot;
        if (d == Dir::Up) to = row > 0 ? slot - columns : slot;
        else if (d == Dir::Down) to = (row + 1) * columns < n ? std::min(slot + columns, n - 1) : slot;
        else if (d == Dir::Right) {
            if (column == columns - 1) return FlipTo(p, tvs[c.tv].page + 1, row * columns);
            to = slot + 1 < n ? slot + 1 : slot;
        } else {
            if (column == 0) return FlipTo(p, tvs[c.tv].page - 1, row * columns + columns - 1);
            to = slot - 1;
        }
        if (to == slot || n <= 0) return Do::None;
        c.item = first + to;
        tvs[c.tv].want = static_cast<int>(p);
        return Do::Move;
    }
    bool OnTv(int p, uint32_t t) const { return p >= 0 && In(static_cast<uint32_t>(p)) && cursors[static_cast<size_t>(p)].zone != Zone::Off && cursors[static_cast<size_t>(p)].tv == t; }
    void PanelStep(uint32_t t) {
        Tv& tv = tvs[t];
        if (!OnTv(tv.panel, t)) {
            int next = OnTv(tv.want, t) ? tv.want : -1;
            for (uint32_t p = 0; p < kPlayers && next < 0; ++p) if (OnTv(static_cast<int>(p), t)) next = static_cast<int>(p);
            tv.panel = tv.want = next;
            tv.panelAt = now;
        } else if (tv.want != tv.panel && OnTv(tv.want, t) && now - tv.panelAt >= kPanelStay && !InPanel(cursors[static_cast<size_t>(tv.panel)].zone)) {
            tv.panel = tv.want;
            tv.panelAt = now;
        }
    }
};
} // namespace players_page
