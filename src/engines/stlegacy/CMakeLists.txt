# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Legacy (docs/engines/stlegacy/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(stlegacy
    ACCESSOR stlegacyMetaEngine
    SOURCES
        detection.cpp
        formats/c_header.cpp
        formats/c_tokens.cpp
        formats/config.cpp
        formats/database.cpp
        formats/key_map.cpp
        formats/m3d.cpp
        formats/odf.cpp
        formats/pak.cpp
        formats/sol.cpp
        formats/sprite_table.cpp
        game/commands.cpp
        game/game.cpp
        game/game_view.cpp
        game/mission_host.cpp
        game/ai.cpp
        game/camera.cpp
        game/combat.cpp
        game/flight.cpp
        game/world.cpp
        game_files.cpp
        host/game_process.cpp
        host/interface_trace.cpp
        host/start_probe.cpp
        missions/fake_game.cpp
        missions/interface_trace.cpp
        missions/mission_probe.cpp
        missions/script_interface.cpp
        patches.cpp
        release_files.cpp
        render/effects.cpp
        render/lights.cpp
        render/map_gpu.cpp
        render/model_gpu.cpp
        render/post.cpp
        render/programs.cpp
        render/shadow.cpp
        render/textures.cpp
        stlegacy.cpp)

# Every file of each release, for Verify Game Files, built into the engine
# (cmake/EmbedFileTable.cmake). reluva-tool stlegacy release-files makes it.
include(${PROJECT_SOURCE_DIR}/cmake/EmbedFileTable.cmake)
reluva_embed_files(reluva_engine_stlegacy release_files_data.cpp
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/data
    HEADER engines/stlegacy/embedded_files.h
    NAMESPACE reluva::stlegacy
    FILES release-files.txt)

# Its data viewer, for reluva-viewer only: reluva, which players get,
# doesn't link it. See docs/DEVELOPMENT.md (The data viewer).
reluva_add_engine_viewers(stlegacy
    ACCESSOR stlegacyMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/model_pages.cpp
        pages/movie_pages.cpp
        pages/picture_pages.cpp
        pages/sound_pages.cpp
        pages/text_pages.cpp)

# Its reluva-tool commands (reluva-tool help stlegacy lists them).
reluva_add_engine_tools(stlegacy
    WITH_SDL
    SOURCES
        tools/assets.cpp
        tools/data.cpp
        tools/effects.cpp
        tools/files.cpp
        tools/mission.cpp
        tools/pages.cpp
        tools/play.cpp
        tools/start.cpp)

# Its tests (tests/engines/stlegacy/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/stlegacy)
reluva_add_engine_tests(stlegacy
    SOURCES
        ${tests}/unit/ai.cpp
        ${tests}/unit/assets.cpp
        ${tests}/unit/combat.cpp
        ${tests}/unit/data.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/commands.cpp
        ${tests}/unit/game.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/missions.cpp
        ${tests}/unit/effects.cpp
        ${tests}/unit/render.cpp
        ${tests}/unit/start.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.ai unit.assets unit.combat unit.commands unit.data unit.detection unit.effects unit.game unit.import unit.missions unit.render unit.start engine)

# Its engine test with the game's own files (see docs/DEVELOPMENT.md,
# Engine tests): what the game is, what its import copies, how far its
# program's start gets, how far a script plays it, what the readers make of
# its text-like data and of its sprite tables, maps and models, what the
# data viewer's pages show of every file, how its effects match Reluva's
# table of them and draw its models on the GPU, how the missions' DLLs run
# against the game's objects made up, and how far the native game plays
# the campaign's first mission.
reluva_add_gamedata_test(stlegacy
    GAME stlegacy
    ENV RELUVA_STLEGACY
    SCRIPT ${tests}/gamedata.cmake
    STEPS release import start run skirmish data assets viewer effects gpu missions native trace)

# Import Game from the DVD, its files against the install's (disc.cmake).
reluva_add_gamedata_test(stlegacy
    NAME stlegacy-disc
    GAME stlegacy
    ENV RELUVA_STLEGACY_DISC
    SCRIPT ${tests}/disc.cmake
    STEPS import)

# The official patches read, and applied to 1.0's install and DVD as they're
# imported, against the patched releases' records (patches.cmake).
reluva_add_gamedata_test(stlegacy
    NAME stlegacy-patches
    GAME stlegacy
    ENV RELUVA_STLEGACY_PATCHES
    SCRIPT ${tests}/patches.cmake
    STEPS read install dvd)
