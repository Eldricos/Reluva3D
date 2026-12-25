# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The Sith games' game-files tests' shared step: the game run in the
# emulator (sith host), for gamedata.cmake (Jedi Knight's) and
# gamedata_mots.cmake (Mysteries of the Sith's). Needs game_dir, OUTPUT,
# STEP and record, as the helpers (cmake/ReluvaGamedata.cmake) set them.

# The game run in the emulator from a new state, for `seconds`, with the
# tool's other arguments: the lines a run decides itself, up to the first
# file opened matching `until` ("" for all of them), kept as <name>. The
# tool's whole output is left in host_log.
function(record_host name seconds until)
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/write")
    file(MAKE_DIRECTORY "${out}/write")
    run_tool(log sith host "${game_dir}" -seconds ${seconds} -files -write "${out}/write" ${ARGN})
    file(REMOVE_RECURSE "${out}/write")
    if(EXISTS "${out}/${name}.txt")
        file(RENAME "${out}/${name}.txt" "${out}/${name}.previous.txt")
    endif()
    file(WRITE "${out}/${name}.txt" "${log}")
    # Not the seconds a level or cut scene came at, nor how far the
    # machine's speed took the run past `until`: what's said while it runs
    # comes before the files opened, so after the level or cut scene
    # `until` names neither the steps reached nor the debug output (cut
    # scenes say theirs), only the registry's writes, the settings saved
    # as the run is stopped.
    string(REPLACE ";" "," flat "${log}")
    string(REGEX REPLACE "\n[0-9]+\\.[0-9] s: " "\n" flat "\n${flat}")
    string(REGEX MATCHALL "(debug output|registry written|cut scene|level|opened)[^\n]*" lines "${flat}")
    set(kept "")
    set(steps "")
    set(files 0)
    set(past FALSE)
    foreach(line IN LISTS lines)
        if(line MATCHES "^opened: ")
            math(EXPR files "${files} + 1")
        elseif(past AND NOT line MATCHES "^registry written")
            continue()
        elseif(line MATCHES "^(cut scene|level) ")
            if(NOT until STREQUAL "" AND line MATCHES "${until}$")
                set(past TRUE)
            else()
                list(APPEND steps "${line}")
            endif()
        endif()
        string(APPEND kept "${line}\n")
        if(NOT until STREQUAL "" AND line MATCHES "^opened: .*${until}$")
            break()
        endif()
    endforeach()
    string(SHA256 sum "${kept}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}${name}: ${sum} | ${files} files opened\n")
    foreach(step IN LISTS steps)
        set(record "${record}${name}.reached: ${step}\n")
    endforeach()
    set(record "${record}" PARENT_SCOPE)
    set(host_log "${log}" PARENT_SCOPE)
endfunction()

# Widescreen (sith host -wide): the game into its first level in a mode
# `width` by 480 (854 for 16:9, 768 for 16:10, 1120 for 21:9), kept as
# <name> as record_host would, with what it was drawn by, whether the view
# was widened and the sizes of the frames shown: the menus' and cut
# scenes' 640 by 480, play's the mode's. Through Direct3D with -d3d among
# the arguments, else by the game's own renderer.
function(record_wide name width seconds until)
    record_host(${name} ${seconds} "${until}" -wide ${width} ${ARGN})
    string(REGEX MATCH "widescreen: [^\n]*" widened "${host_log}")
    string(REGEX MATCH "frame sizes: [^\n]*" sizes "${host_log}")
    set(record "${record}${widened}\n${sizes}\n" PARENT_SCOPE)
endfunction()

# The translation steps (translation, translation-play), the same for both
# games: the text exported for a pack and checked, and the game shown it
# (sith host -translation), the screen at `seconds` after the tool's other
# arguments, as a PNG, for the game's own text, a made-up pack's and the
# English as its translation. The made-up screen must differ from the
# game's; the English's must be the game's.
function(record_translation seconds)
    set(pack "${OUTPUT}/${STEP}-pack")
    file(REMOVE_RECURSE "${pack}" "${pack}-english")
    if(STEP STREQUAL "translation")
        record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
        file(GLOB tables RELATIVE "${pack}" "${pack}/*.tsv")
        list(SORT tables)
        foreach(name IN LISTS tables)
            file(SHA256 "${pack}/${name}" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            set(record "${record}${name}: ${sum}\n")
        endforeach()
        record_run(again "translation:" translation-export "${game_dir}" "${pack}")
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    endif()
    # The English as its translation: each line's translation cell its
    # English, in a copy of the pack.
    file(GLOB files RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS files)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    # The check's counts: a made-up pack has letters the fonts lack and
    # lines too long, by design, so its exit isn't the step's.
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
        set(record "${record}check: ${line}\n")
    endforeach()
    if(STEP STREQUAL "translation-play")
        set(screens "")
        foreach(run game made-up english)
            set(write "${OUTPUT}/${STEP}/write-${run}")
            file(REMOVE_RECURSE "${write}")
            file(MAKE_DIRECTORY "${write}")
            set(png "${OUTPUT}/${STEP}/${run}.png")
            file(REMOVE "${png}")
            if(run STREQUAL "game")
                set(using "")
            elseif(run STREQUAL "made-up")
                set(using -translation "${pack}")
            else()
                set(using -translation "${pack}-english")
            endif()
            run_tool(out sith host "${game_dir}" -seconds ${seconds} -write "${write}" -png "${png}" ${using}
                ${ARGN})
            file(REMOVE_RECURSE "${write}")
            if(NOT EXISTS "${png}")
                message(FATAL_ERROR "No screen from the ${run} run:\n${out}")
            endif()
            string(REGEX MATCH "translation: [^\n]*" told "${out}")
            if(told)
                set(record "${record}${run} ${told}\n")
            endif()
            file(SHA256 "${png}" sum)
            string(SUBSTRING "${sum}" 0 16 sum)
            list(APPEND screens "${sum}")
            set(record "${record}${run}: ${sum}\n")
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
    set(record "${record}" PARENT_SCOPE)
endfunction()
