// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI as a whole, without any game's files: the basic engine test, run by
// ctest and CI. It makes a small game of its own, has the engine find it and
// check its files, and compares what happens with its record
// (tests/engines/agi/data/engine-record.txt).
//
//   reluva-tests agi.engine [--update]

#include "engines/registry.h"

#include "tests/engines/agi/install.h"
#include "tests/support/record.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;

namespace {

void engineTest(const std::filesystem::path &tmp) {
    const std::filesystem::path dir = tmp / "install";
    test::madeUpGame("MG").write(dir);
    test::Record rec;
    const MetaEngine *engine = findEngine("agi");
    if (!engine)
        return test::fail("agi isn't registered");
    const auto found = engine->detect(dir);
    rec.add("detect.games", int64_t(found.size()));
    if (!found.empty())
        rec.add("detect.description", found[0].description);
    rec.add("verify.whole", engine->verifyGameFiles("mumg", dir) ? "damaged" : "whole");
    std::filesystem::resize_file(dir / "vol.2", 100);
    // A line of the record is one value.
    std::string message = engine->verifyGameFiles("mumg", dir).message;
    std::ranges::replace(message, '\n', ' ');
    rec.add("verify.short", message);
    rec.check(RELUVA_SOURCE_DIR "/tests/engines/agi/data/engine-record.txt", "agi.engine",
              "tests/engines/agi/engine.cpp");
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.engine", {
                             {"find and check", [](const std::filesystem::path &tmp) { engineTest(tmp); }},
                         });
