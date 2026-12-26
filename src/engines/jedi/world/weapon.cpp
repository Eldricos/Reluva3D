// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/world/weapon.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <iterator>
#include <utility>

namespace reluva::jedi {

/** What a shot of one kind takes. */
struct Weapon::Gun {
    int shot = Shot::kFist;
    Vector3 muzzle; // from the eyes: to the right, down, ahead
    Supply supply = Supply::kEnergy;
    int cost = 1;
    int speed = 0; // for those that are late; how far they'd have gone by now
};

namespace {

/** What each weapon has of its own; its pictures and their places are the display's. */
struct WeaponKind {
    std::optional<Supply> supply{};
    Fixed noise = 0; // how far it's heard
    /** In angle units, either way, for each trigger. */
    ///@{
    int spread = 0;
    int secondSpread = 0;
    ///@}
    /** How often it fires, in ticks, and with a super charge. */
    ///@{
    int period = 0;
    int chargedPeriod = 0;
    int secondPeriod = 0;
    int chargedSecondPeriod = 0;
    ///@}
    int emptyPicture = 0; // when nothing's left to show
    bool isQuiet = false; // as it's taken in hand
};

// 0x41500 on, 0x43368
constexpr WeaponKind kWeapons[] = {
    {.isQuiet = true},
    {.supply = Supply::kEnergy, .noise = 45 * kOne, .spread = 0x16, .period = 71, .chargedPeriod = 35},
    {.supply = Supply::kEnergy, .noise = 50 * kOne, .spread = 0x56, .period = 21, .chargedPeriod = 10},
    {.supply = Supply::kDetonators,
     .spread = 0x2d,
     .secondSpread = 0x2d,
     .period = 1,
     .chargedPeriod = 1,
     .emptyPicture = 3,
     .isQuiet = true},
    {.supply = Supply::kPower,
     .noise = 60 * kOne,
     .spread = 0x2d,
     .secondSpread = 0x2d,
     .period = 30,
     .chargedPeriod = 14,
     .secondPeriod = 37,
     .chargedSecondPeriod = 18},
    {.supply = Supply::kPower,
     .noise = 55 * kOne,
     .spread = 0x2d,
     .period = 35,
     .chargedPeriod = 17,
     .secondPeriod = 68,
     .chargedSecondPeriod = 33},
    {.supply = Supply::kShells, .noise = 60 * kOne, .spread = 0x2d, .period = 100, .chargedPeriod = 50},
    {.supply = Supply::kMines, .period = 1, .chargedPeriod = 1, .emptyPicture = 2, .isQuiet = true},
    {.supply = Supply::kPower, .noise = 70 * kOne, .period = 115, .chargedPeriod = 57},
    {.supply = Supply::kPlasma,
     .noise = 55 * kOne,
     .spread = 0x2d,
     .secondSpread = 0x2d,
     .period = 35,
     .chargedPeriod = 17,
     .secondPeriod = 174,
     .chargedSecondPeriod = 86},
};

// The game's own for a tick, in seconds (0xe339a, 0xe33a2).
constexpr double kTickSeconds = 0.006865774116031583;

constexpr Vector3 kBarrels[] = {{0xe666, 0xfae1, 5 * kOne}, {kHalf, 0x18000, 5 * kOne}, {0x18000, 0x18000, 5 * kOne}};
constexpr int kBarrelPitch[] = {0x88, -0x88, -0x88};
constexpr int kBarrelYaw[] = {0, 0x88, -0x88};

constexpr Vector3 kTubes[] = {
    {-kOne, kHalf, 3 * kOne}, {-0x4ccc, 0xcccc, 3 * kOne}, {0x4ccc, 0x11999, 3 * kOne}, {0xcccc, 0x14ccc, 3 * kOne}};
constexpr int kTubeYaw[] = {-0x177, -0x7d, 0x7d, 0x177};
constexpr int kLastTube = int(std::size(kTubes));

constexpr int kSlideSteps = 10;
constexpr int kChargeTicks = 0x199a;
constexpr int kBlinks = 4;
constexpr int kBlinkTicks = 0x57;

} // namespace

Weapon::Weapon(Stage &stage, Shots &shots)
    : _stage(stage), _shots(shots), _turns(stage.clock), _charge(stage.clock), _kind(stage.state.carried.weapon) {
    _picture = restingPicture();
    restartTriggers();
    _turns.start(loop());
    _turns.run(); // so that it heeds what it's told in the first frame
}

void Weapon::tick() {
    for (Trigger *trigger : {&_first, &_second}) {
        if (trigger->period == 0 || ++trigger->count != trigger->period)
            continue;
        trigger->count = 0;
        ++trigger->due;
    }
}

void Weapon::choose(int kind) {
    if (kind != _kind) {
        _turns.tell(kSwitch, kind);
        // Before the change is made (0x2e7dd).
        int &highest = _stage.state.carried.highestWeapon;
        highest = std::max(highest, _kind);
    }
}

void Weapon::chooseNext(bool forwards) {
    int kind = _kind;
    do
        kind = (kind + (forwards ? 1 : kKinds - 1)) % kKinds;
    while (!isCarried(carried(), kind) ||
           ((kind == kDetonator || kind == kMine) && carried().count(*kWeapons[size_t(kind)].supply) == 0));
    choose(kind);
}

bool Weapon::isCarried(const Belongings &carried, int kind) {
    constexpr Thing kThings[] = {Thing::kPistol,          Thing::kPistol,       Thing::kRifle,  Thing::kDetonators,
                                 Thing::kRepeater,        Thing::kFusionCutter, Thing::kMortar, Thing::kMines,
                                 Thing::kConcussionRifle, Thing::kCannon};
    return kind == kFist || carried.has(kThings[size_t(kind)]);
}

void Weapon::charge() {
    _charge.start(chargeUp());
    _charge.run();
}

void Weapon::endCharge() {
    _charge.stop();
    _isCharged = _showsCharge = false;
    restartTriggers();
}

Task Weapon::chargeUp() {
    _isCharged = _showsCharge = true;
    co_await _charge.wait(kChargeTicks);
    for (int i = 0; i < kBlinks; ++i) {
        _stage.host.playSound("quarter.voc");
        _showsCharge = false;
        co_await _charge.wait(kBlinkTicks);
        _showsCharge = true;
        co_await _charge.wait(kBlinkTicks);
    }
    _isCharged = _showsCharge = false;
    restartTriggers();
}

int Weapon::ammunition() const {
    const std::optional<Supply> supply = kWeapons[size_t(_kind)].supply;
    return supply ? carried().count(*supply) : 1;
}

// 0x43134
int Weapon::restingPicture() const {
    return ammunition() == 0 ? kWeapons[size_t(_kind)].emptyPicture : 0;
}

// 0x428f0
Task Weapon::loop() {
    for (;;) {
        co_await _turns.listen();
        // Each waits for its turn, so that what's told in between counts first.
        switch (_turns.message()) {
        case kSwitch:
            _next = _turns.argument();
            co_await _turns.wait(0);
            co_await heed();
            co_await changeOver();
            break;
        case kPull: {
            const bool second = _turns.argument() != 0;
            co_await _turns.wait(0);
            co_await heed();
            _isPulled = true;
            _isSecond = second;
            if (_isStowed)
                co_await raise();
            _isSteady[size_t(_kind)] = true;
            stopRepeating();
            restartTriggers();
            break;
        }
        case kLetGo:
            co_await _turns.wait(0);
            co_await heed();
            _isPulled = false;
            _isSteady[size_t(_kind)] = false;
            stopRepeating();
            break;
        case kStow:
            co_await _turns.wait(0);
            co_await heed();
            if (_isStowed) {
                co_await raise();
            } else {
                stopRepeating();
                co_await lower();
            }
            break;
        default:
            break;
        }
        while (_isPulled) {
            ++_rounds;
            _mustSwitch = false;
            while (_turns.message() != Turns::kNothing)
                co_await hold(0);
            if ((_isSecond && _second.due != 0) || _first.due != 0) {
                co_await fire();
            } else {
                co_await _turns.wait(0);
                co_await heed();
            }
            if (_mustSwitch)
                co_await changeOver();
        }
    }
}

Task Weapon::heed() {
    switch (_turns.message()) {
    case kSwitch:
        _mustSwitch = true;
        _next = _turns.argument();
        break;
    case kPull:
        _isPulled = true;
        _isSecond = _turns.argument() != 0;
        if (_isStowed)
            co_await raise();
        _isSteady[size_t(_kind)] = true;
        stopRepeating();
        restartTriggers();
        break;
    case kLetGo:
        _isPulled = false;
        _isSteady[size_t(_kind)] = false;
        stopRepeating();
        break;
    default:
        break;
    }
}

Task Weapon::hold(int ticks) {
    do {
        co_await _turns.wait(uint32_t(ticks));
        co_await heed();
    } while (_turns.message() != Turns::kNothing);
}

Task Weapon::show(int picture, int ticks) {
    _picture = picture;
    co_await hold(ticks);
}

Task Weapon::slide(int picture, int x, int y, int dx, int dy, int steps, int delay) {
    _offsetX = x;
    _offsetY = y;
    co_await _turns.wait(0);
    co_await heed();
    _picture = picture;
    bool isLate = false;
    while (steps > 0) {
        const uint32_t start = _stage.clock;
        do {
            co_await _turns.wait(isLate ? 0 : uint32_t(delay));
            co_await heed();
        } while (_turns.message() != Turns::kNothing);
        const int elapsed = int(_stage.clock - start);
        isLate = elapsed > delay + 1;
        const int done = isLate && steps >= 2 ? std::min(elapsed / delay, steps) : 1;
        _offsetX += dx * done;
        _offsetY += dy * done;
        steps -= done;
    }
}

// 0x43084
Task Weapon::raise() {
    _isStowed = false;
    if (!kWeapons[size_t(_kind)].isQuiet)
        _stage.host.playSound("weapon1.voc");
    co_await slide(restingPicture(), 0x1e, 0x28, -3, -4, kSlideSteps, pick(2, 1));
}

// 0x42fd4
Task Weapon::lower() {
    co_await slide(_picture, 0, 0, 3, 4, kSlideSteps, pick(2, 1));
    _isStowed = true;
}

// 0x42dc0
Task Weapon::changeOver() {
    const int kind = _next == kLast ? _last : _next;
    _last = _kind;
    if (!_isStowed) {
        stopRepeating();
        co_await lower();
    }
    _kind = kind;
    _stage.state.carried.weapon = kind;
    _picture = restingPicture();
    restartTriggers();
    co_await raise();
}

// 0x42e78
Task Weapon::giveWay() {
    constexpr int kBest[] = {kCannon, kFusionCutter, kRepeater, kRifle, kPistol, kConcussionRifle, kMortar, kDetonator};
    const auto best = std::ranges::find_if(kBest, [this](int kind) {
        return isCarried(carried(), kind) && carried().count(*kWeapons[size_t(kind)].supply) != 0;
    });
    _next = best == std::end(kBest) ? int(kFist) : *best;
    if (_next != _kind)
        co_await changeOver();
}

// 0x432ec
void Weapon::stopRepeating() {
    if (_kind == kRepeater) {
        _stage.host.stopSound(_repeating);
        _repeating = 0;
        _picture = 0;
    }
    if (_kind == kCannon && !_isSecond)
        _picture = 0;
}

// 0x43368
void Weapon::restartTriggers() {
    const WeaponKind &kind = kWeapons[size_t(_kind)];
    _first = {.period = pick(kind.period, kind.chargedPeriod)};
    _second = {.period = pick(kind.secondPeriod, kind.chargedSecondPeriod)};
}

void Weapon::spend(Supply supply, int count) {
    if (!_isCharged || (_rounds & 1) == 0)
        _stage.state.carried.change(supply, -count);
}

void Weapon::makeNoise() {
    const Fixed radius = kWeapons[size_t(_kind)].noise;
    if (radius != 0)
        _stage.alarm({player().sector, player().place, radius}, _stage.state.object);
}

void Weapon::play(const char *name) {
    int &sound = _sounds[name];
    if (sound != 0)
        _stage.host.stopSound(sound);
    sound = _stage.host.playSound(name);
}

Vector3 Weapon::eyes() const {
    const SceneObject &body = player();
    return {body.place.x, add(subtract(body.place.y, body.height), _stage.state.nod), body.place.z};
}

Vector3 Weapon::fromEyes(const Vector3 &way) const {
    return fromLook(way, player().pitch, player().yaw);
}

Weapon::Aim Weapon::aimAt(int pitch, int yaw) const {
    pitch = int16_t(pitch);
    yaw = int16_t(yaw);
    return {pitch, yaw, sine(pitch), cosine(pitch), sine(yaw), cosine(yaw)};
}

Weapon::Aim Weapon::scatter(int spread, int pitch) {
    const int up = _stage.dice.about(spread);
    const int right = _stage.dice.about(spread);
    return _lastAim = aimAt(player().pitch + pitch + up, player().yaw + right);
}

Weapon::Aim Weapon::takeAim(const Vector3 &muzzle, int spread) {
    constexpr int kNearlyRight = 0xe3;
    constexpr int kNearlyLeft = 0x3eef;
    constexpr Fixed kFarthest = 9999 * kOne;
    const Vector3 from = eyes() + muzzle;
    Aim aim;
    Fixed nearest = kFarthest;
    for (const int i : _stage.seen) {
        const SceneObject &object = _stage.object(i);
        if (!object.isTarget)
            continue;
        const Vector3 to{object.place.x, subtract(object.place.y, object.height / 2 + object.height / 4),
                         object.place.z};
        const Vector3 way = to - from;
        const int yaw = angleOf(way.x, way.z);
        const int aside = (yaw - player().yaw) & (kFullTurn - 1);
        if (aside > kNearlyRight && aside < kNearlyLeft)
            continue;
        const Heading heading = headingOf(way.x, way.z);
        if (heading.length >= nearest)
            continue;
        nearest = heading.length;
        aim.yaw = yaw;
        aim.pitch = int16_t(angleOf(-way.y, heading.length));
        aim.x = heading.x;
        aim.z = heading.z;
    }
    if (nearest == kFarthest)
        return scatter(spread);
    if (spread != 0) {
        const int aside = _stage.dice.about(spread << 5);
        aim.x += aside;
        aim.z += aside;
        const int up = _stage.dice.about(spread);
        aim.pitch = int16_t(aim.pitch + up + (player().pitch >> 3));
    }
    aim.sinPitch = sine(aim.pitch);
    aim.cosPitch = cosine(aim.pitch);
    return _lastAim = aim;
}

void Weapon::shootOne(int kind, const Aim &aim, const Vector3 &muzzle, const Vector3 &ahead) {
    Shots::Flying &shot = _shots.make(kind, player().sector, eyes());
    shot.ignored = _stage.state.object; // but its blast may hurt them
    shot.mayFlyBy = false;
    SceneObject &body = _stage.object(shot.object);
    body.pitch = aim.pitch;
    body.yaw = aim.yaw;
    _shots.send(shot, aim.sinPitch, aim.cosPitch, aim.x, aim.z);
    if (_shots.advance(shot, muzzle) && (ahead.x | ahead.y | ahead.z) != 0)
        _shots.advance(shot, ahead);
}

Vector3 Weapon::along(const Aim &aim, Fixed gone) {
    return gone == 0 ? Vector3() : fromLook({0, 0, gone}, aim.pitch, aim.yaw);
}

namespace {

/** How far a shot of some speed would have gone, had it been fired so many periods ago. */
Fixed gone(int periods, int period, int speed) {
    return fromWhole(periods * int(double(period) * kTickSeconds * double(speed)));
}

} // namespace

void Weapon::shoot(const Gun &gun, Trigger &trigger, const Aim &aim) {
    const Vector3 muzzle = fromEyes(gun.muzzle);
    for (int left = std::exchange(trigger.due, 0); left > 0 && carried().count(gun.supply) != 0;) {
        --left;
        spend(gun.supply, gun.cost);
        shootOne(gun.shot, aim, muzzle, along(aim, gone(left, trigger.period, gun.speed)));
    }
}

Task Weapon::fire() {
    switch (_kind) {
    case kPistol:
        return firePistol();
    case kRifle:
        return fireRifle();
    case kDetonator:
        return throwDetonator();
    case kRepeater:
        return fireRepeater();
    case kFusionCutter:
        return fireFusionCutter();
    case kMortar:
        return fireMortar();
    case kMine:
        return layMine();
    case kConcussionRifle:
        return fireConcussionRifle();
    case kCannon:
        return fireCannon();
    default:
        return fireFist();
    }
}

Task Weapon::clickEmpty(const char *sound) {
    play(sound);
    co_await show(0, pick(7, 3));
    _first.due = _second.due = 0;
    if (_isAutomatic)
        co_await giveWay();
}

// 0x436f8. What it hits is what three shots, that go nowhere, hit from where they start.
Task Weapon::fireFist() {
    constexpr int kUp = 0x638;
    constexpr int kAside = 0x38e;
    constexpr Fixed kStep = kOne + 3 * kOne / 4;
    co_await show(1, pick(10, 5));
    play("swing.voc");
    makeNoise();
    for (int i = -1; i <= 1; ++i) {
        Shots::Flying &shot = _shots.make(Shot::kFist, player().sector, eyes());
        _shots.aim(shot, player().pitch + kUp, player().yaw + kAside * i);
        shot.endBlast = Blast::kPunch;
        shot.by = shot.ignored = _stage.state.object;
        _shots.advance(shot, fromEyes({kStep * i, kOne + kHalf, 6 * kOne}));
    }
    co_await show(2, pick(21, 10));
    co_await show(3, pick(21, 10));
    co_await show(0, pick(21, 10));
}

// 0x43950
Task Weapon::firePistol() {
    if (ammunition() == 0) {
        co_await clickEmpty("pistout1.voc");
        co_return;
    }
    const Gun gun{Shot::kPistol, {0x6666, 0x9999, 0x33333}, Supply::kEnergy, 1, 250};
    play("pistol-1.voc");
    makeNoise();
    shoot(gun, _first, takeAim(fromEyes(gun.muzzle), kWeapons[kPistol].spread));
    _light = 0x28;
    co_await show(1, pick(14, 7));
    _light = 0;
    co_await show(2, pick(14, 7));
    co_await show(0, pick(43, 21));
}

// 0x43fe4
Task Weapon::fireRifle() {
    if (ammunition() == 0) {
        co_await clickEmpty("riflout.voc");
        co_return;
    }
    const Gun gun{Shot::kRifle, {0x6666, 0xc000, 4 * kOne}, Supply::kEnergy, 2, 250};
    play("rifle-1.voc");
    makeNoise();
    shoot(gun, _first, takeAim(fromEyes(gun.muzzle), kWeapons[kRifle].spread));
    _light = 0x28;
    co_await show(1, pick(7, 3));
    _light = 0;
    co_await show(0, pick(14, 7));
}

// 0x445c8. The longer it's held, the harder it's thrown.
Task Weapon::throwDetonator() {
    constexpr int kHidden = 100;
    constexpr int kUp = 0x638;
    constexpr int kLeastHeld = 0x3a;
    constexpr int kLeastHeldSecond = 0x17;
    constexpr int kMostHeld = 0x74;
    if (ammunition() == 0) {
        if (_isAutomatic) {
            co_await giveWay();
        } else {
            _next = kFist;
            co_await changeOver();
        }
        co_return;
    }
    _stage.state.carried.change(Supply::kDetonators, -1);
    co_await show(1, 11);
    _offsetX = _offsetY = kHidden;
    const uint32_t start = _stage.clock;
    co_await _turns.wait(0);
    co_await heed();
    while (_isPulled) {
        co_await _turns.wait(0);
        co_await heed();
    }
    co_await _turns.wait(0);
    co_await heed();
    const int held = int(std::min(_stage.clock - start, uint32_t(kMostHeld)));

    Shots::Flying &shot = _shots.make(Shot::kDetonator, player().sector, eyes());
    if (!_isSecond) {
        // This way it goes off by what it strikes, not by its fuse.
        shot.until = ~0U;
        shot.bounces = 0;
    }
    const Fixed strength = fromWhole(std::max(held, _isSecond ? kLeastHeldSecond : kLeastHeld));
    shot.speed = multiply(divide(strength, fromWhole(kMostHeld)), 100 * kOne);
    const int spread = kWeapons[kDetonator].spread;
    const int up = _stage.dice.about(spread);
    const int right = _stage.dice.about(spread);
    _shots.aim(shot, (player().pitch >> 1) + kUp + up, player().yaw + right);
    shot.ignored = _stage.state.object;
    _shots.advance(shot, fromLook({2 * kOne, 2 * kOne, 2 * kOne}, player().pitch + kUp, player().yaw));

    _offsetX = _offsetY = 0;
    co_await show(2, 0x3a);
    if (ammunition() != 0) {
        co_await show(1, 0x1d);
        co_await show(0, 0x1d);
    } else {
        co_await show(3, 0x1d);
    }
}

// 0x44968
Task Weapon::fireRepeater() {
    const WeaponKind &kind = kWeapons[kRepeater];
    if (ammunition() == 0) {
        if (!_isSecond)
            stopRepeating();
        co_await clickEmpty("rep-emp.voc");
        co_return;
    }
    if (_isSecond) {
        play("repeat-1.voc");
        makeNoise();
        co_await show(1, pick(8, 4));
        const Aim aim = scatter(kind.secondSpread);
        for (int left = std::exchange(_second.due, 0); left > 0 && ammunition() != 0;) {
            --left;
            spend(Supply::kPower, 3);
            for (size_t i = 0; i < std::size(kBarrels); ++i) {
                const Aim own = aimAt(aim.pitch + kBarrelPitch[i], aim.yaw + kBarrelYaw[i]);
                shootOne(Shot::kRepeater, own, fromEyes(kBarrels[i]), along(aim, gone(left, _second.period, 270)));
            }
        }
        _light = 0x21;
        co_await show(2, pick(11, 5));
        _light = 0;
        co_await show(0, pick(29, 14));
        co_return;
    }
    if (_repeating == 0) {
        play("repeat-1.voc");
        _repeating = _stage.host.playLoop("repeater.voc");
    }
    makeNoise();
    co_await show(1, pick(5, 2));
    const Gun gun{Shot::kRepeater, {0xcccc, 0xfae1, 5 * kOne}, Supply::kPower, 1, 270};
    shoot(gun, _first, takeAim(fromEyes(gun.muzzle), kind.spread));
    _light = 0x21;
    co_await show(2, pick(11, 5));
    _light = 0;
}

// 0x45568
Task Weapon::fireFusionCutter() {
    if (ammunition() == 0) {
        co_await clickEmpty("fusion2.voc");
        co_return;
    }
    play("fusion1.voc");
    makeNoise();
    if (_isSecond) {
        const Aim aim = scatter(kWeapons[kFusionCutter].secondSpread);
        for (int left = std::exchange(_second.due, 0); left > 0 && ammunition() != 0;) {
            --left;
            spend(Supply::kPower, 8);
            for (size_t i = 0; i < std::size(kTubes); ++i) {
                const Aim own = aimAt(aim.pitch, aim.yaw + kTubeYaw[i]);
                shootOne(Shot::kPlasma, own, fromEyes(kTubes[i]), along(own, gone(left, _second.period, 100)));
            }
        }
        _light = 0x22;
        co_await show(5, pick(29, 14));
        _light = 0;
        co_await show(0, pick(39, 19));
        co_return;
    }
    const int due = std::exchange(_first.due, 0);
    // A late shot is put farther on the way the one before this pull was aimed (0x45b54).
    const Aim before = _lastAim;
    for (int left = due; left > 0 && ammunition() != 0;) {
        --left;
        const Vector3 muzzle = fromEyes(kTubes[_tube - 1]);
        const Aim aim = takeAim(muzzle, kWeapons[kFusionCutter].spread);
        spend(Supply::kPower, 1);
        shootOne(Shot::kPlasma, aim, muzzle, along(before, gone(left, _first.period, 100)));
    }
    _light = 0x22;
    co_await show(_tube, pick(21, 10));
    for (int i = 0; i < due; ++i) {
        _tube += _tubesGoDown ? -1 : 1;
        if (_tube > kLastTube) {
            _tube = kLastTube - 1;
            _tubesGoDown = true;
        } else if (_tube < 1) {
            _tube = 2;
            _tubesGoDown = false;
        }
    }
    _light = 0;
    co_await show(0, pick(14, 7));
}

// 0x462bc
Task Weapon::fireMortar() {
    constexpr int kUp = 0x333;
    if (ammunition() == 0) {
        co_await clickEmpty("mortar9.voc");
        co_return;
    }
    play("mortar4.voc");
    makeNoise();
    const int spread = kWeapons[kMortar].spread;
    const int up = kUp + _stage.dice.about(spread);
    const int right = _stage.dice.about(spread);
    const Aim aim = _lastAim = aimAt(player().pitch + (_first.due > 1 ? up / 4 : up), player().yaw + right);
    shoot({Shot::kMortar, {0xb333, 0x1b333, 2 * kOne}, Supply::kShells, 1, 110}, _first, aim);
    _light = 0x24;
    co_await show(1, pick(58, 29));
    play("mortar2.voc");
    co_await show(2, pick(14, 7));
    co_await show(3, pick(14, 7));
    _light = 0;
    co_await show(0, pick(14, 7));
}

// 0x46108
Task Weapon::layMine() {
    constexpr int kSteps = 5;
    constexpr int kDelay = 7;
    constexpr int kDown = 20;
    if (ammunition() == 0) {
        if (_isAutomatic) {
            co_await giveWay();
        } else {
            _next = kFist;
            co_await changeOver();
        }
        co_return;
    }
    _stage.state.carried.change(Supply::kMines, -1);
    makeNoise();
    co_await slide(1, 0, 0, 0, kDown, kSteps, kDelay);
    // On the floor, even if they've been thrown in the air.
    Vector3 place = player().place;
    place.y = _stage.scene.sectors[size_t(player().sector)].gapAt(place.y).floor;
    _shots.make(_isSecond ? Shot::kMine : Shot::kLitMine, player().sector, place);
    play("claymor1.voc");
    co_await slide(restingPicture(), 0, kSteps * kDown, 0, -kDown, kSteps, kDelay);
}

// 0x4693c
Task Weapon::fireConcussionRifle() {
    if (ammunition() == 0) {
        co_await clickEmpty("concuss1.voc");
        co_return;
    }
    const Gun gun{Shot::kConcussion, {kOne, kHalf, 3 * kOne}, Supply::kPower, 4, 190};
    play("concuss6.voc");
    makeNoise();
    shoot(gun, _first, takeAim(fromEyes(gun.muzzle), kWeapons[kConcussionRifle].spread));
    _light = 0x24;
    play("concuss5.voc");
    co_await show(1, pick(43, 21));
    _light = 0;
    co_await show(2, pick(14, 7));
    co_await show(0, pick(58, 29));
}

// 0x46ff0
Task Weapon::fireCannon() {
    const WeaponKind &kind = kWeapons[kCannon];
    if (_isSecond) {
        if (carried().count(Supply::kMissiles) == 0) {
            co_await show(0, pick(7, 3));
            _second.due = 0;
            co_return;
        }
        co_await show(2, pick(29, 14));
        const Gun gun{Shot::kMissile, {2 * kOne, 0x4000, 4 * kOne}, Supply::kMissiles, 1, 74};
        play("missile1.voc");
        makeNoise();
        shoot(gun, _second, takeAim(fromEyes(gun.muzzle), kind.spread));
        _light = 0x21;
        co_await show(3, pick(87, 43));
        _light = 0;
        co_await show(0, pick(58, 29));
        co_return;
    }
    if (ammunition() == 0) {
        co_await clickEmpty("plas-emp.voc");
        co_return;
    }
    const Gun gun{Shot::kCannon, {kOne, 0x9999, 3 * kOne}, Supply::kPlasma, 1, 100};
    play("plasma4.voc");
    makeNoise();
    shoot(gun, _first, takeAim(fromEyes(gun.muzzle), kind.spread));
    _light = 0x22;
    co_await show(1, pick(21, 10) / 2);
    _light = 0;
    if (_isPulled)
        co_await show(1, pick(21, 10) / 2);
    else
        co_await show(0, pick(14, 7));
}

} // namespace reluva::jedi
