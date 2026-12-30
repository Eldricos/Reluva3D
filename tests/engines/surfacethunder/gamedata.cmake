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
#   readers   every file of a kind Reluva reads, read: what each decodes
#             to, or why it doesn't (decode)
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
#   arcade2   the second mission, "All Ahead Full", from the officer the
#             first left (its route played again first, unrecorded): its
#             20 rafts rescued, through its exit, to its results
#   arcade3   the third mission, "Splashdown", from the officer the
#             second left (the first two played again, unrecorded): its
#             three zeppelins shot down, through its exit, to its results
#   arcade4   the fourth mission, "Be Mine", from the officer the third
#             left (the first three played again, unrecorded): the
#             destroyer sunk and the radar station destroyed, through its
#             exit, to its results
#   arcade5   the fifth mission, "No Time to Spare", from the officer the
#             fourth left (the first four played again, unrecorded): nine
#             rafts rescued and out through the exit in its 90 seconds,
#             to its results
#   arcade6   the sixth mission, "Dive, Dive, Dive", from the officer
#             the fifth left (the first five played again, unrecorded):
#             under the minefields in a chain of subs, the oil rig
#             torpedoed, through its exit, to its results
#   arcade7   the seventh mission, "Flying Buzz Saw", from the officer
#             the sixth left (the first six played again, unrecorded):
#             the gate towers and the three carriers sunk, through its
#             exit, to its results
#   arcade8   the eighth mission, "Guns-a-Blazing", from the officer
#             the seventh left (the first seven played again,
#             unrecorded): the shipyards, radar and gate tower that hold
#             its gates destroyed, through its exit, to its results
#   arcade9   the ninth mission, "Smokescreen", from the officer the
#             eighth left (the first eight played again, unrecorded):
#             its gates opened in turn and the enemy base destroyed,
#             through its exit, to its results
#   arcade10  the tenth mission, "Periscope Up", from the officer the
#             ninth left (the first nine played again, unrecorded): the
#             gate tower destroyed, the four oil rigs torpedoed by a chain
#             of subs, through its exit, to its results
#   arcade11  the eleventh mission, "Big Rescue", from the officer the
#             tenth left (the first ten played again, unrecorded): 89 of
#             its 96 life rafts rescued and delivered, through its exit,
#             to its results
#   arcade12  the twelfth mission, "Nature Call", from the officer the
#             eleventh left (the first eleven played again, unrecorded):
#             its dolphins let out and led to the port, through its exit,
#             to its results
#   arcade13  the thirteenth mission, "Mother Goose", from the officer
#             the twelfth left (the first twelve played again,
#             unrecorded): 31 life rafts rescued and delivered, through
#             its exit, to its results
#   arcade14  the fourteenth mission, "Full of Hot Air", from the officer
#             the thirteenth left (the first thirteen played again,
#             unrecorded): its four power generators destroyed and the
#             giant zeppelin downed, through its exit, to its results
#   arcade15  the fifteenth mission, "Nowhere to Run", from the officer
#             the fourteenth left (the first fourteen played again,
#             unrecorded): its six transports sunk, through its exit, to
#             its results
#   arcade16  the sixteenth mission, "Hide and Seek", from the officer
#             the fifteenth left (the first fifteen played again,
#             unrecorded): the cloaking secret base destroyed, through its
#             exit, to its results
#   arcade17  the seventeenth mission, "Blackout", from the officer the
#             sixteenth left (the first sixteen played again, unrecorded):
#             its six radar stations destroyed, through its exit, to its
#             results
#   arcade18  the eighteenth mission, "Playing with Fire", from the
#             officer the seventeenth left (the first seventeen played
#             again, unrecorded): its prison destroyed, through its exit,
#             to its results
#   arcade19  the nineteenth mission, "Bombs Away", from the officer
#             the eighteenth left (the first eighteen played again,
#             unrecorded): its rocket destroyed, through the second exit,
#             to its results
#   arcade20  the twentieth mission, "THE MOTHER LODE", from the officer
#             the nineteenth left (the first nineteen played again,
#             unrecorded): its eleven docks, five gate towers and five
#             far docks, shipyards and sub pen destroyed, to its results
#   arcadeall a new officer's mission select with all twenty missions
#             open, by its top double-clicked with Ctrl, Alt and Shift
#             held
#   arcadelost the fourth mission, opened as arcadeall does, lost: the
#             ship stopped at its western channel's head without
#             firing, the destroyer sinking it until no ships are left;
#             "FAILED MISSION", and YES to try it again
#   network   two copies at once on this machine's network: one hosts
#             Classic over TCP/IP, the other joins it by its TCP/IP
#             screen, both place their fleets and fire at the other's
#             ships to a win; what each copy holds of both fleets at the
#             end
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

if(STEP STREQUAL "readers")
    record_run(decode "files read" surfacethunder decode "${game_dir}")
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
# with renderer `type` (or, with `keep_save` set, the step's save folder
# as it is), with `ARGN` for its input and frames kept: its output, then
# each frame kept and each file in the save folder.
function(record_game name until type)
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/shots/${name}")
    file(MAKE_DIRECTORY "${dir}/shots/${name}")
    if(NOT keep_save)
        file(REMOVE_RECURSE "${dir}/save")
        file(MAKE_DIRECTORY "${dir}/save")
        write_settings("${dir}/save" ${type})
    endif()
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

# The a, d, w and s keys in turn, one every 3 frames from `from` to `to`,
# appended to <var>: firing every way.
function(fire_around var from to)
    set(sides a d w s)
    set(out ${${var}})
    set(at 0)
    foreach(frame RANGE ${from} ${to} 3)
        math(EXPR side "${at} % 4")
        list(GET sides ${side} key)
        list(APPEND out -key ${frame}@${key},2)
        math(EXPR at "${at} + 1")
    endforeach()
    set(${var} "${out}" PARENT_SCOPE)
endfunction()

# A course to steer from `frame`, appended to <var>: the places in ARGN,
# written out in pieces, joined.
function(course var frame)
    string(JOIN "" path ${ARGN})
    set(${var} ${${var}} -sail ${frame}@${path} PARENT_SCOPE)
endfunction()

# <key> (as -key takes it, "a,2") appended to <var> every <step> frames
# from <from> to <to>.
function(press_every var key from to step)
    set(out ${${var}})
    foreach(frame RANGE ${from} ${to} ${step})
        list(APPEND out -key ${frame}@${key})
    endforeach()
    set(${var} "${out}" PARENT_SCOPE)
endfunction()

if(STEP MATCHES "^arcade([2-9]|1[0-9]|20)?$")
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
    fire_around(input 2520 4599)
    # The steering let go in the whirlpool; the results, then CONTINUE.
    list(APPEND input -sail 4550@ -click 4800@320,306)
endif()

if(STEP STREQUAL "arcade")
    record_game(arcade 5200 2 -every 200 ${input})
endif()

# Mission select's hidden band across its top (control 0x10020), double-
# clicked with Ctrl, Alt and Shift held, opens every mission for the
# officer (running.md says how): from a new officer, as the first step.
if(STEP STREQUAL "arcadeall")
    set(input -key 60@escape -click 150@200,298 -key 300@e -key 320@l -key 340@d -click 400@528,332
              -click 500@573,433 -key 600@shift,60 -key 600@ctrl,60 -key 600@alt,60 -click 620@320,50
              -click 624@320,50)
    record_game(arcadeall 720 2 -every 50 -shots-from 600 ${input})
endif()

# A lost mission, by the way arcadeall opens every mission: the list
# scrolled to its top by its up arrow and "IV. Be Mine" picked, OK and its
# briefing. The ship goes up the western channel (arcade4's course) and
# stops at its head, not firing, where the destroyer circles: it sinks
# the ship and each that comes back in its place, and with none left the
# results say "FAILED MISSION", "Try Mission Again?"; YES starts the
# mission again.
if(STEP STREQUAL "arcadelost")
    set(input -key 60@escape -click 150@200,298 -key 300@e -key 320@l -key 340@d -click 400@528,332
              -click 500@573,433 -key 600@shift,60 -key 600@ctrl,60 -key 600@alt,60 -click 620@320,50
              -click 624@320,50)
    foreach(frame RANGE 700 860 10)
        list(APPEND input -click ${frame}@274,172)
    endforeach()
    list(APPEND input -click 900@120,231 -click 940@573,433 -click 1140@578,433 -key 1440@return,3
         -key 1500@up,8 -key 1985@down,8 -click 5600@284,338)
    course(input 1505 -31.4,60/-31.65,65.7/-31.9,68.5/-32.2,71.5/-32.5,74.4/-32.0,77.9/-31.3,81/-30.5,86/-28,89.5)
    record_game(arcadelost 5900 2 -every 250 ${input})
endif()

