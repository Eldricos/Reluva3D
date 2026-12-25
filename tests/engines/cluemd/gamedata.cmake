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
    foreach(picture pointers tokens numbers panels dice steps)
        record_file(${picture} "${dir}/${picture}.png")
    endforeach()
    record_run(text "^messages" cluemd text "${game_dir}")
    record_run(board "" cluemd board "${game_dir}")
endif()

# The game from its title as far as it goes, by mouse and keyboard: every
# screen, menu and alert there is, once.
if(STEP STREQUAL "play")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/play")
    set(steps
        wait:500 shot:title wait:5000 shot:alive wait:5000 shot:dark wait:1000 shot:dead wait:5000 shot:players
        # Each menu, with one of its items pointed at.
        click:20,3 move:20,20 shot:menu-clue click:20,20 shot:about click:90,3 move:90,28 shot:menu-file click:10,100
        click:150,180 click:160,3 click:160,60 click:160,3 move:160,44 shot:menu-options click:160,52 click:230,3
        shot:menu-play click:10,100 shot:arrow
        # Who plays, a name, an introduction, and the questions.
        click:160,100 shot:too-few key:enter click:30,75 click:90,75 click:90,75 click:290,170 click:290,170
        click:290,170 click:90,83 type:Reluva shot:typing key:backspace key:enter shot:chosen click:160,40
        shot:introduction click:160,116 click:90,3 click:90,20 shot:new-game key:enter click:160,100 shot:not-yet
        key:enter click:90,3 click:90,52 shot:quit key:enter)
    record_run(play "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(shot title alive dark dead players menu-clue about menu-file menu-options menu-play arrow too-few typing
            chosen introduction new-game not-yet quit)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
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
