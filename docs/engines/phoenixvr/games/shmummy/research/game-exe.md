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
| 0x452187 | Between strips: the ninth row of the planes, the error passed down, added into the first and cleared, before the dither |
| 0x4506a0 | A still's strip as 0x44ffb0, 640 wide (from 0x453b90) |
| 0x446890 | An animation's frame: its block places and coded blocks read, to 0x457450 |
| 0x457450 | A frame's decoder, a second copy of the codec (its tables 0x454740, symbols 0x456250, IDCT 0x455b30): each block coloured (0x454ca0) and dithered at its place, 0x454dc0 at 16 bits, else 0x455460; its planes 4 × 72 bytes a channel, calloc'd (0x457504) |
| 0x454ca0 | A frame block's colour in whole numbers << 16: R = Y + 8 Cr / 5, G = Y − Cb / 3 − 4 Cr / 5, B = Y + 2 Cb, Y + 128, each division toward zero |
| 0x454dc0 | A frame block's 5-6-5 dither: Floyd and Steinberg's 7, 3, 5, 1 / 16, even rows left to right, odd right to left, the right end's pixel passing nothing; nothing from block to block |

## Movies (.4xm)

The 4xm SDK, linked in. The player is a C++ object with two vtables
(0x477834, a reader's; 0x4778dc, the player's, which overrides the
decoders).

| Address | What |
|---|---|
| 0x460b30 | Reads one `LIST FRAM`: each chunk's tag, its track number, then `ifrm` (vtable +0x84), `pfrm` (+0x88), `snd_` (+0x8c, with the decoded size) or `cfrm` (+0x90) |
| 0x461b50 | Steps a frame: adds 1 to the frame counter (+0x74), then reads the frame |
| 0x4612b0 | `VTRK`: reads `vtrk` into +0x18 (width +0x34, height +0x38); allocates the two 16-bit frames; copies the predicted frames' decoder (0x2cd0 bytes from 0x48637c), makes it executable (VirtualProtect, 0x40), builds its move table and patches it |
| 0x461406 | The move table: every (dx, dy) in −32..31 by dx² + dy², then dy, then dx; the exp(i × float at 0x4779dc) − 1th each, through x87 and `_ftol`, skipping repeats, 256 in all; stored as dy × width + dx at the copy's start |
| 0x4614bc | The patches, at every byte of the copy's code: 0x12345678 → the height; 0xabcdNNNN → the copy's address + NNNN; 0x11111111 × m + c → c + 2 × m × width (row strides in bytes) |
| 0x461630 | `STRK`: `strk` into +0x18 (kind +0x1c, channels +0x34, rate +0x38, bits +0x3c) |
| 0x461d40 | `ifrm`: the coefficient bits' size and bits; two words; the symbols' Huffman stream, decoded by 0x465930; 0x464620 starts the bit reader; 0x465030 per 16x16 macroblock; then swaps the frames |
| 0x465930 | The symbols' Huffman: counts (0x465500, padded to 4 bytes), tree (0x465590: the two lightest, ties to the lower number, 0x201 as "none"), codes MSB first from 32-bit words (0x4657c0, 0x465820) until 256 |
| 0x4646a0 | The coefficient bits: n bits MSB first through a 24-bit window, refilled a byte at a time |
| 0x464900 | A macroblock's six blocks: the DC size from a symbol's low 4 bits, one prediction (+0x28) for all; then run/size symbols, 0 and 0xF0 |
| 0x4647a0 | A value's sign, JPEG's way |
| 0x465030 | Un-zigzags (0x48933c) and transforms the six blocks, then 0x465150 |
| 0x464d70 | Multiplies by 0x48963c's table, then the AAN transform: columns, then rows shifted 6; multipliers 92682, 121095, −171254 (0xfffd630a), 70936, all >> 16 |
| 0x465150 | To 5-6-5: Y + 128; red (Y + V) & 0xF8 << 8, green (Y − (U + V) >> 1) & 0x1FFC << 3, blue (Y + 2U) >> 3, summed with no clamping |
| 0x464a30, 0x464b50 | The same, for 5-5-5 displays |
| 0x461e40 | `pfrm`: calls the patched copy (entry at +0x420) with the last frame, the other buffer and the data, then swaps |
| 0x48637c + 0x420 | The copy's code: per 8x8 block, a function for each size from 8x8 down to 2x1 and 1x2, unrolled; the bits from 32-bit words MSB first, moves from the byte stream, words from the 16-bit stream |
| 0x461f20 | `cfrm`: appends the piece to the frame it names; when that is the frame being read (+0x74), decodes it as a `pfrm` and frees it |
| 0x461e70 | `snd_`: appends the data, then 0x4639b0 |
| 0x4639b0 | Sound by kind: 0 copied, 1 through 0x462fb0, 2 through 0x463210; mono reads the first sample and index, stereo both of each, then the left's nibbles and the right's from the next word (0x464114) |
| 0x463040 | The ADPCM's table: 89 × 16 differences, (step / 2 + (n & 7) × step) / 8, negative from 8 on; steps at 0x48906c, index moves at 0x48904c |
| 0x462fb0 | One channel: nibbles low first from 32-bit words; the sample + the table's difference, wrapping at 16 bits; the index kept to 0..88 |

## Text lists

| Address | What |
|---|---|
| 0x407fb7.. | Makes the level's message list (+0x17c of the game object): `&` its separator (0x407fd9), `//` its comment mark (0x407fe6) |
| 0x408344 | Loads `msgs.txt` into the lists at +0x1a4 and +0x17c, its path made by 0x40ab80 |
| 0x40ab80 | A path in the language's folder: the base (0x48b9f4, or 0x476004 when none), the language's name from the table at 0x48b9b4 by 0x48c150, then the file, by the format at 0x47dbf0 |
| 0x4095d3, 0x40962c | At the start, the game's own sprites by 0x40acd0: `GameFailed` (`Sprites\GameFailedTransp.tga`) and `Loading` (`Sprites\Loading.tga`), each by 0x40ab80; before them the `UserMsg` ones (`data\UserMsg*.tga`, 0x47d9e0), not in the release |
| 0x40bd3e, 0x408d37, 0x408d56 | Name `items.txt`, `tips.txt`, `winmsgs.txt` |
| 0x42df60 | Reads a list's file whole (fopen, fseek, ftell, malloc, fread), its size at +0x24, then 0x42e860 |
| 0x42e860 | Splits it into lines (CR and the byte after it, or LF), a line at most 4,095 bytes in a stack buffer, unchecked; an empty line an empty entry (0x48b730); others split by strtok at the separator (+0x14, "" when none), parts starting with the comment mark (+0x20, +0x21) skipped |
| 0x42e270 | Writes a number into an entry's part, as decimal text (itoa, base 10) |
| 0x412740 | `display_message`: atoi of the number, the time a float (5.0 when left out), up to seven more numbers; 0 clears the text (0x412b10); otherwise entry *n* − 1 of +0x17c, its second part, when it has one, counted down (0x412847) |

## Messages and sound

