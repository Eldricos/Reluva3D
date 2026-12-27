# GNU Unifont, code page 437

The IBM PC's 256 characters as GNU Unifont draws them, for the VGA's
text modes and the BIOS's fonts (`src/emulation/pc/cp437_font.h`):
`cp437.inc` holds them in 8 by 16, 8 by 14 and 8 by 8 cells.

GNU Unifont is by Roman Czyborra, Paul Hardy and its other contributors,
<https://unifoundry.com/unifont/>, under the GNU General Public License,
version 2 or later (see `LICENSE`; Debian's copyright file for the
package states its authors). Reluva, under version 3 or later, takes it
under version 3. Unifont's own releases add the GNU font embedding
exception, which Reluva doesn't need.

`cp437.inc` is made by `tools/unifont-cp437.py` from Debian's package
`fonts-unifont` 1:15.1.01-1build1, which builds Unifont 15.1.01. It is a
cut-down version of the font: the 8 by 16 cells are Unifont's own
pixels; the 8 by 14 ones leave out its two top rows; the 8 by 8 ones
merge its rows in pairs. The box-drawing, shade and block characters
(B0h to DFh) are left empty, and Reluva draws those itself.
