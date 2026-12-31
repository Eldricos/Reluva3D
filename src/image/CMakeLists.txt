# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_image: decoding pictures (TGA, JPEG, PNG through stb_image) and
# Windows bitmaps, icons and metafiles, and old documents (Windows Write's,
# Help's and Viewer's) as web pages.
add_library(reluva_image STATIC
    bmp.cpp
    help_html.cpp
    html.cpp
    icon.cpp
    image.cpp
    metafile.cpp
    tiff.cpp
    write_html.cpp)
target_link_libraries(reluva_image PUBLIC reluva_common reluva_graphics PRIVATE reluva_warnings)
# stb_image (third_party/, see its README) as a system include.
target_include_directories(reluva_image SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/stb)
