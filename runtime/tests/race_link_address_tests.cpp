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
    Check(Typed("1300") == "130.0", "no number over 255");
    // codes
    bool back = true, apart = true;
    for (uint32_t a = kFar; a < kFar + kFarMany; a += 977) back = back && FromCode(Code(a)) == a && Code(a).size() == kCodeLength;
    for (uint32_t a = kHome; a < kHome + kHomeMany; a += 7) back = back && FromCode(Code(a)) == a;
    Check(back && FromCode(Code(kFar + kFarMany - 1)) == kFar + kFarMany - 1 && FromCode(Code(kHome + kHomeMany - 1)) == kHome + kHomeMany - 1, "a code is its address");
    Check(Code(Parse("10.0.0.7")).empty() && Code(Parse("8.8.8.8")).empty() && Code(0).empty() && Told(Parse("10.0.0.7")) == "10.0.0.7", "the others have none");
    for (uint32_t a = kFar; a < kFar + kFarMany; a += 977) apart = apart && !Numbers(Code(a));
    Check(apart && Numbers("1") && !Numbers(""), "a code never begins as an address does");
    const std::string code = Code(Parse("100.100.10.20"));
    std::string small = code;
    for (char& c : small) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    Check(Typed(small.c_str()) == code && Called(small) == "100.100.10.20" && Called("10.0.0.7") == "10.0.0.7" && Called("8.8.8.8").empty() && Called("").empty(), "typed small, called");
    Check(Typed((code + "A").c_str()) == code && Typed("IO0.").empty(), "five, and only what a code has");
    Check(CleanCode(" the code: " + code + "!\n") == code && CleanCode("hello there").empty() && CleanCode(small + "\r\n") == code && CleanCode("call " + small).empty() && CleanCode("").empty(), "a code pasted");
    int slips = 0, caught = 0;
    for (size_t at = 0; at < code.size(); ++at) {
        for (const char c : kCodeKeys) {
            std::string other = code;
            other[at] = c;
            if (other != code) ++slips, caught += FromCode(other) == 0 ? 1 : 0;
        }
    }
    Check(caught * 100 >= slips * 80, "most slips are no code");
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
