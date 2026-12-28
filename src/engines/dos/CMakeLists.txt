# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# DOS (docs/engines/dos/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(dos
    ACCESSOR dosMetaEngine
    SOURCES
        dos.cpp
        host.cpp
        machine_settings.cpp
        draft.cpp
        fable/fable.cpp)

# Its reluva-tool commands (reluva-tool help dos lists them).
reluva_add_engine_tools(dos
    SOURCES
        tools/draft.cpp
        tools/files.cpp
        tools/play.cpp)

# Its tests (tests/engines/dos/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/dos)
reluva_add_engine_tests(dos
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/draft.cpp
        ${tests}/unit/fable.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.draft unit.fable engine)

# Fable's engine test with its own files (docs/engines/dos/games/fable/TESTING.md).
reluva_add_gamedata_test(dos
    NAME dos.fable
    GAME fable
    ENV RELUVA_FABLE
    SCRIPT ${tests}/gamedata-fable.cmake
    STEPS release title new-game keys restore kept)
