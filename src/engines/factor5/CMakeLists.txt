# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Factor 5 (docs/engines/factor5/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(factor5
    ACCESSOR factor5MetaEngine
    SOURCES
        detection.cpp
        factor5.cpp
        host/game_process.cpp
        host/menu_pointer.cpp
        host/player.cpp
        import.cpp
        verify.cpp)

# Its reluva-tool commands (reluva-tool help factor5 lists them).
reluva_add_engine_tools(factor5
    SOURCES
        tools/files.cpp
        tools/host.cpp
        tools/inputs.cpp
        tools/play.cpp)

# Its tests (tests/engines/factor5/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/factor5)
reluva_add_engine_tests(factor5
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/player.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.host unit.import unit.player engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(factor5
#     GAME rogue
#     ENV RELUVA_ROGUE
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
