# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Battleship: Surface Thunder's engine test with the game's own files: one
# step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/surfacethunder/CMakeLists.txt.
# See docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/surfacethunder/TESTING.md.
#
# The game's folder comes from RELUVA_SURFACETHUNDER, or the launcher's
# entry for it: an import, holding Battleship2.exe, binkw32.dll, the MGF
# archives and the Resource folder. Without either the step is skipped.
# Nothing is written there: the game's save folder is made in the build's
# output folder for each run.
#
# Each step runs reluva-tool's commands on the game:
#   release   what the game is (detect)
#   archives  every MGF archive's list of files (mgf-list)
#   menus     the game run on a fixed clock: the intro skipped, the main
#             menu, Classic Battleship against the computer to its
#             ship-placement board, the fleet placed at random and the
#             battle begun (run -fixed-clock)
#   software  the same with DisplaySettings.ini's renderer type 1, the
#             game's own software renderer
#   classic   a game against the computer won: player 1 firing at each of
#             the computer's ships, where the clock places them
#   hotseat   Hotseat, two players at one machine, to "Player 1 wins!"
#   arcade    Arcade Battleship: an officer made, the first mission,
#             "Anchors Away", sailed and fought to its exit by set input,
#             its results, and CONTINUE into the second mission; the
#             officer's file as the game saved it
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each frame kept and of each file in the save folder:
# tests/engines/surfacethunder/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english-1.0 (the English 1.0 CD imported, made on Linux); make others
# with RELUVA_GAMEDATA_UPDATE=1, and check them (TESTING.md).
#
# The run's clock follows the instructions run, its date the clock, and its
# threads take turns by the instructions, so a run repeats exactly: the
# fleets the game places at random (it seeds from the clock) and the first
# mission's enemies (from the date) alike. The
# game's code calls the x87's sin and cos, which Reluva works out with the
# system's maths library: on another system the last bit can differ, and a
# run can then go differently with nothing broken (the mission's route
# missing its rafts, say). Keep a baseline of your own there
# (RELUVA_GAMEDATA_RECORDS, docs/DEVELOPMENT.md).
#
# Environment: RELUVA_SURFACETHUNDER, the game's folder; and those of the
# shared helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the game, holding Battleship2.exe and its MGF archives")

# What the game is: the record's folder is named after its release
# ("english-1.0"), or "unknown" for one Reluva's table doesn't have.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "surfacethunder/surfacethunder: Battleship: Surface Thunder \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Battleship: Surface Thunder isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

if(STEP STREQUAL "release")
    record_run(release "surfacethunder/surfacethunder" detect "${game_dir}")
endif()

if(STEP STREQUAL "archives")
    file(GLOB_RECURSE archives "${game_dir}/*.mgf" "${game_dir}/*.MGF")
    list(REMOVE_DUPLICATES archives)
    list(SORT archives)
    if(NOT archives)
        message(FATAL_ERROR "No MGF archives in ${game_dir}")
    endif()
    foreach(archive IN LISTS archives)
        file(RELATIVE_PATH name "${game_dir}" "${archive}")
        string(TOLOWER "${name}" name)
        string(REPLACE "/" "." name "${name}")
        record_run("${name}" "files" surfacethunder mgf-list "${archive}")
    endforeach()
endif()

# The settings the game writes for itself on its first run, given so
# every run starts the same: its renderer `type`, 2 Direct3D (its first
# device, the HAL) or 1 its own (with device 0, as the game writes it; with
# 1 it still draws with Direct3D).
function(write_settings dir type)
    if(type EQUAL 2)
        set(device 1)
    else()
        set(device 0)
    endif()
    file(WRITE "${dir}/DisplaySettings.ini"
         "[Battleship]\r\nDetailLevel =\t\t3\r\n\r\n[VideoMode]\r\nWindowed =\t\t0\r\nBitDepth =\t\t16\r\n"
         "Height =\t\t480\r\nWidth =\t\t640\r\n\r\n[Renderer]\r\nType =\t\t${type}\r\nRendererID =\t\t${device}\r\n\r\n")
endfunction()

