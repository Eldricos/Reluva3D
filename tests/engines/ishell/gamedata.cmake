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
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
