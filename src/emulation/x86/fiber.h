// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <functional>
#include <memory>

namespace reluva::x86 {

/**
 * A stack of its own to run code on, switched to and from by hand on one
 * host thread: ucontext on Linux and macOS, Windows' fibers there. An
 * emulated program's threads run on these, taking turns, so the whole
 * program lives on one host thread and a fork() copies all of it.
 */
class Fiber {
public:
    /** The calling thread's own stack, to switch away from and back to. */
    static std::unique_ptr<Fiber> ofThisThread();
    /**
     * A new stack that runs `body` when first switched to. `body` must not
     * return: it switches away for good once done, and the fiber is freed
     * from another.
     */
    static std::unique_ptr<Fiber> make(std::function<void()> body, size_t stackBytes);
    ~Fiber();
    Fiber(const Fiber &) = delete;
    Fiber &operator=(const Fiber &) = delete;
    /** From this fiber, which must be the one running: runs `to` until it switches back. */
    void switchTo(Fiber &to);

    struct Native;

private:
    Fiber();
    std::unique_ptr<Native> _n;
    std::function<void()> _body;
};

} // namespace reluva::x86
