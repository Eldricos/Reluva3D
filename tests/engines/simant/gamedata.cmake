# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# SimAnt's engine test with the game's own files: it's played from the
# scripts in scripts/, and what's on its screen compared by checksum. See
# docs/engines/simant/TESTING.md.
include("${HELPERS}")
gamedata_begin("the one holding SIMANTW.EXE")

run_tool(detected detect "${game_dir}")
string(REGEX MATCH "simant/simant: ([^\n]*)\n" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "SimAnt wasn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")

# Plays <script> with the saves in <saves>; anything more is settings.
macro(play name script saves)
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}/${name}")
    record_run(${name} "ended" simant play "${game_dir}" "${saves}" "${CMAKE_CURRENT_LIST_DIR}/scripts/${script}.txt"
        --frames "${OUTPUT}/${STEP}/${name}" ${ARGN})
endmacro()

set(saves "${OUTPUT}/${STEP}/saves")
file(REMOVE_RECURSE "${saves}")

if(STEP STREQUAL "release")
    set(record "release: ${release}\n")
elseif(STEP MATCHES "^(quick|full|tutorial|experimental)$")
    play(${STEP} ${STEP} "${saves}")
elseif(STEP STREQUAL "controls")
    play(controls controls "${saves}" binding.window.map=key:V binding.ant.alarm=key:P)
elseif(STEP STREQUAL "help")
    play(help help "${saves}")
    play(controller help-controller "${saves}" binding.help.contents=pad:GamepadBack
        binding.help.pointer=pad:GamepadFaceLeft)
elseif(STEP STREQUAL "save")
    play(save save "${saves}")
    if(EXISTS "${game_dir}/ZQ.ANT" OR NOT EXISTS "${saves}/ZQ.ANT")
        message(FATAL_ERROR "The game wasn't saved in ${saves}, or was in the game's folder")
    endif()
elseif(STEP STREQUAL "quit")
    play(save save "${saves}")
    play(quit quit "${saves}")
elseif(STEP STREQUAL "content")
    # Mod profiles over the game's copy: the files its program finds with
    # none, an empty profile, a test mod (a copy of a data file, a patch to
    # SIMANTW.EXE and a script) and safe mode; a rival's file taken from
    # the release; the program run to its title; the folders unchanged.
    record_run(content "content check:" simant content-check "${game_dir}" "${OUTPUT}/content-scratch")
elseif(STEP STREQUAL "translation" OR STEP STREQUAL "translation-play")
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
        record_run(check "translation check:" translation-check "${game_dir}" "${pack}")
    else()
        record_run(export "made up:" translation-export "${game_dir}" "${pack}" -language qps -made-up)
    endif()
    # The English as its translation: each line's translation cell its English.
    file(GLOB tables RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS tables)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    if(STEP STREQUAL "translation")
        # Its counts: the help has a ½ the help's font hasn't, so its exit isn't the step's.
        execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${pack}-english"
            OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
        if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
            message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
        endif()
        string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+" counts "${out}")
        foreach(line IN LISTS counts)
            string(STRIP "${line}" line)
            set(record "${record}english check: ${line}\n")
        endforeach()
    else()
        # The tutorial's bubbles and menus, and the Save As dialog and the
        # program's message: with the made-up pack each differs from the
        # game's, and with the English the same.
        foreach(script tutorial save)
            foreach(run game made english)
                file(REMOVE_RECURSE "${saves}")
                set(with)
                if(run STREQUAL "made")
                    set(with "translation-pack=${pack}")
                elseif(run STREQUAL "english")
                    set(with "translation-pack=${pack}-english")
                endif()
                run_tool(out simant play "${game_dir}" "${saves}" "${CMAKE_CURRENT_LIST_DIR}/scripts/${script}.txt"
                    ${with})
                # Each shot's name and picture: its time is the tool's clock, which typed text moves on.
                string(REGEX MATCHALL "[0-9]+ [a-z-]+: [0-9a-f]+" ${run} "${out}")
                list(TRANSFORM ${run} REPLACE "^[0-9]+ " "")
                if(NOT out MATCHES "ended")
                    message(FATAL_ERROR "The ${script} script didn't end with the ${run} pack:\n${out}")
                endif()
            endforeach()
            if(NOT game STREQUAL english)
                message(FATAL_ERROR "The English as its translation didn't show as the game in ${script}")
            endif()
            list(LENGTH game shots)
            foreach(i RANGE 1 ${shots})
                math(EXPR at "${i} - 1")
                list(GET game ${at} shown)
                list(GET made ${at} translated)
                if(shown STREQUAL translated)
                    message(FATAL_ERROR "The made-up pack showed as the game in ${script}: ${shown}")
                endif()
                set(record "${record}${script} ${shown}, made up ${translated}\n")
            endforeach()
        endforeach()
        # A letter past ASCII typed in the pack's code page, into the Save As
        # box, where it shows; the program saves it as '_'.
        file(REMOVE_RECURSE "${saves}")
        run_tool(out simant play "${game_dir}" "${saves}" "${CMAKE_CURRENT_LIST_DIR}/scripts/save-typed.txt"
            "translation-pack=${pack}")
        string(REGEX MATCHALL "[0-9]+ [a-z-]+: [0-9a-f]+" typed "${out}")
        list(TRANSFORM typed REPLACE "^[0-9]+ " "")
        file(GLOB saved RELATIVE "${saves}" "${saves}/*.ANT")
        if(NOT saved STREQUAL "Z_Q.ANT")
            message(FATAL_ERROR "The typed name was saved as '${saved}', not Z_Q.ANT:\n${out}")
        endif()
        foreach(shot IN LISTS typed)
            set(record "${record}typed ${shot}\n")
        endforeach()
        set(record "${record}typed saved as ${saved}\n")
        # A Greek letter, which the program reads past its table with: kept, unless the patch is applied.
        set(greek "${OUTPUT}/${STEP}-greek")
        file(REMOVE_RECURSE "${greek}" "${saves}")
        record_run(greek "made up:" translation-export "${game_dir}" "${greek}" -language qps-grek -made-up)
        run_tool(out simant play "${game_dir}" "${saves}" "${CMAKE_CURRENT_LIST_DIR}/scripts/save-typed-greek.txt"
            "translation-pack=${greek}")
        file(GLOB saved RELATIVE "${saves}" "${saves}/*.ANT")
        if(NOT saved STREQUAL "Z_Q.ANT")
            message(FATAL_ERROR "The typed Greek name was saved as '${saved}', not Z_Q.ANT:\n${out}")
        endif()
        set(record "${record}typed in Greek saved as ${saved}\n")
    endif()
elseif(STEP STREQUAL "screen-size")
    play(800x600 screen-size "${saves}" screen_size=800x600)
    play(1024x768 screen-size "${saves}" screen_size=1024x768)
    play(help-800x600 help-screen-size "${saves}" screen_size=800x600)
endif()

gamedata_end("${release}" "1.34")
