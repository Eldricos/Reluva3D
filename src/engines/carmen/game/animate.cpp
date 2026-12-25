// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// By the original's player (0857:1524), its frames (0857:181b) and how it
// brings them to the screen (0857:1aae and 0857:1b23).

#include "engines/carmen/game/animate.h"

#include <algorithm>
#include <array>
#include <optional>

namespace reluva::carmen {

namespace {

constexpr size_t kSprites = 5;
constexpr uint8_t kNoPicture = 255;

// What a step for a sound says instead of which.
constexpr uint8_t kStopSounds = 255;
constexpr uint8_t kWaitForSounds = 254;

// A sound, and another for where it can't be digitised.
struct EitherSound {
    uint16_t digitised = 0;
    uint16_t other = 0;
    int rate = 0; // of the first, if it isn't its own
};
constexpr EitherSound same(uint16_t id) {
    return {id, id};
}

// The sounds that steps give by number: those of the accomplices and the henchmen, then those of the lab and the
// lounge (0000:0f12).
constexpr std::array<EitherSound, 18> kSounds = {{{10009, 10015, 5500},
                                                  same(10325),
                                                  {10009, 10375, 16000},
                                                  same(10450),
                                                  {10252, 10800},
                                                  same(10256),
                                                  same(10410),
                                                  same(10009),
                                                  same(10380),
                                                  same(10257),
                                                  {10270, 10257},
                                                  same(10950),
                                                  same(10150),
                                                  same(10051),
                                                  same(10052),
                                                  same(10050),
                                                  {10252, 10800},
                                                  same(10024)}};

struct Sprite {
    bool shown = false;
    int first = 0;
    int last = 0;
    int next = 0; // the picture its next frame shows
    int x = 0;
    int foot = 0; // the row below its lowest, from the area's top
    int speedX = 0;
    int speedY = 0;
    int color = 0; // as Animation::Op::kColor has it
};

Rect joined(const Rect &a, const Rect &b) {
    if (a.isEmpty())
        return b;
    if (b.isEmpty())
        return a;
    return {std::min(a.left, b.left), std::min(a.top, b.top), std::max(a.right, b.right), std::max(a.bottom, b.bottom)};
}

class Player {
public:
    Player(Screen &screen, Sounds &sounds, const Animation &animation, const PictureBank &pictures,
           std::span<const uint16_t> own)
        : _screen(screen), _sounds(sounds), _animation(animation), _pictures(pictures), _own(own),
          _background(screen.canvas()), _drawn(animation.area) {
        if (animation.background)
            _background.fill(animation.area, uint8_t(animation.background - 1));
        _next = _background;
    }

    void play();

private:
    void step(const Animation::Step &step);
    void sound(uint8_t which, bool wait);
    void frame(int ticks);
    void draw(Sprite &sprite);

    Screen &_screen;
    Sounds &_sounds;
    const Animation &_animation;
    const PictureBank &_pictures;
    std::span<const uint16_t> _own;
    Canvas _background;
    Canvas _next;
    Rect _drawn;   // what differs from the background on the screen
    Rect _drawing; // and in the next frame
    std::array<Sprite, kSprites> _sprites;
};

void Player::play() {
    int repeats = 0;
    for (size_t at = 0; at < _animation.steps.size(); ++at) {
        const Animation::Step &now = _animation.steps[at];
        if (now.op == Animation::Op::kRepeat) {
            repeats = now.args[0];
        } else if (now.op == Animation::Op::kNext) {
            if (repeats-- > 0)
                at += size_t(int8_t(now.args[0]) - 1);
        } else {
            step(now);
        }
    }
}

void Player::step(const Animation::Step &step) {
    using Op = Animation::Op;
    const auto &args = step.args;
    switch (step.op) {
    case Op::kPlay:
        for (int i = 0; i < args[0]; ++i)
            frame(args[1]);
        return;
    case Op::kWait:
        _screen.wait(step.word(0));
        return;
    case Op::kShowAll:
        _screen.canvas().copy(_background, _animation.area);
        _drawn = {};
        return;
    case Op::kSound:
        sound(args[0], args[1]);
        return;
    default:
        break;
    }
    if (args[0] >= kSprites)
        return;
    Sprite &sprite = _sprites[args[0]];
    switch (step.op) {
    case Op::kFrames:
        sprite.shown = args[1] != kNoPicture;
        sprite.first = sprite.next = args[1];
        sprite.last = args[2];
        sprite.speedX = sprite.speedY = 0;
        sprite.color = _animation.seeThrough ? -1 : 0;
        break;
    case Op::kX:
        sprite.x = step.word(1);
        break;
    case Op::kY:
        sprite.foot = _animation.area.height() - step.word(1);
        break;
    case Op::kSpeed:
        sprite.speedX = int8_t(args[1]);
        sprite.speedY = -int8_t(args[2]);
        break;
    case Op::kColor:
        sprite.color = int8_t(args[1]);
        break;
    default:
        break;
    }
}

void Player::sound(uint8_t which, bool wait) {
    if (which == kStopSounds) {
        _sounds.stop();
        return;
    }
    if (which < kSounds.size()) {
        const EitherSound &sound = kSounds[which];
        if (_sounds.digitised())
            _sounds.play(sound.digitised, sound.rate);
        else
            _sounds.play(sound.other);
    } else if (which - kSounds.size() < _own.size()) {
        _sounds.play(_own[which - kSounds.size()]);
    }
    if (wait || which == kWaitForSounds)
        waitForSounds(_screen, _sounds);
}

void Player::frame(int ticks) {
    const uint64_t end = _screen.after(ticks);
    _drawing = {};
    for (Sprite &sprite : _sprites)
        if (sprite.shown)
            draw(sprite);
    _drawing.clip(_animation.area);
    // Only what changed: the rest of the area may have been drawn on meanwhile, as the title's stars are.
    _screen.canvas().copy(_next, joined(_drawing, _drawn));
    _next.copy(_background, _drawing);
    _drawn = _drawing;
    _screen.waitTill(end);
}

void Player::draw(Sprite &sprite) {
    if (sprite.next > sprite.last)
        sprite.next = sprite.first;
    sprite.x += sprite.speedX;
    sprite.foot += sprite.speedY;
    if (sprite.next < _pictures.count()) {
        const Picture &picture = _pictures[sprite.next];
        const int x = _animation.area.left + sprite.x;
        const int y = _animation.area.top + sprite.foot - picture.height;
        _next.setClip(_animation.area);
        if (sprite.color > 0)
            _next.shape(x, y, picture, uint8_t(sprite.color - 1));
        else if (sprite.color < 0)
            _next.seeThrough(x, y, picture);
        else
            _next.picture(x, y, picture);
        _next.clearClip();
        _drawing = joined(_drawing, {x, y, x + picture.width, y + picture.height});
    }
    ++sprite.next;
}

} // namespace

void waitForSounds(Screen &screen, Sounds &sounds) {
    while (!sounds.playing().empty())
        if (screen.poll() != Input::kNone)
            sounds.stop();
}

void animate(Screen &screen, Sounds &sounds, const Animation &animation, const PictureBank &pictures,
             std::span<const uint16_t> own) {
    Player(screen, sounds, animation, pictures, own).play();
}

} // namespace reluva::carmen
