# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Need for Speed III's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/nfs/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/nfs/games/nfs3/TESTING.md.
#
# The game's install comes from the environment variable named by GAME_ENV
# (RELUVA_NFS3), with a copy of its CD's files in a folder beside it (as the
# engine finds it: the one holding nfs3.exe and the music, any name, NFS3-CD
# say). Without the variable the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release    what the game is (detect)
#   survey     the game's files in the install and on the CD (its data
#              folders, Patch, the top's programs and DLLs) by name, size and MD5,
#              as one checksum; and every file the engine reads, read and
#              counted (nfs survey)
#   formats    every archive, picture, string table, font, model, track,
#              collision file, sound, music section and movie frame
#              decoded, each kind as a checksum (nfs survey -hash)
#   host       the retail game run on an instruction clock (nfs host
#              -deterministic 50000 -nomovie), natively drawn, from its menus
#              into a Hometown race by clicks: its end state, its system
#              calls and the last frame written, as checksums
#   host_glide the same with the game's own Voodoo 2 renderer on the Glide
#              stand-in (-glide)
#   content    mod profiles over the install: the files seen with none, an
#              empty profile and a test mod, a car's archive rebuilt from
#              the mod's copy of a member the same as the install's, the
#              mod's patch to the program agreed to and applied as it
#              loads, its script run, a rival's files chosen against,
#              the game run with the mod reading the mod's files, the
#              rebuilt archive and the script's, its writes in the
#              profile's folder, safe mode seeing what no profile does,
#              the install, CD and mods unchanged (nfs content-check)
# A command that fails fails the step. The records, in
# tests/engines/nfs/data/gamedata/<release>/<step>.txt, hold only counts and
# checksums. The step passes when its record is the same as the committed
# one. Records so far: classics (the US "Need for Speed III Classics" CD's
# install, nfs3.exe file version 27, 2.0, made on Linux).
#
# Environment: RELUVA_NFS3, the install; and those of the shared helpers
# (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("the game's install, its CD's files in a folder beside it")

# The CD's files: beside the install, as the engine looks for them.
find_cd_beside(cd_dir "${game_dir}" "nfs3.exe" "GameData/Audio/pc" ".mus")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "nfs/nfs3: Need for Speed III: Hot Pursuit \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Need for Speed III isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REPLACE " " "-" slug "${slug}")

# The hosted game into a Hometown race: clicks through the menus to a
# Single Race, at given times on the game's clock (instructions / 50000).
function(record_host name)
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save" "${out}/frames")
    file(MAKE_DIRECTORY "${out}/save" "${out}/frames")
    # The run ends at the instruction limit, which the tool reports as a
    # failure (1); anything else fails the step.
    execute_process(COMMAND "${TOOL}" nfs host "${game_dir}" -args "nfs3.exe -nomovie" -save "${out}/save"
                    -deterministic 50000 -limit 3500000000 -frames "${out}/frames" -framesfrom 1500 -every 100
                    -keys "16000:click,24000:click,32000:move0/240,36000:click" ${ARGN}
                    OUTPUT_VARIABLE log ERROR_VARIABLE log RESULT_VARIABLE rc TIMEOUT 1800)
    string(REPLACE "${game_dir}" "<game>" log "${log}")
    string(REPLACE "${OUTPUT}" "<output>" log "${log}")
    if(NOT (rc EQUAL 0 OR (rc EQUAL 1 AND log MATCHES "stopped: instruction limit reached")))
        message(FATAL_ERROR "reluva-tool nfs host ${ARGN} failed (${rc}):\n${log}")
    endif()
    file(WRITE "${out}/${name}.txt" "${log}")
    # What doesn't change from run to run: not the time it took, nor the
    # idle time, which is the host's own.
    string(REPLACE ";" "," flat "${log}")
    string(REGEX MATCHALL "(state|stopped|THRASH[^\n]*frames|system calls|  calls)[^\n]*" kept "${flat}")
    list(JOIN kept "\n" kept)
    string(SHA256 sum "${kept}")
    string(SUBSTRING "${sum}" 0 16 sum)
    string(REGEX MATCH "state: [0-9a-f]+ after [0-9]+ instructions" state "${log}")
    string(REGEX MATCH "[0-9]+ frames, [0-9]+ textures" frames "${log}")
    set(record "${record}${name}: ${sum} | ${state}, ${frames}\n")
    # The last frame written (in the race), then the frames go.
    file(GLOB written "${out}/frames/*.tga")
    list(SORT written)
    if(NOT written)
        message(FATAL_ERROR "nfs host wrote no frames into ${out}/frames")
    endif()
    list(GET written -1 last)
    get_filename_component(leaf "${last}" NAME_WE)
    file(SHA256 "${last}" frame)
    string(SUBSTRING "${frame}" 0 16 frame)
    set(record "${record}${name}.frame: ${frame} | ${leaf}\n")
    file(REMOVE_RECURSE "${out}/frames" "${out}/save")
    set(record "${record}" PARENT_SCOPE)
