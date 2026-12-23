// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace reluva {

/** What System::showMessage shows. */
struct Message {
    std::string title;
    std::string text;
};

/**
 * The messages waiting to be shown over a game, one at a time in the order
 * they came. Any thread may add one: most games run on a thread of their
 * own, not the one that draws.
 */
class MessageQueue {
public:
    /** How long each is shown (ms). */
    static constexpr uint64_t kShownMillis = 6000;

    /** A message as it's shown. */
    struct Shown {
        uint64_t id = 0; ///< Its own among all added, never 0.
        Message message;
    };

    /** Puts it after those already waiting. */
    void add(Message message) {
        const std::lock_guard lock(_mutex);
        _waiting.push_back({++_lastId, std::move(message)});
    }

    /**
     * The one to show at `now` (ms, never going back), or nothing. Its time
     * starts when it is first returned, so none is missed while nothing is
     * drawn.
     */
    std::optional<Shown> current(uint64_t now) {
        const std::lock_guard lock(_mutex);
        if (_since && now - *_since >= kShownMillis) {
            _waiting.pop_front();
            _since.reset();
        }
        if (_waiting.empty())
            return std::nullopt;
        if (!_since)
            _since = now;
        return _waiting.front();
    }

    /** Drops them all, for the next game. */
    void clear() {
        const std::lock_guard lock(_mutex);
        _waiting.clear();
        _since.reset();
    }

private:
    std::mutex _mutex;
    std::deque<Shown> _waiting;
    std::optional<uint64_t> _since; // when the first was first shown
    uint64_t _lastId = 0;
};

} // namespace reluva
