// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Waitable timers, timer queues and fibers among the XP-era calls
// (Win32Process::provideXpCalls), as Microsoft documents them. The timers
// need host threads (useHostThreads); fibers don't.

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kInfinite = 0xffffffffu;
constexpr uint32_t kInvalid = 0xffffffffu;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr uint32_t kErrorNotSupported = 50;
constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorIoPending = 997;
constexpr uint32_t kErrorAlreadyFiber = 1280;

struct TimerQueue : KernelObject {};

// A fiber's record, of Reluva's own layout but for its first field, the
// fiber's data, which GetFiberData (a macro) reads. The registers a
// called function keeps, and the thread block's exception list and stack
// bounds, are kept for it while it doesn't run.
namespace fiber {
constexpr uint32_t kData = 0;
constexpr uint32_t kEsp = 8;
constexpr uint32_t kRegisters = 12; // EBX, ESI, EDI, EBP
constexpr uint32_t kBlock = 28;     // the thread block's +0, +4 and +8
constexpr uint32_t kStack = 40;     // its stack's lowest address, if it has its own
constexpr uint32_t kSize = 64;
} // namespace fiber

constexpr uint32_t kFiberField = 0x10; // in the thread's block
constexpr int kKept[4] = {Cpu::EBX, Cpu::ESI, Cpu::EDI, Cpu::EBP};

} // namespace

uint64_t Win32Process::fileTimeNow() const {
    constexpr uint64_t kSecondsTo1970 = 11644473600ull;
    return (uint64_t(date()) + kSecondsTo1970) * 10000000ull;
}

void Win32Process::refreshTimers() {
    const uint64_t t = now();
    for (auto it = _waitableTimers.begin(); it != _waitableTimers.end();) {
        auto w = it->lock();
        if (!w) {
            it = _waitableTimers.erase(it);
            continue;
        }
        ++it;
        if (!w->active || t < w->due)
            continue;
        w->signaled = true;
        if (w->routine) {
            const uint64_t when = fileTimeNow();
            queueApc(w->thread, w->routine, {w->argument, uint32_t(when), uint32_t(when >> 32)});
        }
        if (w->period) {
            w->due += w->period;
            if (w->due <= t) // fallen behind: no burst to catch up
                w->due = t + w->period;
        } else {
            w->active = false;
        }
    }
}

uint32_t Win32Process::runQueueTimers() {
    while (!ending()) {
        bool any = false;
        uint64_t due = 0;
        for (const auto &[handle, timer] : _queueTimers)
            if (timer.due && (!any || timer.due < due)) {
                any = true;
                due = timer.due;
            }
        const uint32_t changes = _queueChanges;
        const auto changed = [this, changes] { return _queueChanges != changes || ending(); };
        if (!any) {
            wait(changed, kInfinite);
            continue;
        }
        if (const uint64_t t = now(); t < due) {
            wait(changed, uint32_t(std::min<uint64_t>(due - t, kInfinite - 1)));
            continue;
        }
        // One due timer's callback, then the list again: it may change them.
        for (auto &[handle, timer] : _queueTimers) {
            if (!timer.due || timer.due > now())
                continue;
            const QueueTimer copy = timer;
            timer.due = copy.period ? std::max(copy.due + copy.period, now()) : 0;
            _queueRunning = handle;
            uint32_t result = 0;
            const Error e = _cpu.call(copy.callback, {copy.parameter, 1}, result); // TimerOrWaitFired: TRUE
            _queueRunning = 0;
            if (e) {
                if (!ending()) {
                    _failure = "timer queue callback: " + e.message;
                    _exiting = true;
                }
                return 0;
            }
            break;
        }
    }
    return 0;
}

