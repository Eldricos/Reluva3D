// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/battlegammon/game.h"
#include "engines/director/battlegammon/places.h"
#include "engines/director/battlegammon/save.h"
#include "engines/director/player/library.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace reluva::director::battlegammon {

/**
 * Battlegammon's own library, as the movies' scripts call it
 * (docs/engines/director/games/battlegammon/systems/rules.md): a Game, with
 * the pieces' places on the stage and saved games.
 */
class Rules : public ScriptLibrary {
public:
    /**
     * @param saves Where saved games are written; those in `game` can be opened too.
     * @param seed Gives each game the start of its random numbers.
     */
    Rules(std::filesystem::path game, std::filesystem::path saves, std::function<uint32_t()> seed)
        : _folder(std::move(game)), _saves(std::move(saves)), _game(std::move(seed)) {}

    bool call(const std::string &name, std::vector<Value> &arguments, Value &result) override;
    std::string takeNotice() override;

    const Game &game() const { return _game; }
    /** Where a piece on a point stands on the stage, by its place in the pile. */
    Point placeOf(int who, int point, int place) const;

private:
    bool act(const std::string &name, const std::vector<Value> &arguments, Value &result);
    bool tell(const std::string &name, const std::vector<Value> &arguments, Value &result) const;

    void start(const std::vector<Value> &arguments);
    Error load(const std::string &name);
    Error save(const std::string &name) const;
    void readPlacesOfView();
    /** The board's frame in the movie and its file: `2drGothic`. */
    std::string label() const;

    /** Puts a player's piece on the point whose pile it was let go at. */
    void place(int who, int number, const std::string &at);
    int pointAt(int who, Point at) const;
    std::string pieceText(int who, int number) const;
    std::string moveText() const;
    std::string hitText(int number) const;

    std::filesystem::path _folder;
    std::filesystem::path _saves;
    Game _game;
    Table _table;
    Places _places;
    std::string _notice;
};

} // namespace reluva::director::battlegammon
