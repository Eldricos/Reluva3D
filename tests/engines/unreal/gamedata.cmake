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
#   play-files the files fair play checks, and the release they are
#            (play-files)
#   progress what achievements are judged by as it changes, and those
#            earned (play): the training, parts of each story and its end;
#            a level saved, started again, loaded, saved over and loaded
#   fair     the game's cheats and settings that change its rules, which do
#            nothing in a fair session, beside one that isn't
#   bindings DefUser.ini's bindings for each gameplay action beside the
#            launcher's defaults (bindings)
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

# `unreal play` from the map named, in an empty folder for its saves and
# settings; what the achievements are judged by, properties and places
# recorded. The settings are "settings", if set.
function(record_play name first)
    set(dir "${OUTPUT}/${STEP}/${name}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}/saves" "${dir}/config")
    if(DEFINED settings)
        file(WRITE "${dir}/config/User.ini" "${settings}")
    endif()
    run_tool(log unreal play "${game_dir}" ${first} saves "${dir}/saves" config "${dir}/config" ${ARGN})
    file(REMOVE_RECURSE "${dir}")
    file(WRITE "${OUTPUT}/${STEP}/${name}.txt" "${log}")
    string(REPLACE ";" "," log "${log}")
    string(REGEX MATCHALL "(\\[progress\\] |travel: |where: |prop |call |savegame: )[^\n]*" lines "${log}")
    foreach(line IN LISTS lines)
        if(NOT line MATCHES "^(prop|call|travel|savegame|where) *done")
            set(record "${record}${name}: ${line}\n")
        endif()
    endforeach()
    set(record "${record}" PARENT_SCOPE)
endfunction()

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
elseif(STEP STREQUAL "play-files")
    record_run(play-files "release: " unreal play-files "${game_dir}")
elseif(STEP STREQUAL "progress")
    record_play(training TrainingRoom progress travel TrainingRoom wait 1 travel CM_Spacestation/Intro wait 0.5)
    record_play(sisko M05_SiskoL2 progress travel M05_SiskoL2 wait 1
        call DS9_Beacon1 Trigger call DS9_Beacon2 Trigger call DS9_Beacon3 Trigger
        travel M06_SiskoL1B wait 1 call DS9_ObjectivesTrigger14 Trigger
        travel CM06_SW_Capture.dsm/CM06_A_Sisko01 wait 0.5)
    record_play(kira M11_KiraL1 progress travel M11_KiraL1 wait 1 travel GCM11End_WraithOBK/GCM11_K_Start wait 0.5
        travel DS9_Promenade/CMEnd_A_Kira01 wait 0.5)
    record_play(worf M10_WorfL2 progress travel M10_WorfL2 wait 1 call DS9_ObjectivesTrigger0 Trigger
        call DS9_ObjectivesTrigger1 Trigger call DS9_ObjectivesTrigger2 Trigger wait 0.2
        travel CM10_SWK_L3/CM10_D_Worf01 wait 0.5 travel CM_GlobalSpace/CM10_E_Worf01 wait 0.5)
    record_play(back M04_KiraL1 progress travel M04_KiraL1 wait 6 savegame QuickSave travel "?RESTART" wait 1
        travel "?load=QuickSave.dsa" wait 1 savegame QuickSave travel "?load=QuickSave.dsa" wait 1 press f8 wait 2)
elseif(STEP STREQUAL "fair")
    # Settings that slow the game, aim for the player and give keys cheats:
    # J moves the player, K hides them, L is AltFire, which raises the dead.
    set(settings "[Engine.Input]\nJ=JumpPos 623 22 300\nK=Button bHidden\nL=AltFire\n")
    string(APPEND settings "[Engine.PlayerPawn]\nMyAutoAim=500\n[Engine.GameInfo]\nGameSpeed=0.5\n")
    foreach(kind progress fair)
        record_play(${kind} M04_KiraL1 ${kind} travel M04_KiraL1 wait 6 prop LevelInfo0 TimeDilation
            prop player MyAutoAim press j wait 0.2 where down k prop player bHidden up k
            console "set DS9.DS9_FederationPhaserRifleAmmo AmmoAmount 999"
            console "set Engine.PlayerPawn GroundSpeed 999" prop player GroundSpeed
            console "set Input G Jump" press g wait 0.2 where press f8 wait 2
            travel M04_KiraL1 wait 6 call player Suicide wait 3 press l wait 1 prop player Health)
    endforeach()
elseif(STEP STREQUAL "bindings")
    record_run(bindings "defaults:" unreal bindings "${game_dir}")
else()
    message(FATAL_ERROR "No step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