void Win32Process::addXpTimerCalls() {
    const char *k = "KERNEL32.dll";
    // CreateWaitableTimer(security, manual reset, name): not signalled
    // and not set. A name doesn't make it findable by another program,
    // as none runs.
    addMissing(k, "CreateWaitableTimerA", 3, [this](Cpu &c) {
        auto w = std::make_shared<WaitableTimer>();
        w->manualReset = c.arg(1) != 0;
        _waitableTimers.push_back(w);
        _lastError = 0;
        return addHandle(w);
    });
    addWide(k, "CreateWaitableTimer", "--s");
    // SetWaitableTimer(timer, due*, period, routine, argument, resume):
    // due in 100 ns units, from now if negative, else a FILETIME in UTC.
    // Setting it makes it not signalled, and takes back the routines it
    // queued and haven't run; so does CancelWaitableTimer, which leaves
    // it as signalled as it was. Nothing wakes the computer, so `resume`
    // gives ERROR_NOT_SUPPORTED, with success.
    const auto takeBack = [this](const WaitableTimer &w) {
        if (!w.routine)
            return;
        auto &queue = _apcs[w.thread];
        queue.erase(std::remove_if(queue.begin(), queue.end(),
                                   [&](const Apc &a) {
                                       return a.routine == w.routine && !a.args.empty() && a.args[0] == w.argument;
                                   }),
                    queue.end());
    };
    addMissing(k, "SetWaitableTimer", 6, [this, takeBack](Cpu &c) {
        auto w = object<WaitableTimer>(c.arg(0));
        if (!w || !c.valid(c.arg(1), 8)) {
            _lastError = w ? kErrorInvalidParameter : kErrorInvalidHandle;
            return 0u;
        }
        takeBack(*w);
        const int64_t due = int64_t(uint64_t(c.read32(c.arg(1) + 4)) << 32 | c.read32(c.arg(1)));
        const uint64_t t = now();
        const uint64_t at = fileTimeNow();
        if (due < 0)
            w->due = t + uint64_t(-due) / 10000;
        else
            w->due = t + (uint64_t(due) > at ? (uint64_t(due) - at) / 10000 : 0);
        w->active = true;
        w->signaled = false;
        w->period = c.arg(2);
        w->routine = c.arg(3);
        w->argument = c.arg(4);
        w->thread = runningThreadId();
        _lastError = c.arg(5) ? kErrorNotSupported : 0;
        return 1u;
    });
    addMissing(k, "CancelWaitableTimer", 1, [this, takeBack](Cpu &c) {
        auto w = object<WaitableTimer>(c.arg(0));
        if (!w) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        takeBack(*w);
        w->active = false;
        return 1u;
    });

    // Timer queues: their callbacks, callback(parameter, TRUE), run one at
    // a time on a thread of their own, of normal priority. Windows has a
    // pool of threads for them; one runs here.
    addMissing(k, "CreateTimerQueue", 0, [this](Cpu &) { return addHandle(std::make_shared<TimerQueue>()); });
    // CreateTimerQueueTimer(timer*, queue, callback, parameter, due, period,
    // flags), in milliseconds; WT_EXECUTEONLYONCE (8) ignores the period.
    addMissing(k, "CreateTimerQueueTimer", 7, [this](Cpu &c) {
        if (!c.valid(c.arg(0), 4) || !c.arg(2) || (c.arg(1) && !object<TimerQueue>(c.arg(1)))) {
            _lastError = c.arg(1) && !object<TimerQueue>(c.arg(1)) ? kErrorInvalidHandle : kErrorInvalidParameter;
            return 0u;
        }
        if (!_hostThreads) {
            _lastError = kErrorNotSupported;
            return 0u;
        }
        if (!_queueThread) {
            _queueThread = createThread([this] { return runQueueTimers(); }, false, "timer queue", true);
            if (!_queueThread) {
                _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
                return 0u;
            }
        }
        QueueTimer timer;
        timer.queue = c.arg(1);
        timer.callback = c.arg(2);
        timer.parameter = c.arg(3);
        timer.due = now() + c.arg(4);
        timer.period = (c.arg(6) & 8) ? 0 : c.arg(5);
        const uint32_t handle = _nextQueueTimer++;
        _queueTimers[handle] = timer;
        ++_queueChanges;
        c.write32(c.arg(0), handle);
        return 1u;
    });
    addMissing(k, "ChangeTimerQueueTimer", 4, [this](Cpu &c) {
        auto it = _queueTimers.find(c.arg(1));
        if (it == _queueTimers.end()) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        it->second.due = now() + c.arg(2);
        it->second.period = c.arg(3);
        ++_queueChanges;
        return 1u;
    });
    // Deleting a timer whose callback runs: with INVALID_HANDLE_VALUE, once
    // it has returned; with an event, the event set then; with none,
    // ERROR_IO_PENDING, the timer gone all the same. From the callback
    // itself, at once.
    const auto deleteTimers = [this](Cpu &c, const std::function<bool(uint32_t, const QueueTimer &)> &which,
                                     uint32_t event) {
        bool running = false;
        for (auto it = _queueTimers.begin(); it != _queueTimers.end();) {
            if (!which(it->first, it->second)) {
                ++it;
                continue;
            }
            running = running || _queueRunning == it->first;
            it = _queueTimers.erase(it);
        }
        ++_queueChanges;
        const bool fromCallback = _queueThread && currentThread() == _queueThread.get();
        if (running && !fromCallback) {
            if (!event) {
                _lastError = kErrorIoPending;
                return 0u;
            }
            const uint32_t was = _queueRunning;
            wait([this, was] { return _queueRunning != was; }, kInfinite);
            if (ending())
                c.abort("the process is ending");
        }
        if (event && event != kInvalid)
            setEvent(event);
        return 1u;
    };
    addMissing(k, "DeleteTimerQueueTimer", 3, [this, deleteTimers](Cpu &c) {
        if (!_queueTimers.count(c.arg(1))) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        const uint32_t timer = c.arg(1);
        return deleteTimers(c, [timer](uint32_t h, const QueueTimer &) { return h == timer; }, c.arg(2));
    });
    const auto deleteQueue = [this, deleteTimers](Cpu &c, uint32_t queue, uint32_t event) {
        if (!object<TimerQueue>(queue)) {
            _lastError = kErrorInvalidHandle;
            return 0u;
        }
        const uint32_t done =
            deleteTimers(c, [queue](uint32_t, const QueueTimer &t) { return t.queue == queue; }, event);
        closeHandle(queue);
        return done;
    };
    addMissing(k, "DeleteTimerQueueEx", 2, [deleteQueue](Cpu &c) { return deleteQueue(c, c.arg(0), c.arg(1)); });
    addMissing(k, "DeleteTimerQueue", 1, [deleteQueue](Cpu &c) { return deleteQueue(c, c.arg(0), 0); });
}

