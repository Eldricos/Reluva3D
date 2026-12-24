# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Starfleet Academy's engine test with the game's own files: an import is
# recognised, every file in it whole and read by its reader, the data
# viewer's pages drawn, and the programs run by scripts: to a new game's
# first menu, with Direct3D to the first mission, with its commands on other
# inputs, and continuing a saved game. See docs/engines/stacademy/TESTING.md.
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
endif()

gamedata_end("${release}" "1.00")
