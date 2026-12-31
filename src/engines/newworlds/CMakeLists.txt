# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: New Worlds (docs/engines/newworlds/).
reluva_add_engine(newworlds
    ACCESSOR newWorldsMetaEngine
    SOURCES
        newworlds.cpp
        content.cpp
        translation.cpp
        release_files.cpp
        game_files.cpp
        ui/game_folder.cpp
        game/savestate.cpp
        formats/cat_archive.cpp
        formats/string_table.cpp
        formats/texture.cpp
        formats/geo.cpp
        formats/gmf.cpp
        render/model_textures.cpp
        render/ground_textures.cpp
        formats/mdl.cpp
        formats/arf.cpp
        render/world_view.cpp
        render/world_camera.cpp
        ui/mission.cpp
        ui/mission_play.cpp
        ui/mission_input.cpp
        ui/mission_hud.cpp
        ui/mission_briefing.cpp
        ui/mission_flow.cpp
        ui/mission_audio.cpp
        render/movie_player.cpp
        ui/front_end.cpp
        ui/cursors.cpp
        ui/controls.cpp
        game/briefing.cpp
        game/briefing_data.cpp
        game/mission_script.cpp
        game/mission_scripts.cpp
        ui/game_ui.cpp
        game/colony.cpp
        render/model_render.cpp
        render/star_system.cpp
        game/world.cpp
        game/model_pose.cpp
        game/economy.cpp
        game/start_data.cpp
        game/ai_data.cpp
        game/selection_sets.cpp
        game/ai_sides.cpp
        game/field_work.cpp
        game/research.cpp
        game/script_effects.cpp
        game/fog.cpp
        game/repairs.cpp
        game/ground.cpp
        game/mission_sim.cpp
        game/placement.cpp
        formats/fif.cpp
        formats/levels.cpp
        formats/campaign.cpp
        formats/exe_image.cpp
        formats/x86_calls.cpp
        formats/exe_tables.cpp
        game/planet_data.cpp)

# The mission scripts (game/scripts/, listed in game/scripts/scripts.cmake), built
# into the engine as byte arrays (cmake/EmbedFileTable.cmake).
include(${PROJECT_SOURCE_DIR}/cmake/EmbedFileTable.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/game/scripts/scripts.cmake)
reluva_embed_files(reluva_engine_newworlds mission_scripts_data.cpp
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/game/scripts
    HEADER engines/newworlds/game/embedded_files.h
    NAMESPACE reluva::newworlds
    FILES ${RELUVA_MISSION_SCRIPTS})

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(newworlds
    ACCESSOR newWorldsMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/mission_viewer.cpp
        pages/map_viewer.cpp
        pages/model_viewer.cpp
        pages/texture_viewer.cpp
        pages/sound_viewer.cpp
        pages/string_viewer.cpp
        pages/font_viewer.cpp)

# Its reluva-tool commands (reluva-tool help newworlds lists them).
reluva_add_engine_tools(newworlds
    SOURCES
        tools/archives.cpp
        tools/textures.cpp
        tools/models.cpp
        tools/maps.cpp
        tools/media.cpp
        tools/play.cpp
        tools/game_run.cpp
        tools/exe.cpp
        tools/content.cpp)

# Its tests (tests/engines/newworlds/), in reluva-tests: the unit tests by
# topic, their data built in code, and the engine test, without game files
# (a made-up install played through the engine, recorded in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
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
        ${tests}/unit/robustness.cpp
        ${tests}/unit/content.cpp
        ${tests}/unit/translation.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.formats unit.render unit.front_end unit.scripts unit.economy unit.starts unit.transport
        unit.world unit.ai unit.robustness unit.content unit.translation engine)

# Its engine test with the game's own files (tests/engines/newworlds/gamedata.cmake):
# RELUVA_NEWWORLDS=<the game's folder> ctest -L gamedata. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(newworlds
    GAME newworlds
    ENV RELUVA_NEWWORLDS
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files formats exe play_federation play_klingon play_romulan game content translation
        translation-play)