endfunction()

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    if(NOT cd_dir)
        set(record "${record}cd: none beside the install\n")
    else()
        set(record "${record}cd: beside the install\n")
    endif()
elseif(STEP STREQUAL "survey")
    # Every file by its path, size and MD5, as one checksum.
    set(listing "")
    set(count 0)
    foreach(root IN ITEMS "${game_dir}" "${cd_dir}")
        if(root STREQUAL "")
            continue()
        endif()
        file(GLOB_RECURSE files LIST_DIRECTORIES false "${root}/*")
        list(SORT files)
        foreach(f IN LISTS files)
            file(RELATIVE_PATH rel "${root}" "${f}")
            # The game's own files: its data folders, the CD's Voodoo3
            # patch and the programs and DLLs at the top. Not the CD's
            # set-up extras (redist, ad, setup, eDocs...), which a copy may
            # leave out, nor files the game writes as it's played (replays,
            # ghosts).
            string(TOLOWER "${rel}" lower)
            if(NOT (lower MATCHES "^(gamedata|fedata|patch)/" OR lower MATCHES "^[^/]+\\.(exe|dll)$"))
                continue()
            endif()
            file(SIZE "${f}" size)
            file(MD5 "${f}" md5)
            string(APPEND listing "${rel} ${size} ${md5}\n")
            math(EXPR count "${count} + 1")
        endforeach()
    endforeach()
    # Left in the step's output folder, to compare with another copy's.
    file(MAKE_DIRECTORY "${OUTPUT}/${STEP}")
    file(WRITE "${OUTPUT}/${STEP}/files.txt" "${listing}")
    string(SHA256 sum "${listing}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}files: ${sum} | ${count} files\n")
    record_run(survey "music segments" nfs survey "${game_dir}" ${cd_dir})
elseif(STEP STREQUAL "formats")
    record_run(formats "movie frames" nfs survey "${game_dir}" ${cd_dir} -hash)
elseif(STEP STREQUAL "host")
    record_host(host -native)
elseif(STEP STREQUAL "host_glide")
    record_host(host_glide -glide)
