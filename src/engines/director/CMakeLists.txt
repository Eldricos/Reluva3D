# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Director (docs/engines/director/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(director
    ACCESSOR directorMetaEngine
    SOURCES
        battlegammon/board.cpp
        battlegammon/computer.cpp
        battlegammon/game.cpp
        battlegammon/places.cpp
        battlegammon/rules.cpp
        battlegammon/save.cpp
        battlegammon/saved_games.cpp
        detection.cpp
        director.cpp
        formats/bitmap.cpp
        formats/cast.cpp
        formats/chunk_reader.cpp
        formats/field.cpp
        formats/movie.cpp
        formats/movie_file.cpp
        formats/palette.cpp
        formats/score.cpp
        formats/script.cpp
        formats/sound.cpp
        formats/transition.cpp
        lingo/built_in.cpp
        lingo/chunks.cpp
        lingo/interpreter.cpp
        lingo/movie_scripts.cpp
        lingo/value.cpp
        player/commands.cpp
        player/dialogs.cpp
        player/input.cpp
        player/player.cpp
        player/properties.cpp
        player/xtras.cpp
        stage/dissolve.cpp
        stage/film.cpp
        stage/painter.cpp
        stage/pictures.cpp
        stage/score_player.cpp
        stage/text_painter.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(director
    ACCESSOR directorMetaViewer
    SOURCES
        pages/cast_viewer.cpp
        pages/score_viewer.cpp
        pages/script_viewer.cpp
        pages/outline.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help director lists them).
reluva_add_engine_tools(director
    SOURCES
        tools/check.cpp
        tools/compare_rules.cpp
        tools/files.cpp
        tools/hand.cpp
        tools/members.cpp
        tools/play.cpp
        tools/run.cpp
        tools/scores.cpp
        tools/scripts.cpp)

# Its tests (tests/engines/director/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/director)
reluva_add_engine_tests(director
    SOURCES
        ${tests}/unit/backgammon.cpp
        ${tests}/unit/battlegammon.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/lingo.cpp
        ${tests}/unit/members.cpp
        ${tests}/unit/movie_file.cpp
        ${tests}/unit/player.cpp
        ${tests}/unit/score.cpp
        ${tests}/unit/script.cpp
        ${tests}/unit/stage.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.backgammon unit.battlegammon unit.detection unit.import unit.lingo unit.members unit.movie_file unit.player unit.score unit.script unit.stage engine)

# Its engine test with the game's own files (tests/engines/director/gamedata.cmake):
# RELUVA_BATTLEGAMMON=<the game's folder> ctest -L gamedata. See docs/DEVELOPMENT.md
# (Engine tests).
reluva_add_gamedata_test(director
    GAME battlegammon
    ENV RELUVA_BATTLEGAMMON
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files opening menus boards play gothic desert canyon rules)
