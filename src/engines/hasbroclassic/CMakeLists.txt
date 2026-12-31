# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Hasbro Classic Games (docs/engines/hasbroclassic/). See the main README
# (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(hasbroclassic
    ACCESSOR hasbroclassicMetaEngine
    SOURCES
        hasbroclassic.cpp)

# Its reluva-tool commands (reluva-tool help hasbroclassic lists them).
reluva_add_engine_tools(hasbroclassic
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/hasbroclassic/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/hasbroclassic)
reluva_add_engine_tests(hasbroclassic
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(hasbroclassic
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
