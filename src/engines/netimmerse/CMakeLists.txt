# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The NetImmerse engine: LEGO Alpha Team (docs/engines/netimmerse/). The
# game's own program and DLLs run in the x86 emulator (src/emulation/x86/).
# See docs/ADDING_AN_ENGINE.md.
reluva_add_engine(netimmerse
    ACCESSOR netImmerseMetaEngine
    SOURCES
        netimmerse.cpp
        alphateam/content.cpp
        alphateam/translation.cpp
        alphateam/release_files.cpp
        alphateam/game_process.cpp
        alphateam/player.cpp
        formats/data.cpp
        formats/ddf.cpp
        formats/fin.cpp
        formats/pac_archive.cpp)

# Its data viewer, for reluva-viewer: the archives, models, textures,
# fonts, sounds and text.
reluva_add_engine_viewers(netimmerse
    ACCESSOR netImmerseMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/model_page.cpp
        pages/viewers.cpp)

# Its reluva-tool commands (reluva-tool help netimmerse lists them).
reluva_add_engine_tools(netimmerse
    SOURCES
        tools/archives.cpp
        tools/content.cpp
        tools/run.cpp)

# Its tests (tests/engines/netimmerse/), in reluva-tests: the unit tests
# on files built in the tests, and the engine test, without game files (a
# small install of its own shown in the data viewer, its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/netimmerse)
reluva_add_engine_tests(netimmerse
    SOURCES
        ${tests}/unit/content.cpp
        ${tests}/unit/formats.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/translation.cpp
        ${tests}/unit/launcher.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.content unit.formats unit.import unit.launcher unit.translation engine)

# Its engine test with the game's own files (tests/engines/netimmerse/
# gamedata.cmake): RELUVA_ALPHATEAM=<the game's folder> ctest -L gamedata.
# See docs/engines/netimmerse/games/legoalphateam/TESTING.md.
reluva_add_gamedata_test(netimmerse
    GAME legoalphateam
    ENV RELUVA_ALPHATEAM
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archives models start mission-one mission-one-1024 content translation translation-play)
