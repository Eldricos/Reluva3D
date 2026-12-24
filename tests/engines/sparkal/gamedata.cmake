# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# Streets of SimCity's engine test with the game's own files: one step each
# time ctest runs this script (cmake -P), as registered by
# reluva_add_gamedata_test in src/engines/sparkal/CMakeLists.txt. See
# docs/DEVELOPMENT.md (Engine tests) and
# docs/engines/sparkal/games/streets/TESTING.md.
#
# The game's folder comes from RELUVA_STREETS: a folder Reluva imported the
# game into, the CD's data beside the program. Without the variable or a
# launcher entry the step is skipped.
#
# Each step runs reluva-tool on the game:
#   release    what the game is (detect), its files with their sizes
#              (sparkal files), and Verify Game Files (sparkal verify)
#   cities     every city read (sparkal city)
#   models     each model file read (sparkal models)
#   textures   each texture file's pictures, written as PNGs in the models'
#              palette, as a checksum (sparkal textures)
#   fonts      each bitmap font read (sparkal font)
#   tiles      SCURK's tiles, written as PNGs in WinSCURK's palette
#              (sparkal tiles)
#   scenarios  every scenario and car read (sparkal miff)
#   start      the program run through its intro, Esc, to the main menu:
#              the files it opens (sparkal host -files)
#   drive      the same into Player's Choice with Arena.sc2, the garage and
#              a drive, held for 2 seconds near its end as by the launcher's
#              pause (-hold)
#   career     the same into New Game, a career, its garage and a drive,
#              then Leave City: the files opened, and the career written
#   glide      the drive of `drive` with the 3dfx renderer (-glide)
#   opengl     the drive of `drive` with the OpenGL renderer (-opengl)
#   controls   Fire Active Weapon's key set to F as sync sets it (sparkal
#              keys), then Q added on the game's Controls page: the keys
#              the game wrote, as sync reads them
# The game runs on the machine's clock, so the host steps record the files
# it opens only up to a point it reaches on any machine fast enough to play
# it, and the input comes at set seconds.
#
# A command that fails fails the step. The records, in
# tests/engines/sparkal/data/gamedata/<release>/<step>.txt, hold only
# counts, names of the game's files and checksums. Records so far:
# english-1.0 (the English CD imported, made on Linux).
#
# Environment: RELUVA_STREETS, the game's folder; and those of the shared
# helpers (cmake/ReluvaGamedata.cmake): RELUVA_GAMEDATA_UPDATE=1,
# RELUVA_GAMEDATA_RECORDS.

include("${HELPERS}")
gamedata_begin("a folder Reluva imported the game into")

# What the game is: the record's folder is named after the release.
run_tool(detected detect "${game_dir}")
string(REGEX MATCH "sparkal/streets: Streets of SimCity \\(([^)]*)\\)" found "${detected}")
if(NOT found)
    message(FATAL_ERROR "Streets of SimCity isn't found in ${game_dir}:\n${detected}")
endif()
set(release "${CMAKE_MATCH_1}")
string(TOLOWER "${release}" slug)
string(REGEX REPLACE "[ ,]+" "-" slug "${slug}")

# The files in `dir` matching `pattern`, in any case, sorted.
function(game_files var dir pattern)
    file(GLOB found LIST_DIRECTORIES false "${game_dir}/${dir}/*")
    set(kept "")
    foreach(path IN LISTS found)
        get_filename_component(name "${path}" NAME)
        string(TOLOWER "${name}" lower)
        if(lower MATCHES "${pattern}")
            list(APPEND kept "${path}")
        endif()
    endforeach()
    list(SORT kept)
    set(${var} "${kept}" PARENT_SCOPE)
endfunction()

# One checksum, as <name>, of the PNGs a command wrote into `folder`, by
# name, with how many there were.
function(record_pictures name folder)
    file(GLOB pictures "${folder}/*.png")
    list(SORT pictures)
    set(sums "")
    foreach(path IN LISTS pictures)
        get_filename_component(file "${path}" NAME)
        file(SHA256 "${path}" sum)
        string(APPEND sums "${file} ${sum}\n")
    endforeach()
    list(LENGTH pictures count)
    string(SHA256 sum "${sums}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}${name}: ${sum} | pictures: ${count}\n" PARENT_SCOPE)
endfunction()

# Several runs of one command, one for each file, as one checksum <name>.
function(record_each name)
    set(all "")
    set(count 0)
    foreach(path IN LISTS ARGN)
        run_tool(out ${command} "${path}")
        string(APPEND all "${out}")
        math(EXPR count "${count} + 1")
    endforeach()
    set(dir "${OUTPUT}/${STEP}")
    file(MAKE_DIRECTORY "${dir}")
    if(EXISTS "${dir}/${name}.txt")
        file(RENAME "${dir}/${name}.txt" "${dir}/${name}.previous.txt")
    endif()
    file(WRITE "${dir}/${name}.txt" "${all}")
    string(SHA256 sum "${all}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}${name}: ${sum} | files: ${count}\n" PARENT_SCOPE)
