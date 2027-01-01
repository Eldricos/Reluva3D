# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Torque Game Builder (docs/engines/tgb/). See the main README (Adding an
# engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(tgb
    ACCESSOR tgbMetaEngine
    SOURCES
        tgb.cpp
        cipher.cpp
        controls.cpp
        detection.cpp
        formats/effect.cpp
        formats/font.cpp
        formats/picture.cpp
        formats/room.cpp
        formats/script.cpp
        interface/action_map.cpp
        interface/buttons.cpp
        interface/canvas.cpp
        interface/control.cpp
        interface/fields.cpp
        interface/interface.cpp
        interface/lists.cpp
        interface/markup.cpp
        interface/painter.cpp
        interface/pictures.cpp
        interface/profile.cpp
        interface/resources.cpp
        interface/scroll.cpp
        interface/texts.cpp
        majestymanor/files.cpp
        majestymanor/players.cpp
        program.cpp
        scene/image_map.cpp
        scene/particles.cpp
        scene/placement.cpp
        scene/scene.cpp
        scene/scene_object.cpp
        scene/scene_window.cpp
        script/compiler.cpp
        script/escapes.cpp
        script/files.cpp
        script/functions_files.cpp
        script/functions_numbers.cpp
        script/functions_objects.cpp
        script/functions_program.cpp
        script/functions_text.cpp
        script/machine.cpp
        script/names.cpp
        script/objects.cpp
        script/parser.cpp
        script/tokens.cpp
        script/values.cpp
        sound.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(tgb
    ACCESSOR tgbMetaViewer
    SOURCES
        pages/media_viewer.cpp
        pages/room_viewer.cpp
        pages/script_viewer.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help tgb lists them).
reluva_add_engine_tools(tgb
    SOURCES
        tools/check.cpp
        tools/draw.cpp
        tools/files.cpp
        tools/scripts.cpp)

# Its tests (tests/engines/tgb/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/tgb)
reluva_add_engine_tests(tgb
    SOURCES
        ${tests}/unit/compiler.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/interface.cpp
        ${tests}/unit/machine.cpp
        ${tests}/unit/players.cpp
        ${tests}/unit/scene.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/unit/sound.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.compiler unit.controls unit.detection unit.formats unit.import unit.interface unit.machine
        unit.players unit.scene unit.scripts unit.sound
        engine)

# Its engine test with the game's own files (tests/engines/tgb/gamedata.cmake):
# RELUVA_MAJESTYMANOR=<the game's folder> ctest -L gamedata. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(tgb
    GAME majestymanor
    ENV RELUVA_MAJESTYMANOR
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files uses play room rooms whole resume)
