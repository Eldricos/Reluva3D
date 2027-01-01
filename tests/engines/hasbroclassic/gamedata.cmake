# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Parker Brothers Classic Card Games' engine test with the game's own files:
# one step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/hasbroclassic/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/hasbroclassic/games/classiccard/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_CLASSICCARD), or the launcher's entry for it: an install, or an
# import. Without either the step is skipped. Nothing is written there.
#
#   release   what the game is (detect)
#   files     Verify Game Files (hasbroclassic verify)
#   import    the game imported from its CD (import): each file as the
#             game's own setup installed it, and the movies and music,
#             which are read and played for a while; and a tutorial
#   data      every picture and sound unpacked, and every menu, font and
#             line of the characters' sounds read (pictures, sounds, menus)
#   viewer    each of the data viewer's pages, a few keys pressed (page)
#   games     ClassicCard.exe run on a fixed clock from a new save folder,
#             once for each of the nine games: a player signed in, and the
#             game dealt (play -fixed-clock)
#   saving    the same with Gin Rummy, the game saved, and the program quit
#             from its own menu; then a new game, and the saved one loaded
#   resume    five of the games saved as soon as they come to the player,
#             each then gone on with from the start (play -resume)
#   resume_decided  the other four, saved after the player's first
#             decision: before it they can't be
#   whole_<game>  a whole game of each, played by clicking every place a
#             card or a button may be, over and over, until it's over (play
#             -hurry -sweep -until-played), some at harder levels and in
#             other variations. Solitaire is given up, then won by a deal's
#             solution; Cribbage goes on to the high scores, preferences
#             and credits. whole_spades takes the longest: three minutes
#   whole_hot_seat  Cribbage again, by two people in Hot Seat
#   network   two copies at one table of Gin Rummy, over a network in
#             memory (together -hurry): one hosts and the other joins, both
#             chat, the cards are dealt, and the host's copy is stopped
#   whole_network  a whole game of Cribbage between two such copies, both
#             clicking Go whoever's turn it is
#
# What each prints (the game's folder taken out) is checksummed, with a
# summary line, into a record, with a checksum of each picture kept, compared with the committed one:
# tests/engines/hasbroclassic/data/gamedata/<release>/<step>.txt. Records so
# far: english; make others with RELUVA_GAMEDATA_UPDATE=1, and check them
# (TESTING.md).
#
# Environment: RELUVA_CLASSICCARD, the game's folder; RELUVA_CLASSICCARD_CD,
# a copy of its CD or a folder holding its image (the import step); and
# those of the shared helpers (cmake/ReluvaGamedata.cmake):
# RELUVA_GAMEDATA_UPDATE=1, RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding ClassicCard.exe")

# What the game is: the record's folder is named after its language
# ("english").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "hasbroclassic/classiccard: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Parker Brothers Classic Card Games isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# ClassicCard.exe run on a fixed clock for `seconds` (or to its end), with
# `ARGN` for its input and a picture kept at each of `shots` (a list of
# seconds), from a new save folder if `fresh`, else the step's last one: its
# output and each picture, their record lines begun with `name`. The CD's
# files are left out, so an install and an import make the same record; it
# keeps no sound, which goes by the host's clock.
function(play_game name seconds fresh shots)
    set(dir "${OUTPUT}/${STEP}")
    if(fresh)
        file(REMOVE_RECURSE "${dir}/save")
    endif()
    file(MAKE_DIRECTORY "${dir}/save")
    set(shot_args "")
    foreach(at IN LISTS shots)
        file(REMOVE "${dir}/${name}.${at}.tga")
        list(APPEND shot_args -shot ${at} "${dir}/${name}.${at}.tga")
    endforeach()
    record_run(${name} " turns" hasbroclassic play "${game_dir}" -save "${dir}/save" -no-cd -fixed-clock 25000
               -for ${seconds} ${shot_args} ${ARGN})
    foreach(at IN LISTS shots)
        record_file("${name}.${at}" "${dir}/${name}.${at}.tga")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

