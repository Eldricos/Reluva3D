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
elseif(STEP STREQUAL "sound")
    # What every tune writes to AdLib's chip; then, on each device, which
    # sounds are playing from the title on, which goes round once, by the lift
    # to the Lab, and with the sound off.
    record_run(tunes "" carmen tunes "${game_dir}")
    foreach(device sblast adlib stdsnd)
        record_run(${device} "" carmen play "${game_dir}" "${OUTPUT}" 7 device=${device}
            3000:playing 5000:playing 33000:playing 34000:playing 35000:playing 38000:playing 41000:playing
            42000:key=return 52000:click=252,120 52900:playing 53100:playing 53600:playing 54200:playing
            60000:click=255,139 60300:playing 61000:playing 61900:playing 62500:playing 63000:playing
            66000:key=ctrl+s 71000:click=255,175 71300:playing 75000:leave)
    endforeach()
elseif(STEP STREQUAL "play")
    # Played from the title: by the lift to every floor, the question whether
    # to leave, answered no, and the messages of two keys. The mouse is out of
    # the way whenever the screen is kept.
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    set(off move=319,199)
    set(shots crowns name credits building where hall lobby basement personnel lab lounge fame leave version keyboard)
    record_run(run "checksum" carmen play "${game_dir}" "${dir}" 7
        1000:shot=crowns 8000:shot=name 20000:shot=credits
        21000:key=return 22500:shot=building 24500:shot=where
        26000:${off} 26500:shot=hall
        27000:click=252,120 27100:${off} 34000:shot=lobby
        34500:click=255,175 34600:${off} 41000:shot=basement
        41500:click=255,151 41600:${off} 50000:shot=personnel
        50500:click=255,139 50600:${off} 56000:shot=lab
        56500:click=255,127 56600:${off} 62000:shot=lounge
        62500:click=255,115 62600:${off} 68000:shot=fame
        68500:click=255,163 68600:${off} 78000:click=170,100 78100:${off} 78500:shot=leave
        79000:click=200,108 79100:${off} 81000:key=ctrl+v 81500:shot=version
        85000:key=tab 85500:shot=keyboard 86000:leave)
    foreach(shot IN LISTS shots)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
endif()

gamedata_end("${release}" "${version}")
