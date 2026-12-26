// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/world.h"

#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/episode.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/keen.h"
#include "engines/keen/galaxy/level_keys.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/scene.h"
#include "engines/keen/galaxy/sound_numbers.h"

#include <algorithm>
#include <utility>

namespace reluva::keen::galaxy {

namespace {

// How far from the view things wake, in tiles.
constexpr int kWakeRange = 1;

// How far down the screen Keen is kept, in pixels.
constexpr int kUsualPlace = 0x8c;
// The most that the view moves in a step.
constexpr int kMostScroll = 0xff;

template<typename Does>
Does find(std::span<const Function<Does>> functions, uint32_t at) {
    const auto it = std::ranges::find(functions, at, &Function<Does>::at);
    return it == functions.end() ? nullptr : it->does;
}

} // namespace

World::World(Game &gameNow, const Map &map, Leaving how)
    : game(gameNow), level(gameNow.data.program, map), keen(objects.add()), scoreBox(objects.add()), before(how) {
    game.world = this;
    game.startRandom();
    scoreBox.kind = kind::kScenery;
    scoreBox.layer = Layer::kTop;
    scoreBox.activity = Activity::kAlways;
    scoreBox.clipping = Clipping::kNone;
    scoreBox.own.fill(-1);
    game.progress.fuses = 0;
    setState(scoreBox, game.isDemo() ? game.episode.demoBox : game.episode.scoreBox);
    for (int y = 0; y < level.height(); ++y)
        for (int x = 0; x < level.width(); ++x)
            if (const int number = level.info(x, y))
                game.episode.spawn(*this, x, y, number);
    for (Object *o = objects.first(); o; o = o->next)
        if (o->activity != Activity::kAlways)
            o->activity = Activity::kAsleep;
    if (level.number() == 0)
        game.episode.startMap(*this);
    level.startAnimation();
}

World::World(Game &gameNow, const Map &map, const SavedGame &saved) : World(gameNow, map) {
    for (const Plane plane : {Plane::kBack, Plane::kFront, Plane::kInfo})
        level.setPlane(plane, saved.planes[size_t(plane)]);
    objects.clear();
    sprites = {};
    for (const Object &kept : saved.objects) {
        Object &object = objects.add();
        const Object place = object;
        object = kept;
        object.number = place.number;
        object.next = place.next;
        object.previous = place.previous;
        object.changed = true;
        // What was the place of a second picture is of no use.
        if (object.kind == game.episode.stunnedKind)
            object.own[2] = 0;
        else
            game.episode.restore(object);
    }
    game.progress.fuses = saved.progress.fuses;
    scoreBox.own.fill(-1);
    restored = paused = true;
    // From the control panel the picture is still lit.
    dark = game.console.light() == Light::kBlack;
}

// States.

const World::Known &World::known(uint16_t place) {
    const auto [it, isNew] = _known.try_emplace(place);
    Known &known = it->second;
    if (isNew && place) {
        known.state = game.data.program.state(place);
        known.think = find(game.episode.actions, known.state.think);
        known.contact = find(game.episode.contacts, known.state.contact);
        known.draw = find(game.episode.actions, known.state.draw);
    }
    return known;
}

const State &World::stateAt(uint16_t place) {
    return known(place).state;
}

void World::show(Object &object) {
    const State &state = stateAt(object.state);
    if (state.right)
        object.picture = object.facingX > 0 ? state.right : state.left;
    if (object.picture == -1)
        object.picture = 0;
}

void World::setState(Object &object, uint16_t state) {
    object.state = state;
    show(object);
    const Clipping clipping = std::exchange(object.clipping, Clipping::kNone);
    goX = goY = 0;
    move(object);
    object.clipping = clipping;
    if (clipping == Clipping::kWhole)
        moveWhole(object);
    else if (clipping == Clipping::kNormal)
        move(object);
}

void World::changeState(Object &object, uint16_t state) {
    object.state = state;
    object.time = 0;
    show(object);
    object.changed = true;
    goX = goY = 0;
    if (object.ground != kCarried)
        move(object);
}

void World::think(Object &object, const Known &known) {
    if (!known.think)
        return;
    if (object.skips)
        --object.skips;
    else
        known.think(*this, object);
}

void World::go(const Object &object, const State &state, int ticks) {
    const auto way = [ticks](int facing, int by) { return facing == 0 ? 0 : facing == 1 ? by * ticks : -by * ticks; };
    goX += way(object.facingX, state.moveX);
    goY += way(object.facingY, state.moveY);
}

int World::runTicks(Object &object, int ticks) {
    const uint16_t place = object.state;
    const Known &known = this->known(place);
    const State &state = known.state;
    if (state.runs == Runs::kEachStep) {
        think(object, known);
        return 0;
    }
    const bool moving = state.runs == Runs::kMoving || state.runs == Runs::kMovingAndEachStep;
    const int time = object.time + ticks;
    if (state.ticks > time || state.ticks == 0) {
        object.time = int16_t(time);
        if (moving)
            go(object, state, ticks);
        if (state.runs == Runs::kMovingAndEachStep || state.runs == Runs::kOnceAndEachStep)
            think(object, known);
        return 0;
    }
    const int left = time - state.ticks;
    go(object, state, moving ? state.ticks - object.time : 1);
    object.time = 0;
    think(object, known);
    if (object.state == place)
        object.state = state.next;
    return object.state ? left : 0;
}

void World::run(Object &object) {
    goX = goY = 0;
    object.moveX = object.moveY = 0;
    const int16_t picture = object.picture;
    int left = ticks;
    for (bool first = true; first || left != 0; first = false) {
        const uint16_t before = object.state;
        const State &state = stateAt(before);
        // A state that isn't passed over is seen for a step at least.
        if (!first && !state.passes && state.ticks <= left)
            left = state.ticks - 1;
        left = runTicks(object, left);
        if (object.state != before)
            object.time = 0;
    }
    if (object.state == 0) {
        remove(object);
        return;
    }
    show(object);
    if (goX == 0 && goY == 0 && object.picture == picture && object.ground != kCarried)
        return;
    if (object.clipping == Clipping::kWhole)
        moveWhole(object);
    else
        move(object);
}

// Helpers.

void World::remove(Object &object) {
    sprites.erase(object.sprite);
    for (SpriteHandle &extra : object.extras)
        sprites.erase(extra);
    objects.remove(object);
}

void World::draw(SpriteHandle &handle, int x, int y, int picture, Layer layer, bool white) {
    if (picture == 0 || picture == -1) {
        sprites.erase(handle);
        return;
    }
    const Sprite &sprite = game.sprite(picture);
    const int column = uint16_t(x + sprite.originX) / kPixel;
    // Its bytes, then as near as the copies of it kept are: 8 pixels have so many.
    const int step = 8 / sprite.shifts;
    sprites.put(handle, {column / step * step, uint16_t(y + sprite.originY) / kPixel, picture, white}, layer);
}

void drawPlain(World &world, Object &object) {
    world.draw(object);
}

void World::sound(int number) {
    game.console.play(number);
}

void World::stopSound() {
    game.console.stopSound();
}

int World::random() {
    return game.random.next();
}

void World::addScore(int points) {
    Progress &progress = game.progress;
    progress.score += points;
    if (game.isDemo() || progress.score < progress.nextLife)
        return;
    sound(sound::kExtraLife);
    ++progress.lives;
    progress.nextLife *= 2;
}

bool World::fits(Object &object, uint16_t state) {
    const State &next = stateAt(state);
    object.picture = object.facingX > 0 ? next.right : next.left;
    setBox(object);
    setTiles(object);
    return isClear(object);
}

bool World::inView(const Object &object, int range) const {
    const Box &tiles = object.tiles;
    return tiles.right >= level.viewLeft() - range && tiles.bottom >= level.viewTop() - range &&
           tiles.left <= level.viewRight() + range && tiles.top <= level.viewBottom() + range;
}

// A step.

void World::readControls() {
    if (game.demo.demo) {
        const uint8_t held = game.demo.held();
        controls = {((held >> 2) & 3) - 1, (held & 3) - 1, (held & 0x10) != 0, (held & 0x20) != 0};
    } else {
        controls = game.console.controls();
        if (game.recording)
            game.recording->add(uint8_t((controls.y + 1) | (controls.x + 1) << 2 | (controls.jump ? 0x10 : 0) |
                                        (controls.pogo ? 0x20 : 0)));
    }
    if (controls.y != -1)
        buttons.upUsed = false;
    if (!game.isDemo() && !game.options.twoButtons) {
        buttons.jump.set(controls.jump);
        buttons.pogo.set(controls.pogo);
        buttons.shoot.set(game.console.shooting());
        return;
    }
    if (controls.jump && controls.pogo) {
        buttons.shoot.held = true;
        buttons.jump = {};
        buttons.pogo = {};
        return;
    }
    buttons.shoot = {};
    buttons.jump.set(controls.jump);
    // Pogo counts once it's clear that jump isn't coming too, or when it's let go.
    constexpr int kPatience = 8;
    if (controls.pogo) {
        if (buttons.pogoTicks > kPatience)
            buttons.pogo.held = true;
        else
            buttons.pogoTicks += ticks;
        return;
    }
    if (buttons.pogoTicks != 0)
        buttons.pogo.held = true;
    else
        buttons.pogo = {};
    buttons.pogoTicks = 0;
}

void World::runAll() {
    // By the view as it is by then: a door moves it.
    const auto within = [this](const Object &o, int range) {
        const Box &tiles = o.tiles;
        return tiles.right >= std::max(level.viewLeft() - range, 0) && tiles.left <= level.viewRight() + range &&
               tiles.top <= level.viewBottom() + range && tiles.bottom >= std::max(level.viewTop() - range, 0);
    };
    for (Object *o = objects.first(); o; o = o->next) {
        if (o->activity == Activity::kAsleep) {
            if (!within(*o, kWakeRange))
                continue;
            o->changed = true;
            o->activity = Activity::kAwake;
        }
        if (!within(*o, game.episode.awakeRange)) {
            if (o->activity == Activity::kUntilOutside) {
                remove(*o);
                continue;
            }
            // It may go on for a while, but not in the first step.
            if (o->activity != Activity::kAlways && (random() < ticks * 2 || dark || restored)) {
                sprites.erase(o->sprite);
                for (SpriteHandle &extra : o->extras)
                    sprites.erase(extra);
                o->activity = Activity::kAsleep;
                continue;
            }
        }
        run(*o);
    }
}

void World::ride() {
    const Object &on = *carrier;
    if (keen.box.right < on.box.left || keen.box.left > on.box.right) {
        carrier = nullptr;
        return;
    }
    if (keen.moveY < 0) {
        carrier = nullptr;
        if (on.moveY < 0) {
            goX = 0;
            goY = on.moveY;
            push(keen);
        }
        return;
    }
    goX = on.moveX;
    goY = int16_t(on.box.top - keen.box.bottom - kPixel);
    push(keen);
    // Along with it to the pixel, or as near as he's drawn.
    keen.x = uint16_t(keen.x | (on.x & 0x1f));
    if (keen.ceiling)
        carrier = nullptr;
    else
        keen.ground = kCarried;
}

void World::touchAll() {
    for (Object *outer = objects.first(); outer; outer = outer->next) {
        if (outer->activity == Activity::kAsleep)
            continue;
        for (Object *inner = outer->next; inner; inner = inner->next) {
            const Box &a = outer->box;
            const Box &b = inner->box;
            if (inner->activity == Activity::kAsleep || a.right <= b.left || a.left >= b.right || a.top >= b.bottom ||
                a.bottom <= b.top)
                continue;
            if (const Contact contact = known(outer->state).contact)
                contact(*this, *outer, *inner);
            if (const Contact contact = known(inner->state).contact)
                contact(*this, *inner, *outer);
            if (outer->kind == kind::kNone)
                break;
        }
    }
}

void World::touchAsleep(Object &shot) {
    for (Object *o = objects.first()->next; o; o = o->next) {
        const Box &a = shot.box;
        const Box &b = o->box;
        if (o->activity != Activity::kAsleep || a.right <= b.left || a.left >= b.right || a.top >= b.bottom ||
            a.bottom <= b.top)
            continue;
        if (const Contact contact = known(o->state).contact) {
            contact(*this, *o, shot);
            o->changed = true;
            o->activity = Activity::kAwake;
        }
        if (shot.kind == kind::kNone)
            return;
    }
}

void World::placeKeen(int column, int row) {
    const int columns = column - keen.x / kTile;
    const int rows = row - keen.y / kTile;
    const auto shift = [&](Box &box, int unit) {
        box.left = uint16_t(box.left + columns * unit);
        box.right = uint16_t(box.right + columns * unit);
        box.middle = uint16_t(box.middle + columns * unit);
        box.top = uint16_t(box.top + rows * unit);
        box.bottom = uint16_t(box.bottom + rows * unit);
    };
    keen.x = uint16_t(keen.x + columns * kTile);
    keen.y = uint16_t(keen.y + rows * kTile);
    shift(keen.box, kTile);
    shift(keen.tiles, 1);
}

void World::drawAll() {
    for (Object *o = objects.first(); o; o = o->next) {
        if (o->activity == Activity::kAsleep)
            continue;
        if (o->tiles.bottom >= level.height() - 1) {
            if (o->kind == kind::kKeen)
                leaving = Leaving::kDied;
            else
                remove(*o);
            continue;
        }
        if (!o->changed)
            continue;
        if (const Action draw = known(o->state).draw) {
            o->changed = false;
            draw(*this, *o);
        }
    }
}

void World::nextStep() {
    level.animate(ticks);
    if (game.isDemo()) {
        // Shown once either way: a demo's steps are all alike.
        constexpr int kDemoTicks = 3;
        drawLevel(*this, game.page);
        game.console.show(game.page);
        lightUp();
        game.console.demoStep();
        ticks = kDemoTicks;
        clock += uint32_t(kDemoTicks);
        return;
    }
    drawLevel(*this, game.page);
    game.console.show(game.page);
    lightUp();
    // The cheats that slow it down.
    constexpr int kSlowFrames = 14;
    if (const int frames = game.extraFrames + (game.slow ? kSlowFrames : 0); frames != 0) {
        game.console.frames(frames);
        if (game.slow)
            game.console.skipTime();
    }
    ticks = game.console.step();
    clock = game.console.lastStep();
}

void World::lightUp() {
    constexpr int kFirstLit = 2;
    if (!dark || ++_shown < kFirstLit)
        return;
    dark = false;
    if (game.console.light() == Light::kNormal)
        return;
    game.console.fadeIn();
    game.console.skipTime();
}

void World::showStill() {
    centreView();
    drawLevel(*this, game.page);
    game.console.show(game.page);
}

void World::showAgain() {
    // Once for each of the original's two pages, and each time as long as a step (0x17299).
    nextStep();
    nextStep();
}

Leaving World::play() {
    centreView();
    game.startRandom();
    if (!game.isDemo())
        game.console.restartClock(clock);
    game.console.startSong(game.data.program.levelSong(level.number()));
    const bool onMap = level.number() == 0;
    while (true) {
        readControls();
        runAll();
        if (carrier)
            ride();
        touchAll();
        if (onMap)
            game.episode.touchMap(*this, keen);
        else
            touchTiles(*this, keen);
        drawAll();
        if (onMap || level.number() == game.episode.waterLevel)
            followOnMap();
        else
            followKeen();
        updateScoreBox();
        restored = false;
        nextStep();
        safeTicks = std::max(safeTicks - ticks, 0);
        if (game.demo.demo) {
            if (game.demo.over || (!dark && game.console.key()))
                leaving = Leaving::kDone;
        } else if (!dark) {
            hearKeys(*this);
        }
        if (leaving != Leaving::kNot)
            break;
    }
    game.console.stopSong();
    return leaving;
}

// The view.

void World::centreView() {
    constexpr int kLeft = 0x980;
    constexpr int kAbove = 0x8c0;
    constexpr int kAboveOnMap = 0x500;
    lookPlace = kUsualPlace;
    const int x = std::max(keen.x - kLeft, 0);
    const int y = level.number() ? std::max(keen.box.bottom - kAbove, 0) : std::max(keen.y - kAboveOnMap, 0);
    level.scrollTo(x, y);
}

void World::followOnMap() {
    if (viewHeld)
        return;
    const auto beyond = [](int least, int low, int high, int most) {
        return int16_t(low < least ? low - least : high > most ? high - most : 0);
    };
    // As the program counts, so from too far he's followed the wrong way.
    int16_t x = beyond(level.viewX() + 0x900, keen.box.left, keen.box.right, level.viewX() + 0xc00);
    const int16_t y = beyond(level.viewY() + 0x500, keen.box.top, keen.box.bottom, level.viewY() + 0x700);
    if (x > 0)
        x = int16_t(x + kPixel);
    if (x != 0 || y != 0)
        level.scrollBy(std::clamp(int(x), -kMostScroll, kMostScroll), std::clamp(int(y), -kMostScroll, kMostScroll));
}

void World::followKeen() {
    if (viewHeld)
        return;
    const KeenStates &states = game.episode.keen;
    if (keen.box.left < level.leastViewX() || keen.box.right > level.mostViewX() + kViewWidth * kTile) {
        leaving = Leaving::kDone;
        return;
    }
    if (const int lowest = level.mostViewY() + kViewHeight * kTile; keen.box.bottom > lowest) {
        keen.y = uint16_t(keen.y - (keen.box.bottom - lowest));
        sound(sound::kFall);
        game.god = false;
        kill(*this);
        return;
    }
    int16_t x = 0;
    int y = 0;
    if (keen.x < level.viewX() + 0x900)
        x = int16_t(keen.x - (level.viewX() + 0x900));
    else if (keen.x > level.viewX() + 0xc00)
        x = int16_t(keen.x - (level.viewX() + 0xc00));

    // Looking up or down moves the place he's kept at, and the view as far.
    constexpr int kLowestPlace = 0xa7;
    constexpr int kHighestPlace = 0x21;
    if (keen.state == states.lookingUp) {
        const int by = std::min(ticks, kLowestPlace - lookPlace);
        lookPlace += by;
        y = -by * kPixel;
    } else if (keen.state == states.lookingDown) {
        const int by = std::min(ticks, lookPlace - kHighestPlace);
        lookPlace -= by;
        y = by * kPixel;
    }
    const auto climbs = [&] { return std::ranges::find(states.climb, keen.state) != states.climb.end(); };
    if (keen.ground == 0 && keen.clipping != Clipping::kNone && keen.state != states.hang) {
        lookPlace = kUsualPlace;
    } else if (!climbs()) {
        y += keen.moveY;
        // Faster the further he is from his place.
        const int off = keen.box.bottom - (level.viewY() + y + lookPlace * kPixel);
        if (off != 0) {
            const int distance = std::abs(off);
            int by = std::min(int16_t(distance << 4) >> 7, 0x30) * ticks;
            if (by < kPixel)
                by = std::min(distance, kPixel);
            y += off < 0 ? -by : by;
        }
    }
    // Never too near the top or the bottom. From so far that the numbers go round he's followed the wrong way.
    constexpr int kNear = 0x200;
    constexpr int kScreen = 0xc80;
    y += std::min(int(int16_t(keen.box.bottom - kNear - (level.viewY() + y))), 0);
    y += std::max(int(int16_t(keen.box.bottom + kNear - (level.viewY() + y + kScreen))), 0);
    if (x != 0 || y != 0)
        level.scrollBy(std::clamp(int(x), -kMostScroll, kMostScroll),
                       std::clamp(int(int16_t(y)), -kMostScroll, kMostScroll));
}

void World::updateScoreBox() {
    if (game.showsScores)
        return;
    // From the view's corner, in 16ths of a pixel.
    constexpr int kDemoX = 0x800;
    constexpr int kDemoY = 0x80;
    constexpr int kBox = 0x40;
    const bool moved = scoreBox.x != level.viewX() || scoreBox.y != level.viewY();
    if (game.isDemo()) {
        if (!moved)
            return;
        scoreBox.x = uint16_t(level.viewX());
        scoreBox.y = uint16_t(level.viewY());
        draw(scoreBox.sprite, scoreBox.x + kDemoX, scoreBox.y + kDemoY, scoreBox.picture, Layer::kTop);
        return;
    }
    if (!game.options.scoreBox)
        return;
    const Progress &progress = game.progress;
    const std::array<int16_t, 4> shown = {int16_t(progress.score >> 16), int16_t(progress.score),
                                          int16_t(progress.shots), int16_t(progress.lives)};
    if (!moved && shown == scoreBox.own)
        return;
    scoreBox.own = shown;
    scoreBox.x = uint16_t(level.viewX());
    scoreBox.y = uint16_t(level.viewY());
    draw(scoreBox.sprite, scoreBox.x + kBox, scoreBox.y + kBox, game.episode.scoreBoxPicture, Layer::kTop);
}

} // namespace reluva::keen::galaxy
