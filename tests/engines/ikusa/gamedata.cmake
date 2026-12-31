# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Galaxy Angel's engine test with the game's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/ikusa/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/ikusa/games/galaxyangel/TESTING.md.
#
# The game's folder (an import or an install, the one holding GA.exe) comes
# from the environment variable named by GAME_ENV (RELUVA_GALAXYANGEL), or
# the launcher's entry for it; its CDs, for the import step, from
# RELUVA_GALAXYANGEL_CDS: a folder holding all four, each a folder or an
# image. A step without what it needs is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every file read whole and matched with its MD5 (ikusa check)
#   import   the game imported from its CDs, with each set of movies
#            (import), and every file of both checked the same way
# A command that fails fails the step. What each prints (paths taken out)
# is checksummed, with a summary line, into a record:
# tests/engines/ikusa/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far:
# japanese-1.00 (made on Linux).
#
# Environment: RELUVA_GALAXYANGEL, RELUVA_GALAXYANGEL_CDS; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")

if(STEP STREQUAL "import")
    set(game_dir "$ENV{${GAME_ENV}_CDS}")
    if(game_dir STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CDS to a folder holding the game's four CDs to run this step")
        return()
    endif()
    file(REAL_PATH "${game_dir}" game_dir)
    set(release "Galaxy Angel (Japanese 1.00) (ja, windows)")
    foreach(movies IN ITEMS 1 2)
        set(into "${OUTPUT}/import")
        file(REMOVE_RECURSE "${into}")
        run_tool(out import "${game_dir}" "${into}" --choose ${movies})
        # Where each file came from isn't kept, as the CDs may be folders or
        # images, nor how far the copying had got.
        string(REGEX REPLACE " +<- [^\n]*" "" out "${out}")
        string(REGEX REPLACE "  [0-9]+%\n" "" out "${out}")
        string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
        string(SHA256 sum "${out}")
        string(SUBSTRING "${sum}" 0 16 sum)
        set(record "${record}import, movies ${movies}: ${sum} | ${size}\n")
        record_run("check, movies ${movies}" "whole" ikusa check "${into}")
        file(REMOVE_RECURSE "${into}")
    endforeach()
else()
    gamedata_begin("the one holding GA.exe")
    run_tool(detected detect "${game_dir}")
    string(REGEX MATCH "ikusa/${GAME}: ([^\n]*)" found "${detected}")
    if(NOT found)
        message(FATAL_ERROR "The game isn't found in ${game_dir}:\n${detected}")
    endif()
    set(release "${CMAKE_MATCH_1}")
    if(STEP STREQUAL "release")
        set(record "${record}release: ${release}\n")
    elseif(STEP STREQUAL "files")
        record_run(files "whole" ikusa check "${game_dir}")
    else()
        message(FATAL_ERROR "Unknown step ${STEP}")
    endif()
endif()

if(release MATCHES "^Galaxy Angel \\(Japanese 1\\.00\\)")
    gamedata_end("${release}" "japanese-1.00")
else()
    gamedata_end("${release}" "unknown-release")
endif()