| Address | What |
|---|---|
| 0x412740 | `Display_Message` (more than above): seconds > 0 restart the timer (0x48bbe8, 0x48bb40) and every time is kept (0x48c044); a line's text to the notebook (0x42c850); if messages are on (0x47cdf0), 0x40c7e0 and the voice `voice\%04d.wav` (0x47dda0) in `%s\%s\data\%s\%s` (0x47dbdc), the one before (0x48c174) stopped by name |
| 0x40b2f6 | Each frame: a message whose time is above 0 and past taken away, the time made 0 (0x40b33c) and its start now; whatever message is shown, an item's (0x40c7e0) too |
| 0x421a4e, 0x423260 | An item clicked in the inventory: its vtable +4 runs its callback (+0x78, with +0x7c, the hand), then the item drawn again (0x421a56) |
| 0x408ceb, 0x4034a8 | The screen slots the game keeps for itself, counted from 40 (0x47ce20): the message's three, each button's two and more; so within the 0 to 100 a panel empties |
| 0x409024 | Reads `data\AnimFrame\Frame0010TranspSmall.tga` as the sprite `FrameNotes` and the picture at 0x48b760 (its width, height, pixels) |
| 0x40c7e0 | Shows a text in a game slot: the colour (0x40c830: white, black, 0xff, green, 0xff0000, grey, 0xffff, 0xff00ff, 0xffff00), the font (0x40c899: 8 x 14 `Courier8_14`, 12 x 14 `Arial12_14`, kept, 9 x 15 `Courier9_15`), the place (the frame's half plus 313 and 357), the size (the frame's); slot 0 written into the frame (0x405610, from 24, 42), made a sprite and shown (renderer +0x80, +0x8c); empty text, the slot emptied |
| 0x4053c0, 0x405290 | A font: its picture cut into cells row by row; `!` to 255 |
| 0x405710 | The picture written in: the frame copied, or cleared |
| 0x4057e0 | Writes a text: spaces, `\n`, characters out of the font passed over, a line started where the rest of the word wouldn't fit, lines past the bottom left out; the ink (0x405977) |
| 0x427180 | Fills in the game's `SH_` commands: `SH_Play_Sound` 0x413270, `SH_Stop_Sound` 0x413360, `SH_Play_Music` 0x413530, `SH_Stop_Music` 0x413870, `SH_Play_Movie` 0x4138c0 |
| 0x413270, 0x411a60 | `SH_Play_Sound(file, _, loops)`: the level's file, the sound volume (0x47cdf8), `loops` 1 when not given; one in the list of those played over and over (0x48b750) not started, one with `loops` 0 added; the renderer's +0xc0 |
| 0x413360 | `SH_Stop_Sound(file)`: +0xc4 by name, and off the list |
| 0x413530, 0x413620 | `SH_Play_Music(file, _, loops)`: `loops` 0 when not given, the music volume (0x47cdf4); not if it's the one in the list at 0x48b990, else the music stopped (+0xd0), the list made its name alone, +0xcc |
| 0x413870 | `SH_Stop_Music`: +0xd0, the list emptied |
| 0x476314 | The engine's table of methods: +0xc0 0x43cd60, +0xc4 0x43cef0, +0xc8 0x43cfe0, +0xcc 0x43d020, +0xd0 0x43d100, +0xe4 0x438750 (a report), +0xf0 0x439950 (a value) |
| 0x43cd60 | Plays a sound: a free channel of 127 (0x128 bytes each, from +0x2c0), else the one started longest ago; the name in upper case; `loops` 0 over and over (0x43ceb8) |
| 0x43cb60 | Each frame after the drawing (0x43fc15), the 128 channels: one ended with a count left has it lowered and plays again, or at 0 is freed; one moving with the view has its volume and pan set (0x43cc10) |
| 0x43cef0, 0x43cfe0 | Stops the sound of that name started longest ago; stops all 127 |
| 0x43d020, 0x43d100 | Plays the music on its own channel, the one before stopped; stops it |
| 0x4491f0 to 0x449650 | The engine's `Play_Sound`, `Play_3DSound`, `Stop_Sound`, `Play_Music`, `Stop_Music`, `Set_Music_Volume`: volumes in hundredths (0x476658), angles in degrees |
| 0x4491f0 | `Play_Sound(file, volume, loops)`: volume ×0.01, 1 and `loops` 1 when not given; the name straight to 0x43cd60, no list kept |
| 0x40b639 | A level's start: the working folder made `%s\%s\` (0x47dc00), the game's and the level's; 0x440430 opens a sound by name there (`mmioOpenA`), else as a `WAVE` or `WAV` resource |

## The panorama view

| Address | What |
|---|---|
| 0x482008 | The cube's 26 points, three int32s each, −255, 0 or 255 |
| 0x482140 | Its 24 quads, four point numbers each |
| 0x443400 | Builds the quads' vertices from the tables (0x443417, each quad's points last to first) and opens the OpenGL window |
| 0x443bf9 | Uploads a panorama: the strip's 24 tiles of 0x20000 bytes as 256 x 256 5-6-5 textures, linear, `GL_CLAMP` |
| 0x443cf0 | The camera (vtable +0x30): `gluPerspective(zoom × 48.128, width / height, 0.1, 512)`, then `glRotatef` by the roll about z, 90° − pitch about x, yaw about y, −90° about x |
| 0x443e00 | Draws (vtable +0x4c): a still as six 256 x 256 tiles under `gluOrtho2D`; a panorama as its 24 quads, texture coordinates (0, 1), (1, 1), (1, 0), (0, 0) |
| 0x44b320 | A point of the window (−1..1) to angles (vtable +0x38): (x, y) in pixels from the middle, up positive, at the screen's depth (+0x9c), through the matrix at +0x6c, normalised; yaw −atan2(y, x) + π/2, pitch acos(−z) |
| 0x44b3d0 | The other way: the angles' point 1000 out, through the camera (+0x3c), seen only 1 or more deep |
| 0x43a938 | A warp's view at first: yaw 0, pitch π/2, zoom 1.4835 (85°) |
| 0x43eb88 | The zoom in and out by 5° (0x476478), kept to 45°..100° |
| 0x43e340 | The pointer each step, by its mode (+0x94c8): 1 the pointer alone (0x43e881), 2 turning at the edges (0x43e56f), 3 following the mouse with a speed that dies away (0x43e3ca); a still forces 1 |
| 0x43ee70 | Sets the mode, by a table at 0x43eeec: 0 shows Windows' cursor, 1 to 3 hide it, 3 centres the pointer |
| 0x43ee50 | Sets the default mode (+0x94c4), `Cursor_Mode`'s; 3 at first (0x4384aa) |
| 0x480bc8 | The scripts' named constants, a name and a float each: `_CURSOR_STATIC` 1, `_CURSOR_BOUND` 2, `_CURSOR_FOLLOW` 3 |
| 0x43f0f0 | The view's clip: the yaw within +0x40 of 0, the pitch within +0x44 of level, then both wrapped to 0..2π |
| 0x4470c0 | `Set_View_Clip(yaw, pitch)`: degrees to radians, to 0x43f0d0 (+0x40, +0x44); 2π each at first (0x438a30) |
| 0x43f862 | `WM_MOUSEMOVE`: the move since the last; with the pointer hidden, `SetCursorPos` to the window's middle |
| 0x43e1f0 | Keeps a mouse move (+0x9498, +0x949c), replacing the last; 0x43e210 reads it |
| 0x43ecb0 | A step of the look: 0x43e340, then the keys, then the time the view last moved (+0x88) |
| 0x43e9c0 | The keys, a flag each at +0x94cc + 4 × the virtual key: in state 0 (+0xc) only the filter's key (0x43ec36); in state 2 the arrows turn by 1° (0x47647c), I switches the readout (+0x10); then as state 1: Esc, V the readout (+0x18), M cycles the default mode ("Cursor mode changed [%d]"), the pad's + and − zoom, Page Up and Down +0x98d0 (0 to 25), E the hot spots' editor (+0x14) with A, D, F, S and Esc; in any state then the filter's key, the jump keys and the code (0x43ec7e) |
| 0x43e290 | A key down or up (from `WM_KEYDOWN` 0x100, 0x43f81f): its flag; down, its code to the last four (+0x98cc) |
| 0x43ec7e | The code 0x64, 0x58, 0x64, 0x58 in the last four keys: state + 1, past 2 back to 0, the last key forgotten |
| 0x43fd40 | The readout: by +0x10 the render times and frame rate, or the version ("1.8p", 0x481cf4) and credits |
| 0x44a200, 0x44a290 | The hot spots' editor: a copy of the warp's (warp +0x18, +0x1c, 28 bytes each) to +0xa47c; closed |
| 0x43ea53 | Esc in states 1 and 2: with +0x14 set, it's cleared (0x44a290); else the run flag +8 cleared, ending the script's run (0x43a9b5) |
| 0x438660 | The engine's set-up (vtable +0): the window; its second argument set, state 1 and +0x2c cleared, else state 0; the drawer by the third, 0 for 0x440a10, 1 for 0x443290 |
| 0x427419 | The game sets the engine up with 0 and 0: state 0, the drawer of type 0 |
| 0x44d6a0 | The filter's halving of a 5-6-5 picture twice the size: each pixel four of the big one's round (2x + 1, 2y + 1), its corners where x + y is even, its sides' middles where odd, each channel summed with the last pixel's remainder and divided by 4; it reads a row past the picture at the bottom |

