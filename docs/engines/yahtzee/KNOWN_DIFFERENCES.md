# Ultimate Yahtzee: known differences from the original

## By choice

None yet.

## Bugs fixed

None yet.

## Not yet as the original

The dialogs and scorecards use Reluva's bitmap glyphs with proportions
based on Windows 95 captures. Individual letter shapes, line breaks
in long captions and window decorations can differ.
Save and Load show the game's `.yat` files in a single Reluva save
folder. Help's **Save for Print** saves printable HTML with illustrations
for opening in a browser.
CD music uses numbered WAV files extracted from the player's disc or
already-ripped MP3s.
[Windows Help](systems/help.md) · [Audio](systems/audio.md)

## Additions outside the game

**Import Game…** accepts the disc image or its loose files. Choose
English, French or German when the source offers multiple editions.
A CUE/BIN import also extracts the CD audio tracks for playback.

If a game mode asks for the CD, the prompt offers to return to the title
screen. The French and German editions use their retail message with
**Retour** or **Zurück**. The English prompt points to the disc folder
and offers **Back**.

Reluva has [achievements](systems/achievements.md) of its own for the game.

`reluva-tool yahtzee files <game folder>` lists the files in a copy of
the game.

The [retail startup probe](TESTING.md#tracing-startup-in-reluva) traces
the original executable in Reluva and can save a diagnostic frame. It
runs headless, with audio devices unavailable.
