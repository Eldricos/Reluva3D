# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LEGO Chess (docs/engines/legochess/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(legochess
    ACCESSOR legochessMetaEngine
    SOURCES
        controls.cpp
        detection.cpp
        host/game_process.cpp
        host/input_queue.cpp
        host/player.cpp
        legochess.cpp
        play_settings.cpp)

# Its reluva-tool commands (reluva-tool help legochess lists them).
reluva_add_engine_tools(legochess
    SOURCES
        tools/files.cpp
        tools/run.cpp)

# Its tests (tests/engines/legochess/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/legochess)
reluva_add_engine_tests(legochess
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/input_queue.cpp
        ${tests}/unit/play_settings.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.import unit.input_queue unit.play_settings engine)

# Its engine test with the game's own files (tests/engines/legochess/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(legochess
    GAME legochess
    ENV RELUVA_LEGOCHESS
    SCRIPT ${tests}/gamedata.cmake
    STEPS release play)
