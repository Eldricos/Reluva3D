# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Phoenix VR engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/phoenixvr/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/phoenixvr/games/shmummy/TESTING.md.
#
# The game's folder (The Mystery of the Mummy installed, or its CD's game
# folder: the one holding game.exe and Script.lst) comes from the
# environment variable named by GAME_ENV (RELUVA_SHMUMMY), or the launcher's
# entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool's phoenixvr commands on the game:
#   release   what the game is (detect)
#   files     every Targa picture, WAV sound and text list read, each with a
#             checksum of what it reads as (files-check -v)
#   scripts   every script read, each warp's files looked for, the commands
#             counted (script-check)
#   pictures  every VR picture and the frames of its animations decoded, each
#             with a checksum (vr-check -v)
#   movies    every movie's frames and sound decoded, each with a checksum
#             (4xm-check -v)
#   play      the whole game played without a window, from a new game to
#             Exit_Game, by the moves in playthroughs/level1.txt to level5.txt
#             (play), saying what each move changed
#   content   mod profiles over the game: the files it takes with none, an
#             empty profile and a test mod (a copy of a picture, a script), a
#             rival's file chosen against, the main menu opened and the game
#             run through its logos, safe mode, the game and mods unchanged
#             (content-check)
#   translation  a pack made from the game's text (translation-export),
#             made again, held up to the game (translation-check); and the
#             English as its own translation held up to it: the messages
#             the frame can't hold in the game's own words
#   translation-play  the whole game played as the play step plays it with
#             a made-up translation of every line (play -translation): the
#             moves do as they did, and the messages are the made-up ones;
#             and with the English as its own translation: as the game
# A command that fails fails the step. What each prints (paths and timings
# taken out) is checksummed, with a summary line, into a record:
# tests/engines/phoenixvr/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: english (the English Windows CD's game folder, installed or not);
# make others with RELUVA_GAMEDATA_UPDATE=1, and check them.
#
# Environment: RELUVA_SHMUMMY, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding game.exe and Script.lst")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "phoenixvr/shmummy: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "The Mystery of the Mummy isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English\\)")
    set(slug "english")
else()
    set(slug "unknown-release")
endif()

set(moves "${CMAKE_CURRENT_LIST_DIR}/playthroughs")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "pictures," phoenixvr files-check "${game_dir}" -v)
elseif(STEP STREQUAL "scripts")
    record_run(scripts "" phoenixvr script-check "${game_dir}")
elseif(STEP STREQUAL "pictures")
    record_run(pictures "pictures," phoenixvr vr-check "${game_dir}" -v)
elseif(STEP STREQUAL "movies")
    record_run(movies "movies," phoenixvr 4xm-check "${game_dir}" -v)
elseif(STEP STREQUAL "play")
    record_run(play "the game ended" phoenixvr play "${game_dir}" level1
               "${moves}/level1.txt" "${moves}/level2.txt" "${moves}/level3.txt" "${moves}/level4.txt"
               "${moves}/level5.txt")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" phoenixvr content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/${STEP}-pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        file(GLOB tables RELATIVE "${pack}" "${pack}/*.tsv")
        list(SORT tables)
        foreach(name IN LISTS tables)
            file(SHA256 "${pack}/${name}" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            set(record "${record}${name}: ${sum}\n")
        endforeach()
        record_run(again "translation:" translation-export "${game_dir}" "${pack}")
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    endif()
    # The English as its translation: each line's translation cell its English.
    file(GLOB tables RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS tables)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    if(STEP STREQUAL "translation")
        # Its counts: the English has two messages longer than the frame, so its exit isn't the step's.
        execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${pack}-english" -list
            OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
        if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
            message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
        endif()
        string(REGEX MATCHALL "(^|\n)([a-z][^\n]*: [0-9]+|  [^\n]*lines, the [^\n]*)" counts "${out}")
        foreach(line IN LISTS counts)
            string(STRIP "${line}" line)
            set(record "${record}english check: ${line}\n")
        endforeach()
    else()
        set(levels "${moves}/level1.txt" "${moves}/level2.txt" "${moves}/level3.txt" "${moves}/level4.txt"
            "${moves}/level5.txt")
        run_tool(game phoenixvr play "${game_dir}" level1 ${levels})
        run_tool(made phoenixvr play -translation "${pack}" "${game_dir}" level1 ${levels})
        run_tool(english phoenixvr play -translation "${pack}-english" "${game_dir}" level1 ${levels})
        foreach(run made english)
            string(REGEX MATCH "translated: [^\n]*" translated "${${run}}")
            string(REGEX REPLACE "translated: [^\n]*\n" "" ${run} "${${run}}")
            set(record "${record}${run} ${translated}\n")
            if(NOT ${run} MATCHES "the game ended")
                message(FATAL_ERROR "The game wasn't played to its end with the ${run} translation:\n${${run}}")
            endif()
        endforeach()
        # Its moves do as the game's: the same lines but for what the messages say.
        string(REGEX REPLACE "\n  \"[^\n]*" "" made_moves "${made}")
        string(REGEX REPLACE "\n  \"[^\n]*" "" game_moves "${game}")
        if(game STREQUAL made OR NOT game_moves STREQUAL made_moves)
            message(FATAL_ERROR "The made-up translation didn't play as the game, with its own messages")
        endif()
        if(NOT game STREQUAL english)
            message(FATAL_ERROR "The English as its translation didn't play as the game")
        endif()
        string(SHA256 sum "${made}")
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}made-up play: ${sum}\nthe game ended\n")
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
