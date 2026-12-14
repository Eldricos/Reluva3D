# Monocypher 4.0.2

The Monocypher cryptographic library by Loup Vaillant and its
contributors, <https://monocypher.org>, under the 2-clause BSD licence
or CC0, as the user chooses (see `LICENCE.md`). From
`monocypher-4.0.2.tar.gz` on <https://monocypher.org/download/>
(SHA-512
`bf275d4c53ff94af6cdc723a4e002e9f080f4d1436c86c76bb37870b34807f1d7b32331d8ff8a1aeb369e946f3769021e03e63efac25b82efc5abf54dc084714`,
as that page lists it): `src/monocypher.c` and `.h`, and
`src/optional/monocypher-ed25519.c` and `.h`, unchanged. Left out are
its tests, documentation and build files.

Reluva uses its Ed25519, SHA-512 and BLAKE2b through
`src/common/content_signature.cpp`, to check and make mods' signatures
(P6.9b in `docs/common/content-system.md`).
