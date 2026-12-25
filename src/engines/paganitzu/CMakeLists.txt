# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Paganitzu (docs/engines/paganitzu/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(paganitzu
    ACCESSOR paganitzuMetaEngine
    SOURCES
        audio/speaker.cpp
        detection.cpp
        formats/bsave.cpp
        formats/files.cpp
        formats/font.cpp
        formats/messages.cpp
        formats/picture_library.cpp
        formats/pictures.cpp
        formats/program.cpp
        formats/rooms.cpp
        formats/saved_words.cpp
        formats/saves.cpp
        game/part_rules.cpp
        game/save_slots.cpp
        game/score_table.cpp
        game/sounds.cpp
        paganitzu.cpp
        part1/creatures.cpp
        part1/ending.cpp
        part1/room_events.cpp
        part1/rules.cpp
        part1/saved_game.cpp
        part1/stage.cpp
        part2/creatures.cpp
        part2/dream.cpp
        part2/ending.cpp
        part2/hint_scene.cpp
        part2/middle_scene.cpp
        part2/room_events.cpp
        part2/rules.cpp
        part2/saved_game.cpp
        part2/stage.cpp
        part3/battle.cpp
        part3/cga_ending.cpp
        part3/creatures.cpp
        part3/ending.cpp
        part3/room_events.cpp
        part3/rules.cpp
        part3/saved_game.cpp
        part3/stage.cpp
        part3/teller.cpp
        part3/warble.cpp
        parts.cpp
        render/artwork.cpp
        render/basic_draw.cpp
        render/painter.cpp
        render/reveal.cpp
        ui/boxes.cpp
        ui/console.cpp
        ui/controls.cpp
        ui/game.cpp
        ui/menu.cpp
        ui/part_stage.cpp
        ui/scene.cpp
        ui/story.cpp
        ui/storyteller.cpp
        ui/title.cpp
        ui/title_look.cpp)

# Its data viewer, in reluva-viewer (docs/DEVELOPMENT.md, The data viewer).
reluva_add_engine_viewers(paganitzu
    ACCESSOR paganitzuMetaViewer
    SOURCES
        pages/picture_viewer.cpp
        pages/room_viewer.cpp
        pages/sound_viewer.cpp
        pages/text_viewer.cpp
        pages/viewer.cpp)

# Its reluva-tool commands (reluva-tool help paganitzu lists them).
reluva_add_engine_tools(paganitzu
    SOURCES
        tools/files.cpp
        tools/play.cpp
        tools/run.cpp
        tools/screens.cpp)

# Its tests (tests/engines/paganitzu/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/paganitzu)
reluva_add_engine_tests(paganitzu
    SOURCES
        ${tests}/unit/detection.cpp
        ${tests}/unit/pictures.cpp
        ${tests}/unit/play.cpp
        ${tests}/unit/part1_rules.cpp
        ${tests}/unit/part2_rules.cpp
        ${tests}/unit/part3_rules.cpp
        ${tests}/unit/saved_games.cpp
        ${tests}/unit/texts.cpp
        ${tests}/unit/title.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.detection unit.pictures unit.part1_rules unit.part2_rules unit.part3_rules unit.play
        unit.saved_games unit.texts unit.title engine)

# Its engine tests with the games' own files (tests/engines/paganitzu/gamedata.cmake),
# one for each part: RELUVA_PAGANITZU1=<the part's folder> ctest -L gamedata.
# See docs/DEVELOPMENT.md (Engine tests).
foreach(part 1 2 3)
    reluva_add_gamedata_test(paganitzu
        NAME paganitzu.paganitzu${part}
        GAME paganitzu${part}
        ENV RELUVA_PAGANITZU${part}
        SCRIPT ${tests}/gamedata.cmake
        STEPS release files screens sounds rooms whole run)
endforeach()
