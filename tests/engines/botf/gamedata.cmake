# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Star Trek: Birth of the Federation's test with the game's own files: one
# step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/botf/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and docs/engines/botf/TESTING.md.
#
# The game's folder (the installed game: the one holding trek.exe and
# stbof.res) comes from the environment variable named by GAME_ENV
# (RELUVA_BOTF). Without it the step is skipped.
#
# Each step runs reluva-tool's botf commands on the game:
#   release  what the game is (detect)
#   files    every file of stbof.res, alt.res and the .snd archives read
#            with its reader (check)
#   saves    every saved game in the folder read into a game state and
#            written back, the same byte for byte (saves)
#   play     the game itself, headless: the first saved game loaded, its
#            galaxy and system screens, saved in another slot, the options
#            accepted, Quit Game; a checksum of every screen shown
#            (game-run)
#   viewer   the data viewer, headless: every page, a few keys on each,
#            then Esc; a checksum of every screen shown (viewer-run)
# A command that fails fails the step. What each prints is checksummed,
# with a summary line, into a record:
# tests/engines/botf/data/gamedata/<release>/<step>.txt. The step passes when
# its record is the same as the committed one. Records so far, made on
# Linux: english (the English retail release, installed) and german (the
# German CD's GERMAN folder); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (docs/engines/botf/TESTING.md).
#
# Environment: RELUVA_BOTF, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding trek.exe and stbof.res")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "botf/botf: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Birth of the Federation isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "unknown release")
    set(slug "unknown-release")
elseif(release MATCHES "\\(de,")
    set(slug "german")
else()
    set(slug "english")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "read:" botf check "${game_dir}")
elseif(STEP STREQUAL "saves")
    record_run(saves "saves:" botf saves "${game_dir}")
elseif(STEP STREQUAL "play")
    record_run(play "screens:" botf game-run "${game_dir}")
elseif(STEP STREQUAL "viewer")
    record_run(viewer "left by:" botf viewer-run "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