# A game (its place on the menu, `at`) dealt, the player's first decision
# made by the clicks in ARGN, and the game saved at second `when`; then
# gone on with. The two pictures show the same cards.
function(save_and_resume name at ending when)
    math(EXPR disk "${when} + 1")
    math(EXPR save "${when} + 2")
    math(EXPR before "${when} - 1")
    math(EXPR end "${when} + 4")
    play_game(${name} ${end} TRUE "${before}" ${sign_in} -click 7 ${at} -click 9 464 470 ${ARGN}
              -click ${when} 40 565 -click ${disk} 185 375 -click ${save} 344 431)
    play_game(${name}.resumed 28 FALSE "27" -resume Tom.${ending})
    set(record "${record}" PARENT_SCOPE)
endfunction()

# Like play_game, but with no waiting, and on to a game's end: places
# clicked over and over (`route`) from second `from`, `every` that many
# seconds. Its record has how each player has done, and what's shown five
# seconds after the end.
function(play_whole name seconds from every route)
    set(dir "${OUTPUT}/${STEP}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/save")
    record_run(${name} " played" hasbroclassic play "${game_dir}" -save "${dir}/save" -no-cd -skip-movies -hurry
               -fixed-clock 25000 -for ${seconds} -sweep ${from} ${every} "${route}" -until-played 5
               -last-shot "${dir}/end.tga" ${ARGN})
    record_file("${name}.end" "${dir}/end.tga")
    set(record "${record}" PARENT_SCOPE)
endfunction()

# The places `from`, then every `step` to `to`, across the screen at `y`.
function(across var from to step y)
    set(places "")
    foreach(x RANGE ${from} ${to} ${step})
        list(APPEND places "${x},${y}")
    endforeach()
    set(${var} "${places}" PARENT_SCOPE)
endfunction()

# A route that clicks each of `cards`, and after each the next of `places`
# and the next of `buttons`: a card is picked up by one click and put down
# by another, and a button is there only at times.
function(route var cards places buttons)
    set(points "")
    set(n 0)
    foreach(card IN LISTS cards)
        list(APPEND points "${card}")
        foreach(others IN ITEMS places buttons)
            list(LENGTH ${others} count)
            math(EXPR k "${n} % ${count}")
            list(GET ${others} ${k} place)
            list(APPEND points "${place}")
        endforeach()
        math(EXPR n "${n} + 1")
    endforeach()
    list(JOIN points " " points)
    set(${var} "${points}" PARENT_SCOPE)
endfunction()

# The first player's name typed, OK, and on to the choice of game.
set(sign_in -type 2 Tom -click 3 358 434 -click 5 766 580)

# Where each is on the menu, by the choice of game's own order.
set(gin_rummy 185 490)
set(free_parking 140 355)
set(spades 170 230)
set(rack_o 270 125)
set(hearts 400 95)
set(rook 530 115)
set(cribbage 630 240)
set(mille_bornes 655 360)
set(solitaire 614 490)

if(STEP STREQUAL "release")
    record_run(release "hasbroclassic/classiccard" detect "${game_dir}")
elseif(STEP STREQUAL "files")
    record_run(files "files" hasbroclassic verify "${game_dir}")