void Win32Process::addXpFiberCalls() {
    const char *k = "KERNEL32.dll";
    // A fiber's function returning ends its thread, as on Windows.
    const uint32_t fiberEnd = _cpu.addNative("a fiber's end", [this, k](Cpu &c) {
        if (provides(k, "ExitThread"))
            callStandIn(k, "ExitThread", {0});
        else
            c.abort("a fiber's function returned, which ends its thread");
        return 0u;
    });
    const auto current = [this] { return _cpu.read32(_cpu.fsBase + kFiberField); };
    // ConvertThreadToFiber(data): the thread's first fiber, on its own stack.
    addMissing(k, "ConvertThreadToFiber", 1, [this, current](Cpu &c) {
        if (current()) {
            _lastError = kErrorAlreadyFiber;
            return 0u;
        }
        const uint32_t f = _arena->alloc(fiber::kSize);
        if (!f)
            return 0u;
        for (uint32_t i = 0; i < fiber::kSize; i += 4)
            c.write32(f + i, 0);
        c.write32(f + fiber::kData, c.arg(0));
        c.write32(c.fsBase + kFiberField, f);
        return f;
    });
    // CreateFiber(stack size, function, data): it starts, when first
    // switched to, in function(data). The stack is 1 MB if asked for none,
    // else as asked in multiples of 64 KB.
    addMissing(k, "CreateFiber", 3, [this, fiberEnd](Cpu &c) {
        uint32_t size = c.arg(0) ? (c.arg(0) + 0xffff) & ~0xffffu : kThreadStackSize;
        const uint32_t stack = _arena->alloc(size, 0x10000);
        const uint32_t f = stack ? _arena->alloc(fiber::kSize) : 0;
        if (!f) {
            if (stack)
                _arena->free(stack);
            _lastError = 8; // ERROR_NOT_ENOUGH_MEMORY
            return 0u;
        }
        for (uint32_t i = 0; i < fiber::kSize; i += 4)
            c.write32(f + i, 0);
        const uint32_t top = stack + size;
        // As if it had called SwitchToFiber: its return goes to the
        // function, which returns to the end.
        c.write32(top - 16, c.arg(1));
        c.write32(top - 12, 0); // SwitchToFiber's argument
        c.write32(top - 8, fiberEnd);
        c.write32(top - 4, c.arg(2));
        c.write32(f + fiber::kData, c.arg(2));
        c.write32(f + fiber::kEsp, top - 16);
        c.write32(f + fiber::kBlock, 0xffffffffu); // no exception handlers yet
        c.write32(f + fiber::kBlock + 4, top);
        c.write32(f + fiber::kBlock + 8, stack);
        c.write32(f + fiber::kStack, stack);
        return f;
    });
    // SwitchToFiber(fiber): this one's state kept, the other's taken. The
    // stand-in returns on the other's stack, to where it last switched.
    addMissing(k, "SwitchToFiber", 1, [current](Cpu &c) {
        const uint32_t from = current();
        const uint32_t to = c.arg(0);
        if (!from || !c.valid(to, fiber::kSize)) {
            c.abort("SwitchToFiber from a thread that isn't a fiber, or to something that isn't one");
            return 0u;
        }
        c.write32(from + fiber::kEsp, c.reg[Cpu::ESP]);
        for (int i = 0; i < 4; ++i)
            c.write32(from + fiber::kRegisters + 4 * i, c.reg[kKept[i]]);
        for (uint32_t i = 0; i < 3; ++i)
            c.write32(from + fiber::kBlock + 4 * i, c.read32(c.fsBase + 4 * i));
        c.reg[Cpu::ESP] = c.read32(to + fiber::kEsp);
        for (int i = 0; i < 4; ++i)
            c.reg[kKept[i]] = c.read32(to + fiber::kRegisters + 4 * i);
        for (uint32_t i = 0; i < 3; ++i)
            c.write32(c.fsBase + 4 * i, c.read32(to + fiber::kBlock + 4 * i));
        c.write32(c.fsBase + kFiberField, to);
        return 4u;
    });
    // DeleteFiber(fiber): its stack given back; the one running ends its
    // thread.
    addMissing(k, "DeleteFiber", 1, [this, k, current](Cpu &c) {
        const uint32_t f = c.arg(0);
        if (f == current()) {
            if (provides(k, "ExitThread"))
                callStandIn(k, "ExitThread", {0});
            else
                c.abort("DeleteFiber of the fiber running, which ends its thread");
            return 0u;
        }
        if (const uint32_t stack = c.read32(f + fiber::kStack))
            _arena->free(stack);
        _arena->free(f);
        return 0u;
    });
    // ConvertFiberToThread: the thread's first fiber given back.
    addMissing(k, "ConvertFiberToThread", 0, [this, current](Cpu &c) {
        const uint32_t f = current();
        if (!f) {
            _lastError = kErrorInvalidParameter;
            return 0u;
        }
        c.write32(c.fsBase + kFiberField, 0);
        if (!c.read32(f + fiber::kStack))
            _arena->free(f);
        return 1u;
    });
}

} // namespace reluva::x86
