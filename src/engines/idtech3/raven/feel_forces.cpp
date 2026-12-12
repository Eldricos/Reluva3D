// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/raven/feel_forces.h"

#include "common/fs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace reluva::idtech3::raven {

namespace {

using Wave = GamepadEffect::Wave;
constexpr Wave kSq = Wave::kSquare;
constexpr Wave kSin = Wave::kSine;
constexpr Wave kSawD = Wave::kSawtoothDown;
constexpr Wave kConst = Wave::kConstant;

// The spring's stiffness for ff_tension 0-3 (JK 0x4e0ca0, EF 0x4a1090).
constexpr int32_t kTension[4] = {0, 1000, 5000, 10000};

} // namespace

// As jk2sp.exe 1.02a builds each (its switch at 0x44f4d0, table 0x450c90;
// stvoy.exe's 0x4418c0 the same): wave, magnitude, period ms, duration ms,
// angle, offset, then the envelope (attack level, µs, fade level, µs).
// The names are the original's own (JK 0x4e0ba0).
const std::array<FeelForces::Effect, FeelForces::kEffects> &FeelForces::effects() {
    static const std::array<Effect, kEffects> kTable = {{
        {"RandomNoise", {{kSq, 7500, 95, 10000, 0}, {kSawD, 8300, 160, 10000, 9000}, {kSq, 8300, 34, 10000, 31000}}},
        {"AircraftCarrierTakeOff", {{kConst, 10000, 0, 2500, 0, 0, 0, 600000, 0, 750000}}},
        {"BasketballDribble", {{kConst, 5000, 0, 150, 18000, 0, 0, 40000, 0, 30000}}},
        {"CarEngineIdle", {{kSin, 2500, 50, 10000, 0}}},
        {"ChainsawIdle", {{kSq, 3600, 60, 1000, 9000}, {kSq, 4000, 100, 1000, 18000, 4000}}},
        {"ChainsawInAction",
         {{kSq, 6700, 60, 1000, 9000}, {kSq, 5000, 100, 1000, 18000, 5000}, {kSq, 10000, 340, 1000, 18000, 4000}}},
        {"DieselEngineIdle", {{kSawD, 2000, 250, 10000, 18000}, {kSin, 4000, 125, 10000, 18000, 1500}}},
        {"Jump", {{kSq, 5000, 500, 300, 18000}}},
        {"Land", {{kSq, 1000, 750, 250, 0, 0, 6000, 200000, 3000, 50000}}},
        {"MachineGun", {{kSq, 3500, 70, 1000, 0, 2500}}},
        {"Punched", {{kSq, 8000, 130, 70, 0, 0, 0, 0, 0, 50000}}},
        {"RocketLaunch",
         {{kConst, 10000, 0, 400, 18000, 0, 0, 200000, 0, 0}, {kConst, 10000, 0, 1000, 0, 0, 0, 300000, 0, 100000}}},
        {"SecretDoor", {{kConst, 10000, 0, 400, 0, 0, 0, 400000, 0, 0}}},
        {"SwitchClick", {{kConst, 7000, 0, 50, 18000}}},
        {"WindGust", {{kSin, 6000, 1000, 500, 18000}}},
        {"WindShear", {{kSawD, 10000, 80, 2000, 0, 0, 0, 1500000, 0, 500000}}},
        {"Pistol", {{kSq, 8500, 130, 50, 0}}},
        {"Shotgun", {{kSq, 6000, 100, 100, 18000}, {kConst, 7000, 0, 300, 0, 0, 0, 100000, 0, 100000}}},
        {"Laser1", {{kSin, 6000, 25, 1000, 18000, 2000}}},
        {"Laser2", {{kSin, 5000, 25, 1000, 0, 3000}}},
        {"Laser3", {{kSin, 5000, 25, 1000, 9000}}},
        {"Laser4", {{kSin, 7000, 25, 1000, 9000}}},
        {"Laser5", {{kSin, 5000, 25, 1000, 0}}},
        {"Laser6", {{kSin, 5000, 25, 1000, 0, 2000}}},
        {"OutOfAmmo", {{kConst, 6000, 0, 10, 18000}}},
        {"LightningGun", {{kSin, 1500, 250, 1000, 18000}, {kSin, 6000, 50, 1000, 0}}},
        {"Missile", {{kConst, 10000, 0, 250, 0, 0, 0, 500000, 0, 200000}}},
        {"GatlingGun", {{kSawD, 6000, 100, 1000, 0, 1000}}},
        {"ShortPlasma", {{kConst, 0, 0, 250, 0, 0, 7000, 250000, 0, 0}, {kSin, 5000, 30, 250, 0, 0, 0, 0, 0, 250000}}},
        {"PlasmaCannon1", {{kSq, 5000, 500, 400, 18000, -5000}, {kSin, 6000, 30, 250, 0, 0, 0, 250000, 0, 0}}},
        {"PlasmaCannon2", {{kSq, 4000, 1000, 800, 18000, -4000}, {kSin, 8000, 35, 500, 0, 0, 0, 500000, 0, 0}}},
        {"Cannon", {{kSq, 8000, 100, 100, 18000}, {kConst, 10000, 0, 300, 0, 0, 0, 100000, 0, 100000}}},
    }};
    return kTable;
}

