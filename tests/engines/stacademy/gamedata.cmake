# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Starfleet Academy's engine test with the game's own files: an import is
# recognised, every file in it whole and read by its reader, the data
# viewer's pages drawn, and the programs run by scripts: to a new game's
# first menu, with Direct3D to the first mission, with its commands on other
# inputs, continuing a saved game, and a network game between two copies. See docs/engines/stacademy/TESTING.md.
include("${HELPERS}")
gamedata_begin("an import of the game, holding sfa.exe and the folders cd1 to cd5")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "stacademy/stacademy: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Starfleet Academy wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "" stacademy files "${game_dir}")
    record_run(verify "whole" stacademy verify "${game_dir}")
elseif(STEP STREQUAL "files")
    # Every sound, film, picture, model and script decoded, with sums of what came of them.
    set(record "")
    record_run(check "0 can't be read" stacademy check "${game_dir}")
elseif(STEP STREQUAL "viewer")
    set(out "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${out}")
    set(record "")
    record_run(objects "" stacademy page "${game_dir}" objects "${out}/objects.png" =ENT_DEF right = .)
    record_run(films "" stacademy page "${game_dir}" films "${out}/films.png" =1STU.MVE wait500)
    record_run(pictures "" stacademy page "${game_dir}" pictures "${out}/pictures.png" =FONT0.AAF down)
    record_run(sounds "" stacademy page "${game_dir}" sounds "${out}/sounds.png" =EX2_S space wait1000)
    record_run(text "" stacademy page "${game_dir}" text "${out}/text.png" =M01X.INT right)
    foreach(page IN ITEMS objects films pictures sounds text)
        record_file(${page}.png "${out}/${page}.png")
    endforeach()
elseif(STEP STREQUAL "run")
    # A fixed clock, so the files opened, when, and the pictures repeat.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(new_game "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/new-game.txt" -files
        -save "${out}/save" -shots "${out}")
    foreach(shot IN ITEMS menu film save)
        file(SHA256 "${out}/${shot}.png" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}${shot}: ${sum}\n")
    endforeach()
elseif(STEP STREQUAL "direct3d")
    # The Direct3D program, to the first mission's opening: a textured ship.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(mission "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/direct3d.txt" -files
        -save "${out}/save" -shots "${out}" -program sfad3d.exe)
    file(SHA256 "${out}/ship.png" sum)
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}ship: ${sum}\n")
elseif(STEP STREQUAL "controls")
    # The game's keys as the launcher lists them, and commands given by
    # other inputs on the first mission's bridge.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(keys "0 not the launcher's defaults; written back, the file is the same" stacademy keys "${game_dir}")
    record_run(bridge "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/controls.txt"
        -save "${out}/save" -shots "${out}" -bind turn_left=key:J -bind red_alert=pad:GamepadFaceRight
        -bind alert=mouse:left -bind zoom_in=key:N)
    foreach(shot IN ITEMS red menu zoomed turned)
        file(SHA256 "${out}/${shot}.png" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}${shot}: ${sum}\n")
    endforeach()