elseif(STEP STREQUAL "import")
    set(cd "$ENV{${GAME_ENV}_CD}")
    if(cd STREQUAL "")
        message("SKIPPED: set ${GAME_ENV}_CD to a copy of the game's CD, or a folder holding its image, to run this step")
        return()
    endif()
    file(REAL_PATH "${cd}" cd)
    set(into "${OUTPUT}/import")
    file(REMOVE_RECURSE "${into}")
    run_tool(out import "${cd}" "${into}")
    string(REGEX MATCH "[^\n]*: [0-9]+ files, [0-9.]+ MB" size "${out}")
    set(record "${record}import: ${size}\n")
    file(GLOB_RECURSE imported RELATIVE "${into}" "${into}/*")
    set(same 0)
    set(from_cd 0)
    foreach(name IN LISTS imported)
        if(name MATCHES "^cd/")
            math(EXPR from_cd "${from_cd} + 1")
            continue()
        endif()
        if(EXISTS "${game_dir}/${name}")
            file(SHA256 "${into}/${name}" a)
            file(SHA256 "${game_dir}/${name}" b)
            if(a STREQUAL b)
                math(EXPR same "${same} + 1")
            else()
                set(record "${record}different from the install: ${name}\n")
            endif()
        else()
            set(record "${record}not in the install: ${name}\n")
        endif()
    endforeach()
    set(record "${record}the same as the install: ${same} files; the CD's: ${from_cd}\n")
    run_tool(verified hasbroclassic verify "${into}")
    string(STRIP "${verified}" verified)
    set(record "${record}${verified}\n")
    record_run(movies " movies" hasbroclassic movies "${into}")
    record_run(sounds " sounds, " hasbroclassic sounds "${into}")
    record_run(movie_page "" hasbroclassic page "${into}" movies "${OUTPUT}/movies.png" right wait3000)
    record_file(movies.png "${OUTPUT}/movies.png")
    # Solitaire's tutorial, from the CD's files.
    file(MAKE_DIRECTORY "${OUTPUT}/import-save")
    record_run(tutorial " turns" hasbroclassic play "${into}" -save "${OUTPUT}/import-save" -skip-movies
               -fixed-clock 25000 -for 22 ${sign_in} -click 7 ${solitaire} -click 9 583 172
               -shot 21 "${OUTPUT}/tutorial.tga")
    record_file(tutorial.21 "${OUTPUT}/tutorial.tga")
    # A new player, past the two opening movies: Ace's, as large as the screen.
    file(REMOVE_RECURSE "${OUTPUT}/import-save")
    record_run(ace " turns" hasbroclassic play "${into}" -save "${OUTPUT}/import-save" -fixed-clock 25000 -for 15
               -key 1.5 escape -key 3 escape -type 5 Tom -click 6 358 434 -click 8 766 580 -shot 14 "${OUTPUT}/ace.tga")
    record_file(ace.14 "${OUTPUT}/ace.tga")
    file(REMOVE_RECURSE "${into}" "${OUTPUT}/import-save")
elseif(STEP STREQUAL "data")
    # Without the CD's files, so an install and an import make the same record.
    record_run(pictures " pictures in" hasbroclassic pictures "${game_dir}")
    record_run(menus " menus, " hasbroclassic menus "${game_dir}")
    record_run(sounds " sounds, " hasbroclassic sounds "${game_dir}" -no-cd)
elseif(STEP STREQUAL "viewer")
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    # The choice of game, a part outlined; then a page each. The movies are
    # the CD's, which an install hasn't.
    record_run(menus "" hasbroclassic page "${game_dir}" menus "${dir}/menus.png" -no-cd right right down)
    record_run(pictures "" hasbroclassic page "${game_dir}" pictures "${dir}/pictures.png" -no-cd down down right space wait300)
    record_run(fonts "" hasbroclassic page "${game_dir}" fonts "${dir}/fonts.png" -no-cd right right)
    record_run(sounds "" hasbroclassic page "${game_dir}" sounds "${dir}/sounds.png" -no-cd down down enter)
    record_run(texts "" hasbroclassic page "${game_dir}" texts "${dir}/texts.png" -no-cd right down)
    foreach(page menus pictures fonts sounds texts)
        record_file(${page}.png "${dir}/${page}.png")
    endforeach()
elseif(STEP STREQUAL "games")
    foreach(game gin_rummy free_parking spades rack_o hearts rook cribbage mille_bornes solitaire)
        play_game(${game} 16 TRUE "15" ${sign_in} -click 7 ${${game}} -click 9 464 470)
    endforeach()
elseif(STEP STREQUAL "saving")
    # The ? menu, its disk and Save, then OK; the ? menu, its door and Quit.
    play_game(save 40 TRUE "19;27" ${sign_in} -click 7 185 490 -click 9 464 470
              -click 20 40 565 -click 22 185 375 -click 24 344 431 -click 28 394 390
              -click 30 40 565 -click 32 250 545 -click 34 344 431)
    # The player kept, another deal, then the ? menu, its disk and Load.
    play_game(load 28 FALSE "18;27" -click 3 766 580 -click 5 185 490 -click 7 464 470
              -click 19 40 565 -click 21 185 375 -click 23 400 431)
