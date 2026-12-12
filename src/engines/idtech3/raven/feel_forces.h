// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/idtech3/cvars.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace reluva::idtech3::raven {

/**
 * Force feedback as Elite Force's and Jedi Outcast 1.02a's single player
 * give it (Immersion's FFC10.dll in the original; the two engines carry
 * the same code): 32 effects the engine builds itself, which the client
 * game plays by number, at most four at once, and a spring centring the
 * stick. See docs/engines/idtech3/games/stvef/systems/force-feedback.md.
 */
class FeelForces {
public:
    static constexpr int kEffects = 32;

    // One force of an effect as the engine makes it: levels 0..10000
    // (magnitudes before js_ffmult), times in ms but the envelope's in µs,
    // angles in hundredths of a degree.
    struct Part {
        GamepadEffect::Wave wave = GamepadEffect::Wave::kConstant;
        int32_t magnitude = 0;
        uint32_t periodMs = 0;
        uint32_t durationMs = 0;
        int32_t angle = 0;
        int32_t offset = 0;
        int32_t attackLevel = 0;
        uint32_t attackUs = 0;
        int32_t fadeLevel = 0;
        uint32_t fadeUs = 0;
    };
    struct Effect {
        const char *name;
        std::vector<Part> parts;
    };
    static const std::array<Effect, kEffects> &effects();

    FeelForces(System &sys, CvarStore &cvars, std::function<void(const std::string &)> print);
    ~FeelForces();
    FeelForces(const FeelForces &) = delete;
    FeelForces &operator=(const FeelForces &) = delete;

    // As input starts (js_ffmult), then force feedback itself, as the
    // original's IN_Init; shutDown as its IN_Shutdown.
    void start();
    void shutDown();

    // The client game's calls (Jedi Outcast's 35-38, Elite Force's 34-37).
    void play(int effect);
    void ensurePlaying(int effect);
    void stop(int effect);
    void stopAll();

    // ff_usejoy, ff_usemouse, ff_tension, ff_spring, ff_play while they're
    // registered (from start to shutDown): true if it was one.
    bool command(const std::vector<std::string> &words);

    bool hasDevice() const { return _device; }
    // The effect a slot (0-3) holds, or -1 (for tests).
    int slotEffect(int slot) const { return _slots[size_t(slot)].effect < kEffects ? _slots[size_t(slot)].effect : -1; }

private:
    struct Slot {
        int effect = kEffects + 1; // none
        std::vector<int> parts;    // System effect numbers
    };
    void init();
    void playInner(int effect);
    bool create(Slot &slot, int effect);
    void startSlot(Slot &slot);
    bool slotPlaying(const Slot &slot);
    void stopSlot(Slot &slot);
    void freeSlot(Slot &slot);
    void setTension(int tension);
    void setSpring(int32_t stiffness);

    System &_sys;
    CvarStore &_cvars;
    std::function<void(const std::string &)> _print;
    bool _commands = false;
    bool _device = false;
    bool _spring = false;
    // Whether the spring was started, kept across a shutdown as the
    // original's (a static, JK 0x12dbeb8): a spring made by a later start
    // is then never started (springStartedNow stays false).
    bool _springRunning = false;
    bool _springStartedNow = false;
    std::array<Slot, 4> _slots;
};

} // namespace reluva::idtech3::raven
