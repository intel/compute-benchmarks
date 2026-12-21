/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#include "framework/utility/cpu_time_timer.h"
#include "framework/utility/error.h"
#include "framework/utility/windows/timer_clock_windows.h"
#include "framework/utility/windows/windows.h"

#include <ProcessSnapshot.h>
#include <algorithm>
#include <mutex>
#include <vector>

namespace {
using Nanoseconds = std::chrono::nanoseconds;

Nanoseconds fileTimeToDuration(const FILETIME &fileTime) {
    ULARGE_INTEGER value{};
    value.LowPart = fileTime.dwLowDateTime;
    value.HighPart = fileTime.dwHighDateTime;
    return Nanoseconds(static_cast<Nanoseconds::rep>(value.QuadPart * 100ull));
}

Nanoseconds getThreadTickTime(HANDLE thread) {
    FILETIME creationTime{};
    FILETIME exitTime{};
    FILETIME kernelTime{};
    FILETIME userTime{};
    FATAL_ERROR_IF(GetThreadTimes(thread, &creationTime, &exitTime, &kernelTime, &userTime) == 0, "CPU time query failed");
    return fileTimeToDuration(kernelTime) + fileTimeToDuration(userTime);
}

Nanoseconds getProcessTickTime() {
    FILETIME creationTime{};
    FILETIME exitTime{};
    FILETIME kernelTime{};
    FILETIME userTime{};
    FATAL_ERROR_IF(GetProcessTimes(GetCurrentProcess(), &creationTime, &exitTime, &kernelTime, &userTime) == 0, "CPU time query failed");
    return fileTimeToDuration(kernelTime) + fileTimeToDuration(userTime);
}

// The cycle time of a thread counts at the rate of the invariant time stamp counter.
Nanoseconds getThreadCycleTime(HANDLE thread) {
    ULONG64 cycles = 0;
    FATAL_ERROR_IF(QueryThreadCycleTime(thread, &cycles) == 0, "CPU time query failed");
    return TimerClockWindows::tscTicksToDuration(cycles);
}

std::vector<DWORD> getThreadIdsOfProcess() {
    HPSS snapshot{};
    FATAL_ERROR_IF(PssCaptureSnapshot(GetCurrentProcess(), PSS_CAPTURE_THREADS, 0, &snapshot) != ERROR_SUCCESS, "Thread snapshot failed");
    HPSSWALK walkMarker{};
    FATAL_ERROR_IF(PssWalkMarkerCreate(nullptr, &walkMarker) != ERROR_SUCCESS, "Thread snapshot failed");

    std::vector<DWORD> threadIds{};
    PSS_THREAD_ENTRY thread{};
    while (PssWalkSnapshot(snapshot, PSS_WALK_THREADS, walkMarker, &thread, sizeof(thread)) == ERROR_SUCCESS) {
        if ((thread.Flags & PSS_THREAD_FLAGS_TERMINATED) == 0) {
            threadIds.push_back(thread.ThreadId);
        }
    }
    PssWalkMarkerFree(walkMarker);
    PssFreeSnapshot(GetCurrentProcess(), snapshot);
    return threadIds;
}

// GetProcessTimes advances only when a scheduler tick (15.6 ms by default) charges a running thread, and a call of
// QueryProcessCycleTime takes microseconds, which would be added to every measured window.
// The threads found by the last scan of the process are therefore counted by their cycles, and a thread created
// since then by its ticks, until a change of that tick time requests a new scan at the next start of a window.
// A thread is switched from ticks to cycles, or back when it has exited, at the value it has then, so the sum
// stays continuous.
class ProcessCpuClock {
  public:
    ~ProcessCpuClock() {
        for (const auto &thread : this->threads) {
            CloseHandle(thread.handle);
        }
    }

    // The calling thread is read next to the measured code, so the cost of reading the other threads stays out of its window.
    Nanoseconds now(bool isWindowStart) {
        const std::lock_guard<std::mutex> lock(this->mutex);
        const DWORD callingThreadId = GetCurrentThreadId();
        const HANDLE callingThread = this->getThreadHandle(callingThreadId);
        if (isWindowStart) {
            if (this->scanNeeded) {
                this->scanThreads();
            }
            const auto otherTime = this->getTimeWithoutCyclesOf(callingThreadId);
            return otherTime + getThreadCycleTime(callingThread);
        }
        const auto callingThreadTime = getThreadCycleTime(callingThread);
        return callingThreadTime + this->getTimeWithoutCyclesOf(callingThreadId);
    }

