# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Family Feud (docs/engines/familyfeud/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(familyfeud
    ACCESSOR familyfeudMetaEngine
    SOURCES
        familyfeud.cpp
        game_data.cpp
        platform.cpp
        record_files.cpp
        formats/pictures.cpp
        formats/player_files.cpp
        formats/program.cpp
        formats/questions.cpp
        game/computer.cpp
        game/fast_money.cpp
        game/game.cpp
        game/matcher.cpp
        game/question_choice.cpp
        game/round.cpp
        game/typed_line.cpp
        render/screen.cpp
        ui/controls.cpp
        ui/ending.cpp
        ui/family_moves.cpp
        ui/family_names.cpp
        ui/fast_money_screens.cpp
        ui/round_screens.cpp
        ui/show.cpp
        ui/stage.cpp)

# Its data viewer (pictures, questions, fonts, tunes, words), in reluva-viewer.
reluva_add_engine_viewers(familyfeud
    ACCESSOR familyfeudMetaViewer
    SOURCES
        pages/viewer.cpp
        pages/pages.cpp)

# Its reluva-tool commands (reluva-tool help familyfeud lists them).
reluva_add_engine_tools(familyfeud
    SOURCES
        tools/files.cpp
        tools/rules.cpp
        tools/runs.cpp
        tools/screens.cpp
        tools/self_player.cpp)

# Its tests (tests/engines/familyfeud/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/familyfeud)
reluva_add_engine_tests(familyfeud
    SOURCES
        ${tests}/unit/answers.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/ending.cpp
        ${tests}/unit/game.cpp
        ${tests}/unit/game_data.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/platform.cpp
        ${tests}/unit/player_files.cpp
        ${tests}/unit/program.cpp
        ${tests}/unit/question_choice.cpp
        ${tests}/unit/questions.cpp
        ${tests}/unit/record_files.cpp
        ${tests}/unit/round_screens.cpp
        ${tests}/unit/rounds.cpp
        ${tests}/unit/screen.cpp
        ${tests}/unit/show.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.answers unit.controls unit.detection unit.ending unit.game unit.game_data unit.pictures unit.platform
        unit.player_files unit.program unit.question_choice unit.questions unit.record_files unit.round_screens
        unit.rounds unit.screen unit.show engine)

# Its engine test with the game's own files (tests/engines/familyfeud/gamedata.cmake):
# RELUVA_FAMILYFEUD=<the game's folder> ctest -L gamedata. See
# docs/DEVELOPMENT.md (Engine tests).
reluva_add_gamedata_test(familyfeud
    GAME familyfeud
    ENV RELUVA_FAMILYFEUD
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files answers games viewer)
