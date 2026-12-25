// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/zero/formats/config.h"
#include "engines/zero/formats/packs.h"
#include "engines/zero/interface/painter.h"
#include "graphics/gfx3d.h"
#include "video/bink.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace reluva::zero {

/**
 * Plays the films behind the menus, and between them, by the names the
 * scripts have for them: which films one is made of, and how it fades into
 * the next, is in the "mcfg" chunks
 * (docs/engines/zero/games/swbf/formats/movies.md).
 */
class FilmPlayer {
public:
    /** They must outlive it. */
    FilmPlayer(gfx::Renderer3D &renderer, audio::Mixer &mixer) : _renderer(renderer), _mixer(mixer) {}
    ~FilmPlayer();
    FilmPlayer(const FilmPlayer &) = delete;
    FilmPlayer &operator=(const FilmPlayer &) = delete;

    /** Learns the names in an "mcfg" chunk. */
    void learn(const ConfigItem &settings);
    /** Takes the films from a file. */
    Error open(const std::filesystem::path &file);
    /** Stops, and lets go of the file. */
    void close();

    /**
     * Plays one name's films over a part of the screen: one of them, or with
     * `again` one after another; then another name's (empty for none).
     */
    void play(const std::string &name, bool again, const std::string &next, const InterfaceRect &rect);
    /** Stops all of it. */
    void stop();
    /** Whether anything plays. */
    bool isPlaying() const { return _film != nullptr; }
    /** Whether one plays or is to; and whether it's the one playing. */
    ///@{
    bool isPlayingOrNext(const std::string &name) const;
    bool isPlayingNow(const std::string &name) const;
    ///@}

    /** A frame, its sound at a loudness from 0 to 1. */
    void update(float seconds, float gain);
    /** Adds what shows to a frame. */
    void draw(InterfacePainter &painter) const;

private:
    struct Part {
        uint32_t film = 0;
        float weight = 1;
        bool forever = false;
    };
    struct Properties {
        float fadeIn = 0;
        float fadeOut = 0;
        bool inOrder = false; // the films one after another, not one at random
        std::vector<Part> parts;
        size_t next = 0;
    };
    struct Film {
        bink::Movie movie;
        gfx::TextureId texture = 0;
        audio::SoundHandle sound = audio::kNoSound;
        std::shared_ptr<audio::SoundStream> stream;
        std::vector<uint8_t> pixels;
        float time = 0;
        int frames = 0; // shown so far
        bool forever = false;
        bool over = false;
    };
    bool start(uint32_t name);
    void release(std::unique_ptr<Film> &film);
    void showNext(Film &film);

    gfx::Renderer3D &_renderer;
    audio::Mixer &_mixer;
    std::map<uint32_t, Properties> _names;
    std::vector<Pack> _packs;
    std::unique_ptr<Film> _film;
    std::unique_ptr<Film> _last; // fading out
    uint32_t _name = 0;
    uint32_t _next = 0;
    bool _again = false;
    InterfaceRect _rect{};
    float _fadeIn = 0;
    float _fadeOut = 0; // the last one's
    float _time = 0;    // since the present one began
    std::mt19937 _random;
};

} // namespace reluva::zero
