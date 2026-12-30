# Knights of the Old Republic: how it was worked out

How the facts in these pages were found, so they can be checked again or
extended. The facts themselves are on their pages, each with its source.

## Ground rules

- **All of Reluva's code is new.** Nothing is taken from the game's code.
- **The game's code, text and assets stay in the player's copy.** Nothing
  of them is in this repository.
- **The program is read only as it lies in its file.** It isn't unpacked,
  patched or run past its copy protection, and no copy with the
  protection removed is used, as Midtown Madness 2's
  [ground rules](../../../age/games/mm2/REVERSE_ENGINEERING.md#ground-rules)
  also have it.
- **No reimplementation's code is read,** whatever its licence, **and no
  decompilation** of the game, for facts or for code.
- See [CONTRIBUTING.md](../../../../../CONTRIBUTING.md) for what may and may
  not be used.

## Sources

- **The game's files:** the US 1.0 release's four CD images, and a folder
  installed from them and never run
  ([files.md](formats/files.md)).
- **`swkotor.exe`**, as [The program](#the-program) describes.
- **Published:**
  - BioWare's documents on its Aurora engine's formats, Neverwinter
    Nights', which this game shares where a page says so: the key and
    BIF, ERF, GFF and its localised strings and palettes, the string
    table, 2DA, sound sets.
  - Tim Smith's (Torlack's) notes on Neverwinter Nights' files: the key
    and BIF, ERF and modules, NCS scripts, binary models, the data files'
    basics; and "mdl info",
    a write-up of this game's models whose author isn't given. Each page
    that used one says for what.
  - The specifications of the containers: ECMA-130 and ECMA-119 and
    Microsoft's Joliet specification for the CDs; Microsoft's PE/COFF
    specification for the programs; Microsoft's RIFF specifications,
    ISO/IEC 11172-3 and 13818-3, and id3.org's for the sounds.
  - Reluva's own pages on InstallShield's cabinets, CD images and Bink,
    which each page links.
  - The published lists of the product ids in a program's Rich header, for
    what built it.
  - Redump's entry for the Play Disc, which lists SecuROM 4.87.02.0030
    *(published)*. Nothing in the program names a version.

### The program

`swkotor.exe` is 5,513,216 bytes, for the 80386 (0x14c), with its image at
0x400000. It was linked on 7 November 2003 at 06:34:05 UTC by Visual C++
.NET 2002's linker (7.0), and its version resource names the "BioWare
Odyssey Engine", version 1, 0, 0, 0, private build 514058.

| Section | Address | Bytes | What |
|---|---|---|---|
| `.text` | 0x401000 | 3,358,720 | The game's code, readable but for five pages |
| `.rdata` | 0x735000 | 320,450 | Its constants, and the program's own import table |
| `.data` | 0x784000 | 688,568 (94,208 in the file) | Its data, with the vertex programs |
| `.wmfgm` | 0x82d000 | 638,976 | The protection's code, with the entry point (0x8be715) |
| `.bheo` | 0x8c9000 | 854,076 | The protection's data, slots and modules |
| `.idata` | 0x99a000 | 11,528 | The import table the loader reads |
| `.rsrc` | 0x99d000 | 224,216 | 92 cursors (93 images), an icon (2 images) and the version |

#### What built it

The Rich header counts the objects by the tool that made them: 165 C and
328 C++ files from the compiler of build 9466, Visual C++ .NET 2002's; 41
from its assembler; 381 imports; and 40 more: 25 from its import-library
tool (builds 9111, 9210 and 9466), 8 from its alias tool (9162), 2 C
files of build 9177, one each from its linker and resource compiler, and
3 from Visual C++ 6's linker (build 8447). The C runtime is linked in,
not imported: there is no `msvcrt` import, and `.rdata` holds its texts,
"Microsoft Visual C++ Runtime Library" (0x752490), "Buffer overrun
detected" (0x756760) and the R6002 message (0x752468). `.data` holds "Exo - BioWare
Corp., (c) 1999 - Generic Blank Application" (0x784200).

The game's own classes have no run-time type information: `.data` has
only 5 type descriptors, for `type_info` and the standard library's
exceptions.

#### The protection's sections

The troubleshooting guide names SecuROM, its two sections have random
names, and `.bheo` holds the names of `SecuExp.exe` (0x9418cc) and of
its shell library, `CmdLineExt.DLL` (0x938b50). So SecuROM wraps the
program *(inferred)*.

- **`.wmfgm`** is code. 101 of its 156 pages of 4 KB look random, with
  more than 7.5 bits a byte: 0x82e000 to 0x844fff and 0x846000 to
  0x893fff. The rest is plain code, with the entry point and the three
  dispatchers the game's calls go to, but for its last page, which is
  zeros.
- **The entry point** (0x8be715) sets up an exception frame and calls
  `GetVersion` through the loader's table (0x99ab30) *(from the code)*.
  So it starts as Visual C++'s startup code does *(inferred)*.
- **`.bheo`** is data, 56 of its 209 pages random, in 11 runs. Besides the
  call slots it holds 13 programs and drivers, each starting with its own
  header, and each after a record of 12 bytes (12, the address of its
  name, its size) that names it. Two of them are there twice, the same
  bytes each time:

| What | Named | Where |
|---|---|---|
| Windows libraries packed with Petite, each with its "Compressed by Petite" text | `SIntf32.dll`, `SIntfNT.dll`, `SIntfNet.dll`, `pid32.dll`, `CmdLineExt03.dll` | 0x8f8044, 0x8ffea4, 0x905f54, 0x9203e4, 0x936ecc |
| A Windows program packed with Petite | `SecuExp.exe` | 0x925904 |
| A plain Windows program | `k2aInstallDriverExe.exe` | 0x94c5cc |
| A Windows NT driver, twice: in the plain program's `.data`, named by the program's own record, and after it | `allSys.sys` | 0x95d620, 0x96b5f4 |
| A Windows 9x driver (a VxD, naming VtoolsD), twice in the same way | `k2aVxd.vxd` | 0x961430, 0x96f404 |
| 16-bit Windows libraries (NE) | `SIntf16.dll`, `PID16.DLL` | 0x8fce84, 0x91f49c |

Their texts name what they do: `ReadCDRomSectors` (0x91f585),
`\\.\CdRom%d` (0x966fcc), `wnaspi32.dll` (0x967314),
`SYSTEM\MountedDevices` (0x97601c) and `VirtualDrives.dat` (0x91f1f4);
the libraries' names are at 0x909830 on. They read the CD's sectors, and
look for virtual drives *(inferred)*.

The 2,072 bytes between the Rich header and the PE header (0xf8 to
0x910) look random too, 7.69 bits a byte.

#### How the calls are redirected

The program has two import tables. The loader's, in `.idata`, names 409
functions of 12 libraries. The program's own, in `.rdata` (its slots
0x735000 to 0x735587, its descriptors 0x7812fc to 0x7813c4), names 344
of 11; its slots hold the names' addresses, as the file was linked, and
the loader never fills them *(inferred)*.

