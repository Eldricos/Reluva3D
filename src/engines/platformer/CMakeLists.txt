# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Platformer (docs/engines/platformer/): an engine of Reluva's own for
# side-scrolling platform games and their world maps, with a level editor.
# See docs/ADDING_AN_ENGINE.md.
reluva_add_engine(platformer
    ACCESSOR platformerMetaEngine
    SOURCES
        platformer.cpp
        audio/sound.cpp
        editor/autotile.cpp
        editor/edit_history.cpp
        editor/editor.cpp
        editor/editor_draw.cpp
        editor/editor_pixels.cpp
        editor/editor_texts.cpp
        editor/level_files.cpp
        editor/pixel_edit.cpp
        editor/reach.cpp
        editor/text_edit.cpp
        formats/demo.cpp
        formats/level.cpp
        formats/project.cpp
        formats/save.cpp
        formats/stamp.cpp
        formats/story.cpp
        formats/text_file.cpp
        formats/times.cpp
        formats/tileset.cpp
        formats/words.cpp
        frontend/controls.cpp
        frontend/demo.cpp
        frontend/game.cpp
        game/actors.cpp
        game/objects.cpp
        game/player.cpp
        game/trial.cpp
        game/world.cpp
        game/world_state.cpp
        render/art.cpp
        render/canvas.cpp
        render/effects.cpp
        render/view.cpp
        sample/music.cpp
        sample/sample_game.cpp)

# Its reluva-tool commands (reluva-tool help platformer lists them).
reluva_add_engine_tools(platformer
    SOURCES
        tools/project.cpp)

# Its tests (tests/engines/platformer/), in reluva-tests: the unit tests by
# topic, and the engine test (its record in data/engine-record.txt). See
# docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/platformer)
reluva_add_engine_tests(platformer
    SOURCES
        ${tests}/unit/autotile.cpp
        ${tests}/unit/demo.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/editor.cpp
        ${tests}/unit/editortools.cpp
        ${tests}/unit/effects.cpp
        ${tests}/unit/enemies.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/levelfiles.cpp
        ${tests}/unit/gameplay.cpp
        ${tests}/unit/physics.cpp
        ${tests}/unit/pixels.cpp
        ${tests}/unit/sample.cpp
        ${tests}/unit/state.cpp
        ${tests}/unit/twoplayers.cpp
        ${tests}/unit/view.cpp
        ${tests}/unit/words.cpp
        ${tests}/unit/worldmap.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.autotile unit.demo unit.detection unit.editor unit.editortools unit.effects unit.enemies unit.formats unit.levelfiles unit.gameplay unit.physics unit.pixels unit.sample unit.state unit.twoplayers unit.view unit.words unit.worldmap engine)
