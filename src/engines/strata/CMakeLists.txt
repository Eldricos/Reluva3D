# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Strata (docs/engines/strata/): an engine of Reluva's own for games in the
# style of the early-90s first-person shooters, with its level editor. See
# the main README (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(strata
    ACCESSOR strataMetaEngine
    SOURCES
        strata.cpp
        project.cpp
        pack.cpp
        app/audio_out.cpp
        app/canvas.cpp
        app/content.cpp
        app/face.cpp
        app/controls.cpp
        app/pads.cpp
        app/game.cpp
        app/game_draw.cpp
        app/menu.cpp
        app/recording.cpp
        app/saves.cpp
        app/view.cpp
        world/level.cpp
        world/specials.cpp
        formats/map_file.cpp
        content/palette.cpp
        content/paint.cpp
        content/music.cpp
        content/sounds.cpp
        content/sprites.cpp
        content/textures.cpp
        render/renderer.cpp
        editor/checks.cpp
        editor/edit_ops.cpp
        editor/editor.cpp
        editor/editor_draw.cpp
        editor/editor_geometry.cpp
        editor/editor_input.cpp
        editor/editor_panel.cpp
        editor/editor_script.cpp
        editor/project_ops.cpp
        editor/script_text.cpp
        editor/shape_ops.cpp
        editor/texture_ops.cpp
        game/things.cpp
        game/world.cpp
        game/world_move.cpp
        game/world_combat.cpp
        game/world_specials.cpp
        game/world_script.cpp
        game/script.cpp
        net/lockstep.cpp
        net/loopback_play.cpp
        net/session.cpp
        starter/demo.cpp)

# Its reluva-tool commands (reluva-tool help strata lists them).
reluva_add_engine_tools(strata
    SOURCES
        tools/commands.cpp)
# Those that draw pictures, run as reluva-tool on the demo (tests/engines/strata/tools.cmake).
if(RELUVA_BUILD_TESTS)
    add_test(NAME strata.tools
        COMMAND ${CMAKE_COMMAND}
            -DTOOL=$<TARGET_FILE:reluva-tool>
            -DOUT=${PROJECT_BINARY_DIR}/strata-tools
            -P ${PROJECT_SOURCE_DIR}/tests/engines/strata/tools.cmake)
    set_tests_properties(strata.tools PROPERTIES LABELS "strata;unit")
endif()

# Its tests (tests/engines/strata/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/strata)
reluva_add_engine_tests(strata
    SOURCES
        ${tests}/unit/breaking.cpp
        ${tests}/unit/checks.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/editor.cpp
        ${tests}/unit/script_text.cpp
        ${tests}/unit/shapes.cpp
        ${tests}/unit/frontend.cpp
        ${tests}/unit/lockstep.cpp
        ${tests}/unit/maps.cpp
        ${tests}/unit/marks.cpp
        ${tests}/unit/moves.cpp
        ${tests}/unit/multiplayer.cpp
        ${tests}/unit/network.cpp
        ${tests}/unit/render.cpp
        ${tests}/unit/recordings.cpp
        ${tests}/unit/robustness.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/unit/specials.cpp
        ${tests}/unit/world.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.breaking unit.checks unit.detection unit.editor unit.frontend unit.lockstep unit.maps unit.marks unit.moves unit.multiplayer unit.network unit.recordings unit.render unit.robustness unit.scripts unit.scripttext unit.shapes unit.specials unit.world engine)
