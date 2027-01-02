# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Windows (docs/engines/windows/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(windows
    ACCESSOR windowsMetaEngine
    SOURCES
        windows.cpp
        records.cpp
        host.cpp
        draft.cpp)

# Its reluva-tool commands (reluva-tool help windows lists them).
reluva_add_engine_tools(windows
    SOURCES
        tools/draft.cpp
        tools/files.cpp
        tools/run.cpp)

# Its tests (tests/engines/windows/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/windows)
reluva_add_engine_tests(windows
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/draft.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.host unit.draft engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(windows
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
