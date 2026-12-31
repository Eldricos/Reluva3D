// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/crypto.h"
#include "common/events.h"
#include "common/types.h"
#include "engines/tgb/interface/interface.h"
#include "engines/tgb/script/machine.h"
#include "graphics/cursor.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace reluva::audio {
class Mixer;
}

namespace reluva::tgb {

class Scenes;
class SoundBoard;

/** What a program is started with. */
struct ProgramOptions {
    std::filesystem::path game;
    std::filesystem::path written; ///< Where the files go that the scripts write; empty for nowhere.
    std::optional<crypto::Key> key;
    Machine::Host host;
    audio::Mixer *mixer = nullptr; ///< What its sounds are heard by; null for not at all.
};

/** Torque Game Builder's program: runs a game's scripts, and is their screen, keys and mouse. */
class Program {
public:
    explicit Program(ProgramOptions options);
    ~Program();

    Machine &machine() { return *_machine; }
    Interface &interface() { return *_interface; }

    /** Runs `main.cs`, which goes on to the rest. False if it can't. */
    bool start();
    /** Lets time pass, and what comes due happen. */
    void advance(uint32_t milliseconds);
    void draw(Surface &screen);
    /** What the player did. */
    void handle(const Event &event);
    /** Tells the scripts that it ends, once. */
    void stop();

    /** The mouse pointer; an empty one while the scripts hide it. */
    Cursor pointer();
    /** Whether what's typed goes to something. */
    bool takesText();

    /** The title that a script gave the window; empty before there's one. */
    const std::string &title() const { return _title; }

private:
    void addScreenFunctions();
    void addOtherFunctions();
    void onKey(const Event &event);

    std::unique_ptr<Machine> _machine;
    std::unique_ptr<Interface> _interface;
    std::unique_ptr<Scenes> _scenes;
    std::unique_ptr<SoundBoard> _sounds;
    std::string _title;
    bool _hasStopped = false;
};

} // namespace reluva::tgb
