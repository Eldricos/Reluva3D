# Reluva: the Mods window

A player's guide to playing games with mods in Reluva. How it works
inside, and what each game supports, is in
[common/content-system.md](common/content-system.md).

## What it does

Select a game in the library and press **Mods...**, beside **Start**.
The window lists the game's official content (its patches and
expansions) and the mods you've added, and keeps them in **profiles**:
each profile is a set of mods in an order, with its own saved games and
settings. **Start** plays the profile chosen at the top of the window.

The game's own files are never changed. Mods are read over them as the
game plays, and what the game writes under a profile goes to that
profile's folder. Every game in the library has mods but Birth of the
Federation and New Worlds.

## Profiles

The **Profile** list at the top chooses what **Start** plays:

- **Vanilla (No Mods)**: the game as it came, with its own saves.
- **New...** makes an empty profile; **Rename...** renames one and
  **Duplicate...** copies one.
- **Retire...** hides a profile you no longer use. Its saves are kept.
- **Export...** saves a profile to share. It names the mods and their
  order, not your folders, and each mod's package and signer where
  known. **With Links** also names the web page your browser said each
  package came from.
- **Import...** makes a profile from one someone exported, using your
  copies of its mods. One you haven't got is shown: **Locate...** finds
  a mod you have elsewhere, **Add Package...** unpacks it once you have
  it, **Open** shows its page in your browser, and **Save for Later**
  keeps the import under *Unfinished imports* to **Continue** later.
  **Import Without Them...** makes the profile without the missing mods.

## Official content

The game's patches and expansions are kept apart from its folder, as
**releases** each profile chooses from the **Release** list: the game as
it came, or with a patch, or with an expansion. *Without a mod profile*
has its own choice, for Vanilla.

- **Apply Patch...** and **Add Expansion...**, beside **Mods...** in the
  game's details, add a patch or an expansion this way. Reluva reads the patch's
  installer (Elite Force's 1.2 patch, Orient Express's Patch 1) or its
  files (Clue's 2.2 patch) and never runs it.
- **Keep Them as Releases** is offered when the game's folder was
  patched before (by an older Reluva, or by the game's own installer):
  the patch becomes a release of its own, so the game as it came can
  still be played.
- **Take Them as Mods** is offered when the game's folder holds mods of
  its own (an Elite Force mod's folder, say). A profile leaves them out
  until they're taken.

## Adding mods

Under **Community Mods**:

- **Add Mod Folder...** uses a mod from the folder it's in. Nothing is
  copied or changed.
- **Add Mod Package...** unpacks a mod's `.zip`, `.7z` or `.rar`, or an
  installer that unpacks itself, into Reluva's own mod folder. The
  package is read, never run. If its files could go more than one way,
  Reluva asks where each goes.
- **Keep a Patched Copy's Changes...** compares a copy of the game
  changed outside Reluva (an old install with a mod copied over it) with
  the game, and keeps what differs as a mod. The game's own programs,
  your own files (a CD key, settings) and files the system writes are
  left out, and the window lists them.
- **Refresh** looks at the mods' folders again. A mod whose folder has
  moved can be found with **Find...**.
- **Share Identical Files** lets identical files in Reluva's own mod and
  release folders share disk space, on a disk that can (Btrfs, XFS,
  APFS). Your own mod folders aren't touched.

Select a mod to see its details: where it came from, its package's
SHA-256, who signed it, **Your note** (**Save Note**), **Open Folder**,
and **Remove from List**, which forgets the mod once no profile uses it
and leaves its folder alone. A mod whose package is signed shows its
signer. If a later package is signed by someone else, you're warned:
**Accept New Signer** only once you're sure it's the mod's author.

## Choosing and ordering mods

- The box beside a mod turns it on or off in the selected profile.
- **Load order**: a mod's files replace those of the mods below it.
  The arrows move a mod up or down. When the mods' own requirements
  suggest another order, **Use This Order** takes it.
- **Conflicts** lists the files more than one mod has, and whose copy
  plays. Choose another mod's copy, or **The Game's Own**, for any of
  them; the choice stays with the profile.
- A mod that needs another, or can't be used with one, says so.
- **Runs as the Game**: a mod that is a game of its own (an Elite Force
  mod with its own game code) plays in place of the game. **Run the Base
  Game Instead** goes back.
- **Settings...**, on a mod with a script, shows the script's settings
  for the profile.

## Playing in another language

A translation of the game's text is added as a mod is, with **Add Mod
Folder...** or **Add Mod Package...**. It is chosen under **Language**,
not with the box beside a mod: **The Game's Own Text**, or one of the
translations, for the selected profile. Beside it, how many of the
game's lines it translates, and how many are out of date (the game's
English changed since; those are shown in English). A profile you share
takes its translation with it.

- **Which games**: Murder on the Orient Express, And Then There Were
  None, Star Trek Generations, Harbinger, Clue, The Fallen, Jedi Knight,
  Mysteries of the Sith, Elite Force, Midtown Madness 2, LEGO Alpha
  Team, Ultimate Yahtzee, Need for Speed III and Need for Speed II SE.
  Another game says *This game can't show a translation yet*, and a
  profile that chooses one for it doesn't start.
- **Scripts**: a translation can be in the Latin letters of Western and
  Central European languages, in Cyrillic or in Greek. Letters a game's
  fonts lack are made for it, from the game's own letters or from a
  font the translation brings.
- **Subtitles**, beside Language: **The Game's Way** (on when the
  translation has them), **Off**, **On**, or **On, With Who Speaks**.
  They show spoken lines over the game where the game shows none itself.
- **What you type** (a name, a save's name, chat) comes in the
  translation's letters, from your own keyboard layout. A game that keeps
  a name in its own letters may still refuse it: Jedi Knight and
  Mysteries of the Sith refuse a player's name with letters their
  European releases don't have.
- Not translated: text in pictures, and the voices.

How to make a translation:
[translation.md](common/translation.md#the-translators-tools).

## Starting with mods

- **Code a mod brings** (a patch to the game's program, a script) is
  listed when the game starts, with what it asks to do. **Run Their
  Code** lets it run for this start only; **Start Without It** plays
  the mods' files without it. Reluva never runs a program or DLL a mod
  brings.
- **Start in Safe Mode**, beside **Start**, plays the game with no
  profile and its own saves, to see whether the mods are the cause of a
  problem. After a start with mods that didn't end well, Reluva offers
  **Safe Mode** or **Start with the Mods**.
- **Network play**: with **Network Play: Only Players with the Same
  Files** on, among the game's settings, a game with network play turns
  away a player whose mods differ; without it, both players are told.
- **Continue Game** and the saves list show the selected profile's
  saves. Key bindings and gameplay settings made under a profile are
  that profile's.

## When something goes wrong

- *Missing from this profile*: a mod the profile uses isn't found. It's
  left out of every start until it is: **Find...** it, or add it again.
- *These mods can't be used together*: two mods the profile uses
  conflict by their own say. Turn one off.
- *The saved choice can't be used*: the profile chose a release or a
  mod that is gone. Choose again.
- A game folder reached through a symbolic link is refused, and the
  message names where the link leads: add that folder instead.
