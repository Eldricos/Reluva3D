# Stage 7: launcher additions, code quality and data safety (temporary workplan)

Scope: stage 7 of the nine-stage launcher roadmap on launcher/library-details.
Remove this guide once the stage is accepted, after moving what lasts into
gameplay-integration.md, docs/DEVELOPMENT.md and the README.

## Goal

The launcher additions the maintainer placed in this stage are in, and
then the whole branch's launcher code is reviewed: it never loses or
damages a player's data, and it reads as the coding guide asks.

## Where the branch stands

Audited December 2026:

- **Date added:** not stored; the library has Last Played and Time Spent
  Playing columns only.
- **Keyboard:** the library has a search box and nothing else; Enter,
  Delete and Ctrl+F do nothing in it.
- **Logs:** `reluva.log` in the data folder holds the last run only
  (`common/log.cpp` opens it with `"wb"`), Reluva's and every game's
  messages together. There's no viewer.
- **System information and diagnostic report:** none in the launcher. The
  Testbed has its own diagnostic export (F3), for input and timing.
- **Reset one game's settings:** only parts (bindings, calibration,
  column widths); nothing returns a game's whole section to defaults.
- **Developer mode:** a build-time switch, `RELUVA_DEVELOPER_KEYS`
  (`common/developer.h`), on by default; no switch in the launcher.
- **Size:** `src/gui/launcher.cpp` is about 6,000 lines.

## Work, in order

### Additions

1. **Date added.** Adding a game records `date_added` (Unix seconds); a
   library import keeps the record's own. A *Date Added* column, sortable,
   off by default as the other optional columns are. Games added before
   this show a blank, not a made-up date.

   Done: the column, the details panel's *Added to the library* line, and
   `date_added` among the keys a backup's restore leaves as they are.
2. **Launcher keys.** In the library: Enter starts the selected game,
   Delete opens Remove's confirmation (never removes by itself), Ctrl+F
   puts the cursor in the search box. None while a text field or a dialog
   has the keyboard. The keys are listed where the launcher's help is.

   Done: the keys work while the game list has focus and a row of it, or
   nothing, has the keyboard; Alt+Enter is left alone. The search box's
   hint names Ctrl+F, and the README's *Using Reluva* lists the keys.
3. **Per-game logs.** A run of a game writes its own log too:
   `logs/<target>/<date-time>.log` in the data folder, the newest few kept
   (five), the oldest deleted. `reluva.log` stays for the launcher.

   Done: `StderrLog::beginRun`/`endRun` copy stderr to the run's file as
   well, switching at a marker sent through stderr itself so nothing
   written before or after lands in it; `runLogPath`, `runLogs` and
   `pruneRunLogs` name, list and prune them, touching only files named as
   run logs. The audit was wrong on one point: the run before's
   `reluva.log` was already kept, as `reluva-previous.log`.
4. **Log viewer.** *View Logs* in a game's More menu: its logs, newest
   first, shown read-only in a scrolling window with a filter box and
   *Open Folder*, *Copy*. Large logs are read in a bounded size from the
   end.

   Done: *View Logs...* under More opens a Logs window: a run picked from
   the game's logs (newest first), a filter, *Refresh*, *Copy* (the lines
   shown) and *Open Folder*. Up to 4 MB from the end of a log is read
   (`readLogTail`), from a line's start; a longer one says only its end
   is shown.
5. **System information.** A window under Settings: Reluva's version and
   build options (developer keys, update checks, Discord), the system,
   SDL's video and audio drivers, the GPU and its Vulkan or Metal device,
   displays, controllers, the data folder and whether it's portable.
   *Copy* puts it on the clipboard.

   Done: *System Information...* beside the version in Settings opens
   a window of sections (Reluva, System, Graphics, Controllers) with
   *Copy* and *Refresh*. `gui/system_info` gathers it, without a window
   too, and `hideHome` writes the home folder as `~` for item 6. SDL
   names the system but not its release; Linux adds os-release's name.
6. **Diagnostic report.** *Save Diagnostic Report* writes one text file
   for a bug report: the system information, the chosen game's settings
   and detection result, and its newest log. Paths under the user's home
   folder are shown as `~`; nothing is sent anywhere. The file's location
   is shown, with *Open Folder*.

   Done: *Save Diagnostic Report* in a game's More (with the game) and in
   System Information (without) writes `reports/reluva-report-<date-time>.txt`:
   the system information, the game's merged settings, what detection
   finds in its folder now, the end of its newest run log, and the ends of
   `reluva.log` and `reluva-previous.log`. `hideHome` takes the home
   folder out with either slash and in any case. The result names the
   file and offers *Open Folder*.
