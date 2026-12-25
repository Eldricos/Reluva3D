# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Scooby-Doo! Jinx at the Sphinx's engine test with the game's own files:
# one step each time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/scoobydoo/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/scoobydoo/games/jinx/TESTING.md.
#
# The game's folder comes from the environment variable named by GAME_ENV
# (RELUVA_JINX), or the launcher's entry for it: an import, holding
# Scooby.exe, Mummy.mms and the CD's files in its cd folder. Without either
# the step is skipped. Nothing is written there: what the game saves goes
# to the build's output folder.
#
# Each step runs reluva-tool's scoobydoo commands on the game:
#   release   what the game is (detect)
#   files     the folder's files and sizes, and every MMFW file's checksum
#             (files, mmfw-check)
#   pictures  every picture drawn (mmp-check)
#   sounds    every sound decoded (mma-check)
#   films     every film played through (mmf-check)
#   scripts   the script file's classes and every entry's records
#             (mms-classes, mms-dump)
#   scenes    three scenes' stills, and the town's first 3 s played, from
#             the scripts (mms-scene, mms-scene-play)
#   viewer    each of the data viewer's pages, a few keys pressed (page)
#   new_game  Scooby.exe run on a fixed clock from a new save folder: the
#             logos and the title, FRED signed in, Spooky, the opening
#             film skipped, the statue taken, and the game quit from the
#             Main Menu (play -fixed-clock); its save read (save-dump)
#   load      the same, then again on that save folder: FRED picked, the
#             camp, and the van's toolbar with the statue in it
#   play_files  the files fair play checks, and the release they are
#             (play-files)
#   progress  what achievements are judged by, as it changes, and those
#             earned: the new game's run; then that save loaded, the snack
#             given, Starry's landmarks put in order at the Sphinx's rear
#             and the game quit there; then that save loaded again, which
#             earns nothing more (play -progress)
#   viewer_saves  the new game's run, then the data viewer's Scenes page
#             on its save folder: FRED picked on the Sign In screen, back
#             in the camp, and the van's toolbar with the statue; then
#             VELMA made at Spookier, and her save read (page -saves)
# A command that fails fails the step. What each prints (the game's folder
# taken out) is checksummed, with a summary line, into a record, with a
# checksum of each picture kept and of the save written:
# tests/engines/scoobydoo/data/gamedata/<release>/<step>.txt. The step
# passes when its record is the same as the committed one. Records so far:
# english (the English CD imported, made on Linux); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them (TESTING.md).
#
# The run's clock follows the instructions run, its threads take turns by
# them, and the date it reads is fixed, so it repeats exactly. Its sound
# isn't mixed: that goes by the host's clock.
#
# Environment: RELUVA_JINX, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("an import of the game, holding Scooby.exe, Mummy.mms and the cd folder")

