# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Odyssey (docs/engines/odyssey/). See the main README (Adding an engine)
# and docs/ADDING_AN_ENGINE.md.
reluva_add_engine(odyssey
    ACCESSOR odysseyMetaEngine
    SOURCES
        odyssey.cpp
        formats/bwm.cpp
        formats/erf_archive.cpp
        formats/dlg.cpp
        formats/jrl.cpp
        formats/lip.cpp
        formats/gff.cpp
        formats/gui.cpp
        formats/key.cpp
        formats/ltr.cpp
        formats/lyt.cpp
        formats/mdl.cpp
        formats/ncs.cpp
        formats/nwscript.cpp
        formats/resource_archive.cpp
        formats/resource_type.cpp
        formats/rim_archive.cpp
        formats/sound.cpp
        formats/talk_table.cpp
        formats/text.cpp
        formats/tpc.cpp
        formats/txi.cpp
        formats/two_da.cpp
        formats/vis.cpp
        game/area_map.cpp
        game/area_play.cpp
        game/area_sounds.cpp
        game/reach.cpp
        game/chargen_menu.cpp
        game/container_screen.cpp
        game/dialog_screen.cpp
        game/equipment.cpp
        game/film.cpp
        game/game.cpp
        game/ingame_menu.cpp
        game/item_list.cpp
        game/key_mapping.cpp
        game/party_screen.cpp
        game/paths.cpp
        game/tutorial_windows.cpp
        game/loading_screen.cpp
        game/main_interface.cpp
        game/main_menu.cpp
        game/options_menu.cpp
        gui/message_box.cpp
        gui/painter.cpp
        kotor/aliases.cpp
        kotor/chargen.cpp
        kotor/controls.cpp
        kotor/detection.cpp
        kotor/game_folder.cpp
        kotor/game_ini.cpp
        kotor/import.cpp
        kotor/names.cpp
        kotor/options.cpp
        kotor/resources.cpp
        render/area.cpp
        render/area_view.cpp
        render/scene.cpp
        script/machine.cpp
        world/animations.cpp
        world/conversation.cpp
        world/journal.cpp
        world/module_save.cpp
        world/objects.cpp
        world/routines.cpp
        world/world.cpp)

# Its data viewer, run by reluva-viewer (pages/viewers.h).
reluva_add_engine_viewers(odyssey
    ACCESSOR odysseyMetaViewer
    SOURCES
        pages/area_page.cpp
        pages/gui_page.cpp
        pages/model_page.cpp
        pages/viewer.cpp
        pages/viewers.cpp)

# Its reluva-tool commands (reluva-tool help odyssey lists them).
# The view command opens a window of its own for the 3D pages.
reluva_add_engine_tools(odyssey
    WITH_SDL
    SOURCES
        tools/archives.cpp
        tools/areas.cpp
        tools/checks.cpp
        tools/files.cpp
        tools/formats.cpp
        tools/gff.cpp
        tools/media.cpp
        tools/menus.cpp
        tools/models.cpp
        tools/objects.cpp
        tools/play.cpp
        tools/resources.cpp
        tools/scripts.cpp
        tools/tables.cpp
        tools/textures.cpp
        tools/view.cpp)

# Its tests (tests/engines/odyssey/), in reluva-tests: the unit tests by
# topic, and the engine test, without game files (its record in
# data/engine-record.txt). See docs/DEVELOPMENT.md (Tests).
set(tests ${PROJECT_SOURCE_DIR}/tests/engines/odyssey)
reluva_add_engine_tests(odyssey
    SOURCES
        ${tests}/unit/archives.cpp
        ${tests}/unit/chargen.cpp
        ${tests}/unit/conversations.cpp
        ${tests}/unit/areas.cpp
        ${tests}/unit/detection.cpp
        ${tests}/unit/gff.cpp
        ${tests}/unit/menus.cpp
        ${tests}/unit/models.cpp
        ${tests}/unit/objects.cpp
        ${tests}/unit/resources.cpp
        ${tests}/unit/scripts.cpp
        ${tests}/unit/sounds.cpp
        ${tests}/unit/tables.cpp
        ${tests}/unit/textures.cpp
        ${tests}/engine.cpp
    TOPICS
        unit.archives unit.areas unit.chargen unit.conversations unit.detection unit.gff unit.menus unit.models unit.objects unit.resources unit.scripts unit.sounds unit.tables unit.textures engine)

# Its engine test with KotOR's own files, each step a test
# (tests/engines/odyssey/gamedata.cmake; docs/DEVELOPMENT.md, Engine tests).
reluva_add_gamedata_test(odyssey
    GAME kotor
    ENV RELUVA_KOTOR
    SCRIPT ${tests}/gamedata.cmake
    STEPS release archives formats scripts objects startup menus play enter areas reach media resources verify import)
