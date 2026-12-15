// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Phoenix VR's game as it is played: a level's script run from its first
// warp, the warp's picture looked round, its hot spots pointed at and
// clicked. See docs/engines/phoenixvr/games/shmummy/systems/interpreter.md.

#include "common/types.h"
#include "engines/phoenixvr/formats/hotspots.h"
#include "engines/phoenixvr/formats/script.h"
#include "engines/phoenixvr/formats/vr.h"
#include "engines/phoenixvr/formats/text.h"
#include "engines/phoenixvr/game/interpreter.h"
#include "engines/phoenixvr/game/inventory.h"
#include "engines/phoenixvr/game/look.h"
#include "engines/phoenixvr/game/messages.h"
#include "engines/phoenixvr/game/panels.h"
#include "engines/phoenixvr/game/pointers.h"
#include "engines/phoenixvr/game/sounds.h"
#include "engines/phoenixvr/game/sprites.h"
#include "image/image.h"

#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::phoenixvr {

/**
 * A level being played. It knows the commands that move between warps,
 * look and point; the others are reported once each and passed over.
 */
class Game {
public:
    /** The game's view, as game.exe's window: what the pointer's moves and the pictures are sized for. */
    static constexpr int kWidth = 640;
    static constexpr int kHeight = 480;
    /** How long a step is, in seconds: the engine steps 30 times a second. */
    static constexpr float kStepSeconds = 1.0f / 30.0f;

    /**
     * Reads `level`'s script (`level1`: its folder in the game's) and enters
     * its first warp, as starting the level does.
     */
    Error start(const std::filesystem::path &game, const std::string &level);

    /**
     * Where the sounds are heard; none, they're kept count of but not
     * heard. The sounds playing are forgotten.
     */
    void setMixer(audio::Mixer *mixer) {
        _mixer = mixer;
        _sounds = Sounds(mixer);
        _sounds.setFolder(_level);
    }

    /**
     * What plays a movie, the file found: the scripts wait for it, as the
     * game's do (0x43c650). Without one, a movie found is passed over.
     */
    using MoviePlayer = std::function<void(const std::filesystem::path &)>;
    void setMoviePlayer(MoviePlayer player) { _moviePlayer = std::move(player); }

    /**
     * One step of the game, a frame's (0x43a9b5): the look, then the hot
     * spots the pointer left, came over and, if `clicked`, is over; then
     * the warp the scripts went to; then `seconds` of the sprites' frames
     * and the picture's animations.
     */
    void step(bool clicked, float seconds = kStepSeconds);

    /** The mouse's move since the last step, in pixels, right and down positive. */
    void moveMouse(int dx, int dy) { _look.moveMouse(dx, dy); }

    /** Draws the view and the pointer, filling an RGBA32 surface. */
    void draw(Surface &out) const;

    /**
     * Goes to a warp by its picture's name, as `Goto_Warp` does (0x438af0):
     * its picture and hot spots, the view kept on a panorama, and its test
     * -1 run. False, and the warp kept, if the script has no such warp.
     */
    bool goTo(const std::string &picture);

    /** The warp the player is in, or nullptr before start(). */
    const Warp *warp() const { return _warp; }

    /** The hot spot the pointer is over, or -1. */
    int spotUnderPointer() const;

    /** Whether the pointer was over a hot spot or a warp sprite at the last step (+0xa5a8). */
    bool over() const { return _over; }

    /** Whether a script has ended the level (`End`, `End_Script`). */
    bool ended() const { return _interpreter.ended(); }

    Interpreter &interpreter() { return _interpreter; }
    const Look &look() const { return _look; }
    const Pointers &pointers() const { return _pointers; }
    const Sprites &sprites() const { return _sprites; }
    const Messages &messages() const { return _messages; }
    const Inventory &inventory() const { return _inventory; }
    const Panels &panels() const { return _panels; }

    /**
     * `Display(on, panel)` (0x40c430): a panel shown, or the one shown taken
     * away; the inventory's goes to its warp, `inventory.vr`, and back.
     * False if nothing changed.
     */
    bool display(int panel, bool on);
    const Sounds &sounds() const { return _sounds; }

    /** The warp's picture as it is now, its animations' frames on it: a still, or a panorama's strip. */
    const image::Image &picture() const { return _picture; }

    /** Whether the picture's animation `name` is playing. */
    bool playing(std::string_view name) const;

    /** What the scripts and the warps' files have reported since the last call. */
    std::vector<std::string> takeReports();

private:
    // An animation of the warp's picture playing (`Play_Animbloc`, 0x43c310).
    struct Animation {
        const VrAnimation *frames = nullptr;
        size_t next = 0; // the frame to put on next
        std::string variable;
        float value = 0; // what the variable is set to once the last frame is on
        float secondsPerFrame = 0;
        float since = 0; // since the last frame was put on
    };

    void defineCommands();
    void defineSpriteCommands();
    void defineMessageCommands();
    void defineSoundCommands();
    void defineItemCommands();
    void playMovie(Interpreter &in, int line, const std::filesystem::path &folder, const std::string &file);
    void apply(const std::optional<Inventory::Change> &change);
    void carryHeld();
    bool clickPanel(bool clicked);
    bool playAnimation(const std::string &name, const std::string &variable, float value, float rate);
    bool nextFrame(Animation &animation);
    void stepAnimations(float seconds);
    void goPending();
    bool still() const { return _picture.w == kWidth; }

    std::filesystem::path _game;
    std::filesystem::path _level;
    Script _script;
    Interpreter _interpreter;
    Look _look;
    Pointers _pointers;
    const Warp *_warp = nullptr;
    std::vector<const Warp *> _history; // the warps before, for Go_Back; the last first
    image::Image _picture;              // a still, or a panorama's strip
    VrFile _vr;
    std::vector<Animation> _animations;
    Sprites _sprites;
    std::vector<HotSpot> _spots;
    std::string _pending; // where Sh_Goto_Warp goes once its lines are done
    bool _goBack = false;
    bool _over = false;
    audio::Mixer *_mixer = nullptr;
    MoviePlayer _moviePlayer;
    Sounds _sounds;
    std::set<std::string> _looping; // the sounds Sh_Play_Sound plays over and over (0x48b750), in lower case
    std::string _music;             // what Sh_Play_Music played last (0x48b990), in lower case
    std::string _voice;             // the message's voice playing (0x48c174)
    Inventory _inventory;
    Panels _panels;
    Messages _messages;
    Error _messagesRead;               // whether the font and frame were read
    std::vector<Message> _messageList; // the level's (data/EN/msgs.txt)
    std::set<std::string> _unknown;    // commands not known yet, reported once
    std::vector<std::string> _reports;
};

} // namespace reluva::phoenixvr
