# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_graphics: 2D drawing, palettes, fonts, cursors, and the 3D
# renderer interface (gfx3d.h) with the software one (soft3d/), GPU compute
# (gpu_compute.h), and the Glide stand-in's pipeline (glide/).
# The stand-ins for Windows' typefaces, built in (standard_fonts.h).
set(fonts ${PROJECT_SOURCE_DIR}/third_party/liberation)
set(embedded_fonts ${CMAKE_CURRENT_BINARY_DIR}/embedded_fonts.cpp)
add_custom_command(OUTPUT ${embedded_fonts}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${embedded_fonts} -DNAMESPACE=reluva::ttf::embedded
        "-DFILES=kSansRegular=${fonts}/LiberationSans-Regular.ttf,kSansBold=${fonts}/LiberationSans-Bold.ttf,kSerifRegular=${fonts}/LiberationSerif-Regular.ttf"
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    DEPENDS ${fonts}/LiberationSans-Regular.ttf ${fonts}/LiberationSans-Bold.ttf ${fonts}/LiberationSerif-Regular.ttf
        ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    VERBATIM)
set(embedded_japanese_font ${CMAKE_CURRENT_BINARY_DIR}/embedded_japanese_font.cpp)
add_custom_command(OUTPUT ${embedded_japanese_font}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${embedded_japanese_font} -DNAMESPACE=reluva::ttf::embedded
        "-DFILES=kGothicRegular=${RELUVA_JAPANESE_FONT}"
        -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    DEPENDS ${RELUVA_JAPANESE_FONT} ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    VERBATIM)
add_library(reluva_graphics STATIC
    ${embedded_fonts}
    ${embedded_japanese_font}
    area.cpp
    cursor.cpp
    draw.cpp
    font.cpp
    gfx3d.cpp
    gpu_compute.cpp
    halftone.cpp
    help_viewer.cpp
    palette.cpp
    shapes.cpp
    standard_fonts.cpp
    system_palette.cpp
    truetype.cpp
    truetype_hinting.cpp
    windows_font.cpp
    glide/antialias.cpp
    glide/glide2.cpp
    glide/glide3.cpp
    glide/glide_utils.cpp
    glide/gpu_renderer.cpp
    glide/pipeline.cpp
    glide/pixel.cpp
    glide/raster_setup.cpp
    glide/software_renderer.cpp
    glide/textures.cpp)
target_link_libraries(reluva_graphics PUBLIC reluva_common PRIVATE reluva_warnings)
# stb_truetype (third_party/, see its README) as a system include.
target_include_directories(reluva_graphics SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb)
