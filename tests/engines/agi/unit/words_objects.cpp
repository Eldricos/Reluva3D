// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// AGI's unit tests: reading the words the player can type, and the inventory.

#include "engines/agi/formats/objects.h"
#include "engines/agi/formats/scramble.h"
#include "engines/agi/formats/words.h"

#include "tests/engines/agi/install.h"
#include "tests/support/test.h"

using namespace reluva;
using namespace reluva::agi;

namespace {

void addWord(test::Bytes &out, uint8_t kept, const std::string &letters, uint16_t group) {
    out.push_back(kept);
    for (const char letter : letters)
        out.push_back(uint8_t(letter ^ 0x7f));
    out.back() |= 0x80;
    out.push_back(uint8_t(group >> 8));
    out.push_back(uint8_t(group));
}

/** Three words, two under b and one under z, with the empty one the game's own file ends in. */
test::Bytes madeUpWords() {
    test::Bytes out(52);
    out[3] = uint8_t(out.size());
    addWord(out, 0, "bat", 300);
    addWord(out, 2, "th tub", 2);
    out[51] = uint8_t(out.size());
    addWord(out, 0, "zoo", 9999);
    out.push_back(0);
    return out;
}

void testWords() {
    const test::Bytes bytes = madeUpWords();
    std::vector<Word> words;
    size_t size = 0;
    CHECK(!parseWords(bytes, words, &size));
    CHECK(size == bytes.size());
    CHECK(words.size() == 3);
    if (words.size() != 3)
        return;
    CHECK(words[0].text == "bat" && words[0].group == 300);
    CHECK(words[1].text == "bath tub" && words[1].group == 2);
    CHECK(words[2].text == "zoo" && words[2].group == 9999);
}

void testDamagedWords() {
    const test::Bytes whole = madeUpWords();
    std::vector<Word> words;
    // The last byte is only where the list ends.
    for (size_t size = 0; size < whole.size() - 1; ++size)
        CHECK(parseWords(std::span(whole).first(size), words));
    test::Bytes keepsTooMuch = whole;
    keepsTooMuch[52 + 6] = 4;
    CHECK(parseWords(keepsTooMuch, words));
}

/** Two items, a cup in room 7 and a hat the player has, and room for four figures. */
test::Bytes madeUpObjects() {
    test::Bytes out = {6, 0, 3, 6, 0, 7, 10, 0, kCarried};
    for (const char letter : std::string_view("cup\0hat\0", 8))
        out.push_back(uint8_t(letter));
    scramble(out);
    return out;
}

void testObjects() {
    const test::Bytes bytes = madeUpObjects();
    ObjectList objects;
    CHECK(!parseObjects(bytes, objects));
    CHECK(objects.size == bytes.size());
    CHECK(objects.figures == 4);
    CHECK(objects.items.size() == 2);
    if (objects.items.size() != 2)
        return;
    CHECK(objects.items[0].name == "cup" && objects.items[0].room == 7);
    CHECK(objects.items[1].name == "hat" && objects.items[1].room == kCarried);
}

void testDamagedObjects() {
    const test::Bytes whole = madeUpObjects();
    ObjectList objects;
    // Down to its header and the first item's place in the table.
    for (size_t size = 6; size < whole.size(); ++size)
        CHECK(parseObjects(std::span(whole).first(size), objects));
    for (size_t size = 0; size < 3; ++size)
        CHECK(parseObjects(std::span(whole).first(size), objects));
}

} // namespace

static const reluva::test::Suite
    kSuite("agi.unit.words_objects",
           {
               {"words", [](const std::filesystem::path &) { testWords(); }},
               {"damaged words", [](const std::filesystem::path &) { testDamagedWords(); }},
               {"objects", [](const std::filesystem::path &) { testObjects(); }},
               {"damaged objects", [](const std::filesystem::path &) { testDamagedObjects(); }},
           });