The software drawer's cube, the one the game draws with:

| Address | What |
|---|---|
| 0x481d50 | The software drawer's 26 points: the OpenGL drawer's, three int32s each |
| 0x481e88 | Its 24 quads, four point numbers each, the OpenGL drawer's taken first to last |
| 0x440bb0 | Sets the cube up (vtable +0): the points and quads; quad *n*'s texture the strip's tile *n* (+0xc0 + *n* × 0x20000); its corners' (u, v) (128, 128), (65152, 128), (65152, 65152), (128, 65152) in 8.8 (0x47655c, 0x476558) |
| 0x441000 | The size (via 0x44b080, 0x44b180) and the buffers: the picture (+0x5740, w × h × 2), the filter's twice as big (+0x5744), the rows' edges (+0x5738, 32 bytes a row) |
| 0x44b180 | The view's size: half the width and height (+0x24 to +0x30), the clip's bounds (+0xc to +0x18) |
| 0x44b0b0 | The camera (vtable +0x30): t = tan(zoom / 2); x scaled by 1 / t, y by w / (t × h), so the zoom is the angle across, the pixels square; the turn (0x457a50) by the yaw less π/2 (0x476430), the pitch and the roll, kept (+0x6c, transposed) and times the scales (0x457880, +0x3c); the screen's depth w / 2 / t (+0x9c) |
| 0x4410b0 | Draws (vtable +0x4c): each point turned (0x44ee20, into +0x53f8, 32 bytes a point), then each quad (0x4413d0) |
| 0x44ee20 | A point turned, and its codes: 1 if z ≥ 1, 2 if x ≥ −z, 4 if x ≤ z, 8 if y ≤ z, 0x10 if y ≥ −z |
| 0x4412f0 | A quad's codes, all of its corners' and any's; drawn only if every bit is in one |
| 0x4413d0 | A quad: all in front, each point projected once a frame (0x4417d0, 1 / z, x and y by half the size), u and v times 1 / z; else clipped by z = 1 (0x44d920) and projected (0x441d10). Then clipped by the right (0x44dd90), left (0x44e110), bottom (0x44e490) and top (0x44e780) where a corner is out, dropped under three corners |
| 0x44d920, 0x44dd90, 0x44e110, 0x44e490, 0x44e780 | The clips, Sutherland-Hodgman from the first corner to the second; a crossing's factors rounded to floats for z and x, not for y |
| 0x44ea10 | Fills a polygon: from the top corner down, the right edges in the corners' order, the left back; x in 16.16 from each corner, the row its y truncated; a row drawn where its left end is left of its right |
| 0x458ae0 | A span: u and v found exactly every 32 pixels (1 / w, rounded by 1.5 × 2^52, 0x484e40), stepped in 8.8 between, the place a pixel ahead, so each 32 after the first starts with the last step's; an odd first pixel drawn on its own (0x459040); the texel the tile's (v >> 8, u >> 8) |

## The pointers

| Address | What |
|---|---|
| 0x412480 | `Load_Cursors`: `data\Sprites\cursor_none`, `_action`, `_take`, `_look` and `_tool.tga` as pointers 0 to 4, hot points (12, 19), (4, 6), (10, 16), (10, 11), (1, 7) |
| 0x413160 | `SH_Cursor_Set(kind, n)`: `_ON_IDDLE` 0 or `_ON_TEST` 1 (0x480bf8), to 0x43edf0; also kept at 0x47ce04 and 0x47ce00 |
| 0x447ca0 | `Cursor_Load(n, file[, hotX, hotY])`: n 0 to 63 ("not a cursor number (0 - 63)", 0x482464) |
| 0x447e50 | `Cursor_Close(n)`, to 0x43ed80 |
| 0x447f30 | `Cursor_Set(kind, n)`, both read as values |
| 0x4480a0 | `Cursor_Set_Speed(n)`: mode 3's sensitivity, by 0x43e1b0 (+0x9496) |
| 0x448000 | `Cursor_Mode(n)`, by 0x43ee50 |
| 0x411de0 | `Cursor_Item(item, state, n)`: state 0 to 3 as 0, 1, 3, 5 (0x411e5c), to 0x421700 |
| 0x421700 | Finds the item in the inventory's lists (+0x17c, +0x18c): not there, the test's pointer n; in that state, the idle one n; else the test's 0; each chosen kept at 0x47ce04 (idle) or 0x47ce00 (test), which a save keeps |
| 0x412fa0 | `SH_Sprite_Cursor(sprite, dx, dy, a, b, c, rate)`: to 0x43df80 with (dx, dy, 0, b, 0, 25); none, with nothing, its record 0x47ce08 to 0x47ce14 all 0 (0x4130c2) |
| 0x43df80 | Finds the sprite by name, upper case, among 256 (+0xa5b4, 0x44 bytes each), and gives it to the renderer (+0xa8, +0xac, +0xb8) |
| 0x44bdb0, 0x44bdc0, 0x44be10 | The renderer's carried sprite (+0x30c8): which, its offset, its frames and rate |
| 0x44c230 | Draws it: at the pointer's angles in the window, plus its offset, less its middle |
| 0x43ed10 | Loads a pointer's picture (vtable +0x70) into one of 64 (+0xa49c), by the renderer's 0x44b760 |
| 0x43ee20 | A pointer's hot point (vtable +0x7c) |
| 0x43edf0 | The pointer over nothing (+0xa5a0) or over a hot spot (+0xa5a4) |
| 0x43d4c0 | Each frame: the pointer shown (+0xa59c), the test's over a hot spot (+0xa5a8) if loaded, else the idle one; placed by the mode |
| 0x44b760 | The renderer loads a picture: its size, the TGA's (+0x8 and +0x10, +0xc and +0x14), its hot point their halves cut down (0x44b7e0); 32-bit colours to 16 bits, alpha kept in 8 |
| 0x44bb00, 0x44bb20 | A picture placed by angles: which, and where (yaw, pitch) |
| 0x44bcc0, 0x44bce0 | A picture placed in the window: which, and where |
| 0x44bf90 | Draws the pictures: those placed in the window, then the pointer placed by angles, last |
| 0x44c040, 0x44c150 | Draws one, its hot point sized by the window over 640 x 480 (0x4767fc, 0x4767f8) and put at the place, rounded half away from 0; to the drawer's vtable +0xc0 |
| 0x44bb80 | A slot's blend (vtable +0x88): 0 for every slot at first (0x44aef8); only `Sprite_Warp_Mode`, `Sprite_Screen_Mode` and `Sprite_Cursor_Mode` change it, and no script calls them |
| 0x442640 | The software drawer's picture (vtable +0xc0): the frame (the record's +0x2c) rounded half away from 0; its colours and alpha, clipped to the window (0x442ab0 with alpha, 0x442980 without) at the picture's own size, then by the blend: 0 by alpha (0x442c80) or copied (0x442c10); 1 halved with the screen (0x442eb0, 0x442e00); 2 another (0x4430f0, 0x443020) |
| 0x442c80 | Blend 0: alpha 0 left, 255 copied, else each 5-6-5 channel (picture × alpha >> 8) + (screen × (255 − alpha) >> 8) |

## Colour