# What the game is: the record's folder is named after its language
# ("english").
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "scoobydoo/jinx: [^(]*\\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Jinx at the Sphinx isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# The game's files of a kind (by extension), in the folder or its cd
# folder, in name order, in <var>.
function(game_files var extension)
    file(GLOB found "${game_dir}/*.${extension}" "${game_dir}/cd/*.${extension}")
    list(SORT found)
    if(NOT found)
        message(FATAL_ERROR "No .${extension} files in ${game_dir}")
    endif()
    set(${var} "${found}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    record_run(release "scoobydoo/jinx" detect "${game_dir}")
endif()

if(STEP STREQUAL "files")
    record_run(files "" scoobydoo files "${game_dir}")
    file(GLOB resources "${game_dir}/*.MM?" "${game_dir}/*.mms" "${game_dir}/cd/*.MM?")
    list(SORT resources)
    record_run(checksums "" scoobydoo mmfw-check ${resources})
endif()

if(STEP STREQUAL "pictures")
    game_files(files MMP)
    record_run(pictures "pictures drawn" scoobydoo mmp-check ${files})
endif()

if(STEP STREQUAL "sounds")
    game_files(files MMA)
    record_run(sounds "decoded" scoobydoo mma-check "${game_dir}" ${files})
endif()

if(STEP STREQUAL "films")
    game_files(files MMF)
    record_run(films "played through" scoobydoo mmf-check "${game_dir}" ${files})
endif()

if(STEP STREQUAL "scripts")
    record_run(classes "MummyApplication" scoobydoo mms-classes "${game_dir}/Mummy.mms")
    record_run(entries "" scoobydoo mms-dump "${game_dir}/Mummy.mms")
endif()

if(STEP STREQUAL "scenes")
    set(dir "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${dir}/town")
    file(MAKE_DIRECTORY "${dir}")
    foreach(scene theGameCenterScene theTownScene theDigSiteScene)
        record_run(${scene} "" scoobydoo mms-scene "${game_dir}" ${scene} "${dir}/${scene}.png")
        record_file(${scene}.png "${dir}/${scene}.png")
    endforeach()
    record_run(town "frames in" scoobydoo mms-scene-play "${game_dir}" theTownScene "${dir}/town" 3)
    file(GLOB frames "${dir}/town/*")
    list(SORT frames)
    foreach(frame IN LISTS frames)
        get_filename_component(leaf "${frame}" NAME)
        record_file("town.${leaf}" "${frame}")
    endforeach()
endif()

if(STEP STREQUAL "viewer")
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    foreach(page scenes films pictures sounds scripts)
        record_run(${page} "" scoobydoo page "${game_dir}" ${page} "${dir}/${page}.png" down down enter wait500)
        record_file(${page}.png "${dir}/${page}.png")
    endforeach()
endif()

# A new game, by the program's seconds (TESTING.md's playthrough, steps 1
# to 6): FRED typed on the Sign In screen and Play, Spooky, Escape for the
# opening film, the green statue; the van, Main Menu, Quit and Yes.
set(new_game -type 72 FRED -click 76 575 265 -click 85 105 440 -key 95 escape -click 110 205 275 -click 120 55 445
             -click 128 60 310 -click 136 75 220)
# FRED picked on the Sign In screen and Play, then the van (step 7).
set(load_game -click 72 220 180 -click 76 575 265 -click 90 55 445)

# The viewer's Scenes page from the camp: the van, Main Menu and New
# Mystery; then the first saved player and Play, and the van again; or
# VELMA typed, Play and Spookier.
set(viewer_menu wait3000 at50,445 wait2500 at40,425 wait4000 at323,207 wait5000)
set(viewer_load ${viewer_menu} at214,178 wait500 at571,271 wait12000 at50,445 wait2500)
set(viewer_new ${viewer_menu} at394,412 wait300 at227,374 wait300 at537,374 wait300 at590,374 wait300 at33,374 wait300
               at571,271 wait12000 at311,303 wait1000)

# Scooby.exe run on a fixed clock for `seconds` (or to its end), with
# `ARGN` for its input and a picture kept at each of `shots` (a list of
# seconds), from a new save folder if `fresh`, else the step's last one:
# its output, then each picture kept and each save file, their record lines
# begun with `name.`, and each save read.
function(record_game name seconds fresh shots)
    set(dir "${OUTPUT}/${STEP}")
    if(fresh)
        file(REMOVE_RECURSE "${dir}/save")
    endif()
    file(REMOVE_RECURSE "${dir}/shots/${name}")
    file(MAKE_DIRECTORY "${dir}/save" "${dir}/shots/${name}")
    set(shot_args "")
    foreach(at IN LISTS shots)
        list(APPEND shot_args -shot ${at} "${dir}/shots/${name}/${at}.tga")
    endforeach()
    record_run(${name} " of the program's" scoobydoo play "${game_dir}" -save "${dir}/save" -fixed-clock 20000
               -for ${seconds} ${shot_args} ${ARGN})
    file(GLOB pictures "${dir}/shots/${name}/*.tga")
    file(GLOB_RECURSE saves "${dir}/save/*.sav")
    list(SORT pictures)
    list(SORT saves)
    foreach(file IN LISTS pictures saves)
        get_filename_component(leaf "${file}" NAME)
        record_file("${name}.${leaf}" "${file}")
    endforeach()
    foreach(save IN LISTS saves)
        get_filename_component(leaf "${save}" NAME)
        record_run("${name}.${leaf}.dump" "" scoobydoo save-dump "${save}")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "new_game")
    record_game(new_game 150 TRUE "30;70;80;100;115;125;132" ${new_game})
    file(GLOB_RECURSE saves "${OUTPUT}/${STEP}/save/*.sav")
    if(NOT saves)
        message(FATAL_ERROR "The new game wasn't saved when quit")
    endif()
endif()

if(STEP STREQUAL "load")
    record_game(new_game 150 TRUE "30;70;80;100;115;125;132" ${new_game})
    record_game(load 100 FALSE "70;85;95" ${load_game})
endif()

if(STEP STREQUAL "play_files")
    record_run(play_files "release:" scoobydoo play-files "${game_dir}")
endif()

# The load, then steps 10 to 12: the Snacks box and Shaggy, the Sphinx, its
# rear, and the computer, its landmarks put in order (each one's box, in the
# order it shows them) and Test Data pressed; the board's jar, the van, Main
# Menu, Quit and Yes.
set(clue_game -click 72 220 180 -click 76 575 265 -click 90 600 215 -click 107 180 440 -click 111 485 300
              -click 115 600 215 -click 201 25 300 -click 233 320 300)
set(at 299)
foreach(box 5 2 4 3 1 6 7 0)
    math(EXPR x "98 + 61 * ${box}")
    math(EXPR put "${at} + 2")
    math(EXPR next "${at} + 4")
    list(APPEND clue_game -click ${at} 314 190 -click ${put} ${x} 420 -click ${next} 536 240)
    math(EXPR at "${at} + 6")
endforeach()
list(APPEND clue_game -click 349 80 355 -click 400 605 445 -click 470 55 445 -click 476 45 435 -click 484 60 310
     -click 492 75 220)

if(STEP STREQUAL "progress")
    record_game(new_game 150 TRUE "" ${new_game} -progress)
    record_game(clue 520 FALSE "130;230;348;385;455" ${clue_game} -progress)
    record_game(again 100 FALSE "95" ${load_game} -progress)
endif()

if(STEP STREQUAL "viewer_saves")
    record_game(new_game 150 TRUE "" ${new_game})
    set(dir "${OUTPUT}/${STEP}")
    record_run(viewer_load "" scoobydoo page "${game_dir}" scenes "${dir}/load.png" -saves "${dir}/save" ${viewer_load})
    record_file(viewer_load.png "${dir}/load.png")
    record_run(viewer_new "" scoobydoo page "${game_dir}" scenes "${dir}/new.png" -saves "${dir}/save" ${viewer_new})
    record_file(viewer_new.png "${dir}/new.png")
    file(GLOB_RECURSE velma "${dir}/save/*/velma.sav")
    if(NOT velma)
        message(FATAL_ERROR "The viewer didn't save VELMA's game")
    endif()
    record_run(velma.sav.dump "" scoobydoo save-dump "${velma}")
endif()

gamedata_end("${release}" "${slug}")
