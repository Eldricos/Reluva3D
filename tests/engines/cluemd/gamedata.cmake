# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Clue: Master Detective's engine test with the game's own files. See
# docs/engines/cluemd/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding EGACLUE.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "cluemd/cluemd: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Clue: Master Detective wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "Every file" cluemd verify "${game_dir}")
endif()

# Everything the files hold, read and written out: what's kept is only checksums.
if(STEP STREQUAL "data")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/data")
    record_run(pictures "CHARSET" cluemd pictures "${game_dir}" "${dir}")
    foreach(display EGA CGA)
        foreach(picture TITLE ALIVE DEAD BOARD CARDS SPRITES)
            record_file(${picture}.${display} "${dir}/${picture}.${display}.png")
        endforeach()
    endforeach()
    record_file(CHARSET "${dir}/CHARSET.png")
    record_run(text "^messages" cluemd text "${game_dir}")
    record_run(board "" cluemd board "${game_dir}")
endif()

# Each of the data viewer's pages, after a few keys.
if(STEP STREQUAL "viewer")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/viewer")
    file(MAKE_DIRECTORY "${dir}")
    foreach(page screens cards figures font text board)
        run_tool(said cluemd page "${game_dir}" ${page} "${dir}/${page}.png" down right c)
        record_file(${page}.png "${dir}/${page}.png")
    endforeach()
endif()

gamedata_end("${release}" "english")
