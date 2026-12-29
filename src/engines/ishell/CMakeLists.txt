# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# iShell (docs/engines/ishell/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(ishell
    ACCESSOR ishellMetaEngine
    SOURCES
        content.cpp
        controls.cpp
        detection.cpp
        formats/document.cpp
        formats/media_db.cpp
        formats/region.cpp
        formats/scene.cpp
        game/clip.cpp
        game/commands.cpp
        game/cookies.cpp
        game/cursors.cpp
        game/draw.cpp
        game/element.cpp
        game/panorama.cpp
        game/runtime.cpp
        game/scripts.cpp
        ishell.cpp
        release_files.cpp
        saves.cpp
        translation.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(ishell
    ACCESSOR ishellMetaViewer
    SOURCES
        pages/document_viewer.cpp
        pages/media_viewer.cpp
        pages/place_viewer.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help ishell lists them).
reluva_add_engine_tools(ishell
    SOURCES
        tools/content.cpp
        tools/documents.cpp
        tools/files.cpp
        tools/media.cpp
        tools/play.cpp
        tools/scenes.cpp)

# Its tests (tests/engines/ishell/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/ishell)
reluva_add_engine_tests(ishell
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/documents.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/panorama.cpp
        ${tests}/unit/runtime.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/translation.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.documents unit.import unit.panorama unit.runtime unit.saves unit.translation engine)

# Its engine test with the game's own files (tests/engines/ishell/gamedata.cmake):
# RELUVA_CRYSTALKEY=<the game's folder> ctest -L gamedata. See docs/DEVELOPMENT.md
# (Engine tests).
reluva_add_gamedata_test(ishell
    GAME crystalkey
    ENV RELUVA_CRYSTALKEY
    SCRIPT ${tests}/gamedata.cmake
    STEPS release documents media play content translation translation-play)
