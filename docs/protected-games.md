# Games with copy protection

Many games of the late 1990s and 2000s won't start unless a copy
protection (SafeDisc, SecuROM and the like) finds the original disc. This
page says which ways of running them Reluva could take, the rules
proposed for running a protected program, and what the x86 emulator is
missing for it.

> **Status:** a proposal. Nothing here is built, and the project hasn't
> adopted the [proposed rules](#proposed-rules). It isn't legal advice:
> the [questions for a lawyer](#questions-for-a-lawyer) have to be answered
> before any of it is.

It's about a player running a game on their own computer. Running games on
a server for other people raises licensing and copying questions of its
own, and isn't covered.

## The ways to run one

In order of preference:

| Way | What runs | Legal position | In Reluva |
|---|---|---|---|
| Reimplement the engine | None of the protected program; only the data files are read | Strongest | Done for [Birth of the Federation](engines/botf/README.md) and [Midtown Madness 2](engines/age/games/mm2/README.md) |
| An unprotected official release | A release or patch the publisher put out without the protection | Strong, once it's confirmed official | Any hosted engine could |
| The original disc | The protected program, its protection unchanged, checking the real disc in a real drive | Good arguments, but no ruling on this case was found | Not built |
| A backup or disc image | The same, checking a copy | Risky: see [Backups](#backups) | Not to be built without legal advice |
| Getting round the protection | A cracked program, or one whose check is patched out or given false answers | Likely circumvention | Never |

For most games the first is the way to go. The protection usually covers
the program, not the data: both games in the table's first row are read
from their data files, with their programs still encrypted.

## The original disc

The idea is that Reluva stands in for the computer, not for the
protection. The game's own loader runs as it shipped, reads the real disc,
and decides for itself whether to start the game. Reluva never supplies an
answer the disc didn't give.

- **United States.** To circumvent is to "avoid, bypass, remove,
  deactivate, or impair" a protection, or to decrypt a work, "without the
  authority of the copyright owner" (17 U.S.C. 1201(a)(3)(A)). A
  protection that ran in full and passed the disc wasn't bypassed
  *(inferred)*. The exception for interoperability, 1201(f), is narrow,
  and this doesn't rely on it.
- **Canada.** Section 41.12 of the Copyright Act has an exception for
  making programs interoperable, widened in 2024 (S.C. 2024, c. 27). It
  was refused in *Nintendo v. Go Cyber Shopping*, 2017 FC 246, for devices
  mainly used to play pirated games.
- **European Union.** *Nintendo v PC Box* (C-355/12) leaves it to national
  courts to weigh whether a protection is proportionate, and what a device
  is mainly used for.

## Backups

Owning the original doesn't settle whether a copy of it may be run.

- **Making the copy.** Canada's exception for backups (section 29.24)
  holds only if no protection was circumvented to make it. The United
  States' (17 U.S.C. 117(a)(2)) allows an archival copy of a program, but
  says nothing about getting past a protection.
- **Running the copy.** The check is there to refuse copies. An image that
  passes has to imitate what marks the original disc, and a drive that
  imitates it gives the protection a false answer *(inferred)*.

So a protected image would be refused, even one the player made from their
own disc. This doesn't change how images of unprotected discs are
[imported](common/cd-images.md).

## Proposed rules

1. A protected program runs only with the original disc in a physical
   drive. If its check fails, the game doesn't start, and the player is
   told why.
2. No protection check is patched, skipped or given an answer that didn't
   come from the disc or the program's own files.
3. The decrypted program stays in the emulator's memory. Nothing saves,
   prints or exports it, `reluva-tool` and logs included.
4. Reluva ships no part of a protection: no drivers, keys or signatures.
   Whatever the program needs comes from the player's own copy.
5. Reluva is never described as a way round copy protection.
6. Cracked programs aren't used, to play or to study, as in the
   [Birth of the Federation](engines/botf/PLAN.md#decisions) and
   [Midtown Madness 2](engines/age/games/mm2/REVERSE_ENGINEERING.md#the-program)
   engines.

## What the emulator is missing

SafeDisc is the example, as the one Reluva's docs have looked at. What
its loader imports is on
[Birth of the Federation's page](engines/botf/formats/executable.md);
SecuROM and others would each need a study of their own.

| The loader needs | In `src/emulation/x86/` |
|---|---|
| To start the game's process and change it (`CreateProcessA`, `GetThreadContext`, `SetThreadContext`, `ResumeThread`) | One process only: `CreateProcessA` finds no program, and there are no thread contexts to read or set. `ResumeThread` is there for the program's own threads |
| To talk to its driver, `secdrv.sys` (`DeviceIoControl`) | Not stood in for |
| The driver itself, which runs in the Windows kernel | Programs run as ordinary ones; there's no kernel to load a driver into |
| Exceptions, which protections commonly use to detect debuggers *(guessed)* | `RaiseException` and `RtlUnwind` end the run |
| Raw reads of a physical disc *(inferred)* | Drives are folders on the host ([windows.md](common/x86/windows.md)) |

**The driver is the hardest part.** There are two ways to provide it:

- Run the player's own copy in the emulator, which needs a good part of
  the Windows kernel stood in for. This keeps to the rules.
- Write a replacement. A patch once offered to Wine did this for
  SafeDisc 1, returning fixed values to the loader's debugger checks. That
  is close to giving a protection false answers, so rule 2 would exclude
  it unless a lawyer says otherwise.

## Questions for a lawyer

1. Is running a protection unchanged, with the original disc, in an
   emulator free of circumvention where Reluva's contributors and players
   live?
2. Does it matter that the emulator stands in for the parts of Windows the
   protection inspects?
3. Could a replacement for a protection's driver be written, and shared?
4. Could a player's own backup ever be accepted, and on what evidence?
5. Do the simple CD checks Reluva already satisfies count as protection?
   A drive's label is set so that a game's check passes
   ([windows.md](common/x86/windows.md)), and Jedi Knight's check has the
   CD it asks for put in the drive from the player's copied files
   ([hosting.md](engines/sith/games/jk/systems/hosting.md)).

## If it goes ahead

1. Get the answers above, and record the decision here.
2. Choose one SafeDisc 1 game that can't reasonably be reimplemented, on
   an original disc a contributor owns.
3. Add what's missing in the order the loader asks for it, tested with
   small programs of our own, never a game's files.
4. Check that the original disc starts the game, and that no disc, another
   disc and a copy are each refused.

## Sources and confidence

**Confidence:** published for the law, and read from Reluva's code for the
emulator, unless marked. Read in December 2026.

| Source | How it was read |
|---|---|
| [17 U.S.C. 1201](https://www.law.cornell.edu/uscode/text/17/1201) and [117](https://www.law.cornell.edu/uscode/text/17/117) | The sections' text |
| Canada's Copyright Act, [29.24](https://laws-lois.justice.gc.ca/eng/acts/c-42/section-29.24.html) and [41.12](https://laws-lois.justice.gc.ca/eng/acts/C-42/section-41.12.html) | Search extracts only: check the current text |
| [*Nintendo v. Go Cyber Shopping*](https://gowlingwlg.com/en/canada/insights-resources/game-over-for-canadian-game-copier-and-mod-chip-seller) | Extracts of a law firm's summary, not the judgment |
| [*Nintendo v PC Box*](https://www.scl.org/3014-game-over-for-excessive-tpm-the-nintendo-ruling/) | Extracts of the court's press release and commentary, not the judgment |
| [The patch offered to Wine](https://list.winehq.org/hyperkitty/list/wine-devel@list.winehq.org/message/CE5JRNS4YEKJFRID3SUUARUZN5INFGWA/attachment/3/safedisc-dmca.diff) (2002) | A summary of what it does; none of its code is used |

**Not checked:** the United States' current exemptions (37 CFR 201.40),
whose text couldn't be read. The descriptions found are of games whose
servers have been shut down, not of disc checks.
