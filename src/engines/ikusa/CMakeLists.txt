# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Ikusa (docs/engines/ikusa/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(ikusa
    ACCESSOR ikusaMetaEngine
    SOURCES
        ikusa.cpp
        galaxyangel/describe.cpp
        galaxyangel/game_data.cpp
        galaxyangel/release.cpp
        galaxyangel/formats/movie.cpp
        galaxyangel/formats/pak.cpp
        galaxyangel/formats/picture.cpp
        galaxyangel/formats/saved_game.cpp
        galaxyangel/formats/script.cpp
        galaxyangel/formats/table.cpp
        galaxyangel/import.cpp
        galaxyangel/host/controls.cpp
        galaxyangel/host/game_process.cpp
        galaxyangel/host/player.cpp
        galaxyangel/host/resumer.cpp
        galaxyangel/host/screens.cpp)

# Its reluva-tool commands (reluva-tool help ikusa lists them).
reluva_add_engine_tools(ikusa
    SOURCES
        tools/autoplay.cpp
        tools/data.cpp
        tools/files.cpp
        tools/pages.cpp
        tools/run.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(ikusa
    ACCESSOR ikusaMetaViewer
    SOURCES
        pages/pages.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/ikusa/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/ikusa)
reluva_add_engine_tests(ikusa
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/movies.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.controls unit.detection unit.import unit.movies unit.pictures unit.saves
        unit.scripts engine)

# Its engine test with the game's own files (tests/engines/ikusa/gamedata.cmake):
# RELUVA_GALAXYANGEL=<Galaxy Angel's folder> ctest -L gamedata, and for the
# import step RELUVA_GALAXYANGEL_CDS=<a folder holding its four CDs>. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(ikusa
    GAME galaxyangel
    ENV RELUVA_GALAXYANGEL
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files import data films viewer story opening sound screens battle
          saves continue orders endings)