| Address | What |
|---|---|
| 0x44b8d5 | In 0x44b760, a sprite's or pointer's picture from a TGA: read top row first (0x457b70 for 32 bits, 0x457c70 for 24), to 16 bits by 0x458180 when the display is 15-bit (+0x38 = 0xf), 0x458630 otherwise; a 32-bit picture's alpha kept beside it, a byte a pixel (0x44b96f) |
| 0x458630 | A TGA to 5-6-5: its channels in 16.16, every row but the last dithered by Floyd and Steinberg's weights, even rows left to right and odd right to left, each but its last pixel in its direction; then every pixel to its nearest level (0x4580d0) |
| 0x458030 | A pixel's nearest 5-6-5 levels, as 8-bit values: each channel's top 5 or 6 bits, one more when the bits below are half a step or more, kept to the top |
| 0x4580d0 | The same, packed as 5-6-5 |
| 0x405c70 | A picture of the text object's (+0x110 its pixels, +0x124 and +0x128 its size) written as a TGA by 0x436620 to the name given; the callers name a file in Windows' temporary folder and read it back as a sprite, so its colours go through 0x458630 (seen running: with no such folder, the boxes that ask show their buttons alone) |
| 0x436620 | A picture written as a TGA (`fopen` "wb", 0x47f6fc) |

## The scripts' runner

| Address | What |
|---|---|
| 0x4390a0 | Runs a script's lines from one to another: an assignment, `[IFAND]`/`[IFOR]`, or a command from the engine's table then the game's; a command answering 1 ends the lines |
| 0x43abf0 | A line of the script's text (+0xa108), by its number |
| 0x43ac60 | A line's word n: runs of 0x43adc0's characters (letters, digits, `_ . + - [ ]`), of 0x43ad80's (`= ! < >`), or one of 0x43ada0's (`: , ( )`) |
| 0x439950 | A word's value: a constant (0x480b90) if it starts with `_`, else a variable, else `sscanf("%f")` |
| 0x439850, 0x4398d0 | A variable got, set: the list at +0xa114 (+0xa110 of them), 0x24 bytes each, the name (31 letters at most) then a float |
| 0x4399f0, 0x439f50 | `[IFAND]`, `[IFOR]`: `:` and conditions, one word (not 0) or three (`=`, `!=`, `<`, `>`, `<=`, `>=`) |
| 0x43a4b0, 0x43a5c0 | Runs a condition's lines up to its `[ELSE]` or `[ENDIF]`, or after `[ELSE]`; finds them, nested |
| 0x480a18 | The engine's commands: name and handler, called (engine, line, count, words) |
| 0x47ea10 | The game's commands (+0xf05c), the `SH_` sound, music and movie ones filled in at start-up by 0x427180 |
| 0x446d50 | `End`, `End_Script`, `Quit_Script`: with no arguments, 0x43ab20 (the script ended, +8 cleared), and the lines end |
| 0x446d90, 0x446de0 | `Goto_Warp`, `Go_Back`: 0x438af0, 0x438e00, and the lines end |
| 0x446e20 | `Set_Jump_Key`: one or two arguments, else "no parameter expected (1 or 2)"; 0x43f490 |
| 0x43f490 | A jump key: 0 clears them all (0x43f350, 0xa4 of them); else the key's warp (+0xa1ec + 4 × key) set, or cleared with none |
| 0x43f380 | Each frame (from 0x43ec79): each key down (+0x94cc + 4 × key) with a warp let go; `_BACK` to 0x438e00, any other not the warp the player is in (strcmp) to 0x438af0 |
| 0x448920 | `Break`: the lines end |
| 0x448950 to 0x449110 | `Add`, `Sub`, `Mul`, `Div`, `And`, `Or` (whole numbers, by 0x45fa10), `Not` |
| 0x412c40 | `SH_Goto_Warp`: the name to 0x48bf38 and event 3 (0x40ce00), unless a panel's name (+0x1d0, strcmp), shown at once (0x40c430); the lines go on |
| 0x40d344 | The loop's event 3: the name read through its pointer, then the engine's +0xfc (0x438af0, slot 0x476410), the name kept at 0x48c04c |
| 0x438af0 | Goes to a warp, the one the player is in too (no check): found by name (+0xa11c, 32 bytes each), its picture and hot spots loaded, the warp before kept (ten, +0xa1d8), a still's view put straight, the clip let go (0x438a30), test -1's `[in]` or its unmarked lines run |
| 0x438d1f, 0x438d3e | A still: the view's yaw (+0x48) 0 and pitch (+0x4c) π/2, the pointer's angles (+0x94ac, +0x94b0) moved by as much; the zoom (+0x50) left |
| 0x43e94a | Mode 1's pointer angles by the renderer's +0x38: 0x44b320 in each renderer's table (0x476494, 0x47656c, 0x476720) |
| 0x43be43, 0x43beb1, 0x43bf1f | The script's reader marking a test's `[CLIC]`, `[IN]`, `[OUT]` (a test: id, unmarked lines, then the three, 0x24 bytes) |
| 0x4497a0 | Each frame: the hot spots the pointer is over (0x44a690), the `[OUT]`s of those left, the `[IN]`s of those come over, and a click's tests |

## Sprites and animations

| Address | What |
|---|---|
| 0x447500, 0x43d8b0 | `Sprite_Load(name, file[, frame[, hotX, hotY]])`: the table at +0xa5b4 (256, 0x44 bytes: the name in upper case, then the picture object at +0x40); frame −1 (not given) loads it afresh; the hot point given if both are, else the middle; four arguments an error |
| 0x43dc00 | `Sprite_Load(name)`: the sprite let go |
| 0x447630, 0x43dd20 | `Sprite_Screen(slot, name, x, y, first, last, loop, rate)`: the renderer's screen record slot + 0x11 (+0xc8, 0x30 bytes each); defaults 0, 0, −1, 25; the name raw, `""` empties it, one unknown does nothing |
| 0x447850, 0x43de50 | `Sprite_Warp`, the same at angles in degrees (×π/180), the warp record slot + 1 (+0x18c8); with nothing, every warp record emptied (+0x90) |
| 0x434500 | `Sprite_LoadV`: loads as `Sprite_Load`, numbers the name in the list at 0x48ee38 (0x48ee3c of them), the variable of that name set to it |
| 0x434820, 0x434a40 | `Sprite_WarpV`, `Sprite_ScreenV`: the name the list's at the value; none, `""` |
| 0x44be50 | A record's frame: on by time × rate; rounded past `last`, back to `loop`; with `loop` < 0, still |
| 0x47ce20, 0x40c4f9, 0x40c510 | The game's screen slots' count, 40 at first: the frame's text 40 to 42 (0x408d04), the boxes' after at set-up (0x42b939); a panel's from it when shown (0x4277fd), put back by `Display` (+0x3bc) |
| 0x40c750 | A box that asks shown (0x47ce1c, engine +0x1e0, its vtable +4) or taken away (−1) |
| 0x44bf90 | Draws the records: warp 127 to 1, screen 15 to 0, screen 127 to 16, the pointer (warp 0), the carried sprite; sized by the window over 640 and 480 |
| 0x44bbf0 | Whether a point is within a record's picture, at its point less its hot point, not sized: from the left to the left plus the width, both taken, and the same down |
| 0x43d650 | The sprites' hover, after the hot spots' (0x43a9f1): warp slot *n* is test *n* + 0x2000; out, in, click as the hot spots', a click not stopping the others; any under the pointer sets +0xa5a8 |
| 0x43bcbc | The script's reader keeping `[STEST]:n` as test *n* + 0x2000 |
| 0x44a690 | Whether a direction is in a hot spot: each pair of bounds, the lesser to the greater, or, more than π apart, the greater to the lesser + 2π; in it as it is or + 2π |
| 0x43f917, 0x43e230 | The engine's window, each button message: the buttons held (wParam) kept at +0x94a0 when they change; so a press is a hot spot's click, letting go none |
| 0x43a9b5 | The script's loop, each frame: 0x43fb80 (the hook 0x427210: the panels' buttons, then the events; the animations, the drawing, the after-hook, the sounds), the hot spots 0x4497a0 and the sprites 0x43d650, the view 0x43ecb0, the window's messages 0x43fad0 |
| 0x40c5d1 | `Display` taking a panel away: the panels' mouse (0x48c158) let go |
| 0x437dc0 | The panels' window: a button down or up sets the panels' mouse held (0x48c158) for either button; one over a panel's button (0x40b3d0) is kept from the engine's window |
| 0x40b240 | The panels' frame: let go (0x48c040) is held at the last frame and not now, read only by the inventory's click (0x421a2e) |
| 0x432110 | The save menus' frame: each slot pressed while held over it, clicked let go over it while pressed (vtable +0x10: 0x432e60 saving, 0x433630 loading), the press lost held off it |
| 0x449b92 | A hot spot with a test under the pointer takes the click (+0x94a0 cleared) |
| 0x438a30, 0x43d490 | Going to a warp: the clip let go, every warp sprite and what was under the pointer forgotten |
| 0x448830, 0x438fd0 | `Event(n[, kind])`: kind 0 the first test *n* with an `[IN]`, 1 with an `[OUT]`, 2 (not given) the first's `[CLIC]` or unmarked lines; answers 0 |
| 0x447410, 0x43c310 | `Play_Animbloc(name, var, value, rate)`: not if playing; the first frame at once; defaults 0 and 25 |
| 0x43c550 | Each frame, an animation's next frame if 1/rate has passed (one at most); after the last, stopped and `var` set to `value` |
| 0x447490, 0x43c4c0 | `Stop_Animbloc(name, _, flag)`: flag 0 stops it, else clears +0x38 |
| 0x43c4a4 | `Play_Animbloc` of an animation the picture hasn't (by name, with case): nothing, not reported |
| 0x4122c0 | `Console_Message(0, variable)`: `[VAR]: %s = %.2f` to the log (0x438750) |

