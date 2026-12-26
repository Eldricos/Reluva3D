// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/blasts.h"

#include "engines/jedi/world/collision.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <utility>

namespace reluva::jedi {

namespace {

struct BlastKind {
    const char *look; // null for one that isn't seen
    const char *sound;
    Fixed harm; // in the middle, less the farther
    Fixed force;
    Fixed radius;
    Fixed heard; // how far enemies hear it
};

constexpr BlastKind kBlasts[] = {
    {"EXPTINY.WAX", "ex-tiny1.voc", 0, 0, 0, 40 * kOne},
    {"DETEXP.WAX", "ex-small.voc", 60 * kOne, 50 * kOne, 30 * kOne, 50 * kOne},
    {"EMISEXP.WAX", "ex-tiny1.voc", 0, 0, 0, 40 * kOne},
    {"MORTEXP.WAX", "ex-med1.voc", 50 * kOne, 35 * kOne, 40 * kOne, 60 * kOne},
    {"CONCEXP.WAX", "ex-lrg1.voc", 30 * kOne, 30 * kOne, 25 * kOne, 60 * kOne},
    {nullptr, "ex-lrg1.voc", 30 * kOne, 30 * kOne, 25 * kOne, 60 * kOne},
    {"MISSEXP.WAX", "ex-med1.voc", 70 * kOne, 70 * kOne, 40 * kOne, 70 * kOne},
    {"MISSEXP.WAX", "ex-med1.voc", 25 * kOne, 50 * kOne, 40 * kOne, 70 * kOne},
    {nullptr, "punch.voc", 0, 0, 0, 10 * kOne},
    {"PLASEXP.WAX", "ex-med1.voc", 0, 0, 0, 50 * kOne},
    {"BULLEXP.WAX", "ex-tiny1.voc", 0, 0, 0, 50 * kOne},
    {"MINEEXP.WAX", "ex-lrg1.voc", 90 * kOne, 80 * kOne, 45 * kOne, 90 * kOne},
    {nullptr, "ex-med1.voc", 60 * kOne, 120 * kOne, 40 * kOne, 60 * kOne},
    {nullptr, nullptr, 40 * kOne, 60 * kOne, 20 * kOne, 60 * kOne},
    {"SPLASH.WAX", "swim-in.voc", 0, 0, 0, 40 * kOne},
    {"GENEXP.WAX", "ex-med1.voc", 35 * kOne, 30 * kOne, 30 * kOne, 50 * kOne},
    {"GENEXP.WAX", "ex-med1.voc", 0, 0, 0, 50 * kOne},
    {"GENEXP.WAX", "ex-med1.voc", 25 * kOne, 20 * kOne, 20 * kOne, 50 * kOne},
};

// Whom a blast can hurt: the player, enemies, scenery, and mines (0x4ba1a).
constexpr uint32_t kFeelIt = SceneObject::kPlayer | SceneObject::kThrownMine | SceneObject::kMineOnly |
                             SceneObject::kScenery | SceneObject::kEnemy;

constexpr Fixed kMineRange = 10 * kOne;
constexpr int kLandMineTicks = 0x57;
constexpr int kThrownMineTicks = 0x91;
constexpr int kMostFlashes = 5; // of the repeater's and the plasma's together

constexpr double kTicksForFrames = 145.65; // in a second

bool isWave(int kind) {
    return kind == Blast::kConcussion || kind == Blast::kConcussionHit;
}

} // namespace

void Stage::alarm(const Surroundings &about, int but) const {
    for (const int enemy : objectsInReach(scene, about, SceneObject::kEnemy, but))
        tell(enemy, {});
}

void Animations::start(int object, int times) {
    SceneObject &moved = _stage.object(object);
    const SceneSprite *sprite = _stage.scene.spriteOf(moved);
    if (!sprite || sprite->actions.empty() || sprite->actions.front().rate <= 0)
        return;
    const SceneSprite::Action &action = sprite->actions.front();
    moved.action = moved.frame = 0;
    Running running;
    running.object = object;
    running.times = times;
    running.last = int(action.views.front().size()) - 1;
    running.period = uint32_t(kTicksForFrames / action.rate);
    running.next = _stage.clock + running.period;
    _running.push_back(running);
}

void Animations::forget(int object) {
    std::erase_if(_running, [object](const Running &running) { return running.object == object; });
}

void Animations::run() {
    std::vector<int> over;
    for (Running &running : _running) {
        if (running.next >= _stage.clock)
            continue;
        running.next += running.period;
        SceneObject &moved = _stage.object(running.object);
        if (++moved.frame <= running.last)
            continue;
        if (--running.times == 0) {
            --moved.frame;
            over.push_back(running.object);
        } else {
            moved.frame = 0;
        }
    }
    for (const int object : over)
        _stage.remove(object);
}

int Animations::countOf(const Look &look) const {
    return int(std::ranges::count_if(_running, [&](const Running &running) {
        const SceneObject &object = _stage.object(running.object);
        return object.kind == look.kind && object.data == look.data;
    }));
}

void Blasts::start(int kind, int sector, const Vector3 &place, int by) {
    if (kind != Blast::kNone)
        _pending.push_back({kind, sector, place, by});
}

void Blasts::run() {
    while (!_pending.empty()) {
        const Pending blast = _pending.front();
        _pending.pop_front();
        setOff(blast);
    }
}

// 0x4b890
void Blasts::setOff(const Pending &pending) {
    Pending blast = pending;
    const BlastKind &kind = kBlasts[size_t(blast.kind)];
    Scene &scene = _stage.scene;
    if (kind.look) {
        const bool isFlash = blast.kind == Blast::kRepeater || blast.kind == Blast::kPlasma;
        const auto flashes = [&](int of) { return _animations.countOf(scene.lookOf(kBlasts[size_t(of)].look)); };
        if (!isFlash || flashes(Blast::kRepeater) + flashes(Blast::kPlasma) < kMostFlashes) {
            // The wave spreads from the floor, for all it does.
            if (isWave(blast.kind))
                blast.place.y = scene.sectors[size_t(blast.sector)].gapAt(blast.place.y).floor;
            show(blast);
        }
    }
    if (kind.sound)
        _stage.host.playSoundAt(kind.sound, blast.place, false);
    if (kind.radius != 0) {
        for (const int object : objectsInLine(scene, {blast.sector, blast.place, kind.radius}, kFeelIt, blast.by))
            harm(blast, object);
        const Machinery::Call explode{MachineMessage::kTrigger, Machinery::kExplode, 0, 0, 0};
        _stage.machinery.tellSector(blast.sector, explode);
        Stand near;
        near.to = {blast.place.x, blast.place.z};
        near.radius = kind.radius / 8;
        std::vector<int> about;
        Collision(scene).eachSector(blast.sector, near, [&](int sector) { about.push_back(sector); });
        for (const int sector : about)
            _stage.machinery.tellSector(sector, explode);
    }
    if (kind.heard != 0)
        _stage.alarm({blast.sector, blast.place, kind.heard}, blast.by);
}

void Blasts::show(const Pending &blast) {
    Scene &scene = _stage.scene;
    const Look look = scene.lookOf(kBlasts[size_t(blast.kind)].look);
    if (look.kind == SceneObject::Kind::kUnseen)
        return;
    SceneObject flash;
    scene.dress(flash, look);
    flash.place = blast.place;
    flash.shines = blast.kind != Blast::kSplash;
    flash.radius = 0;
    const int object = scene.addObject(std::move(flash));
    _stage.machinery.enterSector(object, blast.sector);
    _animations.start(object, 1);
}

// 0x335d0
void Blasts::harm(const Pending &blast, int object) {
    const BlastKind &kind = kBlasts[size_t(blast.kind)];
    const SceneObject &hurt = _stage.object(object);
    const Fixed distance =
        add(roughDistance(subtract(blast.place.x, hurt.place.x), subtract(blast.place.z, hurt.place.z)),
            std::abs(subtract(blast.place.y, hurt.place.y)));
    if (hurt.type & (SceneObject::kMineOnly | SceneObject::kThrownMine)) {
        if (distance < kMineRange && _lightMine)
            _lightMine(object, hurt.type & SceneObject::kMineOnly ? kLandMineTicks : kThrownMineTicks);
        return;
    }
    const Fixed part = divide(std::max(subtract(kind.radius, distance), 0), kind.radius);
    Notice notice;
    notice.kind = Notice::Kind::kBlast;
    notice.harm = multiply(part, kind.harm);
    notice.force = multiply(part, kind.force);
    notice.center = blast.place;
    notice.isDetonator = blast.kind == Blast::kDetonator;
    if (isWave(blast.kind)) {
        // Each it reaches has a wave of its own, and all of the harm.
        notice.harm = kind.harm;
        Pending wave{Blast::kConcussion, hurt.sector, hurt.place, -1};
        wave.place.y = _stage.scene.sectors[size_t(hurt.sector)].gapAt(blast.place.y).floor;
        show(wave);
        _stage.host.playSoundAt(kBlasts[Blast::kConcussion].sound, wave.place, false);
    }
    _stage.tell(object, notice);
}

} // namespace reluva::jedi
