// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/pages/viewers.h"

#include <cstdio>

namespace reluva::director {

namespace {

std::string named(MemberRef what) {
    return std::to_string(what.cast) + ":" + std::to_string(what.member);
}

/** What is in a frame, a line for each channel. */
std::vector<std::string> describe(const Movie &movie, const Frame &frame) {
    std::vector<std::string> lines;
    const auto attached = [&](uint32_t number) {
        if (const Span *span = movie.score().span(number))
            for (const Behavior &behavior : span->behaviors)
                lines.push_back("     script " + named(behavior.script) + " " + behavior.settings);
    };
    if (frame.tempo != 0)
        lines.push_back("tempo " + std::to_string(frame.tempo));
    if (frame.wait.what != Wait::For::kNothing)
        lines.push_back("waits for " + describe(frame.wait));
    if (frame.transition.member)
        lines.push_back("transition " + named(frame.transition));
    for (size_t i = 0; i < 2; ++i)
        if (frame.sounds[i].member)
            lines.push_back("sound " + std::to_string(i + 1) + " " + named(frame.sounds[i]));
    if (frame.palette.member)
        lines.push_back("palette " + named(frame.palette));
    if (frame.script.member)
        lines.push_back("the frame's script");
    attached(frame.scriptAttached);
    for (size_t i = 0; i < frame.sprites.size(); ++i) {
        const Sprite &sprite = frame.sprites[i];
        if (sprite.empty())
            continue;
        const Movie::Found found = movie.find(sprite.what);
        char text[128];
        std::snprintf(text, sizeof text, "%3zu  %-8s ink %-2d blend %-3d at %4d,%-4d %3dx%-3d  ", i + 1,
                      named(sprite.what).c_str(), int(sprite.ink), int(sprite.blend), sprite.x, sprite.y, sprite.width,
                      sprite.height);
        lines.push_back(text + (found.member ? kindName(found.member->kind) + " " + found.member->name
                                             : std::string("isn't there")));
        attached(sprite.attached);
    }
    return lines;
}

} // namespace

size_t ScorePage::open(size_t file) {
    _file = file;
    _picture = {};
    _channels.set({});
    _heading = _files[file].filename().string();
    if (Error err = _movie.open(_files[file])) {
        _heading += " " + err.message;
        return 0;
    }
    _painter = std::make_unique<Painter>([this](MemberRef what, const Cast *own) { return _movie.find(what, own); });
    return _movie.score().frames().size();
}

void ScorePage::select(size_t index) {
    const Frame &frame = _movie.score().frames()[index];
    _heading = _files[_file].filename().string() + "  frame " + std::to_string(index + 1) + " of " +
               std::to_string(_movie.score().frames().size());
    for (const Label &label : _movie.labels())
        if (label.frame == int(index) + 1)
            _heading += "  \"" + label.name + "\"";
    _channels.set(describe(_movie, frame));
    _picture.create(_movie.stage().width, _movie.stage().height, PixelFormat::kRGBA32);
    outline(_painter->paint(frame, {}, _picture), _picture);
}

void ScorePage::handleKey(uint32_t key) {
    if (key == key::kSpace)
        _listed = !_listed;
    else if (_listed)
        _channels.handleKey(key);
}

void ScorePage::draw(Surface &screen, uint64_t /*now*/) {
    if (_listed)
        _channels.draw(screen);
    else
        drawPicture(screen, _picture);
    drawHeading(screen, _heading);
    drawKeys(screen, _listed ? "Left/Right: frame  Enter: next file  Up/Down: scroll  Space: picture"
                             : "Left/Right: frame  Enter: next file  Space: channels");
}

} // namespace reluva::director
