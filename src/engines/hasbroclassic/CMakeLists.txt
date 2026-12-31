# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Hasbro Classic Games (docs/engines/hasbroclassic/). See the main README
# (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(hasbroclassic
    ACCESSOR hasbroclassicMetaEngine
    SOURCES
        classiccard_files.cpp
        detection.cpp
        hasbroclassic.cpp
        formats/fonts.cpp
        formats/menus.cpp
        formats/pictures.cpp
        formats/sounds.cpp
        formats/texts.cpp
        host/game_process.cpp
        host/leaving.cpp
        host/player.cpp)

# Its reluva-tool commands (reluva-tool help hasbroclassic lists them).
reluva_add_engine_tools(hasbroclassic
    SOURCES
        tools/files.cpp
        tools/play.cpp)

# Its tests (tests/engines/hasbroclassic/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/hasbroclassic)
reluva_add_engine_tests(hasbroclassic
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/leaving.cpp
        ${tests}/unit/menus.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.import unit.leaving unit.menus unit.pictures unit.sounds engine)

# Its engine test with the game's own files (docs/DEVELOPMENT.md, Engine
# tests): RELUVA_CLASSICCARD=<its folder>, and for the import step
# RELUVA_CLASSICCARD_CD=<a copy of its CD, or a folder holding its image>.
reluva_add_gamedata_test(hasbroclassic
    GAME classiccard
    ENV RELUVA_CLASSICCARD
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files import games saving)
