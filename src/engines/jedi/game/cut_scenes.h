// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/midi_player.h"
#include "audio/mixer.h"
#include "common/system.h"
#include "engines/jedi/formats/archives.h"
#include "engines/jedi/formats/lists.h"
#include "engines/jedi/game/film_player.h"
#include "engines/jedi/game/film_sounds.h"
#include "engines/jedi/game/scene_music.h"
#include "engines/jedi/game/transition.h"
#include "engines/jedi/game_files.h"
#include "engines/jedi/menus/menu_pad.h"

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::jedi {

/**
 * Plays the cut scenes of CUTSCENE.LST, one after another, on the screen
 * and through the mixer, as fast as the original
 * (docs/engines/jedi/games/darkforces/systems/cut-scenes.md).
 */
class CutScenes {
public:
    /** The scene the game starts with. */
    static constexpr int kOpening = 10;

    /** Without a mixer there is no sound; without `makeSynth`, the music is the FM synthesizer's. `size` is the system's screen's. */
    CutScenes(System &system, const GameFiles &files, audio::Mixer *mixer, audio::MidiPlayer::MakeSynth makeSynth,
              const ScreenSize &size = {});
    ~CutScenes();
    CutScenes(const CutScenes &) = delete;
    CutScenes &operator=(const CutScenes &) = delete;

    /** Reads the lists of scenes and of their music. */
    Error open();
    /** How loud the player wants them, up to audio::kImuseMaxVolume, which it is without this. */
    void setVolumes(int sounds, int music);
    /** Lets a controller go on to the next scene and past them all, by the launcher's settings for the game. */
    void setBindings(const std::map<std::string, std::string> &bindings) { _pad = MenuPad(bindings); }
    /** Plays a scene and those that follow it. False if the player leaves the game. */
    bool play(int first);

    /** What plays their music, for other music while no scene plays. */
    audio::ImusePlayer &musicPlayer() { return *_player; }
    /** The list's scenes. */
    const std::vector<CutScene> &scenes() const { return _scenes; }
    /** The number of the one playing. */
    int current() const { return _current; }

private:
    // What the player asked for while a scene played.
    enum class Wish { kNone, kNext, kSkip, kLeave };

    bool playScene(const CutScene &scene);
    Error openFilm(const CutScene &scene, FilmPlayer &film);
    void waitForFrame(int ticks);
    void show(const FilmPlayer &film);
    void present();
    void waitUntil(double millis);
    void poll();
    void obey(const Event &event);
    double now() const { return double(_system.getMillis() - _started); }

    System &_system;
    const GameFiles &_files;
    audio::Mixer *_mixer;
    std::shared_ptr<audio::ImusePlayer> _player;
    audio::SoundHandle _playerHandle = audio::kNoSound;
    SceneMusic _music;
    MenuPad _pad;
    FilmSounds _sounds;
    int _musicVolume = audio::kImuseMaxVolume;
    std::vector<CutScene> _scenes;
    LfdArchive _moreSounds; // the sounds several films have
    ScreenSize _size;
    Screen _screen;
    Surface _surface; // what the system was last given
    int _current = 0;
    uint64_t _started = 0;
    double _heard = 0;      // when the sounds were last told the time, in milliseconds
    int64_t _lastFrame = 0; // when the last frame was due, in ticks of the original's timer
    Wish _wish = Wish::kNone;
};

} // namespace reluva::jedi
