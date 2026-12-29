# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The iShell engine's test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/ishell/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/ishell/games/crystalkey/TESTING.md.
#
# The game's folder (The Crystal Key as Reluva imports it from its two CDs)
# comes from the environment variable named by GAME_ENV (RELUVA_CRYSTALKEY),
# or the launcher's entry for the game. Without either the step is skipped.
#
# Each step runs reluva-tool's ishell commands on the game:
#   release    what the game is (detect)
#   documents  every document parsed, its elements, events and commands
#              counted (types)
#   media      every film, picture, sound and scene decoded, each with a
#              checksum (media -v)
#   play       the whole game played without a window, from a new game to its
#              winning ending, by the moves in playthroughs/ (play), a file
#              for each part, going on from the last one's saved game
#   content    mod profiles over the game: the files it takes with none, an
#              empty profile and a test mod (its first document loose in
#              Content, a script), a rival's file chosen against, the title
#              started and the game run, safe mode, the game and mods
#              unchanged (content-check)
#   translation  a pack made from the game's text (translation-export),
#              made again, held up to the game (translation-check); and the
#              English as its own translation held up to it
#   translation-play  the whole game played as the play step plays it with
#              a made-up translation of every line (play -translation),
#              then the restore and save pages' fields printed
#              (playthroughs/translation.txt): the moves do as they did,
#              and the fields say the made-up lines; and with the English
#              as its own translation: as the game
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/ishell/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: english-1.1.
#
# Environment: RELUVA_CRYSTALKEY, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding The Crystal Key v11.exe and Content, both CDs' files in it")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "ishell/crystalkey: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "The Crystal Key isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "without its CDs")
    message(FATAL_ERROR "${game_dir} lacks the CDs' files: import the game with both CDs")
elseif(release MATCHES "\\(English, 1\\.1\\)")
    set(slug "english-1.1")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "documents")
    record_run(documents "documents" ishell types "${game_dir}")
elseif(STEP STREQUAL "media")
    record_run(media "files read" ishell media "${game_dir}" -v)
elseif(STEP STREQUAL "play")
    # Only what this test saved there before.
    set(saves "${OUTPUT}/play-saves")
    file(REMOVE "${saves}/gmsv.tab" "${saves}/gmsv.tab.times")
    foreach(part world1 ship world2 world3 world4)
        record_run(${part} "numberOfWorlds =" ishell play "${game_dir}"
                   "${CMAKE_CURRENT_LIST_DIR}/playthroughs/${part}.txt" "${saves}")
    endforeach()
    record_run(ending "102_Win" ishell play "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/playthroughs/ending.txt"
               "${saves}")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" ishell content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/${STEP}-pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        file(SHA256 "${pack}/fields.tsv" sum)
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}fields.tsv: ${sum}\n")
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
        record_run(english "translation check:" translation-check "${game_dir}" "${pack}-english")
    else()
        # Each run its own saved games, the parts going on from the last one's.
        foreach(run game made english)
            set(saves "${OUTPUT}/translation-play-${run}")
            file(REMOVE "${saves}/gmsv.tab" "${saves}/gmsv.tab.times")
            set(with)
            if(run STREQUAL "made")
                set(with -translation "${pack}")
            elseif(run STREQUAL "english")
                set(with -translation "${pack}-english")
            endif()
            set(${run})
            foreach(part world1 ship world2 world3 world4 ending translation)
                run_tool(out ishell play ${with} "${game_dir}" "${CMAKE_CURRENT_LIST_DIR}/playthroughs/${part}.txt"
                         "${saves}")
                set(${run} "${${run}}${out}")
            endforeach()
            string(REGEX MATCH "translated: [^\n]*" translated "${${run}}")
            string(REGEX REPLACE "translated: [^\n]*\n" "" ${run} "${${run}}")
            if(NOT run STREQUAL "game")
                set(record "${record}${run} ${translated}\n")
            endif()
            if(NOT ${run} MATCHES "102_Win")
                message(FATAL_ERROR "The game wasn't played to its end with the ${run} translation:\n${${run}}")
            endif()
        endforeach()
        # Its moves do as the game's: the same lines but for what the fields say.
        string(REGEX REPLACE "\n  o[A-Za-z0-9_]+: [^\n]*" "" made_moves "${made}")
        string(REGEX REPLACE "\n  o[A-Za-z0-9_]+: [^\n]*" "" game_moves "${game}")
        if(game STREQUAL made OR NOT game_moves STREQUAL made_moves)
            message(FATAL_ERROR "The made-up translation didn't play as the game, with its own fields")
        endif()
        if(NOT game STREQUAL english)
            message(FATAL_ERROR "The English as its translation didn't play as the game")
        endif()
        string(REGEX MATCHALL "\n  o[A-Za-z0-9_]+: [^\n]*" shown "${made}")
        foreach(line IN LISTS shown)
            string(STRIP "${line}" line)
            set(record "${record}made-up field: ${line}\n")
        endforeach()
        set(record "${record}the game ended\n")
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
