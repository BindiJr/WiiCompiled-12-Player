#include "vr_file.h"

#include <cstdio>
#include <stdexcept>

namespace {

using namespace vr_file;

void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void CheckRoundTrip() {
    Table t;
    t["0123456789abcdef"] = {5130, 5000};
    t["fedcba9876543210"] = {4870, 5213};
    t["00000000000000ff"] = {1, 9999};
    const Parsed p = Parse(Format(t));
    Require(p.clean, "a written file reads clean");
    Require(p.table == t, "a written file reads back the same");
}

void CheckEmpty() {
    const Parsed p = Parse("");
    Require(p.clean && p.table.empty(), "an empty file is clean and empty");
    const Parsed h = Parse(std::string(kHeader) + "\n");
    Require(h.clean && h.table.empty(), "a header alone is clean and empty");
}

void CheckOldFile() {
    const Parsed p = Parse("0123456789abcdef 5130 5000\nfedcba9876543210 4870 5213\n");
    Require(p.clean && p.table.size() == 2, "a file from before the header reads clean");
    Require(p.table.at("fedcba9876543210").battle == 5213, "its values");
}

void CheckCutShort() {
    const std::string whole = Format({{"0123456789abcdef", {5130, 5000}}, {"fedcba9876543210", {4870, 5213}}});
    const Parsed p = Parse(whole.substr(0, whole.size() - 4));
    Require(!p.clean, "a file cut short is not clean");
    Require(p.table.at("0123456789abcdef").race == 5130, "the lines before the cut still read");
}

void CheckBadLine() {
    const Parsed p = Parse(std::string(kHeader) + "\n0123456789abcdef 5130 5000\ngarbage\nfedcba9876543210 4870 5213\n");
    Require(!p.clean, "a bad line makes it unclean");
    Require(p.table.size() == 2, "the good lines still read");
    const Parsed extra = Parse(std::string(kHeader) + "\n0123456789abcdef 5130 5000 7\n");
    Require(!extra.clean, "a line with more fields is bad");
}

void CheckLaterVersion() {
    const Parsed p = Parse("vr\t2\n0123456789abcdef 5130 5000\n");
    Require(!p.clean && p.later, "a later version isn't written over");
    Require(!Parse("vr\t1\ngarbage\n").later, "a bad line isn't a later version");
}

void CheckClamp() {
    const Parsed p = Parse(std::string(kHeader) + "\n0123456789abcdef 20000 0\n");
    Require(p.clean, "out-of-range values still read");
    Require(p.table.at("0123456789abcdef") == Rating{kMax, kMin}, "clamped to 1-9999");
}

void CheckHistory() {
    const std::string h = "{\"v\":1,\"mode\":\"vs\",\"vr\":5104,\"vrChange\":104}\n"
                          "{\"v\":1,\"mode\":\"battle\",\"vr\":4990,\"vrChange\":-10}\n"
                          "{\"v\":1,\"mode\":\"vs\",\"place\":3}\n"
                          "{\"v\":1,\"mode\":\"vs\",\"vr\":5218,\"vrChange\":114}\n";
    const FromHistory f = LastFromHistory(h);
    Require(f.race && f.battle && f.rating.race == 5218 && f.rating.battle == 4990, "the last VR of each kind");
    const FromHistory none = LastFromHistory("{\"v\":1,\"mode\":\"vs\",\"place\":3}\n");
    Require(!none.race && !none.battle && none.rating == Rating{}, "no VR recorded: 5000");
}

void CheckCrlf() {
    const Parsed p = Parse("vr\t1\r\n0123456789abcdef 5130 5000\r\n");
    Require(p.clean && p.table.at("0123456789abcdef").race == 5130, "Windows line ends read");
}

} // namespace

int main() {
    try {
        CheckRoundTrip();
        CheckEmpty();
        CheckOldFile();
        CheckCutShort();
        CheckBadLine();
        CheckLaterVersion();
        CheckClamp();
        CheckCrlf();
        CheckHistory();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "vr_file_tests: %s\n", e.what());
        return 1;
    }
    std::printf("vr_file_tests: ok\n");
    return 0;
}
