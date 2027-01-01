# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Tile Puzzle (docs/engines/tilepuzzle/): an engine of Reluva's own, for
# making and playing tile puzzle games.
reluva_add_engine(tilepuzzle
    ACCESSOR tilepuzzleMetaEngine
    SOURCES
        tilepuzzle.cpp
        audio/music.cpp
        audio/sounds.cpp
        editor/dialogs.cpp
        editor/game_list.cpp
        editor/game_screen.cpp
        editor/editor_screen.cpp
        editor/level_edit.cpp
        editor/pieces.cpp
        editor/pieces_screen.cpp
        editor/story_edit.cpp
        editor/story_editor.cpp
        editor/solution_screen.cpp
        editor/solver_screen.cpp
        editor/tile_edit.cpp
        editor/tile_painter.cpp
        formats/game_files.cpp
        formats/level.cpp
        formats/pack.cpp
        formats/packed_game.cpp
        formats/starter.cpp
        formats/story.cpp
        formats/text_file.cpp
        game/breakage.cpp
        game/check.cpp
        game/medals.cpp
        game/playthrough.cpp
        game/solution.cpp
        game/solver.cpp
        game/tiles.cpp
        game/world.cpp
        render/art.cpp
        render/story_page.cpp
        render/text.cpp
        render/view.cpp
        ui/controls.cpp
        ui/hub_screen.cpp
        ui/map_screen.cpp
        ui/menus.cpp
        ui/pace.cpp
        ui/play_screen.cpp
        ui/progress.cpp
        ui/standing.cpp
        ui/story_screen.cpp
        ui/unfinished.cpp)

# The starter game, built into the engine (cmake/EmbedFileTable.cmake), so that
# the launcher can make a copy of it.
include(${PROJECT_SOURCE_DIR}/cmake/EmbedFileTable.cmake)
file(GLOB_RECURSE starter CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/starter
    ${CMAKE_CURRENT_SOURCE_DIR}/starter/*)
reluva_embed_files(reluva_engine_tilepuzzle starter_data.cpp
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/starter
    HEADER engines/tilepuzzle/formats/embedded_files.h
    NAMESPACE reluva::tilepuzzle
    FILES ${starter})

# Its reluva-tool commands (reluva-tool help tilepuzzle lists them).
reluva_add_engine_tools(tilepuzzle
    SOURCES
        tools/levels.cpp)

# Its tests (tests/engines/tilepuzzle/), in reluva-tests: the unit tests by
# topic, and the engine test (its record in data/engine-record.txt). See
# docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/tilepuzzle)
reluva_add_engine_tests(tilepuzzle
    SOURCES
        ${tests}/unit/audio.cpp
        ${tests}/unit/chapters.cpp
        ${tests}/unit/editing.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/packed_game.cpp
        ${tests}/unit/rules.cpp
        ${tests}/unit/screens.cpp
        ${tests}/unit/solutions.cpp
        ${tests}/unit/stories.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.audio unit.chapters unit.editing unit.formats unit.packed_game unit.rules
        unit.screens unit.solutions unit.stories engine)
