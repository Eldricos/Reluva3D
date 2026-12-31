# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: New Worlds' engine test with the game's own files: one step
# each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/newworlds/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests).
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_NEWWORLDS), or the launcher's entry for it: the installed game,
# holding STNW.exe, level.dat and the 24 .cat archives. Without either the
# step is skipped. Nothing is written there.
#
# Each step runs reluva-tool's newworlds commands on the game:
#   release   what the game is (detect), and Verify Game Files (verify)
#   files     every archive's directory (cat-list), and level.dat's missions
#             with the archives holding their maps (level-info)
#   formats   every model, texture, model description, font and sound in
#             the archives read (geo-survey, tex-survey, mdl-info,
#             fif-info, wav-info)
#   exe       Reluva's tables checked against STNW.exe's (exe-check)
#   play_federation, play_klingon, play_romulan
#             every mission played from that side for 600 s without a
#             screen, the player's colony left to itself; halfway, a
#             savestate loaded into a second run, which must end the same
#             (play-check -r -s <side> all 600): each mission's ending,
#             its stuck units and what it waits for, and whether the
#             savestate's run came out the same
#   content   mod profiles over the game: the files it takes with none, an
#             empty profile and a test mod (the main menu's font, a member of
#             fedgui.cat, by its name in the archive; a script), a rival's
#             level.dat chosen against, the front end loaded and the game
#             run, safe mode, the game and mods unchanged (content-check)
#   translation  a pack made from the game's text (translation-export):
#             its three tables, made again, held up to the game
#             (translation-check); and the English as its own translation
#             held up to it
#   translation-play  a made-up pack (translation-export -made-up) checked,
#             its counts kept (it has no font.ttf, so letters the fonts
#             can't build are counted, by design); then C4 and F1 played as
#             the game step plays them (game-run -m C4 -m F1): with the
#             English as a pack, every point as the game draws it; with the
#             made-up pack, the communications panel's script line drawn
#             otherwise
#   game      the game's missions (F1, K2, R8, J1, C4) played headless with
#             seeded input: the briefing, play, its panels, the Tricorder,
#             random keys and clicks, left by the quit box; a hash of every
#             frame's screen, sound and state at named points (game-run)
# A command that fails fails the step; play-check's "something's stuck"
# (3) and exe-check's and wav-info's "differences" (1) are recorded
# instead. What each prints (paths and timings taken out) is checksummed,
# with a summary line, into a record:
# tests/engines/newworlds/data/gamedata/<release>/<step>.txt; the play and
# game steps' records also have each mission's result or each point's
# hash, to show where a run first differs. The step passes when its record
# is the same as the committed one. A release with no records yet says
# "No record"; check its output, then keep it with
# RELUVA_GAMEDATA_UPDATE=1. The game step's hashes hold for one
# compiler and build type (floating point in the drawing).
#
# Environment: RELUVA_NEWWORLDS, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the installed game, holding STNW.exe and the .cat archives")

