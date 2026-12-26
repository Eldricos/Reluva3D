// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a server has told a client, by number.

#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <utility>

namespace reluva::idtech3::eliteforce {

constexpr size_t kMaxBigString = 1 << 16; // of a configstring in pieces: many times the most a game state holds

/**
 * The commands a server sent a client ("print ...", "cs 544 ..."), by their
 * numbers: 1 for the first, or on from a game state's. The last kKept are
 * kept, many times what the client game is ever behind by; a number further
 * on than that is no command's (the server is wrong or means harm).
 */
class ServerCommands {
public:
    static constexpr int32_t kKept = 1024;

    ServerCommands() = default;
    /** None yet, the next to come after number `last`. */
    explicit ServerCommands(int32_t last) : _last(last > 0 ? last : 0) {}

    /**
     * Notes command `number`; those between it and the last, which never
     * came, are empty.
     * @return False, noting nothing, for one that isn't after the last or is too far on.
     */
    bool add(int32_t number, std::string text) {
        if (number <= _last || number - _last > kKept)
            return false;
        _texts.resize(_texts.size() + size_t(number - _last));
        _texts.back() = std::move(text);
        _last = number;
        if (_texts.size() > size_t(kKept))
            _texts.erase(_texts.begin(), _texts.end() - kKept);
        return true;
    }
    /** Notes the next. */
    void push(std::string text) { add(_last + 1, std::move(text)); }
    /** The number of the last there is; 0 for none. */
    int32_t last() const { return _last; }
    /** Command `number`'s text; null if there isn't one, or no longer. */
    const std::string *find(int32_t number) const {
        if (number > _last || number <= _last - int32_t(_texts.size()))
            return nullptr;
        return &_texts[_texts.size() - 1 - size_t(_last - number)];
    }
    /** Those kept, the oldest first. */
    const std::deque<std::string> &texts() const { return _texts; }

private:
    int32_t _last = 0;
    std::deque<std::string> _texts; // up to _last
};

} // namespace reluva::idtech3::eliteforce
