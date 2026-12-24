# The Fallen: fonts

> **Status:** decoded · **Code:** `src/engines/unreal/formats/font.cpp` · **Checked on:** the retail release, every one of Engine.u's fonts · **Confidence:** confirmed unless marked

## Overview

Font objects are exports of the packages; The Fallen's HUD draws with
them ([systems/hud.md](../systems/hud.md)).

## Layout

A Font object is pages of characters, each page a texture with the
characters drawn on it:

| Type | Meaning |
|---|---|
| properties | see [package.md](package.md) (none on The Fallen's) |
| compact | how many pages |
| per page: compact | its texture, an object reference (The Fallen's are inside the font: `Hud_Font_Med_Light_Blue_Import.Texture7`) |
| per page: compact | how many characters |
| per character: 4 × i32 | its rectangle on the texture: start U, start V, width, height in texels |
| i32 | characters a page holds (256) |

## Behaviour

A character's page is its code over that number, its rectangle the
remainder's. The Fallen's fonts are one page of 256, most of them
unused (zero-sized). The textures are 8-bit with a palette, the letters
drawn on colour 0, which is see-through though the textures aren't
marked masked. Their colours are drawn in: the HUD's orange, gold,
purple and blue fonts are separate fonts.

## In Reluva

`formats/font.cpp` reads them; the HUD's canvas draws with them
([systems/hud.md](../systems/hud.md)). A letter past ASCII a font
hasn't got is built of its own (`fontLetters`: its letter and an
accent, in its colours, with room above its capitals, drawn raised so
its letter stands where the font's own do), and a Font of the same
name in a pack's `Textures/TranslationFonts.utx` is drawn in place of
the game's ([translation.md](../../../../../common/translation.md#the-fallen)).
`reluva-tool unreal fonts` lists the letters each font draws, or draws
some, own or built.

Of the HUD's fonts (counted with `unreal fonts`, 2026-12-24): the
Tiny, orange, gold, purple and modulated ones have ASCII, some without
`~`, and one Latin-1 letter; the Small and Med blue ones, the numbers'
and BigFont capitals only (63 letters, no `` _ ` a-z { | } ~ ``); the
Large ones 59; SmallFont Latin-1 (190), MedFont 96. UWindow's
(Tahoma, UTFont) have all 256. None of the HUD's has a letter in
0x80-0x9F.

## Sources and checks

- **Where the facts come from:** as for [package.md](package.md).
- **How it was checked:** on The Fallen (October 2026), every one of
  Engine.u's fonts reads to its end.
