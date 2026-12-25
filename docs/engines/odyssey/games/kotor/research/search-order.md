# Knights of the Old Republic: how swkotor.exe finds a resource

> **Working notes**, kept as they were written; not a reference page. See
> [resources.md](../formats/resources.md) for what's settled.

Read from a disassembly of US 1.0's `swkotor.exe`, as it lies in its file
(`objdump -d -M intel`, .text 0x401000 to 0x735000), and its strings.
Nothing was run. Calls to Windows go through slots the program's
protection fills, which weren't read; where a fact needs one, it's
marked. Confidence is given per line: *from the code* (read in the
code), *inferred*, *guessed*.

Checked a second time, address by address; what that changed is marked
**checked:** in the line. Each line below was read again in the
disassembly unless it says *not re-checked*.

## The order, in short

A lookup (0x4070d0) asks five lists in turn, and the first container that
has the resref and type wins *(from the code)*:

1. Folders, any flag (+0x14).
2. ERF-kind archives with flag 1 (+0x18).
3. RIMs, any flag (+0x1c).
4. ERF-kind archives with flag 2 (+0x18).
5. Keys, with their BIFs, any flag (+0x10).

Within a list, the last added is asked first (0x406e42 → 0x5e6990)
*(from the code)*. With a module loaded from `modules/`, after start-up,
that gives *(from the code, put together)*:

