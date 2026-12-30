# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# SimAnt (docs/engines/simant/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(simant
    ACCESSOR simantMetaEngine
    SOURCES
        simant.cpp
        content.cpp
        database.cpp
        controls.cpp
        fonts.cpp
        game_folders.cpp
        help.cpp
        host.cpp
        release_files.cpp
        translation.cpp)

# Its reluva-tool commands (reluva-tool help simant lists them).
reluva_add_engine_tools(simant
    SOURCES
        tools/content.cpp
        tools/files.cpp
        tools/play.cpp)

# Its tests (tests/engines/simant/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/simant)
reluva_add_engine_tests(simant
    SOURCES
        ${tests}/unit/content.cpp
        ${tests}/unit/database.cpp
        ${tests}/unit/translation.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/fonts.cpp
        ${tests}/unit/game_folders.cpp
        ${tests}/unit/help.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.content unit.controls unit.database unit.detection unit.fonts unit.game_folders unit.help unit.translation engine)

# Its engine test with the game's own files (docs/engines/simant/TESTING.md).
reluva_add_gamedata_test(simant
    GAME simant
    ENV RELUVA_SIMANT
    SCRIPT ${tests}/gamedata.cmake
    STEPS release quick full tutorial experimental save controls help quit screen-size content translation
          translation-play)