## The inventory and the panels

| Address | What |
|---|---|
| 0x40bb1c to 0x40bdbc | Makes the eleven panels (engine +0x1cc, +0x1d0): 0 the main menu, 1 the inventory's button, 2 the frame, 3 to 6 the menus, 7 the inventory, 8 the letters, 9 the notes, 10 a plain one |
| 0x41e2d0 | The inventory (0xcb8 bytes, vtable 0x4760c4): `data\EN\items.txt`, 320, 240, five across, three down, cells 50 x 50; the name's box (180, 400, 400 x 60, +0x154); the arrows `arrow2` (90, 80) and `arrow` (90, 340), 12 x 20 each way (0x41e44f, 0x41e47f) |
| 0x41ee40 | Adds an item: nothing if either list has it; the special items made as objects of their own; the uses (0x41efe7, 0x41f0dc); the first free cell's place, taken only by an item shown (0x41ee88; column and row 0x41efd5); its variable 1, or 3 for a used-up one (0x41f4b9) |
| 0x411930, 0x411c70 | `Add_Item(name, n[, sound])`, `noise1.wav` with a third word not 0; `Add_Invisible_Item`, state 9, n 1 |
| 0x420820 | `Remove_Item`: from the hand, the lists; 3 (0x4209a2) |
| 0x420a30 | `Resurrect_Item`: from the hidden list back into the grid; 1 |
| 0x420dd0, 0x420f10 | `Take_Item`, and a click's take: state 1 to 3, the hand (0x48e89c), the pointer's sprite 50 x 50; 2 |
| 0x421040, 0x4211e0 | `Use_Item(name[, consume])`: the item in the hand only; a use counted; 3 used up, else 1 |
| 0x4212d0 | `Drop_Item`: the hand emptied; 1 |
| 0x421370 | `Name_Item(old, new)`: the item in the hand renamed |
| 0x421ed0 | `Animate_Items`: `Play_Animbloc(animation, _, 1, 25)` for each item had, or used up with the last word |
| 0x412240, 0x412280 | `Lock`, `Unlock`: +0x128 |
| 0x412080, 0x40c430 | `Display(on[, panel[, 0, button, x, y]])`: a panel shown, the one before taken away first by its event 5 (0x40c4f4); the carried sprite let go, its record 0, for panels 3, 5, 6, 8 and 9 shown or left showing, else 0x422180 (0x40c51c, 0x40c62e) and kept (+0x3a8, 0x40e600) or taken away (event 5), the one under it put back (0x40e850) and shown again (event 3, 0x40c626); the screen sprites 0 to 100 cleared both ways (0x40c4aa, 0x40c59c), not when the panel's shown already (0x40c46d); none shown while locked (0x40c487); a button moved (0x4120fb) |
| 0x40b5ea | Panel 2 shown at a level's load |
| 0x41eb40, 0x40b778 | At a level's load, the items not kept (+0x8) taken out; `I_BANDAGE`, `I_RIBBON`, `I_CORR_CLOTH` kept (0x41f3ee); every hidden one let go (+0x188, +0x18c; 0x41ecf2) |
| 0x427720 | Panel 10: plain, shown empty |
| 0x4277b0 | A panel shown or hidden; one with a warp's name (+0x14) posts event 3 with it (0x427824), or 5 (0x42784f); shown, the menus' (0x42b570, 0x429430, 0x42a460, 0x421f90, 0x42a710, 0x42bc00) choose the pointers idle 0, then test 1 (0x427836) |
| 0x40d260 | The loop's events, by number (table 0x40d680): 1 `Display` (0x40c430), 2 the panel 0x47ce18 taken away, 3 to a warp (0x40d344), 4 the view (vtable +0x60), 5 back (vtable +0x100, 0x438e00), 6 0x48f170 cleared, 7 the script ended once +4 is 0 (0x40d4be), 8 a level run (0x40b580), 9 the game's sprites (0x40b1b0), 10 and 11 vtable +0xc8 and +0xd0; the rest kept for the next frame (0x40d603) |
| 0x40d446 | Event 5: `Go_Back`, and the last name of +0x3e8 back to 0x48c04c |
| 0x421ca0 | Draws an item in its cell, a screen sprite by its middle (the cells at 0x47e348); the one in the hand's cell left empty and its name shown |
| 0x421920 | The inventory's mouse: the idle pointer; a click taking, putting back or moving an item; the special items' callback (0x423260) |
| 0x403fb0, 0x404673 | A button: `%s`, `%s_over`, `%s_down` in `%s\data\%s.tga`; its box by half sizes |
| 0x404240 | A button's mouse each frame (x, y, pressed): over it, +8 set and +9 the press; let go over it with +9 set, both cleared and the click (+0x568); off it, +8 cleared, +9 only while still pressed; over and not clicked, the hover (+0x248, the hand) and the tip |
| 0x404420 | Draws a button: held (+9) its `_down` (+0x460), else over (+8) its `_over` (+0x35c), else itself (+0x258); a name left empty for a file not there passed over |
| 0x404640, 0x404840 | A check box's mouse: as a button's but +8 never set, a click turning its state (+0x578); drawn `_down` when on |
| 0x4034f0, 0x413a40 | A button's tip (flag 8): a picture of the text's length × 8 + 2 by 16, its edge black, inside bytes ff ff 00 3c (cyan a quarter seen through), the text in 0xff0000 at (1, 1) in `Courier8_14` (0x48b590, 0x40331b); drawn by its middle at the pointer's x, the font's height and 2 above its y (0x40432e) |
| 0x47cbe0 | The tips' texts, 19 entries of six languages; English: Letters, Notes, Load, Save, Options, Quit, Back, Filtering, Show Notes, Start New Game, Credits, OK, Cancel, Music volume, Sound volume, Level, and three of the CD and the title |
| 0x427ce0, 0x427d00 | The inventory's button (`Display(1, 7)`) and the notebook's |
| 0x422180 | The item in the hand's sprite on the pointer, 50 and 50 from it, the record 0x47ce08 to 0x47ce14 its sprite, 50, 50 and its frame (+0x24); none, the sprite taken off, the record kept (0x4221f3) |

## The movies

