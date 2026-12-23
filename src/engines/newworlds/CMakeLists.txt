# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: New Worlds (docs/engines/newworlds/).
reluva_add_engine(newworlds
    ACCESSOR newWorldsMetaEngine
    SOURCES
        newworlds.cpp
        game_folder.cpp
        savestate.cpp
        cat_archive.cpp
        string_table.cpp
        texture.cpp
        geo.cpp
        gmf.cpp
        model_textures.cpp
        ground_textures.cpp
        mdl.cpp
        arf.cpp
        map_viewer.cpp
        mission_viewer.cpp
        mission_play.cpp
        mission_input.cpp
        mission_hud.cpp
        mission_briefing.cpp
        mission_flow.cpp
        mission_audio.cpp
        movie_player.cpp
        front_end.cpp
        cursors.cpp
        briefing.cpp
        briefing_data.cpp
        mission_script.cpp
        mission_scripts.cpp
        game_ui.cpp
        colony.cpp
        model_render.cpp
        star_system.cpp
        world.cpp
        model_pose.cpp
        economy.cpp
        start_data.cpp
        ai_data.cpp
        selection_sets.cpp
        ai_sides.cpp
        field_work.cpp
        research.cpp
        script_effects.cpp
        fog.cpp
        repairs.cpp
        ground.cpp
        mission_sim.cpp
        placement.cpp
        fif.cpp
        levels.cpp
        campaign.cpp
        exe_image.cpp
        x86_calls.cpp
        exe_tables.cpp
        planet_data.cpp)

# The mission scripts (scripts/, listed in scripts/scripts.cmake), built
# into the engine as byte arrays (cmake/EmbedFiles.cmake).
include(${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/scripts/scripts.cmake)
reluva_embed_files(reluva_engine_newworlds mission_scripts.inc
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/scripts
    FILES ${RELUVA_MISSION_SCRIPTS})

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(newworlds
    ACCESSOR newWorldsMetaViewer
    SOURCES
        pages/viewer.cpp
        model_viewer.cpp
        texture_viewer.cpp
        sound_viewer.cpp
        string_viewer.cpp
        font_viewer.cpp)

# Its reluva-tool commands (reluva-tool help newworlds lists them).
reluva_add_engine_tools(newworlds
    SOURCES
        tools/archives.cpp
        tools/textures.cpp
        tools/models.cpp
        tools/maps.cpp
        tools/media.cpp
        tools/play.cpp
        tools/exe.cpp)

# Its tests (tests/engines/newworlds/), in reluva-tests: the unit tests by
# topic, their data built in code. See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/newworlds)
reluva_add_engine_tests(newworlds
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/render.cpp
        ${tests}/unit/front_end.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/unit/economy.cpp
        ${tests}/unit/starts.cpp
        ${tests}/unit/transport.cpp
        ${tests}/unit/world.cpp
        ${tests}/unit/ai.cpp
    TOPICS
        unit.archives unit.formats unit.render unit.front_end unit.scripts unit.economy unit.starts unit.transport
        unit.world unit.ai)
