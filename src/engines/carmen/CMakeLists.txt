# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Carmen Sandiego (docs/engines/carmen/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(carmen
    ACCESSOR carmenMetaEngine
    SOURCES
        audio/adlib.cpp
        audio/sounds.cpp
        audio/tune_player.cpp
        carmen.cpp
        detection.cpp
        formats/agents.cpp
        formats/animation.cpp
        formats/font.cpp
        formats/picture.cpp
        formats/place.cpp
        formats/program.cpp
        formats/resources.cpp
        formats/saved_case.cpp
        formats/sound.cpp
        formats/text.cpp
        game/agency.cpp
        game/animate.cpp
        game/capture_robot.cpp
        game/career.cpp
        game/case.cpp
        game/chronoskimmer.cpp
        game/dashboard.cpp
        game/evidence.cpp
        game/game.cpp
        game/investigation.cpp
        game/lift.cpp
        game/places.cpp
        game/rooms.cpp
        game/roster.cpp
        game/screen.cpp
        game/search.cpp
        game/title.cpp
        game_data.cpp
        render/canvas.cpp
        render/lettering.cpp
        ui/controls.cpp
        ui/window.cpp
        ui/windows.cpp)

# Its data viewer (reluva-viewer).
reluva_add_engine_viewers(carmen
    ACCESSOR carmenMetaViewer
    SOURCES
        pages/pages.cpp
        pages/picture_page.cpp
        pages/place_page.cpp
        pages/sound_page.cpp
        pages/text_page.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help carmen lists them).
reluva_add_engine_tools(carmen
    SOURCES
        tools/career.cpp
        tools/files.cpp
        tools/keys.cpp
        tools/pages.cpp
        tools/play.cpp
        tools/program.cpp
        tools/resources.cpp
        tools/tunes.cpp)

# Its tests (tests/engines/carmen/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/carmen)
reluva_add_engine_tests(carmen
    SOURCES
        ${tests}/unit/agents.cpp
        ${tests}/unit/career.cpp
        ${tests}/unit/cases.cpp
        ${tests}/unit/chronoskimmer.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/drawing.cpp
        ${tests}/unit/pages.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/playing.cpp
        ${tests}/unit/program.cpp
        ${tests}/unit/resources.cpp
        ${tests}/unit/rooms.cpp
        ${tests}/unit/saved_cases.cpp
        ${tests}/unit/screen.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/tunes.cpp
        ${tests}/unit/windows.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.agents unit.career unit.cases unit.chronoskimmer unit.controls unit.detection
        unit.drawing unit.pages unit.pictures unit.playing unit.program
        unit.resources unit.rooms unit.saved_cases unit.screen unit.sounds unit.tunes
        unit.windows
        engine)

# Its engine test with the game's own files (docs/engines/carmen/TESTING.md).
reluva_add_gamedata_test(carmen
    GAME carmentime
    ENV RELUVA_CARMEN
    SCRIPT ${tests}/gamedata.cmake
    STEPS release program resources viewer sound play building case saving career)
