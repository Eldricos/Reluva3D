# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Clue engine's test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/clue/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/clue/TESTING.md.
#
# The game's folder (Clue: Murder at Boddy Mansion installed: the one
# holding Clue.exe and Data/Classic; or its CD, or a copy of it) comes from
# the environment variable named by GAME_ENV (RELUVA_CLUE). Without it the
# step is skipped. An install holds one language's game, US or UK English;
# the CD holds both, and the files, play and viewer steps run for each.
#
# Each step runs reluva-tool's clue commands on the game:
#   release  what the game is (detect)
#   files    every image, animation, object and dialog read, the mansion
#            built from clue.lvl, and every picture the dialogs name
#            found (check)
#   levels   clue.lvl's placements, each one (level -v)
#   boards   the board it lays out, and 200 games of computer players on
#            it, the same games every time (board)
#   play     the game itself, headless: the intro, a new game of a person
#            and two computer players set up in the menus, the deal, the
#            game saved from the Esc menu, left, and loaded again; a
#            checksum of every screen shown and of the saved game (game-run)
#   viewer   the data viewer, headless, as reluva-viewer runs it: every
#            page, a few keys on each, then Esc; a checksum of every screen
#            shown, and its titles (viewer-run)
#   content  mod profiles over the game: the files it takes with none, an
#            empty profile and a test mod (a copy of a resource file, a
#            script), a rival's file chosen against, runs to its menus,
#            safe mode, the game and mods unchanged (content-check)
#   translation  a pack made from each language's text (translation-export
#            -game), its tables checksummed, made again over itself, and
#            held up to the game (translation-check); and the English as
#            its own translation held up to it: what the game's own text
#            has that its fonts can't draw
#   translation-play  a made-up translation of every line held up to the
#            game, then played as the play step plays (game-run
#            -translation): its screens not the game's, and those of the
#            English as its own translation the game's own
# A command that fails fails the step. What each prints (paths and timings
# taken out) is checksummed, with a summary line, into a record:
# tests/engines/clue/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on
# Linux: english-2.2 (the US install patched to 2.2), english-2.0 (the US
# install) and 2.0-cd (the CD, both languages); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (docs/engines/clue/TESTING.md).
#
# Environment: RELUVA_CLUE, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding Clue.exe")

# What the game is: the record's folder is named after it. An install is
# one language's; the CD holds both, and each step runs for each.
run_tool(detected detect "${game_dir}")
string(REGEX MATCHALL "clue/clue(-uk)?: [^\n]*" games "${detected}")
if(NOT games)
    message(FATAL_ERROR "Clue isn't found in ${game_dir}:\n${detected}")
endif()
set(languages "")
set(releases "")
foreach(game IN LISTS games)
    string(REGEX MATCH "clue/(clue|clue-uk): (.*)" found "${game}")
    list(APPEND languages "${CMAKE_MATCH_1}")
    list(APPEND releases "${CMAKE_MATCH_2}")
endforeach()
list(GET releases 0 release)
if(release MATCHES "2\\.0, CD\\)")
    set(slug "2.0-cd")
else()
    if(languages STREQUAL "clue-uk")
        set(slug "uk-english")
    else()
        set(slug "english")
    endif()
    if(release MATCHES "2\\.2\\)")
        string(APPEND slug "-2.2")
    elseif(release MATCHES "2\\.0\\)")
        string(APPEND slug "-2.0")
    else()
        set(slug "unknown-release")
    endif()
endif()

# clue.lvl: an install's Data/Classic/Levels, the CD's Data/LangIndepend/Levels.
file(GLOB_RECURSE levels "${game_dir}/*")
set(level "")
foreach(path IN LISTS levels)
    get_filename_component(leaf "${path}" NAME)
    string(TOLOWER "${leaf}" leaf)
    if(leaf STREQUAL "clue.lvl")
        set(level "${path}")
    endif()
endforeach()

if(STEP STREQUAL "release")
    foreach(r IN LISTS releases)
        set(record "${record}release: ${r}\n")
    endforeach()
elseif(STEP STREQUAL "files")
    foreach(language IN LISTS languages)
        if(language STREQUAL "clue-uk")
            record_run(files-uk "pictures they name" clue check "${game_dir}" -uk)
        else()
            record_run(files "pictures they name" clue check "${game_dir}")
        endif()
    endforeach()
elseif(STEP STREQUAL "levels" OR STEP STREQUAL "boards")
    if(level STREQUAL "")
        message(FATAL_ERROR "No clue.lvl in ${game_dir}")
    endif()
    if(STEP STREQUAL "levels")
        record_run(levels "placements" clue level "${level}" -v)
    else()
        record_run(boards "games:" clue board "${level}" 200)
    endif()
