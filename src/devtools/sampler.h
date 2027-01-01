// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::tool {

/**
 * Where a thread's time goes, waiting included: about once a millisecond
 * the thread is stopped for a moment, and the calls it's in noted. For
 * measuring on a computer without a profiler, by someone who needn't know
 * one. Windows on x64 only; elsewhere there's perf, and it does nothing.
 */
class Sampler {
public:
    Sampler();
    ~Sampler();
    Sampler(const Sampler &) = delete;
    Sampler &operator=(const Sampler &) = delete;

    static bool supported();
    /** Begins with the thread that calls it. */
    void start();
    void stop();
    /** Prints the functions most often the one running, and most often anywhere in the calls. */
    void print() const;

private:
    struct State;
    std::unique_ptr<State> _state;
};

} // namespace reluva::tool
