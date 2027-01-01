# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Game++ (docs/engines/gamepp/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(gamepp
    ACCESSOR gameppMetaEngine
    SOURCES
        commands/held.cpp
        commands/landscape.cpp
        commands/models.cpp
        commands/movies.cpp
        commands/music.cpp
        commands/particles.cpp
        commands/pictures.cpp
        commands/radar.cpp
        commands/saved_games.cpp
        commands/session.cpp
        commands/settings.cpp
        commands/shadows.cpp
        commands/sounds.cpp
        commands/trees.cpp
        commands/units.cpp
        commands/values.cpp
        controls.cpp
        detection.cpp
        formats/keyboard.cpp
        formats/maps.cpp
        formats/model.cpp
        formats/rpk.cpp
        formats/script.cpp
        formats/script_listing.cpp
        formats/text.cpp
        game_files.cpp
        gamepp.cpp
        host/game_process.cpp
        host/script_commands.cpp
        import.cpp
        native_game.cpp
        net/link.cpp
        net/net_game.cpp
        pages/picture.cpp
        patch.cpp
        play_page.cpp
        scene/draw.cpp
        scene/paint.cpp
        scene/scene.cpp
        scene/text_layout.cpp
        script/angles.cpp
        script/easing.cpp
        script/machine.cpp
        script/members.cpp
        script/operators.cpp
        script/templates.cpp
        world/emitter.cpp
        world/known_land.cpp
        world/landscapes.cpp
        world/radar.cpp
        world/routes.cpp
        world/shadows.cpp
        world/sound_environment.cpp
        world/unit_motion.cpp
        world/unit_register.cpp
        world/weather.cpp)

# Its data viewer, in reluva-viewer only (docs/engines/gamepp/systems/data-viewer.md).
reluva_add_engine_viewers(gamepp
    ACCESSOR gameppMetaViewer
    SOURCES
        pages/file_pages.cpp
        pages/media_pages.cpp
        pages/view_pages.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help gamepp lists them).
reluva_add_engine_tools(gamepp
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/host.cpp
        tools/media.cpp
        tools/scripts.cpp)

# Its tests (tests/engines/gamepp/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/gamepp)
reluva_add_engine_tests(gamepp
    SOURCES
        ${tests}/unit/commands.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/input.cpp
        ${tests}/unit/landscape.cpp
        ${tests}/unit/machine.cpp
        ${tests}/unit/maps.cpp
        ${tests}/unit/model.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/movies.cpp
        ${tests}/unit/music.cpp
        ${tests}/unit/net_game.cpp
        ${tests}/unit/particles.cpp
        ${tests}/unit/radar.cpp
        ${tests}/unit/rpk.cpp
        ${tests}/unit/saved_games.cpp
        ${tests}/unit/scene.cpp
        ${tests}/unit/script.cpp
        ${tests}/unit/shadows.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/text.cpp
        ${tests}/unit/trees.cpp
        ${tests}/unit/units.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.commands unit.detection unit.host unit.import unit.input unit.landscape unit.machine unit.maps unit.model unit.models
        unit.movies unit.music unit.net_game unit.particles unit.radar unit.rpk unit.saved_games unit.scene unit.script unit.shadows unit.sounds unit.text unit.trees
        unit.units engine)

# Its engine test with the game's own files (tests/engines/gamepp/gamedata.cmake):
# RELUVA_FORCECOMMANDER=<the install's folder> ctest -L gamedata. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(gamepp
    GAME forcecommander
    ENV RELUVA_FORCECOMMANDER
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archives contents media viewer menus players host)