elseif(STEP STREQUAL "resume")
    save_and_resume(gin_rummy "${gin_rummy}" rmy 20)
    save_and_resume(free_parking "${free_parking}" fpk 32)
    save_and_resume(rack_o "${rack_o}" hrt 18)
    save_and_resume(mille_bornes "${mille_bornes}" mbn 18)
    save_and_resume(solitaire "${solitaire}" sol 28)
elseif(STEP STREQUAL "resume_decided")
    # Reveal Cards and a bid; Pass; three cards to pass, and Pass; two cards for the crib, and Play.
    save_and_resume(spades "${spades}" spd 37 -click 30 462 312 -click 32 400 345)
    save_and_resume(rook "${rook}" rok 37 -click 30 350 297)
    save_and_resume(hearts "${hearts}" rak 37 -click 29 137 470 -click 30 162 470 -click 31.5 188 470 -click 33 370 408)
    save_and_resume(cribbage "${cribbage}" crb 37 -click 29 175 475 -click 30 255 475 -click 32 627 318)
elseif(STEP STREQUAL "whole_gin_rummy")
    # Its hand, the deck to put a card on, and an OK or the knocker.
    across(cards 175 475 22 465)
    route(clicks "${cards}" "265,280" "395,388;415,280")
    play_whole(gin_rummy 900 19 .2 "${clicks}" ${sign_in} -click 7 ${gin_rummy}
               -click 9 655 362 -click 9.6 655 362 -click 10.2 655 362 -click 11 464 470)
elseif(STEP STREQUAL "whole_cribbage")
    across(cards 175 560 77 470)
    route(clicks "${cards}" "627,318" "403,543")
    play_whole(cribbage 1200 17 .2 "${clicks}" ${sign_in} -click 7 ${cribbage} -click 9 464 470)
    # From its high scores to the ? menu's preferences and credits.
    set(dir "${OUTPUT}/${STEP}/cribbage")
    foreach(shot scores preferences credits)
        list(APPEND shots "${dir}/${shot}.tga")
    endforeach()
    list(GET shots 0 scores)
    list(GET shots 1 preferences)
    list(GET shots 2 credits)
    record_run(screens " turns" hasbroclassic play "${game_dir}" -save "${dir}/save" -no-cd -skip-movies -hurry
               -fixed-clock 25000 -for 40 -click 3 766 580 -click 5 ${cribbage} -click 7 403 93 -shot 9 "${scores}"
               -click 10 403 400 -click 12 464 470 -click 20 40 565 -click 22 610 375 -shot 24 "${preferences}"
               -click 25 403 526 -click 27 40 565 -click 29 550 500 -shot 39 "${credits}")
    foreach(shot scores preferences credits)
        record_file("screens.${shot}" "${dir}/${shot}.tga")
    endforeach()
elseif(STEP STREQUAL "whole_free_parking")
    # The six cards, then the five places for them, the middle one the player's own.
    set(clicks "")
    foreach(space 80,385 80,155 720,155 720,375 605,510)
        across(cards 135 530 79 510)
        route(some "${cards}" "${space}" "605,547;395,388;400,45")
        string(APPEND clicks "${some} ")
    endforeach()
    play_whole(free_parking 2000 17 .2 "${clicks}" ${sign_in} -click 7 ${free_parking} -click 9 655 362 -click 11 464 470)
elseif(STEP STREQUAL "whole_hot_seat")
    # A second player signed in, Multiplayer, Hot Seat, and the first chosen
    # as the other; a box waits for each to take their seat.
    across(cards 175 560 77 470)
    route(clicks "${cards}" "627,318" "403,543 367,519")
    play_whole(hot_seat 1500 30 .2 "${clicks}" -type 2 Tom -click 3 358 434 -click 5 307 316 -type 7 Ann
               -click 8.5 358 434 -click 11 766 580 -click 13 ${cribbage} -click 15 333 474 -click 18 147 362
               -click 21 507 349 -click 22 410 350 -click 24 767 583)
