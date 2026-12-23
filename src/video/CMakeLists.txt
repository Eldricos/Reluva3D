# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_video: movie decoders (Bink, Smacker, SMUSH, Cinepak, Microsoft
# Video 1, Microsoft RLE, Indeo 5, AVI, QuickTime, 4X, MDEC, and MPEG-1's intra coding tables) and the
# movie player engines show them with.
add_library(reluva_video STATIC
    avi.cpp
    bink.cpp
    bink_tables.cpp
    cinepak.cpp
    dib_video.cpp
    flic.cpp
    fourxm.cpp
    frame_decoder.cpp
    indeo5.cpp
    indeo5_tables.cpp
    mdec.cpp
    mov.cpp
    movie.cpp
    mpeg1.cpp
    msvideo1.cpp
    smacker.cpp
    smush.cpp)
target_link_libraries(reluva_video PUBLIC reluva_common reluva_audio reluva_graphics PRIVATE reluva_warnings)
