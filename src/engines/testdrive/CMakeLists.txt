# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Test Drive (docs/engines/testdrive/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(testdrive
    ACCESSOR testdriveMetaEngine
    SOURCES
        testdrive.cpp
        game_data.cpp
        game_files.cpp
        formats/car.cpp
        formats/pictures.cpp
        formats/program.cpp
        formats/program_texts.cpp
        formats/scores.cpp
        formats/tunes.cpp
        game/canvas.cpp
        game/car_pages.cpp
        game/dashboard.cpp
        game/display.cpp
        game/driving.cpp
        game/driving_keys.cpp
        game/driving_screen.cpp
        game/game.cpp
        game/gas_station.cpp
        game/intro.cpp
        game/leaving_car.cpp
        game/moment.cpp
        game/name_entry.cpp
        game/player_driver.cpp
        game/player_input.cpp
        game/road_picture.cpp
        game/road_sight.cpp
        game/score_screens.cpp
        game/shape_finder.cpp
        game/sound.cpp
        game/traffic.cpp
        game/tune_player.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(testdrive
    ACCESSOR testdriveMetaViewer
    SOURCES
        pages/car_page.cpp
        pages/picture_page.cpp
        pages/road_page.cpp
        pages/table_page.cpp
        pages/tune_page.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help testdrive lists them).
reluva_add_engine_tools(testdrive
    SOURCES
        tools/driving.cpp
        tools/files.cpp
        tools/playing.cpp
        tools/screens.cpp
        tools/viewer.cpp)

# Its tests (tests/engines/testdrive/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/testdrive)
reluva_add_engine_tests(testdrive
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/drawing.cpp
        ${tests}/unit/driving.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/input.cpp
        ${tests}/unit/playing.cpp
        ${tests}/unit/program.cpp
        ${tests}/unit/screens.cpp
        ${tests}/unit/sound.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.drawing unit.driving unit.formats unit.input unit.playing unit.program unit.screens unit.sound
        engine)

# Its engine test with the game's own files (docs/engines/testdrive/TESTING.md).
reluva_add_gamedata_test(testdrive
    GAME testdrive
    ENV RELUVA_TESTDRIVE
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files viewer driving playing)