elseif(STEP STREQUAL "network")
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/host" "${dir}/guest")
    # Multiplayer, TCP/IP, then forward to host; or the game listed, and
    # forward to join. What's typed after is chat.
    set(menus -click 5 766 580 -click 7 ${gin_rummy} -click 9 334 470 -click 11 660 360)
    record_run(table "hosting" hasbroclassic together "${game_dir}"
               -save "${dir}/host" -no-cd -skip-movies -hurry -for 46 -type 2 Tom -click 3 358 434 ${menus} -click 18 766 580
               -type 31 hi -key 31.8 return -click 34 766 580 -shot 33 "${dir}/host.staging.tga"
               -shot 45 "${dir}/host.dealt.tga"
               -- -save "${dir}/guest" -no-cd -skip-movies -hurry -for 80 -type 2 Ann -click 3 358 434 ${menus}
               -click 24 380 468 -click 26 766 580 -type 28.5 hey -key 29.5 return -type 42 ok -key 43 return
               -shot 23.5 "${dir}/guest.listed.tga" -shot 45 "${dir}/guest.dealt.tga"
               -shot 79 "${dir}/guest.alone.tga")
    foreach(shot host.staging host.dealt guest.listed guest.dealt guest.alone)
        record_file("table.${shot}" "${dir}/${shot}.tga")
    endforeach()
elseif(STEP STREQUAL "whole_network")
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/host" "${dir}/guest")
    across(cards 175 560 77 470)
    route(clicks "${cards}" "627,318" "403,543")
    set(menus -no-cd -skip-movies -hurry -for 1500 -click 3 358 434 -click 5 766 580 -click 7 ${cribbage} -click 9 334 470
              -click 11 660 360)
    # The guest's copy is left once the host's has counted the game.
    record_run(table "played" hasbroclassic together "${game_dir}"
               -save "${dir}/host" ${menus} -type 2 Tom -click 18 766 580 -click 34 766 580 -sweep 40 .2 "${clicks}"
               -until-played 5 -last-shot "${dir}/host.tga"
               -- -save "${dir}/guest" ${menus} -type 2 Ann -click 24 380 468 -click 26 766 580 -sweep 40.1 .2 "${clicks}"
               -until-played 5 -last-shot "${dir}/guest.tga")
    foreach(shot host guest)
        record_file("table.${shot}" "${dir}/${shot}.tga")
    endforeach()
elseif(STEP STREQUAL "whole_rook")
    # Variations, the first of its other two; Opponents, Three Players.
    across(cards 135 500 16 500)
    route(clicks "${cards}" "265,373" "350,297;400,531;395,388;400,345")
    play_whole(rook 2000 36 .1 "${clicks}" ${sign_in} -click 7 ${rook} -click 9 217 172 -click 10.5 403 100
               -click 12 766 580 -click 14 147 362 -click 17.5 403 386 -click 20 766 580 -click 22 464 470)
elseif(STEP STREQUAL "whole_hearts")
    across(cards 137 435 15 488)
    route(clicks "${cards}" "270,360" "370,408;395,388;400,345")
    play_whole(hearts 2600 19 .1 "${clicks}" ${sign_in} -click 7 ${hearts} -click 9 655 362 -click 9.6 655 362
               -click 11 464 470)
elseif(STEP STREQUAL "whole_mille_bornes")
    # The hand, then each side's row and the bin; the deck.
    set(clicks "")
    foreach(place 60,373 600,373 537,536)
        across(cards 40 430 65 492)
        route(some "${cards}" "${place}" "490,474")
        string(APPEND clicks "${some} 390,508 ")
    endforeach()
    play_whole(mille_bornes 2000 17 .2 "${clicks}" ${sign_in} -click 7 ${mille_bornes} -click 9 464 470)
