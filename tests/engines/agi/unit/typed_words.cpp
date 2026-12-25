// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: finding the words in what the player typed, and `said`.

#include "engines/agi/game/typed_words.h"

#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

using Texts = std::vector<std::string>;

const std::vector<Word> kKnown = {{"the", 0}, {"please", 0}, {"yes", 23}, {"look", 30}, {"look at", 31}, {"cat", 40}};

void testFinding() {
    const TypedWords typed = findWords("  Please, LOOK at the... cat! ", kKnown);
    CHECK(typed.texts == Texts({"look at", "cat"}) && typed.groups == std::vector<uint16_t>({31, 40}));
    CHECK(typed.unknown == 0);
    // Only a whole word is one, and what joins two is left out.
    CHECK(findWords("lookat", kKnown).unknown == 1);
    CHECK(findWords("y-e's", kKnown).groups == std::vector<uint16_t>({23}));
    CHECK(findWords("", kKnown).texts.empty() && findWords(" ?! ", kKnown).texts.empty());
}

void testUnknown() {
    // "a" says nothing, though it isn't in the list; after a word that isn't known the rest isn't looked at.
    const TypedWords typed = findWords("look a dog cat", kKnown);
    CHECK(typed.texts == Texts({"look", "dog"}) && typed.unknown == 2);
}

void testSaid() {
    const TypedWords typed = findWords("look cat", kKnown);
    CHECK(said(typed, {30, 40}) && said(typed, {1, 40}) && said(typed, {30, 9999}) && said(typed, {9999}));
    CHECK(!said(typed, {30}) && !said(typed, {30, 40, 1}) && !said(typed, {40, 30}) && !said(typed, {}));
}

} // namespace

static const reluva::test::Suite kSuite("agi.unit.typed_words",
                                        {
                                            {"finding", [](const std::filesystem::path &) { testFinding(); }},
                                            {"unknown", [](const std::filesystem::path &) { testUnknown(); }},
                                            {"said", [](const std::filesystem::path &) { testSaid(); }},
                                        });
