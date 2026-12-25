// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Zero's unit tests: the interface's objects, texts and screens.

#include "engines/zero/interface/screens.h"

#include "tests/support/test.h"

#include <cmath>

using namespace reluva;
using namespace reluva::zero;

namespace {

constexpr float kFrame = 1.0f / 30;

// Every character is 9 wide, 10 with the space after it, and a line 20.
Font madeFont() {
    Font font;
    font.lineHeight = 20;
    for (uint16_t code = u' '; code < 127; ++code) {
        Glyph glyph;
        glyph.code = code;
        glyph.advance = 9;
        font.glyphs.push_back(glyph);
    }
    return font;
}

std::vector<std::u16string> linesOf(const InterfaceText &text) {
    std::vector<std::u16string> out;
    for (const InterfaceText::Line &line : text.lines())
        out.push_back(line.text);
    return out;
}

void testLines(const std::filesystem::path &) {
    const Font font = madeFont();
    InterfaceText text;
    text.font = &font;
    text.text = u"one two three";
    CHECK(text.lines().size() == 1);
    CHECK(text.lineHeight() == 20);

    text.boxWidth = 85;
    text.boxHeight = 100;
    CHECK((linesOf(text) == std::vector<std::u16string>{u"one two", u"three"}));
    text.text = u"a\nb";
    CHECK(text.lines().size() == 2);

    // Half as big: half as wide.
    text.text = u"one two three";
    text.scaleX = text.scaleY = 0.5f;
    CHECK(text.lineHeight() == 10);
    CHECK(text.lines().size() == 1);
}

void testJustify(const std::filesystem::path &) {
    const Font font = madeFont();
    InterfaceText text;
    text.font = &font;
    text.text = u"ab";
    text.boxWidth = 100;
    text.boxHeight = 60;
    CHECK(text.lineLeft(text.lines().at(0)) == 0);
    CHECK(text.firstTop(1) == 0);
    text.across = InterfaceText::Across::kRight;
    text.down = InterfaceText::Down::kBottom;
    CHECK(text.lineLeft(text.lines().at(0)) == 100 - text.lines().at(0).width);
    CHECK(text.firstTop(1) == 40);
    text.across = InterfaceText::Across::kCentre;
    text.down = InterfaceText::Down::kCentre;
    CHECK(text.lineLeft(text.lines().at(0)) == (100 - text.lines().at(0).width) / 2);
    CHECK(text.firstTop(1) == 20);
}

void testOrder(const std::filesystem::path &) {
    InterfaceObject top(InterfaceKind::kContainer);
    const auto add = [&top](const char *name, uint8_t order) {
        auto child = std::make_unique<InterfaceObject>(InterfaceKind::kContainer);
        child->name = name;
        child->order = order;
        top.add(std::move(child));
    };
    add("middle", 128);
    add("front", 10);
    add("back", 255);
    CHECK(top.children[0]->name == "back");
    CHECK(top.children[2]->name == "front");
    top.find("back")->setOrder(0);
    CHECK(top.children[2]->name == "back");
}

void testPlace(const std::filesystem::path &) {
    InterfaceAnchor anchor;
    anchor.screenX = 0.5f;
    anchor.screenY = 1;
    auto image = std::make_unique<InterfaceImage>();
    image->rect = {0, 0, 40, 20};
    image->setPosition(-100, -50);
    const InterfaceObject &placed = anchor.add(std::move(image));
    const auto at = onPlane(placed, 310, 560, 800, 600);
    CHECK(at.has_value());
    CHECK(at && std::abs((*at)[0] - 10) < 0.01f && std::abs((*at)[1] - 10) < 0.01f);
    // Turned, the near side of it is further out on the screen.
    anchor.children[0]->rotate(0, 60, 0);
    const auto turned = onPlane(placed, 310, 560, 800, 600);
    CHECK(turned && std::abs((*turned)[0] - 10) > 1);
}

void testFlashy(const std::filesystem::path &) {
    InterfaceFlashyText text;
    text.startDelay = 0.5f;
    text.start();
    CHECK(text.phase == InterfaceFlashyText::Phase::kWaiting);
    text.update(0.4f);
    CHECK(text.phase == InterfaceFlashyText::Phase::kWaiting);
    for (int i = 0; i < 30; ++i)
        text.update(kFrame);
    CHECK(text.phase == InterfaceFlashyText::Phase::kDone);
}

// A screen that notes what's called of it in "seen".
void addScreen(ScriptHost &host, InterfaceScreens &screens, const std::string &name) {
    CHECK(!host.runText(name +
                        " = {} "
                        "function " +
                        name + ".Enter(this, fwd) if fwd then seen = seen..'+" + name + " ' else seen = seen..'<" +
                        name +
                        " ' end end "
                        "function " +
                        name + ".Exit(this, fwd) seen = seen..'-" + name +
                        " ' end "
                        "function " +
                        name + ".Input_Accept(this) seen = seen..'ok" + name + " ' end"));
    CHECK(screens.begin(std::make_unique<InterfaceText>(), name + ".label") != nullptr);
    screens.end();
}

std::string takeSeen(ScriptHost &host) {
    std::string seen = host.global("seen").text;
    host.setGlobal("seen", "");
    return seen;
}

void run(InterfaceScreens &screens) {
    for (int i = 0; i < 5; ++i)
        screens.update(kFrame);
}

void testScreens(const std::filesystem::path &) {
    ScriptHost host;
    InterfaceScreens screens(host);
    host.setGlobal("seen", "");
    for (const char *name : {"a", "b", "box"})
        addScreen(host, screens, name);

    screens.set("a");
    run(screens);
    CHECK(screens.screen() == "a");
    CHECK(takeSeen(host) == "+a ");
    screens.push("b");
    run(screens);
    CHECK(takeSeen(host) == "-a +b ");
    screens.press(MenuInput::kAccept);
    screens.release(MenuInput::kAccept);
    run(screens);
    CHECK(takeSeen(host) == "okb ");
    screens.pop();
    run(screens);
    CHECK(screens.screen() == "a");
    CHECK(takeSeen(host) == "-b <a ");

    // A popup alone gets what the player does.
    screens.openPopup("box");
    run(screens);
    takeSeen(host);
    screens.press(MenuInput::kAccept);
    run(screens);
    CHECK(takeSeen(host) == "okbox ");
    CHECK(screens.shown().size() == 2);
    screens.closePopup();
    run(screens);
    CHECK(screens.popup().empty());
    CHECK(host.problems().empty());
}

} // namespace

static const reluva::test::Suite kSuite("zero.unit.interface", {
                                                                   {"lines", testLines},
                                                                   {"justify", testJustify},
                                                                   {"order", testOrder},
                                                                   {"place", testPlace},
                                                                   {"flashy text", testFlashy},
                                                                   {"screens", testScreens},
                                                               });
