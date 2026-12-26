// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/battle/weapon.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::zero {

Weapon::Weapon(const WeaponClass &type, int clips)
    : _type(&type), _clips(clips), _mostClips(clips), _spread(-type.spreadThreshold), _shield(type.shield) {
}

void Weapon::enter(WeaponState state) {
    _state = state;
    _stateTime = 0;
}

std::vector<WeaponEvent> Weapon::takeEvents() {
    return std::exchange(_events, {});
}

int Weapon::rounds() const {
    return _type->hasClip() ? int(std::lround(_clip * float(_type->rounds))) : 0;
}

bool Weapon::isEmpty() const {
    return _type->hasClip() && rounds() == 0 && _clips == 0;
}

bool Weapon::canShoot() const {
    return !_hot && (!_type->hasClip() || rounds() > 0);
}

float Weapon::strength() const {
    if (_state != WeaponState::kCharge || _type->pressedTime <= 0)
        return 0;
    return std::min(1.0f, _stateTime / _type->pressedTime);
}

bool Weapon::addClips(float clips) {
    if (!_type->hasClip() || _clips >= _mostClips)
        return false;
    _partClip += clips;
    const int whole = int(_partClip);
    _partClip -= float(whole);
    _clips = std::min(_mostClips, _clips + whole);
    return true;
}

float Weapon::hitShield(float amount) {
    if (!_shieldOn)
        return amount;
    const float stopped = std::min(amount, _shield);
    _shield -= stopped;
    if (_shield <= 0)
        _shieldOn = false;
    return amount - stopped;
}

void Weapon::updateShield(float seconds, const Hold &hold) {
    if (hold.pressed && !_was && hold.ready && (_shieldOn || _shield > 0)) {
        _shieldOn = !_shieldOn;
        _events.push_back(WeaponEvent::kShot);
    }
    _shield = std::clamp(_shield + (_shieldOn ? _type->shieldOn : _type->shieldOff) * seconds, 0.0f, _type->shield);
    if (_shield <= 0)
        _shieldOn = false;
}

// (0x4eb6b0)
void Weapon::updateMelee(float seconds, const Hold &hold, std::vector<Release> &out) {
    _stateTime += seconds;
    if (_state == WeaponState::kFire) {
        if (!_struck && _stateTime >= _type->swingTime) {
            _struck = true;
            out.push_back({_type, 1, 0, 0, 0});
        }
        if (_stateTime >= _type->swingLength)
            enter(WeaponState::kIdle);
    }
    if (_state == WeaponState::kIdle && hold.pressed && hold.ready) {
        enter(WeaponState::kFire);
        _struck = false;
        _events.push_back(WeaponEvent::kSwing);
    }
}

std::vector<Release> Weapon::update(float seconds, const Hold &hold) {
    std::vector<Release> out;
    if (_type->kind == WeaponKind::kShield) {
        updateShield(seconds, hold);
        _was = hold.pressed;
        return out;
    }
    if (_type->kind == WeaponKind::kMelee) {
        updateMelee(seconds, hold, out);
        return out;
    }
    _stateTime += seconds;
    if (_state != WeaponState::kFire)
        _sinceShot += seconds;
    _heat = std::max(0.0f, _heat - _type->heatRecovery * seconds);
    if (_state != WeaponState::kFire)
        _spread = std::max(-_type->spreadThreshold, _spread - _type->spreadRecovery * seconds);
    const bool pulled = hold.pressed && !_was;
    switch (_state) {
    case WeaponState::kReload:
        if (_stateTime < _type->reloadTime)
            break;
        --_clips;
        _clip = 1;
        _events.push_back(WeaponEvent::kReloaded);
        enter(WeaponState::kIdle);
        break;
    case WeaponState::kOverheat:
        if (_heat > _type->heatThreshold)
            break;
        _hot = false;
        _events.push_back(WeaponEvent::kCooled);
        enter(WeaponState::kIdle);
        break;
    case WeaponState::kCharge:
        if (hold.pressed && hold.ready)
            break;
        if (!hold.ready) {
            enter(WeaponState::kIdle);
            break;
        }
        _strength = strength();
        _salvosLeft = _type->at(_strength).salvos;
        _salvoWait = _type->firstDelay;
        enter(WeaponState::kFire);
        break;
    default:
        break;
    }
    if (_state == WeaponState::kIdle && hold.ready) {
        const bool wanted = _type->single ? pulled : hold.pressed;
        const bool full = !_type->hasClip() || rounds() >= _type->rounds;
        if (!canShoot() || (hold.reload && !full)) {
            if (_type->hasClip() && _clips > 0) {
                enter(WeaponState::kReload);
                _events.push_back(WeaponEvent::kReload);
            } else if (pulled) {
                _events.push_back(WeaponEvent::kEmpty);
            }
        }
        if (_state == WeaponState::kIdle && wanted && canShoot() && _sinceShot >= _type->shotDelay) {
            if (_type->pressedTime > 0) {
                enter(WeaponState::kCharge);
                _events.push_back(WeaponEvent::kCharge);
            } else {
                _strength = 1;
                _salvosLeft = _type->salvos;
                _salvoWait = _type->firstDelay;
                enter(WeaponState::kFire);
            }
        }
    }
    if (_state == WeaponState::kFire)
        fire(seconds, hold, out);
    _was = hold.pressed;
    return out;
}

// What's left of a wait counts to the next, so that the picture's rate doesn't
// change how fast a weapon shoots (0x4e66c0).
void Weapon::fire(float seconds, const Hold &hold, std::vector<Release> &out) {
    const WeaponClass &type = _type->at(_strength);
    float left = _stateTime > 0 ? seconds : 0;
    for (;;) {
        if (_salvosLeft <= 0) {
            afterShot(hold);
            const float wait = std::max(0.0f, _type->shotDelay - _sinceShot);
            if (_state != WeaponState::kFire || wait > left) {
                _sinceShot += left;
                return;
            }
            left -= wait;
            _salvosLeft = _type->salvos;
            _salvoWait = _type->firstDelay;
        }
        if (_salvoWait > left) {
            _salvoWait -= left;
            return;
        }
        left -= std::max(0.0f, _salvoWait);
        for (int i = 0; i < type.shots && canShoot(); ++i)
            shoot(hold, _strength, out);
        _events.push_back(WeaponEvent::kShot);
        _sinceShot = 0;
        _spread = std::min(type.spreadLimit, _spread + type.spreadPerShot);
        --_salvosLeft;
        _salvoWait = type.salvoDelay;
        if (_heat >= 1) {
            _hot = true;
            _salvosLeft = 0;
        }
        if (!canShoot())
            _salvosLeft = 0;
    }
}

void Weapon::afterShot(const Hold &hold) {
    if (_hot) {
        enter(WeaponState::kOverheat);
        _events.push_back(WeaponEvent::kOverheat);
    } else if (!canShoot() || _type->single || !hold.pressed || !hold.ready) {
        enter(WeaponState::kIdle);
    }
}

// (0x4e62a0)
void Weapon::shoot(const Hold &hold, float strength, std::vector<Release> &out) {
    const WeaponClass &type = _type->at(strength);
    const auto posture = size_t(hold.posture);
    const float more = (hold.moving ? type.moveSpread : type.stillSpread)[posture] + std::max(0.0f, _spread);
    out.push_back({&type, strength, type.yawSpread + more, type.pitchSpread + more, _barrel++});
    if (_type->hasClip())
        _clip = std::max(0.0f, _clip - 1.0f / float(_type->rounds));
    _heat = std::min(1.0f, _heat + type.heatPerShot);
}

} // namespace reluva::zero
