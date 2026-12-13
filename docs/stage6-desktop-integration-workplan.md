# Stage 6: desktop integrations (temporary workplan)

Scope: stage 6 of the nine-stage launcher roadmap on launcher/library-details.
Remove this guide once the stage is accepted, after moving what lasts into
gameplay-integration.md and docs/DEVELOPMENT.md.

## Goal

A game added to Reluva can be started from the desktop the way any other
program is, on Windows, Linux and macOS alike, and a build says plainly
which of the optional integrations it has.

## Where the branch stands

Audited December 2026 (`src/gui/desktop_integration.cpp`):

- **Desktop shortcut** per game: Windows `.lnk`; Linux `.desktop`, without
  an icon; macOS a `.command` shell script, which opens a Terminal window
  rather than starting like an app. Never overwrites a file.
- **Start menu or applications menu:** none.
- **Portable mode, multiple library folders:** done.
- **Discord presence:** complete and opt-in, but compiled in only when the
  build is given `RELUVA_DISCORD_APP_ID`, a Discord application's id that
  the project doesn't have yet.
- **Update checks:** compiled in only when CMake finds libcurl; the CI's
  Linux job doesn't install it, and there is no release pipeline in the
  repository.
- Launching a chosen game when Reluva starts is off the roadmap for now,
  by the maintainer's decision.

## Work, in order

1. **One shortcut writer, tested.** The shortcut code takes the folder it
   writes to, so a unit test can check each platform's file on a temporary
   folder: the program, the target, the name made safe, nothing
   overwritten.
2. **Menu entries.** *Add to Start menu* (Windows: the user's Start menu
   Programs folder, a `Reluva` folder in it), *Add to applications*
   (Linux: `$XDG_DATA_HOME/applications`, `reluva-<target>.desktop`;
   macOS: `~/Applications/Reluva`). Removing a game from the library
   offers to remove the entries Reluva made for it, and only those.

   Done: *Add to Start Menu* / *Add to Applications Menu* under More,
   beside the desktop shortcut. Each shortcut made is recorded with the
   game (`desktop_shortcut`, `menu_entry`; not carried by a library
   export), and Remove offers to delete those files, a file only. Entries
   are named as the desktop shortcut is ("Reluva - <game>"), not
   `reluva-<target>`.
3. **Icons.** The Linux entries name the game's icon (the launcher's
   cached copy, written out as a PNG); Windows takes it from the program's
   own icon as now.

   Done: the Linux entries name the launcher's cached PNG of the game's
   icon, when there is one. A Windows `.lnk` can't name a PNG, so the
   PNG is written beside it as a one-image `.ico` (`writeIconFile`) and
   the shortcut names that. A macOS bundle keeps the system's icon: it
   would need an `.icns` file.
4. **A macOS app.** The desktop shortcut and the applications entry are a
   small `.app` bundle (an `Info.plist` and a script that starts Reluva
   with the target) instead of a `.command` file. Checked by the CI's macOS
   job's tests; started for real by the maintainer, if a Mac is at hand.

   Done: `writeAppBundle` writes "Reluva - <game>.app" with an
   `Info.plist` and `Contents/MacOS/launch`. It builds on Linux too, so
   the Linux tests check the bundle's files. Remove deletes a bundle only
   while it holds nothing but those files and Finder's `.DS_Store`.
5. **Say what a build has.** CMake's summary and the launcher's About say
   whether update checks and Discord presence are built in, and why not;
   DEVELOPMENT.md says how to turn each on. The Discord application id
   waits on the maintainer registering one.

   Done: configure prints `Reluva update checks:` and `Reluva Discord
   presence:` lines saying on or off and why, and warns on an id that
   isn't a number. The launcher's settings give the player the same
   reason. DEVELOPMENT.md has a section on both, and the README's build
   options list them.

Each item ends with build, tests and the style tools, and its own commits.
Retail checks by the maintainer on Windows and Linux for items 2 to 4.

## Left for later stages

Stage 7, by the maintainer's choice: a "date added" column (no add date is
stored); launcher shortcuts (Enter to start, Delete to remove, Ctrl+F to
search); per-game logs and a log viewer; a system information window; a
diagnostic report for bug submissions; reset one game's settings; a
developer mode switch in the launcher.

Stage 8: tests for search, filters, favourites, collections, views,
locate and scan, and per-engine Verify Game Files tests on made-up
installs beyond Jedi Knight's.
