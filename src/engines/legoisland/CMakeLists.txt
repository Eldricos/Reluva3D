# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LEGO Island (docs/engines/legoisland/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(legoisland
    ACCESSOR legoislandMetaEngine
    SOURCES
        detection.cpp
        formats/characters.cpp
        formats/dta.cpp
        formats/gph.cpp
        formats/si.cpp
        formats/wdb.cpp
        host/fair_play.cpp
        host/game_process.cpp
        host/island_progress.cpp
        host/play_files.cpp
        host/player.cpp
        host/turning.cpp
        legoisland.cpp
        play_settings.cpp)

# Its data viewer, in reluva-viewer only (docs/DEVELOPMENT.md, The data
# viewer).
reluva_add_engine_viewers(legoisland
    ACCESSOR legoislandMetaViewer
    SOURCES
        pages/dta_viewer.cpp
        pages/scene.cpp
        pages/viewer.cpp
        pages/si_scene_viewer.cpp
        pages/si_viewer.cpp
        pages/wdb_viewer.cpp)

# Its reluva-tool commands (reluva-tool help legoisland lists them).
# WITH_SDL: run -gpu draws on the GPU, through the SDL backend's compute.
reluva_add_engine_tools(legoisland WITH_SDL
    SOURCES
        tools/characters.cpp
        tools/dta.cpp
        tools/files.cpp
        tools/run.cpp
        tools/obj.cpp
        tools/si.cpp
        tools/wdb.cpp)

# Its tests (tests/engines/legoisland/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/legoisland)
reluva_add_engine_tests(legoisland
    SOURCES
        ${tests}/unit/achievements.cpp
        ${tests}/unit/characters.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/dta.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/obj.cpp
        ${tests}/unit/scene.cpp
        ${tests}/unit/si.cpp
        ${tests}/unit/turning.cpp
        ${tests}/unit/wdb.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.achievements unit.characters unit.detection unit.dta unit.import unit.obj unit.scene unit.si
        unit.turning unit.wdb engine)

# Its engine test with the game's own files (tests/engines/legoisland/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(legoisland
    GAME legoisland
    ENV RELUVA_LEGOISLAND
    SCRIPT ${tests}/gamedata.cmake
    STEPS release scripts world animations island turning build elevator players act2 act3 play-files
        progress)
