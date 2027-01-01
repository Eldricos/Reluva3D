# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# LEGO Chess (docs/engines/legochess/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(legochess
    ACCESSOR legochessMetaEngine
    SOURCES
        controls.cpp
        detection.cpp
        formats/animation.cpp
        formats/chess.cpp
        formats/game_data.cpp
        formats/model.cpp
        formats/res_archive.cpp
        formats/scene.cpp
        host/certificates.cpp
        host/game_process.cpp
        host/input_queue.cpp
        host/player.cpp
        legochess.cpp
        play_settings.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(legochess
    ACCESSOR legochessMetaViewer
    SOURCES
        pages/chess_viewer.cpp
        pages/media_viewer.cpp
        pages/model_viewer.cpp
        pages/scene.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help legochess lists them).
reluva_add_engine_tools(legochess
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/run.cpp)

# Its tests (tests/engines/legochess/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/legochess)
reluva_add_engine_tests(legochess
    SOURCES
        ${tests}/unit/certificates.cpp
        ${tests}/unit/chess.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/game_data.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/input_queue.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/play_settings.cpp
        ${tests}/unit/scenes.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.certificates unit.chess unit.controls unit.detection unit.game_data unit.import unit.input_queue
        unit.models unit.play_settings unit.scenes engine)

# Its engine test with the game's own files (tests/engines/legochess/
# gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(legochess
    GAME legochess
    ENV RELUVA_LEGOCHESS
    SCRIPT ${tests}/gamedata.cmake
    STEPS release data play capture)
