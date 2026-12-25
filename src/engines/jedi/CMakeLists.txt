# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Jedi engine (docs/engines/jedi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(jedi
    ACCESSOR jediMetaEngine
    SOURCES
        detection.cpp
        game_files.cpp
        jedi.cpp
        formats/archives.cpp
        formats/bitmap.cpp
        formats/delta.cpp
        formats/font.cpp
        formats/level.cpp
        formats/lists.cpp
        formats/model.cpp
        formats/objects.cpp
        formats/palettes.cpp
        formats/sound.cpp
        formats/sprite.cpp
        formats/text.cpp)

# Its reluva-tool commands (reluva-tool help jedi lists them).
reluva_add_engine_tools(jedi
    SOURCES
        tools/files.cpp
        tools/formats.cpp
        pages/describe.cpp)

# Its tests (tests/engines/jedi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/jedi)
reluva_add_engine_tests(jedi
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/texts.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.detection unit.pictures unit.texts engine)

# Its engine test with the game's own files, a ctest test per step: skipped
# unless RELUVA_DARKFORCES names the game's folder, or the launcher has the
# game (see docs/DEVELOPMENT.md, Engine tests, and
# tests/engines/jedi/gamedata.cmake).
reluva_add_gamedata_test(jedi
    GAME darkforces
    ENV RELUVA_DARKFORCES
    SCRIPT ${tests}/gamedata.cmake
    STEPS release formats)
