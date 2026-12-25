// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/familyfeud/game/typed_line.h"
#include "engines/familyfeud/game_data.h"
#include "engines/familyfeud/render/screen.h"
#include "engines/familyfeud/ui/host.h"

#include <cstddef>
#include <optional>
#include <string>

namespace reluva::familyfeud {

constexpr int kAnswerLine = 176; // where an answer is typed

/** How a game is started: what the original's command line says. */
struct ShowOptions {
    bool sound = true;
    bool mono = false; // colours for a screen without them
};

/**
 * What the game's screens share: the picture, waits and keys with it shown,
 * tunes when the sound is on, and how it asks for a key, a choice or a line
 * of text (docs/engines/familyfeud/systems/screens.md).
 */
class Stage {
public:
    /** `host` and `data` have to outlive it. */
    Stage(Host &host, const GameData &data, const ShowOptions &options)
        : screen(data, options.mono), _host(host), _program(data.program()), _sound(options.sound) {}

    Screen screen;

    const Program &program() const { return _program; }
    const std::string &message(Message id) const { return _program.message(id); }
    bool left() const { return _host.left(); }
    bool sound() const { return _sound; }

    void wait(int sixteenths) { _host.wait(screen.picture(), sixteenths); }
    void play(TuneId tune) {
        if (_sound)
            _host.play(tune);
    }
    /** Starts the clock again from 0, as the original does each time it has read a file. */
    void restartClock() {
        _host.stopClock();
        _host.startClock();
    }

    /**
     * The next key; the one that switches the sound does so, and isn't given.
     * @param music What sounds meanwhile, if that key is to stop it, or to start it again.
     */
    Key key(Asked asked, std::optional<TuneId> music = std::nullopt);
    /** The next key, or one pressed already, the one for the sound like any other. */
    ///@{
    Key rawKey(Asked asked) { return _host.key(screen.picture(), asked); }
    std::optional<Key> pressed(Asked asked) { return _host.pressed(screen.picture(), asked); }
    ///@}
    /** Forgets the keys pressed so far. */
    void dropKeys();
    /** Writes that any key goes on, and waits for one. */
    void waitForAnyKey(std::optional<TuneId> music = std::nullopt);
    /**
     * Waits for one of `keys`, capitals, at the cursor, and shows it for some
     * sixteenths. It's heard too, unless there's music.
     */
    char choose(const std::string &keys, int x, int y, int shownFor, std::optional<TuneId> music = std::nullopt);

    /**
     * Has a line typed at the left of the screen, standing at `y`, till Return.
     * @param seconds The time there is for it, on the clock at the side: what's left of it comes back.
     * @return False if that ran out, or if the player has left.
     */
    bool type(TypedLine &line, int y, int *seconds = nullptr);

    /** Text in the middle of the screen. */
    void writeCentred(const std::string &text, Ink ink, int y, int middle = 160) {
        screen.write(text, ink, middle - int(text.size()) * 9 / 2, y);
    }
    /** Asks a question, at the bottom. */
    void ask(const Question &question);
    /** Says there that an answer has been given before. */
    void sayUsed();
    void clearClock() { screen.clearLine(18, 52, 85); }
    /** Clears the two lines a question takes, at the bottom. */
    void clearQuestion() {
        screen.clearLine(1, kScreenW, 186);
        screen.clearLine(1, kScreenW, 196);
    }

private:
    void showTime(int seconds);
    void edit(TypedLine &line, Key key, int y);

    Host &_host;
    const Program &_program;
    bool _sound;
};

} // namespace reluva::familyfeud
