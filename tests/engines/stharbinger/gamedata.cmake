# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Harbinger's engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by reluva_add_gamedata_test
# in src/engines/stharbinger/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests).
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_STHARBINGER): anything the launcher takes, a CD, both CDs side by
# side, an install, or Reluva's import of them. Without it the step is
# skipped.
#
# Each step runs reluva-tool's stharbinger commands on the game:
#   release        what the game is (detect), and its parts and files (files)
#   info           its scenes with the files each finds, dialogues, credits
#   scripts        every scene and dialogue script listed (script, dialogue)
#   conversations  every conversation played through three times, replies
#                  picked at random (conversations)
#   content        mod profiles over the game: the files it reads with none,
#                  an empty profile and a test mod (DS9.LCC with a line more,
#                  from a package), a rival's files left out by choices, a
#                  script, runs of the game, safe mode, the game and mods
#                  unchanged (content-check)
#   translation    a pack made from the game's text (translation-export), its
#                  tables checksummed, made again over itself, and held up to
#                  the game (translation-check)
#   translation-play  a made-up translation of every line, held up to the
#                  game; every conversation played with it, the labels shown
#                  counted (conversations); shots of a reply menu, the game
#                  menu's question and the credits with it, with the game's
#                  English as its own translation and without either (shots)
# A command that fails fails the step. What each prints (paths taken out) is
# checksummed, with a summary line, into a record:
# tests/engines/stharbinger/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# both-discs (the English release, made on Linux); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (docs/engines/stharbinger/TESTING.md).
#
# Environment: RELUVA_STHARBINGER, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("a CD, both CDs side by side, or an install")

# What the game is: the record's folder is named after it ("both-discs", or
# "disc-1" when the folder holds only disc 1).
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "stharbinger/ds9harbinger: ([^\n]*) \\([a-z][a-z], dos\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Harbinger isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
set(slug "both-discs")
if(release MATCHES "\\(disc ([12])\\)")
    set(slug "disc-${CMAKE_MATCH_1}")
endif()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    record_run(files "" stharbinger files "${game_dir}")
elseif(STEP STREQUAL "info")
    record_run(info "lines of credits" stharbinger info "${game_dir}")
elseif(STEP STREQUAL "scripts")
    set(out "${OUTPUT}/${STEP}/listings")
    file(REMOVE_RECURSE "${out}")
    record_run(script "symbol arguments named" stharbinger script "${game_dir}" "${out}")
    record_file(summary "${out}/summary.txt")
    record_run(dialogue "conversations" stharbinger dialogue "${game_dir}" "${out}/dialogue")
    record_file(dialogue.txt "${out}/dialogue/dialogue.txt")
elseif(STEP STREQUAL "conversations")
    record_run(conversations "conversations played" stharbinger conversations "${game_dir}" 3)
elseif(STEP STREQUAL "content")
    record_run(content "content check:" stharbinger content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation")
    set(pack "${OUTPUT}/translation-pack")
    file(REMOVE_RECURSE "${pack}")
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
    file(REMOVE_RECURSE "${pack}")
elseif(STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/made-up-pack")
    set(english "${OUTPUT}/english-pack")
    file(REMOVE_RECURSE "${pack}" "${english}")
    record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    # The check's counts: the made-up pack has letters Windows-1252 hasn't
    # got, and lines too long, by design, so its exit isn't the step's.
    execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${pack}"
        OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
    if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
        message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
    endif()
    string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
    foreach(line IN LISTS counts)
        string(STRIP "${line}" line)
        if(NOT line MATCHES "^game:")
            set(record "${record}check: ${line}\n")
        endif()
    endforeach()
    # Every label shown is a made-up one: in brackets.
    run_tool(talked stharbinger conversations "${game_dir}" 1 "${pack}")
    if(NOT talked MATCHES "\n([0-9]+) labels shown, ([0-9]+) of them in brackets")
        message(FATAL_ERROR "No labels counted:\n${talked}")
    endif()
    if(NOT CMAKE_MATCH_1 STREQUAL CMAKE_MATCH_2 OR CMAKE_MATCH_1 EQUAL 0)
        message(FATAL_ERROR "Not every label shown was the pack's:\n${talked}")
    endif()
    set(record "${record}conversations: ${CMAKE_MATCH_1} labels shown, ${CMAKE_MATCH_2} of them the pack's\n")
    # The English as its own translation: each table's translation its English.
    file(MAKE_DIRECTORY "${english}")
    file(GLOB tables RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS tables)
        file(READ "${pack}/${name}" text)
        # subtitles.tsv has a sound, a span and a speaker before its English.
        if(name STREQUAL "subtitles.tsv")
            string(REGEX REPLACE "(\n[^\t\n]*\t[^\t\n]*\t[^\t\n]*\t[^\t\n]*\t)([^\t\n]*)\t[^\t\n]*"
                "\\1\\2\t\\2" text "${text}")
        elseif(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "(\n[^\t\n]*\t[^\t\n]*\t[^\t\n]*\t)([^\t\n]*)\t[^\t\n]*" "\\1\\2\t\\2" text "${text}")
        endif()
        file(WRITE "${english}/${name}" "${text}")
    endforeach()
    # Shots with each, and the game's own.
    foreach(run own english made-up)
        set(with "")
        if(run STREQUAL "english")
            set(with "${english}")
        elseif(run STREQUAL "made-up")
            set(with "${pack}")
        endif()
        run_tool(shots_${run} stharbinger shots "${game_dir}" "${OUTPUT}/${STEP}/${run}" ${with})
    endforeach()
    foreach(kind menu "new game\\?" credits)
        string(REGEX MATCH "\n${kind}: [^\n]*" own "\n${shots_own}")
        string(REGEX MATCH "\n${kind}: [^\n]*" same "\n${shots_english}")
        string(REGEX MATCH "\n${kind}: [^\n]*" made "\n${shots_made-up}")
        string(STRIP "${own}" own)
        string(STRIP "${same}" same)
        string(STRIP "${made}" made)
        if(own STREQUAL "" OR NOT own STREQUAL "${same}" OR own STREQUAL "${made}")
            message(FATAL_ERROR "The ${kind} shot isn't the game's with its English, or is with the made-up pack:\n"
                "${shots_own}\n${shots_english}\n${shots_made-up}")
        endif()
        set(record "${record}own ${own}\nmade up ${made}\n")
    endforeach()
    file(REMOVE_RECURSE "${pack}" "${english}")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
