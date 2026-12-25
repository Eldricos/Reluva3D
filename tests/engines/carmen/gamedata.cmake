# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Carmen Sandiego's engine test with the game's own files. See
# docs/engines/carmen/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding CARMEN.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "carmen/carmentime: ([^\n]*\\(([0-9.]+)\\)[^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Where in Time is Carmen Sandiego wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
set(version "${CMAKE_MATCH_2}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
    record_run(files "every file" verify carmen/carmentime "${game_dir}")
elseif(STEP STREQUAL "program")
    record_run(texts "" carmen texts "${game_dir}")
    # Every letter and figure.
    record_run(font "characters from" carmen font "${game_dir}"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz 0123456789")
elseif(STEP STREQUAL "resources")
    record_run(check " problems" carmen check "${game_dir}")
elseif(STEP STREQUAL "viewer")
    # A place, a picture of each kind, a list of texts and the sounds.
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    set(place places right right right right pgdn)
    set(set_picture pictures pgdn)
    set(shape pictures b right right right right right right right right right right)
    set(suspect pictures down down)
    set(texts texts right right right)
    set(sounds sounds end space)
    foreach(shot place set_picture shape suspect texts sounds)
        list(POP_FRONT ${shot} page)
        run_tool(out carmen page "${game_dir}" ${page} "${dir}/${shot}.png" ${${shot}})
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
endif()

gamedata_end("${release}" "${version}")
