# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva-tool's Strata commands that draw pictures (plan, sprites and tour),
# run on the demo as ctest runs this script (cmake -P), as registered in
# src/engines/strata/CMakeLists.txt: what each writes, the size of its
# pictures, and what each refuses. The tests binary doesn't hold the tool's
# commands, so they're run as the tool. render's arguments are read by
# readRenderArguments, which strata.unit.maps tests.
#
#   TOOL  reluva-tool
#   OUT   a folder in the build for what they write, emptied first

file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}")

# Runs `reluva-tool strata <args>`, wanting `want` as its exit code.
function(run want)
    execute_process(COMMAND "${TOOL}" strata ${ARGN} WORKING_DIRECTORY "${OUT}"
                    RESULT_VARIABLE got OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT got STREQUAL want)
        message(FATAL_ERROR "strata ${ARGN} ended with ${got}, not ${want}:\n${out}${err}")
    endif()
endfunction()

# The width and height of PNG `file`, from its header, into `w` and `h`.
function(png_size file w h)
    if(NOT EXISTS "${file}")
        message(FATAL_ERROR "${file} wasn't written")
    endif()
    file(READ "${file}" head LIMIT 24 HEX)
    string(SUBSTRING "${head}" 0 16 signature)
    if(NOT signature STREQUAL "89504e470d0a1a0a")
        message(FATAL_ERROR "${file} isn't a PNG")
    endif()
    string(SUBSTRING "${head}" 32 8 width)
    string(SUBSTRING "${head}" 40 8 height)
    math(EXPR width "0x${width}")
    math(EXPR height "0x${height}")
    set(${w} ${width} PARENT_SCOPE)
    set(${h} ${height} PARENT_SCOPE)
endfunction()

function(want what got expected)
    if(NOT got EQUAL expected)
        message(FATAL_ERROR "${what} is ${got}, not ${expected}")
    endif()
endfunction()

# plan: twice the pixels a unit makes a plan twice the size, but for its margin of 16 each side.
run(0 plan demo map02 plan.png)
png_size("${OUT}/plan.png" w h)
run(0 plan demo map02 plan-1.png 1)
png_size("${OUT}/plan-1.png" w1 h1)
math(EXPR wide "(${w} - 32) * 2 + 32")
math(EXPR tall "(${h} - 32) * 2 + 32")
want("plan-1.png's width" ${w1} ${wide})
want("plan-1.png's height" ${h1} ${tall})
run(1 plan demo nomap nomap.png)
run(2 plan demo map02)
foreach(scale 0 -1 17 1e9 nan 1x)
    run(2 plan demo map02 bad.png "${scale}")
endforeach()
# A scale in range that would make a picture too big for render.
run(2 plan demo map02 big.png 16)
if(EXISTS "${OUT}/bad.png" OR EXISTS "${OUT}/big.png" OR EXISTS "${OUT}/nomap.png")
    message(FATAL_ERROR "plan wrote a picture it refused")
endif()

# sprites: 12 cells of 128 across, each 140 tall with its name, at the scale asked.
run(0 sprites sprites.png 1)
png_size("${OUT}/sprites.png" w h)
want("sprites.png's width" ${w} 1536)
math(EXPR rest "${h} % 140")
want("sprites.png's height left over from whole rows" ${rest} 0)
run(0 sprites sprites-2.png)
png_size("${OUT}/sprites-2.png" w2 h2)
want("sprites-2.png's width" ${w2} 3072)
math(EXPR tall "${h} * 2")
want("sprites-2.png's height" ${h2} ${tall})
foreach(scale 0 6 1.5 x)
    run(2 sprites bad.png "${scale}")
endforeach()
run(2 sprites)

# tour: a new project played through its title, a map and the editor, 9 pictures at 1280 by 800.
run(0 new project)
run(0 tour project tour)
foreach(name 1-title 2-skill 3-start 4-walk 5-automap 6-menu 7-firing 8-editor 9-editor-3d)
    png_size("${OUT}/tour/${name}.png" w h)
    want("${name}.png's width" ${w} 1280)
    want("${name}.png's height" ${h} 800)
endforeach()
run(2 tour project)
