// When a load may run at its request instead of being queued (task_queue_idle.h).
#include "task_queue_idle.h"

#include <cstdio>
#include <map>

namespace {
int failures = 0;
void Expect(bool ok, const char* what) {
    if (!ok) {
        ++failures;
        std::printf("FAIL %s\n", what);
    }
}

constexpr uint32_t kThread = 0x80001000u;
constexpr uint32_t kJobs = 0x80002000u;

// A task thread with `count` empty jobs. Words not written read as 0; only the two blocks are readable.
struct Guest {
    std::map<uint32_t, uint32_t> words;
    uint32_t jobsReadable;

    explicit Guest(uint32_t count) : jobsReadable(count) {
        words[kThread + task_queue::kJobsOffset] = kJobs;
        words[kThread + task_queue::kJobCountOffset] = count;
    }
    bool Idle(uint32_t thread = kThread) const {
        return task_queue::Idle(
            thread,
            [this](uint32_t address) {
                const auto it = words.find(address);
                return it != words.end() ? it->second : 0u;
            },
            [this](uint32_t address, uint32_t size) {
                const auto in = [&](uint32_t start, uint32_t length) {
                    return address >= start && address + size <= start + length;
                };
                return in(kThread, 0x58u) || in(kJobs, jobsReadable * task_queue::kJobSize);
            });
    }
};
} // namespace

int main() {
    Expect(Guest(8).Idle(), "all jobs empty");
    Expect(!Guest(8).Idle(0), "no thread");
    Expect(!Guest(8).Idle(0x90000000u), "a thread that can't be read");
    for (uint32_t busy = 0; busy < 8; ++busy) {
        Guest guest(8);
        guest.words[kJobs + busy * task_queue::kJobSize] = 0x80540038u;
        Expect(!guest.Idle(), "a job waiting or running, in any place");
    }
    {
        Guest guest(8);
        guest.words[kJobs + 3 * task_queue::kJobSize + 4] = 5; // a finished job's old argument
        Expect(guest.Idle(), "only the callback marks a job as taken");
    }
    {
        Guest guest(8);
        guest.words[kThread + task_queue::kDoneQueueOffset] = 0x80003000u;
        Expect(guest.Idle(), "a done queue is the caller's to tell, not work");
    }
    {
        Guest guest(8);
        guest.jobsReadable = 4;
        Expect(!guest.Idle(), "jobs that can't be read");
    }
    if (failures == 0) {
        std::printf("task_queue_idle_tests: ok\n");
    }
    return failures == 0 ? 0 : 1;
}
