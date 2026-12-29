# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Scooby-Doo (docs/engines/scoobydoo/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(scoobydoo
    ACCESSOR scoobydooMetaEngine
    SOURCES
        scoobydoo.cpp
        content.cpp
        translation.cpp
        detection.cpp
        formats/mmfw.cpp
        formats/pictures.cpp
        formats/scenes.cpp
        formats/scripts.cpp
        formats/epac.cpp
        formats/films.cpp
        formats/saves.cpp
        formats/sounds.cpp
        game/animation_player.cpp
        game/game_data.cpp
        game/places.cpp
        game/progress.cpp
        game/scene_player.cpp
        game/screens.cpp
        host/controls.cpp
        host/game_process.cpp
        host/player.cpp
        host/preferences.cpp
        host/speech.cpp
        release_files.cpp)

# Its reluva-tool commands (reluva-tool help scoobydoo lists them).
reluva_add_engine_tools(scoobydoo
    SOURCES
        tools/content.cpp
        tools/files.cpp
        tools/films.cpp
        tools/mmfw.cpp
        tools/pages.cpp
        tools/pictures.cpp
        tools/play.cpp
        tools/run.cpp
        tools/saves.cpp
        tools/sounds.cpp)

# Its data viewer, in reluva-viewer (pages/viewer.cpp).
reluva_add_engine_viewers(scoobydoo
    ACCESSOR scoobydooMetaViewer
    SOURCES
        pages/film_page.cpp
        pages/pages.cpp
        pages/picture_page.cpp
        pages/scene_page.cpp
        pages/script_page.cpp
        pages/sound_page.cpp
        pages/viewer.cpp)

# Its tests (tests/engines/scoobydoo/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/scoobydoo)
reluva_add_engine_tests(scoobydoo
    SOURCES
        ${tests}/unit/animation.cpp
        ${tests}/unit/content.cpp
        ${tests}/unit/controls.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/epac.cpp
        ${tests}/unit/films.cpp
        ${tests}/unit/import.cpp
        ${tests}/unit/mmfw.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/progress.cpp
        ${tests}/unit/saves.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.animation unit.content unit.controls unit.detection unit.epac unit.films unit.import unit.mmfw unit.pictures unit.progress unit.saves unit.scripts engine)

# Its engine test with the game's own files (docs/DEVELOPMENT.md, Engine
# tests): RELUVA_JINX=<an import of Jinx at the Sphinx>.
reluva_add_gamedata_test(scoobydoo
    GAME jinx
    ENV RELUVA_JINX
    SCRIPT ${tests}/gamedata.cmake
    STEPS release files pictures sounds films scripts scenes viewer new_game load viewer_saves content translation translation-play)
