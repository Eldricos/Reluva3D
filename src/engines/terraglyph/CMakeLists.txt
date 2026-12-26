# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# TerraGlyph (docs/engines/terraglyph/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(terraglyph
    ACCESSOR terraglyphMetaEngine
    SOURCES
        detection.cpp
        formats/art.cpp
        formats/objects.cpp
        formats/sounds.cpp
        formats/strings.cpp
        host/controls.cpp
        host/game_process.cpp
        host/player.cpp
        terraglyph.cpp)

# Its reluva-tool commands (reluva-tool help terraglyph lists them).
reluva_add_engine_tools(terraglyph
    SOURCES
        tools/art.cpp
        tools/files.cpp
        tools/play.cpp
        tools/run.cpp
        tools/sounds.cpp
        tools/text.cpp)

# Its tests (tests/engines/terraglyph/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/terraglyph)
reluva_add_engine_tests(terraglyph
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/player.cpp
        ${tests}/unit/art.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/text.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.art unit.controls unit.detection unit.import unit.player unit.sounds unit.text engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(terraglyph
#     GAME <game id>
#     ENV RELUVA_<GAME>
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