| Address | What |
|---|---|
| 0x4138c0 | `SH_Play_Movie(file[, track])`: the level's `%s\%s\%s` (0x47dc8c), or with no level `%s\%s` (0x47ddcc); `track` by `atoi`, 0 when not given; the renderer's +0xd8 with them and 0 |
| 0x4473f0 | `Play_Movie(file)`: +0xd8 with the file as named, 0, 0 |
| 0x43c650 | +0xd8: 4X's player made (0x460f00), the movie opened (vtable +4, 0x4601f0: a rate at +0, used when above 0; the times to play it again at +8, kept at +0x90); the screen's mode with +0x2c set (0x43ca20); the picture's place, its middle (0x43c755); the sound's track if there are that many, at most 16 (0x43c791); each frame (0x43c818) drawn and waited for (+0x4c, 0x43c99f); ended by the last frame or the keys Esc and space (+0x9538, +0x954c; 0x43c97c), the window's messages handled (0x43fad0); the player let go (0x460f60) |
| 0x461b50, 0x461bb0 | The movie player's next frame (vtable +0x48; the first's time kept, +0x54; at the end, with +0x90 above 0, it's counted down and the file opened again from its start, vtable +0xc, 0x460560) and whether the next is due (+0x4c): `timeGetTime` in seconds (0x4608b0) past the first, against the frames so far + 1 over the rate (+0x8c); 0.2 s late marked (+0x84) |
| 0x43c4c0 | `Stop_Animbloc`'s worker: by name with case; flag 0 stops it (+0), else +0x38 cleared, a byte nothing reads |
| 0x461a70, 0x461ab0 | The player's tracks, a list (+0x1c): how many of a kind (2 the sound's), and the *n*th of a kind, in the header's order |
| 0x4616c8, 0x461d00 | A `strk`'s 40 bytes kept whole, its first word the track's number; a chunk's track found by its kind and that number |
| 0x42b400 | The credits' button: `credits.4xm` in the game's folder, the renderer's +0xd8 with track 0 |
| 0x43ca20 | The smallest of 320 x 240, 512 x 384, 640 x 480, 800 x 600, 1024 x 768, 1280 x 1024 and 1600 x 1200 a size fits in |

## The notebook, the letters and the menus

| Address | What |
|---|---|
| 0x427440, 0x40b470 | The game's run: `Logos.lst`; then over and over events 9 and 1 (panel 0) and `Script.lst`, and the levels from engine +0x51c, the command line's, or 0 |
| 0x40b580 | The levels, each when the one before ends: panel 2 shown, the level's folder, its `msgs.txt` (engine +0x17c), its `Script.lst`; with 0x47b6ff (a new game) the letters, the inventory, the notebook (0x42cb60 at 0x40b786), the gauges and the puzzles reset |
| 0x412390, 0x4123d0 | `Main_Menu`: 0x48c03d, the script ended (0x43ab20); `Exit_Game`: the events dropped (0x40d7d0), 0x48c03c, +4 raised, event 7 (0x40abd0) |
| 0x40b1b0, 0x40acd0 | Event 9: each of the game's own sprites (0x48bb08, 340 bytes each: a flag, the name, the file, three numbers) to vtable +0x80 (0x43d8b0); one added by name |
| 0x40b3b0 | After each frame drawn (by 0x427250, the engine's +0xf064 hook, 0x43fc02): +4 lowered while above 0 |
| 0x4270f0 | `Call(n)`: +0x104 (0x438fd0) with n and 2, as `Event` |
| 0x412c40 | `Sh_Goto_Warp`: a panel's warp shows the panel |
| 0x412907 | `Display_Message`: the text's length (+8 of the list's entry, 0x42e730) not 0, the message noted (0x42c850), before 0x47cdf0 is looked at |
| 0x42bd90 | The notebook (panel 9): the paper `Notes_Paper` and the page by their middles at (320, 240), the page's half 100 x 200, 28 lines; the font `Courier8_14` (0x42cbe0); `arrow2` (165, 30) and `arrow` (165, 452), 12 x 20; `b_back3` (476, 455), 19 x 17 |
| 0x42c850 | Notes a message: its number and `GetLocalTime`, 20 bytes, once each |
| 0x42cc20 | Writes a page: the newest first, `[%d/%d/%d %d:%d] %s` (0x47f140), black; on while its next line is below 28 (0x42cd28) |
| 0x42cec0, 0x42d160, 0x42d190 | A page's start, kept once reached; the page before; the page after |
| 0x42d200, 0x42d310 | The notebook written to a saved game and read back |
| 0x427d00 | The frame's notebook button: the warp's name kept (+0x3f8), the screen's picture (0x40b910, 135 x 120), panel 3 shown |
| 0x4283c0, 0x429430 | The general menu (panel 3): its seven buttons; their clicks 0x429300 (8), 0x429320 (9), 0x429360 (5), 0x429340 (6), 0x4293a0 (asking to leave), 0x429380 (4), 0x4292d0 (closing) |
| 0x429550, 0x42a460 | The options (panel 4): the filter's slider (0x42a380), the check box for the messages (0x42a3d0), the hidden volumes' sliders (0x42a310, 0x42a360) |
| 0x4035c0, 0x4045a0 | A slider of N steps, its value step / (N − 1) (0x403aa0); a check box, a button with a state (+0x578) |
| 0x403b30 | A slider's frame of the mouse: on the track (x ± (half width − 10), y ± half height) and pressed, held (+9) and the step under the pointer, (x − (x − hw) − 10) × N / (2hw − 20), kept to N − 1; a change to the callback |
| 0x403db0 | Draws a slider: `Slider` by its middle, `SliderBall` (`_down` held) at x − hw + 10 + (hw − 10) × 2 × step / (N − 1), y + 3 |
| 0x42a380 | The filter's slider's callback: twice the value, rounded, to the renderer (vtable +0x3c) and 0x47cdfc |
| 0x438a40 | The renderer's frame: in filter mode 1 (+0x30) the filter on after 0.025 s (0x47642c) without the view moving (+0x88); handed to the drawer (vtable +0x4c) |
| 0x440a10, 0x4410b0 | The software drawer (type 0, vtable 0x476494), the one the game makes; no OpenGL. Its draw: a still copied row by row; a panorama's 24 quads (0x4413d0), with the filter on twice as big (0x44b180) and halved (0x44d6a0) |
| 0x443290 | Makes the OpenGL drawer (type 1, vtable 0x47656c); its draw (0x443e00) passes the filter over |
| 0x42a5f0, 0x42a710 | The letters (panel 8): no buttons; the pointers 0 and 1 |
| 0x412650 | `Load_Letters`: the 36 letters of the table at 0x47b950 (a file, a sprite's name, a value), `Sprites\Letters\%s.tga` (0x47dd84) in the language's folder (0x40ab80) |
| 0x42a780, 0x42b570 | The main menu (panel 0): its six buttons; new game 0x42b470 (`LoadBack.vr`), credits 0x42b400 |
| 0x40c270, 0x42b680 | The boxes that ask, `window1`, their text from `winmsgs.txt`; OK to leave 0x40ac90 (`WM_CLOSE`) |
| 0x42b680 | A box: `b_active` (286, 267) and `b_cancel` (354, 267), 17 x 13, tips B12 and B13; `window1` with its line of `winmsgs.txt` written white from (50, 40) (0x42b7c5); engine +0 set while shown (0x42bc42) |
| 0x42bc00 | A box shown: the idle pointer the pipe, by its middle at (320, 240), its buttons shown |
| 0x432e60, 0x433630 | A slot clicked: saving, an empty one at once, a used one box 2; loading, a used one box 1; the slot kept (+0xec0) for the box's OK (0x40ac50, 0x40ac10) |
| 0x43f790, 0x40b240 | The window's keys kept (+0x94cc); each frame the panel's mouse, unless engine +0 is set (0x40b28f), and the box's |

## Saving and loading

| Address | What |
|---|---|
| 0x408380 | The saves' folder (0x48bbd8): `C:\TMOTM\data\` on Windows NT (`GetVersionExA`, 0x48c160), else the program's folder's `data\`; made with each folder above it |
| 0x40f176, 0x40f186 | `Load_Context` sets the music volume (0x47cdf4) and the sound volume (0x47cdf8) from the context's +0x200 and +0x204, for the sounds played after it; the filter from +0x208 |
| 0x47dc8c, 0x47dae8 | A sound's path as kept, `%s\%s\%s`: the root (0x48b9d4, `""` when none), the level's name from the table of `Level1` to `Level5` (the records at +0x510), the file |
| 0x408b05, 0x408b18 | With sh.ini's `install=2` (0x48c164) the root is a copy of 0x48bc2c |
| 0x4082ab, 0x4082fd | 0x48bc2c: the program's folder, from `GetModuleFileNameA` (0x977810), cut after its last `\` by `strrchr` and a `\` put there (0x47dbac), then `GetShortPathNameA` (0x977818): so it ends in `\` |
| 0x411a9d | `Sh_Play_Sound`'s test for one in the list: `_stricmp` (0x465e70) on the whole path |
| 0x40e29b to 0x40e2d3 | A load's sounds (event 10): each in the list played over and over (+0x20 0) played by its path as saved (+0x10), by the renderer's +0xc0 |
| 0x406280 | A level's `[VAR]`s read once, from 0x409100, into the level's record (+0x30c): 0x84 bytes each, the name at +0x40, the value at +0x80, −1 when none is given |
| 0x412400, 0x40ef50 | `Save_Context`, passed over while 0x48c03e is set: the level (+0x310), each declared variable by vtable +0xf4 (−1 when not known), the options (+0x1f0 to +0x208), the menu's warp (+0x3f8 to +0x20c), the view (vtable +0x54: the renderer's +0x48, +0x4c, +0x50) |
| 0x412440, 0x40f0c0 | `Load_Context`, only if +0x310 = +0x51c and 0x48c03e is set: the variables at 0 or more, the options, `MUSIC` the volume × 100, the filter (vtable +0x3c), the pointers (0x40e030), events 3 and 4 to the warp and view, the messages' times (0x42e270), events 10 and 11 for the sounds and music, the gauge; 0x48c03e cleared, 0x47b6ff set, `MUSIC_TYPE` and `LOADMODE` 1 |
| 0x40b6ad | A level's end, if 0x47b6ff: the letters' values (0x47b9d0, stride 0x84) −1, then each from the level's record by name; the items not kept (0x41eb40), the notebook (0x42cb60), the gauge and the puzzles (0x401ad7, 0x401b40) reset; 0x47b6ff set; the sounds over and over and the music stopped |
| 0x40e030 | The pointers from 0x47ce04 (`_ON_IDDLE`, kind 0) and 0x47ce00 (`_ON_TEST`, kind 1), and the sprite carried, 0x47ce08 to 0x47ce14, or none; each frame at the start of the frame's and the button's mouse (vtable +8: 0x427f00, the frame's class 0x476114; 0x428350, the button's 0x476128), by `Load_Context` and the menus' |
| 0x427d00, 0x40b910 | The frame's notebook button: the warp kept (+0x3f8), the screen made 135 x 120 (+0x164) |
| 0x40b910 | The screen's picture: `GetDC(0)`, `GetDeviceCaps` 8 and 10 (its width and height), `CreateCompatibleDC`, `CreateCompatibleBitmap`, `BitBlt` (`SRCCOPY`), `GetDIBits` into a 24-bit header (0x407ee0); a picture made of it, top row first (0x435710); one of 135 x 120 with alpha (0x435580), filled from it (0x435ce0) |
| 0x435ce0 | A picture made smaller: blocks of the width over the new width by the height over the new height, both by integer division, from the top left; each channel the block's sum over its count, rounded down; alpha a sum begun at 255, over the count only if the first has alpha, else over 1, kept in a byte |
| 0x431120 | The loading and saving menus' base: `Load_Menu.vr`; the font `Courier9_17`, 9 x 17; `close` (320, 300), 20 x 20; six slots of 67 x 60 each way (0x4312e8); `BoxEmpty%d`, `SlotEmpty`, `LoadMenuClear` (0x4315fc, 0x43166c) |
| 0x431bf0 | The slots read: `Slot%d.sav` with a good header, its slot, its picture `<file>.tga` |
| 0x432300, 0x432e60 | The saving menu (panel 6): `b_back2` (561, 415), 32 x 26; a click on a slot saves, or asks first (box 2) if it has a game |
| 0x432a80 | A save: the time (`GetLocalTime`), `User%d`, `Slot%d`, the caption "%s %d %d/%d/%d %02d:%02d" ("Level", +0x51c + 1, month, day, year, hour, minute), the picture blended (0x436ae0), written on in white (0x405690) and written (0x436800), then the file (0x4326f0) |
| 0x436ae0 | The blend: the menu's picture's four bytes averaged; ≤ 70 the screen's pixel, ≥ 255 − 145 the menu's, else the menu's part (a − 70) / 40 (0x480980, 0x480984) |
| 0x436800 | A TGA written: kind 2, 32 bits, descriptor 0x28 (rows from the top) |
| 0x432ea0, 0x433630 | The loading menu (panel 5): `b_back2`; a click on a slot with a game asks (box 1) and loads (0x433290) |
| 0x4326f0, 0x40f5e0 | The file written: the header (`SH02`, 0x47f6c4; 1.5), the slot, then the game ([save.md](../formats/save.md)) |
| 0x433290, 0x4103d0 | The file read: the header checked (0x4332e2), the slot passed over, the game; at the end (0x41141d) the two panels taken away, 0x48c03e set, 0x47b6ff cleared, and by the level saved `Load_Context` at once, or `LoadBack.vr` with +0x51c the level or the one before |
| 0x4232a0, 0x4223a0 | An item written and the items read: kinds 1, 2 (0x423720) and 3 (0x424c10) |
| 0x41efbe | An item made: +0x8 0, +0x1c 2, +0x20 1, +0x24 0, its column and row from its cell, its callbacks 0, 0, 0, −1 |