elseif(STEP STREQUAL "continue")
    # A new game's own save, put in a slot as the Save Game page would, continued.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(new_game "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/new-save.txt"
        -save "${out}/save" -shots "${out}")
    file(RENAME "${out}/save/savegame/saveg99.sav" "${out}/save/savegame/saveg01.sav")
    record_run(continued "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/continue.txt"
        -save "${out}/save" -shots "${out}" -continue 1)
    file(SHA256 "${out}/continued.png" sum)
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}continued: ${sum}\n")
elseif(STEP MATCHES "^missions[12]$")
    # Each mission from the Missions page, which lists those of a new game's
    # save whose bits are set: its bridge, and where warping takes it. In
    # halves, four at once, so that each step takes under a minute. CMake
    # pipes each one's output to the next, which may have ended: so -log.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}")
    file(MAKE_DIRECTORY "${out}/save")
    set(record "")
    record_run(new_game "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/new-save.txt"
        -save "${out}/save" -shots "${out}")
    # In the order of their bits.
    set(missions m01 m02 m12 m13 m05 m06 m07 m09 m08 m14 m17 m15 m16 m18 m19 m20 m21 m22 m23 m26 m28 m29)
    if(STEP STREQUAL "missions1")
        set(first 0)
    else()
        set(first 11)
    endif()
    math(EXPR last "${first} + 10")
    set(commands "")
    set(count 0)
    foreach(bit RANGE ${first} ${last})
        list(GET missions ${bit} mission)
        file(MAKE_DIRECTORY "${out}/${mission}/savegame")
        # Bit 22 is Create Mission's, which the menu has from the start.
        math(EXPR available "(1 << 22) | (1 << ${bit})")
        execute_process(
            COMMAND "${TOOL}" stacademy save "${out}/save/savegame/saveg99.sav"
                "${out}/${mission}/savegame/saveg99.sav" avMissions=${available}
            COMMAND_ERROR_IS_FATAL ANY)
        list(APPEND commands COMMAND "${TOOL}" stacademy run "${game_dir}"
            "${CMAKE_CURRENT_LIST_DIR}/data/mission.txt" -save "${out}/${mission}" -shots "${out}/${mission}"
            -log "${out}/${mission}/log.txt")
        math(EXPR count "${count} + 1")
        if(count EQUAL 4 OR bit EQUAL last)
            execute_process(${commands} RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE output)
            if(NOT results MATCHES "^0(;0)*$")
                message(FATAL_ERROR "Up to ${mission}: ${results}: see ${out}\n${output}")
            endif()
            set(commands "")
            set(count 0)
        endif()
    endforeach()
    foreach(bit RANGE ${first} ${last})
        list(GET missions ${bit} mission)
        foreach(shot IN ITEMS bridge away)
            file(SHA256 "${out}/${mission}/${shot}.png" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            set(record "${record}${mission} ${shot}: ${sum}\n")
        endforeach()
    endforeach()
elseif(STEP STREQUAL "network")
    # A Neo Anarchy game hosted with nobody else there, which repeats: its
    # packets, the players' list, and a message on the bridge.
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}")
    file(MAKE_DIRECTORY "${out}/alone" "${out}/host" "${out}/join")
    set(record "")
    record_run(alone "" stacademy run "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/data/network-alone.txt"
        -save "${out}/alone" -shots "${out}" -net -netaddr 127.0.0.21 -broadcast 127.0.0.22
        -netlog "${out}/alone.net")
    foreach(file IN ITEMS alone.net lobby.png message.png)
        file(SHA256 "${out}/${file}" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}${file}: ${sum}\n")
    endforeach()
    # Then two copies in real time, side by side (CMake runs both at once):
    # one hosts, the other joins, and each has to hear of the other's ship.
    set(play "${TOOL}" stacademy run "${game_dir}")
    set(net -realtime -net -broadcast 127.0.0.23 -broadcast 127.0.0.24)
    execute_process(
        COMMAND ${play} "${CMAKE_CURRENT_LIST_DIR}/data/network-host.txt" ${net} -netaddr 127.0.0.23
            -save "${out}/host" -shots "${out}" -netlog "${out}/host.net"
            -log "${out}/host.txt"
        COMMAND ${play} "${CMAKE_CURRENT_LIST_DIR}/data/network-join.txt" ${net} -netaddr 127.0.0.24
            -save "${out}/join" -shots "${out}" -netlog "${out}/join.net"
            -log "${out}/join.txt"
        RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE output)
    if(NOT results STREQUAL "0;0")
        message(FATAL_ERROR "Two copies together: ${results}: see ${out}\n${output}")
    endif()
    foreach(copy IN ITEMS "host 127.0.0.24" "join 127.0.0.23")
        separate_arguments(copy)
        list(GET copy 0 name)
        list(GET copy 1 other)
        file(STRINGS "${out}/${name}.net" ships REGEX "^[0-9]+ < [0-9]+ ${other}:25670 85 ")
        list(LENGTH ships count)
        if(count LESS 50)
            message(FATAL_ERROR "The ${name}'s copy heard of the other's ship ${count} times: see ${out}")
        endif()
    endforeach()
    set(record "${record}two copies: each heard of the other's ship\n")
endif()

gamedata_end("${release}" "1.00")
