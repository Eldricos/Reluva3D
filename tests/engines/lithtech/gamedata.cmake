# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Mini Golf Master 2's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/lithtech/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/lithtech/games/mgm2/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_MGM2), or the launcher's entry for it. Without either the step is
# skipped. Nothing is written there: what the game saves goes to the
# build's output folder.
#
# Each step runs reluva-tool's lithtech commands on the game:
#   release   what the game is (detect)
#   files     the archive, its list, and every file of each kind in it read
#             (rez, textures ... worlds)
#   holes_bronze, holes_silver, holes_gold, holes_bonus, holes_special
#             client.exe run on a fixed clock, every course open: each hole
#             of each of the cup's courses loaded in Practice, and its
#             picture (play -unlock)
#   players   a game for two set up, a name typed; on the hole, Help, the
#             score card, the first player's putts, the view and the menu;
#             then Quit
#   course    Wood Ridge A played to its last score card and Quit; then the
#             game started again on the same saves: the course ticked, and
#             its score in the Hall of Fame
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each picture kept and of the results saved:
# tests/engines/lithtech/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english (made on Linux); make others with RELUVA_GAMEDATA_UPDATE=1, and
# check them.
#
# The run's clock follows the instructions run, its threads take turns by
# them, and the date it reads is fixed, so it repeats exactly. Its sound
# isn't mixed: that goes by the host's clock.
#
# Environment: RELUVA_MGM2, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import or an install of the game, holding client.exe and MINIGOLF.REZ")

# What the game is: the record's folder is named after its language
# ("english").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "lithtech/mgm2: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Mini Golf Master 2 isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# Keys for the game, one every 36 frames from `now` on, each followed by a
# picture kept as <name><nn>.tga if `name` isn't "": added to `script`.
macro(press name)
    foreach(key ${ARGN})
        list(APPEND script -key ${now} ${key} 4)
        if(NOT "${name}" STREQUAL "")
            math(EXPR shot "${now} + 30")
            math(EXPR number "${number} + 1")
            set(padded "${number}")
            if(number LESS 10)
                set(padded "0${number}")
            endif()
            list(APPEND script -shot ${shot} "${shots}/${name}${padded}.tga")
        endif()
        math(EXPR now "${now} + 36")
    endforeach()
endmacro()

# `frames` with nothing pressed.
macro(rest frames)
    math(EXPR now "${now} + ${frames}")
endmacro()

# Begins a script for a start of the game: its menu is up by frame 120.
macro(begin_script)
    set(script "")
    set(now 120)
    set(number 0)
endmacro()

# client.exe run through `script`, its saves in the step's save folder: its
# output, then each picture kept, as <name> and <name>.<picture>.
macro(record_game name)
    record_run(${name} "after [0-9]+ frames" lithtech play "${game_dir}" -save "${dir}/save" -fixed-clock 20000
               -seconds 3000 -messages ${script} ${ARGN})
    file(GLOB pictures "${shots}/*.tga")
    list(SORT pictures)
    foreach(picture IN LISTS pictures)
        get_filename_component(leaf "${picture}" NAME)
        record_file("${name}.${leaf}" "${picture}")
    endforeach()
endmacro()

# The step's folders, empty: what an earlier run saved would change this one.
macro(fresh_saves)
    file(REMOVE_RECURSE "${dir}/save")
    file(MAKE_DIRECTORY "${dir}/save")
endmacro()
macro(fresh_shots name)
    set(shots "${dir}/shots/${name}")
    file(REMOVE_RECURSE "${shots}")
    file(MAKE_DIRECTORY "${shots}")
endmacro()

set(dir "${OUTPUT}/${STEP}")

if(STEP STREQUAL "release")
    record_run(release "lithtech/mgm2" detect "${game_dir}")
endif()

