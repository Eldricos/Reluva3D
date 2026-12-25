// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/game/score_table.h"
#include "engines/paganitzu/ui/scene.h"
#include "engines/paganitzu/ui/title_look.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::paganitzu {

/**
 * A part's title, its menu and the pages from there
 * (docs/engines/paganitzu/systems/title.md). All it's given must outlive it.
 */
class Title {
public:
    enum class Choice { kPlay, kLeave };

    Title(Scene &scene, ScoreTable &scores);

    /** Has the player put their name on the table, if the score is high enough. */
    void enterScore(int score);
    /** Shows the title till the player leaves it for the game or for good; a new score's table first. */
    Choice run();

private:
    enum class Answer { kChosen, kBack, kNothing };
    enum class Window { kMenu, kScores, kMakers };

    void draw();
    /** The five scores, a line each. */
    void writeScores(Painter &onto, Point at, Ink ink);
    void showWindow(Window window);
    void showCgaWindow(Window window);
    Answer choose();
    bool readWindow(Window window, int ticks);
    void moveGleam();
    void moveLetters();
    void cutLetters();
    void about();
    void order();
    void showBesideText();
    bool waitForEnter();
    std::string typeName();

    const TitleLook &_look;
    Scene &_scene;
    ScoreTable &_scores;
    std::vector<Surface> _gleam;   // its steps' pictures
    int _gleamStep = 0;            // the one shown, from 1; Part 1's tenth clears up, and stays
    uint64_t _gleamMovesAt = 0;    // in ticks
    std::vector<int> _letterSteps; // for each of Part 3's letters, the next, from 1; 0 at rest
    int _item = 1;
    bool _scoreIsNew = false;
};

} // namespace reluva::paganitzu
