# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Zero engine's test with the game's own files: one step each time ctest
# runs this script (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/zero/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine tests)
# and docs/engines/zero/games/swbf/TESTING.md.
#
# The game's folder (Star Wars Battlefront installed, the one holding
# LaunchBF.exe and GameData) comes from the environment variable named by
# GAME_ENV (RELUVA_SWBF), or the launcher's entry for the game. Without
# either the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release  what the game is (detect)
#   files    every file checked as Verify Game Files does (verify), and every
#            chunk of its containers read and counted by kind (check)
#   open     every texture, font, text, model, animation, sky and map opened,
#            and what they name that isn't there listed (open)
#   scripts  every compiled script read (scripts)
#   import   the game imported from its three CDs (import, from the folder
#            RELUVA_SWBF_CDS names, which holds their images or a folder for
#            each), every file compared with the installed game's
# What each prints is checksummed, with a summary line, into a record:
# tests/engines/zero/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on Linux:
# english-1.0.
#
# Environment: RELUVA_SWBF, the game's folder; RELUVA_SWBF_CDS, the folder of
# its CDs (the import step); and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding LaunchBF.exe and GameData")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "zero/swbf: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Star Wars Battlefront isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(English, 1\\.0\\)")
    set(slug "english-1.0")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(verify "every file" zero verify "${game_dir}")
    record_run(chunks "files, " zero check "${game_dir}")
elseif(STEP STREQUAL "open")
    record_run(open "opened|placed" zero open "${game_dir}")
elseif(STEP STREQUAL "scripts")
    record_run(scripts "scripts" zero scripts "${game_dir}")
elseif(STEP STREQUAL "import")
    set(cds "$ENV{${GAME_ENV}_CDS}")
    if(cds STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CDS to a folder holding the game's three CDs to run this step")
        return()
    endif()
    file(REAL_PATH "${cds}" cds)
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${cds}" "${into}")
    string(REGEX MATCH "[0-9]+ files, [0-9.]+ MB" size "${out}")
    set(record "import: ${size}\n")
    # Names are matched whatever their capitals: the CDs' documents differ
    # in them from the install's.
    file(GLOB_RECURSE installed RELATIVE "${game_dir}" "${game_dir}/*")
    foreach(name IN LISTS installed)
        string(TOLOWER "${name}" lower)
        set("installed:${lower}" "${name}")
    endforeach()
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    list(LENGTH imported count)
    set(same 0)
    foreach(name IN LISTS imported)
        string(TOLOWER "${name}" lower)
        set(key "installed:${lower}")
        if(NOT DEFINED "${key}")
            string(APPEND record "not in the install: ${name}\n")
            continue()
        endif()
        file(MD5 "${into}/${name}" a)
        file(MD5 "${game_dir}/${${key}}" b)
        if(a STREQUAL b)
            math(EXPR same "${same} + 1")
        else()
            string(APPEND record "different from the install: ${name}\n")
        endif()
    endforeach()
    string(APPEND record "the same as the install: ${same} of ${count} files\n")
    file(REMOVE_RECURSE "${into}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