## Puzzles, the gauge and the timers

| Address | What |
|---|---|
| 0x427210 | The frame's hook, first in the frame (0x43fb96), menu or not: 0x40b240, the gauge (0x41c580), the timers (0x41ccf0), 0x402a70, the griddlers' drag (0x41df90) |
| 0x404d90 | A word's value for these commands: the variable of that name, else `atof` |
| 0x42ff40 | `Create_Puzzle(status, mode, steps...)`, at least three words: 0x24 bytes each at 0x48ee0c (count 0x48ee08): the name, the mode (+0x10), the steps (+0x18), their values when done (+0x20), all 1; one of the same name made afresh |
| 0x430480 | `Set_Puzzle(step[, value])` and `Item_Puzzle(step, item)`, told apart by `_stricmp` with `item_puzzle`: the first puzzle with the step; the item had and in the hand (3), its value the step's when done; mode 1 at 0x4305e7, mode 0 at 0x4306db, done at 0x430687 (status 1, or one more once 1 or over) |
| 0x42f9d0, 0x42fa40 | The puzzles let go; written to a save |
| 0x41c940 | `Gauge_Show(progress, seconds[, warp])`: shown (0x48c4c0), the variable (0x48c4c4), the warp (0x48c4d4), event 1000 (0x48c4e4), slot 100, 11 pictures, the seconds (0x48c4f0), 0 since shown (0x48c4f4), the time now (0x48c4f8), no callback, {0, 0, 0, −1} (0x41c9ec to 0x41ca24); `gaugeappear` frames 0 to 0, then 10 |
| 0x41c870 | Its pictures, `data\timer\timerdown\gauge%.2d.tga` (0x47dee4) as `gauge` and `data\timer\timerappear\CapsuleRotateCrop%.4d.tga` (0x47dea4) as `gaugeappear`, in screen slot 100 at (626, 160) |
| 0x41cca0 | `Gauge_Hide`, its words not read: not shown |
| 0x41c580 | The gauge each frame: its slot emptied if not shown, or while a panel but 1, 2 and 10 is, or none, −1 (0x47ce18, 0x41c5cb), the time then not counted (the clock's mark, 0x48c4f8, set to now); full, nothing; the time since the mark by the renderer's clock (vtable +0x14 now, +0x18 a difference in seconds, 0x41c64d), the mark set again only here, where the gauge is started (0x41ca31; 0x41f958 and 0x41fdd8, which set the torches' callback too) and at a load (0x40f466); the times added to the seconds since shown until 3 (0x41c650); the variable moved, `gauge`'s frame 10 × it; the callback; full or 2, `Event(event, 2)` with no warp and the event −1 or over, else the warp |
| 0x41d050 | `Timer_Start(variable, seconds, target, endEvent, frameEvent)`: 0x20 bytes at 0x48c51c (count 0x48c518); the seconds below 0 if the variable is over the target |
| 0x41d1e0 | `Timer_Stop(variable)`: the last one of the name taken out |
| 0x41ccf0 | The timers each frame, by their own clock (0x48c510): those at the target ended; each moved, one past put at it and ended with its frame event first; each left's frame event |
| 0x41c510 | At a level's end (0x40b78b): the timers let go, the gauge not shown |
| 0x41f6a0, 0x41fb20 | Level 3's sticks taking `WINE_RAG`, `WINE_BOTTLWISK` and `W_MATCHES` (0x47b720); lit (0x41f895), the gauge on `BOMB_TORCH` for +0x528 seconds, event −2, `warp_c_dead.vr`, callback 0x40cbe0; `TORCH_LIGHTED` 1 |
| 0x40cbe0 | The torches' callback: −1 with none lit; the warning 120 seconds before the end (0x476090); with `ST_HOT_LAMP` put out, 1; past the end, 2 |
| 0x420160 | `ST_HOT_LAMP` made: the torches put out, the gauge hidden |
| 0x41d560 | `Griddlers_Open`: the cells (0x48c538), their values before and the drag cleared; `piece0.tga` and `piece1.tga` read from the level's folder |
| 0x41d870 | `Griddlers_Close`: the picture's file `pieces.tga` let go |
| 0x41d8f0, 0x41daa0 | `Griddlers_Draw`: 290 x 310, each cell 0 clear, 1 `piece0`, 2 `piece1`, read at 36 × (y % 10) + 4 × (x % 10); `SPRITE_PIECES` in screen slot 0 at (190, 93) |
| 0x41db20 | A cell set, its bounds checked: mode 10 puts back its value before; another value keeps the old one |
| 0x41dbc0 | `Griddlers_Click`: 5 → 1, 6 → 2, else 0; the cell (x − 190) / 10, (y − 93) / 10; along a row or column from the last cell; with a change, the check, the drawing and `Event(33)` |
| 0x41dd4e | Solved: every `#` cell 2, every other neither 0 nor 2 |
| 0x41de70 | `Griddlers_Cheat`: each cell set right when `rand() % 100` > 60; the only call of `rand` (0x41de7c, by the thunk 0x45fbda) |
| 0x41dee0 | The click's command: the right button alone, mode 10 |
| 0x41df90 | The drag, each frame: the click again, not a press |
| 0x47df14 | The picture to make: 31 pointers to rows of 29 characters, `#` filled |
| 0x402b90 | `Listen_Anim(variable, event)`, two words or nothing: 20 bytes at 0x48b584 (count 0x48b580); the variable set to 0 (0x4050a0) |
| 0x402cc0 | `Stop_Listen_Anim(variable)`: the last of the name taken out |
| 0x402a70 | The listeners each frame: the first whose variable isn't 0 taken out, `Event(event, 2)` |
| 0x402a00 | The listeners let go, at a level's end (0x40b81d) |
| 0x4139e0, 0x4340a0 | `Mouse_Clip`: the letters' board (+0x1ec of the game); `LETTER_NUMBER` and the pointer; the box's screen slot shown with the sprite `itoa(letter)` at its middle, frames 0, 0, 0, rate 25, or emptied with −1; `LETTER_NUMBER` −1, the pointer's sprite cleared |
| 0x48004c | The board's 96 boxes: left, top, right, bottom, 16 bytes each |
| 0x480038 | The sentences by language (0x48c150): English 0x47f8b8, then French, German, Italian, Spanish; 96 letters each, −1 empty |
| 0x434310 | The boxes (0x47f738) against the sentence: the same, `LETTER_VICTORY` 1 |
| 0x4342c0, 0x4342e0 | `Exit_Mouse_Clip`: every box −1 |

## The special items

| Address | What |
|---|---|
| 0x41f23c | An item's callback (+0x78) by its name, whatever its flags: `I_BAG` 0x41ffa0 (+0x20 2), `WINE_STICK` 0x41f6a0, `WINE_STICK2` 0x41fb20, `ST_LAMP` 0x420160, `I_AXE` 0x4205f0, `I_LAMP` and `I_LAMP1` 0x420700; `I_PACKAGE` its own kind (0x424c10); set as {function, 0, 0, 0} (0x41f24a), none as {0, 0, 0, −1} (0x41f00c) |
| 0x41ee40 | `add(name, n, flags)`: state flags \| 1; with 4 or 8 not shown; the variable 1 for state 1 or 9, 3 with 4 |
| 0x421a2e, 0x423260 | A click on an item had: its callback, if +0x78 and +0x20 aren't 0, given the item in the hand or none; bit 2 back takes the item out, bit 1 or the hand changed ends the click |
| 0x423220, 0x425070 | The idle pointer 4 over an item with a callback; over the parcel with nothing in the hand |
| 0x421150, 0x4211e0 | The item in the hand used once and the hand emptied; a use counted, used up at none left |
| 0x406660, 0x4067a0, 0x47b720, 0x47b838 | The sticks' steps: `WINE_RAG`, `WINE_BOTTLWISK`, `W_MATCHES` (matched by `strstr`); `WINE_TORCH1`, 3, 5 and 2, 4, 6, line 54, frames 0, 0, 11 |
| 0x41f727 | A stick refused while the other has its three steps and no warning has come (+0x522) |
| 0x41f852 | The third step: the other torch put out, the gauge on `BOMB_TORCH` for +0x528 seconds, event −2, `warp_c_dead.vr`, callback 0x401640 (0x40cbe0), `BOMB_TORCH` 0, `TORCH_LIGHTED` 1 |
| 0x40cbe0 | The torches' callback: −1 with none lit; past +0x528 − 120 the warning, row 18 of 0x47cbe0, red, 10 seconds; with `ST_HOT_LAMP` shown the torches put out, 1; past the end 2 |
| 0x47cbe0, 0x4071b0 | The game's own texts, 19 rows of six languages, copied at start: the menus' words, the CD's, the warning |
| 0x420160 | `ST_BOTTLE` on `ST_LAMP`: `ST_HOT_LAMP`, the gauge hidden, the torches' parts used up, `W_MATCHES` left one use |
| 0x41ffa0, 0x420040 | The bag: `I_NOTE_BAG` (65) added with 0x420040; read, `TEXT_TREASURE_BAG` 1, `L_POS` = `L_TREASURE_BAG`, panel 8, row 5, the letter taken out |
| 0x424c10, 0x4250b0, 0x47e668 | The parcel: `I_RIBBON` (30), `I_MOSAIC1` to 4 (29); opened with nothing in the hand, row 32 |
| 0x4205f0, 0x420700 | `I_ROPE` on `I_AXE`: `I_AXE1`; `I_LAMP` and `I_LAMP1`: `I_LAMP2` |
| 0x40c7e0 | A message put up with no voice, note or time, as the items' are |
| 0x423720 | The second kind of item, only ever made by the save readers (0x42255d, 0x4229c7) |
| 0x422631 | A saved item's callback, if not 0, put back by its name |

## Strings

- "Phoenix VR 1.8p - (c) 2002 4X Technologies"
- "Dct.dll - (c) 2001 4X Technologies", "The module dct.dll need %d bytes
  to continue": the codec, linked in
- "4xm_sdk.lib", "Packed with 4xmovie v. 1.0.0" (in the movies): the
  movies' library, linked in
- zlib 1.1.3's copyright lines
