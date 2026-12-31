# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# X-Wing (docs/engines/xwing/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(xwing
    ACCESSOR xwingMetaEngine
    SOURCES
        detection.cpp
        formats/fonts.cpp
        formats/mission.cpp
        formats/mission_words.cpp
        formats/model.cpp
        formats/music.cpp
        formats/pictures.cpp
        formats/pilot.cpp
        formats/rows.cpp
        formats/text.cpp
        game_files.cpp
        host/flight_controls.cpp
        host/flight_stick.cpp
        host/game_process.cpp
        host/player.cpp
        import.cpp
        verify.cpp
        xwing.cpp)

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(xwing
    ACCESSOR xwingMetaViewer
    SOURCES
        pages/model_pages.cpp
        pages/picture_pages.cpp
        pages/sound_pages.cpp
        pages/text_pages.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help xwing lists them).
reluva_add_engine_tools(xwing WITH_SDL
    SOURCES
        tools/files.cpp
        tools/formats.cpp
        tools/host.cpp
        tools/pages.cpp
        tools/pilot.cpp
        tools/play.cpp
        tools/script.cpp)

# Its tests (tests/engines/xwing/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/xwing)
reluva_add_engine_tests(xwing
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/flight_controls.cpp
        ${tests}/unit/flight_stick.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/missions.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/pilot.cpp
        ${tests}/unit/widescreen.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.flight_controls unit.flight_stick unit.formats unit.import unit.missions unit.models
        unit.pilot unit.widescreen engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests, and tests/engines/xwing/gamedata.cmake).
reluva_add_gamedata_test(xwing
    GAME xwa
    ENV RELUVA_XWA
    SCRIPT ${tests}/gamedata.cmake
    STEPS release formats movies mission campaign skirmish)
