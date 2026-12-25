# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Clue: Master Detective (docs/engines/cluemd/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(cluemd
    ACCESSOR cluemdMetaEngine
    SOURCES
        cluemd.cpp
        detection.cpp
        formats/pictures.cpp
        formats/program_data.cpp
        game/chance.cpp
        game/computers.cpp
        game/deductions.cpp
        game/game.cpp
        game/game_data.cpp
        game/match.cpp
        game/printing.cpp
        game/save_files.cpp
        game/saved_game.cpp
        game/walk.cpp
        render/canvas.cpp
        ui/alert.cpp
        ui/bell.cpp
        ui/board_view.cpp
        ui/card_play.cpp
        ui/card_table.cpp
        ui/desk.cpp
        ui/match_screen.cpp
        ui/menu_bar.cpp
        ui/notes_screen.cpp
        ui/opening.cpp
        ui/save_dialog.cpp
        ui/room_view.cpp
        ui/setup_screen.cpp
        ui/shortcuts.cpp
        ui/stage.cpp)

# Its reluva-tool commands (reluva-tool help cluemd lists them).
reluva_add_engine_tools(cluemd
    SOURCES
        tools/data.cpp
        tools/files.cpp
        tools/games.cpp
        tools/play.cpp
        tools/saves.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(cluemd
    ACCESSOR cluemdMetaViewer
    SOURCES
        pages/board_page.cpp
        pages/pages.cpp
        pages/picture_pages.cpp
        pages/text_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/cluemd/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/cluemd)
reluva_add_engine_tests(cluemd
    SOURCES
        ${tests}/unit/canvas.cpp
        ${tests}/unit/computers.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/match.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/printing.cpp
        ${tests}/unit/program_data.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/screens.cpp
        ${tests}/unit/turns.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.canvas unit.computers unit.detection unit.match unit.pictures unit.printing
        unit.program_data unit.saves unit.screens unit.turns engine)

# Its engine test with the game's own files (docs/engines/cluemd/TESTING.md).
reluva_add_gamedata_test(cluemd
    GAME cluemd
    ENV RELUVA_CLUEMD
    SCRIPT ${tests}/gamedata.cmake
    STEPS release data play cga game saves computers viewer)
