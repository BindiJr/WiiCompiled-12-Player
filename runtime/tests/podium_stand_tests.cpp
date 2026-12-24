// The podium's row (podium_stand.h): every pair of characters that can be neighbours, and long rows.
#include "podium_stand.h"

#include <cstdio>
#include <string>

using namespace podium_stand;

namespace {
int g_failures = 0;
void Expect(bool ok, const char* what, const std::string& where) {
    if (ok) return;
    if (++g_failures <= 20) std::printf("FAIL %s: %s\n", what, where.c_str());
}
constexpr uint32_t kCharacters = 24 + 3 * 6; // (with the Miis' outfits)

// The outlines' overlap at any height, below 0: the clear space between them.
float Overlap(const Figure& a, const Figure& b) {
    float most = -1000.0f;
    for (size_t h = 0; h < kBands; ++h) {
        const Band l = ReachOf(a.character)[h], r = ReachOf(b.character)[h];
        if (l.left + l.right == 0 || r.left + r.right == 0) continue;
        most = std::max(most, a.x + a.Scale() * static_cast<float>(l.right) - (b.x - b.Scale() * static_cast<float>(r.left)));
    }
    return most;
}
std::string Say(const Row& row) {
    std::string s;
    for (const Figure& f : row.figures) s += " " + std::to_string(f.character) + (f.front ? "f" : ":") + std::to_string(static_cast<int>(f.x));
    return s + " pass " + std::to_string(row.pass) + " squeeze " + std::to_string(row.squeeze);
}
std::vector<Figure> Team(const std::vector<uint32_t>& characters, uint32_t first, uint32_t every) {
    std::vector<Figure> team;
    for (size_t i = 0; i < characters.size(); ++i) team.push_back({first + static_cast<uint32_t>(i) * every, characters[i]});
    return team;
}
// What holds for any row.
Row Check(const std::vector<Figure>& left, const std::vector<Figure>& right, const char* name) {
    const Row row = Place(left, right), again = Place(left, right);
    const std::string where = std::string(name) + Say(row);
    const std::vector<Figure>& f = row.figures;
    Expect(f.size() == left.size() + right.size(), "someone is missing", where);
    Expect(row.left + row.right <= kStandWidth + 0.5f, "wider than the stand", where);
    for (size_t i = 0; i < f.size(); ++i) {
        Expect(f[i].order == again.figures[i].order && f[i].x == again.figures[i].x, "not the same twice", where);
        Expect(f[i].x - f[i].Scale() * static_cast<float>(Reach(f[i].character, false)) >= -kStandWidth * 0.5f - 0.5f &&
                   f[i].x + f[i].Scale() * static_cast<float>(Reach(f[i].character, true)) <= kStandWidth * 0.5f + 0.5f, "an outline past the stand's end", where);
        for (size_t j = i + 1; j < f.size(); ++j) {
            Expect(f[j].x > f[i].x, "out of order", where);
            // (In a row no order fits, hands may meet, by a little, and then not at the same depth.)
            const float overlap = Overlap(f[i], f[j]);
            if (f[i].forward == f[j].forward) Expect(overlap <= 0.1f, "two at one depth overlap", where);
            else if (f[i].front == f[j].front) Expect(overlap <= 45.0f, "two at nearly one depth overlap by more than a hand", where);
        }
        if (i > 0) Expect(f[i].x - f[i - 1].x >= static_cast<float>(kLeast) - 0.1f, "one hides behind another", where);
        if (i > 0 && row.stepped) Expect(f[i].front != f[i - 1].front, "neighbours at one depth in a stepped row", where);
        if (!right.empty()) {
            bool isLeft = false;
            for (const Figure& l : left) isLeft = isLeft || l.order == f[i].order;
            Expect(isLeft == (i < left.size()), "a team over the middle", where);
        } else {
            Expect((f[i].order == 0) == (i == f.size() / 2), "the best isn't in the middle", where);
        }
    }
    return row;
}
} // namespace

int main() {
    for (uint32_t a = 0; a < kCharacters; ++a) {
        Expect(Reach(a, false) > 0 && Reach(a, true) > 0 && Height(a) >= 3, "not measured", std::to_string(a));
        for (uint32_t b = 0; b < kCharacters; ++b) {
            const Row row = Check(Team({a}, 0, 2), Team({b}, 1, 2), "pair");
            Expect(!row.stepped, "a pair doesn't need the step", Say(row));
        }
    }
    // The pictures' rows (doc 116), then the worst there is.
    const auto Print = [](const char* name, const Row& row) { std::printf("%-24s %4.0f across%s:%s\n", name, row.left + row.right, row.stepped ? ", stepped" : "", Say(row).c_str()); };
    Print("12", Check(Team({7, 2, 15, 6, 3, 11}, 1, 2), Team({0, 10, 8, 13, 9, 22}, 0, 2), "12"));
    Print("12 big", Check(Team({9, 22, 2, 0, 10, 16}, 1, 2), Team({3, 11, 19, 7, 15, 23}, 0, 2), "12 big"));
    Print("8", Check(Team({7, 2, 15, 6}, 1, 2), Team({0, 10, 8, 13}, 0, 2), "8"));
    Print("3 and 2", Check(Team({7, 2, 15}, 1, 2), Team({0, 10}, 0, 2), "3 and 2"));
    Print("a team of eight", Check(Team({22, 11, 8, 6, 3, 9, 15, 13}, 0, 1), {}, "a team of eight"));
    const Row heavies = Check(Team({3, 9, 22, 11, 2, 19}, 0, 2), Team({21, 23, 3, 9, 22, 11}, 1, 2), "six heavies a side");
    Expect(heavies.squeeze >= 0.845f && heavies.pass >= 0.7f, "six heavies a side hide each other", Say(heavies));
    Print("six heavies a side", heavies);
    Print("twelve Donkey Kongs", Check(Team({9, 9, 9, 9, 9, 9}, 0, 2), Team({9, 9, 9, 9, 9, 9}, 1, 2), "twelve Donkey Kongs"));
    Print("a team of eleven", Check(Team({3, 9, 22, 11, 2, 19, 21, 23, 0, 7, 16}, 0, 1), {}, "a team of eleven"));
    uint32_t seed = 12345; // any other rows
    const auto Next = [&](uint32_t below) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % below; };
    for (int n = 0; n < 60; ++n) {
        const uint32_t l = 1 + Next(6), r = 1 + Next(6);
        std::vector<uint32_t> a, b;
        for (uint32_t i = 0; i < l; ++i) a.push_back(Next(kCharacters));
        for (uint32_t i = 0; i < r; ++i) b.push_back(Next(kCharacters));
        Check(Team(a, 0, 2), Team(b, 1, 2), "mixed");
    }
    std::printf(g_failures == 0 ? "podium stand: all clear\n" : "podium stand: %d failures\n", g_failures);
    return g_failures == 0 ? 0 : 1;
}
