# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# StarCraft (docs/engines/starcraft/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(starcraft
    ACCESSOR starcraftMetaEngine
    SOURCES
        folders.cpp
        formats/data_table.cpp
        formats/dialog.cpp
        formats/game_files.cpp
        formats/overlay.cpp
        formats/pictures.cpp
        formats/scenario.cpp
        formats/scripts.cpp
        formats/tileset.cpp
        formats/trigger.cpp
        host/controls.cpp
        host/game_process.cpp
        host/player.cpp
        starcraft.cpp)

# Its reluva-tool commands (reluva-tool help starcraft lists them).
reluva_add_engine_tools(starcraft
    SOURCES
        tools/check.cpp
        tools/data.cpp
        tools/files.cpp
        tools/play.cpp
        tools/stepped_game.cpp)

# Its tests (tests/engines/starcraft/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/starcraft)
reluva_add_engine_tests(starcraft
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/host.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.formats unit.host engine)

# Its engine test with the game's own files
# (tests/engines/starcraft/gamedata.cmake): RELUVA_STARCRAFT=<the game's
# folder> ctest -L gamedata. See docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(starcraft
    GAME starcraft
    ENV RELUVA_STARCRAFT
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files start terran zerg protoss expansion controls network)
