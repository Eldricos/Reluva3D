# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Torque Game Builder (docs/engines/tgb/). See the main README (Adding an
# engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(tgb
    ACCESSOR tgbMetaEngine
    SOURCES
        tgb.cpp
        detection.cpp
        majestymanor/files.cpp)

# Its reluva-tool commands (reluva-tool help tgb lists them).
reluva_add_engine_tools(tgb
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/tgb/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/tgb)
reluva_add_engine_tests(tgb
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.import engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(tgb
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
