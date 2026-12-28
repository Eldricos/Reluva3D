# Liberation fonts

Typefaces with the widths of Windows' own: Liberation Sans for Arial,
Liberation Serif for Times New Roman. By Red Hat and Google,
<https://github.com/liberationfonts>, under the SIL Open Font License 1.1
(see `LICENSE`; each font file also carries its notices). Only
`LiberationSans-Regular.ttf`, `LiberationSans-Bold.ttf` and
`LiberationSerif-Regular.ttf` are included, unchanged, from Debian's
package `fonts-liberation` 1:2.1.5-3, which builds version 2.1.5.

They are built into Reluva (`src/graphics/standard_fonts.h`), for games
that draw their text in a typeface of Windows, which can't be given away.
Don't edit or cut them down: a changed font may not keep the name.