endfunction()

# The program run for `seconds` with the tool's other arguments, from a new
# save folder: the files it opens, each once in the order first opened (as
# some are opened again each frame, so as often as the machine draws), up
# to the first named `until`, as <name>. The save folder is left in host_save, the whole output in
# OUTPUT/<step>/<name>.txt.
function(record_host name seconds until)
    set(out "${OUTPUT}/${STEP}")
    file(REMOVE_RECURSE "${out}/save")
    file(MAKE_DIRECTORY "${out}/save")
    # The drive goes by the local clock, the night's sky and windows from 18
    # to 6 (0x44c570), so in a zone where it is near noon: the same files
    # opened at any hour. POSIX's TZ counts hours west of UTC.
    string(TIMESTAMP hour "%H" UTC)
    math(EXPR east "12 - ${hour}")
    if(east LESS 0)
        math(EXPR west "0 - ${east}")
        set(ENV{TZ} "DAY+${west}")
    else()
        set(ENV{TZ} "DAY-${east}")
    endif()
    run_tool(log sparkal host "${game_dir}" -seconds ${seconds} -files -save "${out}/save" ${ARGN})
    if(EXISTS "${out}/${name}.txt")
        file(RENAME "${out}/${name}.txt" "${out}/${name}.previous.txt")
    endif()
    file(WRITE "${out}/${name}.txt" "${log}")
    string(REPLACE ";" "," flat "${log}")
    string(REGEX MATCHALL "\n\\[file\\] [^\n]*" lines "\n${flat}")
    string(REGEX REPLACE "([][.+*?()^$\\|])" "\\\\\\1" escaped "${until}")
    set(seen "")
    set(reached FALSE)
    foreach(line IN LISTS lines)
        string(STRIP "${line}" line)
        list(FIND seen "${line}" at)
        if(at EQUAL -1)
            list(APPEND seen "${line}")
        endif()
        if(line MATCHES "[\\/]${escaped}$")
            set(reached TRUE)
            break()
        endif()
    endforeach()
    list(LENGTH seen files)
    list(JOIN seen "\n" kept)
    if(NOT reached)
        message(FATAL_ERROR "The game didn't open ${until} in ${seconds} seconds: too slow, or it went "
                            "another way. Its output is in ${out}/${name}.txt.")
    endif()
    string(SHA256 sum "${kept}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}${name}: ${sum} | ${files} files opened, to ${until}\n" PARENT_SCOPE)
    set(host_save "${out}/save" PARENT_SCOPE)
    set(host_log "${log}" PARENT_SCOPE)
endfunction()

# Into Player's Choice with Arena.sc2 at Normal, through the garage into a
# drive; at these seconds the game waits for each.
set(choice "4:esc,7:move:300:176,8:click:300:176,16:move:360:390,17:click:367:391,20:enter,32:move:565:430,33:click:570:433")
# New Game as "joe", the first career, its garage and a drive, then Leave
# City from Esc's panel, and Yes.
set(career "4:esc,7:enter,9:j,9.3:o,9.6:e,10.5:enter,16:enter,25:enter,44:move:565:430,45:click:570:433,60:esc,63:move:225:272,64:click:225:272,67:move:310:332,68:click:310:332")
# The drive loaded: its dashboard's gauges' font is the last of it.
set(driving "moneygge.def")

if(STEP STREQUAL "release")
    set(record "${record}release: ${release}\n")
    record_run(files "" sparkal files "${game_dir}")
    record_run(verify "all there and whole" sparkal verify "${game_dir}")
elseif(STEP STREQUAL "cities")
    record_run(cities "cities, " sparkal city "${game_dir}/cities")
elseif(STEP STREQUAL "models")
    game_files(models geo "\\.max$")
    foreach(path IN LISTS models)
        get_filename_component(file "${path}" NAME)
        record_run("${file}" "faces by type" sparkal models "${path}")
    endforeach()
elseif(STEP STREQUAL "textures")
    game_files(palette geo "^sim3d1\\.max$")
    foreach(file IN ITEMS SIM3D.BMP SKY.BMP SKYDARK.BMP TILED1.BMP PANELS.BMP)
        string(TOLOWER "${file}" lower)
        string(REPLACE "." "\\." lower "${lower}")
        game_files(path bmp "^${lower}$")
        if(path STREQUAL "")
            message(FATAL_ERROR "bmp/${file} isn't in ${game_dir}")
        endif()
        set(folder "${OUTPUT}/${STEP}/${file}")
        file(REMOVE_RECURSE "${folder}")
        file(MAKE_DIRECTORY "${folder}")
        record_run("${file}" "pictures" sparkal textures "${path}" "${palette}" "${folder}")
        record_pictures("${file}.png" "${folder}")
    endforeach()
elseif(STEP STREQUAL "fonts")
    game_files(fonts fonts "\\.def$")
    set(command sparkal font)
    record_each(fonts ${fonts})
