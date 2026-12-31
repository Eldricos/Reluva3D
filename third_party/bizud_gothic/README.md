# BIZ UDGothic

A Japanese typeface whose half-width letters are half as wide as its
full-width ones, for Windows' MS Gothic. By Morisawa,
<https://github.com/googlefonts/morisawa-biz-ud-gothic>, under the SIL
Open Font License 1.1 (see `LICENSE`; the font file also carries its
notices).

The font itself isn't here: at 4.7 MB it's too big for the repository, so
the build downloads `BIZUDGothic-Regular.ttf` of version 1.051 as it does
SDL, checks its SHA-256 (`CMakeLists.txt`) and builds it in, unchanged
(`src/graphics/standard_fonts.h`), for games that draw their text in a
Japanese typeface of Windows, which can't be given away.
