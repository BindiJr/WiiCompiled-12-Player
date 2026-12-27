#include "hle_stubs.h"
#include "abi_bridge.h"
#include "ppc_runtime.h"
#include "memory.h"
#include "runtime_log.h"
#include "hle/mkw/guest_addresses.h"
#include "env_switches.h"
#include "guest_function_imports.h"
#include "task_queue_idle.h"

#include <chrono>

namespace {

constexpr uint32_t kTaskMessageQueueOffset = 0x0Cu;
constexpr uint32_t kTaskCurrentJobOffset = 0x48u;
constexpr uint32_t kTaskDoneQueueOffset = 0x54u;

constexpr uint32_t kJobCallbackOffset = 0x00u;
constexpr uint32_t kJobArgOffset = 0x04u;
constexpr uint32_t kJobTokenOffset = 0x08u;
constexpr uint32_t kJobUnknown3Offset = 0x0Cu;
constexpr uint32_t kJobUnknown4Offset = 0x10u;
constexpr uint32_t kJobOnDoneOffset = 0x14u;
constexpr uint32_t kJobSize = 0x18u;

bool ShouldRetryThpPrepareAfterClose(uint32_t callback, uint32_t arg, uint32_t result)
{
    if (callback != MKW_ADDR(kMovieManagerPrepareAsync) || result != 0) {
        return false;
    }
    if (arg == 0 || !Memory::Contains(arg + 0xACu, 4)) {
        return false;
    }
    const uint32_t state = Memory::Read32(arg + 0xACu);
    if (state != 0) {
        return false;
    }
    if (!Memory::Contains(MKW_ADDR(kThpInitialized), 4) || !Memory::Contains(MKW_ADDR(kThpPlayer), 4)) {
        return false;
    }
    const uint32_t thpInit = Memory::Read32(MKW_ADDR(kThpInitialized));
    const uint32_t thpOpen = Memory::Read32(MKW_ADDR(kThpPlayer));
    return thpInit != 0 && thpOpen != 0;
}

uint32_t RunMovieManagerPrepareAsync(uint32_t manager, CpuContext* cpu)
{
    if (!cpu || manager == 0 || !Memory::Contains(manager + 0xACu, 4)) {
        return 0;
    }

    if (Memory::Read32(manager + 0xACu) != 0) {
        return cpu->gpr[3];
    }

    auto callThpPlayerOpen = [&]() -> uint32_t {
        CpuContextScope scope(cpu);
        cpu->gpr[3] = manager + 0x28u;
        cpu->gpr[4] = 0;
        InvokeIndirectCpu(MKW_ADDR(kThpPlayerOpen), cpu);
        return cpu->gpr[3];
    };

    uint32_t openResult = callThpPlayerOpen();
    if (openResult == 0 && ShouldRetryThpPrepareAfterClose(MKW_ADDR(kMovieManagerPrepareAsync), manager, 0)) {
        {
            CpuContextScope scope(cpu);
            InvokeIndirectCpu(MKW_ADDR(kThpPlayerStop), cpu);
            InvokeIndirectCpu(MKW_ADDR(kThpPlayerClose), cpu);
        }
        if (Memory::Contains(MKW_ADDR(kThpPlayer), 8) && Memory::Read32(MKW_ADDR(kThpPlayer)) != 0) {
            Memory::Write32(MKW_ADDR(kThpPlayer), 0);
            Memory::Write8(MKW_ADDR(kThpPlayer) + 4, 0);
            Memory::Write8(MKW_ADDR(kThpPlayer) + 5, 0);
            Memory::Write8(MKW_ADDR(kThpPlayer) + 6, 0);
            Memory::Write8(MKW_ADDR(kThpPlayer) + 7, 0);
        }
        openResult = callThpPlayerOpen();
    }

    if (openResult == 0) {
        cpu->gpr[3] = 0;
        return 0;
    }

    {
        CpuContextScope scope(cpu);
        cpu->gpr[3] = manager + 0x10u;
        InvokeIndirectCpu(MKW_ADDR(kThpPlayerGetVideoInfo), cpu);
        InvokeIndirectCpu(MKW_ADDR(kThpPlayerCalcNeedMemory), cpu);
    }
    const uint32_t needMemory = cpu->gpr[3];
    Memory::Write32(manager + 0x20u, needMemory);
    Memory::Write32(manager + 0x24u, 0);

    const uint32_t setBufferArg = Memory::Read32(manager + 0x1Cu);
    {
        CpuContextScope scope(cpu);
        cpu->gpr[3] = setBufferArg;
        InvokeIndirectCpu(MKW_ADDR(kThpPlayerSetBuffer), cpu);
    }

    const uint32_t mode = Memory::Read32(manager + 0xA8u);
    const uint32_t audioSystem = Memory::Read32(MKW_ADDR(kMovieAudioSystemTable) + (mode << 2));
    uint32_t prepareResult = 0;
    {
        CpuContextScope scope(cpu);
        cpu->gpr[3] = Memory::Read32(manager + 0x24u);
        cpu->gpr[4] = audioSystem;
        cpu->gpr[5] = 0;
        InvokeIndirectCpu(MKW_ADDR(kThpPlayerPrepare), cpu);
        prepareResult = cpu->gpr[3];
    }
    if (prepareResult != 0) {
        Memory::Write32(manager + 0xACu, 1);
    }
    cpu->gpr[3] = prepareResult;
    return prepareResult;
}

void ClearTaskJob(uint32_t taskThread, uint32_t job)
{
    if (job == 0 || !Memory::Contains(job, kJobSize)) {
        Memory::Write32(taskThread + kTaskCurrentJobOffset, 0);
        return;
    }

    Memory::Write32(job + kJobCallbackOffset, 0);
    Memory::Write32(taskThread + kTaskCurrentJobOffset, 0);
    Memory::Write32(job + kJobCallbackOffset, 0);
    Memory::Write32(job + kJobUnknown3Offset, 0);
    Memory::Write32(job + kJobUnknown4Offset, 0);
    Memory::Write32(job + kJobOnDoneOffset, 0);
}

} // namespace