| Library | The program's own | The loader's |
|---|---|---|
| `opengl32` | 95 | 95 |
| `kernel32` | 107 | 136 |
| `mss32` (Miles) | 61 | 61 |
| `user32` | 40 | 47 |
| `binkw32` | 20 | 20 |
| `gdi32` | 7 | 19 |
| `imm32` | 5 | 5 |
| `glu32`, `version` | 3 each | 3 each |
| `ole32` | 2 | 2 |
| `dinput8` | 1 | 1 |
| `advapi32` | | 17 |
| In all | 344 | 409 |

The 65 the loader's has more, among them the service manager's (to
install drivers), `WriteProcessMemory`, `VirtualProtectEx`,
`DeviceIoControl`, `QueryDosDeviceA` and the registry's, are the
protection's *(inferred)*.

In `.text`, with the five encrypted pages left out:

| Form | Sites | Through |
|---|---|---|
| `call [slot]`, the slot in `.bheo` | 1,544 | 35 slots |
| `call` into `.wmfgm` | 91 | 3 dispatchers: 0x8a3fc0 (35), 0x8a3e00 (30), 0x8a3bf0 (26) |
| `call [slot]` through either import table | 0 | |
| `mov reg, [slot]` from the program's own table | 538 | 85 slots |
| `jmp [slot]` from the program's own table: 19 that end a function, in place of a call and return; 15 thunks, 12 of them in a row at 0x7049c0 | 34 | 20 slots |
| `call [address]` in `.data`, the game's own pointers | 1,374 | |

