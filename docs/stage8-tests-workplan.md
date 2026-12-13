# Stage 8: launcher and Verify Game Files tests (temporary workplan)

Scope: stage 8 of the nine-stage launcher roadmap on launcher/library-details.
Remove this guide once the stage is accepted, after moving what lasts into
gameplay-integration.md and docs/DEVELOPMENT.md.

## Goal

What the library does with a player's games is tested without a window:
search, filters, favourites, collections, the list's order, Locate Game
and Scan for Games. Every engine's Verify Game Files is tested on a
made-up install, as Jedi Knight's already is.

## Where the branch stands

Audited December 2026:

- **Library logic:** search, filters, favourites, collections, sorting,
  locate and scan are written inside `Launcher` (`launcher_library.cpp`,
  `launcher.cpp`, `launcher_maintenance.cpp`), between ImGui calls and
  the launcher's members, so no test reaches them. The tests in
  `tests/gui/library_maintenance.cpp` cover the helpers that are free
  functions already (backup, restore, shortcuts, reports...).
- **Verify Game Files:** `tests/engines/sith/unit/detection.cpp` checks
  Jedi Knight's on a made-up install. The others are only checked to
  fail on an empty folder. Most engines' tests already build a made-up
  install (`makeInstall` and the like) that Verify can be run on.

## Work, in order

1. **Library view out of Launcher.** Search, filters, favourites,
   collections and the list's order move into `gui/library_view.h` as
   functions on the settings, with no change in behaviour; Launcher
   calls them. Then tested: search by name, each filter, favourites only
   and favourites first, a collection's members, renaming and deleting a
   collection across every game, and the order by each kind of column
   with blanks last.
2. **Locate and scan out of Launcher.** What Locate Game changes in a
   game's settings, and the folder walk Scan for Games makes, move into
   `maintenance::` with no change in behaviour. Then tested on made-up
   installs: locate to the game, to another game, to a folder another
   target has; scan finding games in subfolders, not following links,
   leaving out games already added, and stopping when cancelled.
3. **Verify Game Files for every engine.** On each engine's made-up
   install: it passes, and a missing or damaged file of its release is
   named. Engines that only use detection get the pass and the missing
   case.

Each item ends with build, tests and the style tools, and its own commits.
No retail checks are needed: the tests run on every platform's CI.
