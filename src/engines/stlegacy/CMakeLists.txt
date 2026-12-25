# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Legacy (docs/engines/stlegacy/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(stlegacy
    ACCESSOR stlegacyMetaEngine
    SOURCES
        detection.cpp
        stlegacy.cpp)

# Its reluva-tool commands (reluva-tool help stlegacy lists them).
reluva_add_engine_tools(stlegacy
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/stlegacy/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/stlegacy)
reluva_add_engine_tests(stlegacy
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.import engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests): what the game is, and what its import copies.
reluva_add_gamedata_test(stlegacy
    GAME stlegacy
    ENV RELUVA_STLEGACY
    SCRIPT ${tests}/gamedata.cmake
    STEPS release import)