# reluva-tool run as run_tool does, but a command ending with one of
# `codes` (a list) counts as run: its output kept in OUTPUT/<step>/<name>.txt
# as record_run keeps it, in <var>, and "<name>: <checksum>", with " (exit
# <code>)" for any but 0, in the record.
function(record_codes var name codes)
    execute_process(COMMAND "${TOOL}" ${ARGN}
        OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 3500)
    string(REPLACE "${game_dir}" "<game>" out "${out}")
    string(REGEX REPLACE " in [0-9]+(\\.[0-9]+)? s" "" out "${out}")
    if(NOT rc IN_LIST codes)
        list(JOIN ARGN " " shown)
        string(REPLACE "${game_dir}" "<game>" shown "${shown}")
        string(LENGTH "${out}" length)
        if(length GREATER 4000)
            math(EXPR from "${length} - 4000")
            string(SUBSTRING "${out}" ${from} 4000 out)
        endif()
        message(FATAL_ERROR "reluva-tool ${shown} failed (${rc}):\n${out}")
    endif()
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    if(EXISTS "${dir}/${name}.txt")
        file(RENAME "${dir}/${name}.txt" "${dir}/${name}.previous.txt")
    endif()
    file(WRITE "${dir}/${name}.txt" "${out}")
    string(SHA256 sum "${out}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(line "${name}: ${sum}")
    if(NOT rc EQUAL 0)
        string(APPEND line " (exit ${rc})")
    endif()
    set(record "${record}${line}\n" PARENT_SCOPE)
    set(${var} "${out}" PARENT_SCOPE)
endfunction()

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "newworlds/newworlds: ([^\n]*) \\(([a-z][a-z]), windows\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Trek: New Worlds isn't found in ${game_dir} (or isn't a release Reluva knows):\n"
                        "${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
set(slug "english")
if(NOT CMAKE_MATCH_2 STREQUAL "en")
    set(slug "${CMAKE_MATCH_2}")
endif()

# The archives, in name order, and the files beside them, found in any case.
file(GLOB entries "${game_dir}/*")
list(SORT entries)
set(cats "")
set(exe "")
set(level_dat "")
foreach(path IN LISTS entries)
    get_filename_component(leaf "${path}" NAME)
    string(TOLOWER "${leaf}" leaf)
    if(IS_DIRECTORY "${path}")
        continue()
    elseif(leaf MATCHES "\\.cat$")
        list(APPEND cats "${path}")
    elseif(leaf STREQUAL "stnw.exe")
        set(exe "${path}")
    elseif(leaf STREQUAL "level.dat")
        set(level_dat "${path}")
    endif()
endforeach()
if(NOT cats)
    message(FATAL_ERROR "No .cat archives in ${game_dir}")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    record_run(verify "all there|missing|damaged" newworlds verify "${game_dir}")
elseif(STEP STREQUAL "files")
    foreach(cat IN LISTS cats)
        get_filename_component(leaf "${cat}" NAME_WE)
        string(TOLOWER "${leaf}" leaf)
        record_run(cat-${leaf} "" newworlds cat-list "${cat}")
    endforeach()
    if(level_dat STREQUAL "")
        message(FATAL_ERROR "No level.dat in ${game_dir}")
    endif()
    record_run(levels "levels$" newworlds level-info "${level_dat}" ${cats})
elseif(STEP STREQUAL "formats")
    record_run(models "models, " newworlds geo-survey ${cats})
    record_run(textures "" newworlds tex-survey ${cats})
    foreach(cat IN LISTS cats)
        get_filename_component(leaf "${cat}" NAME_WE)
        string(TOLOWER "${leaf}" leaf)
        record_codes(out mdl-${leaf} "0;1" newworlds mdl-info "${cat}")
        record_run(fonts-${leaf} "font entries" newworlds fif-info "${cat}")
        record_codes(out sounds-${leaf} "0;1" newworlds wav-info "${cat}")
        string(REGEX MATCH "[0-9]+ sounds [^\n]*" sounds "${out}")
        if(sounds)
            set(record "${record}  ${sounds}\n")
        endif()
    endforeach()
elseif(STEP STREQUAL "exe")
    if(exe STREQUAL "")
        message(FATAL_ERROR "No STNW.exe in ${game_dir}")
    endif()
    record_codes(out exe "0;1" newworlds exe-check "${exe}" ${cats})
    string(REGEX MATCH "[0-9]+ tables checked, [0-9]+ differences" checked "${out}")
    set(record "${record}  ${checked}\n")
elseif(STEP MATCHES "^play_(federation|klingon|romulan)$")
    if(CMAKE_MATCH_1 STREQUAL "federation")
        set(side F)
    elseif(CMAKE_MATCH_1 STREQUAL "klingon")
        set(side K)
    else()
        set(side R)
    endif()
    record_codes(out play "0;3" newworlds play-check -r -s ${side} all 600 ${cats})
    # Each mission's line, and its savestate's: "F1 (F): running, 0 stuck,
    # 2 waiting" (its ";" a ","), "savestate: loaded halfway, the same at
    # the end".
    string(REPLACE ";" "," flat "${out}")
    string(REPLACE "\n" ";" lines "${flat}")
    foreach(l IN LISTS lines)
        if(l MATCHES "^== (.*)$")
            set(record "${record}  ${CMAKE_MATCH_1}\n")
        elseif(l MATCHES "^ +(savestate: .*)$")
            set(record "${record}  ${CMAKE_MATCH_1}\n")
        endif()
    endforeach()
elseif(STEP STREQUAL "content")
    record_run(content "content check:" newworlds content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/${STEP}-pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        foreach(name strings.tsv missions.tsv reluva.tsv)
            file(SHA256 "${pack}/${name}" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            set(record "${record}${name}: ${sum}\n")
        endforeach()
        record_run(again "translation:" translation-export "${game_dir}" "${pack}")
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
        record_codes(out check "0;1" translation-check "${game_dir}" "${pack}")
        string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
        foreach(line IN LISTS counts)
            string(STRIP "${line}" line)
            set(record "${record}check: ${line}\n")
        endforeach()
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
        record_run(english "translation check:" translation-check "${game_dir}" "${pack}-english")
    else()
        foreach(run game made english)
            if(run STREQUAL "game")
                set(using "")
            elseif(run STREQUAL "made")
                set(using --translation "${pack}")
            else()
                set(using --translation "${pack}-english")
            endif()
            run_tool(out newworlds game-run -m C4 -m F1 ${using} "${game_dir}")
            string(REGEX MATCHALL "[^\n]* [0-9]+ [0-9a-f]+\n" points "${out}")
            string(REPLACE ";" "" points "${points}")
            set(${run}_points "${points}")
            string(REGEX MATCH "Translation: [^\n]*lines shown" told "${out}")
            if(told)
                string(REPLACE "${pack}" "<pack>" told "${told}")
                set(record "${record}${run}: ${told}\n")
            endif()
        endforeach()
        if(NOT english_points STREQUAL game_points)
            message(FATAL_ERROR "The English as a pack drew otherwise than the game:\n${game_points}\n${english_points}")
        endif()
        string(REGEX MATCH "C4-panels [^\n]*" was "${game_points}")
        string(REGEX MATCH "C4-panels [^\n]*" now "${made_points}")
        if(NOT was OR was STREQUAL now)
            message(FATAL_ERROR "The made-up pack left C4's communications panel as the game draws it")
        endif()
        foreach(run game made)
            string(REPLACE "\n" ";" lines "${${run}_points}")
            foreach(l IN LISTS lines)
                if(l)
                    set(record "${record}${run}: ${l}\n")
                endif()
            endforeach()
        endforeach()
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
elseif(STEP STREQUAL "game")
    record_run(game "points, " newworlds game-run "${game_dir}")
    # Each point's line: "F1-play 207 ef87936604180f4f".
    file(READ "${OUTPUT}/${STEP}/game.txt" out)
    string(REGEX MATCHALL "[^\n]* [0-9]+ [0-9a-f]+\n" points "${out}")
    foreach(p IN LISTS points)
        set(record "${record}  ${p}")
    endforeach()
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
