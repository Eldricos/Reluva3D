#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
#
# Every .4xm under the game's folder, decoded by game.exe's own code under
# Unicorn and by Reluva, frame by frame and sample by sample. Run from the
# repository's root after a build, with SHMUMMY_GAME set.
#
#     tools/phoenixvr-re/compare.sh [work folder]

work=${1:-.}
here=$(dirname "$0")
find "$SHMUMMY_GAME" -iname '*.4xm' | sort | while read -r movie; do
    python3 -I "$here/emu/video.py" "$movie" "$work/game.raw"
    build/reluva-tool phoenixvr 4xm-decode "$movie" "$work/reluva.raw"
    if cmp -s "$work/game.raw" "$work/reluva.raw"; then pictures=same; else pictures=DIFFERENT; fi
    sound=none
    if build/reluva-tool phoenixvr 4xm-sound "$movie" "$work/reluva.wav" 2>/dev/null; then
        python3 -I "$here/emu/sound.py" "$movie" "$work/game.pcm"
        tail -c +45 "$work/reluva.wav" | cmp -s - "$work/game.pcm" && sound=same || sound=DIFFERENT
    fi
    echo "$movie: pictures $pictures, sound $sound"
done
rm -f "$work/game.raw" "$work/reluva.raw" "$work/game.pcm" "$work/reluva.wav"