elseif(STEP STREQUAL "play")
    foreach(language IN LISTS languages)
        if(language STREQUAL "clue-uk")
            record_run(play-uk "screens:" clue game-run "${game_dir}" -uk)
        else()
            record_run(play "screens:" clue game-run "${game_dir}")
        endif()
    endforeach()
elseif(STEP STREQUAL "viewer")
    foreach(language IN LISTS languages)
        if(language STREQUAL "clue-uk")
            record_run(viewer-uk "left by:" clue viewer-run "${game_dir}" -uk)
        else()
            record_run(viewer "left by:" clue viewer-run "${game_dir}")
        endif()
    endforeach()
elseif(STEP STREQUAL "content")
    record_run(content "content check:" clue content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    foreach(language IN LISTS languages)
        set(pack "${OUTPUT}/${STEP}-${language}")
        file(REMOVE_RECURSE "${pack}" "${pack}-english")
        if(STEP STREQUAL "translation")
            record_run(${language}-export "translation:" translation-export "${game_dir}" "${pack}" -language fr
                -game ${language})
            file(GLOB tables RELATIVE "${pack}" "${pack}/*.tsv")
            list(SORT tables)
            foreach(name IN LISTS tables)
                file(SHA256 "${pack}/${name}" sum)
                string(SUBSTRING "${sum}" 0 16 sum)
                set(record "${record}${language} ${name}: ${sum}\n")
            endforeach()
            record_run(${language}-again "translation:" translation-export "${game_dir}" "${pack}" -game ${language})
            record_run(${language}-check "translation check:" translation-check "${game_dir}" "${pack}"
                -game ${language})
        else()
            record_run(${language}-export "made up:" translation-export "${game_dir}" "${pack}" -language qps
                -made-up -game ${language})
        endif()
        # The English as its translation: each line's translation cell its
        # English, in a copy of the pack.
        file(GLOB tables RELATIVE "${pack}" "${pack}/*")
        foreach(name IN LISTS tables)
            file(READ "${pack}/${name}" table)
            # subtitles.tsv has a sound, a span and a speaker before its English.
            if(name STREQUAL "subtitles.tsv")
                string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*"
                    "\n\\1\t\\2" table "${table}")
            elseif(name MATCHES "\\.tsv$")
                string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                    table "${table}")
            endif()
            file(WRITE "${pack}-english/${name}" "${table}")
        endforeach()
        # The check's counts: a made-up pack has letters Windows-1252
        # hasn't got and lines too long, by design, and the game's own
        # text letters its fonts lack, so its exit isn't the step's.
        if(STEP STREQUAL "translation")
            set(checked "${pack}-english")
        else()
            set(checked "${pack}")
        endif()
        execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${checked}" -game ${language}
            OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
        if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
            message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
        endif()
        string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
        foreach(line IN LISTS counts)
            string(STRIP "${line}" line)
            set(record "${record}${language} check: ${line}\n")
        endforeach()
        if(STEP STREQUAL "translation-play")
            if(language STREQUAL "clue-uk")
                set(uk -uk)
            else()
                set(uk "")
            endif()
            set(screens "")
            foreach(run game made-up english)
                if(run STREQUAL "game")
                    run_tool(out clue game-run "${game_dir}" ${uk})
                elseif(run STREQUAL "made-up")
                    run_tool(out clue game-run "${game_dir}" ${uk} -translation "${pack}")
                    string(REGEX MATCH "translated: [^\n]*" translated "${out}")
                    set(record "${record}${language} ${translated}\n")
                else()
                    run_tool(out clue game-run "${game_dir}" ${uk} -translation "${pack}-english")
                endif()
                string(REGEX MATCH "screens: [0-9]+ [0-9a-f]+" shown "${out}")
                list(APPEND screens "${shown}")
                set(record "${record}${language} ${run}: ${shown}\n")
            endforeach()
            list(GET screens 0 game)
            list(GET screens 1 made)
            list(GET screens 2 english)
            if(game STREQUAL made)
                message(FATAL_ERROR "The made-up translation showed the game's own screens (${language})")
            endif()
            if(NOT game STREQUAL english)
                message(FATAL_ERROR "The English as its translation showed other screens (${language}): ${english}, "
                    "not ${game}")
            endif()
        endif()
        file(REMOVE_RECURSE "${pack}" "${pack}-english")
    endforeach()
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