# The game run on a fixed clock to frame `until` from a new save folder
# with renderer `type`, with `ARGN` for its input and frames kept: its
# output, then each frame kept and each file in the save folder.
function(record_game name until type)
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/save" "${dir}/shots/${name}")
    file(MAKE_DIRECTORY "${dir}/save" "${dir}/shots/${name}")
    write_settings("${dir}/save" ${type})
    record_run(${name} " after [0-9]+ instructions" surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000
               -until ${until} -save "${dir}/save" -shots "${dir}/shots/${name}" ${ARGN})
    file(GLOB shots "${dir}/shots/${name}/*.tga")
    file(GLOB saves "${dir}/save/*")
    list(SORT saves)
    list(SORT shots)
    foreach(file IN LISTS shots)
        get_filename_component(leaf "${file}" NAME)
        record_file("${leaf}" "${file}")
    endforeach()
    foreach(file IN LISTS saves)
        get_filename_component(leaf "${file}" NAME)
        record_file("save.${leaf}" "${file}")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

# Classic against the computer to the battle: the intro skipped, Classic
# Battleship, Single, OK, the ships placed at random ("?") and the battle
# begun (the tick). Hotseat sets player 2 to Human first, and each player
# places a fleet.
set(to_battle -key 60@escape -click 150@200,242 -click 300@420,128 -click 450@572,432 -click 560@563,453
              -click 650@608,453)
set(to_hotseat -key 60@escape -click 150@200,242 -click 300@420,128 -click 400@383,192 -click 450@572,432
               -click 560@563,453 -click 650@608,453 -click 800@563,453 -click 900@608,453)

# <value> / <by>, a whole number, rounded to the nearest, a half to the
# even one, in <var>.
function(round_even var value by)
    math(EXPR q "${value} / ${by}")
    math(EXPR r "${value} % ${by} * 2")
    math(EXPR odd "${q} % 2")
    if(r GREATER by OR (r EQUAL by AND odd EQUAL 1))
        math(EXPR q "${q} + 1")
    endif()
    set(${var} ${q} PARENT_SCOPE)
endfunction()

