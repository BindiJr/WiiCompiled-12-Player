#include "page_change.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {

using namespace page_change;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool Near(float a, float b) { return std::fabs(a - b) < 0.001f; }

void Delays() {
    const float game[6] = {0, 1, 2, 4, 6, 9};
    for (int r = 0; r < 6; ++r) {
        Require(Near(RowDelay(r, 6, false), game[r]), "six rows: the original's delays, the top row first");
        Require(Near(RowDelay(r, 6, true), game[5 - r]), "back: the bottom row first");
    }
    Require(RowDelay(0, 1, false) == 0 && RowDelay(0, 1, true) == 0, "one row doesn't wait");
    for (int rows = 2; rows <= 20; ++rows) {
        Require(RowDelay(0, rows, false) == 0, "the first row doesn't wait");
        for (int r = 1; r < rows; ++r) Require(RowDelay(r, rows, false) > RowDelay(r - 1, rows, false), "each row after the one above");
        Require(RowDelay(rows - 1, rows, false) <= kLastDelay + 0.001f, "the last row within the original's nine frames");
    }
    Require(Near(RowDelay(8, 9, false), 9), "more rows share the nine frames");
}

void Moves() {
    Require(Offset(0, 0, false, false) == 0 && Near(Offset(10, 0, false, false), -1), "out to the left");
    Require(Near(Offset(0, 0, true, false), 1) && Offset(10, 0, true, false) == 0, "in from the right");
    Require(Near(Offset(10, 0, false, true), 1) && Near(Offset(0, 0, true, true), -1), "back: the mirror");
    for (int f = 0; f < 10; ++f)
        Require(Near(Offset(f + 1.0f, 0, false, false) - Offset(static_cast<float>(f), 0, false, false), -0.1f), "even speed");
    Require(Offset(4, 4, false, false) == 0 && Near(Offset(14, 4, false, false), -1), "after its delay");
    Require(TitleOpacity(0, false) == 1 && TitleOpacity(10, false) == 0 && TitleOpacity(0, true) == 0 && TitleOpacity(10, true) == 1, "the title");
    Require(kChangeFrames == 39, "the whole change");
}

void Rows() {
    int rows = 0;
    // Two cards, a tab on the second one's top edge, a frame's bottom side under the first; a second row; a tall panel.
    std::vector<int> r = RowsOf({{100, 100, 100, 110}, {210, 100, 100, 110}, {240, 87, 28, 26}, {97, 211, 106, 4}, {100, 220, 100, 110}, {600, 90, 300, 700}}, rows);
    Require(rows == 2, "two rows of cards beside a tall panel");
    Require(r[0] == 0 && r[1] == 0 && r[2] == 0 && r[3] == 0 && r[4] == 1 && r[5] == 0, "tabs and frames go with their card");
    // A rule: its name, the line right of it, its choices; the next rule 90 below.
    r = RowsOf({{100, 200, 400, 66}, {500, 263, 1200, 3}, {700, 200, 200, 66}, {690, 192, 220, 82}, {100, 290, 400, 66}, {500, 353, 1200, 3}}, rows);
    Require(rows == 2 && r[0] == 0 && r[1] == 0 && r[2] == 0 && r[3] == 0 && r[4] == 1 && r[5] == 1, "a rule goes as one");
    // Join: a box level with Go, its name plate below Go's edge; the rules' summary, three lines under each other.
    r = RowsOf({{119, 384, 220, 220}, {139, 530, 180, 50}, {1213, 372, 570, 152}, {1161, 168, 680, 84}, {1161, 252, 680, 50}, {1161, 302, 680, 50}, {1243, 562, 512, 134}}, rows);
    Require(rows == 3 && r[0] == 1 && r[1] == 1 && r[2] == 1 && r[3] == 0 && r[4] == 0 && r[5] == 0 && r[6] == 2, "a plate goes with its box, a text as one");
    // Courses: the big picture, its name under it, and the list of votes beside both.
    r = RowsOf({{38, 604, 400, 150}, {38, 760, 400, 57}, {458, 604, 690, 38}, {458, 644, 690, 38}, {458, 684, 690, 38}, {458, 724, 690, 38}, {458, 764, 690, 38}, {458, 804, 690, 38}}, rows);
    Require(rows == 1, "the list of votes goes as one");
    // Two rules stay apart, the focused one's choice grown to within 4 of the next.
    r = RowsOf({{100, 150, 400, 66}, {700, 142, 220, 82}, {100, 228, 400, 66}, {700, 228, 200, 66}, {500, 213, 1200, 3}}, rows);
    Require(rows == 2, "two rules stay two rows");
    r = RowsOf({}, rows);
    Require(rows == 0 && r.empty(), "nothing");
}

} // namespace

int main() {
    try {
        Delays();
        Moves();
        Rows();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
    std::puts("page_change tests passed");
    return 0;
}
