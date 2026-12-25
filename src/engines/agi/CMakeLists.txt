# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# AGI (docs/engines/agi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(agi
    ACCESSOR agiMetaEngine
    SOURCES
        agi.cpp
        detection.cpp
        formats/logic.cpp
        formats/resources.cpp)

# Its reluva-tool commands (reluva-tool help agi lists them).
reluva_add_engine_tools(agi
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/agi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/agi)
reluva_add_engine_tests(agi
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/logic.cpp
        ${tests}/unit/resources.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.logic unit.resources engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(agi
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