- **The 35 slots in `.bheo`:** 12 at 0x8cb4e8 to 0x8cb514 take 104 to
  141 calls each and hold 0xaaaaaaaa, 0xbbbbbbbb or 0 in the file; 23 at
  0x8e8328 to 0x8e8384 take 1 to 8 each and hold their own addresses. The
  wrapper fills them as it runs *(inferred)*. So what each calls has to be
  worked out from the code around it.
- **The dispatchers:** each call to one is 5 bytes, with a byte beside
  it that does little (`nop`, `clc`, `stc`, `cmc`, `daa`, `inc eax`):
  together the 6 bytes of a `call [slot]` *(inferred)*. How a
  dispatcher finds where each call goes isn't recorded: that is the
  protection's own working, which a native engine doesn't need.
- **The loads and jumps** name what they reach: 101 of the 344 imports,
  54 of them OpenGL's (`glEnable` 84 times, `glDisable` 75), 16
  `kernel32`, 10 `user32`, 7 Miles', 5 `imm32`, 3 each `version` and
  `glu32`, 2 Bink's and 1 `dinput8`.

#### The encrypted pages

Five pages of `.text`, 0x6f3000 to 0x6f7fff (20 KB), have 7.78 to 7.87
bits a byte; the other 815 have from 3.99 to 6.87. 9,507 direct calls
from the rest of `.text` go into them, to 92 places, most to 0x6f4bd0
(4,292), 0x6f5026 (2,428), 0x6f56cc (516, 337 of them straight after an
x87 instruction, most often `fmul`, `fld` or `fadd`) and 0x6f5092 (477).
1,861 stubs of `mov eax, address` and `jmp 0x6f4c5e` have the shape of
Visual C++'s exception handlers. By these calls, the pages hold the C
runtime's commonest functions, among them the conversion of floats to
integers and the handler of exceptions *(inferred)*.

#### The game's classes

35 diagnostics of the form `Class::Method` in `.rdata` name 14 classes;
7 other strings name 5 more, 19 in all:

| Class | Strings |
|---|---|
| `CSWClass` | 10 |
| `CExoLinkedListInternal` | 7 |
| `CSWSCombatRound` | 4 |
| `CSWTrackFollower` | 3 |
| `CExoMoviePlayerInternal`, `CExoKeyTable`, `CSWCAnimBase` | 2 each |
| `CSWRace`, `CNetLayer`, `CExoInputInternal`, `CSWCCreature`, `CSWCVisualEffect`, `CSWCCreatureAppearance`, `CSWCAnimBasePlaceable`, `CSWCAnimBaseDoor`, `CSWMGGunBank`, `CSWMiniPlayer`, `CSWMiniEnemy`, `CExoSoundSource` | 1 each |

By their names, the `CExo` classes are a shared layer, `CSWS` and `CSWC`
the server's and the client's (the program has texts of a server mode,
0x74a37c on), and `CSWMG` and `CSWMini` the minigames' *(inferred)*.

#### OpenGL's extensions

The program fetches the extension strings at 0x436180: it calls the slot
at 0x8cb4f8 with `GL_EXTENSIONS` (0x1f03), and
`wglGetExtensionsStringARB` if it has it, through the pointer at
0x7b254c that `wglGetProcAddress` gave (0x42de23). By that call, the
slot is `glGetString` *(inferred)*. Then,
from 0x4361ad to 0x43658a, it tests 28 names in turn, each by a call to
0x45f640, and sets a bit of the mask at 0x7b25bc for each it finds
*(from the code)*:

| Prefix | Extensions |
|---|---|
| `GL_ARB` | `multitexture`, `texture_compression`, `vertex_program`, `depth_texture`, `vertex_buffer_object` |
| `GL_EXT` | `stencil_two_side`, `bgra`, `texture_env_combine`, `texture_cube_map`, `fog_coord`, `secondary_color`, `texture_filter_anisotropic`, `texture_compression_s3tc`, `compiled_vertex_array` |
| `GL_NV` (NVIDIA) | `register_combiners`, `register_combiners2`, `vertex_program`, `texture_shader`, `vertex_array_range`, `vertex_array_range2`, `fence` |
| `GL_ATI` | `pn_triangles`, `fragment_shader` |
| `GL_SGIS` | `generate_mipmap` |
| `WGL` (Windows) | `ARB_render_texture`, `NV_render_texture_rectangle`, `ARB_buffer_region`, `EXT_swap_control` |

