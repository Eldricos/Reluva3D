# Stage 5: engine-specific launcher capabilities (temporary workplan)

Scope: stage 5 of the nine-stage launcher roadmap on launcher/library-details.
Remove this guide once the stage is accepted, after moving what lasts into
gameplay-integration.md, src/gui/GAME_METADATA.md and the engines' pages.

## Goal

Every launcher feature whose answer depends on the game comes from that
game's engine, and every game gives an answer: it offers the feature, or it
says why not. The player can then tell a problem with their installation
from something Reluva hasn't done yet.

## Where the branch stands

Audited December 2026 against the project's eight-part feature list.
Done, needing nothing in this stage: search, filters, favourites,
collections, the three views, column choice with remembered widths and
sort, locate, scan, duplicate warnings, open game and save folders,
install size, library export and import, save backup and restore, the
details panel, compatibility labels, screenshots and gallery, controller
profiles, remapping, cursor confinement, borderless fullscreen, game window
memory, audio device choice, context menus, resizable details, themes,
scaling, launcher window memory, tray, last selection, remove confirmation,
desktop shortcuts, portable mode, multiple library folders.

What each game offers today:

| Game | Continue | Pause | FPS cap | Verify |
|---|---|---|---|---|
| mm2 | no | yes | 120 | detection only |
| motoe | yes | yes | 60 | detection only |
| attwn | no | no | no | detection only |
| botf | no | menus | 60, menus | detection only |
| clue | yes | yes | 60 | detection only |
| stvef | yes | yes | 120 | detection only |
| legoalphateam | no | yes | no, reason given | detection only |
| newworlds | no | no | no | detection only |
| nfs2se, nfs3 | no | yes | no, reason given | detection only |
| jk, mots | no | yes | no, reason given | detection only |
| stgenerations | yes | yes | no, reason given | detection only |
| ds9harbinger | yes | yes | 60 | detection only |
| ds9fallen | yes | yes | 120 | detection only |

## Work, in order

1. **Say why a feature is missing.** A game without Continue Game or manual
   pause gets a reason, as `fpsRestriction` already does for the frame cap,
   and the details panel's capabilities list shows it. Reasons are the
   engine's facts (a hosted program keeps its own save menu; only menus are
   implemented), not guesses.
2. **Continue Game where the save is ours to read.** Review jk, mots, nfs3,
   nfs2se, mm2, legoalphateam and botf: offer it only where the engine can
   find the newest save and start the game in it without touching the
   game's program; otherwise item 1's reason. Each one documented in its
   save format's page and tested with a made-up save.

   Findings so far: mm2 has no saved games, and botf's play after a new
   game's setup isn't implemented, so both keep item 1's reason.
   legoalphateam keeps each Adventure's mission in `Game.txt`; resuming
   one means driving its own menu. jk and mots write `.jks` saves whose
   header is known (`formats/jks.md`), so the newest can be listed, but
   no way to start the hosted program in one is known: no command-line
   option for it is recorded, and calling the loader (`0x4dab70`)
   needs the code path from *Load Game* traced first; the maintainer
   knows of no load command either. nfs3 and nfs2se have no saved games
   that can be loaded (the maintainer). Closed with item 1's reasons.
3. **Verify Game Files per engine.** Replace detection-only checks with each
   engine's own: the files it needs to run, and that its archives open and
   their directories parse. File names, sizes and structure, and hashes
   only as detection already uses them; no data from retail files.
   Results name each missing or damaged file. A unit test per engine on a
   made-up install.

   Done (common/verify.h): sith, idtech3, age, botf, stgenerations, nfs,
   netimmerse, unreal and newworlds check their release's files and open
   each archive they read (every file read back for gob, zip, ar, viv and
   pac; header and directory for Unreal packages and New Worlds' cat).
   awe and clue keep detection's check: motoe's files are loose, and
   Clue's `.res` names both its resource drives and the RESI file
   `dialogInfo.res`, which a drive's reader refuses. stharbinger keeps it
   too: its archives are read from the discs through `.lst` lists, with
   disc 2 optional. Moving a game verifies the copy, so these run there
   too.
4. **Compatibility review.** Recheck each game's status and notes against
   what now works (Stage 4 acceptance, item 2); add the two values in use
   but undocumented, `viewer_only` and `diagnostic`, to GAME_METADATA.md.

   Done (December 2026), against each game's own docs, with the
   maintainer: attwn to playable (a new game to the credits, all four
   endings), mots to playable (the same evidence as jk), botf to
   detection_only (no game starts after setup), mm2 to partial (no
   playthrough by hand recorded); harbinger's and nfs3's notes made
   exact. None is complete: no game's docs record a whole playthrough by
   a person in Reluva.
5. **Known issues and supported features.** Each record may name its
   engine's docs page; the details panel links to it. The supported-features
   list is built from the capabilities, not free text.

   Done: `known_issues` names each game's KNOWN_DIFFERENCES.md and the
   details panel's Known issues button opens it on the project's site
   (docs aren't installed with Reluva). The capabilities list adds the
   game's own controls menu, from Stage 4's groups.
6. **Manual availability.** The engine lists where its game's manual lives
   in an install (a PDF, a help file); the details panel shows "Manual" and
   opens it when found. Nothing bundled.

   Done: `MetaEngine::documents` names what an install may hold, and the
   details panel's Installation section lists what's there, opened by
   the platform's viewer, or named with where Reluva shows it. Only
   documented files so far: mm2's `MM2HELP.HLP` (its menus' Help), botf's
   `tutor1.pdf` and `readme.doc`, newworlds' `Readme.txt`, stvef's web
   help (`Extras/Help/Help/Default.htm`, the maintainer's install).
   Others wait for the maintainer's list of what each install holds.
7. **Metadata gaps.** Fill ESRB, maximum players and languages where a
   source can be cited in the record; leave the rest empty, as the guide
   says.

   Done (December 2026): ESRB from the ESRB's own pages for ds9fallen,
   ds9harbinger, nfs3, botf, clue, legoalphateam and newworlds (each
   cited in its record); maximum players from our docs for nfs2se,
   newworlds and clue; languages from the releases our docs record.
   Still blank, no source found: ESRB for nfs2se (only Need for Speed
   II's listing) and stgenerations; maximum players for mm2, botf,
   stvef, nfs3, jk and mots.

Each item ends with build, tests and the style tools, and its own commits.
Retail checks by the maintainer where a step reads or starts real games:
items 2, 3 and 6.

## Left for later stages

Stage 6 (desktop integrations): Start menu and applications-folder entries;
a macOS app bundle instead of a `.command` script; Discord presence needs an application id in release builds;
update checks need libcurl in release builds. Launching a chosen game when
Reluva starts is off the roadmap for now, by the maintainer's decision.

Stage 7, by the maintainer's choice: a "date added" column (no add date is
stored); launcher shortcuts (Enter to start, Delete to remove, Ctrl+F to
search); per-game logs and a log viewer; a system information window; a
diagnostic report for bug submissions; reset one game's settings; a
developer mode switch in the launcher. Tests for search, filters,
favourites, collections, views, locate, scan and verify go with stage 8.
