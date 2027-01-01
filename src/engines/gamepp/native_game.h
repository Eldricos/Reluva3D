// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/gamepp/commands/landscape.h"
#include "engines/gamepp/commands/models.h"
#include "engines/gamepp/commands/movies.h"
#include "engines/gamepp/commands/music.h"
#include "engines/gamepp/commands/particles.h"
#include "engines/gamepp/commands/pictures.h"
#include "engines/gamepp/commands/radar.h"
#include "engines/gamepp/commands/saved_games.h"
#include "engines/gamepp/commands/session.h"
#include "engines/gamepp/commands/settings.h"
#include "engines/gamepp/commands/shadows.h"
#include "engines/gamepp/commands/sounds.h"
#include "engines/gamepp/commands/trees.h"
#include "engines/gamepp/commands/units.h"
#include "engines/gamepp/game_files.h"
#include "engines/gamepp/scene/scene.h"
#include "engines/gamepp/script/machine.h"
#include "engines/gamepp/script/templates.h"
#include "engines/gamepp/snapshot.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace reluva::gamepp {

/** The game run from its own scripts: docs/engines/gamepp/systems/scripts.md. */
class NativeGame {
public:
    /** The flat stages' points, which the mouse is given in. */
    static constexpr float kPointsAcross = 3200;
    static constexpr float kPointsDown = 2400;

    enum class Button : uint32_t { kLeft = 0, kRight = 1, kMiddle = 2 };
    struct Modifiers {
        bool shift = false;
        bool control = false;
        bool alt = false;
    };

    /** @param files Outlives this. */
    explicit NativeGame(const GameFiles &files) : _files(&files) {}

    /** Starts the first object. @param saveFolder Where players and options are kept. */
    Error start(const std::filesystem::path &saveFolder);
    /** Lets it be played with other PCs; once started. Without it there's no TCP/IP to choose. */
    void setNetwork(const NetAccess &access);
    /** Whether others are playing, whom a pause of this PC's would hold up. */
    bool isBetweenPeople() const { return _session->isBetweenPeople(); }
    /** Leaves a game between players, if one's on, so that the others needn't wait to find out. */
    void leaveOthers();
    /** Plays its sound on a mixer, which has to outlast this, or on nothing; once started. */
    void setMixer(audio::Mixer *mixer);
    /** Plays the cut scenes from now on, instead of passing over them; once started. */
    void showMovies() { _movies->setShown(true); }
    /** All there is of a game being played, and back. A load that fails changes nothing. */
    ///@{
    std::vector<uint8_t> save();
    Error load(const std::vector<uint8_t> &game);
    ///@}
    /** Goes on with a saved game instead of the first screen; once started. */
    Error resume(int32_t slot);
    /** Runs the steps of so much time, and what a picture then needs. */
    void run(uint32_t milliseconds);
    /** One step, a 32nd of a second. */
    void step();
    /** The events before a picture; scene() is then ready to be shown. */
    void draw();

    /** Where the pointer is, 0 to 1 of the picture's width and height. */
    void moveMouse(float x, float y);
    /** From there, by the mouse's own counts: it stays in the picture, which the game is told of how far it was pushed past. */
    void pushMouse(float right, float down);
    void pressMouse(Button button, bool down);
    /** Away from the player, or towards them below 0. */
    void turnWheel(int32_t clicks);
    /** By Windows' number for it. Not for a key that only repeats. */
    void pressKey(uint32_t virtualKey, bool down, Modifiers with);
    /** A character typed, in Windows-1252; 8 is the backspace. */
    void type(uint8_t character);

    ScriptMachine &machine() { return *_machine; }
    const NetGame &netGame() const { return _session->game(); }
    const SoundEnvironment &sounds() const { return _sounds->environment(); }
    const Scene &scene() const { return *_scene; }
    /** What's on the screen: the scene, or a cut scene over it. */
    std::vector<SceneView> views() const;
    bool ended() const { return _machine->ended(); }

private:
    struct MouseMove {
        bool moved = false;
        std::array<int32_t, 2> counts{};
        std::array<int32_t, 2> past{};
        int32_t clicks = 0;
    };
    /** Everything but the first object. */
    Error begin(const std::filesystem::path &saveFolder);
    void keep(Snapshot &s);
    void saveOrLoad();
    void sendMouse(const MouseMove &move);

    const GameFiles *_files;
    std::filesystem::path _saveFolder;
    audio::Mixer *_mixer = nullptr;
    std::unique_ptr<ScriptTemplates> _templates;
    std::unique_ptr<ScriptMachine> _machine;
    std::unique_ptr<SettingsCommands> _settings;
    std::unique_ptr<SavedGameCommands> _saved;
    std::unique_ptr<SessionCommands> _session;
    std::unique_ptr<Scene> _scene;
    std::unique_ptr<PictureCommands> _pictures;
    std::unique_ptr<ModelCommands> _models;
    std::unique_ptr<Landscapes> _landscapes;
    std::unique_ptr<LandscapeCommands> _landscape;
    std::unique_ptr<UnitCommands> _units;
    std::unique_ptr<TreeCommands> _trees;
    std::unique_ptr<RadarCommands> _radar;
    std::unique_ptr<ShadowCommands> _shadows;
    std::unique_ptr<ParticleCommands> _particles;
    std::unique_ptr<SoundCommands> _sounds;
    std::unique_ptr<MusicCommands> _music;
    std::unique_ptr<MovieCommands> _movies;
    uint32_t _owed = 0; ///< Time not yet run, in 32nds of a millisecond.
    std::array<int32_t, 2> _point{};
    std::array<float, 2> _pushed{}; ///< Parts of a count that pushMouse() hasn't used.
    std::array<uint32_t, 3> _buttons{};
};

} // namespace reluva::gamepp
