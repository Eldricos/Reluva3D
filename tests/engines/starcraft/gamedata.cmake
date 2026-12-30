# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# StarCraft's test with the game's own files: one step each time ctest runs
# this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/starcraft/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/starcraft/TESTING.md.
#
# The game's folder is one the launcher's import made, with the CD's file in
# it (cd/INSTALL.EXE, and cdbroodwar/ with Brood War): from RELUVA_STARCRAFT
# or the launcher's entry. Without it the step is skipped.
#
#   release   what the game is (detect)
#   files     every file in the archives read (starcraft check)
#   the rest  the game played along the route of that name, the same every
#             time (starcraft check-play)
#
# A route's record has a checksum of its whole output, and each place it
# came to, so a failure shows whether the game went another way or only
# looked different. Its pictures are kept in the build, in
# gamedata/starcraft/<step>/pictures, with the last run's beside them. They
# are the game's own: not for the repository.

include("${HELPERS}")
gamedata_begin("the one holding StarCraft.exe and the CD's file, as the import makes it")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "starcraft/starcraft: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "StarCraft isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\((English), ([0-9.]+)\\)")
    set(slug "en-${CMAKE_MATCH_2}")
else()
    set(slug "unknown-release")
endif()
if(release MATCHES "Brood War")
    set(slug "broodwar-${slug}")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "files read:" starcraft check "${game_dir}")
else()
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/game" "${out}/pictures.previous")
    if(EXISTS "${out}/pictures")
        file(RENAME "${out}/pictures" "${out}/pictures.previous")
    endif()
    file(MAKE_DIRECTORY "${out}/pictures")
    record_run(${STEP} "" starcraft check-play "${game_dir}" "${out}/game" ${STEP} "${out}/pictures")
    file(REMOVE_RECURSE "${out}/game")
    file(STRINGS "${out}/${STEP}.txt" lines REGEX "^at: ")
    foreach(line IN LISTS lines)
        string(APPEND record "${line}\n")
    endforeach()
endif()

gamedata_end("${release}" "${slug}")
