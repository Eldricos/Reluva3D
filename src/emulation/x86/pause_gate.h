// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>

namespace reluva::x86 {

/** Cooperative suspension handshake for a worker owning the virtual CPU.
 * The worker calls checkpoint only at safe boundaries, without host locks.
 * The controller must resume or close before joining the worker.
 */
class PauseGate {
public:
    /** Request suspension and wait for the worker to acknowledge it.
     * Suspend/resume are called by one controller thread.
     * A timed-out request is withdrawn; it cannot suspend a later checkpoint.
     */
    bool suspend(std::chrono::milliseconds timeout) {
        std::unique_lock lock(_mutex);
        if (_closed)
            return false;
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        // Do not acknowledge a new request using the previous parked state.
        if (!_requested && _parked &&
            !_changed.wait_until(lock, deadline, [&] { return !_parked || _closed; }))
            return false;
        if (_closed)
            return false;
        _requested = true;
        if (!_changed.wait_until(lock, deadline, [&] { return _parked || !_requested || _closed; })) {
            _requested = false;
            _changed.notify_all();
            return false;
        }
        return _parked && _requested && !_closed;
    }

    /** Release a suspended worker or cancel an outstanding request. */
    void resume() {
        std::lock_guard lock(_mutex);
        _requested = false;
        _changed.notify_all();
    }

    /** Release all waits permanently before worker shutdown. */
    void close() {
        std::lock_guard lock(_mutex);
        _closed = true;
        _requested = false;
        _changed.notify_all();
    }

    /** Whether a suspension request is currently pending. */
    bool requested() const {
        std::lock_guard lock(_mutex);
        return _requested;
    }

    /** Park at a safe boundary. Clock callbacks run on the worker and
     * must not acquire this gate or throw. No guest state is changed here.
     */
    template<class Freeze, class Thaw>
    void checkpoint(Freeze freeze, Thaw thaw) {
        std::unique_lock lock(_mutex);
        if (!_requested || _closed)
            return;
        freeze();
        _parked = true;
        _changed.notify_all();
        _changed.wait(lock, [&] { return !_requested || _closed; });
        thaw();
        _parked = false;
        _changed.notify_all();
    }

private:
    mutable std::mutex _mutex;
    std::condition_variable _changed;
    bool _requested = false;
    bool _parked = false;
    bool _closed = false;
};

} // namespace reluva::x86
