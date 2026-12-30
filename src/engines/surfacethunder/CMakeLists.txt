# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Battleship: Surface Thunder (docs/engines/surfacethunder/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(surfacethunder
    ACCESSOR surfacethunderMetaEngine
    SOURCES
        surfacethunder.cpp
        detection.cpp
        formats/mgf.cpp
        formats/map.cpp
        formats/model.cpp
        formats/picture.cpp
        formats/script.cpp
        formats/sound.cpp
        formats/sprite.cpp
        formats/text.cpp
        host/game_process.cpp
        host/player.cpp)

# Its reluva-tool commands (reluva-tool help surfacethunder lists them).
reluva_add_engine_tools(surfacethunder
    SOURCES
        tools/decode.cpp
        tools/files.cpp
        tools/mgf.cpp
        tools/pages.cpp
        tools/run.cpp)

# Its data viewer (src/engines/surfacethunder/pages/), in reluva-viewer and
# reluva-tool, never in the game's own build.
reluva_add_engine_viewers(surfacethunder
    ACCESSOR surfacethunderMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/map_page.cpp
        pages/model_page.cpp
        pages/movie_page.cpp
        pages/picture_page.cpp
        pages/script_page.cpp
        pages/sound_page.cpp
        pages/text_page.cpp)

# Its tests (tests/engines/surfacethunder/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/surfacethunder)
reluva_add_engine_tests(surfacethunder
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/mgf.cpp
        ${tests}/unit/map.cpp
        ${tests}/unit/model.cpp
        ${tests}/unit/picture.cpp
        ${tests}/unit/script.cpp
        ${tests}/unit/sound.cpp
        ${tests}/unit/sprite.cpp
        ${tests}/unit/text.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.map unit.mgf unit.model unit.picture unit.script unit.sound unit.sprite unit.text engine)

# Its engine test with the game's own files (tests/engines/surfacethunder/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(surfacethunder
    GAME surfacethunder
    ENV RELUVA_SURFACETHUNDER
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archives readers menus software classic hotseat arcade arcade2 arcade3 arcade4 arcade5 arcade6 arcade7 arcade8 arcade9 arcade10 arcade11 arcade12 arcade13 arcade14 arcade15 arcade16 arcade17 arcade18 arcade19 arcade20 arcadeall arcadelost network)
# The network step's host takes DirectPlay's port on this machine.
if(TEST surfacethunder.gamedata.network)
    set_tests_properties(surfacethunder.gamedata.network PROPERTIES RESOURCE_LOCK directplay-port)
endif()
