// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstddef>
#include <string>

namespace reluva::familyfeud {

constexpr size_t kAnswerLength = 34;    // the letters a line of the screen holds (0x41ec)
constexpr size_t kFastMoneyLength = 17; // those kept of an answer in Fast Money (0x24fb)

/**
 * An answer or a name as it's typed: capitals, with the spaces that don't
 * count taken out once it's finished.
 */
class TypedLine {
public:
    /** @param most The letters it takes, kAnswerLength at most. */
    explicit TypedLine(size_t most = kAnswerLength);

    /** Adds a letter, or any other character; false if there's no room for it. */
    bool type(char c);
    /** Takes the last one back; false if there's none. */
    bool takeBack();
    /** Ends it, as Return does. */
    void finish();
    /** Leaves nothing of it, as when Fast Money's time runs out. */
    void drop();

    /** What it says. */
    std::string text() const { return _kept.substr(0, _length); }

    /**
     * What the matcher works on: the finished text, a 0, and then what the
     * original's memory has there, which may be letters that were typed and
     * taken back. It can come upon those.
     */
    ///@{
    const std::string &kept() const { return _kept; }
    void setKept(std::string kept);
    ///@}

private:
    std::string _kept;
    size_t _length = 0;
    size_t _most;
};

} // namespace reluva::familyfeud
