// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// One part of an animation played over time
// (docs/engines/scoobydoo/games/jinx/systems/scripts.md, Playing a scene).

#include "engines/scoobydoo/game/animation_player.h"

namespace reluva::scoobydoo {

namespace {

// The event that sends a part on to the frame with its value's mark.
constexpr uint16_t kGoToMark = 11;
constexpr uint16_t kCue = 10;
constexpr uint16_t kSound = 9;
constexpr size_t kNone = size_t(-1);

size_t frameWithMark(const ScriptAnimation &animation, uint16_t mark) {
    for (size_t i = 0; i < animation.frames.size(); ++i)
        if (animation.frames[i].mark == mark)
            return i;
    return kNone;
}

} // namespace

Error AnimationPlayer::play(uint16_t mark) {
    const size_t first = mark == 0 ? 0 : frameWithMark(*_animation, mark);
    if (first == kNone || first >= _animation->frames.size())
        return Error::fail(_animation->name + " has no part " + std::to_string(mark));
    _layers.assign(_animation->layers, {});
    _mark = mark;
    _finished = false;
    enter(first);
    return {};
}

void AnimationPlayer::enter(size_t index) {
    _frame = index;
    _elapsed = 0;
    _released = false;
    for (const AnimationLayerChange &c : _animation->frames[index].layers) {
        Layer &l = _layers[c.layer];
        l.shown = c.shown;
        l.layer.x = c.x;
        l.layer.y = c.y;
        l.layer.layer = c.layer;
        if (c.newPicture)
            l.layer.picture = c.picture;
    }
    for (const AnimationEvent &e : _animation->frames[index].events)
        if (e.kind == kCue)
            _cues.push_back(e.value);
        else if (e.kind == kSound)
            _sounds.push_back({e.value, e.extra});
}

std::vector<uint16_t> AnimationPlayer::takeCues() {
    std::vector<uint16_t> out;
    out.swap(_cues);
    return out;
}

std::vector<ResourceRef> AnimationPlayer::takeSounds() {
    std::vector<ResourceRef> out;
    out.swap(_sounds);
    return out;
}

size_t AnimationPlayer::following(size_t index) const {
    for (const AnimationEvent &e : _animation->frames[index].events)
        if (e.kind == kGoToMark)
            return frameWithMark(*_animation, e.value);
    return index + 1 < _animation->frames.size() ? index + 1 : kNone;
}

bool AnimationPlayer::endsPart(size_t index) const {
    return _animation->frames[index].mark != 0;
}

bool AnimationPlayer::held() const {
    return !_finished && _animation->frames[_frame].duration == kAnimationHold && !_released;
}

void AnimationPlayer::release() {
    _released = true;
}

void AnimationPlayer::advance(uint32_t ms) {
    // Frames that take no time, one after another round a loop, would
    // never use the time up.
    size_t untimed = 0;
    while (!_finished && !held()) {
        const AnimationFrame &frame = _animation->frames[_frame];
        const uint32_t duration = frame.duration == kAnimationHold ? 0 : frame.duration;
        if (duration == 0 && ++untimed > _animation->frames.size())
            return;
        if (_elapsed + ms < duration) {
            _elapsed += ms;
            return;
        }
        ms -= duration - _elapsed;
        const size_t next = following(_frame);
        const bool jumped = next != _frame + 1;
        if (next == kNone || (!jumped && endsPart(next))) {
            _finished = true;
            return;
        }
        if (jumped && _animation->frames[next].mark != 0)
            _mark = _animation->frames[next].mark;
        enter(next);
    }
}

std::vector<ShownLayer> AnimationPlayer::shown() const {
    std::vector<ShownLayer> out;
    for (const Layer &l : _layers)
        if (l.shown)
            out.push_back(l.layer);
    return out;
}

} // namespace reluva::scoobydoo
