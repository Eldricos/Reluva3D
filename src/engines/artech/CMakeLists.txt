# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Artech (docs/engines/artech/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(artech
    ACCESSOR artechMetaEngine
    SOURCES
        artech.cpp
        detection.cpp
        formats/dat.cpp
        formats/puzzles.cpp
        formats/uap.cpp
        host/controls.cpp
        host/game_process.cpp
        host/player.cpp)

# Its reluva-tool commands (reluva-tool help artech lists them).
reluva_add_engine_tools(artech
    SOURCES
        tools/files.cpp
        tools/run.cpp)

# Its data viewer (the archives' pictures and sounds, the movies, the
# puzzles), in reluva-viewer.
reluva_add_engine_viewers(artech
    ACCESSOR artechMetaViewer
    SOURCES
        pages/viewer.cpp)

# Its tests (tests/engines/artech/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/artech)
reluva_add_engine_tests(artech
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.formats engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests, and the game's TESTING.md).
reluva_add_gamedata_test(artech
    GAME wof2003
    ENV RELUVA_WOF2003
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archives puzzles movies start intro-click intro-key opening options options-game help exit exit-up exit-key scores match ten-thousand computer-ahead computer-solves computer-tie two-people three-people length-short length-extended pause pause-quit pause-no length-four solo solo-quit solo-out place-list place-outdoors place-orient place-adventure place-retro place-europe place-cars place-vegas place-orleans place-winter tournament tournament-list tournament-hurry tournament-lost career exam exam-fail exam-timeout exam-intro)
