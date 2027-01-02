# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Legacy's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/stlegacy/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/stlegacy/TESTING.md.
#
# The game's folder (an install, or Reluva's import of one: the one holding
# Legacy.exe and db.pak) comes from the environment variable named by
# GAME_ENV (RELUVA_STLEGACY), or the launcher's entry for the game. Without
# either the step is skipped. Nothing is written there.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect), and Verify Game Files
#            (stlegacy verify), by the release tables built in
#   import   what Import Game would copy (import, with no destination):
#            every file but DirectX/'s, counted against the folder's own;
#            and every file's MD5 but DirectX/'s (stlegacy hashes), which
#            patches.cmake checks the patched imports against
#   start    how far the program's own start gets in the x86 interpreter
#            (stlegacy start): to its first call nothing stands in for,
#            or to the tool's limit of 4,000,000,000 instructions, past
#            the intro movies into the main menu; what it writes going to
#            the build's folder
#   run      the program played by a script, by the start's clock of
#            instructions (stlegacy run -fixed-clock): the logo movies
#            skipped, the campaign begun from the main menu, and STL12
#            loaded and played for 20 of the program's seconds
#            (data/runs/stl12.txt), with no timings in the record
#   skirmish the same for the busiest skirmish: pccestus.sol with three
#            hard AI fleets set up and launched, its first moments played
#            to 9,000,000,000 instructions (data/runs/skirmish.txt)
#   data     the text-like data read by Reluva's readers (stlegacy pak, odf,
#            xml, headers, config, keys, tables): db.pak's entries against
#            the loose files they were made from, every object definition
#            by name from the pak and from the loose files alone, every XML
#            file, the C-like headers, config.cfg, the key maps and the
#            database's tables
#   assets   the sprite tables, maps, models and textures read by Reluva's
#            readers (stlegacy spr, maps, models, textures): every sprite
#            table, then the program's loads of them, each texture and name
#            checked; every map's description, start slots, settings and
#            objects, each object's definition found; every model and chunk
#            file, with the textures, sprite nodes and emitters they name,
#            and each object definition's model; every DDS file as the
#            renderer's texture, its blocks as stored
#   viewer   the data viewer's pages (stlegacy pages), each in turn: every
#            item drawn as the viewer draws it on stepping to it, a line
#            each with what the page shows of it, and how many are shown
#            and how many not
#   effects  the effects (stlegacy effects -q): every .fx file read as
#            D3DX takes it, the technique each Graphics Detail picks of
#            each on cards with ps_2_b, ps_2_0 and less held against
#            Reluva's table of them (render/effects.h), with counts only in
#            the record
#   gpu      the Models page drawn on the GPU (stlegacy pages models -gpu,
#            by SDL's offscreen driver: lavapipe where there's no GPU),
#            every model through the effects as the lowest Graphics
#            Detail draws them, then as the highest, with its shadow map;
#            the Chunks page as the highest, on a ps_2_b card and on a
#            ps_2_0 one; and the Maps page as the highest, each object's
#            model in its place, lit by the map's lights, shadowed by the
#            others, and one map among its objects, near enough for
#            their shadow maps: what the page says of each (the effects
#            its groups are drawn with, the objects, lights, shadow maps
#            and casters); no pixels recorded
#   missions the missions' DLLs in the x86 interpreter, against the game's
#            objects made up (stlegacy mission): each pair to ScriptInit's
#            first call into the game; each run on, with every condition,
#            action and step once, then unloaded; and STL13's every call
#   native   the native game without a window (stlegacy play): the
#            campaign's first mission, STL12, its map made into the world
#            and its DLLs run against the native interface for 3,000 game
#            cycles (a minute of the game), what was made and what the
#            mission asked in counts; 300 cycles with every call; 300
#            with the interface's trace (play -interface), its hash only;
#            and 800 with the player's ship flown by scripted keys (play
#            -keys, data/runs/stl12-keys.txt), where it ends and the
#            world's hash; and a duel of STL12's Enterprise and an
#            ambusher (stlegacy duel), how each is left and its hits' hash
#   trace    the hosted program's interface traced (stlegacy run
#            -interface, the JIT off): STL12 begun as in run, its options'
#            tutorial turned off, and played through its opening, its
#            objectives' screen, a planet scanned and a flight to the
#            asteroids' ambush (data/runs/stl12-trace.txt), the missions'
#            every call into the interface and every pass, the game's
#            variables, the objects and those spawned; then the native
#            game, its tutorial off too, run pass for pass against it
#            (play -compare -tutorial off): how many calls compared
#            and matched, and where they first differ, in counts and the
#            slot's offset only; the objects' places at the passes
#            compared, with the craft the program moved, and the objects
#            spawned; and the same with the speech's slots given the
#            hosted program's answers (-hosted-speech), there being no
#            sound yet; past the spawn, the ambush fought, the left
#            button held on the nearest ambusher until it is dead and
#            the others have left: the program's hits given the native
#            crafts (-hosted-hits), the damage, deaths and hulls and
#            shields compared, and the same fought by the native AI and
#            weapons, the AI's and the weapons' draws given the hosted
#            program's states (-hosted-draws), with each craft's flight
#            from pass 3,000 against the program's (-flight), and then
#            its own; and the camera each pass, the cinematics' and
#            shots' starts and ends and the director's camera against the
#            program's, alone and with the speech's answers and the hits
#            given, so that the ambusher dies and the last cinematic comes
# What each prints (the game's folder taken out) is checksummed, with a
# summary line, into a record: tests/engines/stlegacy/data/gamedata/
# <release>/<step>.txt. The step passes when its record is the same as the
# committed one. Records so far, made on Linux: english-1.0 (a fresh install
# of the DVD, never run), english-1.1 and english-1.2 (that install with
# each patch's files laid over it as its setup laid them, by hand:
# TESTING.md). An unknown release
# is unknown-release, with no committed records: make your own
# (RELUVA_GAMEDATA_RECORDS, RELUVA_GAMEDATA_UPDATE=1).
#
# Environment: RELUVA_STLEGACY, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an install or an import of one, the one holding Legacy.exe and db.pak")

