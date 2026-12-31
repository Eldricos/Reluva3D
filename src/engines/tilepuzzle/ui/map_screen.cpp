// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/ui/map_screen.h"

#include "engines/tilepuzzle/render/text.h"
#include "engines/tilepuzzle/render/view.h"

#include <utility>

namespace reluva::tilepuzzle {

namespace {

constexpr int kBarHeight = 16;
constexpr const char *kHowToLeave = "Select: back";

class MapScreen : public Screen {
public:
    MapScreen(const World &world, std::string title, std::string about)
        : _world(world), _title(std::move(title)), _about(std::move(about)) {}

    // Twice the game's, for room: three pixels to a cell in the largest level.
    int width() const override { return 640; }
    int height() const override { return 3 * kMaxLevelSize + kBarHeight; }

    std::optional<std::string> tune(const Context &) const override { return std::nullopt; }

    void event(Context &ctx, const Event &event) override {
        if (event.type == EventType::kMouseDown)
            ctx.pop();
    }

    void update(Context &ctx, const Controls &controls, int ticks) override {
        _clock += ticks;
        if (controls.map() || controls.menu() || controls.select())
            ctx.pop();
    }

    void draw(const Context &ctx, Surface &out) const override {
        draw::fill(out, ega::kBlack);
        const int top = out.h - kBarHeight;
        drawMap(out, ctx.art, _world, {0, 0, out.w, top}, _clock);
        draw::fillRect(out, 0, top, out.w, kBarHeight, ega::kBlue);
        draw::fillRect(out, 0, top, out.w, 1, ega::kLightBlue);
        const bool open = _world.exitOpen();
        const std::string about = !_about.empty()         ? _about
                                  : open                  ? "Exit open"
                                  : _world.gemsLeft() > 0 ? "Gems to find: " + std::to_string(_world.gemsLeft())
                                                          : "Boulders to place: " + std::to_string(_world.goalsLeft());
        text::drawCentred(out, out.w / 2, top + 4, about, open ? ega::kLightGreen : ega::kWhite);
        const int room = (out.w - text::width(about)) / 2 - 20;
        text::draw(out, 8, top + 4, text::fitted(_title, room), ega::kLightCyan);
        text::draw(out, out.w - 8 - text::width(kHowToLeave), top + 4, kHowToLeave, ega::kYellow);
    }

private:
    const World _world;
    const std::string _title;
    const std::string _about;
    int _clock = 0;
};

} // namespace

std::unique_ptr<Screen> makeMapScreen(const World &world, std::string title, std::string about) {
    return std::make_unique<MapScreen>(world, std::move(title), std::move(about));
}

} // namespace reluva::tilepuzzle
