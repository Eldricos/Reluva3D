# Wheel of Fortune 2003: known differences from the original

Where Reluva knowingly differs from the original game. What may differ but
hasn't been settled goes in [UNCONFIRMED.md](UNCONFIRMED.md).

## By choice

- **No CD needed:** the game's setup leaves its movies on the CD, and
  the game reads them from there; an import copies them into the game's
  folder instead, so it runs without the CD
  ([game-files.md](systems/game-files.md#in-reluva)).
- **No product registration:** `INF1.exe`, which setup installs, isn't
  imported.

## Bugs fixed

None yet.

## Not yet as the original

- **No voice for Vanna:** her GSM 6.10 sounds need the audio codecs,
  which the emulator answers it hasn't yet, so the game goes on without
  them ([hosting.md](systems/hosting.md#in-reluva)).
- **Text in Reluva's font:** the fonts the game asks for aren't read;
  what it draws through GDI is in Reluva's built-in font.

## Additions outside the game

None yet.
