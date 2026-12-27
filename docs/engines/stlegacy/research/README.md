# Star Trek: Legacy: research notes

Working notes, kept as they were written: they don't follow the page
templates, and they may hold guesses since settled or corrected. What the
engine relies on is on its pages in `formats/` and `systems/`, each with
its source, as they're written.

These notes are a first look at the English PC retail release 1.0: the
DVD's image and a folder installed from it, which equals a fresh install
of the DVD byte for byte
([disc-and-install.md](disc-and-install.md#the-installed-tree)). Nothing
of the game was run for that look.
[to-record.md](to-record.md) lists what only the original running can
show. Its files were read by small readers written for
the look, each run over every file of its kind; the program and the
mission DLLs were read by their headers, import and export tables, RTTI
and disassembly. The readers aren't kept: the engine's own readers and
`reluva-tool stlegacy` commands are to replace them. Public sources were
read on the web, and the official patches 1.1 and 1.2, downloaded from
TrekCore's mirror, were taken apart but not run. Phase 3's probes then
ran the program and the mission DLLs of 1.0, 1.1 and 1.2 in Reluva's x86
interpreter, never natively; what they showed is on
[running.md](../systems/running.md), and the notes say where it
corrects them.

Addresses are virtual addresses in the file named: `Legacy.exe` and
`NetworkManager.dll` of release 1.0 (image bases 0x400000 and
0x10000000), and the mission DLLs (0x10000000). Their hashes are in
[disc-and-install.md](disc-and-install.md#releases). Facts are marked with
the confidence words of the
[documentation standard](../../../DOCUMENTATION_STANDARD.md#sources-and-confidence);
"confirmed" here means a reader checked it across every file concerned,
not that the game was seen doing it, and "seen, not traced" means seen in
the files (a string, a name, a table) but not traced in the code, as
nothing was seen running for the first look. What the probes added says
so where it stands: seen running in Reluva's interpreter, and
*(confirmed)* only in that sense. Each note states its default.

| File | Contents |
|---|---|
| [program.md](program.md) | `Legacy.exe` and `NetworkManager.dll`: identity, libraries, imports, how they start, their files, settings, random numbers, threads, network play and the size of the job |
| [missions.md](missions.md) | The mission DLLs and the interface they call, the rules engine, `.sol` maps, the campaign, objectives, AI plans |
| [data-files.md](data-files.md) | ODF, `db.pak`, the C-like headers, `config.cfg`, the interface's XML, CSV tables, `events.dat` and the rest |
| [graphics.md](graphics.md) | M3D models, DDS textures, HLSL effects, sprite tables, cursors, the interface's layouts |
| [effects.md](effects.md) | Phase 7's survey of the 36 effects: each pass's shaders, textures, vertex inputs and states, the render targets, and what each Graphics Detail picks |
| [sound-and-movies.md](sound-and-movies.md) | WAV, Ogg Vorbis and Bink files, how sounds are named and found, DirectSound 3D |
| [disc-and-install.md](disc-and-install.md) | The DVD, its InstallShield and Windows Installer setup, the cabinets, the installed tree, the releases and their signatures |
| [public-sources.md](public-sources.md) | What is published: releases and patches, lineage, the Mission Editor and its licence, community tools, mechanics, multiplayer services |
| [to-record.md](to-record.md) | What to record on the original running, for a person with Windows and a Direct3D 9 card |