elseif(STEP STREQUAL "tiles")
    game_files(tiles "" "^tiles\\.db$")
    game_files(scurk "" "^winscurk\\.exe$")
    set(folder "${OUTPUT}/${STEP}/tiles")
    file(REMOVE_RECURSE "${folder}")
    file(MAKE_DIRECTORY "${folder}")
    record_run(tiles "tiles: " sparkal tiles "${tiles}" "${scurk}" "${folder}")
    record_pictures(tiles.png "${folder}")
elseif(STEP STREQUAL "scenarios")
    file(GLOB_RECURSE scenarios LIST_DIRECTORIES false "${game_dir}/scenarios/*")
    list(FILTER scenarios INCLUDE REGEX "\\.[sS][cC][nN]$")
    list(SORT scenarios)
    file(GLOB_RECURSE cars LIST_DIRECTORIES false "${game_dir}/games/*")
    list(FILTER cars INCLUDE REGEX "\\.[cC][aA][rR]$")
    list(SORT cars)
    set(command sparkal miff)
    record_each(scenarios ${scenarios})
    record_each(cars ${cars})
elseif(STEP STREQUAL "start")
    record_host(start 25 "dis097.wav  (not found)" -input "4:esc")
elseif(STEP STREQUAL "drive")
    record_host(drive 50 "${driving}" -choose Arena.sc2 -input "${choice}" -hold 40)
    # Held, as by the launcher's pause, the game shows nothing meanwhile.
    if(NOT host_log MATCHES "\\[hold\\] 40.0 s: held, 0 frames meanwhile")
        message(FATAL_ERROR "The drive didn't hold still for the pause")
    endif()
    set(record "${record}hold: held, no frames meanwhile\n")
elseif(STEP STREQUAL "career")
    record_host(career 80 "${driving}" -input "${career}")
    # The career New Game wrote, and Leave City wrote again.
    file(GLOB written "${host_save}/games/careers/*")
    foreach(path IN LISTS written)
        get_filename_component(file "${path}" NAME)
        set(record "${record}written: games/careers/${file}\n")
    endforeach()
elseif(STEP STREQUAL "glide")
    record_host(glide 50 "${driving}" -glide -choose Arena.sc2 -input "${choice}")
    # Which of Glide's functions the drive called: their names, not how
    # often, which goes by the frames drawn.
    string(REGEX MATCHALL "\\[glide calls\\] [A-Za-z0-9_]+" called "${host_log}")
    list(TRANSFORM called REPLACE "^\\[glide calls\\] " "")
    list(REMOVE_DUPLICATES called)
    list(SORT called)
    list(LENGTH called count)
    list(JOIN called " " names)
    string(SHA256 sum "${names}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}glide.functions: ${sum} | ${count} called\n")
    if(NOT names MATCHES "(^| )grSstWinOpen( |$)")
        message(FATAL_ERROR "The drive didn't open Glide's screen")
    endif()
elseif(STEP STREQUAL "opengl")
    record_host(opengl 50 "${driving}" -opengl -choose Arena.sc2 -input "${choice}")
    # Which of OpenGL's functions the drive called, as for glide.
    string(REGEX MATCHALL "\\[opengl calls\\] [A-Za-z0-9_]+" called "${host_log}")
    list(TRANSFORM called REPLACE "^\\[opengl calls\\] " "")
    list(REMOVE_DUPLICATES called)
    list(SORT called)
    list(LENGTH called count)
    list(JOIN called " " names)
    string(SHA256 sum "${names}")
    string(SUBSTRING "${sum}" 0 16 sum)
    set(record "${record}opengl.functions: ${sum} | ${count} called\n")
    if(NOT names MATCHES "(^| )SwapBuffers( |$)")
        message(FATAL_ERROR "The drive didn't show an OpenGL frame")
    endif()
elseif(STEP STREQUAL "controls")
    # Fire Active Weapon set to F as sync sets it; then in a drive's
    # settings panel, Controls, Q added to it (Fire is the one chosen as
    # the page opens) and OK: the game took F, and wrote what sync reads.
    set(save "${OUTPUT}/${STEP}/save")
    file(REMOVE_RECURSE "${save}")
    file(MAKE_DIRECTORY "${save}")
    run_tool(set sparkal keys "${save}" "${game_dir}" fire=key:F)
    set(page "${choice},40:esc,43:move:200:241,44:click:200:241,46:move:118:153,47:click:118:153")
    run_tool(log sparkal host "${game_dir}" -seconds 54 -save "${save}" -choose Arena.sc2
             -input "${page},49:move:410:411,50:click:410:411")
    record_run(keys "" sparkal keys "${save}" "${game_dir}")
    file(READ "${OUTPUT}/${STEP}/keys.txt" keys)
    if(NOT keys MATCHES "binding.keyboard.fire: key:F key:Q\n")
        message(FATAL_ERROR "The game's Controls page didn't keep F and add Q:\n${keys}")
    endif()
    set(record "${record}fire: key:F key:Q\n")
else()
    message(FATAL_ERROR "Unknown step: ${STEP}")
endif()

gamedata_end("${release}" "${slug}")
