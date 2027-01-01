// Two linked games meeting before a race (race_link_meeting.h), over a line that loses, delays and reorders what they say.
#include "race_link_meeting.h"

#include <cstdio>
#include <random>
#include <vector>

int main() {
    int failures = 0;
    const auto expect = [&](bool ok, const char* what, unsigned seed = 0) {
        if (!ok && ++failures < 20) std::printf("FAIL %s (%u)\n", what, seed);
    };
    {
        RaceLinkMeeting a, b;
        a.Offer();
        expect(!a.Starts(), "alone: no race");
        b.Hear(a.Say());
        expect(!b.Starts(), "only the other one is ready");
        b.Offer();
        expect(b.Starts(), "both are ready");
        const RaceLinkWord last = b.Start();
        a.TakeBack(); // (b has started meanwhile)
        expect(!a.TakenBack(), "not taken back before the other game says so");
        a.Hear(last);
        expect(!a.TakenBack() && a.Starts(), "too late: it has started, so we do");
        a.Start();
        expect(a.Plan() == 1 && b.Plan() == 1 && !a.Starts() && !b.Starts(), "the next race starts from nothing");
        a.Hear(last);
        expect(!a.Starts(), "a late word about the last race");
    }
    {
        RaceLinkMeeting a, b;
        a.Offer();
        const RaceLinkWord old = a.Say();
        a.TakeBack();
        b.Hear(a.Say());
        a.Hear(b.Say());
        expect(a.TakenBack(), "taken back");
        b.Hear(old); // (the older word arrives last)
        b.Offer();
        expect(!b.Starts(), "what was taken back doesn't start a race");
    }
    {
        RaceLinkMeeting a, b;
        for (int i = 0; i < 3; ++i) { // three races together
            a.Offer(), b.Offer();
            b.Hear(a.Say()), a.Hear(b.Say());
            a.Start(), b.Start();
        }
        b = {}; // (the game is started again)
        a.Forget();
        b.Offer();
        b.Hear(a.Say()), a.Hear(b.Say());
        expect(b.Plan() == 3 && b.Wants(), "a game started again counts on from the other's races");
        a.Hear(b.Say());
        a.Offer();
        b.Hear(a.Say());
        expect(a.Starts() && b.Starts(), "and they race again");
        const RaceLinkWord last = a.Start();
        b.Hear(a.Say()); // (a's word about the race after comes before its word about this one)
        expect(b.Plan() == 3, "a race under way isn't skipped");
        b.Hear(last);
        expect(b.Starts(), "it follows into the race");
        // The line is gone just then: a races alone and b never heard that it had started.
        RaceLinkMeeting c, d;
        c.Offer(), d.Offer();
        c.Hear(d.Say());
        c.Start();
        c.Forget();
        d.Hear(c.Say());
        expect(d.Plan() == 1 && d.Wants() && !d.Starts(), "it waits for the race after that one");
        c.Hear(d.Say());
        c.Offer();
        d.Hear(c.Say());
        expect(c.Starts() && d.Starts(), "and they meet there");
    }
    int raced = 0, takenBack = 0;
    for (unsigned seed = 1; seed <= 3000; ++seed) { // whole nights of five races, people going back and forth
        std::mt19937 random(seed);
        const auto chance = [&](unsigned percent) { return random() % 100 < percent; };
        struct Side {
            RaceLinkMeeting m;
            RaceLinkWord last{};
            bool begun = false, leaving = false;
            uint32_t people = 0, theirPeople = 0; // who it offered, and whom it heard
            std::vector<std::pair<uint32_t, uint32_t>> races;
        } s[2];
        struct Mail { int due, to; RaceLinkWord word; uint32_t people; };
        std::vector<Mail> mail;
        uint32_t people = 0;
        const unsigned loss = random() % 60, late = 1 + random() % 12;
        for (int t = 0; t < 4000 && (s[0].races.size() < 5 || s[1].races.size() < 5); ++t) {
            for (int i = 0; i < 2; ++i) {
                Side& me = s[i];
                for (size_t k = 0; k < mail.size();) {
                    if (mail[k].to != i || mail[k].due > t) { ++k; continue; }
                    if (me.m.Hear(mail[k].word)) me.theirPeople = mail[k].people;
                    mail.erase(mail.begin() + static_cast<std::ptrdiff_t>(k));
                }
                if (me.leaving && me.m.TakenBack()) me.leaving = false, ++takenBack;
                if (!me.leaving && !me.m.Wants() && me.races.size() < 5 && chance(10)) me.people = ++people, me.m.Offer(); // (someone else may be in)
                else if (me.m.Wants() && chance(8)) me.m.TakeBack(), me.leaving = true;
                if (me.races.size() < 5 && me.m.Starts()) {
                    me.races.emplace_back(i == 0 ? me.people : me.theirPeople, i == 0 ? me.theirPeople : me.people);
                    me.last = me.m.Start();
                    me.begun = true, me.leaving = false;
                    ++raced;
                }
                // (Both words go on: the real games stop the first once the other one is in the race.)
                if (me.begun && !chance(loss)) mail.push_back({t + 1 + static_cast<int>(random() % late), 1 - i, me.last, me.races.empty() ? 0 : i == 0 ? me.races.back().first : me.races.back().second});
                if (!chance(loss)) mail.push_back({t + 1 + static_cast<int>(random() % late), 1 - i, me.m.Say(), me.people});
            }
        }
        expect(s[0].races.size() == 5 && s[1].races.size() == 5, "neither game waits for good", seed);
        expect(s[0].races == s[1].races, "both start each race with the same people", seed);
    }
    expect(raced == 30000 && takenBack > 1000, "the nights raced and took back");
    std::printf("%d races, %d taken back, %d failures\n", raced, takenBack, failures);
    return failures == 0 ? 0 : 1;
}