// HLE override for TaskThread_run (0x80242D7C).
// This mirrors the worker loop from the original implementation so job slots
// are retired exactly when the callback has finished.
extern "C" void TaskThread_run_HLE_80242d7c(CpuContext* ctx) {
    CpuContext* cpu = ctx ? ctx : &GetPersistentCpuContext();
    const uint32_t taskThread = cpu->gpr[3];
    if (!Memory::Contains(taskThread + kTaskMessageQueueOffset, 0x4Cu)) {
        return;
    }

    // Match the original PPC prologue: TaskThread::Run seeds GQR2-GQR5 before
    // servicing callbacks. Some worker callbacks rely on these quantization
    // registers being initialized on the task thread.
    cpu->gqr[2] = 0x00040004u;
    cpu->gqr[3] = 0x00050005u;
    cpu->gqr[4] = 0x00060006u;
    cpu->gqr[5] = 0x00070007u;

    while (true) {
        const uint32_t stackPointer = cpu->gpr[1];
        const uint32_t outMsgPtr = stackPointer >= 0x20u ? (stackPointer - 0x20u) : 0;
        if (outMsgPtr == 0 || !Memory::Contains(outMsgPtr, 4)) {
            RT_LOG(RT_TAG_HLE) << "TaskThread_run: invalid guest stack scratch for task thread 0x"
                      << std::hex << taskThread << std::dec << std::endl;
            return;
        }

        {
            CpuContextScope scope(cpu);
            cpu->gpr[3] = taskThread + kTaskMessageQueueOffset;
            cpu->gpr[4] = outMsgPtr;
            cpu->gpr[5] = 1; // OS_MESSAGE_BLOCK
            InvokeIndirectCpu(MKW_ADDR(kOsReceiveMessage), cpu);
        }

        const uint32_t job = Memory::Read32(outMsgPtr);
        Memory::Write32(taskThread + kTaskCurrentJobOffset, job);

        if (job != 0 && Memory::Contains(job, kJobSize)) {
            const uint32_t callback = Memory::Read32(job + kJobCallbackOffset);
            const uint32_t arg = Memory::Read32(job + kJobArgOffset);
            const uint32_t token = Memory::Read32(job + kJobTokenOffset);
            const uint32_t onDone = Memory::Read32(job + kJobOnDoneOffset);

            if (callback != 0) {
                CpuContextScope scope(cpu);
                if (callback == MKW_ADDR(kMovieManagerPrepareAsync)) {
                    RunMovieManagerPrepareAsync(arg, cpu);
                } else {
                    cpu->gpr[3] = arg;
                    InvokeIndirectCpu(callback, cpu);
                }
            }

            const uint32_t currentJob = Memory::Read32(taskThread + kTaskCurrentJobOffset);
            if (currentJob != 0 && onDone != 0) {
                CpuContextScope scope(cpu);
                cpu->gpr[3] = Memory::Read32(currentJob + kJobArgOffset);
                InvokeIndirectCpu(onDone, cpu);
            }

            if (Memory::Contains(taskThread + kTaskDoneQueueOffset, 4)) {
                const uint32_t doneQueue = Memory::Read32(taskThread + kTaskDoneQueueOffset);
                if (doneQueue != 0) {
                    CpuContextScope scope(cpu);
                    cpu->gpr[3] = doneQueue;
                    cpu->gpr[4] = token;
                    cpu->gpr[5] = 0; // OS_MESSAGE_NOBLOCK
                    InvokeIndirectCpu(MKW_ADDR(kOsSendMessage), cpu);
                }
            }
        }

        ClearTaskJob(taskThread, job);
    }
}
PPC_NATIVE_OVERRIDE_VOID(80242D7C, TaskThread_run_HLE_80242d7c, (CpuContext* ctx), (ctx));