7. **Reset a game's settings.** In More: returns a game's own settings to
   their defaults, after a confirmation that lists what stays: its
   identity and install path, play history, shortcuts recorded, saved
   games (never touched). Undone if saving the settings fails.

   Done: *Reset Settings...* in More. `maintenance::resetGameSettings`
   removes every key of the game's section but its identity and install
   (the keys a backup's restore keeps), favourite, collections and
   recorded shortcuts; the save is undone in memory if it fails, and the
   game's cached options and unsaved bindings are dropped.
8. **Developer mode.** A launcher switch (Settings, off by default) that
   shows the *Developer:* settings and lets the games' debug keys work. In
   a build without `RELUVA_DEVELOPER_KEYS` it isn't there at all, as now:
   player builds don't carry the debug keys (the maintainer's decision).

   Done: `developerMode()` (`common/developer.h`) is kDeveloperKeys and
   a switch, which `reluva` sets from `developer_mode` (off unless set)
   and the launcher's *Developer mode* checkbox changes at once; the
   engines ask it in place of the constant. The data viewer and the tests
   never switch it, so they keep the keys.

### Review

9. **Data safety.** Every launcher path that writes, moves or deletes the
   player's files, read against the rules: settings saved whole or not at
   all; an install, save or backup deleted only when Reluva made it or the
   player asked, after its copy is verified; recorded paths (shortcuts,
   portable paths, imports) checked before use; every failure leaves what
   was there. Covers add, remove, move, import/export, backup and restore,
   portable migration, shortcuts, screenshots and the new logs. Each
   finding fixed with a test, or recorded with the reason it stays.

   Done, fixed:
   - Shortcuts: removal deletes only a file in the desktop or menu folder,
     named "Reluva - ...", that is our kind of file (a `.lnk` header, a
     `[Desktop Entry]`, our bundle). Remove lists what it will delete and
     deletes it only once the settings are saved. A second shortcut is
     refused while the first exists; a failed save takes a new one back.
     Backup and restore don't carry shortcut paths.
   - Settings: written, flushed to disk, renamed into place, the folder
     synced. A switch, a game option, a favourite or a collection that
     can't be saved goes back to what it was and says so. Locate Game and
     the library folder list roll back whole on a failed save. After a
     portable move, settings are frozen until Reluva restarts.
   - Restore sets the old saves aside in a dot folder, so the game doesn't
     read them as saves.
   - The diagnostic report hides the account name as well as the home
     folder, and leaves out the launcher's own state.
   - Import and patch: a file written over is set aside until the whole
     plan has worked, so a failure or a cancel puts the game back as it
     was; a new import that fails leaves nothing. A plan can't name a file
     outside its folder. A move cancelled after its copy was published is
     recorded as moved.

   Kept as it is, on purpose:
   - Play time and window placement that fail to save stay in memory and
     go with the next save: dropping them would lose more.
   - Settings values lose spaces at either end on reload. Nothing that
     deletes trusts a value alone (the owner marker still decides).
   - The library's view (sort, columns, last game) is saved with the next
     save, not on its own.
10. **Code quality.** The coding guide's rules across `src/gui` and the
    launcher parts of `src/base` and `src/common`: comments, names, dead
    code, repeated code. `launcher.cpp` split along its windows (library,
    details, maintenance dialogs, settings, bindings) into files of their
    own, with no change in behaviour, the tests passing before and after.

    Done: `launcher.cpp` (6,300 lines) is now `launcher.cpp` (start-up,
    the main frame, adding games, icons), `launcher_details.cpp`,
    `launcher_library.cpp`, `launcher_input.cpp`, `launcher_settings.cpp`
    and `launcher_maintenance.cpp`, with what they share declared in
    `launcher_parts.h`; every line moved unchanged. A review of those
    files and the launcher's helpers then found:
    - Bugs, fixed: `reluva <target>` looped forever when the game's
      engine wasn't in the build; three of the "library busy" tests left
      out the portable migration; three input windows ignored the
      display scale; a long shortcut name could be cut mid-character.
    - Repeated code, each step now one helper: the saves folder, the
      personal-data overlap test, the folder picker, column widths,
      "save or put the settings back", the library filters, collection
      names, import folder names, working-folder names, and the JSON
      reader the update check and Discord each had.
    - Dead code, stale or repeating comments, private members in
      Doxygen, missing Doxygen in four headers, and `kEsrb`.

    Left as they are, each shorter to read in place than through a
    helper: the three library views' row handling (each view lays its
    rows out differently), the wheel calibration's resets of its state,
    the Discord exchange's three receive loops (each answers its own
    step), and the small `setting` and `meter` lambdas.

Each item ends with build, tests and the style tools, and its own commits.
Retail checks by the maintainer on Windows for items 1 to 8.

## Left for later stages

Stage 8: tests for search, filters, favourites, collections, views,
locate and scan, and per-engine Verify Game Files tests on made-up
installs beyond Jedi Knight's.