`GL_ATI_fragment_shader` is tested again at 0x42de42, and the 29th,
`WGL_ARB_multisample` (0x7373d8), at 0x42de70. The names are at 0x7373ec
and 0x73871c to 0x7389a8.

#### The vertex programs

`.data` holds 45 programs as text: 18 ARB vertex programs (`!!ARBvp1.0`,
0x784b80 to 0x78e828), 26 NVIDIA vertex programs (`!!VP1.0`, 0x78fc40
to 0x7981d8) and one ARB fragment program (`!!ARBfp1.0`, 0x784998). 20
of the vertex programs (8 ARB, 12 NVIDIA) index their constants by a
register, as skinning does *(inferred)*. What each does is in
[drawing.md](systems/drawing.md#the-gpu-programs).

#### The readers and the lookup

The program's checks of each format's header, its table of resource
types (0x5e3900 to 0x5e42f0), how it reads a 2DA and fetches a string
(0x4140a0, 0x41ddf0), and how it finds a resource (0x4070d0) were read
in `.text` *(from the code)*. Each format page gives its facts with
their addresses; [research/search-order.md](research/search-order.md)
has the lookup in full.

#### The routines' handlers

The scripts' routines are handled through a table of 772 pointers, 0xc10
bytes, one for each routine by its number: the code from 0x54c714 zeroes
it, then stores each handler's address at four times its number, some
through a register holding one handler for several. Read that way, 524
of its entries are set; routine 40, `ActionPlayAnimation`, is handled at
0x540230 ([animations.md](systems/animations.md)) *(from the code)*.

## Methods

- **The files** were read with throwaway Python, run over every file of
  each kind; each page says what was counted.
- **The CDs** were read sector by sector from the `.bin` images, by a
  reader of ISO 9660 and Joliet written for the check. The cabinets were
  read inside the images, and every file of the game's group inflated
  from them and hashed against the install.
- **The program** was read as a file: its headers, its sections' entropy
  page by page, its strings, and its import tables. `.text` and
  `.wmfgm` were disassembled linearly with GNU objdump, and each count of
  calls checked again by a scan of the bytes for the same encodings. The
  encrypted pages were left out of both.
- **The GPU programs** were cut from `.data` at each `!!ARBvp1.0`,
  `!!ARBfp1.0` and `!!VP1.0` to the NUL after it, and read as written;
  the code that uploads a cube map was found from the cube map targets'
  numbers (0x8515 on) among the instructions
  ([drawing.md](systems/drawing.md)).
- **The controllers' names** were paired with their types from the
  program's reader of text models: each name's string is pushed, then
  compared with the line's first word (`0x703d5e`), and the code it
  calls when they match is handed the type, after a `push 0xffffffff`.
  Read so from `0x46525c` to `0x467bf2`, every pair at once by a script
  over the disassembly ([mdl.md](formats/mdl.md#controllers)).
- **The game's own code** was followed from the strings it uses (a
  signature, a folder's alias, a file's name) to the code that refers to
  them, and on through its calls. The order of search was read so from
  the lookup (0x4070d0) to start-up (0x5f4b58 to 0x5f5170) and a
  module's load (0x4c3bc0, 0x409340), and each address read again by a
  second reader ([the working note](research/search-order.md)); a review
  of the code built on it read the program once more where the code
  decided something. Nothing was run. `reluva-tool odyssey resources` and
  `find` then gave its overlaps in the install.
- **The modules in `.bheo`** were found by their `MZ` and `PE`, `NE` and
  `LE` headers, told apart by their headers' fields, and their sizes
  taken from those headers; the two pairs of drivers were compared byte
  for byte.

## The tools

| Command | What it does |
|---|---|
| `reluva-tool odyssey files <folder>` | lists every file, with its size |
| `reluva-tool odyssey verify <game folder>` | Verify Game Files, as the launcher runs it ([files.md](formats/files.md#in-reluva)) |
| `reluva-tool odyssey archives <game folder> [-hash]` | reads every resource of every archive, and counts them by archive and by type |
| `reluva-tool odyssey list <archive file>`, `extract <archive file> <resref.ext> <out file>` | lists a key's, BIF's, ERF's or RIM's resources; writes one out |
| `reluva-tool odyssey gff <file>`, `gff-check [--differing] <folder>...` | prints a GFF's tree; reads every GFF in some folders, writes each back and compares |
| `reluva-tool odyssey 2da <file>`, `tlk <dialog.tlk> [strref...]`, `tables-check <folder or file>...` | prints a table or strings; counts tables and strings |
| `reluva-tool odyssey formats <game folder> [-hash]` | decodes every GFF, 2DA, the string table, every texture, TGA, TXI, model, walkmesh, layout, visibility file and compiled script of an install where they lie, and `nwscript.nss`; checks each skin's binds against its rest pose, and counts the scripts' calls against the declarations |
| `reluva-tool odyssey ncs <file.ncs> [nwscript.nss]` | disassembles a compiled script ([ncs.md](formats/ncs.md#in-reluva)) |
| `reluva-tool odyssey objects <game folder> [-module <name>]` | loads every module's objects and looks for the scripts they name; lists one module's ([objects.md](systems/objects.md#in-reluva)) |
| `reluva-tool odyssey scripts <game folder>` | runs every compiled script once, its routines giving back nothing, and each action held after a trip through a save's layout; counts the routines called and those written ([scripts.md](systems/scripts.md#in-reluva)) |
| `reluva-tool odyssey mainmenu <game folder> <width>x<height> <out.png> [<step>...]` | draws the main menu in a window's renderer, the pointer moved (`move:<x>,<y>`), a click (`click:<x>,<y>`), the Options menu opened (`options`), time let pass (`ms:<n>`), the layout left off (`bare`) ([menus.md](systems/menus.md#in-reluva)) |
| `reluva-tool odyssey play <game folder> [<step>...]` | runs the game with no window, the inputs given at their times (`ms:<n>`, `key`, `move:`, `click:`) ([menus.md](systems/menus.md#in-reluva)) |
| `reluva-tool odyssey menus <game folder> [-hash]` | reads every menu's layout, looks for each picture and font it names, and draws it ([gui.md](formats/gui.md#in-reluva)) |
| `reluva-tool odyssey startup <game folder> <module> [seconds]` | starts a module with a made-up player and lists each script run and each routine not written ([routines.md](systems/routines.md#in-reluva)) |
| `reluva-tool odyssey texture <file.tpc> [<out.png> [<layer> <level>]]` | a texture's format, size, layers and TXI; a level written as a PNG |
| `reluva-tool odyssey model <file.mdl> [<file.mdx>] [-keys]` | a model's tree, each node's place, kind and mesh, a skin's slots with their binds, and its animations; `-keys` adds the first keys of each controller ([mdl.md](formats/mdl.md)) |
| `reluva-tool odyssey areas <game folder> [-problems]` | loads every module's area as the data viewer does, without a window, and counts its rooms, walkmeshes, objects and models; `-problems` lists what each left out |
| `reluva-tool odyssey media <game folder> [-sounds \| -films] [-hash]` | decodes every sound and every film's frames and sound |
| `reluva-tool odyssey view <game folder> <page> <out.png> [-3d] [<step>...]` | a page of the data viewer written as a picture after the steps given: `select:<name>`, a key, `ms:<n>`, `drag:<dx>,<dy>`, `wheel:<n>`, `hold:<key>:<ms>`; `-3d` opens a window for the 3D pages |
| `reluva-tool odyssey resources <game folder> [-ini <file>\|none] [-module <name>... \| -modules] [-hash]` | the ini read and the aliases, and the containers in the game's order of search after start-up and with each module loaded, every resource they supply read; the ini is the install's `swkotor.ini`, the file `-ini` names, or with `none` the program's defaults alone |
| `reluva-tool odyssey find <game folder> [-ini <file>\|none] [-module <name>] <resref.ext>...` | where a resource is read from, and every other container that has it, with the ini as for `resources` |

## Working files not included

- **The checking scripts**: throwaway Python. What each checked is on the
  page it served.
- **The disassembly** of `.text` and `.wmfgm`: made again from your own
  copy with `objdump -d -M intel`, from 0x401000 to 0x735000 and from
  0x82d000 to 0x8c9000.
- **The setup's header read out** (`data1.hdr`'s folders, files and
  groups), made again by reading the header as
  [files.md](formats/files.md#the-setup) describes.
