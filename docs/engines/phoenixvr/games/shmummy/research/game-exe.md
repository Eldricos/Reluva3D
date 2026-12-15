# The Mystery of the Mummy: game.exe's addresses

> **Working notes**, kept as they were written; not a reference page. See
> [README.md](README.md).

Read from a disassembly (`objdump -d -M intel game.exe`).

## Pictures (.vr)

| Address | What |
|---|---|
| 0x4460a0 | Loads a panorama: finds HEAD (or 0x12fa84ab), then STWP (or 0xa0b1c200); reads the quality and the size, mallocs, reads, calls the decoder (0x4508f0 when the display is 15-bit, 0x452020 otherwise) |
| 0x446320 | The same for a still: STPC (or 0xa0b1c400); decoder 0x452460 / 0x453b90 |
| 0x4465e4.. | The ANWP readers |
| 0x452020 | Panorama decoder, 16-bit 5-6-5: 768 strips of 32 blocks, 0x1000 bytes of output per strip |
| 0x453b90 | Still decoder: 60 strips of 80 blocks |
| 0x44f110 | Builds the colour tables (1.402, -0.71414, -0.34414, 1.772 × 65536, for -128..127) and the IDCT's last step's table at 0x48f4f4 (index -0x1fe0..0x1fe0: trunc(v/16)+128 kept to 0..255, -128) |
| 0x44f210 | Quality to scale, IJG's way, into 0x48f2f0 |
| 0x44f260, 0x44f2c0 | Scale JPEG's luminance (0x484a18) and chrominance (0x484b18) tables, kept to 8..255, into 0x48f3f4 and 0x48f2f4 |
| 0x44f320 | Times the AAN scales (0x484918), >> 13 |
| 0x44f380 | Resets the bit readers: coefficients' (mask 0x49f3f8, index 0x49f3fc), DC's (0x49f404, 0x49f408), the symbol index 0x49f400 |
| 0x45b4f0 | Huffman: counts (0x45b0e0), tree (0x45b160), symbols (0x45b4a0, a bit from 0x45b380) into 0x49f40c until symbol 256 |
| 0x44f3b0 | One block's three planes: DC (8 bits from 0x963f50's stream), then symbols and bits (0x963f4c's stream), zigzag at 0x484818 |
| 0x44f870 | AAN IDCT, columns then rows, results through the table at 0x497474 |
| 0x450b10 | Colour: a panorama block's 64 pixels into three 16.16 planes, 256 wide (B at 0x963f54, G at 0x969954, R at 0x96f354) |
| 0x452680 | The same for a still, 640 wide |
| 0x44ffb0 | A strip's planes kept to 0..0xff0000 and written as 5-6-5 with error diffusion, the error going on to the next strip through 0x965f54, 0x96b954, 0x971354 |
| 0x44fd60 | The same, 5-5-5 |

## Strings

- "Phoenix VR 1.8p - (c) 2002 4X Technologies"
- "Dct.dll - (c) 2001 4X Technologies", "The module dct.dll need %d bytes
  to continue": the codec, linked in
- "4xm_sdk.lib", "Packed with 4xmovie v. 1.0.0" (in the movies): the
  movies' library, linked in
- zlib 1.1.3's copyright lines
