// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/director/battlegammon/places.h"
#include "engines/director/player/library.h"

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::director::battlegammon {

/**
 * Battlegammon's own library, as the movies' scripts call it
 * (docs/engines/director/games/battlegammon/systems/rules.md). It sets a
 * board up, shows it from each side and opens a saved game; the game itself
 * isn't played yet, so the board stays as it is.
 */
class Rules : public ScriptLibrary {
public:
    /** @param saves Where saved games are, beside the game's own. */
    Rules(std::filesystem::path game, std::filesystem::path saves) : _game(std::move(game)), _saves(std::move(saves)) {}

    bool call(const std::string &name, std::vector<Value> &arguments, Value &result) override;
    std::string takeNotice() override;

private:
    /** Black, or white, as the scripts number them: 0 and 1. */
    struct Player {
        int level = 0; ///< 0 for a person, 1 to 3 for the computer
        int score = 0;
        std::string name;
        /** How many pieces are on each point, as they go over them: 0 is the bar, 25 the pieces borne off. */
        std::array<int, 26> pieces = {};
    };
    struct Piece {
        Point at;
        bool isHome = false;
    };

    void start(const std::vector<Value> &arguments);
    Error load(const std::string &name);
    void putPieces();
    /** The board's frame in the movie and its file: `2drGothic`. */
    std::string label() const;
    std::string pieceText(int who, int number) const;
    void sayNotYet(const std::string &what);

    std::filesystem::path _game;
    std::filesystem::path _saves;
    std::string _board = "Gothic";
    bool _is3D = false;
    bool _homeOnTheRight = true;
    int _turn = 0; ///< whose
    std::array<Player, 2> _players;
    std::array<std::array<Piece, kPieces>, 2> _pieces;
    std::string _notice;
    bool _told = false; ///< that the game isn't played yet
};

} // namespace reluva::director::battlegammon
