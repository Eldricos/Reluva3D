# EA's car installers for Need for Speed III

## What it is

The self-extracting installers EA gave Need for Speed III's downloadable
cars in: a small Windows program ("NFS 3 Self-Extracting Installer",
built with Borland C++ 1998), then the car's files, as they are. The
program finds the game through its App Paths key in the registry, makes
a folder for the car in `gamedata\carmodel` and copies the files into
it. Reluva reads them without running the program, as it reads every
mod's package: the content layout of Need for Speed III places the car
in a folder the player names ([content-system.md](content-system.md)).

## What Reluva supports

`common/ea_car_installer.cpp` (`EaCarInstaller`, `isEaCarTable`). The
package readers tell one by its table (`findContentArchive`, format
`kEaCar`), and the Mods window's Add Mod Package takes it as any other
package. A showcase's installer, which adds to a car already installed,
is refused with a message: the folder it goes in is the car's whose
serial number it names, which the layout doesn't know.

## The format

1. **The program**, 0xf600 bytes in the Ferrari 456M GT's; its sections
   end there.
2. **A header at 0xf600**, where the program reads it (0x401305), of
   three 32-bit numbers, little endian:
   - what it installs: 0 a showcase, anything else a car (0x4013ca
     shows "Installing car..." for non-zero);
   - the car's serial number: the one its front-end files
     (`fedata.<language>` in `car.viv`) have at 0x18, which the program
     compares with each car's already installed to find the one to add
     to (0x401754; the comparison's own reading of the number at
     0x401c7c is seen, not traced);
   - how many files follow.
3. **An entry for each file**, 16 bytes: its size (32 bits), then its
   name, 12 bytes, ended by a NUL unless it's all 12 (the program copies
   up to 12 letters after the car's folder and a `\`, 0x4014c5).
4. **The files, end to end**, in the entries' order, as they are, no
   compression and no checksum (0x401444, copied 512 bytes at a time).
   The last ends the installer.

A car's folder is new: the first of `0000`, `0001`, ... (four
hexadecimal digits) that doesn't hold a file the program can make
(0x4016e8), unless a car with the same serial number is there already,
whose folder it writes over. Reluva never makes such a folder; the
player names the car's folder as for any other car mod.

What Reluva checks before it calls a file one: a Windows program whose
sections end at 0xf600, one to 256 entries there, each with a name of
plain letters and none of `/`, `\` or `:` (or `.` or `..`, which would
leave the car's folder), and sizes coming to the installer's end,
exactly. A file's bytes are read once when the installer is opened,
and checked against their SHA-256 when they're unpacked.

## Sources and checks

- **Worked out** from the program of the Ferrari 456M GT's installer,
  `456g_e.exe` (1,732,459 bytes, SHA-256 `e901f84b...`), with the
  addresses above: from the code, unless marked.
- **Checked on** that installer: three files, `car.viv` (1,433,603
  bytes), `CAR3D.BNK` (175,012) and `ocar3D.bnk` (60,808), serial
  number 25, coming to its end; `car.viv` is a BIGF archive whose
  `fedata.eng` has 25 at 0x18. The game read it under a profile
  ([T65](translation.md#t65-a-real-mod-2027-01-01)).
- **Confidence:** from the code unless marked, and confirmed on that
  one installer.
- **Tests:** `common.unit.ea_car_installer`, with installers made as
  above.
- **Not known:** whether EA's other cars' installers, and the
  showcases', have the same program. Only a table at 0xf600 is read, as
  this program reads it.

## Used by

- **`nfs`**: Need for Speed III's car mods
  ([content-system.md](content-system.md)).
