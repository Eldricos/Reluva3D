// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Sparkal engine's unit tests: its answer to the game's file dialogs
// (FileChooser): choosing with the keys and the mouse, cancelling, typing
// a name to save under, and drawing over a frame.

#include "engines/sparkal/file_chooser.h"

#include "tests/support/test.h"

#include <cstring>

using namespace reluva;
using sparkal::FileChooser;

namespace {

Event press(uint32_t k) {
    Event ev;
    ev.type = EventType::kKeyDown;
    ev.key = k;
    return ev;
}

Event click(const Rect &r) {
    Event ev;
    ev.type = EventType::kMouseDown;
    ev.button = MouseButton::kLeft;
    ev.clicks = 1;
    ev.mouseX = r.left + 2;
    ev.mouseY = r.top + 2;
    return ev;
}

Event typed(const char *text) {
    Event ev;
    ev.type = EventType::kTextInput;
    std::strncpy(ev.text, text, sizeof ev.text - 1);
    return ev;
}

std::vector<std::string> cities(int count) {
    std::vector<std::string> names;
    for (int i = 0; i < count; ++i)
        names.push_back("City" + std::to_string(10 + i) + ".sc2");
    return names;
}

void testKeys(const std::filesystem::path &) {
    // The first file chosen to begin with; the arrows and a letter move.
    FileChooser c("Open from cities", {"Arena.sc2", "Bob3.sc2", "Zoo.sc2"}, false);
    c.input(press(key::kDown));
    c.input(press(key::kDown));
    c.input(press(key::kDown)); // no further than the last
    c.input(press('a'));
    c.input(press(key::kDown));
    CHECK(c.open());
    c.input(press(key::kReturn));
    CHECK(!c.open() && c.answer() == "Bob3.sc2");

    FileChooser cancelled("Open from cities", {"Arena.sc2"}, false);
    cancelled.input(press(key::kEscape));
    CHECK(!cancelled.open() && !cancelled.answer());

    // Nothing to open: Enter does nothing, Esc cancels.
    FileChooser none("Open from cities", {}, false);
    none.input(press(key::kReturn));
    CHECK(none.open());
}

void testMouse(const std::filesystem::path &) {
    FileChooser c("Open from cities", cities(25), false);
    // The wheel moves the rows down the list; a second click opens.
    Event wheel;
    wheel.type = EventType::kMouseWheel;
    wheel.wheelY = -1;
    c.input(wheel);
    c.input(click(c.rowArea(1)));
    CHECK(c.open());
    c.input(click(c.rowArea(1)));
    CHECK(!c.open() && c.answer() == "City14.sc2");

    FileChooser ok("Open from cities", cities(3), false);
    ok.input(click(ok.rowArea(2)));
    ok.input(click(ok.okArea()));
    CHECK(ok.answer() == "City12.sc2");

    FileChooser cancel("Open from cities", cities(3), false);
    cancel.input(click(cancel.rowArea(2))); // empty rows below do nothing
    cancel.input(click(cancel.rowArea(5)));
    cancel.input(click(cancel.cancelArea()));
    CHECK(!cancel.open() && !cancel.answer());
}

void testSave(const std::filesystem::path &) {
    // Typed, without what Windows won't have in a name; a file chosen
    // starts it over.
    FileChooser c("Save in cars", {"Old.car"}, true, "New");
    c.input(typed("Car?/1"));
    c.input(press(key::kBackspace));
    c.input(press(key::kReturn));
    CHECK(c.answer() == "NewCar");

    FileChooser chosen("Save in cars", {"Old.car"}, true);
    chosen.input(press(key::kReturn)); // no name yet
    CHECK(chosen.open());
    chosen.input(press(key::kDown));
    chosen.input(press(key::kReturn));
    CHECK(chosen.answer() == "Old.car");
}

void testDraw(const std::filesystem::path &) {
    Surface frame;
    frame.create(640, 480, PixelFormat::kRGBA32);
    FileChooser c("Open from cities", cities(12), false);
    c.draw(frame);
    // Its box black, drawn over the frame; outside it the frame as it was.
    const uint8_t *inside = frame.row(c.rowArea(9).bottom + 2) + size_t(c.rowArea(0).left + 1) * 4;
    CHECK(inside[0] == 0 && inside[3] == 255);
    CHECK(frame.row(10)[10 * 4 + 3] == 0);
    // The row chosen lit.
    const uint8_t *lit = frame.row(c.rowArea(0).top + 1) + size_t(c.rowArea(0).right - 3) * 4;
    CHECK(lit[1] > lit[0] && lit[1] > lit[2] && lit[3] == 255);
}

} // namespace

static const reluva::test::Suite kSuite("sparkal.unit.chooser", {
                                                                    {"keys", testKeys},
                                                                    {"mouse", testMouse},
                                                                    {"save", testSave},
                                                                    {"draw", testDraw},
                                                                });
