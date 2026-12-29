# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Phoenix VR (docs/engines/phoenixvr/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(phoenixvr
    ACCESSOR phoenixvrMetaEngine
    SOURCES
        content.cpp
        controls.cpp
        detection.cpp
        formats/hotspots.cpp
        formats/save.cpp
        formats/script.cpp
        formats/text.cpp
        formats/vr.cpp
        game/folder.cpp
        game/game.cpp
        game/griddlers.cpp
        game/interpreter.cpp
        game/inventory.cpp
        game/items.cpp
        game/letterboard.cpp
        game/look.cpp
        game/messages.cpp
        game/movie.cpp
        game/notebook.cpp
        game/panels.cpp
        game/pointers.cpp
        game/puzzles.cpp
        game/sounds.cpp
        game/sprites.cpp
        game/timers.cpp
        phoenixvr.cpp
        release_files.cpp
        render/colour.cpp
        render/panorama.cpp
        translation.cpp)

# Its data viewer (reluva-viewer's, never the game's).
reluva_add_engine_viewers(phoenixvr
    ACCESSOR phoenixvrMetaViewer
    SOURCES
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help phoenixvr lists them).
reluva_add_engine_tools(phoenixvr
    SOURCES
        tools/assets.cpp
        tools/content.cpp
        tools/files.cpp
        tools/movies.cpp
        tools/original.cpp
        tools/play.cpp
        tools/scripts.cpp
        tools/vr.cpp)

# Its tests (tests/engines/phoenixvr/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/phoenixvr)
reluva_add_engine_tests(phoenixvr
    SOURCES
        ${tests}/unit/colour.cpp
        ${tests}/unit/content.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/game.cpp
        ${tests}/unit/griddlers.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/interpreter.cpp
        ${tests}/unit/inventory.cpp
        ${tests}/unit/letterboard.cpp
        ${tests}/unit/look.cpp
        ${tests}/unit/messages.cpp
        ${tests}/unit/movie.cpp
        ${tests}/unit/notebook.cpp
        ${tests}/unit/panorama.cpp
        ${tests}/unit/pointers.cpp
        ${tests}/unit/puzzles.cpp
        ${tests}/unit/save.cpp
        ${tests}/unit/script.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/sprites.cpp
        ${tests}/unit/text.cpp
        ${tests}/unit/translation.cpp
        ${tests}/unit/vr.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.colour unit.content unit.controls unit.detection unit.game unit.griddlers unit.import unit.interpreter unit.inventory unit.letterboard unit.look unit.messages unit.movie unit.notebook unit.panorama unit.pointers unit.puzzles unit.save unit.script unit.sounds unit.sprites unit.text unit.translation unit.vr engine)

# Its engine test with the game's own files (tests/engines/phoenixvr/gamedata.cmake):
# RELUVA_SHMUMMY=<the game's folder> ctest -L gamedata. See docs/DEVELOPMENT.md
# (Engine tests).
reluva_add_gamedata_test(phoenixvr
    GAME shmummy
    ENV RELUVA_SHMUMMY
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files scripts pictures movies play content translation translation-play)
