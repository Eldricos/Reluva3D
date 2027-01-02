# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# James Bond 007: Nightfire (docs/engines/nightfire/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(nightfire
    ACCESSOR nightfireMetaEngine
    SOURCES
        formats/assets.cpp
        game_files.cpp
        host/game_host.cpp
        host/gate.cpp
        host/layout.cpp
        host/offline_network.cpp
        host/texture_blocks.cpp
        host/vorbis_file.cpp
        import.cpp
        nightfire.cpp)

# Its reluva-tool commands (reluva-tool help nightfire lists them).
# WITH_SDL: host -draw gpu draws on the GPU, through the SDL backend's compute.
reluva_add_engine_tools(nightfire WITH_SDL
    SOURCES
        tools/archive.cpp
        tools/files.cpp
        tools/host.cpp
        tools/vorbis.cpp)

# Its tests (tests/engines/nightfire/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/nightfire)
reluva_add_engine_tests(nightfire
    SOURCES
        ${tests}/unit/archive.cpp
        ${tests}/unit/blocks.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/gate.cpp
        ${tests}/unit/host.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/music.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archive unit.blocks unit.detection unit.gate unit.host unit.import unit.music engine)

# Its engine test with the game's own files (tests/engines/nightfire/gamedata.cmake):
# RELUVA_NIGHTFIRE=<the game's install> ctest -L gamedata. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(nightfire
    GAME nightfire
    ENV RELUVA_NIGHTFIRE
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archive host level)