elseif(STEP STREQUAL "translation")
    # The export, the export again (nothing changed), the English as its
    # own translation through the check, and the main menu as the game
    # draws it, with a made-up pack and with the English as a pack.
    set(pack "${OUTPUT}/${STEP}-pack")
    set(made "${OUTPUT}/${STEP}-made-up")
    file(REMOVE_RECURSE "${pack}" "${pack}-english" "${made}")
    record_run(export "translation:" translation-export "${game_dir}" "${pack}" -language fr)
    file(GLOB tables RELATIVE "${pack}" "${pack}/*.tsv")
    list(SORT tables)
    foreach(name IN LISTS tables)
        record_file("${name}" "${pack}/${name}")
    endforeach()
    record_run(again "translation:" translation-export "${game_dir}" "${pack}")
    file(GLOB files RELATIVE "${pack}" "${pack}/*")
    foreach(name IN LISTS files)
        file(READ "${pack}/${name}" table)
        if(name MATCHES "\\.tsv$")
            string(REGEX REPLACE "\n([^\t\n]*\t[^\t\n]*\t[^\t\n]*\t([^\t\n]*))\t[^\n]*" "\n\\1\t\\2"
                table "${table}")
        endif()
        file(WRITE "${pack}-english/${name}" "${table}")
    endforeach()
    record_run(check "translation check:" translation-check "${game_dir}" "${pack}-english")
    record_run(made_up "translation:" translation-export "${game_dir}" "${made}" -language qps -made-up)
    # (The made-up pack has letters Windows-1252 lacks, by design: the
    # check's counts, not its exit.)
    execute_process(COMMAND "${TOOL}" translation-check "${game_dir}" "${made}"
        OUTPUT_VARIABLE out ERROR_VARIABLE out RESULT_VARIABLE rc TIMEOUT 1800)
    if(NOT rc EQUAL 0 AND NOT rc EQUAL 1)
        message(FATAL_ERROR "reluva-tool translation-check failed (${rc}):\n${out}")
    endif()
    string(REGEX MATCHALL "(^|\n)[a-z][^\n]*: [0-9]+[^\n]*" counts "${out}")
    foreach(line IN LISTS counts)
        string(STRIP "${line}" line)
        set(record "${record}made up check: ${line}\n")
    endforeach()
    # The main menu: frame 1536, past the clicks through the intro.
    foreach(run game made_up english)
        if(run STREQUAL "game")
            set(using "")
        elseif(run STREQUAL "made_up")
            set(using -translation "${made}")
        else()
            set(using -translation "${pack}-english")
        endif()
        set(out "${OUTPUT}/${STEP}/${run}")
        file(REMOVE_RECURSE "${out}")
        file(MAKE_DIRECTORY "${out}/save" "${out}/frames")
        execute_process(COMMAND "${TOOL}" nfs host "${game_dir}" -args "nfs3.exe -nomovie" -save "${out}/save"
                        -deterministic 50000 -limit 1800000000 -frames "${out}/frames" -framesfrom 1536
                        -every 1536 -keys "16000:click,24000:click" -native ${using}
                        OUTPUT_VARIABLE log ERROR_VARIABLE log RESULT_VARIABLE rc TIMEOUT 1800)
        if(NOT (rc EQUAL 0 OR (rc EQUAL 1 AND log MATCHES "stopped: instruction limit reached")))
            message(FATAL_ERROR "reluva-tool nfs host ${using} failed (${rc}):\n${log}")
        endif()
        file(WRITE "${out}/host.txt" "${log}")
        if(NOT EXISTS "${out}/frames/frame01536.tga")
            message(FATAL_ERROR "nfs host drew no main menu into ${out}/frames:\n${log}")
        endif()
        file(SHA256 "${out}/frames/frame01536.tga" ${run}_menu)
        if(run STREQUAL "made_up")
            string(REGEX MATCHALL "[^\n]*(fonts written|titles' alphabet)[^\n]*" told "${log}")
            foreach(line IN LISTS told)
                string(STRIP "${line}" line)
                set(record "${record}made up: ${line}\n")
            endforeach()
        endif()
    endforeach()
    if(game_menu STREQUAL made_up_menu)
        message(FATAL_ERROR "The made-up pack left the main menu as the game draws it")
    endif()
    if(NOT game_menu STREQUAL english_menu)
        message(FATAL_ERROR "The English as a pack drew the main menu otherwise than the game")
    endif()
    string(SUBSTRING "${made_up_menu}" 0 16 sum)
    set(record "${record}made up main menu: ${sum}\n")
    file(REMOVE_RECURSE "${pack}" "${pack}-english" "${made}" "${OUTPUT}/${STEP}/game/save"
         "${OUTPUT}/${STEP}/made_up/save" "${OUTPUT}/${STEP}/english/save")
elseif(STEP STREQUAL "content")
    record_run(content "content check:" nfs content-check "${game_dir}" "${OUTPUT}/content-scratch")
else()
    message(FATAL_ERROR "Unknown step ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
