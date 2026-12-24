# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Wars: Starfighter (docs/engines/starfighter/). See the main README
# (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(starfighter
    ACCESSOR starfighterMetaEngine
    SOURCES
        starfighter.cpp
        detection.cpp
        release_files.cpp
        formats/packfile.cpp
        host/game_process.cpp
        host/player.cpp
        host/registry.cpp)

# Its reluva-tool commands (reluva-tool help starfighter lists them).
reluva_add_engine_tools(starfighter
    SOURCES
        tools/files.cpp
        tools/host.cpp)

# Its tests (tests/engines/starfighter/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/starfighter)
reluva_add_engine_tests(starfighter
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/packfile.cpp
        ${tests}/unit/player.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.host unit.import unit.packfile unit.player engine)

# With the game's own files: see docs/engines/starfighter/TESTING.md.
reluva_add_gamedata_test(starfighter
    GAME starfighter
    ENV RELUVA_STARFIGHTER
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files packfiles import)
