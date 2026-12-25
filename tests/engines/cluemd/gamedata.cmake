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
        foreach(picture TITLE ALIVE DEAD BOARD CARDS SPRITES pointers tokens numbers panels dice steps)
            record_file(${picture}.${display} "${dir}/${picture}.${display}.png")
        endforeach()
    endforeach()
    record_file(CHARSET "${dir}/CHARSET.png")
    record_run(text "^messages" cluemd text "${game_dir}")
    record_run(board "" cluemd board "${game_dir}")
endif()

# From the title to the choice of players, by mouse and keyboard: every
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
        shot:introduction click:160,116 click:90,3 click:90,20 shot:new-game key:enter
        click:90,3 click:90,52 shot:quit key:enter)
    record_run(play "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(shot title alive dark dead players menu-clue about menu-file menu-options menu-play arrow too-few typing
            chosen introduction new-game quit)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
endif()

# The CGA program's pictures and colours instead, in some of the same places.
if(STEP STREQUAL "cga")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/cga")
    set(steps
        set:graphics=cga set:random_numbers=original set:seed=7
        wait:500 shot:title key:enter wait:500 shot:alive key:enter key:enter key:enter wait:500 click:30,75
        click:90,75 click:150,75 click:160,3 move:160,44 shot:menu click:160,52 click:160,100 wait:500 shot:begins
        key:enter wait:5000 shot:thrown click:156,76 click:156,68 click:164,68 click:172,68 click:180,68 click:188,68
        click:188,36 shot:way click:292,40 wait:3500 shot:entering wait:6000 shot:room click:292,168 click:100,44
        click:100,140 shot:answers click:144,108 shot:suggested)
    record_run(play "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(shot title alive menu begins thrown way entering room answers suggested)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
endif()

# A game for three people, by the original's random numbers: one suggests in
# the Studio, one accuses wrongly, one looks at another's card, and the first
# is right. The same steps in the original end in the same screens.
if(STEP STREQUAL "game")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/game")
    file(REMOVE_RECURSE "${dir}")
    set(steps
        "saves:${dir}/saves" set:random_numbers=original set:seed=7
        key:enter key:enter key:enter key:enter wait:500 click:30,75 click:90,75 click:150,75
        click:150,83 type:Akn key:enter click:160,100 shot:begins key:enter wait:200 shot:rolling wait:4000 shot:thrown
        click:156,76 click:156,68 click:164,68 click:172,68 click:180,68 click:188,68 click:188,36 shot:way
        click:292,40 wait:1000 shot:walking wait:2500 shot:entering wait:6000 shot:room
        click:292,168 shot:suggest-suspect click:100,44 shot:suggest-weapon click:100,140 shot:answers
        press:52,44 shot:answer release: click:144,108 shot:suggested click:292,40
        # Called into the room with them.
        shot:your-turn key:enter wait:4000 shot:called click:292,40 click:230,4 shot:menu click:230,20 shot:accuse
        key:enter click:36,44 shot:accuse-room click:36,52 shot:accuse-weapon click:36,44 shot:wrong key:enter
        click:292,40 key:enter wait:4000
        click:180,124 click:188,124 click:188,132 click:188,140 click:188,148 click:188,156 click:188,164 click:292,40
        wait:2500 shot:snoop-player click:36,44 press:164,44 shot:snoop-card release: click:160,92 shot:trail
        click:230,4 click:230,28 click:300,100 shot:notes click:220,140
        click:230,4 click:230,36 press:36,44 shot:own-cards release: click:160,92 click:292,40
        key:enter wait:4000 click:230,4 click:230,20 key:enter click:228,44 click:228,148 click:36,44
        wait:2000 shot:murderer wait:2600 shot:murder wait:3500 shot:solved key:enter shot:print
        key:enter shot:printed key:enter shot:again)
    record_run(game "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(shot begins rolling thrown way walking entering room suggest-suspect suggest-weapon answers answer
            suggested your-turn called menu accuse accuse-room accuse-weapon wrong snoop-player snoop-card trail
            notes own-cards murderer murder solved print printed again)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
    record_file(Game.txt "${dir}/saves/printed/Game.txt")
endif()

# The game above saved on the way, and gone on with after the program is
# started anew; the original writes the same file but for what's unused in it.
if(STEP STREQUAL "saves")
    set(record "release: ${release}\n")
    set(dir "${OUTPUT}/saves")
    file(REMOVE_RECURSE "${dir}")
    set(steps
        "saves:${dir}/games" set:random_numbers=original set:seed=7
        key:enter key:enter key:enter key:enter wait:500 click:30,75 click:90,75 click:150,75
        click:150,83 type:Akn key:enter click:160,100 key:enter wait:4200
        click:156,76 click:156,68 click:164,68 click:172,68 click:180,68 click:188,68 click:188,36 click:292,40
        wait:9500 click:90,3 click:90,28 shot:save click:120,132
        click:292,168 click:100,44 click:100,140 click:144,108 click:90,3 click:90,28 click:120,124
        key:backspace key:backspace key:backspace type:TWO key:enter click:120,132 shot:saved)
    record_run(play "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(save CLU TWO)
        record_file(CLUEGAME.${save} "${dir}/games/CLUEGAME.${save}")
        record_run(saved.${save} "^turn" cluemd saved "${game_dir}" "${dir}/games/CLUEGAME.${save}")
    endforeach()
    record_run(notes "" cluemd printed "${game_dir}" notes "${dir}/games/CLUEGAME.TWO")
    record_run(resume "" cluemd play "${game_dir}" "${dir}" "saves:${dir}/games" resume:CLUEGAME.CLU
        wait:500 shot:offered click:292,168 shot:suggest click:90,3 click:90,36 shot:load click:120,116 click:120,108
        shot:chosen click:120,132 shot:next click:292,40 shot:your-turn)
    foreach(shot save saved offered suggest load chosen next your-turn)
        record_file(${shot}.png "${dir}/${shot}.png")
    endforeach()
endif()

# Computer players by themselves, by the original's random numbers: four
# whole games' alerts, with what each player knows, as the original has them
# (tools/cluemd-re/emu/computers.py); and one of them on the screen.
if(STEP STREQUAL "computers")
    set(record "release: ${release}\n")
    record_run(three "solved" cluemd game "${game_dir}" 7 1230000000 original)
    record_run(ten "solved" cluemd game "${game_dir}" 3 1111111111 original quiet fast)
    record_run(levels "solved" cluemd game "${game_dir}" 12 0321032100 original levels)
    record_run(endless "solved" cluemd game "${game_dir}" 11 1110000000 original)
    set(dir "${OUTPUT}/computers")
    set(steps set:random_numbers=original set:seed=76 key:enter key:enter key:enter key:enter wait:500 click:160,4
        click:160,60)
    foreach(x 30 30 90 90 150 150)
        list(APPEND steps click:${x},75)
    endforeach()
    list(APPEND steps click:160,100)
    set(alerts 0 1 2 3 4 5 6 7 8)
    foreach(alert ${alerts})
        list(APPEND steps key:enter wait:6000 shot:alert${alert})
    endforeach()
    record_run(play "" cluemd play "${game_dir}" "${dir}" ${steps})
    foreach(alert ${alerts})
        record_file(alert${alert}.png "${dir}/alert${alert}.png")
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
