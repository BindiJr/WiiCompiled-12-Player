// The Players screen's rules (players_page.h; doc 115 section 7.3).
#include "players_page.h"

#include <cstdio>

using namespace players_page;
namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
    if (ok) return;
    ++g_failed;
    std::printf("FAILED line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

using Gone = std::vector<std::pair<std::string, std::string>>;
std::vector<Name> Names(int n) { // N00, N01, ... A to Z
    std::vector<Name> all;
    for (int i = 0; i < n; ++i) {
        const std::string k = (i < 10 ? "0" : "") + std::to_string(i);
        all.push_back({"id" + k, "N" + k, -1});
    }
    return all;
}
// `players` in, player p as N(39 - p) (so tonight's come from the end of the alphabet); player 3 a guest.
Page Make(int players, bool two = false, int cols = 3, int names = 40, Gone gone = {}) {
    Page g;
    std::array<std::string, kPlayers> seats{};
    std::array<uint32_t, kPlayers> tv{};
    for (int p = 0; p < players; ++p) {
        if (p != 2 && names > p) seats[static_cast<size_t>(p)] = Names(names)[static_cast<size_t>(names - 1 - p)].name;
        tv[static_cast<size_t>(p)] = p >= (players + 1) / 2;
    }
    g.Open(Names(names), std::move(gone), seats, (1u << players) - 1u, tv, two, cols);
    return g;
}
void Frames(Page& g, uint32_t n, uint32_t held = 0) { for (uint32_t i = 0; i < n; ++i) (void)g.Step(held); }

void Order() {
    const Page g = Make(12);
    CHECK(g.names.size() == 40 && g.Pages() == 3 && g.PerPage() == 18);
    CHECK(g.names[0].name == "N39" && g.names[1].name == "N38" && g.names[2].name == "N36"); // (player 3 is a guest)
    CHECK(g.names[11].name == "N00" && g.names[39].name == "N37" && g.names[39].seat == -1);
    CHECK(g.cursors[0].item == 0 && g.cursors[1].item == 1 && g.cursors[2].item == 0 && g.cursors[3].item == 2);
    CHECK(g.tvs[0].panel == 0);
    CHECK(Make(12, false, 2).Pages() == 4 && Make(12, false, 5).Pages() == 2);
    CHECK(Make(2, false, 3, 0).Items() == 0 && Make(2, false, 3, 0).Pages() == 1);
}
void Paging() {
    Page g = Make(12);
    CHECK(g.Move(0, Dir::Left) == Do::None && g.Move(0, Dir::Up) == Do::None); // (nothing before the first page)
    CHECK(g.Move(0, Dir::Down) == Do::Move && g.cursors[0].item == 3);
    CHECK(g.Move(0, Dir::Right) == Do::Move && g.Move(0, Dir::Right) == Do::Move && g.cursors[0].item == 5);
    Frames(g, kFlipHold);
    CHECK(g.Move(0, Dir::Right) == Do::Flip && g.tvs[0].page == 1);
    CHECK(g.cursors[0].item == 18 + 3);  // same row, first column
    CHECK(g.cursors[1].item == 18 + 1);  // the others keep their places
    CHECK(g.A(1) == Do::None && g.Flip(1, true) == Do::None); // a third of a second
    Frames(g, kFlipHold);
    CHECK(g.Flip(1, true) == Do::Flip && g.tvs[0].page == 2);
    CHECK(g.cursors[1].item == 36 + 1 && g.cursors[0].item == 36 + 3); // (4 names there: 36-39)
    CHECK(g.cursors[11].item == 36 + 1); // (its slot 10, the fourth row's middle: the nearest is the middle of the first)
    Frames(g, kFlipHold);
    CHECK(g.Move(0, Dir::Down) == Do::None && g.Move(0, Dir::Right) == Do::None);
    CHECK(g.Move(0, Dir::Left) == Do::Flip && g.tvs[0].page == 1 && g.cursors[0].item == 18 + 5); // (last column, its row)
    // Down onto a short row: its last name.
    Page h = Make(2, false, 3, 5);
    CHECK(h.Move(0, Dir::Right) == Do::Move && h.Move(0, Dir::Right) == Do::Move && h.Move(0, Dir::Down) == Do::Move && h.cursors[0].item == 4);
}
void ThePanel() {
    Page g = Make(6);
    CHECK(g.Move(3, Dir::Down) == Do::Move);
    (void)g.Step(0);
    CHECK(g.tvs[0].panel == 0); // (2 s on one player)
    Frames(g, kPanelStay);
    CHECK(g.tvs[0].panel == 3);
    CHECK(g.A(4) == Do::Ok && g.tvs[0].panel == 4 && g.cursors[4].zone == Zone::Buttons); // A takes it at once
    CHECK(g.Move(1, Dir::Down) == Do::Move);
    Frames(g, kPanelStay * 2);
    CHECK(g.tvs[0].panel == 4); // (they are on the buttons)
    CHECK(g.A(1) == Do::Cant && g.cursors[1].zone == Zone::Names);
    Frames(g, kButtonsIdle);
    CHECK(g.cursors[4].zone == Zone::Names && g.tvs[0].panel == 1); // 10 s without a press
    CHECK(g.B(1) == Do::Back && g.cursors[1].zone == Zone::Off);
    (void)g.Step(0);
    CHECK(g.tvs[0].panel != 1 && g.tvs[0].panel >= 0);
}
void WhoMay() {
    Page g = Make(4);
    // Another's name: only theirs. A guest and another player on a name nobody uses: player 1's.
    g.cursors[1].item = 0;
    CHECK(g.A(1) == Do::Cant && g.News(0).find("P1 is using N39") == 0);
    g.cursors[1].item = 10;
    CHECK(g.A(1) == Do::Cant && g.News(0).find("Nobody's using") == 0);
    CHECK(g.A(2) == Do::Cant);
    // Your own: a new name, never a delete.
    g.cursors[1].item = 1;
    CHECK(g.A(1) == Do::Ok && g.Move(1, Dir::Right) == Do::Move && g.A(1) == Do::Cant);
    CHECK(g.News(0).find("You're using N38") == 0);
    CHECK(g.Move(1, Dir::Left) == Do::Move && g.A(1) == Do::OpenKeys && g.Changing() == 1);
    CHECK(g.B(1) == Do::None); // (the keyboard's own)
    // Meanwhile nobody else starts one, and player 1 can't close the page.
    g.cursors[0].item = 10;
    CHECK(g.A(0) == Do::Cant && g.B(0) == Do::Cant);
    Frames(g, kSayFor + 1);
    CHECK(g.News(0) == "P2 is renaming N38.  Everyone else can look around.");
    g.Renamed(1, "Zed");
    CHECK(g.names[1].name == "Zed" && g.names[1].id == "id38" && g.cursors[1].item == 1 && g.Changing() < 0); // (it keeps its card)
    CHECK(g.A(0) == Do::Ok && g.cursors[0].zone == Zone::Buttons);
    CHECK(g.B(0) == Do::Back && g.B(0) == Do::Close);
}
void Delete() {
    Page g = Make(4);
    g.cursors[0].item = g.cursors[3].item = 10;
    g.cursors[1].item = 12;
    CHECK(g.A(0) == Do::Ok && g.Move(0, Dir::Right) == Do::Move && g.A(0) == Do::Ok && g.cursors[0].zone == Zone::Confirm);
    CHECK(g.cursors[0].focus == 0); // Keep
    CHECK(g.A(0) == Do::Back && g.cursors[0].zone == Zone::Buttons && g.A(0) == Do::Ok);
    CHECK(g.Move(0, Dir::Right) == Do::Move && g.A(0) == Do::Move);
    Frames(g, kDeleteHold - 10, 1);
    CHECK(g.cursors[0].zone == Zone::Confirm && g.cursors[0].held > 100);
    Frames(g, 1); // let go: it starts again
    CHECK(g.cursors[0].held == 0);
    Frames(g, kDeleteHold, 1); // (held, but not pressed there)
    CHECK(g.cursors[0].zone == Zone::Confirm && g.cursors[0].held == 0);
    CHECK(g.A(0) == Do::Move);
    bool asked = false;
    for (uint32_t i = 0; i < kDeleteHold; ++i) for (const auto& [p, what] : g.Step(1)) asked |= p == 0 && what == Do::Delete;
    CHECK(asked);
    const std::string next = g.names[11].name, own = g.names[12].name;
    g.Gone(0, {{"x", "N05"}});
    CHECK(g.names.size() == 39 && g.Items() == 40 && g.names[10].name == next);
    CHECK(g.cursors[0].item == 10 && g.cursors[3].item == 10 && g.names[static_cast<size_t>(g.cursors[1].item)].name == own);
    // The last name: the one before, not the Deleted card.
    Page h = Make(2, false, 3, 4);
    h.cursors[0].item = 3;
    h.cursors[0].zone = Zone::Confirm;
    h.Gone(0, {{"x", "N00"}});
    CHECK(h.cursors[0].item == 2 && h.cursors[0].zone == Zone::Names);
    // A page emptied: the one before it.
    Page k = Make(1, false, 3, 18);
    k.deleted = {{"y", "Old"}};
    k.tvs[0].page = 1;
    k.cursors[0].item = 18;
    k.deleted.clear();
    k.names.pop_back();
    k.cursors[0].zone = Zone::Buttons;
    k.cursors[0].item = 16;
    k.Gone(0, {});
    CHECK(k.tvs[0].page == 0 && k.cursors[0].item < k.Items());
}
void BringBack() {
    Page g = Make(3, false, 3, 6, {{"a", "Kim"}, {"b", "Lou"}});
    g.cursors[0].item = g.cursors[1].item = 6;
    CHECK(g.OnDeletedCard(6) && g.A(1) == Do::Cant && g.News(0) == "Only P1 can bring a name back.");
    CHECK(g.A(0) == Do::Ok && g.Changing() == 0 && g.Move(0, Dir::Down) == Do::Move && g.cursors[0].focus == 1);
    CHECK(g.Move(0, Dir::Down) == Do::None && g.A(0) == Do::Restore);
    g.Failed(0, "Lou is taken.");
    CHECK(g.cursors[0].zone == Zone::Deleted && g.News(0) == "Lou is taken.");
    g.Restored(0, {"b", "Lou", -1}, {{"a", "Kim"}});
    CHECK(g.names.size() == 7 && g.names[6].name == "Lou" && g.cursors[0].item == 6 && g.cursors[0].zone == Zone::Names);
    CHECK(g.OnDeletedCard(g.cursors[1].item));
    g.cursors[0].item = 7;
    CHECK(g.A(0) == Do::Ok);
    g.Restored(0, {"a", "Kim", -1}, {});
    CHECK(g.Items() == 8 && !g.OnDeletedCard(8) && g.names[static_cast<size_t>(g.cursors[1].item)].name == "Kim");
}
void Leaving() {
    Page g = Make(3);
    CHECK(g.B(1) == Do::Back && g.B(1) == Do::None && g.B(1) == Do::None); // (a second B does nothing)
    CHECK(g.A(1) == Do::Ok && g.cursors[1].zone == Zone::Names && g.cursors[1].item == 1);
    CHECK(g.A(5) == Do::None && g.B(5) == Do::None && g.Move(5, Dir::Down) == Do::None); // (not in)
    CHECK(g.B(1) == Do::Back && g.B(2) == Do::Back && g.B(0) == Do::Close);
    // A rename left alone for 30 s; a controller that goes.
    Page h = Make(3);
    CHECK(h.A(1) == Do::Ok && h.A(1) == Do::OpenKeys);
    Frames(h, kKeysIdle - 5);
    h.KeyPressed(1);
    Frames(h, 10);
    CHECK(h.Changing() == 1);
    bool out = false;
    for (uint32_t i = 0; i < kKeysIdle; ++i) for (const auto& [p, what] : h.Step(0)) out |= p == 1 && what == Do::TimedOut;
    CHECK(out && h.Changing() < 0 && h.cursors[1].zone == Zone::Names);
    CHECK(!h.Drop(1) && h.A(1) == Do::Ok && h.A(1) == Do::OpenKeys && h.Drop(1) && h.Changing() < 0 && h.cursors[1].zone == Zone::Names);
    // Carried on without player 1: player 2 is the first here now, and moves down a place.
    CHECK(!h.Leave(0) && h.names[0].seat == -1);
    h.Swap(1, 0);
    CHECK(h.In(0) && !h.In(1) && h.names[1].seat == 0 && h.cursors[0].item == 1 && h.Host() == 0);
}
void TwoTvs() {
    Page g = Make(12, true);
    CHECK(g.cursors[5].tv == 0 && g.cursors[6].tv == 1 && g.tvs[1].panel == 6);
    Frames(g, kFlipHold);
    CHECK(g.Flip(7, true) == Do::Flip && g.tvs[1].page == 1 && g.tvs[0].page == 0);
    CHECK(g.cursors[8].item / 18 == 1 && g.cursors[0].item / 18 == 0);
    CHECK(g.Y(0) == Do::Flip && g.cursors[0].tv == 1 && g.cursors[0].item == 18); // (its place on that TV's page)
    CHECK(g.Y(0) == Do::Flip && g.cursors[0].tv == 0 && g.cursors[0].item == 0);
    Page one = Make(12);
    CHECK(one.Y(0) == Do::None);
    // One change across both.
    Frames(g, kFlipHold);
    CHECK(g.A(3) == Do::Ok && g.A(3) == Do::OpenKeys);
    CHECK(g.A(7) == Do::Cant && g.News(1).find("P4 is renaming") == 0 && g.Flip(7, false) == Do::Flip && g.Y(7) == Do::Flip);
    // Reshaped: the panel's card stays in view.
    Page r = Make(12);
    r.cursors[0].item = 17;
    r.SetColumns(2);
    CHECK(r.tvs[0].page == 1 && r.cursors[0].item == 17);
    for (const Cursor& c : r.cursors) CHECK(c.item / 12 == 1);
}
} // namespace

int main() {
    Order();
    Paging();
    ThePanel();
    WhoMay();
    Delete();
    BringBack();
    Leaving();
    TwoTvs();
    std::printf(g_failed == 0 ? "players_page: all passed\n" : "players_page: %d FAILED\n", g_failed);
    return g_failed != 0;
}
