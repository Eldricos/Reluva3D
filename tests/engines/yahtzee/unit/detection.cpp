// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/registry.h"

#include "tests/support/test.h"

using namespace reluva;

namespace {

void testRegistered() {
    const MetaEngine *engine = findEngine("yahtzee");
    CHECK(engine != nullptr);
}

void testEmptyFolder(const std::filesystem::path &tmp) {
    const MetaEngine *engine = findEngine("yahtzee");
    CHECK(engine && engine->detect(tmp).empty());
}

} // namespace

static const reluva::test::Suite
    kSuite("yahtzee.unit.detection",
           {
               {"registered", [](const std::filesystem::path &) { testRegistered(); }},
               {"empty folder", [](const std::filesystem::path &tmp) { testEmptyFolder(tmp); }},
           });
