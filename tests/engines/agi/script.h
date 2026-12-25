// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Scripts made up for tests, put together from the names of their commands.

#include "engines/agi/formats/commands.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

#include <initializer_list>
#include <string>
#include <string_view>

namespace reluva::test {

/** An action's bytes, by its name. */
inline Bytes action(std::string_view name, std::initializer_list<int> arguments = {}) {
    for (int number = 0; number < 256; ++number) {
        const agi::Command *command = agi::findAction(uint8_t(number));
        if (!command || command->name != name)
            continue;
        Bytes out = {uint8_t(number)};
        for (const int argument : arguments)
            out.push_back(uint8_t(argument));
        CHECK(arguments.size() == command->arguments.size());
        return out;
    }
    fail("no action " + std::string(name));
    return {};
}

/** Actions one after the other. */
inline Bytes all(std::initializer_list<Bytes> parts) {
    Bytes out;
    for (const Bytes &part : parts)
        out.insert(out.end(), part.begin(), part.end());
    return out;
}

/** What is done only when a test is true, the test as its bytes. */
inline Bytes when(const Bytes &test, const Bytes &then) {
    Bytes out = {0xff};
    out.insert(out.end(), test.begin(), test.end());
    out.push_back(0xff);
    addLE16(out, then.size());
    out.insert(out.end(), then.begin(), then.end());
    return out;
}

/** Tests, for `when`. */
///@{
inline Bytes isSet(uint8_t flag) {
    return {7, flag};
}
inline Bytes isUnset(uint8_t flag) {
    return {0xfd, 7, flag};
}
inline Bytes worked(uint8_t controller) {
    return {12, controller};
}
///@}

} // namespace reluva::test
