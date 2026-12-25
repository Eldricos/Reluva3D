# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Test Drive's engine test with the game's own files. See
# docs/engines/testdrive/TESTING.md. Its steps:
#   release  what the game is taken for
#   files    every file read: how much is in each, with a checksum (check)
#   viewer   the data viewer, headless: every page, then Esc, with a
#            checksum of the screens shown (viewer-run)
#   driving  every car over every stage by made-up drivers: how each went,
#            with a checksum of the driving's numbers (drive-run)
#   playing  the game played by keys in each car, from the intro to the
#            score table: how it went, with checksums of every picture
#            shown and of the notes the speaker was given (play-run)
# SCORES is in none, as it's the player's own.
include("${HELPERS}")
gamedata_begin("the one holding TDEGA.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "testdrive/testdrive: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Test Drive wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(check "picture files" testdrive check "${game_dir}")
elseif(STEP STREQUAL "viewer")
    record_run(viewer-run "left by" testdrive viewer-run "${game_dir}")
elseif(STEP STREQUAL "driving")
    record_run(drive-run "stages driven" testdrive drive-run "${game_dir}")
elseif(STEP STREQUAL "playing")
    record_run(play-run "games played" testdrive play-run "${game_dir}")
endif()

gamedata_end("${release}" "1.1-ega")