  private:
    struct Thread {
        DWORD id;
        HANDLE handle;
        Nanoseconds offset;
    };

    HANDLE getThreadHandle(DWORD threadId) {
        const auto found = std::find_if(this->threads.begin(), this->threads.end(), [&](const Thread &thread) { return thread.id == threadId; });
        if (found != this->threads.end()) {
            return found->handle;
        }
        FATAL_ERROR_IF(!this->addThread(threadId), "Thread open failed");
        return this->threads.back().handle;
    }

    bool addThread(DWORD threadId) {
        const HANDLE handle = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, threadId);
        if (handle == nullptr) {
            return false;
        }
        this->threads.push_back({threadId, handle, getThreadTickTime(handle) - getThreadCycleTime(handle)});
        this->lastProcessTime = Nanoseconds{-1};
        return true;
    }

    Nanoseconds getTimeWithoutCyclesOf(DWORD skippedThreadId) {
        // The tick times of the threads can only have changed when the one of the process did.
        const auto processTime = getProcessTickTime();
        if (processTime != this->lastProcessTime) {
            this->lastProcessTime = processTime;
            const auto newThreadsTime = this->getNewThreadsTickTime();
            if (newThreadsTime != this->lastNewThreadsTime) {
                this->scanNeeded = true;
                this->lastNewThreadsTime = newThreadsTime;
            }
        }

        Nanoseconds total = this->exitedThreadsTime + this->lastNewThreadsTime;
        for (const auto &thread : this->threads) {
            total += thread.offset;
            if (thread.id != skippedThreadId) {
                total += getThreadCycleTime(thread.handle);
            }
        }
        return total;
    }

    // Read until no tick charged a known thread in between, which would otherwise be taken for a new thread.
    Nanoseconds getNewThreadsTickTime() const {
        Nanoseconds knownThreadsTime{};
        Nanoseconds processTime{};
        do {
            knownThreadsTime = this->getKnownThreadsTickTime();
            processTime = getProcessTickTime();
        } while (knownThreadsTime != this->getKnownThreadsTickTime());
        return processTime - knownThreadsTime;
    }

    Nanoseconds getKnownThreadsTickTime() const {
        Nanoseconds total{};
        for (const auto &thread : this->threads) {
            total += getThreadTickTime(thread.handle);
        }
        return total;
    }

    void scanThreads() {
        const auto threadIds = getThreadIdsOfProcess();
        for (auto thread = this->threads.begin(); thread != this->threads.end();) {
            if (std::find(threadIds.begin(), threadIds.end(), thread->id) != threadIds.end()) {
                ++thread;
                continue;
            }
            this->exitedThreadsTime += getThreadCycleTime(thread->handle) + thread->offset - getThreadTickTime(thread->handle);
            CloseHandle(thread->handle);
            thread = this->threads.erase(thread);
        }
        for (const DWORD threadId : threadIds) {
            const bool known = std::any_of(this->threads.begin(), this->threads.end(), [&](const Thread &thread) { return thread.id == threadId; });
            if (!known) {
                this->addThread(threadId);
            }
        }
        this->lastNewThreadsTime = this->getNewThreadsTickTime();
        this->scanNeeded = false;
    }

    std::mutex mutex{};
    std::vector<Thread> threads{};
    Nanoseconds exitedThreadsTime{};
    Nanoseconds lastProcessTime{-1};
    Nanoseconds lastNewThreadsTime{};
    bool scanNeeded = true;
};
} // namespace

std::chrono::nanoseconds CpuTimeTimer::getCpuTime(Scope scope, Edge edge) {
    if (!TimerClockWindows::isTscUsed()) {
        return scope == Scope::Thread ? getThreadTickTime(GetCurrentThread()) : getProcessTickTime();
    }
    if (scope == Scope::Thread) {
        return getThreadCycleTime(GetCurrentThread());
    }

    static ProcessCpuClock processCpuClock{};
    return processCpuClock.now(edge == Edge::Start);
}
