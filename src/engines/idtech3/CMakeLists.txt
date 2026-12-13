# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The id Tech 3 engine: Star Trek: Voyager - Elite Force
# (docs/engines/idtech3/).
reluva_add_engine(idtech3
    ACCESSOR idTech3MetaEngine
    SOURCES
        cinematic.cpp
        collision.cpp
        patch_collision.cpp
        cvars.cpp
        filesystem.cpp
        games.cpp
        idtech3.cpp
        info_string.cpp
        pure.cpp
        audio/dynamic_music.cpp
        audio/eax.cpp
        audio/sound_system.cpp
        audio/sounds.cpp
        botlib/aas.cpp
        botlib/bot_chat.cpp
        botlib/bot_config.cpp
        botlib/bot_goals.cpp
        botlib/bot_library.cpp
        botlib/bot_move.cpp
        botlib/bot_script.cpp
        botlib/script_calls.cpp
        botlib/bot_weapons.cpp
        botlib/character.cpp
        client/bindings.cpp
        client/cinematic_slots.cpp
        client/joystick_input.cpp
        client/menu_layer.cpp
        client/menu_page.cpp
        client/page.cpp
        client/play_page.cpp
        client/player_input.cpp
        client/scene.cpp
        client/console_drawer.cpp
        client/console_state.cpp
        client/scene_drawer.cpp
        client/server_browser.cpp
        client/server_lists.cpp
        client/session.cpp
        client/sp_play_page.cpp
        client/start_page.cpp
        client/weather_drawing.cpp
        eliteforce/cgame_host.cpp
        eliteforce/demo_recorder.cpp
        eliteforce/game_bots.cpp
        eliteforce/game_host.cpp
        eliteforce/game_info.cpp
        eliteforce/net_client.cpp
        eliteforce/net_fields.cpp
        eliteforce/net_protocol.cpp
        eliteforce/net_server.cpp
        eliteforce/sp_game_host.cpp
        eliteforce/sp_ui_host.cpp
        eliteforce/ui_host.cpp
        formats/bsp.cpp
        formats/eal.cpp
        formats/entities.cpp
        formats/ifr.cpp
        formats/ghoul2.cpp
        formats/lexer.cpp
        formats/marks.cpp
        formats/md3.cpp
        formats/mdr.cpp
        formats/player_animation.cpp
        formats/shader.cpp
        jk2/game_info.cpp
        jk2/cgame_calls.cpp
        jk2/cgame_effects.cpp
        jk2/font_set.cpp
        jk2/game_calls.cpp
        jk2/sp_game_calls.cpp
        jk2/immersion_forces.cpp
        jk2/sp_ghoul2.cpp
        jk2/ghoul2_collision.cpp
        jk2/sp_savegame.cpp
        jk2/menu_defs.cpp
        jk2/sp_menus.cpp
        jk2/ghoul2_instances.cpp
        jk2/net_fields.cpp
        jk2/patched_keys.cpp
        jk2/console_commands.cpp
        jk2/ui_host.cpp
        raven/ambient_sets.cpp
        raven/effect_file.cpp
        raven/effects.cpp
        raven/feel_forces.cpp
        raven/fonts.cpp
        raven/roff.cpp
        raven/savegame.cpp
        raven/strings.cpp
        render/facing_quads.cpp
        render/light_grid.cpp
        render/world_effects.cpp
        render/model_cache.cpp
        render/patch.cpp
        render/shader_cache.cpp
        render/surface_sprites.cpp
        render/world_renderer.cpp
        server/server_world.cpp
        vm/qvm.cpp
        vm/vm_services.cpp
        wire/message.cpp
        wire/huffman.cpp
        wire/netchan.cpp)

# Its data viewer, in reluva-viewer only: the game's pages and the
# developer tools, pages showing what the game's files hold.
reluva_add_engine_viewers(idtech3
    ACCESSOR idTech3MetaViewer
    SOURCES
        pages/file_viewer.cpp
        pages/map_viewer.cpp
        pages/model_viewer.cpp
        pages/text_viewer.cpp
        pages/texture_viewer.cpp
        pages/video_viewer.cpp
        pages/viewer.cpp
        pages/world_viewer.cpp)

# Its reluva-tool commands (reluva-tool lists them).
reluva_add_engine_tools(idtech3
    SOURCES
        tools/game_folder.cpp
        tools/files.cpp
        tools/maps.cpp
        tools/assets.cpp
        tools/qvm.cpp
        tools/holomatch.cpp
        tools/network.cpp
        tools/single_player.cpp
        tools/cinematics.cpp)

# Its tests (tests/engines/idtech3/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files: a small install played
# through, its record compared (data/engine-record.txt). See
# docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/idtech3)
reluva_add_engine_tests(idtech3
    SOURCES
        ${tests}/unit/formats.cpp
        ${tests}/unit/files.cpp
        ${tests}/unit/qvm.cpp
        ${tests}/unit/collision.cpp
        ${tests}/unit/sound.cpp
        ${tests}/unit/input.cpp
        ${tests}/unit/bots.cpp
        ${tests}/unit/network.cpp
        ${tests}/unit/game_code.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.formats unit.files unit.qvm unit.collision unit.sound unit.input unit.bots unit.network
        unit.game-code engine)

# The engine test with Elite Force's own files: skipped unless RELUVA_STVEF
# names the game's folder (ctest -L gamedata). See gamedata.cmake there.
reluva_add_gamedata_test(idtech3
    GAME stvef
    ENV RELUVA_STVEF
    SCRIPT ${tests}/gamedata.cmake
    STEPS release maps shaders models images holomatch menus single_player expansion cinematics)

# The same with Jedi Outcast's: skipped unless RELUVA_JK2 names the game's
# folder. See gamedata-jk2.cmake there.
reluva_add_gamedata_test(idtech3
    GAME jk2
    ENV RELUVA_JK2
    SCRIPT ${tests}/gamedata-jk2.cmake
    STEPS jk2-release jk2-maps jk2-shaders jk2-models jk2-ghoul2 jk2-images jk2-effects jk2-roffs jk2-videos jk2-menus jk2-game jk2-single-player jk2-sp-menus jk2-sp-music jk2-sp-tour
          jk2-sp-artus jk2-sp-yavin jk2-sp-nar-shaddaa jk2-sp-bespin
          jk2-sp-cairn jk2-sp-doom
          jk2-sp-yavin-assault)
