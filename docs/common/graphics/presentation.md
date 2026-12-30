# Presenting a game's picture

## What it is

A game draws its picture at its own size; the window is another. One
calculation, `layoutPicture` (`src/common/picture_layout.h`), says which
part of the picture is shown and where in the window, from the player's
display settings. The SDL backend's presenter
(`src/backends/platform/sdl3/sdl_presenter.h`) draws every game picture by
it: 2D frames, 3D frames and their overlays, the paused frame and the
cursor Reluva draws itself. It maps the mouse back into the picture's
pixels too. With no game running (the launcher), it changes nothing.

## What Reluva supports

| Setting | What it does |
|---|---|
| `fit` | `letterbox`: as large as fits, borders around; `stretch`: the whole window, the shape not kept; `fill`: the whole window, the shape kept, the edges cut off |
| `integer_scaling` | `1`: whole multiples across and down, the nearest to the picture's shape; `vertical`: whole multiples down, and across whatever keeps the shape. Either wins over `fit`; a window smaller than the picture falls back to it |
| `aspect` | `square` (the default): square pixels; `auto`: the shape the game says (`System::setDisplayAspect`), else 4:3 for the modes a 4:3 monitor filled, else square; `4:3`: any picture at 4:3 |
| `overscan` | 0 to 10: that percent of the picture cut off each edge, to whole pixels, before the rest is fitted |
| `zoom` | 100 to 400: the picture laid out in a window that much larger, about the real one's centre, the rest cut off |
| `window_scale` | a multiple of the picture at its shape: each pixel's shorter side that many of the window's, so 320x200 at 4:3 twice is 640x480 |

The modes `auto` shows at 4:3 are 160x200, 320x200, 640x200 (CGA and the
PCjr), 640x350 (EGA), 720x348 (Hercules), 720x350 (MDA), 320x400, 640x400,
360x400 and 720x400 (VGA's 400 lines, and its text), and 360x240, 320x480
and 360x480 (unchained VGA modes). 320x240, 640x480 and the larger modes
were square on a 4:3 screen already.

Every layout lands on whole window pixels: its position and its size are
rounded, so whole multiples stay sharp. The mouse's position is mapped
back without being brought inside the picture; its movement is divided
by the scale across and down. The cursor, as the system's pointer or drawn
by Reluva, is scaled across and down alike, by the picture's scale each
way.

No engine calls `setDisplayAspect` yet: the defaults keep every game as
it was, square pixels and the window's whole multiple of the picture's
size.

A 3D frame and its overlay are made one picture first, at the frame's
size: the overlay brought to it by the nearest pixel and blended over it
(`SdlGpuRenderer::compose`). That picture is what's scaled into the
window, so its edges are smoothed or kept sharp with the frame's, as a
game's own 2D drawn into its frame would be. Where the picture can't be
made (no render target), the two are shown one over the other.

**Not supported:** a picture that changes its shape between frames isn't
followed until the engine calls `initGraphics` or `init3D` again.

### Shortcuts and the toast

Reluva's own keys in a game are one table (`src/common/shortcuts.h`):
each action's chord, a key with exactly these modifiers held, which no
other action has. The defaults are Ctrl+F5 (back to the launcher),
Alt+Enter (full screen), F12 (a screenshot; `screenshot_key`) and Pause
(with `manual_pause`). `shortcut_pixels` and `shortcut_aspect` add one to
step through Pixels and Aspect for the rest of the game, unset by
default. A setting naming a chord another action has is left out, so none
can take Ctrl+F5.

A key pressed with other modifiers is the game's: Ctrl+F12 reaches it
though F12 takes screenshots. A shortcut's key isn't sent to the game at
all, neither its repeats nor its release. A key a shortcut can't use now
(a screenshot with none set up, Pause without `manual_pause`) is the
game's too.

What a shortcut did, or a screenshot's result, shows for two seconds at
the window's top left, in SDL's own 8-pixel font, a whole multiple about
a thirtieth of the window's height, on a dark box. It's drawn after a
screenshot is taken, so none holds it, and the picture is shown again
when it goes, though the game shows nothing new.

## How it works

Overscan is cut first, in whole pixels of the picture. The shape gives a
pixel's width over its height. Whole multiples try each multiple down,
largest first, the multiple across it gives (rounded, with `1`) until the
picture fits; otherwise the fit's scale is taken. The result is centred,
rounded down to whole pixels, then cut to the window, the part of the
picture with it, so the source and destination rectangles are what's
drawn and a straight map between window and picture.

The presenter asks SDL for the renderer's output size each time it draws,
so a resized window needs nothing more. SDL's logical presentation is
left off: SDL converts the mouse's position to the output's pixels
(`SDL_ConvertEventToRenderCoordinates`), and the presenter takes it from
there. A 3D frame rendered larger than the picture is cut alike.

## Sources and checks

- **Where the facts come from:** IBM's documentation of the CGA, EGA and
  VGA modes (each mode's lines, and that the VGA's 400-line modes are
  shown at 70 Hz on the same monitor as its 480-line ones) *(published)*;
  Michael Abrash's *Graphics Programming Black Book* for the unchained
  modes *(published)*; SDL 3's documentation of
  `SDL_ConvertEventToRenderCoordinates`, `SDL_GetCurrentRenderOutputSize`
  and `SDL_RenderTexture`. Which unchained modes the table holds is
  Reluva's choice *(guessed)*.
- `common.unit.picture_layout` checks each fit, both kinds of whole
  multiples (and the fall back to fit), the shapes and the table, the
  game's own shape, overscan, zoom, the window sizes and the mapping both
  ways. `common.unit.sdl_presenter` draws on SDL's software renderer and
  reads the pixels back: letterboxed, at 4:3, a frame rendered twice as
  large, and with no picture; and maps mouse motion, buttons and the
  wheel. `reluva-render-check`'s overlay cases check the composed picture
  on the GPU: overlays smaller and larger than the frame, and a
  see-through one against the check's own blend
  ([DEVELOPMENT.md](../../DEVELOPMENT.md#3d-rendering-and-shaders)).
  `common.unit.shortcuts` checks chords by name and back, exact
  modifiers, the defaults, the settings and the toast's time;
  `common.unit.sdl_presenter`'s "toast" case draws it.
  `common.unit.files` ("config") checks the settings as read from
  `reluva.ini`.
- **Confidence:** published unless marked.

## Used by

- Every engine, through the SDL backend (`SdlSystem`).