| # | Container | Added at |
|---|---|---|
| 1 | Folders: `HD0:STREAMMUSIC`, `HD0:STREAMWAVES` (top only), `HD0:MOVIES`, `PORTRAITS:`, `SERVERVAULT:`, `RIMS:`, `ERRORTEX:`, `OVERRIDE:`, `TEMPCLIENT:` | 0x5f4f78 back to 0x5f4c61 |
| 2 | ERF `OVERRIDE:textures`, flag 1: none in the install | 0x5f4ee8 |
| 3 | RIMs: `CURRENTGAME:<m>` (the module's own, copied from `modules/`), `MODULES:<m>_s`, `RIMS:<m>_adx`, `RIMS:<m>_a` (none in the install), then `RIMS:GLOBAL`; `RIMS:MAINMENU` and `RIMS:CHARGEN`, while there, where their add put them | 0x4098a0, 0x409709, 0x4095bb, 0x4094d3; 0x5f4fd1 |
| 4 | ERFs, flag 2: `MODULES:<m>` (a MOD) or `CURRENTGAME:<m>` (a save's SAV), `LIPS:localization`, `LIPS:<m>_loc`, `HD0:players` (none in the install), the interface's pack, the world's pack | 0x409770 or 0x409933, 0x4c3e2a, 0x4c3e05, 0x4c3c69; 0x5edd5f, 0x5edd10 |
| 5 | Key `HD0:CHITIN` | 0x5f4dfb |

**Checked:** Override isn't the first folder. **Checked:** seven folders
added after it come before it (ERRORTEX:, RIMS:, SERVERVAULT:,
PORTRAITS:, HD0:MOVIES, HD0:STREAMWAVES, HD0:STREAMMUSIC), and
`TEMPCLIENT:` after it *(from the code)*. In the
install they share no resref and type with `Override/` (its 75 files are
all TPC; the others hold RIM, BIK and WAV files) *(from the files)*.

## The resource manager

One object, its pointer at 0x79a748, made at start-up (0x5f49c6,
constructor 0x409a90). **Checked:** it keeps six lists, not five, each
{head, tail, count} of nodes {prev, next, data}; the lookup asks four of
them *(from the code)*.

| Address | What |
|---|---|
| 0x409a90 | Constructor: lists at +0x10 (keys), +0x14 (folders), +0x18 (ERFs, MODs, SAVs), +0x1c (RIMs), +0x20, +0x24; a worker thread at +0x38 (0x409b74), whose procedure is 0x409a30 *(from the code)* |
| 0x406cc0 | Adds a container (name, kind, flag); a jump table at 0x406ea4. Kind 1 key → +0x10, id bits 0; kind 2 folder → +0x14, 0x80000000; kind 3 ERF → +0x18, 0x40000000; kind 4 RIM → +0x1c, 0x20000000 *(from the code)* |
| 0x406d87 | The container's index: the first free one of 1 to 63, from a 64-bit mask *(from the code)* |
| 0x406e42 | A new container goes at its list's head (0x5e6990), is loaded (0x40fff0: name, kind, id, 1), and is taken out and freed if that fails *(from the code)* |
| 0x406daf → 0x4100c0 | **Checked:** a name already in the list isn't added again, for every kind: the container is loaded again from its file in place (0x40fff0 at 0x41014a), and resources already loaded are moved to the new table. It keeps its place in the list, and the new flag isn't stored. Only for a RIM is "Table being rebuilt, this RIM is being leaked: %s" (0x735870) made *(from the code)*. So a folder added again is listed again *(from the code)* |
| 0x40ce90 | A container, 0x34 bytes: +0x4 set while its table is rebuilt (0x410151) or torn down (0x40d176), and left out of searches then; +0x8 the flag; +0xc the table's size; +0x10 the table; +0x1c the kind; +0x20 the name; +0x28 the id (all read back at 0x410103) *(from the code)*. Making one also fills the hash's table at 0x79aad8 with the reflected CRC-32 table, polynomial 0xedb88320 (0x40cef0 to 0x40cf17) *(from the code)* |
| 0x408680, 0x4086a0, 0x408640, 0x408660 | Add a key (name, 0); a folder (name, 0); an ERF (name, flag); a RIM (name, 0) *(from the code)* |
| 0x408760, 0x408770, 0x4086c0, 0x4086d0 | Remove a key, a folder, an ERF (through 0x4076d0, kind 3), a RIM (0x4086d0 walks +0x1c itself) *(from the code)* |
| 0x40d140 | Tearing a table down: for each loaded resource not from an ERF-kind archive, the lookup is asked again (0x40d1ce) and the resource bound to where it's found now *(from the code; the binding at 0x40d26d inferred)*; one still in use and found nowhere is marked (+0xc \|= 0x200), with a "still in demand" text that isn't printed *(from the code)* |
| 0x408a60 | Whether a resref and type exist anywhere (through 0x4070d0), and, when asked, the kind of container (+0x1c) *(from the code)* |
| 0x408aa0 | The same in one kind's list only (jump table 0x408aec). One caller: the faction table `REPUTE` (fac) in the folders (0x4c9ea6), after `GAMEINPROGRESS:` is added (0x4c9e81 → 0x5635d0 → 0x563616) *(from the code)* |

## The lookup

| Address | What |
|---|---|
| 0x4070d0 | Finds (resref, type) through 0x407040: folders (+0x14, flag 0, any); ERFs with flag 1 (+0x18); RIMs (+0x1c, 0); ERFs with flag 2 (+0x18); keys (+0x10, 0). The first container that has it wins *(from the code)* |
| 0x407040 | Walks one list from its head (0x5e67b0 steps on), skipping a container whose flag isn't the one asked for (0 asks for any) and one with +0x4 set (0x407075, 0x40707e); asks each table with 0x40eab0 *(from the code)* |
| 0x407370 | Gets a resource: 0x4070d0, then the entry's resource at +0x10. Its "BIF", "DIR" and "ERF" strings (0x7358a4 to 0x7358ac) feed logging that's compiled out *(from the code)* |
| 0x407230 | Lists a type's resources: ERFs, RIMs, folders, keys, in that order (0x40723a to 0x407359) *(from the code)* |

An ERF with flag 0 would never be found; none is added with it
*(from the code: every caller of 0x408640 passes 1 or 2)*.

## A container's table

| Address | What |
|---|---|
| 0x40eab0 | Finds in one table: entries of 0x1c bytes (resref, 16 bytes, at +0; the resource at +0x10; the id at +0x14, 0xffffffff when empty; the type, a word, at +0x1a). None for an empty resref (0x405f40 against 0x7356e4) or a table of size 0. Starts at the hash, probes on, wrapping, until an empty resref; matches on all 16 bytes exactly (0x405f20, `repz cmpsd`) and the type *(from the code)* |
| 0x40d360 | The hash: h = 0; for each of up to 16 characters, to a NUL, h = (h >> 8) ^ T[((fold(c) + type) ^ h) & 0xff], T the CRC-32 table at 0x79aad8; then h mod the table's size (+0xc) *(from the code)*. Which slot is used doesn't change which entry wins *(from the code: the probe stops at the first equal entry)* |
| 0x406060, 0x406100, 0x405fe0, 0x405f90 | Make a resref from a string (min(length, 16) bytes), a char* (to a NUL or 16), another resref (to its NUL, zeros after) and a whole 16 bytes, each folded *(from the code)* |
| 0x405f40, 0x405ed0 | Compare resrefs, folded, to a NUL, 16 at most: equal; differs *(from the code)* |
| 0x406c60 | **Checked:** a 16-byte exact "differs" compare of two resrefs (`repz cmpsd`, `setne`) *(from the code)* |
| 0x6f5fa6 | The fold, in the C runtime's encrypted pages, 12 callers; the caller 0x6fb0bb tests its result against 0x65, `e`, then loops on a digit test (0x6f71bc): the runtime's number reader. So it folds to lower case *(inferred)*. That matching ignores case doesn't depend on which way it folds *(from the code)* |
| 0x40e7f0 | Inserts (resref, type, id): an empty resref isn't added; the resref is stored folded (0x405f90). **Checked:** when the probe ends on a slot with an id (+0x14 ≠ 0xffffffff, 0x40ea81) and a resref (0x405ed0), the text "CExoKeyTable::AddKey: Duplicate Resource … - Ignoring Duplicate" (0x736144, 0x73612c) is built on the stack, nothing is called with it, and 0 is returned: the first entry in a container stays *(from the code)* |

A resref and type match, then, with case ignored, the name cut to 16
characters, and the type's number exact *(from the code)*.

The survey's index (78,079 entries in 456 containers) has no container
with two entries of one resref and type, case ignored, and no resref over
16 characters. **Checked:** `chitin.key` read whole: 25,836 entries, 26
BIFs, no two of one resref and type, case folded *(from the files)*.

## Containers

| Address | What |
|---|---|
| 0x40f060 | A folder: listed once, when added (0x5e3210 → 0x5e5900 (out, name, 0xffff, 0, 0)); table 2 × files + 1; each file's type (0x4064e0) and resref (0x406430), skipped if either is none, then inserted *(from the code)* |
| 0x5e5900 | **Checked:** lists `%s*.%s` or `%s\*.%s` (0x745da8, 0x745da0) through a protection slot shaped as a find-first call; with its fourth argument 0 it skips entries with attribute 0x10, folders (0x5e5b4d). So a folder isn't searched into: `HD0:STREAMWAVES` holds its 489 top-level files, not the 13,310 below *(from the code; the slot's identity inferred)* |
| 0x4064e0 | A file's type: none without a `.`; else the 3 characters after its first `.` (0x5e3240 → 0x5e4600), matched in the type table with A to Z folded (0x5e3020). An extension not in the table gives 0xffff (table + 0xac) and the file is skipped *(from the code)* |
| 0x406430 | A file's resref: up to its first `.` (0x5e2af0), at most 16 characters, folded (0x406060); none for a `.` at the start, and it's skipped *(from the code)*. `al_nt_dunwindlite.wav` would be `al_nt_dunwindlit` *(inferred)* |
| 0x40f220 | An ERF-kind file: tries `<name>.nwm` (0x80e), `.mod` (0x7db), `.sav` (0x809), `.erf` (0x270d), `.hak` (0x80d), in that order, opened `rb` (0x735590); wants `ERF ` for an erf (0x40f5c9), `HAK ` for a hak (0x40f5ed), `MOD ` for the rest (0x40f60c), and `V1.0` (0x40f613), and more than 0 entries; table 1.2 × entries (0x736248); 0x18-byte key entries, each resref folded (0x405fe0) *(from the code)* |
| 0x40f7f0 | A RIM: its file object (method table 0x736200) opens `<name>.rsv` (0xbc1, 0x40e659), else `<name>.rim` (0xbba, 0x40e70c), and reads it whole into memory (0x40e760, 0x40e79e); more than 0 entries; table 1.2 × entries; 0x20-byte entries, each resref folded (0x405fe0) *(from the code)*. No `RIM ` signature is compared there *(from the code)* |
| 0x40f9e0 | **Checked, new:** a key: `<name>.key` (0x270f), wants `KEY ` and `V1  `, and **checked:** BIFs or entries ≠ 0 (0x40fb02 to 0x40fb0e). For each BIF an object of 0x38 bytes (0x40ece0, method table 0x736170), drives word at +0xc, size at +0x10, named the key's alias + `:` (0x736260) + the BIF's file name up to its `.`; if drives ≠ 1 and no such bif is found (0x40d060, 0x270e), `CD0:` (0x736258) + the name. The BIF is opened and its table read while the key loads (method +0x3c, 0x40d730, at 0x40fe2b): `BIFF`, `V1  `, count × 16 bytes. Each key entry (16 + 2 + 4 bytes) is folded (0x405fe0), its id & 0x3fffffff, and inserted through 0x40e7f0: the first of two equal ones stays *(from the code)*. Every BIF in the install's key has drives 1 *(from the files)* |
| 0x5e34a0 → 0x5e8460 | Opens `<alias>:<rest>` with a type: the path is resolved as [Aliases](#aliases) gives it, with the type's extension *(from the code; not re-checked)* |

## Aliases

| Address | What |
|---|---|
| 0x40414d to 0x40416b | Start-up makes the alias store (0x79a740) and fills it from `swKotor.ini` (0x73570c) *(from the code)* |
| 0x5e3250 → 0x5e4650 | Makes `.\%s` (0x745d94) of the ini's name, then sets every alias through 0x5e4320 (ini, name, PC default, Xbox default) *(from the code)* |
| 0x5e4320 | Reads `[Alias]` (0x7459a4) `<name>` through 0x5e3390 → 0x5e72e0; a key not there takes the PC default; the Xbox default isn't read *(from the code)* |
| 0x5e72e0 | **Checked, new:** the program's own ini reader, not Windows': it calls 0x6f55dd with the name and "r" (0x738c5c), and 0x6f6ca9 with a 0x200-byte buffer, cached *(from the code)*; both calls are in the encrypted pages, `fopen` and `fgets` by their arguments *(inferred)*. Section and key are compared byte for byte, case kept (0x5e7570, 0x5e7630). The value is everything after the first `=`, its `\n` (0x7355ac) cut. A key that's there gives 1, even with an empty value *(from the code)*. **Checked:** each line is stored by a copy to its NUL (0x5e1d10 at 0x5e741c and 0x5e7496). A `[` line met in a section is gone back over by its length to a NUL and one more, from the current place (0x5e74bd to 0x5e74d6: strlen, then −(it + 1) and 1 pushed for 0x6f6359) *(from the code)*; 0x6f6359 is in the encrypted pages, `fseek` by its arguments *(inferred)* |
| 0x5e3450 → 0x5e8800 | **Checked, new:** stores (name, value). An empty value isn't stored at all (0x5e885e), so `OVERRIDE=` leaves no alias, not the default. The name is put in upper case (0x5e2f30). `\` (0x7358bc) is added when the value doesn't end with one (0x5e88a3). The list is kept in ascending `strcmp` order (0x5e2060); an equal name goes after the one there *(from the code)* |
| 0x5e3470 → 0x5e82d0 | Resolves `ALIAS:rest` with a type: the first `:` (0x5e2af0), or none (or at 0) and the result is empty; the value from 0x5e8270, which walks the list from its head comparing the first (position of `:`) characters with case ignored (0x5e24d0 → 0x703dc7), so the first stored name that starts with the asked one wins; an empty value gives an empty result; a `\` just after the `:` is skipped (0x5e8377); then `%s%s.%s` (0x746068) with the type's extension, or `%s%s` (0x738c84) for a type with none (0x5e3230) *(from the code)*. Being sorted, `TEMP` comes before `TEMPCLIENT` and `RIMS` before `RIMSXBOX`, so those resolve rightly *(from the code)* |
| 0x5e4650 | The defaults, PC's then the Xbox's, in order: HD0 `.\`, `d:\`; CD0 `d:\`, `d:\`; OVERRIDE; ERRORTEX; TEMP; MODULES; NWMFILES `.\nwm`; LOGS; LOCALVAULT; DMVAULT; SERVERVAULT; SAVES (Xbox `u:\`); MUSIC; STREAMMUSIC; MOVIES; TEMPCLIENT; CURRENTGAME; HAK; TEXTUREPACKS; STREAMWAVES; DOWNLOADS (Xbox `t:\`); OPTIONS `.\` (Xbox `t:\`); AMBIENT; PATCH; PORTRAITS; MUSIC again; CURRENTGAME again; GAMEINPROGRESS (Xbox `z:\`); FUTUREGAME (Xbox `z:\`); RIMS; RIMSXBOX; REBOOTDATA; LIPS; each `.\<lower-case name>` but where shown. No STREAMSOUNDS *(from the code)* |

The install's `swkotor.ini` sets 14 of them, in other case
(`OVERRIDE=.\Override`, `MODULES=.\Modules`). The rest take the defaults:
RIMS `.\rims`, LIPS `.\lips`, MOVIES `.\movies`, ERRORTEX `.\errortex`,
PORTRAITS `.\portraits` *(from the code)*. A path's case doesn't matter
on Windows. The install has no `errortex/`, `portraits/`, `servervault/`,
`tempclient/` or `currentgame/`.

## Start-up

In the function around 0x5f4b58 to 0x5f5170, after [Game Options]
EnableReleaseLogging is read from `.\swkotor.ini` (0x5f4b69):

| Address | What |
|---|---|
| 0x5f4c61, 0x5f4c91, 0x5f4cc1 | Folders TEMPCLIENT:, OVERRIDE:, ERRORTEX: *(from the code)* |
| 0x5f4d3c, 0x5f4d7f, 0x5f4dc2 | **Checked:** `HD0:DATAXBOX\items`, `\scripts`, `\gui`, in that order, through 0x408490 with type bif. 0x408490 → 0x406b10 only copies the name to its result, which is thrown away at once: nothing is added *(from the code)*. The Xbox's *(inferred)* |
| 0x5f4dfb | Key HD0:CHITIN *(from the code)* |
| 0x5f4e2b, 0x5f4e86, 0x5f4eb6 | Folders RIMS:, SERVERVAULT:, PORTRAITS: *(from the code)* |
| 0x5f4ee8 | ERF OVERRIDE:textures, flag 1 *(from the code)*; the install has none |
| 0x5f4f18, 0x5f4f48, 0x5f4f78 | Folders HD0:MOVIES, HD0:STREAMWAVES, HD0:STREAMMUSIC *(from the code)* |
| 0x5f4faa, 0x5f4fd1 | If a RIM `GLOBAL` exists anywhere (0x408a60; it's `rims/global.rim`, as a file in the RIMS: folder), RIM RIMS:GLOBAL *(from the code)* |
| 0x5f502f, 0x5f5069 | **Checked:** `HD0:DIALOG` through 0x408490 (tlk) gives back the name, which goes to the string table's object (0x79a768, 0x41e1f0): the string table is opened by its path, not through the containers *(from the code; what 0x41e1f0 does inferred)* |
| 0x5f5070 → 0x5f0450 | For LIVE1 to LIVE6 (count byte 0x736c92), only when the alias `LIVE%d` (0x73d378) has a value: its tlk, key (0x5f0582), RIMs `RIMSXBOX\live%d` (0x5f05cf) and `live%ddx` (0x5f06a5), ERF `live%d` with flag 2 if a mod exists (0x5f061e), ERF `OVERRIDE\textures` with flag 1 (0x5f06ca). The PC's ini has no LIVE alias *(from the code)* |
| 0x5f50c7 to 0x5f5165 | [Graphics Options] `Texture Quality` (0x746530, 0x735674) from `.\swkotor.ini` to a number (0x5e2200); if it's there and below 4, signed, 0x5edaf0(it, 0), else 0x5edaf0(0, 1) *(from the code)* |
| 0x600350 | Shutdown removes PORTRAITS:, SERVERVAULT:, HD0:CHITIN, OVERRIDE:, HD0:MOVIES, HD0:STREAMMUSIC, HD0:STREAMWAVES, TEMPCLIENT:, RIMS:GLOBAL, RIMS: (0x600665 to 0x600879) *(from the code)* |
| 0x4b6028 to 0x4b60e3 | A second set of adds when the byte 0x79a73c is 2: folders OVERRIDE:, ERRORTEX:, key HD0:chitin, folder SERVERVAULT: (0x73d508 to 0x73d4e0) *(from the code)*. **Checked:** the byte is 0 in the file, and its 11 uses are all reads (0x4b324b to 0x5c0d55) *(from the code)*; so these don't run *(inferred)*. Were they to, each name is already there and would be loaded again in place (0x4100c0) *(from the code)* |

Other code adds folders for a while and takes them out: NWMFILES:,
MODULES:, SAVES:, TEMP:, `SERVERVAULT:%s`, GAMEINPROGRESS:, OPTIONS:,
CURRENTGAME: (the 38 callers of 0x4086a0) *(from the code)*. While one
is there, it's the first folder asked *(from the code)*; that each is
taken out wasn't checked one by one.

## Texture packs

| Address | What |
|---|---|
| 0x5edaf0 | (row, unused: [ebp+0xc] isn't read). Does nothing if the row's byte equals the current one (+0x1a4, 0xff at first, 0x5f8668); else stores it first. Uses the table already loaded ([[0x79a788]+0xb8]+0x128), else loads `texpacks` (0x746314; 0x406c20, 0x413b20, 0x4140a0). **Checked:** the row is the byte, unsigned (movzx); if the table has no rows or the row isn't below their count (0x5edc0f), nothing changes, the interface's pack included. Else its `Texture` (0x74630c) and `Gui` (0x746308) cells, and `DynMemRatio`, `Mem` for memory; then slot 1 gets `TEXTUREPACKS:<Texture>` (0x5edd10) and slot 2 `TEXTUREPACKS:<Gui>` (0x5edd5f) *(from the code)* |
| 0x412f60 | A 2DA's column by name, with case ignored: 0x703d5e (both sides folded) or 0x5e3020 (A to Z folded) *(from the code)* |
| 0x706100 | Sets a slot (below 4): nothing if its name is unchanged (0x705920, 0x5e1dd0, exact); else 0x705840 removes the old ERF (0x4086c0), and if that fails nothing is added; then 0x7057f0 adds the new as an ERF with flag 2 (0x408640 at 0x70581c), its name kept at 0x82ade8 + 8 × slot *(from the code)* |
| 0x5ea1a0 | 0x5edaf0(row, 1). Called from 0x673953, a setter that stores the row at [ecx+0x3c], and from 0x674e7b, which reads Texture Quality from the ini again without the test of below 4 *(from the code)*. 0x673940 is called from 0x6d9972, in a panel that reads texpacks' `StrrefName` (0x6d9a14, 0x6d9a67) *(from the code)*: the graphics options' screen *(inferred)* |
| 0x5f486a | In 0x5f47a0, reached from 0x5ea0c3: 0x5edaf0(0xff, 1), which only sets the current row to 0xff, so the next call loads again *(from the code)* |

`texpacks.2da` (in `2da.bif`; nothing in Override) has three rows,
`32MB_32BIT`, `64MB_32BIT`, `128MB_32BIT`, with the textures
`swpc_tex_tpc`, `swpc_tex_tpb`, `swpc_tex_tpa`, and `swpc_tex_gui` for
the interface in each *(from the files)*. The install's
`Texture Quality=2` takes `swpc_tex_tpa`. The column names are asked for
as `Texture` and `Gui`, and the table has `texture` and `gui`: matched
with case ignored *(from the code, 0x412f60)*. No `Texture Quality` key
gives row 0, `swpc_tex_tpc` *(from the code)*. A value of 3, or a
negative one, passes the test of below 4; only its low byte is used, so 3
and -1 are past the rows and no pack is added at all, but -254 is row 2
*(from the code; not tried)*.

At start-up slot 1 (the world's) is added before slot 2 (the
interface's), so the interface's pack is asked first *(from the code)*.
After a change of quality, only slot 1's name changes (every row's `Gui`
is the same), and the new world pack goes to the head of the ERFs: asked
before the interface's pack, and before the module's lip-sync and MOD
archives too, until the next module load puts those back on top
*(from the code; not tried)*. The packs share no resref and type (the
survey's index).

## A module

| Address | What |
|---|---|
| 0x4c8a90 | Loads a module's resources by the name `CURRENTGAME:<module>` (0x7358c0 + the name, 0x4c8b18), unloading the one before first when it's another (0x4c8b5b, 0x4c8b72 → 0x4c3f40) *(from the code)*. **Checked:** for the name the object already has it does nothing: 0x5e1ee0 gives 1 only when the two differ (setne at 0x5e1f1c and 0x5e1f2f), and `je 0x4c8b8f` (0x4c8b62) skips both the unload and the load (0x4c8b8a → 0x4c3bc0). Its one caller (0x4baad8) gives it the name the constructor has just stored, so there it never acts *(from the code)* |
| 0x4c7ee0 | **Checked, new:** the module object's constructor, called only at 0x4baa93: stores `CURRENTGAME:` + its name at +0x5c (0x4c8156) and calls 0x4c3bc0 on it, whatever was loaded (0x4c822e); `ret 0xc` (0x4c8378) *(from the code)*. So the constructor is the load |
| 0x4c8380 → 0x4c62e0 | **Checked, new:** the object's deleting destructor, slot 0 of its method table (0x73d938), calls 0x4c62e0, which calls 0x4c3f40 on +0x5c whatever it holds (0x4c63f4) *(from the code)*. So the destructor is the unload. 0x4c3f40 is called only from 0x4c5208, 0x4c5245, 0x4c63f4 and 0x4c8b72 *(from the code)* |
| 0x4b8c60 | **Checked, new:** gets the current module's object (0x4b0d80, by the id at +0x10060, at 0x4b8c88), deletes it through slot 0 with 1 (0x4b8e8c to 0x4b8e98), then sets the id to none, 0x7f000000 (0x4b8ea2) *(from the code)* |
| 0x4c3bc0 | ERF HD0:players (0x73d890), flag 2 (0x4c3c69); then the part after the `:`; folder CURRENTGAME: added (0x4c3d52), whether `<module>.sav` exists kept at +0x1c8, folder removed; ERF `LIPS:%s_loc` (0x73d884, 0x4c3e05) and `LIPS:localization` (0x73d870, 0x4c3e2a), flag 2; then 0x406380 (name, mode 1, the sav flag) wakes the worker (slot 0x8e8340) and waits, sleeping in a loop *(from the code)*. 0x406380 has one caller, so mode 0 (RIM `RIMS:<name>`, 0x4093a0) is never asked *(from the code)* |
| 0x409340 | The worker's loader, mode 1 *(from the code)*:|
| 0x409465, 0x4094d3 | RIM `RIMS:<module>_a` (0x7358e8) if a RIM `<module>_a` exists anywhere (bit 0x10); a failed add goes to 0x4097b1 *(from the code)* |
| 0x40954d, 0x4095bb | RIM `RIMS:<module>_adx` (0x7358e0) the same way (bit 0x20, 0x4095ca) *(from the code)* |
| 0x4095ec | Folder MODULES: *(from the code)* |
| 0x409623, 0x409770 | If a MOD `<module>` exists, ERF `MODULES:<module>`, flag 2 (bit 0x2) *(from the code)* |
| 0x4096a3, 0x409709 | Else, if a RIM `<module>_s` (0x7358d0) exists, RIM `MODULES:<module>_s` (bit 0x8) *(from the code)* |
| 0x40979f | Folder MODULES: removed *(from the code)* |
| 0x4097b1 to 0x4098ca | If not from a save, and the last add worked: folder CURRENTGAME:, and if an RSV (0xbc1) or a RIM `<module>` is found, RIM `CURRENTGAME:<module>` (0x4098a0); folder removed *(from the code)* |
| 0x409933 | Else ERF `CURRENTGAME:<module>`, flag 2 (bit 0x4): a saved game's module *(from the code)* |
| 0x4c3f40 | The unload: the same names taken out, the MODULES: and CURRENTGAME: folders added for a while to find which (0x4c3f6b to 0x4c43f9) *(from the code)* |
| 0x4b8fa0, 0x4b9200 | Where a module comes from, each with its folder added and removed: GAMEINPROGRESS: `.rsv`, then `.sav` (when 0x4b1970(name)); NWMFILES: `.nwm`; MODULES: `.mod`; MODULES: `.rim`; `LIVE%d:MODULES`. The source and `CURRENTGAME:<module>` are both resolved with the type found; CURRENTGAME:'s free space (0x406640) is checked against the size (0x4b9c85 to 0x4b9d84); name, source, destination and type go to [[0x79a75c]+0x14] +0x18, +0x20, +0x28, +0x30, and message 0x2c is sent (0x4ae630 → 0x56c570) *(from the code)*. **Checked, new:** before that, if a module is loaded (0x4b0d80 at 0x4b8fd0), its object is deleted through 0x4b8c60 (0x4b9088); the record is filled and sent only after (0x4b9e1b to 0x4b9ee2). Called from 0x4ba1b9 and 0x4ba302 *(from the code)* |
| 0x4ba9b8 → 0x4b0f70 | **Checked, new:** the message's handler (record +0x4 of 1 or 3) calls 0x4b0f70(source, destination, type) at 0x4baa48. That calls the protection slot 0x8cb504 with (source, destination, 0), reads the destination's attributes (slot 0x8cb4fc) and, if read-only (bit 1), sets them to 0x80 (slot 0x8cb4f8; 0x4b0f9f to 0x4b0fb6); then makes the module's object (0x4c7ee0, 0x224 bytes) and runs 0x4c8a90(name) (0x4baad8) *(from the code)*. **Checked:** the new object's id goes to +0x10060 (0x4baaaa) *(from the code)*; that message 0x2c reaches this handler is by the record's fields, the way from 0x56c570 not traced *(inferred)*. The first slot is a file copy, `CopyFileA` (in the program's own imports at 0x735188) *(inferred: its arguments and what follows)* |
| 0x409300, 0x409320 → 0x408d30 | Empty a folder, file by file (0x4069b0 → 0x70bbcb); used on TEMP:, CURRENTGAME: and GAMEINPROGRESS: (0x4b77ff to 0x4b7867) *(from the code; not re-checked)* |
| 0x406820 | Copies a file (rb in, wb out, 0x73586c); used by the save (`TEMP:pifo`, 0x4b8b1c) and 0x6c4994 *(from the code; not re-checked)* |
| 0x638417 | ERF `HAK:<name>` (0x748ffc), flag 2, the name a 16-byte field (0x57ff30) *(from the code)*; the IFO's `Mod_Hak` (0x73dc70) is read into the module at 0x4c6b92 *(from the code)*; that it's the same name *(inferred)* |

So `modules/<module>.rim` (its ARE, GIT and IFO) is copied to
`currentgame/<module>.rim` before the load, and found there as
`CURRENTGAME:<module>`; from a save, `gameinprogress/<module>.sav` (or
`.rsv`) is copied the same way *(the copy's arguments from the code, the
call's identity inferred)*. The `_s` and `_a` RIMs are read where they
lie. All 234 of the install's module files are RIMs, so `MODULES:<m>` as
a MOD is never taken there *(from the files)*.

**Checked, new:** the old module's archives go out before the new
module's come in, the same module's too: 0x4b8fa0 deletes the old object
(its destructor unloads) before it sends the message whose handler makes
the new one (its constructor loads). So a module loaded again has its
archives at the heads of their kinds again *(from the code; the
message's way to its handler inferred)*.

## The menus' RIMs

| Address | What |
|---|---|
| 0x678e30, 0x678f6a to 0x678fb1 | The main menu, made at 0x5f8ddb: if a RIM `MAINMENU` (0x74aa08) exists, RIM RIMS:MAINMENU (0x736064); then bit 2 of the manager's +0x34 is cleared (0x678fc9) *(from the code)* |
| 0x677e70 | **Checked, new:** called by 0x678280, which then frees the object when asked: the menu's destructor *(inferred)*. It sets bit 2 if the RIM exists (0x677ed7); the RIM isn't taken out there *(from the code)* |
| 0x6d6dc0, 0x6d6f42 to 0x6d6f8b | Character creation: the same with CHARGEN (0x74fc88, 0x736054), and bit 1 set by 0x6d61a9 *(from the code)* |
| 0x40c9b0, 0x40c9fb, 0x416379, 0x4163be | Their removals, when the bit is set, clearing it (in 0x40c750, called at 0x61a6e8 and 0x61b24f, and 0x4162f0, called at 0x417273 and 0x67756e) *(from the code)*. So taking a menu's RIM out waits until later, and making the menu again first cancels it; the RIM is then added again in place (0x4100c0) *(inferred)* |

No string names `miniglobal`, `subglobal`, a RIM `legal` or any of the
`*dx.rim` twins in `rims/` *(from the strings)*; `DX` (0x7463e4) is used
only for `LIVE%d:RIMSXBOX\live%ddx` *(from the code)*; `legal` (0x746730)
is a film's name, played with `biologo` and `leclogo` (0x5ff243 →
0x5f8260) *(not re-checked)*. So this program doesn't read them
*(inferred)*. Likewise `lips/` holds `global.mod`, `legal.mod`,
`mainmenu.mod`, `miniglobal.mod` and `subglobal.mod`, and only
`LIPS:%s_loc` and `LIPS:localization` are named *(from the strings)*: not
read *(inferred)*. `_adx` (0x7358e0) is only a module's
`RIMS:<module>_adx`; the install has no `_a` or `_adx` RIM.

## Streams and films

| Address | What |
|---|---|
| 0x5d95e0 | A sound's stream, opened by path, not through the containers. **Checked:** if one is open (+0) and the asked resref doesn't differ from its own (+0x9, 0x406c60 at 0x5d9610), it goes on with that one (0x5d8f40) and makes no path. Else the resref is kept folded (0x405f90) and the type (second argument) at +0x44; then music (fourth argument) `HD0:STREAMMUSIC\%s` (0x743efc); a voice (third) `HD0:STREAMWAVES\%s` (0x7427cc), or, for a name of 16 characters starting `n` or `N` whose second isn't `_`, `HD0:STREAMWAVES\%s\%s\%s` (0x7427e0) with its characters 2 to 6 and 7 to 12 as the folders (0x5d96c6 to 0x5d9717); else `HD0:STREAMSOUNDS\%s` (0x744f34); then resolved with the type (0x5d9779) *(from the code)* |
| 0x405459 | A film's name without a `:` (0x405436, 0x6f5e20) becomes `MOVIES:%s` (0x7357a0), resolved with type 0x80f, bik (0x405470) *(from the code)*. **Checked:** a name with a `.` doesn't get there: it's looked for first (0x405409 to 0x40542f), and `jne 0x4054ad` takes the name as the path as it is (0x5e2820), with no alias and no extension, to the open at 0x4054b2 and 0x4054e1 *(from the code)*. 0x6f5e20 is in the encrypted pages, `strchr` by its use *(inferred)*; the path is then from the working folder, the game's *(inferred)* |
| 0x5f7fd4 | `MOVIES:%s` again *(from the code)*; resolved later *(not traced)* |

The stream paths use HD0:, not the STREAMMUSIC or STREAMWAVES aliases
the ini sets, and STREAMSOUNDS has no alias *(from the code)*.
`streamwaves/globe/band01/NGLOBEBAND01000_.wav` fits the split. A stream's
name is a resref, so `streammusic/al_nt_dunwindlite.wav`, 17 characters,
can't be opened by that path *(inferred)*.

## What lies in more than one place

From the survey's index, case ignored:

| Places | Resources |
|---|---|
| The three world packs | 3,294 |
| `global.rim` and the key | 949 |
| `global.rim`, `miniglobal.rim` and the key | 704 |
| `globaldx.rim` and the key | 180 |
| A module's `_s.rim` and the key | 133 |
| `Override/` and each world pack | 75 |
| `chargen.rim` and the key | 30 |
| `global.rim` and a module's `_s.rim` | 9 |

By the lookup: Override's textures win over the packs (folders first);
`global.rim` over the key (RIMs before keys); a module's `_s.rim` over
`global.rim` (added later); `chargen.rim` over the key while it's there
*(from the code)*. Only one world pack is added at a time
*(from the code)*. `miniglobal.rim` and `globaldx.rim` aren't read
*(inferred)*.

## Open

- Whether 0x8cb504 at 0x4b0f70 is `CopyFileA`: the slot is filled by the
  protection, which isn't read.
- What writes 0x79a73c, if anything does through a computed address.
- What 0x41e1f0 does with `HD0:DIALOG`, and when the menus' deferred
  removals (0x40c750, 0x4162f0) run.
- Whether every short-lived folder add is paired with its removal.
- The order of the two packs after a change of quality, and the effect of
  a Texture Quality of 3 or below 0: read, not tried.
