# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Parker Brothers Classic Card Games' engine test with the game's own files:
# one step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/hasbroclassic/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/hasbroclassic/games/classiccard/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_CLASSICCARD), or the launcher's entry for it: an install, or an
# import. Without either the step is skipped. Nothing is written there.
#
#   release   what the game is (detect)
#   files     Verify Game Files (hasbroclassic verify)
#   import    the game imported from its CD (import): each file as the
#             game's own setup installed it, and the movies and music
#
# What each prints (the game's folder taken out) is checksummed, with a
# summary line, into a record, compared with the committed one:
# tests/engines/hasbroclassic/data/gamedata/<release>/<step>.txt. Records so
# far: english; make others with RELUVA_GAMEDATA_UPDATE=1, and check them
# (TESTING.md).
#
# Environment: RELUVA_CLASSICCARD, the game's folder; RELUVA_CLASSICCARD_CD,
# a copy of its CD or a folder holding its image (the import step); and
# those of the shared helpers (cmake/ReluvaGamedata.cmake):
# RELUVA_GAMEDATA_UPDATE=1, RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding ClassicCard.exe")

# What the game is: the record's folder is named after its language
# ("english").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "hasbroclassic/classiccard: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Parker Brothers Classic Card Games isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "hasbroclassic/classiccard" detect "${game_dir}")
elseif(STEP STREQUAL "files")
    record_run(files "files" hasbroclassic verify "${game_dir}")
elseif(STEP STREQUAL "import")
    set(cd "$ENV{${GAME_ENV}_CD}")
    if(cd STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CD to a copy of the game's CD, or a folder holding its image, to run this step")
        return()
    endif()
    file(REAL_PATH "${cd}" cd)
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${cd}" "${into}")
    string(REGEX MATCH "[^\n]*: [0-9]+ files, [0-9.]+ MB" size "${out}")
    set(record "${record}import: ${size}\n")
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    set(same 0)
    set(from_cd 0)
    foreach(name IN LISTS imported)
        if(name MATCHES "^cd/")
            math(EXPR from_cd "${from_cd} + 1")
            continue()
        endif()
        if(EXISTS "${game_dir}/${name}")
            file(SHA256 "${into}/${name}" a)
            file(SHA256 "${game_dir}/${name}" b)
            if(a STREQUAL b)
                math(EXPR same "${same} + 1")
            else()
                set(record "${record}different from the install: ${name}\n")
            endif()
        else()
            set(record "${record}not in the install: ${name}\n")
        endif()
    endforeach()
    set(record "${record}the same as the install: ${same} files; the CD's: ${from_cd}\n")
    run_tool(verified hasbroclassic verify "${into}")
    string(STRIP "${verified}" verified)
    set(record "${record}${verified}\n")
    file(REMOVE_RECURSE "${into}")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
