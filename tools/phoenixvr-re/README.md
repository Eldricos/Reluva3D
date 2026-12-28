# Phoenix VR reverse-engineering tools

The working tools used to find out how The Mystery of the Mummy's files
are decoded, kept so the findings in
[docs/engines/phoenixvr/](../../docs/engines/phoenixvr/) and
[docs/common/video/fourxm.md](../../docs/common/video/fourxm.md) can be
checked again. How they were used:
[REVERSE_ENGINEERING.md](../../docs/engines/phoenixvr/games/shmummy/REVERSE_ENGINEERING.md).

They are research scripts, not part of Reluva: not built by CMake, not
tested. They run `game.exe`'s own code from a copy of the game you own;
nothing of the game is in this folder, and nothing they write belongs in
the repository.

## Setting up

- Python 3 with `unicorn` (`pip install unicorn`).
- `SHMUMMY_GAME`: the installed game's folder, `game.exe` in it.
- Run the Python with `-I`, from the repository's root after a build.

## The tools

| Tool | What it does |
|---|---|
| `emu/game.py` | `game.exe` loaded into Unicorn, `malloc` and `free` stood in for; the others build on it. |
| `emu/video.py <movie> <out.raw>` | Every frame of a movie as the game's own decoders show it, 5-6-5 pixels one after another. The predicted frames' code is copied from its data and patched as the game does at load, its move table made by the game's own x87 code. |
| `emu/sound.py <movie> <out.pcm>` | A movie's sound through the game's ADPCM code. |
| `emu/transform.py <64 numbers>` | One block through the intra frames' transform. |
| `compare.sh [work folder]` | Every movie, decoded by the game's code and by `reluva-tool phoenixvr 4xm-decode` and `4xm-sound`, compared. |
