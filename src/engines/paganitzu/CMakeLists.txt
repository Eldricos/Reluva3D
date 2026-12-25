# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Paganitzu (docs/engines/paganitzu/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(paganitzu
    ACCESSOR paganitzuMetaEngine
    SOURCES
        detection.cpp
        paganitzu.cpp)

# Its reluva-tool commands (reluva-tool help paganitzu lists them).
reluva_add_engine_tools(paganitzu
    SOURCES
        tools/files.cpp)

# Its tests (tests/engines/paganitzu/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/paganitzu)
reluva_add_engine_tests(paganitzu
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection engine)
