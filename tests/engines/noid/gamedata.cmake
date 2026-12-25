# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Avoid the Noid's engine test with the game's own files. See
# docs/engines/noid/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding NOID.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "noid/noid: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Avoid the Noid wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "files")
    record_run(files "damaged" noid files "${game_dir}")
elseif(STEP STREQUAL "contents")
    record_run(contents "pictures in all" noid check "${game_dir}")
elseif(STEP STREQUAL "play")
    # Up to the roof, and from there back to the street.
    record_run(play "left after" noid play "${game_dir}" 4:space 6:space 10:right 10.3:right 220:right 220.3:right
        420:quit)
endif()

gamedata_end("${release}" "1.1")
