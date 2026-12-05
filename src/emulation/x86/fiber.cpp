// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/fiber.h"

#include <cstdint>
#include <cstdlib>
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
// macOS gives ucontext only with this, and marks it deprecated (it works).
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include <sys/mman.h>
#include <ucontext.h>
#ifdef __APPLE__
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif
#endif

namespace reluva::x86 {

#ifdef _WIN32

struct Fiber::Native {
    void *fiber = nullptr;
    bool converted = false; // the thread made a fiber here, to be made a thread again
};

namespace {
void __stdcall fiberStart(void *self) {
    (*static_cast<std::function<void()> *>(self))();
    std::abort(); // a body must switch away for good, not return
}
} // namespace

std::unique_ptr<Fiber> Fiber::ofThisThread() {
    std::unique_ptr<Fiber> f(new Fiber());
    if (IsThreadAFiber()) {
        f->_n->fiber = GetCurrentFiber();
    } else {
        f->_n->fiber = ConvertThreadToFiber(nullptr);
        f->_n->converted = true;
    }
    return f;
}

std::unique_ptr<Fiber> Fiber::make(std::function<void()> body, size_t stackBytes) {
    std::unique_ptr<Fiber> f(new Fiber());
    f->_body = std::move(body);
    f->_n->fiber = CreateFiber(stackBytes, fiberStart, &f->_body);
    return f;
}

Fiber::~Fiber() {
    if (_n->converted)
        ConvertFiberToThread();
    else if (_n->fiber && _body)
        DeleteFiber(_n->fiber);
}

void Fiber::switchTo(Fiber &to) {
    SwitchToFiber(to._n->fiber);
}

#else

struct Fiber::Native {
    ucontext_t context{};
    void *stack = nullptr;
    size_t stackBytes = 0;
};

namespace {
// makecontext passes ints: the body's address in two halves.
void fiberStart(unsigned int high, unsigned int low) {
    const uintptr_t at = (uintptr_t(high) << 16 << 16) | uintptr_t(low);
    (*reinterpret_cast<std::function<void()> *>(at))();
    std::abort(); // a body must switch away for good, not return
}
} // namespace

std::unique_ptr<Fiber> Fiber::ofThisThread() {
    return std::unique_ptr<Fiber>(new Fiber());
}

std::unique_ptr<Fiber> Fiber::make(std::function<void()> body, size_t stackBytes) {
    std::unique_ptr<Fiber> f(new Fiber());
    f->_body = std::move(body);
    // Mapped, so only the pages used are given memory.
    void *stack = mmap(nullptr, stackBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (stack == MAP_FAILED)
        std::abort();
    f->_n->stack = stack;
    f->_n->stackBytes = stackBytes;
    getcontext(&f->_n->context);
    f->_n->context.uc_stack.ss_sp = stack;
    f->_n->context.uc_stack.ss_size = stackBytes;
    f->_n->context.uc_link = nullptr;
    const auto at = reinterpret_cast<uintptr_t>(&f->_body);
    makecontext(&f->_n->context, reinterpret_cast<void (*)()>(fiberStart), 2, unsigned(at >> 16 >> 16),
                unsigned(at & 0xffffffffu));
    return f;
}

Fiber::~Fiber() {
    if (_n->stack)
        munmap(_n->stack, _n->stackBytes);
}

void Fiber::switchTo(Fiber &to) {
    swapcontext(&_n->context, &to._n->context);
}

#endif

Fiber::Fiber() : _n(std::make_unique<Native>()) {
}

} // namespace reluva::x86
