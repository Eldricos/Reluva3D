# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LithTech (docs/engines/lithtech/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(lithtech
    ACCESSOR lithtechMetaEngine
    SOURCES
        detection.cpp
        host/game_process.cpp
        lithtech.cpp)

# Its reluva-tool commands (reluva-tool help lithtech lists them).
# WITH_SDL: run -gpu draws on the GPU, through the SDL backend's compute.
reluva_add_engine_tools(lithtech WITH_SDL
    SOURCES
        tools/files.cpp
        tools/run.cpp)

# Its tests (tests/engines/lithtech/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/lithtech)
reluva_add_engine_tests(lithtech
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.host engine)

# Its engine test with the game's own files (tests/engines/lithtech/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(lithtech
    GAME mj2
    ENV RELUVA_MJ2
    SCRIPT ${tests}/gamedata.cmake
    STEPS release play worlds1 worlds2 worlds3)
