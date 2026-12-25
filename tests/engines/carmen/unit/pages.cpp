// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Carmen Sandiego's data viewer: its pages, drawn from a made-up game and
// moved through by their keys.

#include "common/events.h"
#include "common/headless_system.h"
#include "engines/carmen/pages/pages.h"
#include "engines/viewer_registry.h"
#include "tests/engines/carmen/install.h"
#include "tests/support/test.h"

#include <algorithm>
#include <array>

using namespace reluva;
using namespace reluva::carmen;

namespace {

using Pixels = std::vector<uint8_t>;

Pixels drawn(Page &page) {
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    page.draw(screen);
    return screen.pixels;
}

Pixels after(Page &page, uint32_t key) {
    page.handleKey(key);
    return drawn(page);
}

std::array<int, 3> at(const Pixels &pixels, int x, int y) {
    const uint8_t *p = pixels.data() + (size_t(y) * size_t(kPageW) + size_t(x)) * 4;
    return {p[0], p[1], p[2]};
}

void testWrap() {
    using Lines = std::vector<std::string>;
    CHECK(wrapText("one two three", 7) == Lines({"one two", "three"}));
    CHECK(wrapText("one two three", 13) == Lines({"one two three"}));
    CHECK(wrapText("one\rtwo", 20) == Lines({"one", "two"}));
    CHECK(wrapText("abcdefgh ij", 3) == Lines({"abc", "def", "gh", "ij"}));
    CHECK(wrapText("", 5) == Lines({""}));
    // The game's code for ø is one character wide.
    CHECK(wrapText("K\x1f"
                   "ge Bay",
                   4) == Lines({"K\u00f8ge", "Bay"}));
}

void testStep() {
    int current = 1;
    CHECK(stepThrough(key::kRight, 3, current) && current == 2);
    CHECK(stepThrough(key::kRight, 3, current) && current == 2);
    CHECK(stepThrough(key::kHome, 3, current) && current == 0);
    CHECK(stepThrough(key::kLeft, 3, current) && current == 0);
    CHECK(stepThrough(key::kEnd, 3, current) && current == 2);
    CHECK(!stepThrough(key::kUp, 3, current) && current == 2);
    CHECK(stepThrough(key::kEnd, 0, current) && current == 0);
}

void testPages(const std::filesystem::path &tmp) {
    GameData data;
    CHECK(!data.open({test::makeCarmen(tmp)}, tmp));
    const auto pages = makePages(data, nullptr);
    CHECK(pages.size() == 4);

    // Every page shows something else after each of its keys that has somewhere to go.
    const auto changes = [](Page &page, std::initializer_list<uint32_t> keys) {
        return std::ranges::all_of(keys, [&](uint32_t key) {
            const Pixels before = drawn(page);
            return after(page, key) != before;
        });
    };
    Page &places = *pages[0];
    CHECK(std::string(places.name()) == "Places");
    // The first place's picture, twice its size, in its own colours: its pixel (1, 0) is colour 1.
    CHECK((at(drawn(places), 11, 9) == std::array{4, 0, 255}));
    CHECK(changes(places, {key::kEnd, key::kLeft, key::kHome, key::kRight}));
    CHECK((at(drawn(places), 11, 9) == std::array{4, 4, 255}));

    Page &pictures = *pages[1];
    CHECK(changes(pictures, {'z', 'z', 'b', 'b', key::kRight, key::kPageDown, key::kDown, key::kDown, key::kDown,
                             key::kUp, key::kPageDown, key::kPageUp, key::kHome, key::kEnd}));
    // Nothing past the last.
    CHECK(!changes(pictures, {key::kRight}) && !changes(pictures, {key::kDown}) && !changes(pictures, {'x'}));

    Page &texts = *pages[2];
    CHECK(changes(texts, {key::kRight, key::kRight, key::kRight, key::kPageDown, key::kUp, key::kEnd, key::kHome}));

    Page &sounds = *pages[3];
    CHECK(changes(sounds, {key::kDown, key::kSpace, key::kEnd, key::kHome}));
    CHECK(!changes(sounds, {key::kPageUp}));
}

void testSounds(const std::filesystem::path &tmp) {
    GameData data;
    CHECK(!data.open({test::makeCarmen(tmp)}, tmp));
    audio::Mixer mixer(22050);
    const auto page = makeSoundPage(data, &mixer);
    std::vector<int16_t> out(size_t(2) * 512);
    const auto heard = [&] {
        mixer.mix(out.data(), 512);
        return std::ranges::any_of(out, [](int16_t v) { return v != 0; });
    };
    CHECK(!heard());
    page->handleKey(key::kSpace); // the speaker's, which goes on until it's stopped
    CHECK(heard() && heard());
    page->handleKey(key::kSpace);
    CHECK(!heard());
    page->handleKey(key::kSpace);
    CHECK(heard());
    page->leave();
    CHECK(!heard());
    page->handleKey(key::kSpace);
    page->handleKey(key::kDown); // another is shown
    CHECK(!heard());
    page->handleKey(key::kReturn);
    CHECK(heard());
    // The one that doesn't say its rate, and the tune.
    page->handleKey(key::kDown);
    page->handleKey(key::kSpace);
    CHECK(!heard());
    page->handleKey(key::kDown);
    page->handleKey(key::kSpace);
    CHECK(heard());
    page->leave();
    CHECK(!heard());
}

void testViewer(const std::filesystem::path &tmp) {
    test::makeCarmen(tmp);
    const MetaViewer *viewer = findViewer("carmen");
    CHECK(viewer && std::string(viewer->engineId()) == "carmen");
    GameTarget target;
    target.gameId = kGameId;
    target.path = tmp;
    HeadlessSystem system;
    // By the releases Reluva knows, which the made-up one isn't.
    const Error err = viewer->create(system, target)->run();
    CHECK(err && err.message.find("Verify Game Files") != std::string::npos && system.frames() == 0);
}

} // namespace

static const test::Suite kSuite("carmen.unit.pages", {{"wrapping", [](const std::filesystem::path &) { testWrap(); }},
                                                      {"stepping", [](const std::filesystem::path &) { testStep(); }},
                                                      {"pages", testPages},
                                                      {"playing", testSounds},
                                                      {"viewer", testViewer}});
