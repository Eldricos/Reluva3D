# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# The tests of what has to be the same everywhere, the maths functions'
# (../maths.cpp) and random numbers' (../random.cpp), without SDL or the
# rest of Reluva, so CI can run it in a minute on every system and processor:
#
#   cmake -S tests/common/maths -B build-maths && cmake --build build-maths --config Release
#   ctest --test-dir build-maths -C Release

cmake_minimum_required(VERSION 3.24)
project(reluva-maths-test LANGUAGES C CXX)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# As the whole build does (the top CMakeLists.txt).
if(MSVC)
    add_compile_options(/utf-8)
else()
    add_compile_options(-ffp-contract=off)
endif()

get_filename_component(top "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
add_subdirectory("${top}/third_party/musl" musl)
add_executable(maths-test "${top}/tests/common/maths.cpp" "${top}/tests/common/random.cpp"
    "${top}/tests/support/main.cpp")
target_include_directories(maths-test PRIVATE "${top}" "${top}/src")
target_link_libraries(maths-test PRIVATE reluva_musl_maths)

enable_testing()
add_test(NAME maths COMMAND maths-test common.unit.maths)
add_test(NAME random COMMAND maths-test common.unit.random)
