# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Ultimate Yahtzee (docs/engines/yahtzee/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(yahtzee
    ACCESSOR yahtzeeMetaEngine
    SOURCES
        yahtzee.cpp
        host.cpp
        cd_audio.cpp
        content.cpp
        gdi.cpp
        release_files.cpp
        translation.cpp)

# Its reluva-tool commands (reluva-tool help yahtzee lists them).
reluva_add_engine_tools(yahtzee
    SOURCES
        tools/files.cpp
        tools/host.cpp
        tools/retail_check.cpp)

reluva_add_engine_viewers(yahtzee
    ACCESSOR yahtzeeMetaViewer
    SOURCES
        pages/rle.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/yahtzee/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/yahtzee)
reluva_add_engine_tests(yahtzee
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/rle.cpp
        ${tests}/unit/content.cpp
        ${tests}/unit/translation.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.rle unit.content unit.translation engine)

reluva_add_gamedata_test(yahtzee
    GAME yahtzee
    ENV RELUVA_YAHTZEE
    SCRIPT ${tests}/gamedata.cmake
    STEPS release import classic high-color triple painted battle pyramid help windows-ui
        classic-match triple-match painted-match battle-match pyramid-match audio movie-audio
        triple-save painted-save battle-save pyramid-save computer battle-computer content translation)

reluva_add_gamedata_test(yahtzee
    NAME yahtzee-disc
    GAME yahtzee
    ENV RELUVA_YAHTZEE_DISC
    SCRIPT ${tests}/multilingual-disc.cmake
    STEPS import fr-matches de-matches)

reluva_add_gamedata_test(yahtzee
    GAME yahtzee
    ENV RELUVA_YAHTZEE_SETUP
    SCRIPT ${tests}/installer.cmake
    STEPS installer)
