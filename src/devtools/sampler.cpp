// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "devtools/sampler.h"

#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))

#include "devtools/symbols.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// After windows.h, whose types it uses.
#include <timeapi.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace reluva::tool {

namespace {

constexpr int kMostFrames = 64;

// The calls a stopped thread is in, the innermost first. Takes no memory,
// whose lock the thread may hold.
int walk(HANDLE thread, void **frames) {
    alignas(16) CONTEXT c{};
    c.ContextFlags = CONTEXT_FULL;
    if (!GetThreadContext(thread, &c))
        return 0;
    int count = 0;
    while (count < kMostFrames && c.Rip) {
        frames[count++] = reinterpret_cast<void *>(c.Rip);
        DWORD64 base = 0;
        if (RUNTIME_FUNCTION *function = RtlLookupFunctionEntry(c.Rip, &base, nullptr)) {
            void *handler = nullptr;
            DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, function, &c, &handler, &frame, nullptr);
        } else if (count == 1) { // calls nothing, so where it returns to is on top
            c.Rip = *reinterpret_cast<const DWORD64 *>(c.Rsp);
            c.Rsp += 8;
        } else {
            break;
        }
    }
    return count;
}

std::string nameOf(const void *at, bool returned) {
    const Place p = placeOf(at, returned);
    if (!p.module[0])
        return "(the game's own code, translated)";
    return std::string(p.function[0] ? p.function : "?") + "  [" + p.module + "]";
}

void printMost(const char *title, const std::map<std::string, size_t> &counts, size_t samples, size_t most) {
    std::vector<std::pair<std::string, size_t>> order(counts.begin(), counts.end());
    std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    std::printf("  %s\n", title);
    for (size_t i = 0; i < std::min(most, order.size()); ++i)
        std::printf("  %5.1f%%  %.140s\n", 100.0 * double(order[i].second) / double(samples), order[i].first.c_str());
}

} // namespace

struct Sampler::State {
    HANDLE thread = nullptr;
    std::thread sampling;
    std::atomic<bool> ending{false};
    std::vector<std::vector<void *>> samples;

    void run() {
        timeBeginPeriod(1);
        while (!ending) {
            Sleep(1);
            void *frames[kMostFrames];
            if (SuspendThread(thread) == DWORD(-1))
                break;
            const int count = walk(thread, frames);
            ResumeThread(thread);
            if (count)
                samples.emplace_back(frames, frames + count);
        }
        timeEndPeriod(1);
    }
};

Sampler::Sampler() : _state(std::make_unique<State>()) {
}

Sampler::~Sampler() {
    stop();
}

bool Sampler::supported() {
    return true;
}

void Sampler::start() {
    stop();
    _state->samples.clear();
    _state->ending = false;
    if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &_state->thread, 0, FALSE,
                        DUPLICATE_SAME_ACCESS))
        _state->sampling = std::thread([this] { _state->run(); });
}

void Sampler::stop() {
    _state->ending = true;
    if (_state->sampling.joinable())
        _state->sampling.join();
    if (_state->thread)
        CloseHandle(_state->thread);
    _state->thread = nullptr;
}

void Sampler::print() const {
    std::map<std::pair<void *, bool>, std::string> names;
    std::map<std::string, size_t> running;
    std::map<std::string, size_t> within;
    for (const auto &sample : _state->samples) {
        std::set<std::string> once;
        for (size_t i = 0; i < sample.size(); ++i) {
            std::string &name = names[{sample[i], i > 0}];
            if (name.empty())
                name = nameOf(sample[i], i > 0);
            if (i == 0)
                ++running[name];
            once.insert(name);
        }
        for (const std::string &name : once)
            ++within[name];
    }
    const size_t samples = _state->samples.size();
    std::printf("  %zu samples\n", samples);
    printMost("running:", running, samples, 30);
    printMost("running, or waiting for what it called:", within, samples, 70);
}

} // namespace reluva::tool

#else

namespace reluva::tool {

struct Sampler::State {};

Sampler::Sampler() = default;
Sampler::~Sampler() = default;

bool Sampler::supported() {
    return false;
}

void Sampler::start() {
}
void Sampler::stop() {
}
void Sampler::print() const {
}

} // namespace reluva::tool

#endif