# The second mission, "All Ahead Full", from the officer the first left:
# its 20 rafts rescued and through its exit, to its results. The places
# are the game's (x, z); running.md says what is there.
if(STEP MATCHES "^arcade([2-9]|1[0-9]|20)$")
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/save")
    file(MAKE_DIRECTORY "${dir}/save")
    write_settings("${dir}/save" 2)
    run_tool(first surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 5200 -save "${dir}/save"
             ${input})
    # Arcade Battleship, the officer chosen, mission select's OK and the
    # briefing; the objective's box closed.
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Ahead over the first six rafts, round the first port to deliver
    # them (the gate opening at six), through it and over two more.
    list(APPEND input -key 900@up,8)
    course(input 905 -82,-62/-73.6,-63.2/-70,-62/-65.6,-59.6/-62,-62/-57.6,-62.2/-54,-58
         /-49.1,-55.8/-46,-58/-39.5,-58.4/-34,-54/-31.6,-55.8/-26,-50/-24,-47/-28,-45/-31,-49/-27,-51/-24,-47
         /-23,-43/-22,-38/-22,-34/-25.4,-30.4/-27,-32.4/-60,-32.4)
    fire_around(input 1000 2010)
    # Slowed, then ahead, firing forward to sink the gun on the western
    # island; a barrel there bursts and sets the ship alight.
    list(APPEND input -key 2040@down,2 -key 2046@down,2 -key 2052@down,2 -key 2115@up,8 -key 2325@down,2
         -key 2331@down,2 -sail 2332@)
    foreach(frame RANGE 2200 2348 4)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    # Burning: east, out of the barrel's fire, round until it's out, then
    # west, sunk by the flame turret; back where it sank, firing to port
    # sinks the turret while the ship can't be hurt.
    list(APPEND input -key 2352@up,8)
    course(input 2352 -40,-31/-30,-31/-26,-29/-27,-26.5/-31,-26/-35,-27.5/-35.5,-31
         /-32,-33.5/-27,-32/-26,-29/-27,-26.5/-31,-26/-35,-27.5/-35.5,-31/-32,-33.5/-27,-32/-26,-29/-27,-26.5
         /-31,-26/-35,-27.5/-35.5,-31/-32,-33.5/-27,-32)
    course(input 2975 -38,-29/-44,-28.3/-48.25,-27.9/-52,-27.3/-55,-28.5/-57.5,-31.75/-59.5,-29.5/-62,-32.8/-66,-33.3
         /-62.5,-35/-59.5,-29.5/-62,-32.8/-66,-33.3/-62.5,-35/-59.5,-29.5/-62,-32.8/-66,-33.3)
    foreach(frame RANGE 3150 3450 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # Ahead again over the channel's rafts, round the second port to
    # deliver them, then the last one in the channel and the one to the
    # south-west, each brought back past it.
    list(APPEND input -key 3310@up,8)
    course(input 4100 -52,-27.5/-46,-27/-40,-28/-38.5,-32/-41,-36/-48,-36/-54,-36.5/-59,-34/-59.5,-29.5/-62,-32.8
         /-66,-33.3/-62.5,-35/-59.5,-29.5/-62,-32.8/-66,-33.3)
    course(input 4700 -71,-40/-75.5,-42.8/-78.25,-42.6/-77,-45.5/-72.5,-44.5/-69.5,-38/-66,-34/-61.5,-31/-63,-34.5
         /-66,-33.3/-61.5,-31/-63,-34.5)
    # North, firing, over the last seven rafts; sunk on the way and back,
    # round the last port to deliver them, and through the exit (open at
    # 20) into the whirlpool, to the results.
    course(input 5400 -74,-34/-77,-28.5/-78,-26/-75.1,-17.4/-70,-18/-66,-10/-66,-2/-60.9,2.5/-61.1,7.5/-66,10/-62,18
         /-58.2,17.9/-62,22/-70,29.6/-74,26/-83.1,21.2/-86,22/-94,26/-96.4,29.2)
    fire_around(input 5400 6399)
    course(input 6400 -76,26/-83.1,21.25/-90,24/-96.4,29.25/-101,28/-105,26/-106.5,30.5/-102,31/-105,26
         /-106.5,30.5/-102,31/-105,26/-106.5,30.5/-102,31/-105,26)
    fire_around(input 6400 7400)
    foreach(frame RANGE 6500 7400 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 7410 -103,25/-105.8,21/-106,17/-105.3,14/-104.75,11/-104.75,9)
    fire_around(input 7410 7700)
endif()

if(STEP STREQUAL "arcade2")
    set(keep_save TRUE)
    record_game(arcade2 8100 2 -every 200 ${input})
endif()

# The third mission, "Splashdown", from the officer the second left (its
# route played again first, unrecorded): its three zeppelins shot down
# with air rockets and through its exit, to its results.
if(STEP MATCHES "^arcade([3-9]|1[0-9]|20)$")
    run_tool(second surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 8100 -save "${dir}/save"
             ${input})
    # Arcade Battleship, the officer chosen, mission select's OK and the
    # briefing; the objective's box closed.
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Ahead down the channel and over the first crate of air rockets,
    # which shows the others; slowed, the power-up chosen.
    list(APPEND input -key 900@up,8 -key 1290@down,8 -key 1300@q,2)
    course(input 905 14,-26/20,-30/22,-34/27,-40/26,-46/29.2,-51.4)
    # The rockets fly straight ahead: fired as the zeppelins come up the
    # bay, two fall ahead of the bow; then south, round, and back at the
    # third as it hangs behind. The exit's gate opens as it falls.
    course(input 1522 29.5,-62)
    course(input 1640 36,-57/40,-54)
    foreach(frame RANGE 1430 1526 8)
        list(APPEND input -key ${frame}@e,2)
    endforeach()
    foreach(frame RANGE 1672 1730 8)
        list(APPEND input -key ${frame}@e,2)
    endforeach()
    # Ahead, firing every way, round the bay, up the east side of the
    # port's pier, west to the gate and into the whirlpool; the steering
    # let go there, so that the results can show.
    list(APPEND input -key 1702@up,8)
    course(input 1700 32.1,-60.1/30,-66/22,-74/14,-74/10,-82/6,-90/2,-98/-6,-102/-14,-102/-22,-102/-30,-102
           /-34,-94/-34,-86/-38,-78/-42,-70/-45,-60/-43.5,-52/-42.5,-45/-43,-40/-47,-37/-52,-36/-54,-33/-54.2,-29.2)
    fire_around(input 1740 3550)
    list(APPEND input -sail 3600@)
endif()

if(STEP STREQUAL "arcade3")
    set(keep_save TRUE)
    record_game(arcade3 4000 2 -every 200 ${input})
endif()

# The fourth mission, "Be Mine", from the officer the third left (the
# first three played again, unrecorded): the destroyer and the radar
# station destroyed and through the exit, to its results.
if(STEP MATCHES "^arcade([4-9]|1[0-9]|20)$")
    run_tool(third surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 4000 -save "${dir}/save"
             ${input})
    # Arcade Battleship, the officer chosen, mission select's OK and the
    # briefing; the objective's box closed.
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Full ahead up the start's channel, threading its minefield (a mine
    # goes off only within about 1), slowed at its head and firing ahead
    # at the destroyer as it circles the top passage, sunk once by it and
    # sinking it once back.
    list(APPEND input -key 900@up,8 -key 1385@down,8)
    course(input 905 -31.4,60/-31.65,65.7/-31.9,68.5/-32.2,71.5/-32.5,74.4/-32.0,77.9/-31.3,81/-30.5,86/-28,89.5
           /-18,91.5)
    foreach(frame RANGE 1300 2026 4)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    # Ahead, firing every way: east along the top, down the eastern
    # channel over a health crate, west, south down the western side and
    # east along the south, then north through the open gate.
    list(APPEND input -key 2030@up,8)
    course(input 2030 -10,92/-4,89/-2,84/-1.5,76/2.4,70.4/-1,62/-1,56/1,46/2,38/-2,33/-10,31/-20,31/-30,30/-34,26
           /-33,20/-32,15.6/-30,10/-28.4,3/-26,2/-18,2/-10,2/-2,2/6,2/14,2/22,8/26,16/30,24/34,28)
    fire_around(input 2030 3520)
    # On north over the invincibility crate, east through the second gate,
    # and round the radar's island anticlockwise about 7.5 out, where the
    # side guns' shells fall, firing to port until it falls; then north
    # through the exit, opened by its fall, into the whirlpool, the
    # steering let go there.
    course(input 3522 34,36/33.75,40.2/34,48/36,53/42,54/50,54/58,56/65.2,60.8/67.4,55.5/72.7,53.3/78.0,55.5
           /80.2,60.8/78.0,66.1/72.7,68.3/67.4,66.1/65.2,60.8/67.4,55.5/72.7,53.3/78.0,55.5/80.2,60.8/78.0,66.1
           /72.7,68.3/67.4,66.1)
    fire_around(input 3522 3878)
    foreach(frame RANGE 3880 4150 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    course(input 4160 72,68/70.3,71/70,75/69.9,78.75)
    list(APPEND input -sail 4250@)
endif()

if(STEP STREQUAL "arcade4")
    set(keep_save TRUE)
    record_game(arcade4 4800 2 -every 200 ${input})
endif()

# The fifth mission, "No Time to Spare", from the officer the fourth left
# (the first four played again, unrecorded): nine rafts rescued and out
# through the exit before its time runs out, to its results.
if(STEP MATCHES "^arcade([5-9]|1[0-9]|20)$")
    run_tool(fourth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 4800 -save "${dir}/save"
             ${input})
    # Arcade Battleship, the officer chosen, mission select's OK and the
    # briefing; the objective's box closed.
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Full ahead, firing every way, Up again every 150 frames so that the
    # ship goes on after it sinks: north over two rafts and the switch
    # that opens the gate before them, west over the third; slowed to turn
    # in the narrow channel at the switch for the two gates west (a
    # switch flips its gates each time the ship comes up to it), north
    # over two more, west over four, north over two, and round to the
    # port to deliver them, which opens the gate north of it; through the
    # exit's gate as it shuts, about 2600 frames (90 seconds) on, and into
    # the whirlpool.
    list(APPEND input -key 900@up,8 -key 1925@down,2 -key 2062@down,2 -key 2200@up,8)
    foreach(frame RANGE 1050 1850 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    foreach(frame RANGE 2300 4400 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 905 86.0,-106.0/86.0,-99.0/82.0,-94.0/82.0,-86.0/83.8,-77.4/82.0,-74.0/82.0,-66.0/78.0,-62.0
           /70.0,-62.0/64.8,-61.2/62.0,-62.0/58.0,-54.0/54.0,-50.0/50.0,-46.0/46.0,-46.0/40.0,-48.0/39,-51/38.2,-55
           /38.2,-58.5/38,-52/39,-48/44,-46/50,-41.6/50.3,-34/50,-26/50.75,-20/46,-24/42,-26/37,-26/33.62,-26
           /29.25,-26.12/25.75,-24.75/23.25,-22.5/22,-18/21,-12/18.5,-6/14,-1.5/8,-1.5/3,1/2,6/2.5,12/5.5,18
           /7.38,21/10,25.5/18,26/26,26/30.2,26/26,30/26,38/26,42/26,46/26,58/26,66/26,74/26.38,82.12)
    fire_around(input 1000 4490)
endif()

if(STEP STREQUAL "arcade5")
    set(keep_save TRUE)
    record_game(arcade5 4000 2 -every 200 ${input})
endif()

# The sixth mission, "Dive, Dive, Dive", from the officer the fifth left
# (the first five played again, unrecorded): the oil rig destroyed and out
# through the exit, to its results. The minefields and the turrets on the
# way are passed as a submarine: a sub-call crate, used (Q, then E), puts
# the player in a sub that runs about 1015 frames on its air, then hands
# back to the battleship where it stops. Only the battleship picks crates
# up, and it holds one, so each sub stops on the next crate and waits out
# its air for the battleship to take it.
if(STEP MATCHES "^arcade([6-9]|1[0-9]|20)$")
    run_tool(fifth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 4000 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Over the crate by the start and into the first sub, east past the
    # ranging turrets to (13,-102); Up again every 150 frames.
    list(APPEND input -key 900@up,4)
    course(input 905 -85.6,-107/-80,-107)
    list(APPEND input -key 1000@q,2 -key 1010@e,2)
    foreach(frame RANGE 1100 2000 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 1100 -78.0,-106.0/-70.0,-106.0/-62.0,-106.0/-54.0,-106.0/-46.0,-106.0/-38.0,-106.0/-34.0,-110.0
           /-26.0,-112.0/-18.0,-110.0/-10.0,-106.0/-2.0,-102.0/6.0,-102.0/14.0,-102.0)
    # The battleship north to the crate at (30,-80.8); the second sub west
    # past the flame turrets and the dock to the crate at (-7.4,-21.1),
    # firing torpedoes (W) as it goes, and stopped there.
    course(input 1990 22,-102/26,-98/30,-90/30,-80.8)
    list(APPEND input -key 2045@up,8 -key 2200@up,8 -key 2350@up,8 -key 2450@q,2 -key 2460@e,2 -key 2470@up,8)
    course(input 2470 26,-71/18,-70/10,-70/2,-70/-2,-66/-6,-62/-14,-62/-18,-54/-18,-50/-14,-42/-12,-34/-10,-30
           /-7.4,-21.1)
    foreach(frame RANGE 2470 3300 10)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    list(APPEND input -key 3303@down,6)
    # The third sub east and north, under both minefields, to the crate at
    # (33,15.25).
    list(APPEND input -key 3505@q,2 -key 3515@e,2 -key 3525@up,8)
    course(input 3525 -2,-26/6,-26/14,-26/22,-26/26,-28/30,-30/34,-26/34,-18/34,-10/34,-2/34,6/34,14/33,15.25)
    foreach(frame RANGE 3530 4400 10)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    list(APPEND input -key 4409@down,6)
    # The fourth sub west to the crate at (-57,27.2), short of the oil
    # rig's basin.
    list(APPEND input -key 4560@q,2 -key 4570@e,2 -key 4580@up,8)
    course(input 4580 26,18/10,17/-6,10/-22,7/-34,14/-46,18/-54,21/-57,27.2)
    foreach(frame RANGE 4590 5480 10)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    list(APPEND input -key 5482@down,6)
    # The fifth sub into the basin, stopped about 5 from the rig facing it,
    # torpedoes every 5 frames until it falls (3000 a hit, under the
    # destroyers' depth charges); then round it to the exit's gate, opened
    # by its fall, where the air runs out; the battleship on through the
    # gate, the steering let go before the whirlpool.
    list(APPEND input -key 5600@q,2 -key 5610@e,2 -key 5620@up,8)
    course(input 5620 -58,34/-58,40/-61,45/-66,50.5)
    list(APPEND input -key 5855@down,6)
    foreach(frame RANGE 5640 6230 5)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    list(APPEND input -key 6235@up,8)
    course(input 6235 -62.0,50.0/-62.0,58.0/-66.0,62.0/-74.0,62.0/-82.0,66.0/-82.0,72.0/-82.0,74.0/-82.0,84.0/-82,86)
    list(APPEND input -key 6650@up,8 -sail 6800@)
endif()

if(STEP STREQUAL "arcade6")
    set(keep_save TRUE)
    record_game(arcade6 7400 2 -every 200 ${input})
endif()

# The seventh mission, "Flying Buzz Saw", from the officer the sixth left
# (the first six played again, unrecorded): the three carriers sunk and
# out through the exit, to its results. A chain of gates stands between:
# each opens when something behind the last falls (running.md). Three of
# the ship's lives go on the way (one as the sub), the most it can lose
# and go on; each time it comes back where it sank, whole.
if(STEP MATCHES "^arcade([7-9]|1[0-9]|20)$")
    run_tool(sixth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 7400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Slowed through the prison's pocket and ahead again after it.
    list(APPEND input -key 7330@down,3 -key 7560@up,8)
    # Full ahead, Up again every 150 frames (but for two by the prison) so
    # that the ship goes on after it sinks: west over the rafts by the
    # start, north and east to deliver them at the port at (-42,-54), then
    # east over more to the port at (54,-62); five delivered open the gate
    # at (50,-46).
    list(APPEND input -key 900@up,8)
    foreach(frame RANGE 1050 10650 150)
        if(NOT frame EQUAL 7350 AND NOT frame EQUAL 7500)
            list(APPEND input -key ${frame}@up,8)
        endif()
    endforeach()
    course(input 905 -70.0,-110.0/-78.0,-106.0/-80.3,-106.3/-86.0,-106.0/-85.0,-108.0/-86.0,-106.0/-94.0,-98.0
           /-94.0,-90.0/-86.0,-86.0/-78.0,-86.0/-75.2,-83.9/-70.0,-82.0/-62.0,-82.0/-62.0,-74.0/-61.3,-69.2
           /-62.0,-66.0/-62.0,-58.0/-58.9,-49.4/-58.0,-54.0/-50.0,-54.0)
    course(input 2012 -46.0,-50.0/-38.0,-46.0/-38.0,-48.0/-34.0,-50.0/-26.0,-46.0/-23.5,-46.5/-18.0,-46.0
           /-14.0,-54.0/-11.4,-58.4/-6.0,-54.0/2.0,-54.0/8.5,-55.2/10.0,-50.0/5.8,-40.8/2.0,-46.0/-3.3,-41.0
           /2.0,-46.0/5.0,-44.0/10.0,-46.0/18.0,-46.0/26.0,-50.0/30.0,-54.0/38.0,-62.0/47.2,-70.0/49.7,-64.6
           /50.0,-62.0/51.0,-58.0)
    # North through that gate to the enemy dock at (74,18), rammed firing
    # ahead until it sinks, which opens the gate at (70,34).
    course(input 3631 50,-40/50,-30/51,-20/52,-10/54,0/57,8/60,14/64,18/70,18)
    fire_around(input 1000 4400)
    foreach(frame RANGE 4403 4555 3)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    # Through it, twice round the oil rig at (79.8,46.6) at 7.5 firing to
    # port until it falls, which opens the gate at (54,30).
    course(input 4560 66,20/67,22/68.3,25/69,29/69.6,32/70,36/71,40/74.5,41.3/79.8,39.1/85.1,41.3/87.3,46.6
           /85.1,51.9/79.8,54.1/74.5,51.9/72.3,46.6/74.5,41.3/79.8,39.1/85.1,41.3/87.3,46.6/85.1,51.9/79.8,54.1
           /74.5,51.9/72.3,46.6)
    foreach(frame RANGE 4600 5020 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # Back south to the health crate at (55,-13.4), north through that
    # gate past the combo turret (firing to port at it), west to the
    # prison at (-23.1,-22.3), passed firing ahead and to port until it
    # falls, which opens the gate at (34,54); through it, round the north
    # past the flame turrets to deliver at the port at (2,70), and west to
    # the GateTowers' water, along z 34.5.
    course(input 5030 87.5,50/80,54/74,52/72,46/71,40/70,36/69.6,32/69,29/68.3,25/66,22/62,20/58,14/55,6/55,-5
           /55,-13.4/50,-17/46,-12/50,-4/54,6/56,16/55,24/54,28/56,32/56,40/56,48/50,48/44,47/38,40/30,34/22,30
           /18,26/18,18/14,10/14,6/10,2/2,-2/-2,-6/-6,-10/-11,-14/-16,-15/-21,-16/-26,-16.5/-31,-17/-34.5,-18
           /-35,-15/-32,-12.8/-26,-12.5/-20,-12.5/-14,-13/-10,-12/-6,-8/0,-4/6,-1/10,2/14,6/14,10/18,18/18,26
           /22,30/26,34/30,39/30,44/32.5,48/34,51/34,56/34,62/42,66/50,70/54,78/54,86/46,90/38,90/30,86/22,86
           /14,82/6,78/-2,74/-10,66/-18,62/-26,54/-34,50/-42,46/-44,42/-46,38/-48,35.5/-72,35.5)
    fire_around(input 5030 6247)
    foreach(frame RANGE 6250 6600 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    fire_around(input 6603 6757)
    foreach(frame RANGE 6760 8600 6)
        math(EXPR port "${frame} + 3")
        list(APPEND input -key ${frame}@w,2 -key ${port}@a,2)
    endforeach()
    fire_around(input 8603 10600)
    # Slowed to a crawl with the western tower 7.2 to port and a little
    # ahead, firing to port; the sub (E) called as the enemy sub closes,
    # firing torpedoes until the two sink each other: the battleship comes
    # back where it was, whole and invincible for a while, and the tower
    # falls.
    list(APPEND input -key 10560@down,4 -key 10652@down,5 -key 10700@down,5)
    foreach(frame RANGE 10560 11889 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    list(APPEND input -key 10785@e,2)
    foreach(frame RANGE 10800 11060 6)
        list(APPEND input -key ${frame}@w,2)
    endforeach()
    list(APPEND input -key 11075@up,1 -key 11125@down,1)
    # Round and south into the inlet, stopped with the eastern tower 7.6
    # to port and a little ahead, held there (500 ahead, now and then
    # 1500 astern) until it falls, which opens the gate at (-54,22).
    list(APPEND input -key 11330@up,8)
    course(input 11330 -64,36/-66,40/-62,43.5/-57,41/-55.3,36/-55.3,33/-55.3,20)
    list(APPEND input -key 11604@down,6)
    foreach(frame RANGE 11893 11938 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    list(APPEND input -key 11690@down,1 -key 11720@up,1 -key 11810@down,1 -key 11840@up,1 -key 11940@up,6)
    # Through it into the carriers' basin, slowed on the line two of them
    # sail (from (-60,2) to (-79,-11)), where the ship sinks and comes back
    # whole, invincible for a while: those two sink as they pass, firing
    # to starboard, the ship rocked astern and ahead between them.
    course(input 11940 -55.3,16/-56,10/-57,2/-56.6,-4.9/-61.1,-8.9/-64.1,-11.6/-66.8,-14/-69,-16)
    list(APPEND input -key 12225@down,4)
    foreach(frame RANGE 11941 13128 3)
        list(APPEND input -key ${frame}@d,2)
    endforeach()
    list(APPEND input -sail 12570@ -key 12570@down,10 -key 12680@up,10 -key 12745@down,10 -key 12855@up,10
         -key 12920@down,10 -key 13030@up,10)
    # Alongside the third, east of it, twice as it goes north at x -80,
    # firing every way; it sinks, which opens the exit's gate at (-94,-14);
    # through it, the steering let go before the whirlpool, to the
    # results.
    course(input 13130 -70,-12/-76,-8/-77.5,-3/-77,3/-76.5,10/-76.5,16/-80,20/-84,18)
    course(input 13490 -88,12/-89,4/-86,-4/-80,-8/-74,-12/-68,-11/-62,-8/-64,0/-69,1/-73,4/-73,10/-74,16/-78,21
           /-82,21/-86,17)
    course(input 14330 -88,10/-88,2/-88,-6/-92,-12/-96,-14/-102,-14)
    list(APPEND input -sail 14670@)
    fire_around(input 13130 14600)
endif()
if(STEP STREQUAL "arcade7")
    set(keep_save TRUE)
    record_game(arcade7 15300 2 -every 200 ${input})
endif()

# The eighth mission, "Guns-a-Blazing", from the officer the seventh left
# (the first seven played again, unrecorded): shipyards, a radar and a
# gate tower destroyed for the gates they hold shut, the shipyard by the
# exit sunk, and out through the exit, to its results (running.md). Three
# of the ship's lives go on the way.
if(STEP MATCHES "^arcade([89]|1[0-9]|20)$")
    run_tool(seventh surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 15300 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Up keeps the throttle full, and again after each sinking; Down
    # slows the ship to stop where a broadside reaches. A fire key held
    # each time a side is to bear, the rest of the way all four in turn.
    # West to the switch at (-69.9, -22.3), which opens the gate south of
    # it, then north to shipyard 30.
    foreach(frame RANGE 900 1200 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    list(APPEND input -key 1235@down,4)
    foreach(frame RANGE 1470 1770 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 905 -46,-30/-58,-30/-62,-17/-67,-16.5/-70,-20/-72.6,-19/-72.6,-14/-72.6,-8/-70,2/-74.6,12
           /-74.6,22/-74.6,40)
    list(APPEND input -key 1992@down,5)
    foreach(frame RANGE 1990 2059 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # Through the gate the shipyard held, west to the radar.
    list(APPEND input -key 2062@up,8)
    foreach(frame RANGE 2200 2650 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 2062 -71,30/-70,34/-70,42/-72,47/-80,47/-90,48/-94,54/-97,57.6/-108,57.6)
    fire_around(input 1000 1987)
    fire_around(input 2063 2636)
    list(APPEND input -key 2676@down,5)
    foreach(frame RANGE 2640 2790 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # The ship sinks there and comes back. South down the west side and
    # east along the bottom channel (sunk again, and an extra life taken),
    # then north up the flame channel (sunk a third time) to the shipyard
    # at (-6, -30).
    foreach(frame RANGE 2800 7600 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 2800 -108,56/-114.8,55.5/-117,50/-112.2,43.7/-106,40/-102,34/-102,24/-100,14/-94,8/-90.5,4
           /-90.5,-2/-94,-8/-98,-14/-96,-24/-96,-36/-100,-44/-104,-52/-110,-58/-116,-60.5/-110,-62)
    course(input 4250 -104,-64.5/-97,-66/-90,-66/-86,-62/-80,-58/-62,-57/-50,-56/-44.75,-55.75/-40,-60/-34,-66
           /-20,-66.5/0,-66.5/20,-66/40,-66/41.5,-72.5/50,-68/66,-66/78,-64/82,-60/94,-58/96,-50/96,-42/98,-36
           /98,-30/90,-31/80,-33/60,-33/42,-28/30,-33/6,-33/2,-28/2,-14/6,-4)
    fire_around(input 2800 7597)
    foreach(frame RANGE 7600 8800 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 7600 8,-33.5/3,-35.5/1.4,-33/1.4,-26/2,-18/3.8,-12/3.8,-2/3.8,4/6,10)
    list(APPEND input -key 7736@down,6)
    foreach(frame RANGE 7736 7799 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    # Through the gate north of it and round the middle loop, over the
    # armour and health crates its reveal box shows, to the turret at
    # (-7.9, 12), then the gate tower beside it from the north.
    list(APPEND input -key 7802@up,8)
    foreach(frame RANGE 9050 9800 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 8011 6,-2/10,1/14,4/18,8/22,10/30,10.5/34.8,10/38,4/38.1,2/38,8/37.6,19/44,19/48,18/50,30/50,46
           /44,52/30,54/26,48/24,40/20,36/18,28/12,24/6,21/2,18/-3,18.6/-6,19.4/-14,19.4)
    list(APPEND input -key 9866@down,6)
    fire_around(input 7804 9862)
    foreach(frame RANGE 9866 9929 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    list(APPEND input -key 9935@up,2)
    course(input 9935 -9.8,19.6/-9.8,17/-9.7,4)
    list(APPEND input -key 10014@down,2)
    foreach(frame RANGE 9936 10278 3)
        list(APPEND input -key ${frame}@d,2)
    endforeach()
    # The tower down, the gate west opens; the battleship behind it sinks
    # and the next opens. Up the gauntlet to the teleport, east up the
    # channel it leads to, west along the top one, and into the basin of
    # the shipyard by the exit.
    fire_around(input 10283 13289)
    list(APPEND input -key 10287@up,8)
    course(input 10287 -11,13/-14,12.6/-24,12.6/-32,9.5/-35,9.2/-44,9.2)
    list(APPEND input -key 10588@down,6)
    foreach(frame RANGE 10802 11702 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 10802 -38.5,16/-38,24/-38,32/-38,46/-38,58/-35,62.5/-33.6,64.6/-36,67/-38,71/-38.1,72.9/-38.1,74)
    foreach(frame RANGE 11380 13480 150)
        list(APPEND input -key ${frame}@up,8)
    endforeach()
    course(input 11375 95.5,20/96,27.8/96,36/96,46/99,51/103.6,53.4/100,58/97,66/97.4,80.5/98.3,91.9/94,92.5/80,92
           /60,91/40,86/24,88/12,88/7,92/3,99/3,103.6/-5,101.5/-30,101.5/-55,101.2/-64,99/-76,97/-86,94/-90.6,92
           /-90.6,100/-90.6,106)
    # Stopped across the basin, a port broadside sinks the shipyard and
    # its gate opens; south through it into the whirlpool, the steering
    # let go so that nothing holds the ship as the mission ends.
    foreach(frame RANGE 13293 13359 3)
        list(APPEND input -key ${frame}@a,2)
    endforeach()
    list(APPEND input -key 13318@down,6)
    course(input 13362 -90,100/-93,96/-94,91/-94,87/-93.8,83.5/-93.9,79.5/-93.9,77.7/-93.9,76)
    list(APPEND input -sail 13640@)
endif()
if(STEP STREQUAL "arcade8")
    set(keep_save TRUE)
    record_game(arcade8 14100 2 -every 200 ${input})
endif()

# The ninth mission, "Smokescreen", from the officer the eighth left (the
# first eight played again, unrecorded): each gate opened by what holds
# it, the enemy base destroyed for the gate its script keeps shut, and
# out through the exit, to its results (running.md). Five of the ship's
# lives go on the way, the two extra-life crates' among them.
if(STEP MATCHES "^arcade(9|1[0-9]|20)$")
    run_tool(eighth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 14100 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Up keeps the throttle full; Down stops the ship where a broadside
    # reaches, and the Up presses pause while it holds still. A fire key
    # held each time a side is to bear, the rest of the way all four in
    # turn. North up the start's channel over the armour and health
    # crates (the armour lifts the most to 40000), stopped by the oil rig
    # at (-105.7, 2.4) to sink it from the west: the gate north of it
    # opens.
    press_every(input up,8 900 1500 150)
    course(input 905 -106,-50/-106,-30/-109,-22/-111.6,-15.6/-109,-11/-111,-5/-112.5,0)
    list(APPEND input -key 1530@down,5)
    fire_around(input 1000 1519)
    press_every(input d,2 1560 1758 3)
    # Through it, and stopped west of the combo turret on the island at
    # (-88.15, 36.17), which holds the gap between the basin's halves.
    press_every(input up,8 1770 2070 150)
    course(input 1770 -112,4/-107,10/-106,18/-99,24/-95.6,29/-95.6,40)
    fire_around(input 1761 2196)
    list(APPEND input -key 2215@down,5)
    press_every(input d,2 2200 2308 3)
    # Over the switch at (-74, 20.5), which opens the gate south of it,
    # east along the bottom of the map, through the gauntlet of turrets
    # in the south basin and up the narrow channel north of it.
    foreach(frame RANGE 2312 8912 150)
        if(frame LESS 6660 OR frame GREATER 7300)
            list(APPEND input -key ${frame}@up,8)
        endif()
    endforeach()
    course(input 2312 -93,33/-86,31.5/-79,28.5/-74.5,24/-74,18/-74,10/-74,2/-74,-4)
    fire_around(input 2313 9072)
    course(input 3060 -72,-3/-60,-3/-40,-3/-27,-3/-23,-8/-22,-20/-22,-40/-22,-56/-14,-59/0,-59/10,-57/14,-52/20,-50
           /30,-50/38,-46/38,-36/38,-24/38,-16/46,4/56,10)
    # The health and extra-life crates in the east basin, then back west
    # to stop with the gate tower at (53.65, 17.87) off the port side.
    course(input 5420 46,-12/60,-13/71.4,-14.6/80,-10/84.2,-8)
    course(input 5946 76,-11/62,-12/50,-9/43,-3/42,4/45,9/48,11.3/66,11.3)
    list(APPEND input -key 6670@down,5)
    press_every(input a,2 6675 7299 3)
    # The gate, swung open, stands lengthwise in the middle of its gap:
    # through the west half heading north, to the crates the reveal box
    # at (97.1, 40.4) shows (health, armour, extra life).
    list(APPEND input -key 7265@up,8)
    course(input 7265 54,9/57,6.5/59.5,8/60,11/60,14/60,17/60,20/60,23/60,26/66,28/74,27/84,30/88,36/92,43/97,41
           /99.5,35.5/97.5,32.5/99,29)
    fire_around(input 7270 8998)
    # Over the switch at (74.3, 48) and through the gate it opens, to
    # stop with the enemy base at (92.32, 98.01) off the port side: its
    # fall opens the gate at (74, 98).
    course(input 8150 96,27/94.5,32/95,40/92,44/84,45.5/77,46.5/74.3,48/74,52/74,56/74,60/74,64/74.5,68/77,73/80,79
           /83,84/85,88.5/87.5,90.4/100,90.6)
    list(APPEND input -key 9062@down,5)
    press_every(input a,2 9075 9699 3)
    # A health crate, then through that gate and round the north to the
    # basin east of the gate at (-6, 38): stopped heading north for the
    # northern of its two towers, and left there to sink.
    list(APPEND input -key 9205@up,8)
    course(input 9205 92,86/96.35,81.12/93,77/86,79/80,85/76,90/74,94/74,98/74,102/73,107/68,111/56,112/44,111
           /36,108/28,105/23,100/21,92/20,80/19,68/17,56/14,46/10,40/8,36/2,35.9/-10,35.9)
    fire_around(input 9205 11035)
    course(input 10716 10,40/8,35/5,33.5/2,36/1.4,39/1.4,42/1.4,45/1.4,60)
    list(APPEND input -key 11040@down,5)
    press_every(input a,2 11050 11590 3)
    # Back, whole, round the basin and against the gate heading west,
    # where nothing reaches it, for the southern tower.
    list(APPEND input -key 11782@up,8)
    course(input 11782 1.5,49/5,52.5/10,50/10,44/7,38.5/4,36/1,35.5/-10,35.5)
    fire_around(input 11783 12176)
    press_every(input a,2 12180 12369 3)
    # Through the sunk gate past the radar, which falls to the broadsides
    # and opens the gate north of it, to a crate and back. The ship
    # sinks there and comes back with the turning key held, which the
    # game won't take control from until it's let go.
    course(input 12372 -7,38.3/-12,38.5/-20,40/-30,43/-36,45/-50,45)
    fire_around(input 12373 13999)
    course(input 13085 -41,34/-38.2,26.5/-34,30/-32,38/-30,46/-27,52/-26,56/-26,62/-26,68/-26,74/-26,80/-26.2,86)
    # North through both gates into the whirlpool, every key let go
    # before the mission ends.
    list(APPEND input -sail 13525@ -key 13532@up,8)
    course(input 13532 -31,46/-28,52/-26,56/-26,62/-26,68/-26,74/-26,80/-26.2,86/-26.2,95)
    list(APPEND input -sail 14045@)
endif()
if(STEP STREQUAL "arcade9")
    set(keep_save TRUE)
    record_game(arcade9 14600 2 -every 200 ${input})
endif()

# The tenth mission, "Periscope Up", from the officer the ninth left (the
# first nine played again, unrecorded): out of the start's pocket the
# long way round, the gate tower that holds the north-east gate
# destroyed, and into the middle under water in a chain of subs, each
# parked on the next sub crate, that torpedo the four oil rigs; out
# through the exit their fall opens, to its results (running.md). Two of
# the ship's lives go on the way, one as a sub.
if(STEP MATCHES "^arcade(1[0-9]|20)$")
    run_tool(ninth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 14600 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # The gate west of the start shuts while the ship is within 5 of it,
    # and the switch for the other is behind it. Full ahead north over
    # the speed crate, firing every way, past the start's turrets (the
    # ship sinks by (90, 6) and comes back whole), and stopped with the
    # gate tower at (80.02, 56.1) to port: its fall opens the gate at
    # (70, 66).
    press_every(input up,5 900 2540 150)
    course(input 905 69,-70/68,-63/70,-50/76,-44/82,-38/86,-26/88,-5/91,14/92,36/88,44/87,50/87,62)
    fire_around(input 950 2540)
    list(APPEND input -key 2541@down,6 -sail 2541@)
    press_every(input a,2 2544 3198 3)
    # Through it over a second speed crate, west along the north
    # channel over its three invincibility crates, to the north-west's
    # sub, armour and health crates, then south down the west channel
    # over a health crate at (-46.9, 5.8).
    press_every(input up,6 3201 4440 150)
    course(input 3201 84,58/77.7,61.4/74,65/66,66/60,67/53.5,68.5/48,73/43.8,74.4/42,80/34,82/26,84/14,88/4,88.5
           /-2.5,88.1/-12,88/-20,88/-27.4,88/-40,88/-59.25,88.5/-70,88)
    fire_around(input 3205 4440)
    press_every(input up,6 4445 5900 150)
    course(input 4445 -76,86/-82,83/-88,81/-93.8,80.7/-96.8,80.67/-99.2,80.5/-97,76/-94,66/-94,56/-93,46/-93,36
           /-97,26/-96,16/-88,12/-76,10/-66,10/-60,6/-52,4/-46.9,5.8/-39.4,5.2/-44,-2/-48,-10/-46,-15)
    fire_around(input 4443 5945)
    # The sub (Q, then E), unseen by the turrets, south past the
    # gauntlet at x -35 and east along the south channel, stopped in the
    # switch's pocket by (46.5, -81.2): when its air runs out the
    # battleship comes back where it stopped.
    list(APPEND input -key 5950@q,2 -key 5960@e,2 -key 5970@up,8 -key 6120@up,8 -key 6270@up,8)
    course(input 5970 -44,-18/-39,-23/-36,-28/-35,-36/-35,-46/-33,-54/-29,-62/-26,-70/-22,-78/-14,-82/-4,-82
           /3.5,-84.6/14,-84/30,-83/42,-82/50,-81)
    list(APPEND input -key 6885@down,8 -sail 6886@)
    press_every(input w,2 5975 6870 10)
    # Over the health crate, the switch (which opens the gate east of it)
    # and a sub crate. The sub east through that gate, up the start's
    # channel and west through the other gate, which a sub doesn't shut,
    # to stop on the sub crate at (42, -58.92).
    list(APPEND input -key 7000@up,3)
    course(input 7000 48.5,-81.9/49.33,-81.75/50.3,-80/50.58,-79.08)
    list(APPEND input -sail 7044@ -key 7045@q,2 -key 7055@e,2 -key 7065@up,8)
    course(input 7068 52,-81/56,-82/60,-81.5/63,-78/63,-74/61,-70/56,-68.5/48,-68/41,-66/40,-61.5/42,-58.92/44,-56)
    list(APPEND input -key 7418@down,8)
    # The battleship takes it; that sub stopped 6.5 east of the oil rig
    # at (26.8, -51.3), torpedoes (W) until it falls, then round to stop
    # on the sub crate at (39.25, -64.25).
    list(APPEND input -sail 8072@ -key 8075@q,2 -key 8085@e,2 -key 8095@up,8)
    course(input 8098 40,-55.5/36,-53/33,-52/20,-51.5)
    list(APPEND input -key 8184@down,8)
    press_every(input w,2 8100 8590 5)
    list(APPEND input -key 8595@down,1)
    course(input 8595 37,-60/39.25,-64.25/40,-68)
    list(APPEND input -key 8680@up,8 -key 8848@down,7)
    # The battleship takes a crate only under way: ahead a little, then
    # the next sub north to the rig at (31.9, -34.2), and on to stop on
    # the crate at (42.87, -24.04).
    list(APPEND input -sail 9105@ -key 9112@up,3 -key 9135@q,2 -key 9145@e,2 -key 9155@up,8)
    course(input 9158 34,-60/37,-56.5/42.5,-54/45,-51/43.5,-47/42,-42/41,-37/38.5,-34.3/30,-34.2)
    list(APPEND input -key 9452@down,8)
    press_every(input w,2 9455 9866 5)
    list(APPEND input -key 9872@down,1)
    course(input 9872 40,-30/42.87,-24.04/44,-20)
    list(APPEND input -key 9920@up,8 -key 10070@down,7)
    # The next round the north to the rig at (26.6, -20.2), then west to
    # stop on the crate at (11.37, -21.04).
    list(APPEND input -sail 10170@ -key 10180@up,3 -key 10198@q,2 -key 10208@e,2 -key 10218@up,8)
    course(input 10221 45,-17/47,-12/42,-8.5/36,-10/32,-11/28,-11.5/26.6,-14/26.6,-26)
    list(APPEND input -key 10484@down,8)
    press_every(input w,2 10488 10895 5)
    list(APPEND input -key 10902@up,8)
    course(input 10902 24,-15.5/19,-12.5/15,-8.5/8,-8.5/6,-12/7,-15/9,-18/11.37,-21.04/13,-23)
    list(APPEND input -key 11163@down,8)
    # The last south to the rig at (20.7, -37.6), sunk by depth charges
    # by it; the battleship comes back there and its forward guns finish
    # the rig, which opens the exit's gate at (2, -38). West through it
    # into the whirlpool, the steering let go before the end.
    list(APPEND input -sail 11225@ -key 11235@up,3 -key 11255@q,2 -key 11265@e,2 -key 11275@up,8)
    course(input 11278 10,-28/11,-34/13.5,-37.4/25,-37.6)
    press_every(input w,2 11300 11970 5)
    list(APPEND input -sail 11950@ -key 11975@up,2)
    course(input 11976 14,-35/10,-37/6,-38/2,-38/-2,-36/-5.8,-34.2)
    list(APPEND input -key 12060@up,4 -sail 12232@)
endif()
if(STEP STREQUAL "arcade10")
    set(keep_save TRUE)
    record_game(arcade10 12800 2 -every 200 ${input})
endif()

# The eleventh mission, "Big Rescue", from the officer the tenth left (the
# first ten played again, unrecorded): 89 of its 96 rafts rescued, more
# than the 84 that open the exit's gate, round the map's ring of channels
# in six loads of up to 15, and in through the gate to the whirlpool, to
# its results (running.md). Two of the ship's lives go on the way, the
# rafts aboard kept.
if(STEP MATCHES "^arcade(1[1-9]|20)$")
    run_tool(tenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 12800 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Up every 150 frames keeps the throttle full and sets the ship off
    # again when it comes back from a sinking; none while it stops at a
    # port. A port takes a raft every 250 ms while the ship's bow is within
    # 6 of it, so the ship stops there, or docks, until all are off.
    press_every(input up,5 900 4650 150)
    press_every(input up,5 5100 8100 150)
    press_every(input up,5 8550 9900 150)
    press_every(input up,5 10350 11250 150)
    press_every(input up,5 11700 13500 150)
    fire_around(input 1000 13590)
    # A curve through the rafts, sampled every 3: a raft is taken only when
    # the ship runs over it, and the run command counts a place reached
    # from 2.5 away. The south-east pocket (15 rafts) and round the port
    # at (82, -74); up the east channel, past the port at (98, -42); round
    # the east bay clear of its six ranging turrets, and docked at the port
    # at (102, 46), then backed off; up the north-east channel and west
    # along the north, twice past the port at (22, 66); the north-west
    # channel's 15, stopped by the port at (-106, 22); down the south-west
    # channel to the port at (-10, -70), docked.
    course(input 905 14,-82/11.94,-79.59/14.82,-79.33/17.82,-79.32/21.01,-78.79/24,-78.5/27.09,-78.37/30.27,-78.28
         /33.46,-78.21/36.47,-78.13/39.73,-78.01/42.95,-77.85/46.07,-77.67/49.25,-77.47/52.37,-77.28/55.56,-77.1
         /58.61,-76.98/61.63,-76.85/64.71,-76.74/67.71,-76.8/70.93,-77.12/74.11,-77.63/77.16,-78.25/80.2,-78.96
         /83.32,-79.8/86.37,-80.68/89.49,-81.62/92.38,-82.69/95.17,-84.24/97.12,-86.63/98.23,-89.68/99.39,-92.55
         /102,-94.17/104.76,-95.63/105.2,-98.61/104.99,-101.78/104.8,-104.9/105.73,-107.89/106.29,-109.71/105.8,-112.7
         /104.76,-115.7/102.69,-117.83/100.88,-118.38/97.72,-119.17/94.73,-119.69/91.88,-119.75/88.96,-118.91
         /86.17,-117.56/83.88,-116.62/80.75,-115.87/77.74,-115.36/76.25,-115.12/73.23,-115.09/71.88,-114.75
         /69.63,-112.51/68.25,-111/65.69,-109.15/63.19,-107.15/62.13,-104.17/63.33,-101.21/65.56,-98.98/67.97,-97.01
         /70.29,-95.01/71.88,-93.12/72.21,-90/71.75,-87/73.13,-84.12/75.15,-81.76/77.39,-79.56/79.79,-77.67
         /82.81,-76.97/85.69,-77.76/86.28,-80.59/83.38,-81.87/80.32,-82.05/77.66,-80.9/78,-78/81.07,-77.03/84.1,-77.54
         /87.24,-78.2/89.94,-76.67/92.1,-74.41/94,-72/95.4,-69.27/96.12,-66.88/96.85,-63.94/97.52,-60.83/98.26,-57.87
         /99.32,-54.88/100.99,-52.17/103.01,-49.89/105.16,-47.79/107.42,-45.62/108.12,-44.75/105.59,-45.37
         /102.49,-46.29/99.49,-46.47/96.4,-45.95/93.97,-47.66/96.72,-48.98/99.81,-48.92/102.74,-47.92/105.18,-45.97
         /107.55,-43.73/109.73,-41.49/111.83,-39.14/113.77,-36.68/114.88,-34.88/115.59,-31.78/115.02,-28.78
         /114.62,-25.75/114.76,-22.58/114.96,-19.57/115.11,-16.42/115.09,-13.28/114.85,-10.24/114.59,-7.06
         /114.19,-3.86/113.46,-0.89/112.13,1.82/109.87,3.77/106.97,5.1/103.91,6.17/101.06,7.21/99.71,8.04/100.06,10.66
         /101.33,12.62/101.52,15.64/101.25,18.79/100.55,21.93/99.25,24.5/96.46,25.68/94.33,26.04/91.15,26.66
         /88.09,27.14/85.5,27.38/82.43,26.81/81,26.29/77.89,25.56/75.25,24.25/74.05,21.31/74.5,18.58/76.09,15.91
         /78.07,13.26/80.05,10.79/80.92,9.7/78.62,11.8/76.69,14.32/75.85,17.36/75.98,20.58/76.68,23.58/78.3,26.31
         /81.02,27.88/83.89,28.77/86.93,29.62/89.9,30.73/92.78,31.8/95.43,33.33/97.64,35.62/99.18,38.47/99.75,41.66
         /99.11,44.7/96.64,46.52/95.71,48.08/97.09,50.88/98.08,53.92/98.07,57.11/97.78,60.11/97.58,62.79/97.73,65.97
         /97.92,68.83/97.45,71.99/97.66,75.02/99.7,77.35/102.21,79.08/104.88,80/108.01,79.19/110.8,77.78/113.5,77.25
         /113.88,80.27/113.3,83.27/112.31,86.31/110.87,89.04/108.84,91.4/106.5,93/103.57,93.82/100.36,94.06
         /97.08,94.33/94.05,94.7/90.92,95.03/87.89,95.37/84.68,95.77/81.59,96.25/80.58,96.46/77.68,97.42/75.02,98.82
         /72.17,99.88/69.18,100.78/66.23,101.68/63.09,102.48/59.88,102.96/56.75,102.91/53.8,102.23/50.85,101.08
         /48.11,99.7/45.39,98.13/42.7,96.48/40.5,95.12/37.83,93.46/35.22,91.75/32.61,89.95/30.15,88.15/27.67,86.13
         /25.62,84/25.5,81.01/27.62,78.69/29.29,75.91/30.78,73.09/28.37,71.5/25.33,71.05/22.31,70.81/19.24,70.71
         /16.2,70.76/13.23,71.23/10.94,73.45/11.31,76.33/14.12,77.69/17.16,78.16/20.35,77.62/23.24,76.5/26,75.19
         /28.79,73.54/29.07,71.57/25.83,71.15/22.74,70.99/19.49,70.93/16.22,70.94/13.19,71.06/10.21,72.09/7.37,73.14
         /4.19,73.88/0.98,74.43/-2.26,74.47/-5.25,73.57/-8.01,72.13/-10.68,70.63/-13.31,68.99/-15.8,67.3/-18.33,65.59
         /-20.82,63.82/-23.45,62.28/-26.42,61.15/-29.29,60.08/-31.85,58.3/-34,56/-36.09,53.69/-36.87,53.04
         /-39.62,51.77/-41,51.21/-43.7,49.78/-46.6,48.86/-49.75,48.12/-52.84,47.5/-55.5,46.75/-58.11,44.83
         /-59.33,43.96/-61.97,42.41/-64.65,40.99/-66.04,40.37/-69.03,40.27/-72.12,40.54/-74.33,40.62/-77.42,39.71
         /-80.38,38.95/-81.42,38.87/-84.34,39.7/-85.58,39.96/-88.74,39.67/-89.92,39.46/-92.83,38.71/-95.75,38.21
         /-98.89,37.94/-101.9,37.57/-104.91,36.63/-107.63,35.29/-110.18,33.68/-112.32,31.53/-112.99,28.39
         /-112.09,25.37/-109.37,23.64/-109.12,21/-111.33,18.62/-113,16/-112.12,13.07/-110.24,10.37/-108.62,7.84
         /-106.85,5.14/-105.07,2.48/-103.29,-0.1/-101.38,-2.67/-100.42,-3.83/-97.89,-5.63/-95.67,-5.96/-92.56,-6.83
         /-90.7,-9.17/-89.58,-11.79/-88.65,-14.81/-86.39,-16.87/-85.17,-17.79/-82.7,-19.65/-80.22,-21.65/-78.19,-24.01
         /-76.47,-26.64/-75.42,-27.79/-72.46,-28.76/-70.83,-29.21/-68.26,-30.78/-67.33,-31.92/-65.79,-34.58
         /-64.31,-37.49/-62.88,-40.15/-62,-41.5/-59.24,-42.25/-57.19,-44.44/-56.67,-45.42/-55.79,-48.45/-54.16,-51.11
         /-52.54,-52.75/-50.22,-54.72/-47.73,-56.73/-45.39,-58.71/-43.15,-60.9/-41.21,-63.34/-39.29,-65.86
         /-37.09,-68.2/-34.42,-69.8/-31.38,-70.62/-28.29,-70.9/-25.09,-71.02/-21.88,-70.9/-18.67,-70.65/-15.6,-70.35
         /-12.58,-70.05/-12,-70)
    list(APPEND input -key 4965@down,10 -key 5005@up,10 -key 8285@down,5 -key 8440@up,5 -key 10110@down,10
         -key 10150@up,10)
    # Backed off, round the middle's ring of two channels, the U-turn at
    # its south end wide enough at turbo speed, to the port at (38, -18),
    # docked.
    course(input 10150 -17,-69/-16.61,-65.8/-15.92,-62.77/-14.4,-60.16/-13.05,-57.28/-12.9,-54.06/-13.23,-50.85
         /-13.58,-48.46/-14.38,-45.36/-15.21,-42.67/-15.9,-39.58/-16,-37.29/-14.91,-34.26/-14,-31.88/-13.91,-28.65
         /-13.19,-25.86/-10.2,-27.09/-8.92,-27.5/-6.01,-26.78/-4.67,-26.62/-1.42,-26.7/1,-28.08/1.48,-31.24
         /1.33,-34.47/0.94,-37.5/-0.38,-40.26/-2.26,-42.76/-3.92,-45.49/-5.8,-47.89/-7.78,-50.26/-9.28,-52.93
         /-11,-55.5/-13.95,-54.74/-16.24,-52.52/-17.41,-49.5/-17.19,-46.46/-15.68,-43.67/-12.81,-42.18/-9.74,-41.44
         /-6.62,-41.3/-3.65,-40.33/-1.5,-38/-0.97,-34.94/-0.47,-31.97/1.36,-29.4/3.8,-27.39/6.36,-25.6/9.14,-23.97
         /11.98,-22.62/13.54,-21.75/15.84,-19.65/16.83,-18.62/19.05,-16.4/20.5,-15.46/23.46,-14.07/26.33,-13.14
         /27.92,-13.04/30.51,-14.71/32.8,-16.89/35.82,-17.75/38,-18)
    # Backed off, back down the middle and along the start's channel, and
    # north through the open gate; every key let go before the whirlpool.
    list(APPEND input -key 11470@down,10 -key 11510@up,10)
    course(input 11510 28,-17.5/24.78,-17.5/21.61,-17.68/18.63,-18.47/15.89,-19.78/13.14,-21.35/10.43,-22.9
         /7.64,-24.57/5.07,-26.24/2.54,-28.08/0.36,-30.31/-0.46,-33.36/-0.64,-36.58/-1.87,-39.49/-3.91,-41.71
         /-5.85,-44.12/-7.72,-46.59/-9.5,-49.16/-10.94,-51.89/-12.07,-54.74/-13.34,-57.73/-14.66,-60.44/-16.11,-63.2
         /-17.85,-65.77/-19.51,-68.45/-20.11,-71.53/-19.61,-74.71/-17.85,-77.11/-14.92,-78.18/-11.68,-78.64
         /-8.55,-78.94/-5.56,-79.2/-2.41,-79.33/0.73,-79.4/3.79,-79.49/7,-79.77/10.08,-80.1/13.07,-79.43/14.1,-76.54
         /14.01,-73.47/14,-70.36/14,-67.28/14,-66)
    list(APPEND input -sail 13040@)
endif()
if(STEP STREQUAL "arcade11")
    set(keep_save TRUE)
    record_game(arcade11 13600 2 -every 200 ${input})
endif()

# The twelfth mission, "Nature Call", from the officer the eleventh left
# (the first eleven played again, unrecorded): the dolphins let out of
# their pen and led to the port at (-22, 10), and in through the exit's
# gate to the whirlpool, to its results (running.md). Two of the ship's
# lives go on the way.
if(STEP MATCHES "^arcade(1[2-9]|20)$")
    run_tool(eleventh surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 13600 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Up every 150 frames only until the first sub: after it the throttle
    # is set by hand, as the dolphins keep up only at the 5000 gear.
    press_every(input up,5 900 3150 150)
    # West along the north channel clear of its mines, which go off within
    # about 1, and of the port at (-50, 110), which the ship docks against;
    # down the mined west channel to the extra life at its end, the
    # trigger there showing 15 rafts, three sub crates and an iceberg that
    # closes the channel and crushes the ship; back up it over the rafts
    # and the speed crate and east over a sub crate. From (-70, 116) the
    # sub (Q, E, Up), under the iceberg, takes the rafts to the port in
    # passing (nine delivered open the gate at (-38, 98)), and goes on
    # through it and the middle lake, clear of its ice floes, to the gate
    # at (-94, 38). Stopped there (Down), it comes up between the gate's
    # two towers, each 7.5 off a side, where the broadsides sink them and
    # the carrier in the gap. Slowed (Down), the sub creeps on to there.
    course(input 905 -23.1,114.7/-25.17,115.16/-27.32,115.64/-29.5,116.11/-31.53,116.5/-33.57,116.82/-35.69,117.07
         /-37.88,117.25/-39.96,117.37/-42.08,117.47/-44.21,117.53/-46.28,117.56/-48.46,117.54/-50.61,117.47
         /-52.85,117.28/-54.84,116.99/-56.93,116.6/-59.02,116.18/-61,115.81/-63,115.4/-65,114.95/-67,114.52
         /-69,114.15/-71.18,113.85/-73.31,113.61/-75.52,113.45/-77.65,113.36/-80,113.3/-82.1,113.26/-84.32,113.24
         /-86.46,113.22/-88.7,113.21/-90.98,113.21/-93.22,113.22/-95.35,113.23/-97.55,113.26/-99.64,113.29
         /-101.96,113.35/-104.05,113.44/-106.2,113.64/-108.32,114.09/-110.22,115.21/-112,116.3/-114.08,116.49
         /-116.09,116.17/-117.76,114.97/-118.91,113.19/-119.33,111.09/-117.86,109.43/-116.22,108.21/-114.64,106.82
         /-114.08,104.91/-114.38,102.71/-114.4,100.5/-116.09,99.04/-117.72,97.82/-118.97,96.06/-118.5,94
         /-117.24,92.35/-115.86,90.85/-114.46,89.2/-113.62,87.34/-113.79,85.23/-113.6,83.06/-114.73,81.3
         /-116.5,80.16/-118.12,78.7/-118.79,76.68/-118.84,74.51/-118.69,72.27/-118.51,70.18/-118.45,68.1
         /-117.54,66.23/-116.23,64.43/-114.81,62.8/-113.01,61.55/-110.88,60.83/-109.1,59.84/-109.06,58.02
         /-110.93,58.18/-112.26,59.97/-113.21,61.54/-113.82,63.72/-115.2,65.21/-116.69,66.55/-117.9,68.22
         /-118.43,70.42/-118.64,72.43/-118.68,74.54/-118.36,76.51/-117.46,78.36/-116.5,79.83/-115.12,81.41
         /-113.93,83.23/-113.72,85.23/-114.07,87.24/-115.01,89.1/-116.04,90.67/-117.4,92.34/-118.58,94.24
         /-118.84,96.24/-117.99,98.25/-116.43,99.78/-115.29,101.04/-114.56,102.93/-114.87,105.15/-115.68,107.21
         /-116.25,108.38/-117.75,110.04/-118.43,111.9/-117.49,113.78/-116.08,115.47/-114.22,116.31/-112.12,116.38
         /-109.95,116.38/-107.97,116.08/-106.25,116.08/-104.16,116.31/-101.97,116.62/-99.89,116.91/-97.85,117.14
         /-95.77,117.26/-94.37,117.17/-92.63,116.02/-91.76,114.1/-90.07,113.03/-87.92,113.01/-85.78,113.62
         /-84.58,115.34/-83.25,116.75/-81.29,116.43/-79.17,115.69/-77.03,115.49/-74.75,115.61/-72.73,115.82
         /-70.62,116.12/-70.25,117/-68.07,116.76/-66,116.5/-63.83,116.43/-61.73,116.38/-59.74,116.15/-57.73,115.52
         /-55.65,114.7/-53.71,114.2/-51.54,113.87/-49.51,113.72/-47.38,113.65/-45.33,112.89/-43.87,111.29
         /-42.73,109.56/-41.93,107.58/-41.12,105.69/-40.22,103.84/-39.34,101.91/-38.67,99.98/-38.14,97.8/-38,95.77
         /-38.1,93.69/-38.43,91.56/-39.27,89.57/-40.83,88.01/-42.73,87.09/-44.75,86.69/-46.77,86.62/-48.92,86.58
         /-50.96,86.44/-52.97,86.43/-55.03,86.34/-57.04,85.92/-58.95,84.9/-60.59,83.45/-62,81.91/-63.41,80.27
         /-64.82,78.69/-66.37,77.07/-67.9,75.43/-69.27,73.95/-70.63,72.47/-72,71/-73.4,69.51/-74.82,67.98
         /-76.24,66.47/-77.76,64.84/-79.21,63.28/-80.6,61.82/-82.06,60.3/-83.47,58.7/-84.63,57.07/-85.66,55.14
         /-86.3,53.03/-86.55,50.8/-86.59,48.7/-86.6,46.44/-86.5,44.28/-86.48,42.2/-87.01,40.26/-88.21,38.65
         /-90.33,38.56/-92.46,38.54/-94.59,38.54/-96.7,38.55/-98.77,38.57/-100,38.57)
    fire_around(input 1000 12990)
    list(APPEND input -key 3145@q,2 -key 3155@e,2 -key 3165@up,8 -key 4125@down,6)
    # Over the health crates either side of the gate and the sub crate,
    # then the sub south down the west side, under the turrets, to stop
    # north of the gate tower by the dolphins' pen and come up with it to
    # starboard.
    list(APPEND input -key 5510@up,2)
    course(input 5505 -89.3,38.9/-91.51,38.8/-93.62,38.74/-95.79,38.86/-97.83,39.54/-99.65,40.73/-101.33,42.18
         /-102.21,44.15/-101.21,45.9/-99.27,45.77/-97.56,44.49/-96.59,42.64/-95.63,40.75/-94.63,38.87/-92.63,38.4
         /-90.65,38.73/-88.82,39.65/-87.77,41.4/-87.14,43.51/-86.68,45.49/-86.48,47.48/-86.39,49.51/-86.48,51.59
         /-86.04,53.74/-84.94,55.5/-83.21,56.61/-81.41,55.8/-80.11,54.25/-79.64,52.21/-79.65,50.05/-80,48
         /-80.78,46.13/-81.92,44.38/-83.17,42.8/-84.49,41.27/-86.04,40/-88.08,39.15/-90.11,38.8/-92.25,38.55
         /-94.27,38.25/-96.41,37.94/-98.43,37.58/-100.45,36.74/-102.07,35.42/-103.42,33.82/-104.54,32.04
         /-105.3,30.11/-105.95,28.13/-106,28)
    list(APPEND input -key 6455@q,2 -key 6465@e,2 -key 6475@up,8)
    course(input 6470 -98.6,37.3/-99.99,35.57/-101.38,33.78/-102.5,32.02/-103.34,30.12/-104.02,27.99/-104.5,25.96
         /-104.84,23.85/-105.01,21.76/-105.03,19.57/-104.92,17.57/-104.69,15.54/-104.34,13.51/-103.88,11.53
         /-103.19,9.44/-102.44,7.58/-101.62,5.72/-100.79,3.86/-100,2/-99.26,0.14/-98.51,-1.72/-97.77,-3.58
         /-97.02,-5.44/-96.28,-7.3/-95.53,-9.18/-94.77,-11.12/-94.02,-13.07/-93.27,-14.97/-92.44,-16.97/-91.63,-18.8
         /-90.64,-20.79/-89.69,-22.57/-88.76,-24.41/-87.97,-26.43/-87.41,-28.44/-86.84,-30.59/-86.31,-32.67
         /-85.4,-34.7/-83.56,-35.51/-81.2,-35.5/-79.14,-35.51/-76.92,-35.51/-74.79,-35.51/-72.76,-35.51
         /-70.64,-35.51/-68.5,-35.51/-66.43,-35.51/-64.22,-35.51/-62.06,-35.5/-60,-35.5)
    list(APPEND input -key 6985@down,6 -key 7600@up,2)
    # The tower down (the pen's gate opens and the dolphins come to the
    # ship once within 8 of it); the ship sinks on the way to the gate.
    course(input 7600 -82.35,-34.6/-80.33,-34.79/-78.26,-35.09/-76.32,-35.89/-74.7,-37.29/-73.5,-39/-72.75,-40.92
         /-72.44,-43.01/-72.74,-44.98/-73.65,-46.94/-75,-48.5/-77.02,-49.46/-79.17,-49.88/-81.22,-50.12
         /-83.33,-50.19/-85.34,-50.08/-87.32,-49.7/-89.32,-48.84/-91.17,-47.86/-93.03,-46.69/-94.74,-45.36/-96,-44)
    # Back from sinking, into the pen to gather the nine dolphins and out
    # east at the 5000 gear, north and east to the port at (-22, 10),
    # docked there; it sinks once more on the way.
    list(APPEND input -key 8010@up,1)
    course(input 8005 -79.8,-49.8/-81.79,-50.21/-84,-50.5/-86.01,-50.45/-88,-50/-89.81,-49.11/-91.58,-47.85
         /-93.08,-46.44/-94.46,-44.81/-95.87,-42.97/-96.88,-41.12/-98.38,-41.18/-98.99,-43.2/-98.41,-45.35
         /-97.36,-47.19/-95.91,-48.66/-94.21,-49.87/-92.39,-50.82/-90.47,-51.42/-88.36,-51.47/-86.3,-51.06
         /-84.15,-50.59/-82.07,-50.07/-80,-49.5/-77.98,-48.95/-75.94,-48.35/-74,-47.5/-72.21,-46.13/-71.12,-44.46
         /-71.09,-42.32/-71.84,-40.21/-72.93,-38.41/-74.44,-37/-76.01,-35.59/-77.26,-33.93/-78.37,-32.09/-79,-30
         /-78.79,-28.01/-77.92,-26.05/-76.52,-24.61/-74.7,-23.54/-72.74,-22.74/-70.56,-22.12/-68.43,-21.76
         /-66.22,-21.6/-64.14,-21.54/-62.05,-21.53/-60,-21.5/-57.95,-21.51/-55.86,-21.58/-53.78,-21.66/-51.57,-21.64
         /-49.42,-21.41/-47.29,-20.92/-45.38,-20.24/-43.42,-19.25/-41.59,-17.95/-40.14,-16.53/-38.81,-14.99
         /-37.53,-13.4/-36.36,-11.72/-35.25,-9.96/-34.14,-8.21/-32.98,-6.48/-31.79,-4.72/-30.65,-3.01/-29.56,-1.3
         /-28.47,0.46/-27.36,2.36/-26.34,4.12/-25.28,5.88/-24.55,7.75/-24.43,9.93/-24.69,11.96/-25,14/-25.35,16.07
         /-25.76,18.15/-26.01,20.31/-25.86,22.39/-25.35,24.53/-24.6,26.44/-24.1,27.6)
    list(APPEND input -key 10010@up,1)
    # Backed off the pier, west of the port and north through the open
    # gate to the whirlpool.
    list(APPEND input -key 11560@down,10 -key 11640@up,2)
    course(input 11640 -28,7.5/-30,10.5/-30,13.5/-28.5,16.5/-26.5,20/-25,24/-24.1,27.6)
endif()
if(STEP STREQUAL "arcade12")
    set(keep_save TRUE)
    record_game(arcade12 13000 2 -every 200 ${input})
endif()

# The thirteenth mission, "Mother Goose", from the officer the twelfth
# left (the first twelve played again, unrecorded): 31 life rafts
# rescued and delivered at three ports in three tours, which opens the
# exit's gate, and through it to the whirlpool, to its results
# (running.md). Three of the ship's lives go on the way.
if(STEP MATCHES "^arcade(1[3-9]|20)$")
    run_tool(twelfth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 13000 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Under way only from frame 3000: the Destroyer2 that sets off along
    # the same channels lays mines behind it, and they last about 2000
    # frames. The throttle is left alone through the bend at (95, 32),
    # past the ports and while backing off them.
    press_every(input up,5 3000 6000 150)
    list(APPEND input -key 6750@up,5)
    press_every(input up,5 7500 11550 150)
    press_every(input up,5 11850 16350 150)
    press_every(input up,5 16650 17700 150)
    fire_around(input 1000 17040)
    # The first tour: north and east round the map's north half over the
    # rafts there and the extra life, reached from the east as the port
    # at (90, 54) takes in a ship within about 5, to that port.
    course(input 905 -93.6,52.1/-94.2,49.07/-94.71,46.09/-94.54,43.04/-92.59,40.8/-89.84,39.48/-86.83,38.6
         /-83.78,38.09/-80.56,38.06/-77.44,38.58/-74.56,39.54/-71.68,40.96/-69.08,42.64/-66.56,44.65/-64.18,46.83
         /-62.08,48.97/-57.37,50.18/-58.12,53.82/-54.01,54.75/-57.16,60.62/-55.76,62.56/-56.12,65.48/-50.54,68.99
         /-50.91,71.68/-51.01,74.23/-49.07,75.97/-51.24,82.07/-51.09,82.36/-46.58,86.99/-46.85,89.12/-45.48,88.48
         /-40.16,92.43/-37.73,91.12/-36.33,91.81/-30.7,88.5/-28.52,90.1/-25.66,90.89/-22.53,90.33/-20.51,88.16
         /-19.43,85.31/-20.59,83.42/-16.67,78.32/-16.84,77.07/-19.86,71.4/-18.43,69.74/-19.61,68.67/-16.63,62.96
         /-17.44,61.88/-19.82,56.06/-18.28,55/-15.81,49.48/-15.68,49.31/-13.46,47.17/-10.85,45.43/-7.94,46.77
         /-4.93,43.12/-3.88,42.88/1.08,41.97/-0.29,42.71/5.5,42.34/7.88,42.5/10.03,44.14/11.5,50.19/12.67,50.37
         /12.24,52.22/14.09,56.24/13.75,58/14.51,60.08/12.71,66.09/13.73,67/15.51,72.96/13.93,73.94/13.89,73.59
         /13.2,79.59/12.61,80.73/16.5,85.31/17.68,84.74/19.14,90.53/21.06,92.72/25.19,93.22/29.68,93.53/29.4,97.9
         /32.94,96.77/33.28,98.02/38.58,99.34/41.39,100.14/45.12,97.5/49.03,96.36/51.46,97.59/54.25,97.72/55.27,96.29
         /61.67,97.57/63.29,95.15/65.38,94.38/67.97,95.51/70.67,96.64/75.76,92.26/78.29,93.32/78.89,92.82/84.96,93.87
         /87.28,93/90.34,92.03/93.1,90.84/94.69,91.03/98.25,87.5/100.64,85.36/100.97,83.42/106.5,80.28/106.5,77.89
         /107.42,74.93/108.29,72.18/103.42,67.64/104.27,64.95/105.15,62.14/105.1,61.79/104.72,55.77/103.74,53.41
         /101.96,50.77/99.53,48.8/96.48,48.09/94.91,49.6/92.04,54.8)
    # Backed off the port, slowed through the bend, west along z 22 and
    # down the west side, east along z -27 south of the minefield, over
    # the rafts there, to the port at (14, -86).
    list(APPEND input -key 6650@down,10 -key 6850@up,5 -key 6990@down,2 -key 7450@up,5)
    course(input 6735 93,51.6/95.12,49.31/97.2,46.91/98.89,44.24/99.83,41.23/100.38,38.02/100.76,34.82/101,33/99.5,33
         /98,33/96.5,33/95,32/93.5,30.5/92.5,29/91.5,27.5/90,26/88.5,25/87,23.5/85.5,22.5/84,22/82.5,22/81,22/80,22
         /76.82,22/73.75,22/70.56,22/67.39,21.92/64.38,21.76/61.3,21.71/58.25,21.96/55.12,22.77/52.24,23.9
         /49.36,25.06/46.48,25.91/43.5,26.33/40.5,26.5/37.5,26.41/34.5,26.08/31.36,25.39/28.48,24.43/25.6,23.33
         /22.72,22.25/19.84,21.23/16.96,20.12/14.08,19.06/10.96,18.18/7.75,17.75/4.75,17.72/1.75,17.87/-1.25,17.99
         /-4.34,18/-7.57,18/-10.69,18/-13.81,18/-16.93,18/-20,18/-23.03,17.96/-26.22,17.93/-29.3,17.97/-32.52,18.23
         /-35.53,18.66/-38.66,19.1/-41.75,19.87/-44.85,20.64/-47.97,20.93/-50.65,19.57/-51.78,16.74/-52.39,13.72
         /-53.14,10.64/-53.88,8.88/-55.59,6.41/-57.74,3.98/-59.86,1.57/-61.6,-1.01/-62.42,-4.11/-62.37,-7.11
         /-61.63,-10.19/-60.46,-12.5/-57.91,-14.43/-55.07,-15.52/-52.19,-16.66/-50.01,-18.76/-48.1,-21.24
         /-46.75,-21.88/-43.56,-22.33/-40.41,-22.38/-37.38,-22.31/-34.23,-22.25/-30.99,-22.23/-27.88,-22.17
         /-24.75,-22.08/-21.27,-21.99/-20,-22/-18.5,-23.5/-17,-25/-15.5,-26.5/-14,-27/-12.5,-27/-11,-27/-9.5,-27
         /-8,-27/-6.5,-27/-5,-27/-3.5,-27/-2,-27/-0.5,-27/1,-27/2.5,-27/4,-27/5.5,-27/7,-27/8.5,-27/10,-27/11.5,-27
         /13,-27/14.5,-27/16,-26/17.5,-24.5/19,-23/20,-22/23.04,-22/26.25,-22/29.45,-22/32.51,-22/35.6,-22/38.65,-22
         /41.83,-22/45.01,-22/48.25,-22/51.25,-22/54.25,-22/57.25,-22/60.25,-22/63.25,-22/66.25,-22/69.25,-22
         /72.29,-22.1/75.4,-22.37/78.46,-22.51/81.56,-22.13/84.37,-20.61/86.67,-18.36/88.97,-16.21/91.12,-15.12
         /94.35,-14.87/97.34,-15.23/100.5,-15.99/102.96,-16.83/105.68,-18.13/108.02,-20/109.5,-22.38/110.07,-25.45
         /110.11,-28.61/109.99,-31.65/110.12,-34.85/110.75,-37.5/110.6,-40.65/110.42,-43.87/110.04,-47/108.95,-49.8
         /106.19,-48.69/104.06,-46.39/101.94,-44.03/99.6,-41.8/98.38,-41/95.39,-39.79/92.29,-39.08/89.26,-38.94
         /87.12,-39.25/84.42,-40.66/82.14,-42.72/79.77,-44.85/77.14,-46.42/74.37,-47.62/71.44,-48.67/68.45,-49.5
         /65.5,-50.08/62.5,-50.29/59.5,-50.23/56.5,-50.07/53.5,-50/50.5,-50/47.5,-50/44.5,-50/41.5,-49.99/38.5,-49.76
         /35.5,-49.46/32.5,-49.48/29.58,-50.15/26.84,-51.74/24.32,-53.74/21.79,-55.79/19.26,-57.46/16.25,-58.43
         /13.25,-58.58/10.25,-58.32/7.25,-58.04/4.25,-58/1.25,-58/-1.75,-58/-4.75,-58/-7.75,-58/-10.75,-58/-13.75,-58
         /-16.75,-58/-19.82,-57.89/-22.85,-57.47/-26.09,-57.12/-29.08,-57.5/-31.44,-59.63/-32.75,-62.45/-33.54,-65.46
         /-33.94,-68.48/-33.94,-71.52/-33.54,-74.54/-32.75,-77.55/-31.44,-80.37/-29.28,-82.42/-26.09,-82.88
         /-22.85,-82.53/-19.82,-82.11/-16.75,-82.02/-13.75,-82.16/-10.75,-82.29/-7.75,-82.21/-4.78,-81.75
         /-1.77,-80.86/1.24,-79.74/4.08,-78.65/6.94,-77.7/9.93,-76.6/12.86,-75.8/14.59,-77.83/14.28,-80.95/14,-83)
    # Backed off at once, as the subs there torpedo a docked ship; west
    # along z -104 over the last rafts to the port at (-78, 30), the 30th
    # opening the gate at (-90, 18).
    list(APPEND input -key 11770@down,10)
    course(input 11855 14,-80/13.11,-76.94/15.72,-76.06/18.69,-76.63/21.85,-77.32/24.96,-77.88/28,-78.16/31,-78.34
         /34,-78.37/37,-78.15/39.92,-77.46/42.8,-76.11/45.68,-74.72/48.8,-73.93/51.89,-74.68/54.42,-76.41/56.74,-78.4
         /59.05,-80.32/61.79,-81.93/64.79,-82.63/67.87,-82.76/70.89,-82.5/74,-82/77.1,-81.02/79.85,-79.73
         /82.72,-78.39/85.89,-78.03/88.25,-79.38/90.97,-80.74/93.25,-82.12/95.89,-83.77/97.75,-85.75/98.34,-88.71
         /98.28,-91.91/97.77,-95.09/97.12,-97.25/96.26,-100.37/95.25,-103/94.02,-105.88/91.75,-108/88.99,-109.57
         /86.16,-110.97/83.35,-112.2/80.31,-113.34/77.19,-114.17/74.19,-114.56/71,-114.61/67.85,-114.33/64.86,-113.57
         /62.54,-111.36/59.81,-110.01/56.81,-110.96/53.89,-112.46/50.95,-113.75/48,-114.32/45,-114.5/37.31,-111.62
         /39.04,-110.57/36.08,-110.35/33.12,-112.95/30.07,-112.7/26.95,-112.5/23.94,-112.32/20.9,-112.12
         /17.88,-111.93/14.89,-111.74/12.13,-108.44/9.15,-108.2/6.15,-107.96/3.17,-107.72/0.21,-107.49/-2.77,-107.25
         /-5.77,-107.01/-8.79,-106.77/-12.35,-113.51/-15.37,-113.27/-18.52,-113.01/-23.28,-110.51/-25.46,-108.13
         /-27.59,-105.78/-27.7,-99.19/-30.87,-98.86/-33.99,-98.54/-37.06,-100.04/-38.88,-99.62/-41.41,-97.76
         /-43.25,-96.88/-46.45,-95.15/-49.23,-99.23/-51,-99.62/-53.16,-97.46/-55.25,-96.38/-58.22,-95.67
         /-61.09,-95.85/-66.18,-98.77/-66.96,-102.01/-69.16,-103.59/-70,-104/-71.5,-105.5/-73,-107/-74.5,-108.5
         /-76,-110/-77.5,-110.5/-79,-110.5/-80.5,-110.5/-82,-110.5/-83.5,-110.5/-85,-110.5/-86.5,-110.5/-88,-110.5
         /-89.5,-110.5/-91,-110.5/-92.5,-110.5/-94,-110.5/-95.5,-109/-97,-107.5/-98.5,-106/-100,-104.5/-101.5,-103
         /-103,-101.5/-104,-100/-104,-98.5/-104,-97/-104,-95.5/-104,-94/-104,-92.5/-104,-91/-104,-90/-103.26,-86.89
         /-102.57,-83.9/-102.06,-80.71/-102.05,-77.52/-102.88,-74.4/-104.09,-71.52/-105.27,-68.64/-106.08,-65.5
         /-106.41,-62.5/-106.5,-59.5/-106.33,-56.5/-105.91,-53.52/-105.09,-50.4/-104.07,-47.52/-102.96,-44.64
         /-101.92,-41.76/-100.86,-38.88/-99.75,-36/-98.76,-33.12/-98,-30/-97.62,-27/-97.5,-24/-97.62,-21/-98,-18
         /-98.76,-14.88/-99.75,-12/-100.86,-9.12/-101.92,-6.24/-102.96,-3.4/-104.07,-0.59/-105.09,2.25/-105.87,5.23
         /-106.31,8.2/-106.64,11.37/-106.77,14.58/-106.57,17.6/-105.71,20.72/-104.07,23.33/-101.87,25.52/-99.33,27.28
         /-96.37,28.63/-93.35,29.28/-90.22,29.64/-87.05,29.89/-84.09,30.01/-84,30)
    # Backed off, through the gate to the whirlpool, the steering let go
    # there for the results.
    list(APPEND input -key 16460@down,10)
    course(input 16545 -86,27/-89,23/-90,20/-90.2,16/-90.4,12/-90.4,10.2)
    list(APPEND input -sail 17040@)
endif()
if(STEP STREQUAL "arcade13")
    set(keep_save TRUE)
    record_game(arcade13 17400 2 -every 200 ${input})
endif()

# The fourteenth mission, "Full of Hot Air", from the officer the
# thirteenth left (the first thirteen played again, unrecorded): the
# four power generators destroyed, one in each corner pocket, and the
# giant zeppelin downed, which opens the way to the whirlpool, to its
# results (running.md). Each generator is sunk beside, stopped about 6
# off it; three of the ship's lives go on the way.
if(STEP MATCHES "^arcade(1[4-9]|20)$")
    run_tool(thirteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 17400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # The throttle is left alone while stopped by a generator and after
    # each warp home.
    press_every(input up,5 900 2850 150)
    press_every(input up,5 3700 4300 150)
    press_every(input up,5 5050 6050 150)
    press_every(input up,5 6860 7160 150)
    fire_around(input 1000 7540)
    # West to the port with the raft aboard, which opens the gate north
    # to the north-east pocket; round the generator there four times,
    # over the speed, armour and health crates, until it falls and shows
    # the warp at (16, 64.4), which takes the ship home.
    course(input 905 25,10.3/21.7,10.6/15,10.5/9.6,10.5)
    list(APPEND input -key 1100@down,10 -key 1150@up,5)
    set(round 7.5,51/7.5,47.5/10,43.5/14,43.2/18,44/20.5,48/20.5,51/18,55.5/14,56/10,55)
    course(input 1105 14.1,14.1/12.3,16.5/8.9,16.9/8.7,21.4/5,25/2.5,28/2,32/2,37/5,41/10,43/14,43.2/18,44
           /20.5,48/20.5,51/18,55.5/14,56/10,55/${round}/${round}/${round}/${round})
    course(input 2180 12,58/14.5,61.5/16,64.4/16,67)
    # South down the east side over the crates the first generator shows
    # (two armour crates take the ship to 50000), through the opened gate
    # at (6, -30), stopped west of the south-east generator; sunk once
    # there, and away to its warp as the generator falls, while the
    # ship is still shielded after coming back.
    course(input 2400 20,6.5/14.6,5.9/12.7,3.8/13,0.7/13.7,-4.1/12.8,-8.1/14,-13/8.6,-19.4/7,-25/6,-30/6,-34
           /10,-36/13.5,-39/15,-42/15.5,-45/15.5,-50)
    list(APPEND input -key 2990@down,2 -key 2996@down,2 -key 3002@down,2 -key 3100@down,2)
    list(APPEND input -key 3500@up,5 -key 3510@up,5)
    course(input 3500 15,-49/17.5,-54/19.5,-57/20,-59)
    # West along the inner ring's north side, through the gate at
    # (-34, 30), stopped south of the north-west generator; sunk there,
    # and back from it to the warp at (-20.1, 64.4).
    course(input 3700 26,10.5/20,13.5/16,13/12,17.5/8,19/0,21/-12,21/-24,20/-30,24/-34,27/-34,30/-34,34/-30,40
           /-24,43.5/-22.5,44)
    list(APPEND input -key 4384@down,2 -key 4390@down,2 -key 4396@down,2 -key 4470@down,2)
    list(APPEND input -key 4680@up,5 -key 4690@up,5 -key 4700@up,5)
    course(input 4680 -17.5,47/-16.5,53/-18.5,58/-20,62/-20.1,64.4/-20.1,67)
    # Anticlockwise round the inner ring, as its four battleships go, so
    # that none comes head on; through the gate at (-14, -30), stopped
    # east of the south-west generator, sunk there, and to its warp at
    # (-19.9, -40).
    course(input 5050 22,12/16,13.5/12,17.5/8,19/0,21/-12,21/-24,20/-29,14/-30,0/-29,-12/-24,-20/-16,-24/-14,-30
           /-14,-35/-14.5,-42/-18,-46/-19.5,-49/-19.5,-56)
    list(APPEND input -key 6072@down,2 -key 6078@down,2 -key 6084@down,2 -key 6160@down,2)
    list(APPEND input -key 6600@up,5 -key 6610@up,5 -key 6620@up,5)
    course(input 6600 -16,-49/-17,-45/-19.5,-42/-19.9,-40/-19.9,-36)
    # Round home and in through the open gate at (6, -2), stopped facing
    # west along z -3 across the zeppelin's circle; the air rockets (Q,
    # E), from the crate taken in the north-east pocket, down it, and the
    # whirlpool shows. Into it, the steering and the keys let go there
    # for the results.
    course(input 6860 25.5,10.5/25.5,13.5/29,15/33,13/37.8,9.5/35.5,6.6/32.5,4.4/29.5,5.5/24,6.5/19.5,5.5/16,2.5
           /13,-0.5/8,-2.5/3,-3/-1,-3/-30,-3)
    list(APPEND input -key 7330@down,2 -key 7336@down,2 -key 7342@down,2 -key 7420@down,2 -key 7400@q,2)
    press_every(input e,2 7450 7490 8)
    list(APPEND input -key 7500@up,5 -key 7510@up,5)
    course(input 7500 -3,-1/-6.5,0.8/-10,2.5)
    list(APPEND input -sail 7600@)
endif()
if(STEP STREQUAL "arcade14")
    set(keep_save TRUE)
    record_game(arcade14 8000 2 -every 200 ${input})
endif()

# The fifteenth mission, "Nowhere to Run", from the officer the
# fourteenth left (the first fourteen played again, unrecorded): its six
# transports sunk, two by two, which opens the gate to the whirlpool, to
# its results (running.md). The way to each pair is opened by the last:
# a gate that opens once the first pair is dead, two warps and the
# trigger far in the north that opens the gate east, and a warp home
# from the far east that the second pair's loss sets going. The ship
# is sunk once on the way.
if(STEP MATCHES "^arcade(1[5-9]|20)$")
    run_tool(fourteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 8000 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    press_every(input up,5 900 6890 150)
    # The guns are quiet from the second pair to the third: past the
    # napalm their shells would set alight.
    fire_around(input 1000 3858)
    fire_around(input 5260 6880)
    # East along z -24, clear of the open gate's leaf, to the first pair,
    # then south through the gate their loss opens and west to the warp
    # at (-76, -100), which lands the ship at (-64, 8).
    course(input 905 -104,-25/-101,-24/-98,-24/-92,-24/-83,-24/-75,-24/-68,-24/-60,-25/-54,-29/-53,-37/-50,-45
           /-44,-46.5/-39,-47.5/-37,-54/-34,-59/-34,-63/-38,-66.5/-46,-68/-56,-68.5/-64,-70/-71,-75/-75,-82/-76,-90
           /-76,-96/-76,-100/-76,-104)
    # North up the mined channel along its west side, over the trigger at
    # (-34.4, 48) that opens the gate east, and into the warp at
    # (-23.9, 42.6), which lands the ship at (-27.9, -49.8).
    course(input 2470 -68,7/-73,8/-75,11/-75.2,16/-75.2,34/-72,39/-64,45/-58,50.5/-46,51.5/-38,51/-34.6,48
           /-34.9,45.8/-31,46.3/-28,45.4/-24.3,44.3/-20,44.3)
    # Through the north half of that gate after the second pair, and up
    # the channel after them as they run.
    course(input 3320 -22,-51.5/-17,-51.8/-14,-51.9/-10,-52/-6.5,-52.4/-4.4,-52.9/0,-48/4.7,-43.8/8,-39.3/12,-36)
    course(input 3730 11,-30/10.5,-24/10.5,-18/12.5,-12/14.5,-6/16,0/17,6)
    # North past the napalm, alight about the ship as the destroyers
    # fire at it (it is sunk there), and east to the trigger at
    # (91.8, -39.4) that opens the gate south, and the warp beside it.
    course(input 3860 9,-26/6.8,-22/6.2,-18.5/6.9,-15.8/8.9,-12.8/9.6,-9/11.5,-5/16,-3/22,-2.8/27,-4/31,-7.5/38,-11
           /44,-14/50,-20/56,-26/64,-29/72,-33/84,-37/91.8,-39.4/91.9,-43/91.9,-46.9/91.9,-50)
    # Through the west half of the gate south to the third pair, across
    # the last one's way east as it runs, and east to the open gate and
    # the whirlpool; the steering and the keys let go there for the
    # results.
    course(input 5250 -26.5,-54/-24.3,-57/-24,-60/-24,-63/-24,-66/-21.5,-69/-18,-73/-13,-77/-8,-78.5/-4,-78.5)
    course(input 5700 14,-79/17,-86/20,-77.5/23,-86/26,-77.5/29,-86/32,-77.5/35,-86/38,-78/41,-86/44,-78/47,-86
           /50,-79/53,-86)
    course(input 5960 60,-85/70,-85.5/80,-86/88,-86/95,-86/98,-85.5/98,-80/98,-76.4/98,-74)
    list(APPEND input -sail 6895@)
endif()
if(STEP STREQUAL "arcade15")
    set(keep_save TRUE)
    record_game(arcade15 7400 2 -every 200 ${input})
endif()

# The sixteenth mission, "Hide and Seek", from the officer the fifteenth
# left (the first fifteen played again, unrecorded): the secret base
# destroyed, which opens the gates to the whirlpools, to its results
# (running.md). The way to it is opened step by step: three rafts
# delivered open the gate west, a warp carries the ship east, a box there
# opens the gate home and a box at its foot the gate north. The ship is
# sunk three times, all in the base's bay.
if(STEP MATCHES "^arcade(1[6-9]|20)$")
    run_tool(fifteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 7400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    press_every(input up,5 900 5700 150)
    press_every(input up,5 6450 9690 150)
    fire_around(input 1300 9690)
    # Over the three rafts by the start and to the port, which opens the
    # gate west and shows a speed crate.
    course(input 905 2.5,-72/2.2,-68.8/-1,-66/-4.8,-64.9/-8,-68/-8.9,-72.2/-6,-77/-2,-79.5)
    # The speed crate, then west over six rafts and four half-health
    # crates, threaded between two minefields, to the warp at
    # (-95.8, -43.9), which lands the ship at (76.2, 5.2).
    course(input 1290 -3.7,-74.7/-8,-74.5/-14,-74/-26,-74/-38,-74/-40.1,-77.7/-41.8,-79.3/-34,-66/-33,-60/-34,-50
           /-33.9,-44.4/-40,-47.5/-46,-48/-48.1,-44.5/-54,-49/-59.7,-54/-61.8,-56.3/-70,-52/-78,-56.2/-79.8,-53
           /-80,-48.8/-79,-45/-81.5,-40/-81.5,-33/-76.5,-29/-76.5,-24/-78,-17/-77.7,-13.4/-82.3,-12/-86,-17/-92,-19.5
           /-96,-24/-98,-29/-103.2,-31.4/-97,-35/-95.8,-40/-95.8,-43.9/-95.8,-47)
    # Two rafts by the landing, delivered with the six (more than eight
    # shows armour, turret and health crates there), the crates, two
    # rafts south, clear of the box at (88, -31.5) that shows four
    # destroyers, then west over the box at (31, -65.5) that opens the
    # gate home and the one at (3.5, -66.1) that opens the gate north,
    # to the port (more than twelve shows three crates more) and those
    # crates, one after another, south along x -8.2.
    course(input 3445 76,8/73.5,13/72.5,15.8/75.6,15.8/75,9/74,2/71,-2.8/76.7,-2.2/79.4,-4.1/77,-10/77.9,-18.5
           /80,-24/81.3,-31/82.5,-35/85.4,-38.7/83,-47/78,-55/66,-57/54,-55.5/44,-60/36,-64/31,-65.5/24,-64.5/16,-64
           /8,-64/4,-65.5/2,-70/-1.5,-76.5/-8.2,-71.5/-8.2,-85.5/-8.5,-78/-7,-72/-6,-70/-5,-63/-6,-55/-6,-48)
    # Astern up the channel past its four flame turrets, the camera behind
    # the bow facing away from them, and round by the west between the
    # first two: two turrets' flames in sight at once overflow the game's
    # list of things to draw, and it fails (running.md). Then over the
    # health crate at the channel's head and into the bay.
    list(APPEND input -key 5872@down,12 -sail-back 5872@-6.5,-46/-7,-40/-7.5,-33/-7.5,-27/-7.5,-20)
    list(APPEND input -key 6290@up,12)
    course(input 6290 -9.5,-28.5/-10,-24/-7.5,-21/-4.2,-18.5/-1.5,-15.6/-3,-9/-4,-5)
    # To and fro along the bay's north shore, the base 7 off the beam,
    # until the base is gone; then through the gate east to its
    # whirlpool, the steering let go there for the results.
    set(shore -4,1.5)
    foreach(k RANGE 1 30)
        string(APPEND shore /-11,1.5/2,1.5)
    endforeach()
    list(APPEND input -sail 6527@${shore})
    course(input 9690 8,3/13.5,4.5/14,8/14.1,11.5)
    list(APPEND input -sail 9830@)
endif()
if(STEP STREQUAL "arcade16")
    set(keep_save TRUE)
    record_game(arcade16 10400 2 -every 200 ${input})
endif()

# The seventeenth mission, "Blackout", from the officer the sixteenth
# left (the first sixteen played again, unrecorded): its six radar
# stations destroyed, to its results (running.md). The three west of
# the line of gates at x -6 hold those gates shut, and the three east
# of it the gate to the whirlpool. The ship is sunk three times, all east
# of the gates.
if(STEP MATCHES "^arcade(1[7-9]|20)$")
    run_tool(sixteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 10400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    press_every(input up,5 900 6700 150)
    fire_around(input 1000 6700)
    # Each radar circled, or (by the west shipyard) passed to and fro on
    # its south side, until it falls.
    set(radar6 /-17,2/-20,5/-25,5/-28,2/-25,-0.5/-20,-0.5)
    set(radar19 /10,0/16,-5/14,-11/8,-12/3.5,-7/4,-1)
    set(radar17 /10,3.5/16,8/15,14/9,15.5/4,10/4,4)
    # South of the dock at (-58, -5.3), which stops the ship, to the
    # radars at (-38.2, 3.3), (-21.2, -9) and (-22.6, 9.2); then through
    # the gate at (-6, -2) to those at (9.3, -5.5), (9.8, 9.2) and
    # (26, 2.5); then east to the open gate and the whirlpool, the
    # steering let go there for the results.
    course(input 905 -72,-7/-64,-10.5/-54,-10.5/-47,-6/-44.5,0/-38.5,-3.5/-32.5,1/-33,7/-38.5,9/-44,6/-44.5,0
           /-38.5,-3.5/-32.5,1/-27,-4/-21,-2.5/-15.5,-8/-17,-14/-23,-15/-27.5,-10/-27,-3/-23,-1
           ${radar6}${radar6}${radar6}${radar6}/-12,-2/-2,-2/4,-1${radar19}${radar19}${radar17}${radar17}
           /20,-4/28,-4/32,2/30,8/22,8.5/18,4/20,-4/28,-4/32,2/36,1/46,0.5/56,4/66,6/75,6/81,6)
    list(APPEND input -sail 6790@)
endif()
if(STEP STREQUAL "arcade17")
    set(keep_save TRUE)
    record_game(arcade17 7400 2 -every 200 ${input})
endif()

# The eighteenth mission, "Playing with Fire", from the officer the
# seventeenth left (the first seventeen played again, unrecorded): the
# prison destroyed, which opens the gate Dalthazar, and through it to the
# whirlpool and the results (running.md). Of the four ships the first is
# sunk in the nest of igloo turrets, the second at the two warships along
# z -58 and the third in the column into the prison's basin, so that the
# fourth comes back there to fight.
if(STEP MATCHES "^arcade(1[89]|20)$")
    run_tool(seventeenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 7400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    press_every(input up,5 1670 2000 150)
    press_every(input up,5 2445 7885 150)
    press_every(input up,5 8585 8740 150)
    fire_around(input 1000 8785)
    set(side a)
    foreach(frame RANGE 8788 9140 3)
        list(APPEND input -key ${frame}@${side},2)
        if(side STREQUAL "a")
            set(side d)
        else()
            set(side a)
        endif()
    endforeach()
    # The first ship round the north of the map, with its crates.
    list(APPEND input -key 2075@down,6)
    course(input 1670 93,96/89,90.5/88.1,87.9/84,92.5/72,93/50,93)
    course(input 2445 56,92.7/52,92.6/49,92.3/46.5,90.5/45,87/44.5,82/44,72/44.5,66/47,58/50,55.5/56.4,55/62,55.5
           /75,56.5/88,55.5/98.1,52.5/101,49/102,44/102,38/102,33/99,28.5/95,26/90,26/75,26/60,26/45,26/30,26/14,27
           /12,36/10,42/8.5,48/8.5,52/11,56/12.3,60/11,65/8.6,70.5/9.5,76/12,83/11,88/8.4,94/9.5,98/11,102/11,106
           /7,110.6/3.4,112.5/-1,110/-8,109.6/-15,108.6/-22,107.8)
    course(input 6040 -21.5,103/-20.6,99/-21,95/-21.5,88/-21.5,72/-22,66/-27.8,61.5/-40,62/-50,62/-56,64/-58.6,65
           /-59,69/-62,73/-62,84/-60.9,87.5/-55,89.5/-50.5,93/-50,104/-52,109/-55.1,111/-59.6,111.3/-70,110.5
           /-85,110.5/-98,110/-101,104/-100,97)
    course(input 7722 -99.8,95.9/-96,92/-88.4,91.5/-92.5,88/-92.5,84)
    list(APPEND input -key 7875@down,7 -key 8085@q,2)
    press_every(input e,2 7886 8585 15)
    course(input 8585 -92.5,84/-92.5,80/-95,74.6/-101,75.2/-107.6,73.5/-99,-1)
    # Up held now and then keeps a ship come back under way; not while
    # it is stopped at the prison.
    press_every(input up,5 9132 11915 150)
    press_every(input up,5 13900 18700 150)
    press_every(input up,5 19750 21000 150)
    # The guns at the prison, which -aim-ships passes over.
    foreach(frame RANGE 18900 19640 6)
        math(EXPR a "${frame} + 2")
        math(EXPR d "${frame} + 4")
        list(APPEND input -key ${frame}@w,2 -key ${a}@a,1 -key ${d}@d,1)
    endforeach()
    list(APPEND input -key 11922@down,6 -key 12520@up,8 -aim 9141,14899 -aim-ships 14900,21000)
    # Into the nest of turrets, where the first ship is sunk.
    course(input 9132 -108,64/-107.5,59/-104.6,57.4/-98,52/-94,46/-90,41.5/-86,40.2/-82,43/-78,38.5/-74,43/-70,38.5
           /-66,43/-62,38.5/-58,43/-54.8,40.1/-50,42.3/-44,43.3/-38,44.5/-31,45.3/-26,44.8/-21,42/-17.5,38/-21.5,34
           /-17.5,30/-20,25/-24,22.3/-30,20.8/-34,23.2/-38,20.8/-42,23.2/-46,22/-50,25/-52.8,29.9/-54,27/-58,26
           /-66,26/-70.1,25.2/-74,22/-82,22/-86,18/-84.8,14/-87,10/-84.8,6/-87,2.5/-84,-2/-81,-3.5/-78,-2/-75,-4.6
           /-72,-6/-69.5,-8/-66,-11/-63,-9/-60,-10.8/-56,-8/-56.8,-5/-55,-2/-53,2/-50,3.2/-44,2.2)
    # The second from there, past two icebergs to the health crate at
    # (-37.4, -27.2), then the west column: its half-health crate, a
    # stop of 460 for iceberg 64 to go on ahead, straight down, round
    # the bottom row past the radar that holds Gate1 shut, through it
    # and north.
    course(input 12520 -42,2/-40.6,-1/-41.8,-5/-41.8,-9/-41.8,-13/-39.8,-17/-39.7,-20.5/-38.5,-24.5/-37.4,-27.2
           /-40,-31/-43,-32.8/-47,-32.8/-51,-32.8/-55,-32.8/-59,-32.8/-63,-32.8/-67,-31.5/-70.6,-28/-76,-30/-82,-30
           /-88,-33/-94.2,-32.1/-94,-38/-93.8,-39.8,460/-93.6,-46/-93.6,-62/-94.5,-64/-95,-70/-98,-73/-100.5,-76.6
           /-98,-80/-94.6,-84/-94.5,-90/-94.5,-96/-95,-101/-94,-106/-91,-112/-86,-113.8/-80,-111.2/-78,-113.8
           /-72,-113/-67,-112.8/-64.5,-110/-63.6,-106/-63.6,-98/-63.5,-95/-62,-92.5/-66,-88/-66,-82/-58,-74/-58,-70
           /-58,-64.5
           # East along z -58: the second ship is sunk at the two warships,
           # the third goes on by the turbo and invincibility crates, the
           # health crate north of the turrets, the destroyer row.
           /-52,-65/-46,-62/-43.5,-54/-34,-53.6/-28.5,-56.5/-25.6,-58/10.2,-58.0/12.7,-58/15,-54.5/19.5,-49/21,-34
           /21.5,-27/24,-23.5/30,-23/33,-20/33.4,-10/36.2,-6/37.25,0.5/40,3.0/48,3.0/53,-2/58,-6.5/86,-6.5/94,-6.2
           /101,-6.5/102,-18
           # Round the moving iceberg by the south bank, then the north one
           # to the column into the basin, where the third is sunk.
           /102,-24/103,-30.5/98,-34/90,-35/84,-34.5/80,-31/77,-26/70,-25.3/56,-25.3/52,-27/52,-32.9/54,-36
           /53.4,-40/51.9,-46/51.9,-66/51.9,-80
           # The fourth to the east pocket, stopped there to fire, its
           # health crate, west past the prison until it falls, over its
           # rafts and east through Dalthazar to the whirlpool.
           /52.5,-83.5/62,-84.5/69.8,-86/69.8,-97.5,200/72,-100/74.5,-97.6/74.5,-90/71.5,-87/69.8,-90/64,-89.6
           /61,-89/60,-86/65.7,-87.1/72,-86/80,-85.5/86,-86/96,-85.5/105.8,-85.5)
endif()
if(STEP STREQUAL "arcade18")
    set(keep_save TRUE)
    record_game(arcade18 20600 2 -every 200 ${input})
endif()

# The nineteenth mission, "Bombs Away", from the officer the eighteenth
# left (the first eighteen played again, unrecorded). Its transports are
# left to the turrets and the objective's other way taken: round the
# north of the map to the gate tower, whose fall opens the Dalthazar
# beside it, then the rocket, whose fall opens Gate1, and through that to
# the whirlpool and the results (running.md). The first ship is sunk at
# the rocket.
if(STEP MATCHES "^arcade(19|20)$")
    run_tool(eighteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 20600 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    press_every(input up,5 1000 4400 150)
    press_every(input up,5 5000 5800 150)
    # The guns and the course end short of the whirlpool: once the mission
    # is won the game draws nothing until every key is let go, and the run
    # lets its own keys go by frames, so one held then is held for ever.
    list(APPEND input -aim 1000,5800 -aim-ships 1000,5800)
    # Up the start's column with each turret in turn 8 off the side, where
    # the broadsides fall, and the speed crate; the basin and north to the
    # health crate at (8.5, 28.5).
    course(input 1000 -30,-96/-32.6,-92/-32.6,-84/-27.4,-78/-27.4,-72/-32.6,-66/-32.6,-60/-30,-50/-30,-26/-26,-22
           /-26,-18/-18,-10/-18,-2/-10,6/-10,10/-6,14/-6,18/-2,22/-2,26/4,28/8.5,28.5/14,32/22,34
           # East to the health crate at (62.1, 57), then up the north
           # channel along x 51.6, its ranging turrets 8 off the starboard
           # side; round the top and down the east channel to the gate.
           /38,50/46,50/56,54/62,57/56,58/51.6,62/51.6,80/48,84/50,88/58,94/82,94/86,90/86,66/82,62/82,8
           # Stopped beside the gate tower until it falls; south past three
           # crates to the rocket's east side, stopped there until it falls.
           /81.5,-3.2,500/79.5,-11.5/76.4,-14.6/79.5,-20.9/74,-24/68,-30/67,-36/64.6,-39.5,300
           # The second ship, back there, through Gate1's gap at x 62 and
           # down the column, the last place short of the whirlpool.
           /66,-44/62,-48/62,-54/62,-62/61,-72/60.6,-76)
endif()
if(STEP STREQUAL "arcade19")
    set(keep_save TRUE)
    record_game(arcade19 6400 2 -every 200 ${input})
endif()

# The twentieth mission, "THE MOTHER LODE", from the officer the
# nineteenth left (the first nineteen played again, unrecorded). The main
# area's eleven docks fall, which opens the gates into its basin; the five
# gate towers there, whose falls open the gates to five teleporters; then
# each far area in turn by its pad, its dock, shipyard or sub pen, and its
# return pad. The last, dock 54, wins it, and the results follow
# (running.md). The ship is sunk three times.
if(STEP STREQUAL "arcade20")
    run_tool(nineteenth surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 6400 -save "${dir}/save"
             ${input})
    set(input -key 60@escape -click 150@200,298 -click 220@60,172 -click 280@573,433 -click 360@573,433
              -click 560@578,433 -key 860@return,3)
    # Up every 150 frames but while the ship is held still: it comes back
    # from a loss with the throttle at 0.
    press_every(input up,5 1000 1750 150)
    press_every(input up,5 2050 6850 150)
    press_every(input up,5 7600 8800 150)
    press_every(input up,5 9250 10150 150)
    press_every(input up,5 13900 14950 150)
    press_every(input up,5 15250 16900 150)
    press_every(input up,5 17200 22000 150)
    press_every(input up,5 23050 26200 150)
    # From the start east past dock 101.
    course(input 1000 -78,-2/-74,-6/-66,-6/-62,-2/-58,1/-52,2.5/-46,3.3/-38,3.4/-30,0/-24,-1
           # Down the west channel, dock 105 to port, west to dock 100 to starboard.
           /-18.5,-5/-17.2,-9/-17.2,-15.5,h40/-18,-19/-22,-24/-30,-32/-34,-37/-38,-40/-42,-41.1/-48,-41/-52,-38
           /-58,-38/-66,-46/-68,-52/-70,-58
           # The south-west pocket: the flame turret, dock 107, the crates, dock 99.
           /-74,-62/-75,-67/-74,-72/-74,-79.4/-75,-86/-78,-92/-82.5,-92.6/-86,-98/-90.9,-103.8/-100,-104/-108,-100
           /-109,-94/-109.1,-88.6/-108.5,-81.8/-108,-76/-104,-71/-90,-70/-80,-70/-72,-66/-70,-58
           # Back east, dock 104 to port.
           /-66,-54/-66,-46/-58,-38/-34,-38/-26,-30/-22,-26/-14,-26/-10,-30/-6,-30/0,-38/4,-41.4/11.4,-41.1/16,-40
           /24,-38/38,-38/42,-42/42,-46/46,-52/46,-66
           # The south-east loop: the flame turret, docks 106 and 109, the ranging turret.
           /48.5,-72/48.9,-77.4/50,-82/54,-88/58,-94/60,-100/61,-108/64,-113/67.4,-113.1/79.4,-113.1/86,-110/89,-104
           /92,-98/95.4,-93.9/94,-88/90,-80/86,-74/76,-72/66,-68/58,-62/50,-56/42,-50/40,-42
           # North up the east channel, stopped 6.5 short of dock 103 for the bow gun, then back
           # astern.
           /37,-36/34.5,-30/34,-22.2,h200)
    list(APPEND input -sail-back 7330@34.5,-30/36.5,-35)
    list(APPEND input -key 7520@up,8)
    # Back west and up the west channel.
    course(input 7520 38,-38/24,-38/16,-40/4,-41.4/0,-38/-6,-30/-10,-30/-14,-26/-18,-22/-17.5,-16/-17.2,-9/-16,-3
           /-10,0
           # East along the top channel, docks 102 and 108 to starboard and port, round and back.
           /0,1.5/8,1.5/15.4,1.2/19.4,2.5/26,2/30,0/34,-6/37.5,-2/34,3/28,3.2/22.7,2.6/18.4,1.3,h120/14,2.5/4,2
           # West and down the west channel to the gate at (-34, -46).
           /-6,0.5/-14,-1/-17.2,-9/-17.5,-16/-20,-22/-26,-28/-31,-34/-34,-40/-34,-50
           # The basin: east along z -63, then west, stopped with each gate tower about 7.6 off to
           # port, 60 to 80 degrees off the bow.
           /-34,-58/-30,-63/-20,-64/0,-64/12,-62/20,-61/25,-63/26,-65.2/23.5,-65.7/17.4,-65.7,h450/12,-68/8,-69.6
           /4.5,-69.6/1.4,-69.6,h450/-6,-69.5/-9,-69.5/-13.1,-69.5,h450/-20.8,-68.7/-27.1,-68.7,h450/-36.8,-64.4
           /-43.1,-64.4,h450
           # Through gate o38 to pad G9, then from its landing down the west area to dock 8, held to
           # starboard, and its return pad.
           /-46,-68/-50,-72/-50,-78/-50,-84.6,t/-62,46/-66,46/-74,38/-86,38/-90,42/-98,42/-102,38/-102,14/-110,6
           /-110,2/-114,-2/-114,-10/-110,-14/-110,-34/-111,-36/-108.5,-38/-104.5,-39,h150/-98,-42/-92,-48/-88,-53,t
           # From the return pad's landing south through gate o29 to pad G5; from its landing down
           # the west side over the three invincibility crates, east past the shipyard held to port,
           # and round the east side to its return pad.
           /-11,-60/-10.5,-66/-10,-72/-10,-76/-10,-82/-12.5,-88.8,t/82,114/78,110/75.6,108.4/66,102/64,96/62.2,90.9
           /58,86/58,78/52,74/49.7,71.8/50,64/54,58/62,60/68,64/73,66.9/76.5,66.9/80.2,66.9,h500/88,68/98,70/102,72
           /108,78/110,86/102,94/94,102/86,102/80,98/78,92/76.3,85.5,t
           # From the return pad's landing through gate o26 to pad G3; from its landing down the
           # east strip, south past the sub pen held to port, on to its return pad.
           /-14,-54/-14,-62/-10,-66/-2,-66/6,-72/6,-76/6,-82/6.2,-88,t/114,50/110,46/106,46/94,34/94,30/82,18/82,14
           /94,2/94,-14/100,-20/106.9,-24/106.9,-28/106.9,-32.2,h300/106,-38/114,-46/114,-60/114,-70/113.6,-77.2,t
           # From the return pad's landing through gate o32 to pad G7; from its landing east along
           # the top and in from the south-east, straight at the shipyard, stopped 6.5 short for the
           # bow gun, then astern.
           /-14,-54/-14,-58/-22,-66/-26,-66/-34,-72/-34,-76/-34,-82/-32.3,-88.5,t/-114,110/-110,106/-102,114/-94,114
           /-90,110/-90,98/-74,82/-74,78/-70,74/-70,66/-74,62/-82,62/-86,66/-92,66.9/-97,66.9/-100,63/-102,62
           /-103.1,63.7/-104.2,65.3/-106.8,69.3,h400)
    # Astern from the shipyard to its return pad.
    list(APPEND input -sail-back 22580@-104.2,65.3/-103,63/-104,60/-108,57/-112.3,54.9,t)
    list(APPEND input -key 23000@up,8)
    # From the return pad's landing, backed into the basin.
    course(input 23000 -14,-62/-12,-65
           # East through gate o35 to pad G1; from its landing east along z 108, back west along z
           # 91 and south-west past dock 54 to starboard, held there.
           /-8,-64/6,-62/14,-62/22,-68/22,-72/22,-78/22,-82/20.4,-86.3,t/-54,110/-50,110/-46,106/-42,108/-40.2,108.9
           /-30,108/-23.8,108.6/-12,107/-6,106/2,98/2,94/-2,91/-6.1,92.1/-12,91/-26,90/-30,88/-34.2,84.6/-30,80
           /-26,74/-22.9,70/-19,67.4/-20.4,63/-23.3,59.1,h600/-26.4,55)
    list(APPEND input -aim-docks 1000,26300)
    set(keep_save TRUE)
    record_game(arcade20 26300 2 -every 200 ${input})
endif()

# Two copies on the machine's network (UDP port 47624), started together:
# the host hosts as "host" and starts a game for two once "join" has
# joined by an entry for localhost on its TCP/IP screen; each places its
# fleet at random and fires at the other's ships (-fire-fleet), the
# joiner's grid drawn turned, every shot a hit (-fire-fleet presses on
# its copy's turn, once the view has settled on the grid): the host fires
# first, as the game has it, and wins, 17 hits to 16. The copies run side
# by side, at speeds that vary, so each holds where it needs the other
# (-hold, on what the other has printed) and ends once a fleet is sunk
# (-until-sunk). The record keeps only what doesn't vary: the players
# made and the fleets at the end (-fleets), and none of the frames.
if(STEP STREQUAL "network")
    set(dir "${OUTPUT}/${STEP}")
    # The host holds before starting the game until the joiner has joined.
    set(host -key 60@escape -click 150@200,242 -click 300@432,217 -key 400@h -key 410@o -key 420@s -key 430@t
             -click 460@521,328 -click 520@579,430 -hold "3100@${dir}/join.txt:joined \"host\""
             -click 3200@317,112 -click 3300@317,112 -click 3600@579,430 -click 3800@563,453 -click 3900@608,453
             -fire-fleet 4500,60000,1)
    # Its entry: ADD, the nickname "local", the address "localhost",
    # selected, and OK once the host is hosting; it places its fleet once
    # the host has started the game.
    set(join -key 60@escape -click 150@200,242 -click 300@432,255 -key 400@j -key 410@o -key 420@i -key 430@n
             -click 460@521,328 -click 520@579,430 -click 620@87,370 -key 650@l -key 658@o -key 666@c -key 674@a
             -key 682@l -key 700@return -key 730@l -key 738@o -key 746@c -key 754@a -key 762@l -key 770@h
             -key 778@o -key 786@s -key 794@t -key 820@return -hold "870@${dir}/host.txt:hosting \"host\""
             -click 880@120,141 -click 930@579,430 -hold "4000@${dir}/host.txt:down at 579,430, frame 3600"
             -click 4300@563,453 -click 4400@608,453 -fire-fleet 4900,60000,0,1)
    foreach(side host join)
        file(REMOVE_RECURSE "${dir}/${side}" "${dir}/${side}.txt")
        file(MAKE_DIRECTORY "${dir}/${side}")
        write_settings("${dir}/${side}" 2)
    endforeach()
    execute_process(
        COMMAND "${TOOL}" surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 60000 -until-sunk
                -net -fleets -save "${dir}/host" -output "${dir}/host.txt" ${host}
        COMMAND "${TOOL}" surfacethunder run "${game_dir}" -limit 0 -fixed-clock 400000 -until 60000 -until-sunk
                -net -fleets -save "${dir}/join" -output "${dir}/join.txt" ${join}
        RESULTS_VARIABLE results OUTPUT_VARIABLE out ERROR_VARIABLE out TIMEOUT 7200)
    # Each copy's players made, kept; its fleets at the end, the same on
    # both: the joiner's sunk (17 cells hit), the host's one short (16).
    set(fleets "")
    foreach(side host join)
        file(READ "${dir}/${side}.txt" text)
        list(POP_FRONT results rc)
        if(NOT rc EQUAL 0)
            message(FATAL_ERROR "The ${side}'s run failed (${rc}):\n${out}\n${text}")
        endif()
        string(REGEX MATCHALL "\\[network\\] (hosting|joined|player [0-9]+ \"[^\"]*\" made)[^\n]*" kept "${text}")
        list(TRANSFORM kept REPLACE ", frame [0-9]+$" "")
        # Found by broadcast or at localhost, whichever answers first.
        list(TRANSFORM kept REPLACE " at [0-9.]+:[0-9]+" "")
        list(JOIN kept "\n" kept)
        file(WRITE "${dir}/${side}.kept.txt" "${kept}\n")
        string(SHA256 sum "${kept}")
        string(SUBSTRING "${sum}" 0 16 sum)
        string(APPEND record "${side}: ${sum}\n")
        string(REGEX MATCHALL "\\[fleet\\] slot [0-9] \"[^\n]*" seen "${text}")
        if(fleets STREQUAL "")
            set(fleets "${seen}")
        elseif(NOT seen STREQUAL fleets)
            message(FATAL_ERROR "The copies' fleets differ:\nhost: ${fleets}\njoin: ${seen}")
        endif()
    endforeach()
    list(TRANSFORM fleets REPLACE "^[^\"]*\"([^\"]*)\".*\\(([0-9]+)\\)$" "\\1's \\2")
    list(JOIN fleets ", " fleets)
    string(APPEND record "cells hit: ${fleets}, the same on both copies\n")
endif()

gamedata_end("${release}" "${slug}")
