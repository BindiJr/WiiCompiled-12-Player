#include "race_link_address.h"

#include <cstdio>

namespace {
int g_failed = 0;
void Check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        ++g_failed;
    }
}
std::string Typed(const char* keys) {
    std::string text;
    for (const char* k = keys; *k != 0; ++k) race_link_address::Type(text, *k);
    return text;
}
} // namespace

int main() {
    using namespace race_link_address;
    Check(Typed("100100178.20") == "100.100.178.20", "the dots come by themselves");
    Check(Typed("10.0.0.7") == "10.0.0.7", "and as typed");
    Check(Typed("10..1") == "10.1", "no two dots");
    Check(Typed("1001001001009") == "100.100.100.100", "no fifth number, no fourth digit");
    Check(Typed("300") == "30.0", "no number over 255");
    Check(Parse("10.0.0.7") == 0x0A000007u && Parse("10.0.0") == 0 && Parse("10.0.0.") == 0 && Parse("10.0.0.7.1") == 0, "whole addresses only");
    Check(CanCall("10.0.0.7") && CanCall("100.100.1.2") && !CanCall("8.8.8.8") && !CanCall(""), "home and private networks only");
    Check(Clean(" 10.0.0.7\r\n") == "10.0.0.7" && Clean("call 10.0.0.7 now") == "10.0.0.7" && Clean("hello").empty() && Clean("8.8.8.8").empty(), "pasted");
    std::vector<Known> list;
    for (const char* a : {"1", "2", "3", "4", "5", "6"}) Reached(list, a, std::string("n") + a);
    Check(list.size() == kKnownMost && list[0].address == "6" && list[4].address == "2", "the last five");
    Reached(list, "3", "");
    Check(list.size() == kKnownMost && list[0].address == "3" && list[0].names == "n3", "once each, the newest first");
    std::printf(g_failed == 0 ? "race_link_address: PASS\n" : "race_link_address: %d FAILED\n", g_failed);
    return g_failed == 0 ? 0 : 1;
}
