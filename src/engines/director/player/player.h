// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/events.h"
#include "common/system.h"
#include "engines/director/lingo/interpreter.h"
#include "engines/director/player/dialogs.h"
#include "engines/director/player/input.h"
#include "engines/director/player/library.h"
#include "engines/director/player/xtras.h"
#include "engines/director/stage/score_player.h"
#include "graphics/cursor.h"
#include "graphics/draw.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace reluva::director {

/** A member a movie's score has by mistake in a channel, and the one meant. */
struct Correction {
    int channel = 0;
    MemberRef wrong;
    MemberRef right;
};

/** What a movie does first in place of playing from its first frame. */
struct Beginning {
    std::string label;                 ///< the frame it goes to; empty to play as ever
    std::vector<std::string> handlers; ///< of the movie scripts, run there one after another
    std::string file;                  ///< the answer to the first box that asks for a file to open
};

/** What a Player plays with. */
struct PlayerSetup {
    std::filesystem::path folder; ///< its movies; the films are in `AVI`, there
    std::filesystem::path saves;  ///< where its scripts write files; it needn't be there yet
    std::string title;            ///< of its boxes
    audio::Mixer *mixer = nullptr;
    int masterVolume = audio::kMaxVolume;   ///< what the player chose, for the script's own volume to go under
    std::vector<ScriptLibrary *> libraries; ///< asked in this order, after Lingo's own names and the Xtras
    std::vector<Correction> corrections;    ///< to every movie's score
    uint32_t seed = 0;                      ///< for `random`
    Beginning beginning;                    ///< of the first movie
    /** The game's settings, for the player's own controls; without them the mouse and the keys alone work. */
    std::optional<std::map<std::string, std::string>> settings;
};

/**
 * Plays movies with their scripts, as Director's player does
 * (docs/engines/director/systems/lingo.md): the score, the events its
 * scripts get, the mouse, and what the scripts ask for. Everything it needs
 * outlives it.
 */
class Player : private ScriptHost, private ScoreListener {
public:
    Player(System &system, PlayerSetup setup);

    /** Opens the first movie, by its name in the folder, for run() to play. */
    Error open(const std::string &movie);
    /** Plays until a script quits, the score ends, or the player leaves. */
    void run();
    /** Whether the player left: closed the window, or went back to the launcher. */
    bool left() const { return _dialogs.left(); }

    /** The movie playing. */
    const ScorePlayer &score() const { return *_score; }

private:
    // A channel's behaviours, for as long as its span goes on.
    struct Attached {
        uint64_t began = 0;
        std::vector<std::shared_ptr<Instance>> behaviors;
    };
    // A sprite by its channel and its span; channel 0 is none.
    struct Target {
        int channel = 0;
        uint64_t began = 0;
        bool operator==(const Target &) const = default;
    };
    using Arguments = std::vector<Value>;

    bool call(const std::string &name, Arguments &arguments, Value &result) override;
    bool get(const Value &of, const std::string &property, Value &out) override;
    bool set(const Value &of, const std::string &property, const Value &value) override;
    bool goOn() override;
    void frameBegins() override;
    void frameEntered() override;
    void frameEnds() override;

    Error openMovie(const std::string &name, std::shared_ptr<ScorePlayer> &out,
                    std::shared_ptr<MovieScripts> &scripts) const;
    const Movie &movie() const { return _score->movie(); }

    // Events (docs/engines/director/systems/lingo.md#events).
    void sendToAll(const std::string &event);
    bool sendToSprite(int channel, const std::string &event);
    void sendToFrame(const std::string &event);
    void sendMouse(int channel, const std::string &event);
    bool runIn(const LoadedScript &script, const std::shared_ptr<Instance> &instance, const std::string &event);
    std::vector<std::shared_ptr<Instance>> makeBehaviors(uint32_t span, int channel) const;

    // The mouse.
    void takeEvents();
    void handleMouse();
    void moveTo(Point at);
    Target spriteAt(Point at);
    bool isThere(const Target &sprite) const;
    bool answersMouse(int channel) const;

    // Commands.
    bool callStage(const std::string &name, const Arguments &arguments, Value &result);
    void goTo(const Arguments &arguments);
    void changeMovie(std::shared_ptr<ScorePlayer> score, std::shared_ptr<MovieScripts> scripts);
    int frameOf(const ScorePlayer &score, const Value &where);
    void updateStage();
    void puppetSound(const Arguments &arguments);
    void setCursor(const Value &what);
    void openOther(const std::string &command);
    std::optional<MemberRef> member(const Arguments &arguments, std::optional<MemberKind> kind = {});

    // Properties.
    bool getSprite(int channel, const std::string &property, Value &out);
    bool setSprite(int channel, const std::string &property, const Value &value);
    bool getMember(MemberRef what, const std::string &property, Value &out);
    bool setMember(MemberRef what, const std::string &property, const Value &value);
    bool getOwn(const std::string &property, Value &out);

    // After what can show a box: the mouse did other things meanwhile.
    void afterBox(int shownBefore);
    void begin();
    void leave();
    void show();
    void report();
    void waitAMilli() { _sys.delayMillis(1); }

    System &_sys;
    PlayerSetup _setup;
    Interpreter _lingo;
    Input _input;
    Dialogs _dialogs;
    Xtras _xtras;
    std::mt19937 _random;

    std::shared_ptr<ScorePlayer> _score;
    std::shared_ptr<MovieScripts> _scripts;
    std::vector<Attached> _attached; // by their channels less 1
    Attached _frameScripts;
    uint64_t _moves = 0; // how often a script went to a frame
    int _entering = 0;   // enterFrame in an enterFrame
    bool _over = false;

    std::deque<Event> _clicks; // not yet handled
    Point _mouse;              // as far as the scripts know
    bool _mouseDown = false;
    Target _under;
    Target _pressed;
    int _clickOn = 0;
    Point _clickedAt;
    uint64_t _withinAt = 0; // the frame, as entered(), whose mouseWithin was sent

    uint64_t _turnsAt = 0; // the time of the last turns of loops, and how many there were
    int _turns = 0;
    uint64_t _updatedAt = 0;
    int64_t _ahead = 0;  // microseconds the scripts' updates are ahead of their time; less than 0 after a slow showing
    uint64_t _shown = 0; // the score's drawn() then, and when
    uint64_t _shownAt = 0;
    int _soundLevel = 7;
    Cursor _cursor; // empty for the system's
};

} // namespace reluva::director
