# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Jedi engine (docs/engines/jedi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(jedi
    ACCESSOR jediMetaEngine
    SOURCES
        detection.cpp
        enlarged.cpp
        game_files.cpp
        jedi.cpp
        formats/agents.cpp
        formats/archives.cpp
        formats/bitmap.cpp
        formats/delta.cpp
        formats/film.cpp
        formats/font.cpp
        formats/level.cpp
        formats/lists.cpp
        formats/model.cpp
        formats/music.cpp
        formats/objects.cpp
        formats/palettes.cpp
        formats/settings.cpp
        formats/sound.cpp
        formats/sprite.cpp
        formats/text.cpp
        game/automap.cpp
        game/cheat_codes.cpp
        game/control_list.cpp
        game/control_sync.cpp
        game/cut_scenes.cpp
        game/extras.cpp
        game/film_player.cpp
        game/film_sounds.cpp
        game/front_end.cpp
        game/in_between.cpp
        game/joystick.cpp
        game/mission_controls.cpp
        game/mission_music.cpp
        game/mission_play.cpp
        game/mission_sounds.cpp
        game/mission_view.cpp
        game/mission_words.cpp
        game/player_files.cpp
        game/scene_music.cpp
        game/sound_levels.cpp
        game/status_display.cpp
        game/text_crawl.cpp
        game/transition.cpp
        menus/agent_menu.cpp
        menus/briefing_menu.cpp
        menus/data_pad.cpp
        menus/menu.cpp
        menus/menu_pad.cpp
        menus/menu_screen.cpp
        menus/mission_menu.cpp
        world/actor.cpp
        world/actors.cpp
        world/blasts.cpp
        world/boba_fett.cpp
        world/cheats.cpp
        world/collision.cpp
        world/dark_troopers.cpp
        world/drifters.cpp
        world/emplacements.cpp
        world/fight_watch.cpp
        world/fixed_math.cpp
        world/flights.cpp
        world/gear.cpp
        world/generator.cpp
        world/items.cpp
        world/kell_dragon.cpp
        world/loner.cpp
        world/loners.cpp
        world/machinery.cpp
        world/machinery_loader.cpp
        world/machinery_moves.cpp
        world/minds.cpp
        world/mission.cpp
        world/mousebot.cpp
        world/player.cpp
        world/polygons.cpp
        world/reach.cpp
        world/renderer.cpp
        world/renderer_flats.cpp
        world/renderer_models.cpp
        world/renderer_objects.cpp
        world/renderer_walls.cpp
        world/scene.cpp
        world/scene_drawer.cpp
        world/scene_loader.cpp
        world/shots.cpp
        world/view.cpp
        world/wall_pieces.cpp
        world/weapon.cpp)

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(jedi
    ACCESSOR jediMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/describe.cpp
        pages/film_pages.cpp
        pages/level_pages.cpp
        pages/model_pages.cpp
        pages/picture_pages.cpp
        pages/sound_pages.cpp
        pages/text_pages.cpp
        pages/view_pages.cpp)

# Its reluva-tool commands (reluva-tool help jedi lists them).
reluva_add_engine_tools(jedi
    SOURCES
        tools/files.cpp
        tools/formats.cpp
        tools/frames.cpp
        tools/menus.cpp
        tools/music.cpp
        tools/pages.cpp
        tools/play.cpp
        tools/scenes.cpp
        tools/shots.cpp)

# Its tests (tests/engines/jedi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/jedi)
reluva_add_engine_tests(jedi
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/bosses.cpp
        ${tests}/unit/cheats.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/cut_scenes.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/extras.cpp
        ${tests}/unit/fighting.cpp
        ${tests}/unit/films.cpp
        ${tests}/unit/machinery.cpp
        ${tests}/unit/menus.cpp
        ${tests}/unit/missions.cpp
        ${tests}/unit/moving.cpp
        ${tests}/unit/music.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/player_files.cpp
        ${tests}/unit/texts.cpp
        ${tests}/unit/world.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.bosses unit.cheats unit.controls unit.cut_scenes unit.detection unit.extras unit.fighting
        unit.films unit.machinery unit.menus unit.missions unit.moving unit.music unit.pictures unit.player_files
        unit.texts unit.world engine)

# Its engine test with the game's own files, a ctest test per step: skipped
# unless RELUVA_DARKFORCES names the game's folder, or the launcher has the
# game (see docs/DEVELOPMENT.md, Engine tests, and
# tests/engines/jedi/gamedata.cmake).
reluva_add_gamedata_test(jedi
    GAME darkforces
    ENV RELUVA_DARKFORCES
    SCRIPT ${tests}/gamedata.cmake
    STEPS release formats scenes menus frames play missions music)
