# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LithTech (docs/engines/lithtech/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(lithtech
    ACCESSOR lithtechMetaEngine
    SOURCES
        lithtech.cpp
        controls.cpp
        detection.cpp
        formats/config_file.cpp
        formats/font.cpp
        formats/model.cpp
        formats/rez_archive.cpp
        formats/texture.cpp
        formats/world.cpp
        host/game_process.cpp
        host/player.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(lithtech
    ACCESSOR lithtechMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/flat_pages.cpp
        pages/hole_scene.cpp
        pages/solid_pages.cpp)

# Its reluva-tool commands (reluva-tool help lithtech lists them).
reluva_add_engine_tools(lithtech
    SOURCES
        tools/files.cpp
        tools/play.cpp)

# Its tests (tests/engines/lithtech/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/lithtech)
reluva_add_engine_tests(lithtech
    SOURCES
        ${tests}/unit/config_file.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/player.cpp
        ${tests}/unit/rez_archive.cpp
        ${tests}/unit/viewer.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.config_file unit.controls unit.detection unit.formats unit.import unit.player unit.rez_archive
        unit.viewer
        engine)

# Its engine test with the game's own files (tests/engines/lithtech/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(lithtech
    GAME mgm2
    ENV RELUVA_MGM2
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files holes_bronze holes_silver holes_gold holes_bonus holes_special players course)
