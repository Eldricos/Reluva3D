# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# AGI (docs/engines/agi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(agi
    ACCESSOR agiMetaEngine
    SOURCES
        agi.cpp
        controls.cpp
        detection.cpp
        formats/code.cpp
        formats/commands.cpp
        formats/logic.cpp
        formats/objects.cpp
        formats/picture.cpp
        formats/resources.cpp
        formats/save.cpp
        formats/scramble.cpp
        formats/sound.cpp
        formats/view.cpp
        formats/words.cpp
        game/actions.cpp
        game/input.cpp
        game/interpreter.cpp
        game/library.cpp
        game/menus.cpp
        game/motion.cpp
        game/own_texts.cpp
        game/save_folder.cpp
        game/saving.cpp
        game/sound_output.cpp
        game/sound_player.cpp
        game/stage.cpp
        game/typed_words.cpp
        graphics/canvas.cpp
        graphics/screen.cpp
        graphics/text.cpp)

# Its reluva-tool commands (reluva-tool help agi lists them).
reluva_add_engine_tools(agi
    SOURCES
        tools/files.cpp
        tools/play.cpp
        tools/sounds.cpp)

# Its data viewer, in reluva-viewer.
reluva_add_engine_viewers(agi
    ACCESSOR agiMetaViewer
    SOURCES
        pages/picture_page.cpp
        pages/sound_page.cpp
        pages/text_pages.cpp
        pages/view_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/agi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/agi)
reluva_add_engine_tests(agi
    SOURCES
        ${tests}/unit/canvas.cpp
        ${tests}/unit/code.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/input.cpp
        ${tests}/unit/interpreter.cpp
        ${tests}/unit/logic.cpp
        ${tests}/unit/menus.cpp
        ${tests}/unit/picture.cpp
        ${tests}/unit/resources.cpp
        ${tests}/unit/save.cpp
        ${tests}/unit/save_folder.cpp
        ${tests}/unit/saving.cpp
        ${tests}/unit/screen.cpp
        ${tests}/unit/sound.cpp
        ${tests}/unit/sound_player.cpp
        ${tests}/unit/stage.cpp
        ${tests}/unit/text.cpp
        ${tests}/unit/typed_words.cpp
        ${tests}/unit/view.cpp
        ${tests}/unit/words_objects.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.canvas unit.code unit.detection unit.input unit.interpreter unit.logic unit.menus
        unit.picture unit.resources unit.save unit.save_folder unit.saving unit.screen unit.sound unit.sound_player
        unit.stage unit.text unit.typed_words unit.view unit.words_objects engine)

# Its engine test with Mixed-Up Mother Goose's own files (see
# docs/engines/agi/games/mumg/TESTING.md).
reluva_add_gamedata_test(agi
    GAME mumg
    ENV RELUVA_MUMG
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files drawings sounds walk saves whole)
