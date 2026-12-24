# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Starfleet Academy (docs/engines/stacademy/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(stacademy
    ACCESSOR stacademyMetaEngine
    SOURCES
        detection.cpp
        formats/dat.cpp
        formats/definitions.cpp
        formats/fonts.cpp
        formats/masks.cpp
        formats/models.cpp
        formats/palettes.cpp
        formats/scenes.cpp
        formats/scripts.cpp
        formats/sounds.cpp
        formats/strings.cpp
        formats/systems.cpp
        game/controls.cpp
        game/game_files.cpp
        game/object_model.cpp
        game/saves.cpp
        host/command_keys.cpp
        host/game_process.cpp
        host/player.cpp
        host/program_code.cpp
        stacademy.cpp)

# Its reluva-tool commands (reluva-tool help stacademy lists them).
reluva_add_engine_tools(stacademy
    SOURCES
        tools/check.cpp
        tools/data.cpp
        tools/files.cpp
        tools/keys.cpp
        tools/pages.cpp
        tools/run.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(stacademy
    ACCESSOR stacademyMetaViewer
    SOURCES
        pages/film_page.cpp
        pages/object_page.cpp
        pages/pages.cpp
        pages/picture_page.cpp
        pages/sound_page.cpp
        pages/text_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/stacademy/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/stacademy)
reluva_add_engine_tests(stacademy
    SOURCES
        ${tests}/unit/commands.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/saves.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.commands unit.controls unit.detection unit.formats unit.import unit.host unit.saves engine)

# Its engine test with the game's own files (docs/engines/stacademy/TESTING.md).
reluva_add_gamedata_test(stacademy
    GAME stacademy
    ENV RELUVA_STACADEMY
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files viewer run direct3d controls continue missions1 missions2 network)
