# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Angel Game Engine's test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/age/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/age/games/mm2/TESTING.md.
#
# The game's folder (Midtown Madness 2 installed: the one holding
# Midtown2.exe and mm2core.ar) comes from the environment variable named by
# GAME_ENV (RELUVA_MM2). Without it the step is skipped.
#
# Each step runs reluva-tool's age commands on the game:
#   release  what the game is (detect)
#   archives every archive's files listed (ar-list)
#   files    every texture, model, city, road map, placement list, path
#            set and visibility file read; those it can't, named (check)
#   cars     every car driven on a flat plane by Reluva's simulation, and
#            ranked against the game's figures for it (cars)
#   play     the game itself, headless: the opening skipped, the race
#            screen (which says it needs 3D) left; a checksum of every
#            screen shown, and its titles (game-run)
#   viewer   the data viewer, headless, as reluva-viewer runs it: its
#            pages in turn, a few keys on the textures and the files, then
#            Esc; a checksum of every screen shown, and its titles
#            (viewer-run)
#   translation  a pack exported (translation-export -language fr), its
#            tables' checksums, exported again, and the English as its
#            translation checked (translation-check)
#   translation-play  a made-up pack (translation-export -made-up) checked,
#            then the race picker and the garage drawn without it, with it
#            and with the English as a pack (menus): the made-up pack's
#            differ, the English's are the game's
#   content  the game under mod profiles of a content system of its own,
#            started as the launcher starts them: what an empty profile, a
#            test mod (imported from a package, with a rival's files chosen
#            against) and safe mode play against no profile, the game run
#            with the first two, and the install and mods unchanged after
#            (content-check)
# A command that fails fails the step. What each prints (paths and timings
# taken out) is checksummed, with a summary line, into a record:
# tests/engines/age/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on
# Linux: en (the English release); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (docs/engines/age/games/mm2/TESTING.md).
#
# Environment: RELUVA_MM2, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Midtown2.exe and mm2core.ar")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "age/mm2: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Midtown Madness 2 isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(en, windows\\)")
    set(slug "en")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "archives")
    # The archives (*.ar) beside the game, in name order, any letter case.
    file(GLOB entries "${game_dir}/*")
    set(archives "")
    foreach(path IN LISTS entries)
        get_filename_component(leaf "${path}" NAME)
        string(TOLOWER "${leaf}" lower)
        if(lower MATCHES "\\.ar$")
            list(APPEND archives "${lower}|${path}")
        endif()
    endforeach()
    list(SORT archives)
    foreach(entry IN LISTS archives)
        string(REPLACE "|" ";" parts "${entry}")
        list(GET parts 0 name)
        list(GET parts 1 path)
        record_run("${name}" "files" age ar-list "${path}")
    endforeach()
elseif(STEP STREQUAL "files")
    record_run(files "files read:" age check "${game_dir}")
elseif(STEP STREQUAL "cars")
    record_run(cars "rank agreement" age cars "${game_dir}")
elseif(STEP STREQUAL "play")
    record_run(play "screens:" age game-run "${game_dir}")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" age content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "viewer")
    record_run(viewer "left by:" age viewer-run "${game_dir}")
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
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    endif()
    # The English as its translation: each line's translation cell its
    # English, in a copy of the pack.
    file(GLOB files RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS files)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    # The check's counts: the made-up pack has letters Reluva's font lacks
    # (it has no font.ttf), by design, so its exit isn't the step's.
    if(STEP STREQUAL "translation")
        set(checked "${pack}-english")
    else()
        set(checked "${pack}")
    endif()
    execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${checked}"
        OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
    if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
        message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
    endif()
    string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
    foreach(line IN LISTS counts)
        string(STRIP "${line}" line)
        set(record "${record}check: ${line}\n")
    endforeach()
    if(STEP STREQUAL "translation-play")
        # The race picker and the garage as the game draws them, with the
        # made-up pack and with the English as a pack: the made-up pack's
        # differ, the English's are the game's.
        set(sums "")
        foreach(run game made-up english)
            if(run STREQUAL "game")
                set(using "")
            elseif(run STREQUAL "made-up")
                set(using -translation "${pack}")
            else()
                set(using -translation "${pack}-english")
            endif()
            run_tool(out age menus "${game_dir}" ${using})
            string(REGEX MATCH "races: ([0-9a-f]+)\ngarage: ([0-9a-f]+)" drawn "${out}")
            if(NOT drawn)
                message(FATAL_ERROR "No menus from the ${run} run:\n${out}")
            endif()
            set(screens "${CMAKE_MATCH_1}/${CMAKE_MATCH_2}")
            set(drawn "races ${CMAKE_MATCH_1}, garage ${CMAKE_MATCH_2}")
            string(REGEX MATCH "Translation: [^\n]*lines shown" told "${out}")
            if(told)
                string(REPLACE "${pack}" "<pack>" told "${told}")
                set(record "${record}${run}: ${told}\n")
            endif()
            list(APPEND sums "${screens}")
            set(record "${record}${run}: ${drawn}\n")
        endforeach()
        list(GET sums 0 game)
        list(GET sums 1 made_up)
        list(GET sums 2 english)
        string(REPLACE "/" ";" game_screens "${game}")
        string(REPLACE "/" ";" made_screens "${made_up}")
        foreach(i 0 1)
            list(GET game_screens ${i} a)
            list(GET made_screens ${i} b)
            if(a STREQUAL b)
                message(FATAL_ERROR "The made-up pack left a menu screen as the game draws it")
            endif()
        endforeach()
        if(NOT english STREQUAL game)
            message(FATAL_ERROR "The English as a pack drew the menus otherwise than the game")
        endif()
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
