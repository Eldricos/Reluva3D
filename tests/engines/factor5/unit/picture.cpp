// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Rogue Squadron 3D's frames in the window: as the game draws them, with
// their 3D on the graphics card, and in widescreen.
//
//   reluva-tests factor5.unit.picture

#include "common/headless_system.h"
#include "engines/factor5/picture.h"

#include "tests/support/recording_renderer.h"
#include "tests/support/test.h"

#include <memory>

using namespace reluva;
using namespace reluva::factor5;

namespace {

using Settings = std::map<std::string, std::string>;

// A window that keeps what it was last given, with a graphics card or not.
class Window : public HeadlessSystem {
public:
    explicit Window(bool card) : _card(card) {}
    Surface shown;
    std::unique_ptr<test::RecordingRenderer> renderer;
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        shown = screen;
    }
    Error init3D(int width, int height, gfx::Renderer3D *&out) override {
        out = nullptr;
        if (!_card)
            return Error::fail("no graphics card");
        renderer = std::make_unique<test::RecordingRenderer>(width, height);
        out = renderer.get();
        return Error::success();
    }

private:
    bool _card;
};

std::vector<uint32_t> frame(int width, int height, uint32_t color) {
    return std::vector<uint32_t>(size_t(width) * size_t(height), color);
}

Event mouse(int x, int y) {
    Event ev;
    ev.type = EventType::kMouseMove;
    ev.mouseX = x, ev.mouseY = y;
    ev.moveX = 6, ev.moveY = 9;
    return ev;
}

void testInSoftware(const std::filesystem::path & /*tmp*/) {
    Window window(true);
    Picture picture(window, {});
    CHECK(!picture.open() && !picture.onCard() && picture.wideWidth() == 0);
    CHECK(window.shown.w == 640 && window.shown.h == 480);
    CHECK(!picture.show(frame(640, 480, 0x00102030), 640, 480, nullptr));
    const uint8_t *at = window.shown.row(0);
    CHECK(at[0] == 0x10 && at[1] == 0x20 && at[2] == 0x30 && at[3] == 255);
    Event ev = mouse(100, 50);
    picture.toGame(ev);
    CHECK(ev.mouseX == 100 && ev.mouseY == 50 && ev.moveX == 6);
}

void testOnCard(const std::filesystem::path & /*tmp*/) {
    Window window(true);
    Picture picture(window, {{"drawing", "gpu"}, {"renderscale", "3"}, {"antialiasing", "off"}});
    CHECK(!picture.open() && picture.onCard());
    CHECK(window.renderer && window.renderer->width() == 1920 && window.renderer->height() == 1440);
    CHECK(window.renderer && window.renderer->samples == 1);
    // Where the frame's alpha is 0, its 3D shows; without any, nothing does.
    x86::DirectX::Scene scene;
    scene.width = 640, scene.height = 480;
    CHECK(!picture.show(frame(640, 480, 0x00102030), 640, 480, &scene));
    CHECK(window.renderer && window.renderer->shown.row(0)[3] == 0);
    CHECK(!picture.show(frame(640, 480, 0x00102030), 640, 480, nullptr));
    CHECK(window.renderer && window.renderer->shown.row(0)[3] == 255);
    Event ev = mouse(300, 150);
    picture.toGame(ev);
    CHECK(ev.mouseX == 100 && ev.mouseY == 50 && ev.moveX == 2 && ev.moveY == 3);

    Window without(false);
    Picture software(without, {{"drawing", "gpu"}});
    CHECK(!software.open() && !software.onCard() && without.shown.w == 640);
}

// The menus in the middle of the wide window, flight filling it.
void testWide(const std::filesystem::path & /*tmp*/) {
    Window window(false);
    Picture picture(window, {{"widescreen", "16:9"}});
    CHECK(!picture.open() && picture.wideWidth() == 854 && window.shown.w == 854);
    CHECK(!picture.show(frame(640, 480, 0xffffffff), 640, 480, nullptr));
    CHECK(window.shown.w == 854 && window.shown.h == 480);
    const uint8_t *row = window.shown.row(7);
    CHECK(row[4 * 106] == 0 && row[4 * 107] == 255 && row[4 * 746] == 255 && row[4 * 747] == 0);
    Event ev = mouse(117, 20);
    picture.toGame(ev);
    CHECK(ev.mouseX == 10);
    ev = mouse(0, 20);
    picture.toGame(ev);
    CHECK(ev.mouseX == 0);
    CHECK(!picture.show(frame(854, 480, 0xffffffff), 854, 480, nullptr));
    CHECK(window.shown.row(7)[0] == 255 && window.width() == 854);
    ev = mouse(117, 20);
    picture.toGame(ev);
    CHECK(ev.mouseX == 117);
}

} // namespace

static const reluva::test::Suite kSuite("factor5.unit.picture", {
                                                                    {"in software", testInSoftware},
                                                                    {"on the card", testOnCard},
                                                                    {"wide", testWide},
                                                                });