// --- Loads without a wait of a whole frame per file (backlog 4o11) ---
// The game queues each archive or disc file on a worker thread and draws frames until the queue is empty, so a file
// that takes under a millisecond still costs a frame (a 12-player VS race loads about 27, one after the other).
// Doing the load at the request leaves the queue empty, and the caller's wait loop ends at once.
// From patchzyy/Wiicompiled pull requests #518 (ArchiveMgr::LoadArchiveAsync, 80540038) and #511
// (System::LoadDvdFile's worker, 8000B53C), both by veygax: one hook for the two of them here. Ours: the switch, the
// log, the queue is used as before when it holds other work (the order stays the game's), and the thread's done queue,
// which the archive loader has, gets its message as from the worker.
// On by default (Dec 27, 2026: 24 kart archives in 10 ms, not 383, at 12 screens); MKW_SYNC_LOADS=0 turns it off. MKW_LOAD_LOG=1 logs every such request, on or off.
namespace {

bool SyncLoadsOn()
{
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_SYNC_LOADS");
        return v == nullptr || v[0] != '0';
    }();
    return s_on;
}

bool LoadLogOn()
{
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_LOAD_LOG");
        return v != nullptr && v[0] == '1';
    }();
    return s_on;
}

double LoadNowMs()
{
    static const auto s_start = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s_start).count();
}

bool TaskThreadIdle(uint32_t taskThread)
{
    return task_queue::Idle(
        taskThread, [](uint32_t address) { return Memory::Read32(address); },
        [](uint32_t address, uint32_t size) { return Memory::Contains(address, size); });
}

// Why a request was queued, for the log: the done queue, and the first job slot still taken.
void LogQueued(const char* kind, uint32_t arg, uint32_t taskThread)
{
    const uint32_t jobs = Memory::Read32(taskThread + task_queue::kJobsOffset);
    const uint32_t count = Memory::Read32(taskThread + task_queue::kJobCountOffset);
    uint32_t taken = 0, first = count, callback = 0;
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        const uint32_t cb = Memory::Read32(jobs + i * task_queue::kJobSize + task_queue::kJobCallbackOffset);
        if (cb != 0) {
            if (taken++ == 0) {
                first = i;
                callback = cb;
            }
        }
    }
    RT_LOGF(RT_TAG_HLE, "load: %s %u queued at %.2f ms (thread %08X, done queue %08X, %u of %u jobs taken, first %u: %08X)\n",
            kind, arg, LoadNowMs(), taskThread, Memory::Read32(taskThread + task_queue::kDoneQueueOffset), taken, count,
            first, callback);
}

} // namespace

// EGG::TaskThread::Request(taskThread, callback, arg, token): 1 when the job was taken.
extern "C" void TaskThread_Request_80242c18(CpuContext* ctx)
{
    static const uint32_t s_loadArchive = MKW_GADDR(80540038); // ArchiveMgr::LoadArchiveAsync(source)
    static const uint32_t s_loadDvdFile = MKW_GADDR(8000B53C); // System::LoadDvdFile's worker
    // A mod with a Request of its own keeps it.
    static const bool s_modRequest = GuestFunctions::NextTranslation(MKW_GADDR(80242C18)) !=
                                     GuestFunctions::BaseTranslation(MKW_GADDR(80242C18));
    const uint32_t callback = ctx->gpr[4];
    if (callback != s_loadArchive && callback != s_loadDvdFile) {
        MKW_GUEST_NEXT(80242C18)(ctx);
        return;
    }
    const uint32_t taskThread = ctx->gpr[3];
    const uint32_t arg = ctx->gpr[5];
    const uint32_t token = ctx->gpr[6];
    const char* const kind = callback == s_loadArchive ? "archive" : "disc file";
    if (!SyncLoadsOn() || s_modRequest || !TaskThreadIdle(ctx->gpr[3])) {
        if (LoadLogOn()) {
            LogQueued(kind, arg, ctx->gpr[3]);
        }
        MKW_GUEST_NEXT(80242C18)(ctx);
        return;
    }
    const double startMs = LoadLogOn() ? LoadNowMs() : 0.0;
    {
        CpuContextScope scope(ctx);
        ctx->gpr[3] = arg;
        InvokeIndirectCpu(callback, ctx); // (through the registry: a mod's version of the loader still runs)
    }
    if (const uint32_t doneQueue = Memory::Read32(taskThread + kTaskDoneQueueOffset); doneQueue != 0) {
        CpuContextScope scope(ctx);
        ctx->gpr[3] = doneQueue;
        ctx->gpr[4] = token;
        ctx->gpr[5] = 0; // OS_MESSAGE_NOBLOCK, as TaskThread_run
        InvokeIndirectCpu(MKW_ADDR(kOsSendMessage), ctx);
    }
    Audio_HLE_PollDeferred();
    ctx->gpr[3] = 1u;
    if (LoadLogOn()) {
        RT_LOGF(RT_TAG_HLE, "load: %s %u done at once at %.2f ms, took %.2f ms\n", kind, arg, startMs,
                LoadNowMs() - startMs);
    }
}
REGISTER_NATIVE_WRAPPER_AS(0x80242C18, TaskThread_Request_80242c18, "TaskThread_Request_80242c18");
