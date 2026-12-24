# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Unreal engine's test with The Fallen's own files: one step each time
# ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/unreal/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/unreal/games/ds9fallen/TESTING.md.
#
# The game's folder (Star Trek: Deep Space Nine - The Fallen installed: the
# one holding System, Maps and Textures) comes from the environment variable
# named by GAME_ENV (RELUVA_DS9FALLEN). Without it the step is skipped.
#
# Each step runs reluva-tool's unreal commands on the game:
#   release  what the game is (detect)
#   packages every package read: textures, sounds, music, meshes, levels,
#            scripts (check)
#   points   every mesh's attachment points against its bones (points)
#   scripts  every class's compiled UnrealScript written out as text
#            (script -all), and a checksum of all of it
#   levels   every map's scripts run for 20 seconds with the player logged
#            in (run -all)
#   play     a level played as the Maps page plays it: the player walks,
#            draws the rifle, saves, loads the save back and carries on;
#            and the settings a console command sets, written and read on
#            the next level (play)
#   bindings DefUser.ini's bindings for each gameplay action beside the
#            launcher's defaults (bindings)
#   content  mod profiles over the game: the files it reads with none,
#            an empty profile and a test mod (System/Default.ini with a
#            line more, a script's file), a rival's files left out, safe
#            mode, runs of the game; the install and the mods unchanged
#            (content-check)
#   translation  the game's text exported as a translation pack, its tables
#            checksummed; exported again over it; the check of the pack and
#            of the English as its translation (translation-export,
#            translation-check)
#   translation-play  a made-up pack (translation-export -made-up) and the
#            English as a pack played: the level of the play step with the
#            HUD's labels shown, its screen the game's own with the English
#            and another with the made-up text (play translation)
# A command that fails fails the step. What each prints (paths and timings
# taken out) is checksummed, with a summary line, into a record:
# tests/engines/unreal/data/gamedata/<release>/<step>.txt. The step passes
# when its record is the same as the committed one. Records so far, made on
# Linux: en (the English Windows release); make others with
# RELUVA_GAMEDATA_UPDATE=1, and check them
# (docs/engines/unreal/games/ds9fallen/TESTING.md).
#
# Environment: RELUVA_DS9FALLEN, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the one holding System, Maps and Textures")

# What the game is: the record's folder is named after it.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "unreal/ds9fallen: ([^\n]*)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "The Fallen isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
if(release MATCHES "\\(en, windows\\)")
    set(slug "en")
else()
    set(slug "unknown-release")
endif()

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP STREQUAL "packages")
    record_run(packages "textures +[0-9]+ decoded" unreal check "${game_dir}")
elseif(STEP STREQUAL "points")
    record_run(points "attachment points against" unreal points "${game_dir}")
elseif(STEP STREQUAL "scripts")
    set(dir "${OUTPUT}/scripts/classes")
    file(REMOVE_RECURSE "${dir}")
    record_run(scripts "classes written" unreal script "${game_dir}" -all "${dir}")
    # Every class's text, in name order, as one checksum.
    file(GLOB_RECURSE files RELATIVE "${dir}" "${dir}/*")
    list(SORT files)
    set(all "")
    foreach(f IN LISTS files)
        file(SHA256 "${dir}/${f}" sum)
        string(APPEND all "${f} ${sum}\n")
    endforeach()
    string(SHA256 sum "${all}")
    string(SUBSTRING "${sum}" 0 16 sum)
    list(LENGTH files count)
    string(APPEND record "classes' text: ${sum} | ${count} files\n")
elseif(STEP STREQUAL "levels")
    record_run(levels "maps ran" unreal run "${game_dir}" -all 20)
elseif(STEP STREQUAL "play")
    # Its saves and settings in the build, not the game's folder.
    set(dir "${OUTPUT}/play/files")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    record_run(saved "where: weapon" unreal play "${game_dir}" M04_KiraL1 saves "${dir}" config "${dir}"
        play wait 6 press 2 wait 2 where savegame QuickSave travel "?load=QuickSave.dsa" wait 2 where)
    record_run(settings "prop DS9" unreal play "${game_dir}" M04_KiraL1 config "${dir}"
        play wait 1 console "set Engine.PlayerPawn MouseSensitivity 5" travel M01_SiskoL1A wait 1
        prop DS9_SiskoEVA0 MouseSensitivity)
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
    set(pack "${OUTPUT}/${STEP}/pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        file(GLOB tables RELATIVE "${pack}" "${pack}/*.tsv")
        list(SORT tables)
        foreach(name IN LISTS tables)
            file(SHA256 "${pack}/${name}" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            string(APPEND record "${name}: ${sum}\n")
        endforeach()
        record_run(again "translation:" translation-export "${game_dir}" "${pack}")
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    endif()
    # The English as its translation: each line's translation cell its
    # English, in a copy of the pack.
    file(GLOB tables RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS tables)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    # The check's counts: a made-up pack has letters Windows-1252 hasn't
    # got, and its spoken lines begin with '[', by design, so its exit
    # isn't the step's.
    if(STEP STREQUAL "translation")
        set(checked "${pack}-english")
    else()
        set(checked "${pack}")
    endif()
    execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${checked}"
        OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
    if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
        message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
    endif()
    string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
    foreach(line IN LISTS counts)
        string(STRIP "${line}" line)
        string(APPEND record "check: ${line}\n")
    endforeach()
    if(STEP STREQUAL "translation-play")
        # The rifle drawn, its label and the medical kit's on the HUD; the
        # info lines (their timings) hidden.
        set(screens "")
        foreach(run game made-up english)
            set(shot "${OUTPUT}/${STEP}/${run}.ppm")
            if(run STREQUAL "game")
                set(over "")
            elseif(run STREQUAL "made-up")
                set(over translation "${pack}")
            else()
                set(over translation "${pack}-english")
            endif()
            run_tool(out unreal play "${game_dir}" M04_KiraL1 ${over} play press i wait 6 press 2 wait 3
                shot "${shot}")
            string(REGEX MATCH "translated: [0-9]+ files" translated "${out}")
            file(SHA256 "${shot}" shown)
            string(SUBSTRING "${shown}" 0 16 shown)
            list(APPEND screens "${shown}")
            string(APPEND record "${run}: ${translated} screen ${shown}\n")
        endforeach()
        list(GET screens 0 game)
        list(GET screens 1 made)
        list(GET screens 2 english)
        if(game STREQUAL made)
            message(FATAL_ERROR "The made-up translation showed the game's own screen")
        endif()
        if(NOT game STREQUAL english)
            message(FATAL_ERROR "The English as its translation showed another screen: ${english}, not ${game}")
        endif()
    endif()
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" unreal content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "bindings")
    record_run(bindings "defaults:" unreal bindings "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
