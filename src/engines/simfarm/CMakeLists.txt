# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# SimFarm (docs/engines/simfarm/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(simfarm
    ACCESSOR simfarmMetaEngine
    SOURCES
        controls.cpp
        detection.cpp
        saves.cpp
        simfarm.cpp)

# Its data viewer, in reluva-viewer, with the readers of the game's files:
# the game's own program reads them when it's played.
reluva_add_engine_viewers(simfarm
    ACCESSOR simfarmMetaViewer
    SOURCES
        formats/archive.cpp
        formats/crop.cpp
        formats/farm.cpp
        formats/pictures.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help simfarm lists them).
reluva_add_engine_tools(simfarm
    SOURCES
        tools/files.cpp
        tools/play.cpp)

# Its tests (tests/engines/simfarm/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/simfarm)
reluva_add_engine_tests(simfarm
    SOURCES
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/saves.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.controls unit.detection unit.formats unit.saves engine)

# Its engine test with the game's own files (docs/engines/simfarm/TESTING.md).
reluva_add_gamedata_test(simfarm
    GAME simfarm
    ENV RELUVA_SIMFARM
    SCRIPT ${tests}/gamedata.cmake
    STEPS release farm scenarios windows map disasters airplane save help controls screen-size)
