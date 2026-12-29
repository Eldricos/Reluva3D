// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Every engine says what content it takes, or why it takes none
// (docs/launcher-integration.md#content-and-translation).
//
//   reluva-tests engines.unit.content

#include "engines/registry.h"

#include "tests/support/test.h"

#include <filesystem>
#include <string>

using namespace reluva;
using namespace reluva::test;

namespace {

// Without this, four engines came without mods or translations and
// nothing said so.
void testEveryEngineSays(const std::filesystem::path &) {
    for (const MetaEngine *meta : allEngines()) {
        const bool takes = meta->contentSupport() != ContentSupport{};
        const std::string notYet = meta->contentNotYet();
        if (!takes && notYet.empty())
            fail(std::string(meta->id()) + ": names neither the content it takes nor why it takes none");
        if (takes && !notYet.empty())
            fail(std::string(meta->id()) + ": takes content but says it takes none: " + notYet);
    }
}

} // namespace

static const reluva::test::Suite kSuite("engines.unit.content", {
                                                                    {"every engine says", testEveryEngineSays},
                                                                });
