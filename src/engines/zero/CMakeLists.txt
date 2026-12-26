# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Zero (docs/engines/zero/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(zero
    ACCESSOR zeroMetaEngine
    SOURCES
        battle/battle.cpp
        battle/battlefield.cpp
        battle/classes.cpp
        battle/collision_world.cpp
        battle/computer_riders.cpp
        battle/computer_soldiers.cpp
        battle/conquest.cpp
        battle/engagement.cpp
        battle/fixtures.cpp
        battle/navigator.cpp
        battle/riding.cpp
        battle/settings.cpp
        battle/shots.cpp
        battle/soldier.cpp
        battle/soldier_camera.cpp
        battle/statistics.cpp
        battle/vehicle.cpp
        battle/vehicle_class.cpp
        battle/weapon.cpp
        formats/air.cpp
        formats/animations.cpp
        formats/catalog.cpp
        formats/collision.cpp
        formats/config.cpp
        formats/effects.cpp
        formats/foley.cpp
        formats/foliage.cpp
        formats/models.cpp
        formats/packs.cpp
        formats/property_names.cpp
        formats/routes.cpp
        formats/sky.cpp
        formats/water.cpp
        formats/terrain.cpp
        formats/texts.cpp
        formats/textures.cpp
        formats/ucfb.cpp
        formats/worlds.cpp
        interface/functions.cpp
        interface/objects.cpp
        interface/painter.cpp
        interface/screens.cpp
        media/battle_sounds.cpp
        media/film_player.cpp
        media/music_player.cpp
        media/sound_player.cpp
        media/sound_settings.cpp
        media/sound_space.cpp
        net/beats.cpp
        net/link.cpp
        net/session.cpp
        net/shared_battle.cpp
        render/assets.cpp
        render/battle_scene.cpp
        render/battle_sprites.cpp
        render/map_air.cpp
        render/map_scene.cpp
        render/particles.cpp
        render/plant_patch.cpp
        render/shield_drawer.cpp
        render/soldier_animator.cpp
        render/sprite_batch.cpp
        render/vehicle_scene.cpp
        script/host.cpp
        swbf/battle_game.cpp
        swbf/battle_hud.cpp
        swbf/battle_map.cpp
        swbf/battle_voices.cpp
        swbf/detection.cpp
        swbf/files.cpp
        swbf/game.cpp
        swbf/loading.cpp
        swbf/map_sounds.cpp
        swbf/mission_script.cpp
        swbf/network.cpp
        swbf/player_controls.cpp
        swbf/post_holograms.cpp
        swbf/profile.cpp
        swbf/shell.cpp
        swbf/shell_battle.cpp
        swbf/shell_controls.cpp
        swbf/shell_media.cpp
        swbf/shell_missions.cpp
        swbf/shell_network.cpp
        swbf/shell_options.cpp
        swbf/shell_saves.cpp
        swbf/shell_text.cpp
        swbf/spawn_screen.cpp
        zero.cpp)
target_link_libraries(reluva_engine_zero PRIVATE reluva_lua)

# Its reluva-tool commands (reluva-tool help zero lists them).
reluva_add_engine_tools(zero
    SOURCES
        tools/assets.cpp
        tools/battle.cpp
        tools/blind_player.cpp
        tools/chunks.cpp
        tools/drive.cpp
        tools/fight.cpp
        tools/files.cpp
        tools/media.cpp
        tools/menu_walk.cpp
        tools/menus.cpp
        tools/play.cpp
        tools/scripts.cpp
        tools/sounds.cpp
        tools/together.cpp)

# Its data viewer, in reluva-viewer.
reluva_add_engine_viewers(zero
    ACCESSOR zeroMetaViewer
    SOURCES
        pages/battle_page.cpp
        pages/flat_pages.cpp
        pages/map_page.cpp
        pages/model_page.cpp
        pages/sound_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/zero/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/zero)
reluva_add_engine_tests(zero
    SOURCES
        ${tests}/unit/battle.cpp
        ${tests}/unit/catalog.cpp
        ${tests}/unit/collision.cpp
        ${tests}/unit/computers.cpp
        ${tests}/unit/conquest.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/effects.cpp
        ${tests}/unit/hud.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/interface.cpp
        ${tests}/unit/maps.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/names.cpp
        ${tests}/unit/network.cpp
        ${tests}/unit/packs.cpp
        ${tests}/unit/script.cpp
        ${tests}/unit/shell.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/textures.cpp
        ${tests}/unit/ucfb.cpp
        ${tests}/unit/vehicles.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.battle unit.catalog unit.collision unit.computers unit.conquest unit.controls
        unit.detection unit.effects unit.hud unit.import unit.interface unit.maps unit.models unit.names unit.network unit.packs
        unit.script unit.shell unit.sounds unit.textures unit.ucfb unit.vehicles engine)

# Its test with the game's own files (tests/engines/zero/gamedata.cmake):
# RELUVA_SWBF=<the game's folder> ctest -L gamedata. See docs/DEVELOPMENT.md
# (Engine tests).
reluva_add_gamedata_test(zero
    GAME swbf
    ENV RELUVA_SWBF
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files open sounds fight drive scripts won lost menus import
        campaign-cw campaign-gcw conquest-won conquest-lost together-battle together-people
        battles-bes battles-end battles-geo battles-hot battles-kam battles-kas battles-nab battles-rhn battles-tat
        battles-yav)