if(STEP STREQUAL "files")
    file(GLOB entries "${game_dir}/*" "${game_dir}/Game/*")
    set(archive "")
    foreach(entry IN LISTS entries)
        get_filename_component(leaf "${entry}" NAME)
        string(TOUPPER "${leaf}" leaf)
        if(leaf STREQUAL "MINIGOLF.REZ")
            set(archive "${entry}")
        endif()
    endforeach()
    if(NOT archive)
        message(FATAL_ERROR "No MINIGOLF.REZ in ${game_dir}")
    endif()
    record_file(MINIGOLF.REZ "${archive}")
    foreach(kind rez textures pictures sprites fonts courses models worlds)
        record_run(${kind} "files" lithtech ${kind} "${archive}")
    endforeach()
endif()

# A cup's courses in Practice: `right` moves along the cups, then along the
# courses, and the full stop goes on to the next hole.
if(STEP MATCHES "^holes_(.*)")
    set(cup "${CMAKE_MATCH_1}")
    set(cups bronze silver gold bonus special)
    set(courses_bronze woodridge_a hollyhill_a alphaville_a jurassic_gardens mushy_fields)
    set(courses_silver woodridge_b hollyhill_b alphaville_b pirate_island counting_downs)
    set(courses_gold woodridge_c hollyhill_c alphaville_c medieville neptune_station)
    set(courses_bonus lakeside_a lakeside_b lakeside_c)
    set(courses_special random hardest)
    list(FIND cups ${cup} cup_place)
    set(course_place 0)
    foreach(course IN LISTS courses_${cup})
        fresh_saves()
        fresh_shots(${course})
        begin_script()
        press("" down return)
        foreach(i RANGE ${cup_place})
            if(i GREATER 0)
                press("" right)
            endif()
        endforeach()
        press("" return)
        foreach(i RANGE ${course_place})
            if(i GREATER 0)
                press("" right)
            endif()
        endforeach()
        press("" return)
        rest(60)
        foreach(hole RANGE 1 9)
            list(APPEND script -shot ${now} "${shots}/hole${hole}.tga")
            rest(5)
            press("" .)
            rest(40)
        endforeach()
        record_game(${course} -unlock -quit ${now})
        math(EXPR course_place "${course_place} + 1")
    endforeach()
endif()

if(STEP STREQUAL "players")
    fresh_saves()
    fresh_shots(players)
    begin_script()
    # Two players: a pro, Lizzy, given a longer name, and an amateur.
    press(menu return down return return right return)
    rest(30)
    press(menu b o b return down return right right return)
    rest(30)
    press(menu return return return)
    rest(60)
    press(hole f1 f1 tab tab)
    # A pro's putt takes three presses. A player holes out before the next
    # one plays, so the second putt is the pro's too.
    press(hole space space space)
    rest(500)
    press(hole space space space)
    rest(500)
    press(hole v v c left up)
    press(hole escape escape r)
    press(quit escape up return left return)
    record_game(players)
endif()

if(STEP STREQUAL "course")
    fresh_saves()
    fresh_shots(course)
    begin_script()
    press("" return return return return return return return)
    rest(60)
    # Hard putts, which leave the course or end on it; a hole ends at eight
    # strokes, and Space puts its score card away.
    while(now LESS 20400)
        math(EXPR second "${now} + 65")
        list(APPEND script -key ${now} space 4 -key ${second} space 4)
        rest(200)
        math(EXPR since_shot "${now} % 1000")
        if(since_shot LESS 200)
            list(APPEND script -shot ${now} "${shots}/frame${now}.tga")
        endif()
    endwhile()
    press(quit escape escape up return left return)
    record_game(course)
    file(GLOB_RECURSE results "${dir}/save/*.stt")
    if(NOT results)
        message(FATAL_ERROR "The course played left no results")
    endif()
    foreach(result IN LISTS results)
        get_filename_component(leaf "${result}" NAME)
        record_file("${leaf}" "${result}")
    endforeach()

    fresh_shots(again)
    begin_script()
    press(menu down return escape down down return)
    # The Hall of Fame goes by the courses' names: Wood Ridge A is the 16th.
    foreach(i RANGE 1 14)
        press("" down)
    endforeach()
    press(menu down escape up return left return)
    record_game(again)
endif()

gamedata_end("${release}" "${slug}")
