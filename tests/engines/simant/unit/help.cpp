// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's help.

#include "engines/simant/help.h"
#include "tests/support/test.h"

#include <filesystem>

namespace {

using namespace reluva;

void testTitles(const std::filesystem::path &) {
    CHECK(simant::titleWithoutNumber("Map Window (id=0x102)") == "Map Window");
    CHECK(simant::titleWithoutNumber("Release (All)") == "Release (All)");
    CHECK(simant::titleWithoutNumber("Glossary") == "Glossary" && simant::titleWithoutNumber("").empty());
}

} // namespace

static const test::Suite kSuite("simant.unit.help", {{"titles", testTitles}});
