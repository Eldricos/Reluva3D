# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Wars: Starfighter's engine test with the game's own files: one step
# each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/starfighter/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/starfighter/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_STARFIGHTER), or the launcher's entry for it: an install or an
# import, the folder holding Game. Without either the step is skipped.
# Nothing is written there.
#
#   release    what the game is (detect)
#   files      every file checked, the speech counted (verify)
#   packfiles  each packfile's directory (pak)
#   contents   every file in them, and the streamed sound and movies, read
#              to the end, with what each kind has (read)
#   play       the game's own program run as the launcher runs it: through its
#              menus, naming a new game, into the first mission, with its
#              controls changed, paused and stopped (play). A minute or more
#   import     the game imported from its CD, an image of it or a copy
#              (import), and every file that comes out checksummed; skipped
#              without RELUVA_STARFIGHTER_CD, the folder that has it
#
# What each prints is checksummed into a record:
# tests/engines/starfighter/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them.

include("${HELPERS}")
gamedata_begin("the one holding the folder Game")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "starfighter/starfighter: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Wars: Starfighter isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "starfighter/starfighter" detect "${game_dir}")
elseif(STEP STREQUAL "files")
    record_run(files "whole" starfighter verify "${game_dir}")
elseif(STEP STREQUAL "packfiles")
    find_folder(game "${game_dir}" Game)
    foreach(name common english resource)
        record_run(${name} "[0-9]+ files" starfighter pak "${game}/${name}.pak")
    endforeach()
elseif(STEP STREQUAL "contents")
    record_run(contents "0 files didn't read" starfighter read "${game_dir}")
elseif(STEP STREQUAL "play")
    set(saves "${OUTPUT}/saves")
    file(REMOVE_RECURSE "${saves}")
    record_run(play "everything checked" starfighter play "${game_dir}" "${saves}")
elseif(STEP STREQUAL "import")
    set(cd "$ENV{${GAME_ENV}_CD}")
    if(cd STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CD to the folder with the game's CD, or its image, to run this step")
        return()
    endif()
    file(REAL_PATH "${cd}" cd)
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${cd}" "${into}")
    string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    list(SORT imported)
    set(all "")
    foreach(name IN LISTS imported)
        file(SHA256 "${into}/${name}" sum)
        string(APPEND all "${name} ${sum}\n")
    endforeach()
    string(SHA256 sum "${all}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}import: ${sum} | ${size}\n")
    file(REMOVE_RECURSE "${into}")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
