# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Factor 5 (docs/engines/factor5/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(factor5
    ACCESSOR factor5MetaEngine
    SOURCES
        detection.cpp
        factor5.cpp
        game_files.cpp
        formats/bitmap.cpp
        formats/bundle.cpp
        formats/data_archive.cpp
        formats/force_effects.cpp
        formats/landscape.cpp
        formats/level.cpp
        formats/materials.cpp
        formats/model.cpp
        formats/motion.cpp
        formats/picture.cpp
        formats/read.cpp
        formats/recording.cpp
        formats/script.cpp
        formats/song.cpp
        formats/sound.cpp
        formats/text.cpp
        host/flight_controls.cpp
        host/force_library.cpp
        host/game_process.cpp
        host/menu_pointer.cpp
        host/player.cpp
        host/widescreen.cpp
        import.cpp
        picture.cpp
        verify.cpp)

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(factor5
    ACCESSOR factor5MetaViewer
    SOURCES
        pages/viewer.cpp
        pages/model_pages.cpp
        pages/movie_page.cpp
        pages/picture_pages.cpp
        pages/sound_pages.cpp
        pages/text_pages.cpp)

# Its reluva-tool commands (reluva-tool help factor5 lists them).
reluva_add_engine_tools(factor5 WITH_SDL
    SOURCES
        tools/files.cpp
        tools/formats.cpp
        tools/host.cpp
        tools/inputs.cpp
        tools/pages.cpp
        tools/play.cpp)

# Its tests (tests/engines/factor5/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/factor5)
reluva_add_engine_tests(factor5
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/forces.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/picture.cpp
        ${tests}/unit/player.cpp
        ${tests}/unit/widescreen.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.controls unit.detection unit.forces unit.formats unit.host unit.import unit.picture unit.player unit.widescreen
        engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests, and tests/engines/factor5/gamedata.cmake).
reluva_add_gamedata_test(factor5
    GAME rogue
    ENV RELUVA_ROGUE
    SCRIPT ${tests}/gamedata.cmake
    STEPS release formats mission controls)
