# Direct3D Retained Mode

## What it is

`src/emulation/x86/directx/d3drm.{h,cpp}` stands in for `d3drm.dll`,
Direct3D Retained Mode up to DirectX 5, for programs run in the x86
interpreter; its kinds of object are in `retained.h` and the
`retained_*.cpp` files beside it. `Direct3DRMCreate` makes the Retained
Mode object, which makes the others: frames, devices, viewports, lights,
materials. It's
written from Microsoft's DirectX 5 documentation: its interfaces, their
methods' order, the IIDs, structures and constants are the SDK's
(`d3drm.h`, `d3drmobj.h`, `d3drmdef.h`). It's built on the DirectDraw and
Direct3D stand-ins ([directx.md](directx.md)), whose surfaces and devices
it draws to.

## What Reluva supports

- **`IDirect3DRM`, `IDirect3DRM2`:** making frames, viewports, lights
  (`CreateLight`, `CreateLightRGB`), materials, meshes, mesh builders and
  their faces, wraps, and
  textures ([Textures](#textures)); devices
  from a Direct3D device (`CreateDeviceFromD3D`), a surface or a
  clipper's window; objects by class (`CreateObject`), by name
  (`GetNamedObject`) and each in turn (`EnumerateObjects`); the devices
  there are; the default texture colours and shades; the search path;
  and `Tick` ([Moving](#moving)).
- **Every object (`IDirect3DRMObject`):** its name, the program's data,
  destroy callbacks, its class's name, and `Clone` for meshes, lights,
  materials and textures (a mesh's copy has its own groups, sharing
  their materials and textures).
- **`d3drm.dll`'s functions:** colours put together and taken apart, and
  the sums on vectors, quaternions and matrices (`D3DRMVectorAdd`,
  `D3DRMQuaternionSlerp` and the rest).
- **`IDirect3DRMFrame`, `IDirect3DRMFrame2`:** the hierarchy (children,
  visuals and lights attached, and read back as arrays:
  `IDirect3DRMFrameArray`, `LightArray`, `VisualArray`), its transform and its parts (translation,
  scale, rotation, a matrix, each combined as asked), its position and
  orientation set and read relative to another frame, points taken to the
  world and back, its colour, material, material mode, texture and its
  topology (kept, not drawn), sort and Z buffer modes; its velocity,
  rotation, move callbacks and `LookAt` ([Moving](#moving)); its axes and
  boxes ([Axes and boxes](#axes-and-boxes)); what a ray meets
  (`RayPick`); and a scene's background, as a colour, a picture and
  depths, and fog.
- **`IDirect3DRMDevice`, `IDirect3DRMDevice2`:** its size, quality,
  texture quality, shades, dither (on unless turned off, and passed to
  the Direct3D device it draws with as `D3DRENDERSTATE_DITHERENABLE`:
  [Into 16 bits](directx.md#into-16-bits)), buffer count, render mode, viewports,
  how many triangles it has drawn, `Update` and its callbacks, and the
  Direct3D device back. `CreateDevice` and `Init` answer `E_NOTIMPL`, as
  documented: they're for other systems than Windows.
- **`IDirect3DRMViewport`:** its rectangle, camera, front and back planes,
  field, projection and scaling, its view's edges (`GetPlane`),
  `Clear`, to the camera's scene's background and the far depth,
  `Render`, drawing a frame and what's in it ([Drawing](#drawing)),
  `Transform` and `InverseTransform`, a point from the world to the
  screen and back, as a homogeneous `D3DRMVECTOR4D`: the pixel's x and
  y and the depth (0 to 1) times w, the clip space's w *(inferred: the
  documentation says only "a four-element homogeneous vector")*, and
  `Pick`, what's under a point ([Picking](#picking)), as an
  `IDirect3DRMPickedArray` and, for each pick, its frames as an
  `IDirect3DRMFrameArray`; and a Direct3D viewport set as it is
  (`GetDirect3DViewport`).
- **`IDirect3DRMLight`, `IDirect3DRMMaterial`:** their settings.
- **`IDirect3DRMTexture`, `IDirect3DRMTexture2`:** made from a DirectDraw
  surface, a picture in memory, a file or a resource, with mip levels,
  its colours, shades and decal settings (read back too), and `Changed`
  (its surface's pixels or palette changed); added to a frame as a
  visual, drawn as a decal.
- **`IDirect3DRMMesh`:** groups of faces (`AddGroup`: a fixed number of
  vertices a face, or each face's count before it), their vertices
  (`D3DRMVERTEX`: position, normal, texture coordinates, colour), each
  group's colour, mapping, quality, material and texture, read back
  (`GetGroup`, `GetVertices`), scaled, moved, and its box.
- **`IDirect3DRMMeshBuilder`, `IDirect3DRMMeshBuilder2`,
  `IDirect3DRMFace`:** every method ([Mesh builders](#mesh-builders)).
- **`IDirect3DRMWrap`:** flat, cylindrical, spherical and chrome wraps
  ([Wraps](#wraps)).
- **`IDirect3DRMAnimation`, `IDirect3DRMAnimationSet`:** every method
  ([Animations](#animations)).
- **Every `Load` and `Save`** ([Model files](#model-files)), from a file,
  a resource or memory; not from a stream or a URL.
- **`IDirect3DRMShadow`, `IDirect3DRMUserVisual`,
  `IDirect3DRMInterpolator`:** every method
  ([Shadows and user visuals](#shadows-and-user-visuals),
  [Interpolators](#interpolators)).
- **`IDirect3DRMProgressiveMesh`:** made, but never with anything in it.
  The documentation doesn't give the layout of its data in a `.x` file, so
  `Load` answers `D3DRMERR_BADPMDATA`, `GetLoadStatus` says the same, the
  methods on its detail answer `D3DRMERR_PENDING` and those that need
  its mesh `D3DRMERR_NOTENOUGHDATA`, as documented for data not there.
- **Not yet:** in drawing, Retained Mode's own lighting (colour ramps,
  shades), and textures without perspective correction, which are all
  corrected; and progressive meshes' data.
  Calling a method nothing stands in for ends the run naming it.

## How it works

### Frames and their transforms

A frame's transform is a `D3DRMMATRIX4D` as DirectX writes it: row
vectors, a point times the matrix, the last row the translation, in a
left-handed space. A frame's world transform is its own times its
parent's, and so on up to its scene, the frame with no parent.

The `Add` methods combine a new transform with the frame's: replacing it
(`D3DRMCOMBINE_REPLACE`), before it (`BEFORE`: the new one applied
first) or after it (`AFTER`). A rotation is about an axis through the
frame's origin, by an angle in radians.

The methods taking a reference frame (`SetPosition`, `GetPosition`,
`SetOrientation`, `GetOrientation`) work in that frame's terms; with no
reference, in the frame's parent's *(inferred)*. An orientation is a
direction (the frame's z axis) and an up (its y axis, made at right
angles to the direction); x is up cross direction.

### Moving

`Move` moves a frame and those in it by a time the program says: each
turns about its own origin by its rotation's angle, and goes along its
velocity, each times that time; then its move callbacks are called with
it, then its children are moved, then the callbacks set to come after
them are called (`D3DRMCALLBACK_POSTORDER`). That a frame's own motion
comes before its callbacks is *inferred*, as is that its rotation adds
nothing to its velocity when `SetVelocity` asks for it: a frame turning
about its origin doesn't move that.

`Tick` moves every scene, clears and draws every viewport, each its
camera's scene, and updates every device. `Update` shows what a
clipper's device drew in its window, and calls the update callbacks with
the whole of it as the one rectangle changed.

`LookAt` turns a frame to face another, in a reference frame's terms, as
its constraint allows: about x and y alone (`D3DRMCONSTRAIN_Z`), which
leaves its x level; about x and z (`Y`), its x square to the reference's
z; about y and z (`X`), its y square to it *(inferred: the documentation
names the constraints by the axes left free, without the sums)*.

A destroy callback is called as its object goes, once nothing holds it:
the program's last `Release`, or its leaving the last frame that had it.

### Axes and boxes

A frame's front and up are its z and y, or as `SetAxes` says, for itself
and the frames under it that inherit them (`SetInheritAxes`, the
default). `SetOrientation` and `LookAt` turn a frame so that these point
as asked, a camera looks along them and a light shines along the front.
`SetAxes` stops the frame inheriting *(inferred)*. The right-handed
projections (`D3DRMPROJECT_RIGHTHANDPERSPECTIVE`, `ORTHOGRAPHIC`) have x
on the other side of the two, for a scene whose front is -z.

A frame whose box is set and enabled (`SetBox`, `SetBoxEnable`) isn't
drawn, nor what's in it, while the box is out of view; a box of nothing
but zeros, never. `GetHierarchyBox` is around every mesh in it and the
frames under it, in its own terms.

### Drawing

`Render` draws the frame it's given, the frames in it and those made its
visuals, each with its world transform, through the Direct3D stand-in's
fixed-function pipeline ([directx.md](directx.md)), onto the viewport's
device; the device's own states are put back after. The camera looks
along its frame's front. The projection maps the view's edges on the
front plane (`GetPlane`'s) to the viewport's, and the front plane to the
back to depths 0 to 1 *(inferred: the documentation gives the edges and
planes, not the matrix)*. Without `SetPlane`, the field (`SetField`) is
the distance from the middle of the front plane to the edge of its
longer side, the shorter side's edges scaled to match: LEGO Island's
island and build rooms come out as a recording of the original shows
them only so, where taking the shorter side drew them 3/4 as large
*(confirmed)*. The lights in the frames drawn are Direct3D's,
the ambient ones added together, with Retained Mode's rules: a light is
where its frame is and shines along its frame's front *(inferred)*; its
attenuation, `1 / (constant + linear d + quadratic d²)`, never above 1;
its range a spotlight's alone, the others reaching any distance; a
parallel point light shining from where it is one way across each
object, aimed at the middle of the mesh's box (where, *inferred*);
a spotlight's umbra and penumbra taken as half its cones' angles
*(inferred)*. The light falling on a vertex, ambient and direct added
up, is held to white before it's taken on the colour
(`Device::lightsAtMostWhite`), where Direct3D holds only the lit colour:
LEGO Island's race track, its build rooms and its beach, lit by an
ambient light and two white ones, come out as dark as a recording of the
original shows them only so, where Direct3D's way washed them out to
twice as bright, their yellows to pale *(confirmed)*.

LEGO Island (`LEGO1.DLL`) sets its device up once (render mode,
quality, shades, dither, texture quality) and, through its island, its
build rooms and Acts 2 and 3, never asks for fog, decals, frame
textures, material or sort modes or a texture's colour key: what it
draws is the lights, meshes and textures above. Its render mode is
blended transparency, unsorted, as the documentation has it.

Frames are drawn in order: a frame, the frames made its visuals, then
its children, each in the order added, each before what's in it
*(inferred)*. With sorted transparency (`D3DRMRENDERMODE_SORTEDTRANSPARENCY`)
the translucent groups are drawn last, farthest first (by a vertex's
depth), writing no depth *(inferred)*; with blended transparency alone,
each where it comes. The scene's fog (its frame's `SetSceneFog...`) is
Direct3D's, worked out at each vertex by its distance along the view:
linear, exponential, or exponential squared, from its start, end and
density.

A mesh whose box (around its vertices, kept until it changes) is wholly
outside the view is skipped, as most of a scene is off the screen. Each
mesh group's faces are drawn as triangle fans, clockwise faces
facing the camera, with the Z buffer if the device has one. A render
quality (`D3DRMRENDERQUALITY`) is a shade in bits 0 to 2 (flat 0,
Gouraud 1), lighting in 3 to 5 (on 8) and fill in 6 and 7 (solid
0x80); the group's says whether it's lit and how it's shaded, whatever
the device's: meshes ignore it, as documented. A mesh builder's is
lowered to the device's, in each of the three parts, as documented too.
Points and wire frames are its faces' corners and edges, of the faces
turned to the camera. Lit (its normals made unit length, as a frame
may be scaled), its colour is its material's diffuse and ambient colour, with the material's specular power and colour and
emissive colour; unlit, its colour as it is. A colour less than opaque
is blended. A group's texture is its surface's pixels times its colour,
wrapping, filtered as the device's texture quality says.

A group's colour and texture come from where its frame's material mode
says (`D3DRMMATERIALMODE`): its own (`FROMMESH`, the default), its
frame's colour (`FROMFRAME`), or as its frame's parent has them
(`FROMPARENT`), up the frames to one that says. A frame's texture is
the group's under `FROMFRAME`, and else only where the group has none
(the documentation doesn't say when it's used) *(inferred)*. With a
texture topology (the group's mapping, or the frame's for its own
texture), its coordinates go the shorter way round between a face's
vertices, from 0.9 up to 1.1 rather than down to 0.1.

A texture added to a frame as a visual is a decal, drawn after the
meshes "into a viewport-aligned rectangle": its origin, a point of the
texture from its top-left corner, in its pixels (*inferred*), at its
frame's position; its size the decal's, in model units at that depth
(`SetDecalScale` on, the default), or, off, the texture's own in pixels
*(inferred)*; behind what's nearer, and written into the Z buffer
*(inferred)*; its transparent colour, with `SetDecalTransparency`, left
out.

### Mesh builders

A builder has vertices (a position, texture coordinates, a colour) and
normals, numbered apart, and faces, each corner of a face a vertex and a
normal of these. A face made on its own (`CreateFace`) has vertices of
its own, which join the builder's when it's added to one; it can't be
added to another. `AddFrame` adds the meshes in a frame and those under
it, each where it is in the frame's parent *(inferred)*.

What's drawn, and what `CreateMesh` gives, is a mesh made from it, a
group for each colour, texture, material and topology its faces have. A
corner without a normal has its face's, as does every corner shaded flat
*(inferred)*; a face's normal points to where its vertices go round
clockwise. `GenerateNormals` gives each vertex the mean of its faces'
normals; `GenerateNormals2` can keep them apart where two faces meet at
more than the crease angle, and first make one of vertices the same in
position, texture coordinates and colour *(inferred: the documentation
says only "the same")*.

A pick gives a builder's face by its number in the builder.

### Wraps

A wrap has an origin, a z axis (its direction) and a y axis (its up),
and gives a vertex at x, y and z along them these coordinates, times its
scale and less its texture's origin:

| Wrap | u | v |
|---|---|---|
| Flat | x | y |
| Cylinder | atan(x / y) / 2π, all the way round | z |
| Sphere | the same | atan(z / √(x² + y² + z²)) / π |
| Chrome | the sphere's, of the way the origin is seen reflected in the vertex's normal, on a sphere far off *(inferred)* | the same |

The sphere's v is as the documentation prints it, though it reaches only
a quarter at the poles. `ApplyRelative` takes each vertex to the wrap's
reference frame first; `Apply` as it is.

### Animations

An animation keeps keys for its frame's position, scale and rotation,
each at a time; a key at the time of another of its kind takes its place
*(inferred)*. `SetTime` sets the frame's transform from the keys either
side: positions and scales in proportion, rotations by the shorter way
round. The transform is the scale, then the rotation, then the position.
A kind with no keys leaves its part of the transform alone, or with
`D3DRMANIMATION_POSITION` or `SCALEANDROTATION` clears it *(inferred)*.

- **Open,** the first and last keys hold before and after their times.
- **Closed,** it goes round from its last key to its first. The last is
  meant to repeat the first and only marks how long a round is, so a key
  at the end isn't used itself.
- **`SPLINEPOSITION`** blends four positions as a uniform cubic B-spline,
  which passes near the keys and not through them *(inferred: the
  documentation says which spline for interpolators only)*.

### Shadows and user visuals

A shadow is a visual that draws another's shape where a light casts it on
a plane: along the light's direction for a directional light, and away
from its place for the others. The plane is in the scene's terms
*(inferred: the documentation gives a point and a normal without saying
whose)*. It's drawn black, without lighting *(inferred)*, and brought
nearer the camera by a five-hundredth of its distance, so the surface it
lies on doesn't show through. A light in no frame drawn casts none, nor
does a face that isn't wholly between the light and the plane.

A user visual calls the program: first whether it can be seen, and, if it
says so, to draw it. Direct3D's transforms are set for its frame then
*(inferred)*, and the states the program leaves are put back after.

### Interpolators

An interpolator, made by `CreateObject`, has the interfaces of a frame,
viewport, mesh, light, material or texture, and keeps the calls made to
them as keys at its index. `Interpolate` makes the calls on a real one,
or those attached, with the values between.

- **Chains:** keys of one method that differ in its reference, group,
  index, count or `withRotation` are apart, as the documentation lists
  them; a method it doesn't list answers `D3DRMERR_BADOBJECT`.
- **The span** is from the least to the greatest of the keys' indexes and
  the interpolator's own. Open, the first and last keys hold beyond it;
  closed, it goes round, a key at its end left out.
- **Between keys:** the nearest, in proportion, or a uniform cubic
  B-spline over the nearest four. Colours are blended by their parts, and
  quaternions the shorter way round. A mesh's vertex colours are blended
  only with `VERTEXCOLOR`, and stay the key's before without it
  *(inferred)*. `SLERPNORMALS` does nothing, as documented.
- **An interpolator attached to another** takes its index with it, and
  `Interpolate` runs on what's attached to it *(inferred)*.

### Model files

`Load` reads DirectX's [`.x` files](../x-files.md). By default it takes
the first object of its kind that isn't in another; `BYNAME` takes any
of the name, `BYPOSITION` the nth of those not in another. `BYGUID`
finds nothing, as a file's objects have no GUIDs.

- **`IDirect3DRMMeshBuilder::Load`** puts a mesh in the builder, in place
  of what it held *(inferred)*: vertices, faces, normals (made as
  `GenerateNormals` does if the file has none), texture coordinates,
  wraps, vertex colours, which are then the ones drawn *(inferred)*, and
  materials with their textures. Faces beyond the material list's end
  have its last *(inferred)*.
- **`IDirect3DRMFrame::Load`** adds a frame with its transform, meshes and
  frames as a child. A mesh referred to twice is one builder shown twice.
- **`IDirect3DRMAnimationSet::Load`** adds the set's animations. A frame
  they name is brought in with the whole hierarchy it's in, whose root
  becomes a child of the parent given.
- **`IDirect3DRM::Load`** makes every object of the kinds asked for,
  those in others too *(inferred)*, and calls the program's function with
  each, the highest in the file's hierarchy first. The loader lets go of
  each after the call, so a program keeps one with `AddRef`.
- **Textures** come from the program's function, if it gave one, or from
  the file of the name, right-side up *(inferred)*. A face whose texture
  can't be found is drawn plain *(inferred)*.
- **`INSTANCEBYREFERENCE`** and **`INSTANCEBYCOPYING`** use an object the
  program already has of the same name, or a copy of it. A frame isn't
  copied: it's made from the file.
- **Animation keys** of a kind the documentation doesn't list are left
  out. Lights, cameras and progressive meshes in a file have no
  documented layout, and are too.

`Save` writes a builder, or a frame with its meshes and frames, as text or
binary, with the normals, coordinates, materials, texture names, wraps
and templates its flags ask for. Compressed files aren't written:
the documentation has them as unsupported.

### Textures

A texture made from a `D3DRMIMAGE` (8 bits with a palette, or 8 to 32 of
red, green and blue by their masks) is drawn from the program's own
memory; `Changed` says its pixels or palette are new. Files are Windows
bitmaps and binary PPMs (`P6`), looked for in the current folder, then
in each of the search path's; resources are bitmaps (without a file's
header) or such files whole. `IDirect3DRMTexture` has them inverted, their
rows bottom to top, and `IDirect3DRMTexture2` right-side up, as the
documentation says; textures loaded by `IDirect3DRM` are as the first
and by `IDirect3DRM2` as the second *(inferred)*. `GetImage` gives the
`D3DRMIMAGE`, one made for a file too *(inferred)*.

`GenerateMIPMap` makes each level half the size of the one above, each
texel the mean of four, down to 1x1, again at each `Changed`. The
device's texture quality picks the texels and levels, as its names say:
the nearest or four, and none, the nearest level or two.

### Picking

`Pick` takes a point of the device and finds, of each mesh in the
camera's scene, its nearest face under it, as the screen shows it
(either winding, in front of the front plane): the visual, its frames
from the scene down to the one holding it, the face and group, and the
point (x, y, and its depth, 0 to 1), nearest first. The documentation
gives the path "from the root down to the frame that contained the
object", and "depth-sorted"; the nearest first is *inferred*.

`RayPick` takes a ray instead, in a reference frame's terms or the
world's, and gives more of each face met: its texture coordinates,
normal and colour, between its corners as its flags ask, or else its
nearest corner's *(inferred)*. It can take the meshes' boxes alone, or
the nearest face alone.

### Values returned

Methods returning a `D3DVALUE` (`GetField`, `GetPower`, a light's
`GetRange`...) return it on the x87 stack, as 32-bit Windows code takes
a float a function returns; methods returning a colour or a count return
it in `EAX`.

## Sources and checks

- **Where the facts come from:** Microsoft's DirectX 5 SDK documentation
  and headers: the interfaces, their methods and arguments, the IIDs, the
  defaults (a viewport's front 1, back 100 and field 0.5; a light's range
  256, umbra 0.4, penumbra 0.5), the combine types and render qualities,
  a viewport's plane ("the dimensions of the viewport on the front
  clipping plane") and its camera's axes, and what a pick holds
  (`D3DRMPICKDESC`); the lights' rules (`IDirect3DRMLight`: "The total
  attenuation factor cannot be greater than 1", "The range property is
  for spotlights only", a parallel point light's "orientation … taken
  from the position of the parallel point light source").
- **How it was checked:** `common.unit.windows`'s `retained mode` case,
  on a DirectX 5 Direct3D device, and `common.unit.retained_mode`, for
  what's moved, boxed, turned by its axes, met by a ray and made without
  a Direct3D device, textures of each kind, seen on a
  square, mesh builders' faces, normals and colours, wraps, animations
  open, closed and splined, and a model file made for it, loaded from a
  file, a resource and memory, drawn, saved both ways and loaded again;
  a square's shadow on a wall by a directional and a point light, a user
  visual's calls, and interpolated frames, lights and vertices; and
  frames placed and turned relative to each other and the world, points taken to the world and back, names,
  a device, a viewport's field and view edges and its clear to the
  scene's background, a light and a material, their floats on the x87
  stack, a texture on a surface, a mesh's group, vertices, box and face
  data read back, and a clone apart from its original; and a green square
  in front of a camera, drawn in the viewport's middle and not its
  corner, and picked there (its mesh, group and frames) but not at the
  corner; its middle taken to the viewport's middle pixel and back; lit
  by two white lights, textured mid-grey, drawn grey; and drawn across
  the view's edge, but not wholly beyond it; fogged; and two
  half-transparent squares drawn in the order added, or sorted, the
  far one first; lit by a point light past its range, and by one of a
  quarter's constant attenuation no brighter; by a directional light
  and a parallel point light behind it; and by a point light and a
  parallel point light just in front of it, Gouraud shaded, dark and
  bright; its colour from its frame (`FROMFRAME`), its frame's parent
  (`FROMPARENT`) and itself (`FROMMESH`); its frame's texture where it
  has none; and a decal of two texels, its origin at its frame, its
  transparent half left out. LEGO Island draws its scenes with it, and picks in them
  ([running.md](../../engines/legoisland/systems/running.md)).
- **Confidence:** published unless marked.

## Used by

- **`legoisland`**: LEGO Island's 3D, through its device made on
  DirectX 5's Direct3D
  ([running.md](../../engines/legoisland/systems/running.md)).
