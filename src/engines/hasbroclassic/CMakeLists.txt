# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Hasbro Classic Games (docs/engines/hasbroclassic/). See the main README
# (Adding an engine) and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(hasbroclassic
    ACCESSOR hasbroclassicMetaEngine
    SOURCES
        classiccard_files.cpp
        detection.cpp
        hasbroclassic.cpp
        formats/fonts.cpp
        formats/menus.cpp
        formats/pictures.cpp
        formats/saves.cpp
        formats/sounds.cpp
        formats/texts.cpp
        game/game_files.cpp
        game/saved_games.cpp
        host/carrying.cpp
        host/game_process.cpp
        host/leaving.cpp
        host/opening_movies.cpp
        host/player.cpp
        host/resuming.cpp
        host/saying_go.cpp
        host/second_chance.cpp)

# Its reluva-tool commands (reluva-tool help hasbroclassic lists them).
reluva_add_engine_tools(hasbroclassic
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/pages.cpp
        tools/play.cpp
        tools/script.cpp
        tools/together.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(hasbroclassic
    ACCESSOR hasbroclassicMetaViewer
    SOURCES
        pages/font_page.cpp
        pages/menu_page.cpp
        pages/movie_page.cpp
        pages/pages.cpp
        pages/picture_page.cpp
        pages/sound_page.cpp
        pages/text_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/hasbroclassic/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/hasbroclassic)
reluva_add_engine_tests(hasbroclassic
    SOURCES
        ${tests}/unit/carrying.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/leaving.cpp
        ${tests}/unit/menus.cpp
        ${tests}/unit/opening_movies.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/resuming.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/saying_go.cpp
        ${tests}/unit/second_chance.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.carrying unit.detection unit.import unit.leaving unit.menus unit.opening_movies unit.pictures unit.resuming
        unit.saves unit.saying_go unit.second_chance unit.sounds engine)

# Its engine test with the game's own files (docs/DEVELOPMENT.md, Engine
# tests): RELUVA_CLASSICCARD=<its folder>, and for the import step
# RELUVA_CLASSICCARD_CD=<a copy of its CD, or a folder holding its image>.
reluva_add_gamedata_test(hasbroclassic
    GAME classiccard
    ENV RELUVA_CLASSICCARD
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files import data viewer games saving resume resume_decided
        whole_gin_rummy whole_free_parking whole_spades whole_rack_o whole_hearts
        whole_rook whole_cribbage whole_mille_bornes whole_solitaire whole_hot_seat
        network whole_network)
