// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <coroutine>
#include <cstdint>
#include <exception>
#include <utility>

namespace reluva::jedi {

/**
 * Something that's done over many frames, with waits in between, as the
 * original's own tasks are. One may wait for another to be done; the outermost
 * is held by its Turns.
 */
class Task {
public:
    struct Ending;
    // NOLINTBEGIN(readability-identifier-naming): what the language looks for in a coroutine
    struct promise_type {
        std::coroutine_handle<> after;

        Task get_return_object() { return Task(std::coroutine_handle<promise_type>::from_promise(*this)); }
        std::suspend_always initial_suspend() noexcept { return {}; }
        Ending final_suspend() noexcept;
        void return_void() {}
        void unhandled_exception() { std::terminate(); }
    };
    using Handle = std::coroutine_handle<promise_type>;

    /** Goes on with whoever waited for it. */
    struct Ending {
        bool await_ready() noexcept { return false; }
        std::coroutine_handle<> await_suspend(Handle done) noexcept {
            const std::coroutine_handle<> after = done.promise().after;
            return after ? after : std::noop_coroutine();
        }
        void await_resume() noexcept {}
    };
    // NOLINTEND(readability-identifier-naming)

    Task() = default;
    explicit Task(Handle handle) : _handle(handle) {}
    Task(Task &&other) noexcept : _handle(std::exchange(other._handle, {})) {}
    Task &operator=(Task &&other) noexcept {
        std::swap(_handle, other._handle);
        return *this;
    }
    ~Task() {
        if (_handle)
            _handle.destroy();
    }

    // NOLINTBEGIN(readability-identifier-naming): what the language looks for in a coroutine
    bool await_ready() const noexcept { return !_handle; }
    std::coroutine_handle<> await_suspend(std::coroutine_handle<> waiting) noexcept {
        _handle.promise().after = waiting;
        return _handle;
    }
    void await_resume() const noexcept {}
    // NOLINTEND(readability-identifier-naming)

    Handle handle() const { return _handle; }

private:
    Handle _handle;
};

inline Task::Ending Task::promise_type::final_suspend() noexcept {
    return {};
}

/**
 * When a task goes on: once its wait is over, or as soon as it's told
 * something (0x1d793, 0x1d8e5).
 */
class Turns {
public:
    static constexpr int kNothing = 0;
    static constexpr uint32_t kHeldTicks = 0x123;

    /** @param clock In ticks; it has to outlive this. */
    explicit Turns(const uint32_t &clock) : _clock(clock) {}

    /** Has a new task go on from its start in the next turn, and drops the last one. */
    void start(Task task) {
        _task = std::move(task);
        _next = _task.handle();
        _due = 0;
        _isTold = false;
    }
    void stop() {
        _next = {};
        _task = {};
    }
    bool isRunning() const { return _next && !_task.handle().done(); }

    /** Its turn in a frame. */
    void run() {
        if (isRunning() && _due <= _clock)
            resume(kNothing, 0);
    }
    /**
     * Tells it something, which ends its wait at once. The wait it goes into
     * next still ends when this one would have.
     */
    void tell(int message, int argument = 0) {
        if (!isRunning())
            return;
        _isTold = true;
        resume(message, argument);
    }

    /** What its last wait ended by; kNothing if it was over. */
    int message() const { return _message; }
    int argument() const { return _argument; }

    struct Wait {
        Turns &turns;
        // NOLINTBEGIN(readability-identifier-naming): what the language looks for in a coroutine
        bool await_ready() const noexcept { return false; }
        void await_suspend(std::coroutine_handle<> waiting) noexcept { turns._next = waiting; }
        void await_resume() const noexcept {}
        // NOLINTEND(readability-identifier-naming)
    };
    /** For a task to wait some ticks, or, with none, till its next turn whatever it was told. */
    Wait wait(uint32_t ticks) {
        if (ticks == 0 || !_isTold)
            _due = ticks == 0 ? 0 : _clock + ticks;
        _isTold = false;
        return Wait{*this};
    }
    /** The same, but with none after being told something, its turn stays when it was, as in the original. */
    Wait pause(uint32_t ticks) {
        if (!_isTold)
            _due = _clock + ticks;
        _isTold = false;
        return Wait{*this};
    }
    /** The same, but for as long as it's held it only sees every now and then whether it still is (0x338c8). */
    Task pause(uint32_t ticks, const bool &isHeld) {
        if (!isHeld) {
            co_await pause(ticks);
            co_return;
        }
        do
            co_await pause(kHeldTicks);
        while (isHeld && _message == kNothing);
    }
    /** For it to wait till it's told something. */
    Wait listen() {
        if (!_isTold)
            _due = kNever;
        _isTold = false;
        return Wait{*this};
    }

private:
    static constexpr uint32_t kNever = UINT32_MAX;

    void resume(int message, int argument) {
        _message = message;
        _argument = argument;
        _next.resume();
    }

    const uint32_t &_clock;
    Task _task;
    std::coroutine_handle<> _next;
    uint32_t _due = 0;
    bool _isTold = false; // and hasn't waited since
    int _message = kNothing;
    int _argument = 0;
};

/** When something that otherwise does its part in every frame has its turn, though it may be held (0x338c8). */
class HeldTurns {
public:
    bool begin(uint32_t clock, bool isHeld) {
        if (_isWaiting && _due > clock)
            return false;
        if (_isWaiting && isHeld)
            _due = clock + Turns::kHeldTicks;
        else
            _isWaiting = false;
        return !_isWaiting;
    }
    void end(uint32_t clock, bool isHeld) {
        _isWaiting = isHeld;
        _due = clock + Turns::kHeldTicks;
    }

private:
    bool _isWaiting = false;
    uint32_t _due = 0;
};

} // namespace reluva::jedi
