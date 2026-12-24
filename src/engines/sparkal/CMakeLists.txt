# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Sparkal engine (docs/engines/sparkal/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(sparkal
    ACCESSOR sparkalMetaEngine
    SOURCES
        controls.cpp
        detection.cpp
        release_files.cpp
        file_chooser.cpp
        formats/font.cpp
        formats/max.cpp
        formats/miff.cpp
        formats/sc2.cpp
        formats/scenario.cpp
        formats/textures.cpp
        formats/tiles.cpp
        host/game_process.cpp
        host/player.cpp
        sparkal.cpp)

# Its data viewer, in reluva-viewer only (docs/DEVELOPMENT.md, The data
# viewer).
reluva_add_engine_viewers(sparkal
    ACCESSOR sparkalMetaViewer
    SOURCES
        pages/bitmap_viewer.cpp
        pages/city_viewer.cpp
        pages/font_viewer.cpp
        pages/mission_viewer.cpp
        pages/model_viewer.cpp
        pages/tile_viewer.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help sparkal lists them). WITH_SDL:
# the host command's GPU work (the Glide stand-in on the GPU) goes through
# the SDL backend, on a device of its own.
reluva_add_engine_tools(sparkal WITH_SDL
    SOURCES
        tools/cities.cpp
        tools/controls.cpp
        tools/files.cpp
        tools/glide_bench.cpp
        tools/host.cpp
        tools/miff.cpp
        tools/fonts.cpp
        tools/models.cpp
        tools/textures.cpp
        tools/tiles.cpp)

# Its tests (tests/engines/sparkal/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/sparkal)
reluva_add_engine_tests(sparkal
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/file_chooser.cpp
        ${tests}/unit/font.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/max.cpp
        ${tests}/unit/miff.cpp
        ${tests}/unit/sc2.cpp
        ${tests}/unit/textures.cpp
        ${tests}/unit/tiles.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.chooser unit.controls unit.detection unit.font unit.host unit.import unit.max unit.miff unit.sc2 unit.textures unit.tiles engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests, and tests/engines/sparkal/gamedata.cmake).
reluva_add_gamedata_test(sparkal
    GAME streets
    ENV RELUVA_STREETS
    SCRIPT ${tests}/gamedata.cmake
    STEPS release cities models textures fonts tiles scenarios start drive career glide opengl controls)
