# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# AGI (docs/engines/agi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(agi
    ACCESSOR agiMetaEngine
    SOURCES
        agi.cpp
        detection.cpp
        formats/code.cpp
        formats/commands.cpp
        formats/logic.cpp
        formats/objects.cpp
        formats/picture.cpp
        formats/resources.cpp
        formats/save.cpp
        formats/scramble.cpp
        formats/sound.cpp
        formats/view.cpp
        formats/words.cpp)

# Its reluva-tool commands (reluva-tool help agi lists them).
reluva_add_engine_tools(agi
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/agi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/agi)
reluva_add_engine_tests(agi
    SOURCES
        ${tests}/unit/code.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/logic.cpp
        ${tests}/unit/picture.cpp
        ${tests}/unit/resources.cpp
        ${tests}/unit/save.cpp
        ${tests}/unit/sound.cpp
        ${tests}/unit/view.cpp
        ${tests}/unit/words_objects.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.code unit.detection unit.logic unit.picture unit.resources unit.save
        unit.sound unit.view unit.words_objects engine)

# Its engine test with Mixed-Up Mother Goose's own files (see
# docs/engines/agi/games/mumg/TESTING.md).
reluva_add_gamedata_test(agi
    GAME mumg
    ENV RELUVA_MUMG
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files)
