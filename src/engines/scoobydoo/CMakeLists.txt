# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Scooby-Doo (docs/engines/scoobydoo/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(scoobydoo
    ACCESSOR scoobydooMetaEngine
    SOURCES
        scoobydoo.cpp
        detection.cpp
        formats/mmfw.cpp
        formats/pictures.cpp
        formats/scenes.cpp
        formats/scripts.cpp
        formats/epac.cpp
        formats/films.cpp
        formats/sounds.cpp
        game/animation_player.cpp
        game/scene_player.cpp
        host/game_process.cpp
        host/player.cpp)

# Its reluva-tool commands (reluva-tool help scoobydoo lists them).
reluva_add_engine_tools(scoobydoo
    SOURCES
        tools/files.cpp
        tools/films.cpp
        tools/mmfw.cpp
        tools/pictures.cpp
        tools/play.cpp
        tools/run.cpp
        tools/sounds.cpp)

# Its tests (tests/engines/scoobydoo/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/scoobydoo)
reluva_add_engine_tests(scoobydoo
    SOURCES
        ${tests}/unit/animation.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/epac.cpp
        ${tests}/unit/films.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/mmfw.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.animation unit.detection unit.epac unit.films unit.import unit.mmfw unit.pictures unit.scripts engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(scoobydoo
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