FeelForces::FeelForces(System &sys, CvarStore &cvars, std::function<void(const std::string &)> print)
    : _sys(sys), _cvars(cvars), _print(std::move(print)) {
}

FeelForces::~FeelForces() {
    for (Slot &s : _slots)
        freeSlot(s);
    if (_springStartedNow)
        _sys.setGamepadForce({});
}

void FeelForces::start() {
    // IN_Init's (JK 0x43f70d, EF 0x430b7d), read as each effect is made.
    _cvars.create("js_ffmult", "3.0", CvarStore::kArchive);
    init();
}

void FeelForces::init() {
    // JK 0x44ecc0, EF 0x441090: always from the start, the commands
    // registered before use_ff is looked at.
    shutDown();
    _print("\n^5------- Force Feedback Initialization -------\n");
    _commands = true;
    _cvars.create("use_ff", "0", CvarStore::kArchive);
    _cvars.create("ff_defaultTension", "1", CvarStore::kArchive);
    if (_cvars.value("use_ff") == 0) {
        _print("...inhibited, not initializing\n\n");
        return;
    }
    _print("Creating feedback device:\n");
    // The original tries Immersion's FEELit mouse first; there's none here,
    // so the controller, as its DirectInput device.
    GamepadState pad;
    if (!_sys.readGamepad(pad) || !pad.forceFeedback) {
        _print("...no feedback devices found\n");
        return;
    }
    _device = true;
    _print("...found feedback device\n");
    // The return spring, which a pad that only rumbles can't give.
    _spring = !pad.rumbleOnly;
    _print(_spring ? "...device return spring ok\n" : "...(no device return spring)\n");
    if (_spring)
        setTension(_cvars.integer("ff_defaultTension"));
}

void FeelForces::shutDown() {
    // JK 0x44f050, EF 0x441430.
    if (_spring || _device)
        _print("\n^5------- Force Feedback Shutdown -------\n");
    if (_spring) {
        _print("...closing return spring\n");
        if (_springStartedNow)
            _sys.setGamepadForce({});
        _springStartedNow = false;
        _spring = false;
    }
    for (Slot &s : _slots)
        freeSlot(s);
    if (_device)
        _print("...closing feedback device\n");
    _device = false;
    _commands = false;
}

void FeelForces::play(int effect) {
    // JK 0x44f240: the spring's tension again after each.
    if (!_device)
        return;
    playInner(effect);
    setTension(_cvars.integer("ff_defaultTension"));
}

void FeelForces::playInner(int effect) {
    // JK 0x44f180: the slot already holding it, from its start; else one
    // whose effect has ended, or an empty one; else slot 1's.
    if (effect < 0 || effect >= kEffects || _cvars.value("use_ff") == 0)
        return;
    for (Slot &s : _slots)
        if (s.effect == effect) {
            startSlot(s);
            return;
        }
    Slot *slot = nullptr;
    for (Slot &s : _slots)
        if (s.effect < kEffects && !slotPlaying(s)) {
            freeSlot(s);
            slot = &s;
            break;
        }
    for (Slot &s : _slots)
        if (!slot && s.effect >= kEffects)
            slot = &s;
    if (!slot) {
        slot = &_slots[1];
        stopSlot(*slot);
        freeSlot(*slot);
    }
    if (create(*slot, effect))
        startSlot(*slot);
}

void FeelForces::ensurePlaying(int effect) {
    // JK 0x44f110: started again if it's held but ended, without the
    // tension.
    if (effect < 0 || effect >= kEffects || _cvars.value("use_ff") == 0 || !_device)
        return;
    for (Slot &s : _slots)
        if (s.effect == effect) {
            if (!slotPlaying(s))
                startSlot(s);
            return;
        }
    play(effect);
}

void FeelForces::stop(int effect) {
    // JK 0x44f390: no use_ff check; the slots keep it.
    if (!_device || effect < 0 || effect >= kEffects)
        return;
    for (Slot &s : _slots)
        if (s.effect == effect)
            stopSlot(s);
}

void FeelForces::stopAll() {
    if (!_device)
        return;
    for (Slot &s : _slots)
        if (s.effect < kEffects)
            stopSlot(s);
}

