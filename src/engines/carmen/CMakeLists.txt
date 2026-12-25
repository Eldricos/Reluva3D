# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Carmen Sandiego (docs/engines/carmen/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(carmen
    ACCESSOR carmenMetaEngine
    SOURCES
        carmen.cpp
        detection.cpp
        formats/animation.cpp
        formats/font.cpp
        formats/picture.cpp
        formats/place.cpp
        formats/program.cpp
        formats/resources.cpp
        formats/sound.cpp
        formats/text.cpp
        game_data.cpp)

# Its data viewer (reluva-viewer).
reluva_add_engine_viewers(carmen
    ACCESSOR carmenMetaViewer
    SOURCES
        pages/pages.cpp
        pages/picture_page.cpp
        pages/place_page.cpp
        pages/sound_page.cpp
        pages/text_page.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help carmen lists them).
reluva_add_engine_tools(carmen
    SOURCES
        tools/files.cpp
        tools/pages.cpp
        tools/program.cpp
        tools/resources.cpp)

# Its tests (tests/engines/carmen/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/carmen)
reluva_add_engine_tests(carmen
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/pages.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/program.cpp
        ${tests}/unit/resources.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.pages unit.pictures unit.program unit.resources
        unit.sounds engine)

# Its engine test with the game's own files (docs/engines/carmen/TESTING.md).
reluva_add_gamedata_test(carmen
    GAME carmentime
    ENV RELUVA_CARMEN
    SCRIPT ${tests}/gamedata.cmake
    STEPS release program resources viewer)