# The record's folder is named after the release ("english-1.0",
# "unknown-release").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "stlegacy/stlegacy: Star Trek: Legacy \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Trek: Legacy isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "stlegacy/stlegacy" detect "${game_dir}")
    record_run(verify "files checked" stlegacy verify "${game_dir}")
elseif(STEP STREQUAL "import")
    record_run(import " files, " import "${game_dir}")
    file(READ "${OUTPUT}/${STEP}/import.txt" planned)
    if(planned MATCHES "\n  [Dd][Ii][Rr][Ee][Cc][Tt][Xx]/")
        message(FATAL_ERROR "The import takes DirectX/, the setup's own: ${OUTPUT}/${STEP}/import.txt")
    endif()
    string(REGEX MATCH ": ([0-9]+) files, " counted "${planned}")
    set(planned_files "${CMAKE_MATCH_1}")
    file(GLOB_RECURSE all RELATIVE "${game_dir}" "${game_dir}/*")
    list(LENGTH all install_files)
    list(FILTER all INCLUDE REGEX "^[Dd][Ii][Rr][Ee][Cc][Tt][Xx]/")
    list(LENGTH all directx_files)
    math(EXPR expected "${install_files} - ${directx_files}")
    # The counts are checked, not recorded, so that an import of the
    # install, without DirectX/, has the install's record.
    if(NOT planned_files EQUAL expected)
        message(FATAL_ERROR "${planned_files} files planned, of the folder's ${install_files}, "
                            "${directx_files} of them in DirectX/")
    endif()
    # Every file's MD5 but DirectX/'s, which patches.cmake checks its
    # patched imports against.
    run_tool(hashes stlegacy hashes "${game_dir}")
    string(REGEX REPLACE "[^\n]*  [Dd][Ii][Rr][Ee][Cc][Tt][Xx]/[^\n]*\n" "" hashes "${hashes}")
    string(REGEX REPLACE "hashes: [^\n]*\n$" "" hashes "${hashes}")
    file(WRITE "${OUTPUT}/${STEP}/hashes.txt" "${hashes}")
    record_file(hashes "${OUTPUT}/${STEP}/hashes.txt")
elseif(STEP STREQUAL "start")
    # A fresh folder for what the program writes, so that a run doesn't
    # find the last one's.
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    record_run(start "(stopped in |ended the process)" stlegacy start "${game_dir}" -save "${save}")
elseif(STEP STREQUAL "run")
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    record_run(run "(stopped in |ended the process)" stlegacy run "${game_dir}" -save "${save}" -fixed-clock
               -limit 8000000000 -script "${CMAKE_CURRENT_LIST_DIR}/data/runs/stl12.txt")
elseif(STEP STREQUAL "skirmish")
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    record_run(skirmish "(stopped in |ended the process)" stlegacy run "${game_dir}" -save "${save}" -fixed-clock
               -limit 9000000000 -script "${CMAKE_CURRENT_LIST_DIR}/data/runs/skirmish.txt")
elseif(STEP STREQUAL "data")
    record_run(pak "pak: [0-9]+ entries" stlegacy pak "${game_dir}")
    record_run(odf "odf: [0-9]+ objects read" stlegacy odf "${game_dir}")
    record_run(xml "xml: [0-9]+ read" stlegacy xml "${game_dir}")
    record_run(headers "headers: [0-9]+ read as" stlegacy headers "${game_dir}")
    record_run(config "config: [0-9]+ read" stlegacy config "${game_dir}")
    record_run(keys "keys: [0-9]+ read" stlegacy keys "${game_dir}")
    record_run(tables "tables: [0-9]+ read" stlegacy tables "${game_dir}")
elseif(STEP STREQUAL "assets")
    record_run(spr "spr: [0-9]+ read" stlegacy spr "${game_dir}")
    record_run(maps "maps: [0-9]+ read" stlegacy maps "${game_dir}")
    record_run(models "models: [0-9]+ read" stlegacy models "${game_dir}")
    record_run(textures "textures: [0-9]+ read" stlegacy textures "${game_dir}")
