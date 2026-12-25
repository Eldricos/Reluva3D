# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Clue: Master Detective (docs/engines/cluemd/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(cluemd
    ACCESSOR cluemdMetaEngine
    SOURCES
        cluemd.cpp
        detection.cpp)

# Its reluva-tool commands (reluva-tool help cluemd lists them).
reluva_add_engine_tools(cluemd
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/cluemd/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/cluemd)
reluva_add_engine_tests(cluemd
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection engine)

# Its engine test with the game's own files (docs/engines/cluemd/TESTING.md).
reluva_add_gamedata_test(cluemd
    GAME cluemd
    ENV RELUVA_CLUEMD
    SCRIPT ${tests}/gamedata.cmake
    STEPS release)
