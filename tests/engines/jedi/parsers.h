// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// What every reader of a kind of file has to stand.

#include "common/types.h"
#include "tests/engines/jedi/fixtures.h"
#include "tests/support/damage.h"
#include "tests/support/test.h"

#include <cstddef>

namespace reluva::test {

/**
 * Checks that `parse` takes a file whole, refuses it cut short anywhere
 * but in its last `unread` bytes, and comes to no harm on damaged ones.
 */
template<typename Out>
void checkCutShort(Error (*parse)(const Bytes &, Out &), const Bytes &whole, size_t unread = 0) {
    Out out;
    CHECK(!parse(whole, out));
    for (size_t size = 0; size < whole.size() - unread; ++size)
        CHECK(parse(Bytes(whole.begin(), whole.begin() + std::ptrdiff_t(size)), out));
    eachDamaged(whole, 500, [&](const Bytes &data) { (void)parse(data, out); });
}

} // namespace reluva::test
