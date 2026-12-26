# Star Trek: Legacy: the interface and string tables (`.xml`)

> **Status:** partial · **Code:** `src/common/xml.cpp` · **Checked on:** 1.0, 1.1 and 1.2, all 73 files of each · **Confidence:** confirmed unless marked

## Overview

73 XML files: 47 in `ui/`, the interface's screens and panels; 20 in
`objectives/` and 1 in `campaign/`, for the missions
([missions.md](../research/missions.md)); and 5 at the top, the string
tables (`Dynamic_Localized_Strings_EN.xml`, `LabelMap_EN.xml`,
`Objectives_Localized_Strings_EN.xml`), `ControllerConfig.xml` and
`IntroMovies.xml`. The patches change 5 of the interface's:
`ui/graphicsSettings.xml`, `ui/ingameoptions.xml`, `ui/mainmenu.xml`,
`ui/controls.xml` and `ui/xBoxMultiplayer.xml`. What each element means
is for the interface's and the missions' pages; the program's XML reader
isn't traced.

## Layout

Plain XML 1.0, read by the [shared reader](../../../common/xml.md):

- Every file is well formed, its lines ending CR LF, with no byte order
  mark, DOCTYPE, CDATA section or processing instruction but the
  declaration.
- Attributes are in double quotes; 260 comments in all; the only
  references are `&amp;`, `&lt;` and `&gt;`.
- Four declare `encoding="windows-1252"`: the three string tables and
  `ControllerConfig.xml`. Only `Dynamic_Localized_Strings_EN.xml` has
  bytes above 127, so the others read the same in any of the encodings
  Reluva has. Those that declare none are read as Windows-1252, the
  program's code page *(inferred)*.
- 31 root elements' names; 30,712 elements in 1.0 and 1.1, 30,714 in
  1.2.

## In Reluva

- `xml::read` (`src/common/xml.h`) reads them, with
  `ReadOptions::defaultEncoding` Windows-1252.
- `reluva-tool stlegacy xml <game folder>` reads every XML file in the
  install, with each one's root, counts and depth.
- What the interface's elements do, and the string tables' ids, are for
  later: not read yet.

## Sources and checks

- **Where the facts come from:** the files themselves, every one read.
- **How it was checked:** `reluva-tool stlegacy xml` on 1.0, 1.1 and 1.2,
  in the game-files test's `data` step: all 73 of each read, none failing.
