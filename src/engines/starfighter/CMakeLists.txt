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
        formats/animation.cpp
        formats/block_text.cpp
        formats/class_file.cpp
        formats/geometry.cpp
        formats/mesh.cpp
        formats/model.cpp
        formats/packfile.cpp
        formats/tables.cpp
        game/game_data.cpp
        game/model_set.cpp
        host/control_maps.cpp
        host/controls.cpp
        host/game_process.cpp
        host/picture.cpp
        host/player.cpp
        host/registry.cpp)

# Its data viewer, in reluva-viewer: see docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(starfighter
    ACCESSOR starfighterMetaViewer
    SOURCES
        pages/font_page.cpp
        pages/mission_page.cpp
        pages/model_page.cpp
        pages/movie_page.cpp
        pages/page.cpp
        pages/picture_page.cpp
        pages/sound_page.cpp
        pages/text_pages.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help starfighter lists them).
reluva_add_engine_tools(starfighter
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/host.cpp
        tools/play.cpp)

# Its tests (tests/engines/starfighter/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/starfighter)
reluva_add_engine_tests(starfighter
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/packfile.cpp
        ${tests}/unit/pages.cpp
        ${tests}/unit/picture.cpp
        ${tests}/unit/player.cpp
        ${tests}/unit/texts.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.host unit.import unit.models unit.packfile unit.pages
        unit.picture unit.player unit.texts engine)

# With the game's own files: see docs/engines/starfighter/TESTING.md.
reluva_add_gamedata_test(starfighter
    GAME starfighter
    ENV RELUVA_STARFIGHTER
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files packfiles contents play import)
