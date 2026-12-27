# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Legacy's import from its DVD, with the game's own files: run by
# ctest (cmake -P), as registered by reluva_add_gamedata_test in
# src/engines/stlegacy/CMakeLists.txt. See docs/DEVELOPMENT.md (Engine
# tests) and docs/engines/stlegacy/TESTING.md.
#
# The DVD comes from the environment variable named by GAME_ENV
# (RELUVA_STLEGACY_DISC): a folder holding its image (stl.iso), or the
# drive or a copy of its files. Without it the step is skipped. Nothing is
# written there.
#
#   import   Import Game from the DVD (import, to a folder in the build's
#            output), then what is found there (detect) and every file's
#            size and MD5 (stlegacy hashes); the import is deleted after.
#            With RELUVA_STLEGACY naming English 1.0's install as well, the
#            import's files are checked against the install's, DirectX/
#            left out, byte for byte by their MD5s.
#
# The record (counts and checksums) is tests/engines/stlegacy/data/
# gamedata/english-1.0-dvd/import.txt. About 3.4 GB is written and deleted
# again; the step takes about a minute and a half.

include("${HELPERS}")
gamedata_begin("the folder holding the DVD's image, or the DVD's files")

set(game "${OUTPUT}/${STEP}/game")
file(REMOVE_RECURSE "${game}")
record_run(import " files, [0-9.]+ MB" import "${game_dir}" "${game}")
record_run(release "stlegacy/stlegacy" detect "${game}")
record_run(hashes "hashes: " stlegacy hashes "${game}")

set(install "$ENV{RELUVA_STLEGACY}")
if(NOT install STREQUAL "")
    run_tool(installed detect "${install}")
    if(installed MATCHES "Star Trek: Legacy \\(English 1\\.0\\)")
        run_tool(from_install stlegacy hashes "${install}")
        file(READ "${OUTPUT}/${STEP}/hashes.txt" from_dvd)
        # The install's lines but DirectX/'s, and the count without them.
        string(REGEX REPLACE "[^\n]*  [Dd][Ii][Rr][Ee][Cc][Tt][Xx]/[^\n]*\n" "" from_install "${from_install}")
        string(REGEX REPLACE "hashes: [^\n]*\n$" "" from_install "${from_install}")
        string(REGEX REPLACE "hashes: [^\n]*\n$" "" listed "${from_dvd}")
        if(NOT listed STREQUAL from_install)
            message(FATAL_ERROR "The DVD's import isn't the install without DirectX/: compare "
                                "${OUTPUT}/${STEP}/hashes.txt with stlegacy hashes on ${install}")
        endif()
        message("The import is the install at ${install} but for DirectX/, byte for byte")
    else()
        message("RELUVA_STLEGACY isn't English 1.0's install: the import isn't compared with it")
    endif()
endif()
file(REMOVE_RECURSE "${game}")

gamedata_end("English 1.0's DVD" "english-1.0-dvd")
