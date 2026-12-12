// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/archive.h"
#include "common/system.h"
#include "engines/idtech3/cvars.h"
#include "engines/idtech3/formats/ifr.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace reluva::idtech3::jk2 {

/**
 * Force feedback as Jedi Outcast's single player gives it from patch 1.03
 * (Immersion's IFC22.dll in the original): effects named by path
 * ("fffx/weapons/saber/saberon"), found in the Immersion Studio projects of
 * the set fffx/fffx.cfg chooses for the device, registered on a channel
 * and played through it. See
 * docs/engines/idtech3/games/jk2/systems/force-feedback.md.
 */
class ImmersionForces {
public:
    static constexpr int kChannels = 7; // weapon, menu, touch, damage, body, force, foot

    ImmersionForces(System &sys, CvarStore &cvars, const SearchSet &files,
                    std::function<void(const std::string &)> print, std::function<uint64_t()> clock);
    ~ImmersionForces();
    ImmersionForces(const ImmersionForces &) = delete;
    ImmersionForces &operator=(const ImmersionForces &) = delete;

    // As the client starts its parts (CL_InitFF, 0x4b1220): started if
    // use_ff is set and a device gets a set of effects; else shut down.
    void start();
    void shutDown();
    bool running() const { return _running; }

    // The client game's calls 35-40. Playing and looping are for the
    // player alone (clientNum 0, or -2 for "this client").
    void play(int32_t handle, int32_t clientNum);
    void stop(int32_t handle, int32_t clientNum);
    void stopAll();
    void shake(int32_t intensity, int32_t duration);
    // A handle for the name on that channel (0-6): 0 while there's no
    // force feedback; else the same one for the same effects.
    int32_t registerEffect(const std::string &name, int32_t channel);
    void loop(int32_t handle, int32_t clientNum);
    // The menus' forces (menuEnterForce, itemFocusForce, ffplay...): on
    // the menu channel, played at the frame's end, for anyone.
    void playMenuForce(const std::string &name);

    // Once a frame (FF_Update, 0x4bf1b0): the plays asked for, once each,
    // and the loops asked for this frame started, those not asked for
    // stopped.
    void update();

    // ff_stopall and ff_info while it runs, ff_restart always: true if
    // it was one.
    bool command(const std::vector<std::string> &words);

    // The set of effects the device uses, as fffx.cfg chose it ("" with
    // none), and its search order (for tests and ff_info).
    const std::vector<std::string> &searchOrder() const { return _order; }
    // A handle's effects found (0 for none or a bad handle).
    size_t handleEffects(int32_t handle) const;

private:
    // An effect made from a project's for the device: its forces as the
    // engine has changed them (the shake's), the System's numbers for
    // them, and when it last started.
    struct Loaded {
        std::string key; // set/file.ifr/effect
        std::vector<IfrFile::Periodic> parts;
        std::vector<int> ids;
        std::optional<uint64_t> lastStart;
    };
    struct Handle {
        std::string name;
        int32_t channel = 0;
        std::vector<Loaded *> effects;
    };
    struct Set {
        std::vector<std::string> includes;
        std::vector<std::string> devices;
    };

    bool init(bool keepHandles);
    bool parseConfig(const std::string &text);
    void chooseSet(const GamepadState &pad);
    void parseChannels(const std::string &text);
    Loaded *find(const std::string &name);
    int32_t registerOn(const std::string &name, int32_t channel);
    bool makeEffects(Loaded &e);
    void dropEffects(Loaded &e);
    bool startEffect(Loaded &e);
    bool effectPlaying(const Loaded &e);
    bool playHandle(int32_t handle, bool ensure);
    bool stopHandle(int32_t handle);
    bool stopEverything();
    const Handle &handle(int32_t handle) const;
    void developer(const std::string &call, const std::string &what, bool quoted, bool ok);

    System &_sys;
    CvarStore &_cvars;
    const SearchSet &_files;
    std::function<void(const std::string &)> _print;
    std::function<uint64_t()> _clock;

    bool _running = false;
    bool _commands = false;
    std::string _deviceName;
    // fffx.cfg: the technologies in order, each with its device types'
    // sets; the sets by name.
    std::vector<std::pair<int, std::map<int, std::string>>> _defaults;
    std::map<std::string, Set> _sets;
    std::vector<std::string> _order;
    std::array<bool, kChannels + 1> _channelOn{};            // the device takes that channel
    std::map<std::string, std::optional<IfrFile>> _projects; // by set/file.ifr; none: missing or bad
    std::map<std::string, std::unique_ptr<Loaded>> _loaded;
    std::vector<Handle> _handles;
    std::map<std::string, int32_t> _failed;
    int32_t _shake = 0;
    std::map<int32_t, int> _plays;
    std::set<int32_t> _loopsAsked;
    std::map<int32_t, bool> _loops;
};

} // namespace reluva::idtech3::jk2
