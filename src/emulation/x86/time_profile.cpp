// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/time_profile.h"

#include "emulation/x86/cpu.h"

#include <algorithm>
#include <array>

namespace reluva::x86 {

TimeProfile::Samples &TimeProfile::Samples::operator+=(const Samples &other) {
    total += other.total;
    emulated += other.emulated;
    for (const auto &[native, count] : other.natives)
        natives[native] += count;
    return *this;
}

TimeProfile::TimeProfile(const Cpu &cpu, std::chrono::microseconds every)
    : _cpu(cpu), _every(std::max(every, std::chrono::microseconds(1))) {
    _thread = std::thread([this] {
        std::unique_lock<std::mutex> lock(_mutex);
        while (!_wake.wait_for(lock, _every, [this] { return _stopping; })) {
            lock.unlock();
            sample();
            lock.lock();
        }
    });
}

TimeProfile::~TimeProfile() {
    stop();
}

void TimeProfile::stop() {
    {
        const std::lock_guard<std::mutex> lock(_mutex);
        _stopping = true;
    }
    _wake.notify_all();
    if (_thread.joinable())
        _thread.join();
}

void TimeProfile::sample() {
    const uint32_t running = _cpu.nativeRunning();
    const std::lock_guard<std::mutex> lock(_mutex);
    ++_samples.total;
    if (running == Cpu::kNoNative)
        ++_samples.emulated;
    else
        ++_samples.natives[running];
}

TimeProfile::Samples TimeProfile::take() {
    const std::lock_guard<std::mutex> lock(_mutex);
    Samples taken = std::move(_samples);
    _samples = {};
    return taken;
}

bool TimeProfile::waits(std::string_view name) {
    // By Microsoft's documentation, each returns only once time has passed,
    // an object is signalled or a message comes.
    static constexpr std::array<std::string_view, 12> kWaits = {
        "Sleep",
        "SleepEx",
        "WaitForSingleObject",
        "WaitForSingleObjectEx",
        "WaitForMultipleObjects",
        "WaitForMultipleObjectsEx",
        "MsgWaitForMultipleObjects",
        "MsgWaitForMultipleObjectsEx",
        "SignalObjectAndWait",
        "GetMessageA",
        "GetMessageW",
        "WaitMessage",
    };
    const size_t bang = name.find('!');
    const std::string_view function = bang == std::string_view::npos ? name : name.substr(bang + 1);
    return std::find(kWaits.begin(), kWaits.end(), function) != kWaits.end();
}

TimeProfile::Split TimeProfile::split(const Cpu &cpu, const Samples &samples) {
    Split out;
    out.total = samples.total;
    out.emulated = samples.emulated;
    for (const auto &[native, count] : samples.natives) {
        std::string name = cpu.nativeNameOf(native);
        (waits(name) ? out.waiting : out.standIns) += count;
        out.byName.emplace_back(std::move(name), count);
    }
    std::stable_sort(out.byName.begin(), out.byName.end(), [](const auto &a, const auto &b) {
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    return out;
}

} // namespace reluva::x86