# Shots at the target grid's cells (row * 10 + column), one each `step`
# frames from `start`, into <var>: the cursor moved there, the button
# pressed, and let go. `bottom` for the lower grid, Hotseat's player 2's.
# The grids are drawn in perspective: their rows' edges as measured on the
# screen, in tenths of a pixel (the lower grid's first three; below them,
# by proportion), and the corners' x.
function(shots var start step bottom)
    if(bottom)
        set(rows 2220 2450 2680 2930)
        set(top 2220)
        set(low 4680)
        set(edges 202 442 176 468)
    else()
        set(rows 440 560 680 812 952 1080 1228 1372 1520 1680 1860)
        set(top 440)
        set(low 1840)
        set(edges 230 410 210 430)
    endif()
    list(GET edges 0 top_left)
    list(GET edges 1 top_right)
    list(GET edges 2 low_left)
    list(GET edges 3 low_right)
    list(LENGTH rows measured)
    set(out "")
    set(frame ${start})
    foreach(cell IN LISTS ARGN)
        math(EXPR r "${cell} / 10")
        math(EXPR c "${cell} % 10")
        math(EXPR next "${r} + 1")
        # y in hundredths of a pixel.
        if(next LESS measured)
            list(GET rows ${r} y0)
            list(GET rows ${next} y1)
            math(EXPR y "(${y0} + ${y1}) * 5")
        else()
            math(EXPR y "${top} * 10 + (${low} - ${top}) * (${r} * 10 + 5) / 10")
        endif()
        # The row's edges at that height, in hundredths, then the column's
        # middle, both rounded to the pixel.
        math(EXPR left "${top_left} * 100 + (${low_left} - ${top_left}) * (${y} - ${top} * 10) * 10 / (${low} - ${top})")
        math(EXPR right "${top_right} * 100 + (${low_right} - ${top_right}) * (${y} - ${top} * 10) * 10 / (${low} - ${top})")
        math(EXPR x "${left} * 100 + (${right} - ${left}) * (${c} * 10 + 5)")
        round_even(x ${x} 10000)
        round_even(y ${y} 100)
        math(EXPR before "${frame} - 5")
        math(EXPR after "${frame} + 6")
        list(APPEND out -move ${before}@${x},${y} -press ${frame}@${x},${y} -release ${after}@${x},${y})
        math(EXPR frame "${frame} + ${step}")
    endforeach()
    set(${var} "${out}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "menus")
    record_game(menus 1200 2 -every 100 ${to_battle})
endif()

if(STEP STREQUAL "software")
    record_game(software 1200 1 -every 100 ${to_battle})
endif()

# Where the clock places the fleets on this route, read from the game's
# memory at the battle's start (each player's ships, a position and a
# heading each; running.md): player 2's 17 cells, the computer's or
# Hotseat's second human's, which player 1 fires at in turn.
if(STEP STREQUAL "classic")
    # The computer's: its carrier along the bottom row, a battleship down
    # the fourth column, and the rest.
    shots(fire 1050 200 FALSE 95 94 93 92 91 23 33 43 53 84 83 82 60 70 80 76 77)
    record_game(classic 4600 2 -every 500 ${to_battle} ${fire})
endif()

if(STEP STREQUAL "hotseat")
    # Player 2's fleet, fired at by player 1; player 2 firing at the lower
    # grid's first rows, missing player 1's ships.
    shots(first 1000 240 FALSE 24 25 26 27 28 99 89 79 69 95 96 97 49 48 47 65 55)
    shots(second 1120 240 TRUE 0 1 2 3 4 9 10 11 12 13 16 17 18 19 20 22)
    record_game(hotseat 5600 2 -every 500 ${to_hotseat} ${first} ${second})
endif()

if(STEP STREQUAL "arcade")
    # Arcade Battleship from the main menu; a new officer, "eld", typed and
    # accepted; mission select's OK and the first mission's briefing; the
    # objective's box closed.
    set(input -key 60@escape -click 150@200,298 -key 300@e -key 320@l -key 340@d -click 400@528,332
              -click 500@573,433 -click 700@578,433 -key 1000@return,3)
    # Ahead, a turn either way, then steered to the moored transport,
    # astern and six shots to port to sink it (its two rafts).
    list(APPEND input -key 1050@up,8 -key 1200@right,6 -key 1320@left,6 -sail 1650@2,-14.3/8,-14.3
         -key 1840@down,2 -key 1846@down,2)
    foreach(frame RANGE 1900 1960 12)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # Ahead again, the rafts picked up and delivered at the second port
    # (the second gate opening), then on past the first gun.
    list(APPEND input -key 1975@up,2 -key 1980@up,2
         -sail 1975@6,-11/7.2,-8.5/12,-13/17.4,-19.3/14,-17/10.5,-16.8/16,-17.5/22,-18/28,-18.5
         -sail 2520@34,-19/40,-25/52,-30/64,-33/70,-27/77,-25/78,-20)
    # Stopped by the prison while it sinks, then its five rafts picked up,
    # delivered at the third port, and through the open exit into the
    # whirlpool.
    list(APPEND input -key 3185@down,2 -key 3189@down,2 -key 3550@up,2 -key 3554@up,2 -key 3558@up,2
         -sail 3550@79,-26/86,-26.5/92,-24/88,-26.5/81,-26/76,-27/68,-33/66,-39/70,-37/76,-40/82,-42/90,-42/96,-42)
    # Firing every way in turn from 2520, which sinks the gun beside the
    # way, the prison and its island's gun.
    set(sides a d w s)
    set(at 0)
    foreach(frame RANGE 2520 4599 3)
        math(EXPR side "${at} % 4")
        list(GET sides ${side} key)
        list(APPEND input -key ${frame}@${key},2)
        math(EXPR at "${at} + 1")
    endforeach()
    # The steering let go in the whirlpool; the results, then CONTINUE.
    list(APPEND input -sail 4550@ -click 4800@320,306)
    record_game(arcade 5200 2 -every 200 ${input})
endif()

gamedata_end("${release}" "${slug}")
