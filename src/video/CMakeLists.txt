# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_video: movie decoders (Bink, Smacker, SMUSH, Cinepak, Microsoft
# Video 1, Microsoft RLE, Indeo 5, AVI, QuickTime, 4X, Interplay MVE, MDEC, and MPEG-1's intra coding tables) and the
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
    interplay_mve.cpp
    mdec.cpp
    mov.cpp
    movie.cpp
    mpeg1.cpp
    msvideo1.cpp
    pict.cpp
    qtrle.cpp
    quicktime.cpp
    quicktime_pictures.cpp
    rpza.cpp
    smacker.cpp
    smc.cpp
    smush.cpp
    svq1.cpp
    svq1_tables.cpp)
target_link_libraries(reluva_video PUBLIC reluva_common reluva_audio reluva_graphics reluva_image PRIVATE reluva_warnings)
