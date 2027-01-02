# Installers and images as archives

## What it is

One way for an import to take a game's files from whatever they came
in: `openInstallArchive`, in `src/common/install_archive.cpp`, opens a
folder, a .zip, a disc's image or an installer as an `InstallArchive`,
an `Archive` (`src/common/archive.h`) that also gives each file's size and writes
a file out. An import plan takes a file from one with `ImportPlan::add`,
and `runImport` copies it as it copies the rest. A new installer format
is one more kind here, and every engine's import reads it.

## What Reluva supports

- **Kinds**, each told from the others by its name and first bytes:
  - a folder, its subfolders' files included;
  - a .zip or .pk3 (its first bytes `PK\3\4`);
  - a disc's image, a .cue or an .iso ([cd-images.md](cd-images.md)),
    its names Joliet's long ones unless asked for the primary volume's;
  - an InstallShield cabinet, by its header, a .hdr
    ([installshield.md](installshield.md));
  - an early InstallShield .Z archive ([installshield-z.md](installshield-z.md));
  - a Wise installer ([wise.md](wise.md)), its files named `stream001`,
    `stream002` and so on in the installer's order, as it keeps no names;
  - a Setup Factory 5 installer ([setup-factory.md](setup-factory.md));
  - one of COMPRESS.EXE's files ([ms-compress.md](ms-compress.md)),
    holding one file under the name it had before it was packed.
- **Names** are matched as Archive's are: ignoring case, with `\` or `/`
  between folders. Where a name is in an archive twice, the first is
  kept.
- **In pieces:** a folder's files and a disc's are written 1 MiB at a
  time, with the import's progress told after each piece and a stop
  taken there. The other kinds unpack a file whole, then write it.
- **Sizes before reading:** an import's total is known before it starts.
- **`reluva-tool archive file`** lists what an import would find in a
  file or folder, and `reluva-tool archive file name output` takes one
  file out.
- **Jedi Knight's import** takes its CD's files through it, from the CD's
  folder or its image.

Not done:

- **The other engines' imports** still read each installer by its own
  functions, as the import plan's other fields do; they are to move to
  this one way as they're next changed.
- **Volumes on other CDs:** a cabinet's volumes are those beside its
  header; one whose data is on a second CD isn't reached from here.
- **Large Setup Factory and COMPRESS.EXE files:** they're read whole to
  be unpacked, and refused over 256 MiB.
- **Archives within archives**, such as an installer on a disc's image.

## How it works

Each kind keeps its files in a list of a name, a size and its own index,
with a map from the names as Archive matches them. Reading a file asks
the kind's own reader for that index: the zip reader, the disc's track,
the cabinet's volumes, and so on. Writing a file out (`copyTo`) reads it
whole and writes it, but for a folder and a disc, which read it piece by
piece. An import plan's file from an archive holds the archive, shared
with its other files, and the file's name in it; `runImport` writes it
to its `.part` file with `copyTo`, as it does the others.

## Sources and checks

- **Confidence:** Reluva's own layer, on the readers of each format,
  whose pages say how those were worked out.
- `common.unit.install_archives`:
  - `folder and zip`: each found by itself, its files listed, found
    whatever their case and separators, sized and written out.
  - `disc`: a file over more than one piece written out whole, the
    progress told for each piece, and stopped when asked.
  - `installers`: a cabinet, a Setup Factory installer and a COMPRESS.EXE
    file each opened as their kind, and a plain program and a missing
    file refused.
  - `import from archives`: an import plan from a disc's image and a
    .zip copied to a folder, its progress in order and whole, a name an
    archive hasn't refused, and a stopped import leaving nothing behind.
- `sith.unit.detection` and the other Jedi Knight import tests, through
  the CD's files.

## Used by

- `src/common/detection.cpp`: `ImportPlan::add` and `runImport`.
- `src/engines/sith/import.cpp`: Jedi Knight's CD.
- `src/devtools/archives.cpp`: `reluva-tool archive`.
