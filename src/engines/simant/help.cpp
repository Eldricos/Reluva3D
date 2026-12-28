// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/simant/help.h"

#include "common/stream.h"
#include "common/system.h"
#include "image/metafile.h"

#include <utility>
#include <vector>

namespace reluva::simant {

namespace {

// The size HelpViewer draws at.
constexpr int kWidth = 640;
constexpr int kHeight = 480;

} // namespace

std::string titleWithoutNumber(const std::string &title) {
    return title.ends_with(')') ? title.substr(0, title.rfind(" (id=")) : title;
}

Error Help::open(const std::filesystem::path &file, uint16_t command, uint32_t number) {
    if (!_viewer.loaded()) {
        std::vector<uint8_t> bytes;
        if (!readFile(file, bytes))
            return Error::fail("Can't read " + file.filename().string() + ".");
        _viewer.setEditTitle(titleWithoutNumber);
        _viewer.setDrawMetafile(image::drawHelpMetafile);
        if (Error e = _viewer.loadBrowser(std::move(bytes), "SimAnt Help", {}))
            return Error::fail(file.filename().string() + ": " + e.message);
    }
    if (command == kContext)
        _viewer.openContext(number);
    else
        _viewer.openContents();
    return Error::success();
}

Point Help::read(System &system, const Surface &game, Point pointer,
                 const std::function<bool(const Event &event)> &leave) {
    const Point corner((game.w - kWidth) / 2, (game.h - kHeight) / 2);
    Surface page;
    Surface picture;
    page.create(kWidth, kHeight, PixelFormat::kRGBA32);
    const auto show = [&] {
        _viewer.draw(page);
        picture = game;
        for (int y = 0; y < kHeight; ++y) {
            const uint8_t *from = page.row(y);
            uint8_t *to = picture.row(corner.y + y) + size_t(corner.x) * 4;
            for (int x = 0; x < kWidth; ++x, from += 4, to += 4)
                for (int i = 0; i < 3; ++i)
                    to[i] = uint8_t((from[i] * from[3] + to[i] * (255 - from[3])) / 255);
        }
        system.updateScreen(picture);
    };
    // Shown again this often even if nothing changed, for a window that was covered.
    constexpr uint64_t kShowAgainMs = 100;
    bool typing = false;
    show();
    uint64_t shownAt = system.getMillis();
    while (_viewer.isOpen()) {
        GamepadState pad;
        if (_viewer.controller(system.readGamepad(pad) ? &pad : nullptr, system.getMillis())) {
            show();
            shownAt = system.getMillis();
        }
        Event event;
        if (!system.pollEvent(event)) {
            system.delayMillis(1);
            if (system.getMillis() - shownAt >= kShowAgainMs) {
                show();
                shownAt = system.getMillis();
            }
            continue;
        }
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher) {
            if (leave(event))
                break;
            continue;
        }
        if (event.type == EventType::kMouseMove || event.type == EventType::kMouseDown ||
            event.type == EventType::kMouseUp) {
            pointer = Point(event.mouseX, event.mouseY);
            event.mouseX -= corner.x;
            event.mouseY -= corner.y;
        }
        _viewer.handle(event);
        if (typing != _viewer.wantsTextInput()) {
            typing = !typing;
            system.setTextInput(typing);
        }
        if (_viewer.isOpen() && event.type != EventType::kMouseMove) {
            show();
            shownAt = system.getMillis();
        }
    }
    if (typing)
        system.setTextInput(false);
    return pointer;
}

} // namespace reluva::simant
