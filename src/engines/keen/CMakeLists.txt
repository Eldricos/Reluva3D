# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Commander Keen, episodes 1 to 5 (docs/engines/keen/). See the main README
# (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(keen
    ACCESSOR keenMetaEngine
    SOURCES
        detection.cpp
        dos_screen.cpp
        files.cpp
        keen.cpp
        keyboard.cpp
        monitor.cpp
        picture.cpp
        releases.cpp
        rlew.cpp
        galaxy/audio.cpp
        galaxy/canvas.cpp
        galaxy/console.cpp
        galaxy/control_panel.cpp
        galaxy/creatures.cpp
        galaxy/data.cpp
        galaxy/developer_keys.cpp
        galaxy/episode.cpp
        galaxy/episode4/episode.cpp
        galaxy/episode4/fliers.cpp
        galaxy/episode4/jumpers.cpp
        galaxy/episode4/messages.cpp
        galaxy/episode4/overworld.cpp
        galaxy/episode4/swimmers.cpp
        galaxy/episode4/things.cpp
        galaxy/episode4/walkers.cpp
        galaxy/episode4/words.cpp
        galaxy/episode5/episode.cpp
        galaxy/episode5/fliers.cpp
        galaxy/episode5/machines.cpp
        galaxy/episode5/messages.cpp
        galaxy/episode5/overworld.cpp
        galaxy/episode5/shikadi.cpp
        galaxy/episode5/things.cpp
        galaxy/episode5/walkers.cpp
        galaxy/episode5/words.cpp
        galaxy/game.cpp
        galaxy/graphics.cpp
        galaxy/help.cpp
        galaxy/huffman.cpp
        galaxy/keen.cpp
        galaxy/keys.cpp
        galaxy/level.cpp
        galaxy/level_keys.cpp
        galaxy/map_walk.cpp
        galaxy/maps.cpp
        galaxy/movement.cpp
        galaxy/objects.cpp
        galaxy/page.cpp
        galaxy/program.cpp
        galaxy/saves.cpp
        galaxy/scene.cpp
        galaxy/scores.cpp
        galaxy/session.cpp
        galaxy/sprites.cpp
        galaxy/status.cpp
        galaxy/text.cpp
        galaxy/things.cpp
        galaxy/title.cpp
        galaxy/world.cpp
        vorticons/common_keys.cpp
        vorticons/console.cpp
        vorticons/cutscene.cpp
        vorticons/data.cpp
        vorticons/episode.cpp
        vorticons/episode1/ending.cpp
        vorticons/episode1/episode.cpp
        vorticons/episode1/episode_map.cpp
        vorticons/episode1/episode_title.cpp
        vorticons/episode1/episode_world.cpp
        vorticons/episode2/ending.cpp
        vorticons/episode2/episode.cpp
        vorticons/episode2/episode_map.cpp
        vorticons/episode2/episode_title.cpp
        vorticons/episode2/episode_world.cpp
        vorticons/episode3/ending.cpp
        vorticons/episode3/episode.cpp
        vorticons/episode3/episode_creatures.cpp
        vorticons/episode3/episode_map.cpp
        vorticons/episode3/episode_title.cpp
        vorticons/episode3/episode_world.cpp
        vorticons/episode3/mortimer.cpp
        vorticons/game.cpp
        vorticons/game_over.cpp
        vorticons/graphics.cpp
        vorticons/keys.cpp
        vorticons/level.cpp
        vorticons/lzw.cpp
        vorticons/movement.cpp
        vorticons/overworld.cpp
        vorticons/page.cpp
        vorticons/program.cpp
        vorticons/progress.cpp
        vorticons/random.cpp
        vorticons/saves.cpp
        vorticons/scene.cpp
        vorticons/scores.cpp
        vorticons/screen.cpp
        vorticons/sounds.cpp
        vorticons/text.cpp
        vorticons/title.cpp
        vorticons/windows.cpp
        vorticons/world.cpp
        vorticons/world_creatures.cpp
        vorticons/world_keen.cpp
        vorticons/world_shots.cpp
        vorticons/world_tiles.cpp)

# Its data viewer, in reluva-viewer.
reluva_add_engine_viewers(keen
    ACCESSOR keenMetaViewer
    SOURCES
        pages/galaxy_items.cpp
        pages/items.cpp
        pages/viewer.cpp
        pages/vorticons_items.cpp)

# Its reluva-tool commands (reluva-tool help keen lists them).
reluva_add_engine_tools(keen
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/play.cpp
        tools/record.cpp
        tools/record_galaxy.cpp
        tools/record_vorticons.cpp)

# Its tests (tests/engines/keen/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/keen)
reluva_add_engine_tests(keen
    SOURCES
        ${tests}/fake_data.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/episode1.cpp
        ${tests}/unit/episode2.cpp
        ${tests}/unit/episode3.cpp
        ${tests}/unit/episode4.cpp
        ${tests}/unit/episode5.cpp
        ${tests}/unit/galaxy.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/monitor.cpp
        ${tests}/unit/vorticons.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.import unit.vorticons unit.galaxy unit.episode1 unit.episode2 unit.episode3 unit.episode4
        unit.episode5 unit.controls unit.monitor engine)

# Its engine test with the games' own files, a game at a time
# (tests/engines/keen/gamedata.cmake): RELUVA_KEEN1=<a folder with episode 1>
# ctest -L gamedata, and so on to RELUVA_KEEN5. See docs/DEVELOPMENT.md
# (Engine tests).
foreach(episode RANGE 1 5)
    reluva_add_gamedata_test(keen
        NAME keen.keen${episode}
        GAME keen${episode}
        ENV RELUVA_KEEN${episode}
        SCRIPT ${tests}/gamedata.cmake
        STEPS release import damaged data play)
endforeach()