elseif(STEP STREQUAL "viewer")
    foreach(page Models Chunks Textures Sprites Fonts Sounds Music Movies ODFs Maps)
        string(TOLOWER "${page}" name)
        record_run(${name} "${page}: [0-9]+ items" stlegacy pages "${game_dir}" ${name})
    endforeach()
elseif(STEP STREQUAL "effects")
    record_run(effects "effects: [0-9]+ read" stlegacy effects "${game_dir}" -q)
elseif(STEP STREQUAL "gpu")
    record_run(models-gpu "Models: [0-9]+ items" stlegacy pages "${game_dir}" models -gpu)
    record_run(models-gpu-veryhigh "Models: [0-9]+ items" stlegacy pages "${game_dir}" models -gpu -detail veryhigh)
    record_run(chunks-gpu-veryhigh "Chunks: [0-9]+ items" stlegacy pages "${game_dir}" chunks -gpu -detail veryhigh)
    record_run(chunks-gpu-ps20 "Chunks: [0-9]+ items" stlegacy pages "${game_dir}" chunks -gpu -detail veryhigh
               -shaders ps20)
    record_run(maps-gpu-veryhigh "Maps: [0-9]+ items" stlegacy pages "${game_dir}" maps -gpu -detail veryhigh)
    # One map from among its objects, where they're big enough for shadow
    # maps: mpramatis's asteroids, the object at the list's second page.
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    record_run(map-gpu-near "shadow maps" stlegacy page "${game_dir}" maps "#27" o down - - - - - -
               "${OUTPUT}/${STEP}/map-near.png" -gpu -detail veryhigh)
elseif(STEP STREQUAL "missions")
    record_run(missions " missions: handshake " stlegacy mission "${game_dir}" all -quiet)
    record_run(trial " missions: handshake " stlegacy mission "${game_dir}" all -quiet -trial -unload)
    record_run(stl13 "STL13: handshake " stlegacy mission "${game_dir}" STL13 -log -trial -unload)
elseif(STEP STREQUAL "native")
    record_run(stl12 "play: STL12" stlegacy play "${game_dir}" -cycles 3000)
    record_run(stl12-calls "play: STL12" stlegacy play "${game_dir}" -cycles 300 -log)
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    record_run(stl12-trace "play: STL12" stlegacy play "${game_dir}" -cycles 300 -quiet
               -interface "${OUTPUT}/${STEP}/stl12-trace.interface.txt")
    record_file(stl12-trace-file "${OUTPUT}/${STEP}/stl12-trace.interface.txt")
    record_run(stl12-keys "keys: " stlegacy play "${game_dir}" -cycles 800 -quiet -keys
               "${CMAKE_CURRENT_LIST_DIR}/data/runs/stl12-keys.txt")
    # Reluva's duel of two of the game's crafts, STL12's own: the Enterprise and an ambusher.
    record_run(duel "duel: " stlegacy duel "${game_dir}" f_enterprise_nx_01 R_tutSwarm)
elseif(STEP STREQUAL "trace")
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    set(hosted "${OUTPUT}/${STEP}/hosted.interface.txt")
    record_run(hosted "interface trace: " stlegacy run "${game_dir}" -save "${save}" -fixed-clock
               -limit 90000000000 -script "${CMAKE_CURRENT_LIST_DIR}/data/runs/stl12-trace.txt" -interface "${hosted}"
               -flight 3000)
    record_run(compare "compare: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off)
    # The same run's objects, for the summary: the craft the program moved, as near as ours are.
    record_run(compare-objects "compare objects: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off)
    record_run(compare-spawns "compare spawns: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off)
    # The cinematics' camera: their shots begun, held and ended at the program's passes.
    record_run(camera "compare camera: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off)
    # The hosted run's input given at its passes, and the order it left the player's craft.
    record_run(compare-inputs "inputs: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off)
    record_run(speech-spawns "compare spawns: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech)
    # Past the first speech: its handles and its playing as the program answered them.
    record_run(speech "compare: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off
               -hosted-speech)
    record_run(speech-objects "compare objects: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech)
    # The ambush's fight: the hosted program's hits given the crafts, its
    # damage, deaths and the crafts' hulls and shields against the
    # program's; and the calls past it.
    record_run(damage "compare damage: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off
               -hosted-speech -hosted-hits)
    record_run(damage-calls "compare: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet -tutorial off
               -hosted-speech -hosted-hits)
    # And the cinematic after it, the ambusher dead at the program's pass.
    record_run(damage-camera "compare camera: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech -hosted-hits)
    # The same fought by the native AI and weapons: its and their draws
    # given the hosted program's states, then its own.
    record_run(ai-damage "compare damage: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech -hosted-draws)
    # And how near each craft the program moved flies to its flight, pass for pass.
    record_run(ai-flight "compare flight: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech -hosted-draws)
    record_run(own-damage "compare damage: " stlegacy play "${game_dir}" -compare "${hosted}" -quiet
               -tutorial off -hosted-speech)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
