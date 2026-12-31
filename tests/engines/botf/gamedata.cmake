# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Birth of the Federation engine's test with the game's own files: one
# step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/botf/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/botf/TESTING.md.
#
# The game's folder (Star Trek: Birth of the Federation as Reluva imports it,
# its CD's music.snd and ENGLISH folder in it) comes from the environment
# variable named by GAME_ENV (RELUVA_BOTF), or the launcher's entry for the
# game. Without either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release    what the game is (detect)
#   content    mod profiles over the game: the files it takes with none, an
#              empty profile and a test mod (a picture of stbof.res loose, a
#              script), a rival's sound archive chosen against, the main
#              menu shown and the game run, safe mode, the game and mods
#              unchanged (botf content-check)
#   translation  a pack made from the game's text (translation-export),
#              made again, held up to the game (translation-check); and the
#              English as its own translation held up to it
#   translation-play  a made-up pack checked, its counts kept; each screen
#              Reluva plays drawn as it opens (botf
#              screens): with a made-up translation of every line, those
#              that draw the lexicon's lines drawn otherwise; with the
#              English as its own translation, as the game
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/botf/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: en-windows.
#
# Environment: RELUVA_BOTF, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding trek.exe and stbof.res")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "botf/botf: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Birth of the Federation isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(en, windows\\)")
    set(slug "en-windows")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" botf content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/${STEP}-pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        file(SHA256 "${pack}/lexicon.tsv" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}lexicon.tsv: ${sum}\n")
        record_run(again "translation:" translation-export "${game_dir}" "${pack}")
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
        # Checked against the screens' boxes: its counts kept, each problem
        # in the output.
        record_codes(out check "0;1" translation-check "${game_dir}" "${pack}" -list)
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
        run_tool(game botf screens "${game_dir}")
        run_tool(made botf screens "${game_dir}" -translation "${pack}")
        run_tool(english botf screens "${game_dir}" -translation "${pack}-english")
        string(REGEX REPLACE "Translation: [^\n]*\n" "" made_screens "${made}")
        string(REGEX REPLACE "Translation: [^\n]*\n" "" english_screens "${english}")
        if(NOT game STREQUAL english_screens)
            message(FATAL_ERROR "The English as its translation didn't draw as the game:\n${game}\n${english}")
        endif()
        # Those that draw the lexicon's lines as they open: the others draw
        # pictures, or what a saved game or a typed name gives them.
        foreach(screen options "game setup" "empire selection")
            string(REGEX MATCH "\n${screen}: [^\n]*" was "\n${game}")
            string(REGEX MATCH "\n${screen}: [^\n]*" now "\n${made_screens}")
            if(NOT was OR was STREQUAL now)
                message(FATAL_ERROR "The made-up translation didn't change ${screen}:\n${game}\n${made}")
            endif()
        endforeach()
        string(REGEX MATCHALL "Translation: [^\n]*" told "${made}")
        foreach(line IN LISTS told)
            set(record "${record}made up: ${line}\n")
        endforeach()
        foreach(run game made english)
            string(REGEX REPLACE "Translation: [^\n]*\n" "" screens "${${run}}")
            string(SHA256 sum "${screens}")
            string(SUBSTRING "${sum}" 0 16 sum)
            set(record "${record}${run} screens: ${sum}\n")
        endforeach()
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
