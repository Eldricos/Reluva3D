# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Jedi engine (docs/engines/jedi/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(jedi
    ACCESSOR jediMetaEngine
    SOURCES
        detection.cpp
        jedi.cpp)

# Its reluva-tool commands (reluva-tool help jedi lists them).
reluva_add_engine_tools(jedi
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/jedi/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/jedi)
reluva_add_engine_tests(jedi
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection engine)

# Its engine test with the game's own files, when it has one (see
# docs/DEVELOPMENT.md, Engine tests):
# reluva_add_gamedata_test(jedi
#     GAME darkforces
#     ENV RELUVA_DARKFORCES
#     SCRIPT ${tests}/gamedata.cmake
#     STEPS release ...)
