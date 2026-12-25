# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Wheel of Fortune (docs/engines/wof/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(wof
    ACCESSOR wofMetaEngine
    SOURCES
        wof.cpp
        controls.cpp
        game_data.cpp
        output.cpp
        saves.cpp
        formats/champions.cpp
        formats/pictures.cpp
        formats/program.cpp
        formats/puzzles.cpp
        game/answer.cpp
        game/bonus_play.cpp
        game/computer.cpp
        game/flow.cpp
        game/game.cpp
        game/hostess.cpp
        game/new_players.cpp
        game/panels.cpp
        game/round_play.cpp
        game/rules.cpp
        game/screen.cpp
        game/shapes.cpp
        game/solving.cpp
        game/steps.cpp)

# Its reluva-tool commands (reluva-tool help wof lists them).
reluva_add_engine_tools(wof
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/games.cpp
        tools/recording.cpp
        tools/replay.cpp
        tools/screens.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(wof
    ACCESSOR wofMetaViewer
    SOURCES
        pages/champion_page.cpp
        pages/hostess_page.cpp
        pages/puzzle_page.cpp
        pages/round_page.cpp
        pages/tune_page.cpp
        pages/viewer.cpp
        pages/wheel_page.cpp)

# Its tests (tests/engines/wof/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/wof)
reluva_add_engine_tests(wof
    SOURCES
        ${tests}/install.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/game.cpp
        ${tests}/unit/round.cpp
        ${tests}/unit/rules.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/screen.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.formats unit.game unit.round unit.rules unit.saves unit.screen engine)

# Its engine test with the game's own files (docs/engines/wof/TESTING.md).
reluva_add_gamedata_test(wof
    GAME wof
    ENV RELUVA_WOF
    SCRIPT ${tests}/gamedata.cmake
    STEPS release program puzzles pictures tunes games starts turns)
