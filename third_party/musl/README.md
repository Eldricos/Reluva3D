# musl's maths

The maths functions of musl, a C library by Rich Felker and others,
<https://musl.libc.org>, MIT licensed (see `LICENSE`; the files keep their
own notices: FreeBSD's msun, by Sun Microsystems, and Arm's optimized
routines). `math/` holds the functions Reluva uses and what they need, from
`src/math/` of the 1.2.5 release, unchanged.

Ours, in place of the headers musl has for itself:

- `libm.h`, adapted from musl's `src/internal/libm.h`: without its long
  doubles, and with every function and table renamed to `reluva_musl_...`,
  so that they don't clash with the system's. It never lets them use a
  fused multiply-add, which would make ARM's results differ.
- `compat/features.h`, empty, for systems without one.
- `musl_maths.h`, the functions' declarations.
- `CMakeLists.txt`, which builds them as `reluva_musl_maths`.

Reluva uses them through `src/common/maths.h`, for the same results on every
system ([docs/common/maths.md](../../docs/common/maths.md)).
