# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Avoid the Noid (docs/engines/noid/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(noid
    ACCESSOR noidMetaEngine
    SOURCES
        noid.cpp
        game_data.cpp
        formats/packed.cpp
        formats/picture.cpp
        formats/program.cpp
        formats/speaker_sounds.cpp
        game/building.cpp
        game/console.cpp
        game/controls.cpp
        game/fade.cpp
        game/game.cpp
        game/game_sound.cpp
        game/noids.cpp
        game/player.cpp
        game/session.cpp
        game/status_bar.cpp)

# Its reluva-tool commands (reluva-tool help noid lists them).
reluva_add_engine_tools(noid
    SOURCES
        tools/contents.cpp
        tools/files.cpp
        tools/page.cpp
        tools/play.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(noid
    ACCESSOR noidMetaViewer
    SOURCES
        pages/animation_page.cpp
        pages/floor_page.cpp
        pages/pages.cpp
        pages/picture_page.cpp
        pages/sound_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/noid/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/noid)
reluva_add_engine_tests(noid
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/dangers.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/ending.cpp
        ${tests}/unit/game.cpp
        ${tests}/unit/packed.cpp
        ${tests}/unit/pages.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/program.cpp
        ${tests}/unit/screens.cpp
        ${tests}/unit/sound.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.packed unit.pictures unit.program unit.pages unit.game unit.dangers unit.ending
        unit.controls unit.screens unit.sound engine)

# Its engine test with the game's own files (docs/engines/noid/TESTING.md).
reluva_add_gamedata_test(noid
    GAME noid
    ENV RELUVA_NOID
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files contents play)
