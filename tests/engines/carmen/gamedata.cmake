# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Carmen Sandiego's engine test with the game's own files. See
# docs/engines/carmen/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding CARMEN.EXE")

# From the title to the Chronoskimmer, for a new agent and for one on the roster.
set(hired
        2000:key=return 12000:click=252,120 21000:click=255,151 31300:click=146,95
        32620:key=return 33900:key=return "35200:type=newton ada" 36500:key=return
        37800:key=return 39100:key=return 41100:key=return 42400:key=return)
set(back 2000:key=return 12000:click=252,120 21000:click=255,151 31300:click=212,71 32600:key=return 33900:key=return
    36500:click=180,52 38500:key=return 40500:key=return)

# Turns a script into the steps of "carmen play", and the names of the
# pictures it takes. The numbers are the small buttons beside the
# Chronoskimmer's panel, from the bottom one, and the letters its large ones;
# "=" is before which of the encyclopedia's words is typed, and each other word
# is the name of a picture.
macro(play_script)
    set(button_0 175,131)
    set(button_1 175,40)
    set(button_2 175,56)
    set(button_3 175,72)
    set(button_4 175,88)
    set(button_5 175,104)
    set(button_T 176,179)
    set(button_S 214,179)
    set(button_D 252,179)
    set(button_A 290,179)
    set(steps "")
    set(shots "")
    foreach(word IN ITEMS ${ARGN})
        if(word MATCHES "^=(.*)$")
            # Once the last button brings the question, its cursor blinks, so the screen's never still.
            list(APPEND steps then+3000:shot=question "then+3500:text=9020,${CMAKE_MATCH_1}" then+6000:shot=answer
                then+6500:key=return)
            list(APPEND shots question answer)
        elseif(word MATCHES "^[0-5TSDA]+$")
            string(REGEX MATCHALL "." buttons "${word}")
            foreach(button IN LISTS buttons)
                list(APPEND steps "still:click=${button_${button}}")
            endforeach()
        else()
            list(APPEND steps "still:shot=${word}")
            list(APPEND shots "${word}")
        endif()
    endforeach()
endmacro()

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
elseif(STEP STREQUAL "building")
    # Acme's rooms, with nobody on the roster at first: the records, the Hall
    # of Fame, a desk with no agents, and Personnel, where one is hired and
    # goes on to open the Chronoskimmer, which checks itself. Started again with the same saves
    # folder, they're in the records; their name isn't taken a second time,
    # and another agent's is. Then the Lab, the Lounge and that one's desk.
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    set(play carmen play "${game_dir}" "${dir}" 7 "saves=${dir}/saves" year=1995 2000:key=return 12000:click=252,120)
    record_run(first "checksum" ${play}
        21000:click=255,175 31300:click=145,130 32600:shot=records 32620:key=return
        34920:click=255,115 45220:click=146,97 46520:shot=fame 46540:key=return
        48340:click=212,71 49640:shot=nobody 49660:key=return
        51960:click=255,151 62260:click=146,95 63560:shot=welcome 63580:key=return
        64880:shot=assignments 64900:key=return "66200:type=newton ada" 67500:shot=form 67520:key=return
        68820:shot=hired 68840:key=return 70140:shot=checkin 70160:key=return
        72160:shot=greeting 72180:key=return 73480:shot=given 73500:key=return
        75600:shot=closed 78320:shot=opening 84340:shot=opened 90360:shot=checking)
    record_run(second "checksum" ${play}
        21000:click=255,175 31300:click=145,130 32600:shot=roster 32620:key=esc
        34920:click=255,151 45220:click=146,95 46520:key=return 47820:key=return
        "49120:type=NEWTON ADA" 50420:key=return 51720:shot=known 51740:key=return
        54040:click=146,95 55340:key=return 56640:key=return
        57940:type=lkg7 58640:key=return 59940:key=return 61240:key=return 63240:key=return)
    record_run(third "checksum" ${play}
        21000:click=255,139 31300:click=145,96 33600:shot=lab 40000:shot=lab_says
        43000:click=255,127 53300:click=207,96 58300:shot=lounge 63000:shot=lounge_says
        70000:click=255,115 80300:click=212,71 81600:key=return 82900:key=return 84200:key=return
        85500:shot=duty 85520:click=160,53 86820:shot=sleuth)
    foreach(shot records fame nobody welcome assignments form hired checkin greeting given closed opening opened
                 checking roster known lab lab_says lounge lounge_says duty sleuth)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
    record_file(DETECTIV.DAT "${dir}/saves/DETECTIV.DAT")
elseif(STEP STREQUAL "case")
    # A new agent's first four cases: one won, one with the thief found but
    # nobody named in a warrant, one with somebody else named, and one with
    # all the hours spent on trips. The first one won comes with the test for a
    # new rank.
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    set(script
        000 hours 0 scene D1 11 22 3333 4 5555 evidence 0 T chart 3 T2 T2 S1 warned 0 S2 caught
        00 solved 0 returned 0 prison 0 test 0 =21 promoted 0 floor 0 office 0 next 5
        0000 T1 T3 T3 T4 S10 S3 00 captured 0 unnamed 0 careful 0 5
        0000 D1 11 2 33 44 5 0 T1 T1 T4 T1 S20 S1 00 trailed 0 wrong 0 escaped 0 5
        0000 T1 T1 T1 T1 T1 T1 T1 T1 T1 late 0 unsolved 0 0 study 0 goodbye)
    play_script(${script})
    # The lift comes some time after the last of the Chief's words, and is never still.
    record_run(run "checksum" carmen play "${game_dir}" "${dir}" 7 "saves=${dir}/saves" year=1995
        ${hired}
        ${steps} still:click=${button_0} then+24000:shot=lift then+25000:leave)
    foreach(shot IN LISTS shots ITEMS lift)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
    record_file(DETECTIV.DAT "${dir}/saves/DETECTIV.DAT")
elseif(STEP STREQUAL "saving")
    # A case saved after its first trip, and gone on with to its end by the
    # agent, who signs in at their desk after the game's been started again.
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    play_script(0000 D1 11 22 3333 4 5555 0 T3 A abort 1)
    record_run(first "checksum" carmen play "${game_dir}" "${dir}" 7 "saves=${dir}/saves" year=1995
        ${hired} ${steps} then+2000:shot=saved then+25000:leave)
    record_file(SAVEGAME.DAT "${dir}/saves/SAVEGAME.DAT")
    set(first_shots ${shots} saved)
    play_script(resume 5 retrieving 0 before 0 warrant 0 back 0 T chart 2 T2 S10 S3 caught)
    record_run(second "checksum" carmen play "${game_dir}" "${dir}" 7 "saves=${dir}/saves" year=1995
        ${back} ${steps} still:leave)
    foreach(shot IN LISTS first_shots shots)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
    record_file(DETECTIV.DAT "${dir}/saves/DETECTIV.DAT")
elseif(STEP STREQUAL "career")
    # From an agent's first case to their retirement, each case solved.
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    record_run(career "" carmen career "${game_dir}" "${dir}" 7)
    foreach(file DETECTIV.DAT HALLFAME.DAT)
        record_file(${file} "${dir}/${file}")
    endforeach()
endif()

gamedata_end("${release}" "${version}")
