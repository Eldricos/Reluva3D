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
#             which are read and played for a while
#   data      every picture and sound unpacked, and every menu, font and
#             line of the characters' sounds read (pictures, sounds, menus)
#   viewer    each of the data viewer's pages, a few keys pressed (page)
#   games     ClassicCard.exe run on a fixed clock from a new save folder,
#             once for each of the nine games: a player signed in, and the
#             game dealt (play -fixed-clock)
#   saving    the same with Gin Rummy, the game saved, and the program quit
#             from its own menu; then a new game, and the saved one loaded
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

# The first player's name typed, OK, and on to the choice of game.
set(sign_in -type 2 Tom -click 3 358 434 -click 5 766 580)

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
    file(REMOVE_RECURSE "${into}")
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
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
