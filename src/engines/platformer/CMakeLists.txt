# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Platformer (docs/engines/platformer/): an engine of Reluva's own for
# side-scrolling platform games and their world maps, with a level editor.
# See docs/ADDING_AN_ENGINE.md.

# The level editor: a Reluva built without it releases a game with no way
# into an editor (docs/engines/platformer/systems/making-a-game.md).
option(RELUVA_PLATFORMER_EDITOR "Build in the Platformer engine's level editor" ON)
set(editor "")
if(RELUVA_PLATFORMER_EDITOR)
    set(editor
        editor/autotile.cpp
        editor/edit_history.cpp
        editor/editor.cpp
        editor/editor_draw.cpp
        editor/editor_pixels.cpp
        editor/editor_texts.cpp
        editor/level_files.cpp
        editor/pixel_edit.cpp
        editor/reach.cpp
        editor/text_edit.cpp)
endif()
reluva_add_engine(platformer
    ACCESSOR platformerMetaEngine
    SOURCES
        platformer.cpp
        audio/sound.cpp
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
        game/boxes.cpp
        game/climbing.cpp
        game/events.cpp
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
        sample/sample_game.cpp
        ${editor})
# PUBLIC, for the tests, which leave out the editor's (frontend/editor_built.h).
target_compile_definitions(reluva_engine_platformer
    PUBLIC RELUVA_PLATFORMER_EDITOR=$<BOOL:${RELUVA_PLATFORMER_EDITOR}>)

# Its reluva-tool commands (reluva-tool help platformer lists them).
reluva_add_engine_tools(platformer
    SOURCES
        tools/project.cpp)

# Its tests (tests/engines/platformer/), in reluva-tests: the unit tests by
# topic, and the engine test (its record in data/engine-record.txt). See
# docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/platformer)
# The suites of the editor alone, built only with it; the files shared
# with the game leave out their editor's cases (#if RELUVA_PLATFORMER_EDITOR).
set(editor_tests "")
set(editor_topics "")
if(RELUVA_PLATFORMER_EDITOR)
    set(editor_tests
        ${tests}/unit/autotile.cpp
        ${tests}/unit/editor.cpp
        ${tests}/unit/editortools.cpp
        ${tests}/unit/levelfiles.cpp
        ${tests}/unit/pixels.cpp)
    set(editor_topics unit.autotile unit.editor unit.editortools unit.levelfiles unit.pixels)
endif()
reluva_add_engine_tests(platformer
    SOURCES
        ${editor_tests}
        ${tests}/unit/abilities.cpp
        ${tests}/unit/bosses.cpp
        ${tests}/unit/demo.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/effects.cpp
        ${tests}/unit/enemies.cpp
        ${tests}/unit/episodes.cpp
        ${tests}/unit/climbing.cpp
        ${tests}/unit/events.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/gameplay.cpp
        ${tests}/unit/health.cpp
        ${tests}/unit/items.cpp
        ${tests}/unit/lights.cpp
        ${tests}/unit/objectives.cpp
        ${tests}/unit/physics.cpp
        ${tests}/unit/powers.cpp
        ${tests}/unit/sample.cpp
        ${tests}/unit/secrets.cpp
        ${tests}/unit/state.cpp
        ${tests}/unit/teleport.cpp
        ${tests}/unit/twoplayers.cpp
        ${tests}/unit/wanderers.cpp
        ${tests}/unit/view.cpp
        ${tests}/unit/words.cpp
        ${tests}/unit/worldmap.cpp
        ${tests}/engine.cpp
    TOPICS
        ${editor_topics} unit.abilities unit.bosses unit.climbing unit.demo unit.detection unit.effects unit.enemies unit.episodes unit.events unit.formats unit.gameplay unit.health unit.items unit.lights unit.objectives unit.physics
        unit.powers unit.sample unit.secrets unit.state unit.teleport unit.twoplayers unit.wanderers unit.view unit.words unit.worldmap engine)
