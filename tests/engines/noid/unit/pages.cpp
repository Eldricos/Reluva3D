// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The pages of Avoid the Noid's data viewer, on made-up data and on none.

#include "common/events.h"
#include "common/headless_system.h"
#include "engines/noid/pages/pages.h"
#include "engines/viewer_registry.h"
#include "tests/engines/noid/install.h"
#include "tests/support/test.h"

#include <algorithm>

using namespace reluva;
using namespace reluva::noid;

namespace {

constexpr uint8_t kRed = 12;

GameData makeData() {
    GameData data;
    data.pictures.push_back({"FLOOR0.XYZ", {Picture::blank(kScreenW, kScreenH)}});
    PictureFile &background = data.pictures.emplace_back();
    background.name = "BACKGR.XYZ";
    for (int i = 0; i < 17; ++i)
        background.pictures.push_back({8, 8, std::vector<uint8_t>(64, kRed)});
    data.player.push_back({{8, 8, std::vector<uint8_t>(64, kRed)}, std::vector<uint8_t>(64)});
    data.noids = data.player;
    data.tables.storeyY = {140, 80, 20};
    data.tables.player[0] = {0, 7, 0}; // one there's no sprite for
    data.tables.player[5] = {0};
    data.tables.noids[2] = {0};
    Floor &floor = data.tables.floors[1];
    floor.doors.shutLeft[1] = true;
    floor.waves.push_back({1, true, NoidKind::kWalking, 50, 8});
    floor.keys.push_back({100, 10});
    floor.trapDoors.push_back({2, 200});
    floor.phones.push_back({3, 60, PhoneKind::kBonus});
    floor.phones.push_back({3, 120, PhoneKind::kComputer});
    data.tables.tunes[0] = {{1000, 20}, {0, 1}};
    data.effects = {{0xff, 0x00}};
    return data;
}

std::unique_ptr<Page> pageNamed(const std::string &name, Surface &screen, const GameData &data, audio::Mixer *mixer) {
    for (auto &page : makePages(screen, data, mixer))
        if (page->name() == name)
            return std::move(page);
    test::fail("no page " + name);
    return nullptr;
}

Color at(const Surface &s, int x, int y) {
    const uint8_t *p = s.row(y) + size_t(x) * 4;
    return {p[0], p[1], p[2]};
}

bool same(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

void testFloors(const std::filesystem::path &) {
    const GameData data = makeData();
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const auto page = pageNamed("Floors", screen, data, nullptr);
    page->activate(0);
    page->handleKey(key::kRight, 0);
    page->handleKey('m', 0);
    // The phone and the trap door only show when they're used.
    CHECK(!same(at(screen, 60 * 2 + 4, 19 * 2 + 4), kColors[kRed]));
    page->handleKey(key::kSpace, 0);
    CHECK(same(at(screen, 60 * 2 + 4, 19 * 2 + 4), kColors[kRed]));
    CHECK(same(at(screen, 200 * 2 + 4, (80 + 32) * 2 + 4), kColors[kRed]));
    CHECK(!same(at(screen, 120 * 2 + 4, 19 * 2 + 4), kColors[kRed])); // the computer never rings
    const std::vector<uint8_t> plain = screen.pixels;
    page->handleKey('m', 0);
    CHECK(screen.pixels != plain);
}

void testAnimations(const std::filesystem::path &) {
    const GameData data = makeData();
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    const auto page = pageNamed("Animations", screen, data, nullptr);
    page->activate(1000);
    const std::vector<uint8_t> first = screen.pixels;
    page->update(1100); // a frame is 110 ms
    CHECK(screen.pixels == first);
    page->update(1111);
    const std::vector<uint8_t> second = screen.pixels;
    CHECK(second != first);
    page->update(1000 + 3 * 110);
    CHECK(screen.pixels == first);
    // The other one the player has, and the only one of the Noids'.
    page->handleKey(key::kDown, 1400);
    const std::vector<uint8_t> other = screen.pixels;
    CHECK(other != first);
    page->handleKey(key::kDown, 1400);
    CHECK(screen.pixels == first);
    page->handleKey(key::kRight, 1400);
    page->handleKey(key::kDown, 1400);
    CHECK(screen.pixels != first && screen.pixels != other);
}

void testSounds(const std::filesystem::path &) {
    const GameData data = makeData();
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    audio::Mixer mixer(44100);
    const auto page = pageNamed("Sounds", screen, data, &mixer);
    page->activate(0);
    page->handleKey(key::kSpace, 0);
    CHECK(mixer.isTypePlaying(audio::SoundType::kMusic));
    page->handleKey(key::kPageDown, 0); // the next kind, which stops it
    CHECK(!mixer.isTypePlaying(audio::SoundType::kMusic));
    page->handleKey(key::kReturn, 0);
    CHECK(mixer.isTypePlaying(audio::SoundType::kEffects));
    page->deactivate();
    CHECK(!mixer.isTypePlaying(audio::SoundType::kEffects));
}

// Every key on every page, with nothing to show, must do no harm.
void testNothing(const std::filesystem::path &) {
    const GameData data;
    Surface screen;
    screen.create(kPageW, kPageH, PixelFormat::kRGBA32);
    audio::Mixer mixer(44100);
    for (const auto &page : makePages(screen, data, &mixer)) {
        page->activate(0);
        for (const uint32_t k : {key::kLeft, key::kRight, key::kUp, key::kDown, key::kPageUp, key::kPageDown,
                                 key::kHome, key::kEnd, key::kSpace, key::kReturn, uint32_t('b'), uint32_t('m')}) {
            page->handleKey(k, 10);
            page->update(500);
        }
        page->deactivate();
    }
}

void testViewer(const std::filesystem::path &tmp) {
    const MetaViewer *viewer = findViewer("noid");
    if (!viewer)
        return test::fail("noid has no viewer");
    test::makeNoid(tmp);
    GameTarget target;
    target.gameId = "noid";
    target.path = tmp;
    HeadlessSystem system;
    CHECK(viewer->create(system, target)->run().message ==
          "NOID.EXE: isn't version 1.1's, the only one whose tables Reluva can find");
}

} // namespace

static const test::Suite kSuite("noid.unit.pages", {{"floors", testFloors},
                                                    {"animations", testAnimations},
                                                    {"sounds", testSounds},
                                                    {"nothing", testNothing},
                                                    {"viewer", testViewer}});
