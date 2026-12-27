#pragma once

#include <cstdint>

// Whether an EGG::TaskThread has nothing to do, so a job may run at its request instead of being queued
// (hle/task_thread.cpp, MKW_SYNC_LOADS). Pure: guest memory comes in as two callables, for the unit test.
namespace task_queue {

constexpr uint32_t kJobsOffset = 0x4Cu; // TJob[count], as IsTaskExist (PAL 80242C98) walks them
constexpr uint32_t kJobCountOffset = 0x50u;
constexpr uint32_t kDoneQueueOffset = 0x54u;
constexpr uint32_t kJobCallbackOffset = 0x00u;
constexpr uint32_t kJobSize = 0x18u;

// No job waiting or running (a running job keeps its callback until ClearTaskJob), and no queue to tell when one is
// done. False when the thread or its jobs can't be read.
// read32(address) -> uint32_t; contains(address, size) -> bool.
template <typename Read32, typename Contains>
bool Idle(uint32_t taskThread, Read32&& read32, Contains&& contains) {
    if (taskThread == 0 || !contains(taskThread + kJobsOffset, 0x0Cu)) {
        return false;
    }
    if (read32(taskThread + kDoneQueueOffset) != 0) {
        return false;
    }
    const uint32_t jobs = read32(taskThread + kJobsOffset);
    const uint32_t count = read32(taskThread + kJobCountOffset);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t job = jobs + i * kJobSize;
        if (!contains(job, kJobSize) || read32(job + kJobCallbackOffset) != 0) {
            return false;
        }
    }
    return true;
}

} // namespace task_queue