bool FeelForces::create(Slot &slot, int effect) {
    // Every magnitude times js_ffmult, made a whole number (JK 0x4b33c0);
    // the original passes those over 10000 on, which a device takes as its
    // most *(inferred)*.
    const float mult = _cvars.value("js_ffmult");
    for (const Part &p : effects()[size_t(effect)].parts) {
        GamepadEffect e;
        e.wave = p.wave;
        e.magnitude = std::clamp(float(int32_t(float(p.magnitude) * mult)) / 10000.0f, 0.0f, 1.0f);
        e.offset = float(p.offset) / 10000.0f;
        e.periodMs = std::max<uint32_t>(p.periodMs, 1);
        e.lengthMs = int32_t(p.durationMs);
        e.direction = p.angle;
        e.attackLevel = float(p.attackLevel) / 10000.0f;
        e.attackMs = p.attackUs / 1000;
        e.fadeLevel = float(p.fadeLevel) / 10000.0f;
        e.fadeMs = p.fadeUs / 1000;
        const int id = _sys.addGamepadEffect(e);
        if (id < 0) {
            // A part the device can't make: none of them (JK 0x450c54).
            freeSlot(slot);
            return false;
        }
        slot.parts.push_back(id);
    }
    slot.effect = effect;
    return true;
}

void FeelForces::startSlot(Slot &slot) {
    for (const int id : slot.parts)
        _sys.playGamepadEffect(id, 1);
}

bool FeelForces::slotPlaying(const Slot &slot) {
    return std::any_of(slot.parts.begin(), slot.parts.end(), [&](int id) { return _sys.gamepadEffectPlaying(id); });
}

void FeelForces::stopSlot(Slot &slot) {
    for (const int id : slot.parts)
        _sys.stopGamepadEffect(id);
}

void FeelForces::freeSlot(Slot &slot) {
    for (const int id : slot.parts)
        _sys.removeGamepadEffect(id);
    slot = {};
}

void FeelForces::setTension(int tension) {
    setSpring(kTension[std::clamp(tension, 0, 3)]);
}

void FeelForces::setSpring(int32_t stiffness) {
    // JK 0x44f3d0: started once, then only changed.
    if (!_device || !_spring)
        return;
    if (stiffness != 0) {
        if (!_springRunning) {
            _springRunning = true;
            _springStartedNow = true;
        }
        if (_springStartedNow) {
            GamepadForce f;
            f.spring = float(stiffness) / 10000.0f;
            _sys.setGamepadForce(f);
        }
    } else if (_springRunning) {
        _springRunning = false;
        if (_springStartedNow)
            _sys.setGamepadForce({});
        _springStartedNow = false;
    }
}

bool FeelForces::command(const std::vector<std::string> &w) {
    if (!_commands || w.empty())
        return false;
    const std::string cmd = fs::toLower(w[0]);
    if (cmd == "ff_usemouse" || cmd == "ff_usejoy") {
        // Start again, the mouse first or the joystick alone: the same here.
        init();
    } else if (cmd == "ff_tension") {
        if (w.size() != 2) {
            _print("ff_tension <tension [0..3]> (default = 1)\n");
            return true;
        }
        const int n = std::atoi(w[1].c_str());
        if (n < 0 || n > 3) {
            _print("ff_tension <tension [0..3]>\n");
        } else if (!_spring) {
            _print("No spring device\n");
        } else {
            _print("Setting tension " + std::to_string(n) + "\n");
            _cvars.set("ff_defaultTension", std::to_string(n));
            setTension(n);
        }
    } else if (cmd == "ff_spring") {
        const int n = w.size() == 2 ? std::atoi(w[1].c_str()) : -1;
        if (n < 0 || n > 10000) {
            _print("ff_spring <0..10000>\n");
        } else if (!_spring) {
            _print("No spring device\n");
        } else {
            _print("Setting spring to " + std::to_string(n) + "\n");
            setSpring(n);
        }
    } else if (cmd == "ff_play") {
        // JK 0x44eb80. The usage line gives 0 and 31 to one %d, so it says
        // 0..0 after "name".
        const bool badCount = w.size() < 2 || w.size() > 3;
        const bool named = !badCount && fs::toLower(w[1]) == "name";
        if (badCount || (named && w.size() != 3)) {
            _print(std::string("ff_play <n> (where n = 0..") + (badCount ? "31" : "0") +
                   ")\t||\tff_play name \"fxname\"\n");
            return true;
        }
        int n = -1;
        if (named) {
            for (int i = 0; i < kEffects; ++i)
                if (fs::toLower(effects()[size_t(i)].name) == fs::toLower(w[2]))
                    n = i;
        } else {
            n = std::atoi(w[1].c_str());
        }
        if (n >= 0 && n < kEffects) {
            _print("Playing FFFX # " + std::to_string(n) + "...(" + effects()[size_t(n)].name + ")\n");
            play(n);
        }
    } else {
        return false;
    }
    return true;
}

} // namespace reluva::idtech3::raven
