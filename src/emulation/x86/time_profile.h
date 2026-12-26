// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::x86 {

class Cpu;

/**
 * Where a run's time goes, between the program's own code and the stand-ins
 * (docs/common/x86/cpu.md#where-the-time-goes): a host thread of its own
 * looks at which native function the processor is in (Cpu::nativeRunning)
 * at a steady rate, and counts what it finds. Sampling costs the run
 * nothing but the processor's note of each native as it's entered and
 * left, which it always keeps.
 */
class TimeProfile {
public:
    /** What the samples found. */
    struct Samples {
        uint64_t total = 0;
        uint64_t emulated = 0;                // in the program's own code, interpreted or the JIT's
        std::map<uint32_t, uint64_t> natives; // in each native function, by its number (Cpu::nativeRunning)
        Samples &operator+=(const Samples &other);
    };
    /** A share of the samples, by what it was spent in. */
    struct Split {
        uint64_t total = 0;
        uint64_t emulated = 0;
        uint64_t standIns = 0; // in natives that don't wait()
        uint64_t waiting = 0;  // in natives that do
        // The natives, by name, the most sampled first (ties by name).
        std::vector<std::pair<std::string, uint64_t>> byName;
    };

    /** Begins sampling `cpu`, which has to outlive it, every `every`. */
    explicit TimeProfile(const Cpu &cpu, std::chrono::microseconds every = std::chrono::microseconds(250));
    ~TimeProfile();
    TimeProfile(const TimeProfile &) = delete;
    TimeProfile &operator=(const TimeProfile &) = delete;

    /** Stops sampling; take() still gives what's left. */
    void stop();
    /** The samples since the last take(), or since sampling began. From any thread. */
    Samples take();
    /** Takes one sample now, on the caller's thread: what the sampling thread does each time. */
    void sample();

    /**
     * Whether a stand-in of that name ("KERNEL32.dll!Sleep") waits for time
     * to pass or for another thread: Sleep and the waits on objects and for
     * messages. Time in them is the program idle, not the stand-ins' work.
     */
    static bool waits(std::string_view name);
    /** The samples by what they were spent in, the natives named by `cpu`. */
    static Split split(const Cpu &cpu, const Samples &samples);

private:
    const Cpu &_cpu;
    const std::chrono::microseconds _every;
    std::mutex _mutex;
    std::condition_variable _wake;
    bool _stopping = false;
    Samples _samples;
    std::thread _thread;
};

} // namespace reluva::x86