elseif(STEP STREQUAL "whole_solitaire")
    play_whole(given_up 60 31 1 "729,582" ${sign_in} -click 7 ${solitaire} -click 9 464 470)

    # A deal saved, to be won: this one's solution, as clicks.
    set(solution "417,194 574,70 417,186 334,186 251,178 334,178 334,178 574,70 334,170 417,186 408,70 417,178 70,68 \
70,68 70,68 70,68 70,68 70,68 70,68 70,68 228,68 657,70 251,146 583,210 251,170 70,68 70,68 70,68 \
228,68 168,170 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 \
228,68 657,70 666,218 657,70 666,210 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 228,68 417,178 \
70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 228,68 168,194 70,68 70,68 70,68 228,68 500,202 \
666,210 500,226 666,202 70,68 70,68 70,68 70,68 70,68 70,68 70,68 70,68 228,68 334,170 417,146 \
334,194 417,170 417,170 491,70 168,218 491,70 208,68 666,202 70,68 70,68 70,68 70,68 70,68 228,68 \
491,70 500,250 491,70 168,138 500,226 70,68 70,68 228,68 168,170 70,68 70,68 70,68 70,68 70,68 70,68 \
70,68 228,68 251,170 70,68 70,68 70,68 70,68 70,68 70,68 70,68 228,68 168,170 208,68 334,242 583,178 \
334,266 583,202 583,202 168,194 583,194 583,194 334,338 583,186 500,170 583,186 500,194 500,194 \
408,70 500,186 583,282 408,70 500,186 491,70 500,178 334,362 408,70 583,258 657,70 334,338 657,70 \
70,68 70,68 70,68 70,68 228,68 408,70 334,314 408,70 70,68 70,68 70,68 70,68 70,68 228,68 408,70 \
583,154 666,226 583,178 251,138 583,178 70,68 70,68 70,68 70,68 70,68 228,68 251,170 70,68 70,68 \
70,68 70,68 70,68 228,68 168,218 70,68 70,68 70,68 70,68 228,68 168,242 583,146 168,266 583,170 \
500,178 583,170 500,170 70,68 70,68 70,68 228,68 500,170 208,68 500,194 188,68 491,70 334,290 491,70 \
334,266 408,70 583,194 408,70 666,170 583,170 666,194 666,194 417,170 666,186 666,186 500,218 \
666,178 666,178 574,70 666,170 666,170 491,70 334,138 417,170 70,68 228,68 251,170 208,68 574,70 \
583,290 574,70 583,266 657,70 168,338 574,70 583,242 574,70 168,314 657,70 168,290 574,70 583,218 \
657,70 168,266 491,70 583,194 574,70 583,170 491,70 417,266 657,70 417,242 408,70 168,242 574,70 \
168,218 491,70 251,194 491,70 500,242 657,70 500,218 574,70 417,218 657,70 500,194 657,70 417,194 \
574,70 500,170 574,70 417,170 657,70 188,68 408,70 168,194 408,70 168,170 491,70 251,170 408,70")
    set(dir "${OUTPUT}/${STEP}/solitaire")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/save")
    set(run hasbroclassic play "${game_dir}" -save "${dir}/save" -no-cd -hurry -fixed-clock 25000)
    record_run(solitaire.dealt " turns" ${run} -skip-movies -for 36 ${sign_in} -click 7 ${solitaire}
               -click 9 464 470 -click 31 40 565 -click 32 185 375 -click 33.5 344 431)
    record_run(solitaire " played" ${run} -resume Tom.sol -for 800 -sweep 30 .8 "${solution}" -until-played 5
               -last-shot "${dir}/end.tga")
    record_file(solitaire.end "${dir}/end.tga")
elseif(STEP STREQUAL "whole_rack_o")
    set(cards "")
    foreach(y RANGE 262 489 24)
        list(APPEND cards "86,${y}")
    endforeach()
    route(clicks "${cards}" "436,341;436,457" "692,337;447,507")
    play_whole(rack_o 3000 21 .2 "${clicks}" ${sign_in} -click 7 ${rack_o} -click 9 217 172 -click 10.5 645 287
               -click 12 766 580 -click 14 464 470)
elseif(STEP STREQUAL "whole_spades")
    across(cards 132 440 13 487)
    route(clicks "${cards}" "312,390" "462,312;400,345;395,388;344,431")
    play_whole(spades 7000 17 .1 "${clicks}" ${sign_in} -click 7 ${spades} -click 9 464 470)
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
