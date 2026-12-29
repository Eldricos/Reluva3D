# Unreal Tournament 2003 Demo: unconfirmed items

What Reluva does that hasn't been checked against the running original.

## Read from the code, not seen running

- **Its parts.** Threads, the XP era's calls, MSVCR70 and DirectX 8
  come from `windows-needs`' scan of the program and its libraries.
  The era's GDI is there for `DrawTextA`, which `DrawTextW` goes by.

## Seen running, not traced in the code

- **Its screens.** What it shows (the intro, the menus, Instant
  Action's list, the match on DM-Antalus) is as Reluva ran it. It
  hasn't been compared with the demo on Windows XP.
- **The mouse.** The pointer moves by DirectInput's motion times the
  menu's sensitivity (`MenuMouseSens=1.25` in its settings). That's the
  demo's own reading of the mouse. Whether Windows XP's mouse speed
  would scale the motion first isn't known.
- **A dialog at the start.** The demo shows a dialog without a title or
  any text as it starts, not waiting for an answer, and goes on. What
  it's for hasn't been traced.
- **The memory it needs.** At 64 MB there's no room for the program.
  512 MB is enough; less hasn't been tried.

## Inferred

- **`SetKeyboardState`.** The demo calls it as its window takes the
  focus. Keeping only each key's top bit is enough for it
  ([the stand-ins](../../../../common/x86/windows.md#windows-xps-calls-providexpcalls)).

## Guessed

None yet.

## Settled

None yet.
